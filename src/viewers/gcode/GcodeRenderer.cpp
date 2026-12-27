#include "viewers/gcode/GcodeRenderer.hpp"

#include <algorithm>
#include <array>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

constexpr qint64 kUploadPerFrame = qint64{8} << 20;  // takes 1 to 2 ms
constexpr std::array<quint16, 18> kIndices = {0, 1, 5, 0, 5, 4, 1, 2, 6, 1, 6, 5, 0, 1, 2, 0, 2, 3};
constexpr quint32 kNozzleVertices = 3 * 28 * 6;

// The second block of the shaders.
struct PrintUniforms {
  SceneUniforms::Vector time{};
  SceneUniforms::Vector layers{};
  SceneUniforms::Vector show{};
  SceneUniforms::Vector nozzle{};
  SceneUniforms::Vector hot{};
  SceneUniforms::Vector view{};
};

// Whether nothing in the box can be seen.
bool isOutside(const Bounds& bounds, const QMatrix4x4& matrix) {
  std::array<int, 5> outside{};
  for (unsigned int i = 0; i < 8; ++i) {
    const QVector4D corner((i & 1U) != 0 ? bounds.high.x() : bounds.low.x(),
                           (i & 2U) != 0 ? bounds.high.y() : bounds.low.y(),
                           (i & 4U) != 0 ? bounds.high.z() : bounds.low.z(), 1);
    const QVector4D at = matrix * corner;
    // Lines are a little wider than their middle.
    const float edge = at.w() * 1.05F;
    outside[0] += at.x() < -edge ? 1 : 0;
    outside[1] += at.x() > edge ? 1 : 0;
    outside[2] += at.y() < -edge ? 1 : 0;
    outside[3] += at.y() > edge ? 1 : 0;
    outside[4] += at.w() <= 0 ? 1 : 0;
  }
  return std::ranges::contains(outside, 8);
}

float distance(QVector3D eye, const Bounds& bounds) {
  QVector3D nearest;
  for (int axis = 0; axis < 3; ++axis)
    nearest[axis] = std::clamp(eye[axis], bounds.low[axis], bounds.high[axis]);
  return (eye - nearest).length();
}

QShader shader(const QString& name) {
  return readShader(u":/peek/gcode/shaders/%1.qsb"_s.arg(name));
}

}  // namespace

GcodeRenderer::Buffer GcodeRenderer::makeBuffer(QRhiResourceUpdateBatch* updates, const void* data,
                                                std::size_t size) {
  Buffer buffer(
      rhi()->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, static_cast<quint32>(size)));
  if (!buffer->create()) return nullptr;
  // Without a copy: chunks stay in memory for longer than this takes.
  updates->uploadStaticBuffer(
      buffer.get(), QByteArray::fromRawData(static_cast<const char*>(data), static_cast<qsizetype>(size)));
  return buffer;
}

void GcodeRenderer::initialize(QRhiCommandBuffer* commands) {
  if (scene_) return;  // only the size changed
  scene_.reset(rhi()->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, sizeof(SceneUniforms)));
  print_.reset(rhi()->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, sizeof(PrintUniforms)));
  indices_.reset(rhi()->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::IndexBuffer, sizeof(kIndices)));
  palettes_.reset(rhi()->newTexture(QRhiTexture::RGBA8, {256, 2}));
  sampler_.reset(rhi()->newSampler(QRhiSampler::Nearest, QRhiSampler::Nearest, QRhiSampler::None,
                                   QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge));
  if (!scene_->create() || !print_->create() || !indices_->create() || !palettes_->create() ||
      !sampler_->create())
    return;
  QRhiResourceUpdateBatch* updates = rhi()->nextResourceUpdateBatch();
  updates->uploadStaticBuffer(indices_.get(), kIndices.data());

  constexpr auto kBoth = QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage;
  bindings_.reset(rhi()->newShaderResourceBindings());
  bindings_->setBindings({QRhiShaderResourceBinding::uniformBuffer(0, kBoth, scene_.get()),
                          QRhiShaderResourceBinding::uniformBuffer(1, kBoth, print_.get()),
                          QRhiShaderResourceBinding::sampledTexture(2, QRhiShaderResourceBinding::VertexStage,
                                                                    palettes_.get(), sampler_.get())});
  if (!bindings_->create()) return;

  using Attribute = QRhiVertexInputAttribute;
  QRhiVertexInputLayout lines;
  lines.setBindings({{sizeof(GcodeLine), QRhiVertexInputBinding::PerInstance},
                     {sizeof(std::uint32_t), QRhiVertexInputBinding::PerInstance}});
  lines.setAttributes({{0, 0, Attribute::Float3, offsetof(GcodeLine, from)},
                       {0, 1, Attribute::Float3, offsetof(GcodeLine, to)},
                       {0, 2, Attribute::UShort2, offsetof(GcodeLine, width)},
                       {0, 3, Attribute::Float2, offsetof(GcodeLine, start)},
                       {1, 4, Attribute::UNormByte4, 0}});
  linePipeline_ = makePipeline({.vertex = u"line.vert"_s, .fragment = u"line.frag"_s}, lines,
                               QRhiGraphicsPipeline::Triangles, Blend::kNone);

  QRhiVertexInputLayout travels;
  travels.setBindings({{sizeof(GcodeTravel), QRhiVertexInputBinding::PerInstance}});
  travels.setAttributes({{0, 0, Attribute::Float3, offsetof(GcodeTravel, from)},
                         {0, 1, Attribute::Float3, offsetof(GcodeTravel, to)},
                         {0, 2, Attribute::Float2, offsetof(GcodeTravel, start)}});
  travelPipeline_ = makePipeline({.vertex = u"travel.vert"_s, .fragment = u"travel.frag"_s}, travels,
                                 QRhiGraphicsPipeline::Lines, Blend::kLight);
  nozzlePipeline_ = makePipeline({.vertex = u"nozzle.vert"_s, .fragment = u"nozzle.frag"_s}, {},
                                 QRhiGraphicsPipeline::Triangles, Blend::kSolid);
  glowPipeline_ = makePipeline({.vertex = u"glow.vert"_s, .fragment = u"glow.frag"_s}, {},
                               QRhiGraphicsPipeline::TriangleStrip, Blend::kLight);
  isUsable_ = linePipeline_ && travelPipeline_ && nozzlePipeline_ && glowPipeline_ &&
              ground_.create(rhi(), renderTarget(), renderTarget()->sampleCount(), bindings_.get(), updates);
  commands->resourceUpdate(updates);
}

std::unique_ptr<QRhiGraphicsPipeline> GcodeRenderer::makePipeline(const Shaders& shaders,
                                                                  const QRhiVertexInputLayout& layout,
                                                                  QRhiGraphicsPipeline::Topology topology,
                                                                  Blend blend) {
  std::unique_ptr<QRhiGraphicsPipeline> pipeline(rhi()->newGraphicsPipeline());
  if (blend != Blend::kNone) {
    // The colors have their alpha in them already. Without any, they are only added.
    QRhiGraphicsPipeline::TargetBlend target;
    target.enable = true;
    target.srcColor = target.srcAlpha = QRhiGraphicsPipeline::One;
    target.dstColor = target.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha;
    pipeline->setTargetBlends({target});
  }
  pipeline->setTopology(topology);
  pipeline->setDepthTest(true);
  pipeline->setDepthWrite(blend != Blend::kLight);
  pipeline->setSampleCount(renderTarget()->sampleCount());
  pipeline->setShaderStages({{QRhiShaderStage::Vertex, shader(shaders.vertex)},
                             {QRhiShaderStage::Fragment, shader(shaders.fragment)}});
  pipeline->setVertexInputLayout(layout);
  pipeline->setShaderResourceBindings(bindings_.get());
  pipeline->setRenderPassDescriptor(renderTarget()->renderPassDescriptor());
  return pipeline->create() ? std::move(pipeline) : nullptr;
}

void GcodeRenderer::synchronize(QQuickRhiItem* item) {
  item_ = static_cast<GcodeItem*>(item);
  state_ = item_->state();
  if (state_.model != model_) takeModel(state_.model);
}

void GcodeRenderer::takeModel(const std::shared_ptr<const GcodeModel>& model) {
  model_ = model;
  if (!model_) {
    pieces_.clear();
    sketch_.clear();
    look_ = nullptr;
    return;
  }
  follow(pieces_, model_->chunks);
  follow(sketch_, model_->sketch);
}

// Most of the chunks are the same as before.
void GcodeRenderer::follow(std::vector<Piece>& pieces, const GcodeChunks& chunks) {
  std::size_t same = 0;
  while (same < pieces.size() && same < chunks.size() && pieces[same].chunk == chunks[same])
    ++same;
  pieces.resize(same);
  for (std::size_t i = same; i < chunks.size(); ++i)
    pieces.push_back({.chunk = chunks[i], .lines = {}, .look = {}, .travels = {}, .nextLook = {}});
}

bool GcodeRenderer::upload(QRhiResourceUpdateBatch* updates) {
  qint64 room = kUploadPerFrame;
  for (std::vector<Piece>* pieces : {&pieces_, &sketch_}) {
    for (Piece& piece : *pieces) {
      if (piece.lines) continue;
      if (room <= 0) return true;
      const GcodeChunk& chunk = *piece.chunk;
      piece.lines = makeBuffer(updates, chunk.lines.data(), chunk.lines.size() * sizeof(GcodeLine));
      const GcodeLook::Values look = GcodeLook::byType(chunk);
      Buffer colors(rhi()->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer,
                                     static_cast<quint32>(look.size() * sizeof(std::uint32_t))));
      if (colors->create()) {
        updates->uploadStaticBuffer(colors.get(), look.data());
        piece.look = std::move(colors);
      }
      if (!chunk.travels.empty())
        piece.travels = makeBuffer(updates, chunk.travels.data(), chunk.travels.size() * sizeof(GcodeTravel));
      room -= chunk.memoryCost();
      if (!piece.lines || !piece.look) return false;  // no memory left on the graphics card
    }
  }
  return state_.look != nullptr && state_.look != look_ && uploadLook(updates, room);
}

// New colors: they are put next to the old ones, until all of them are there.
bool GcodeRenderer::uploadLook(QRhiResourceUpdateBatch* updates, qint64& room) {
  const GcodeLook& look = *state_.look;
  const auto fill = [&](std::vector<Piece>& pieces,
                        const std::vector<std::shared_ptr<const GcodeLook::Values>>& values) {
    for (std::size_t i = 0; i < std::min(pieces.size(), values.size()); ++i) {
      if (pieces[i].nextLook) continue;
      if (room <= 0) return false;
      pieces[i].nextLook = makeBuffer(updates, values[i]->data(), values[i]->size() * sizeof(std::uint32_t));
      room -= static_cast<qint64>(values[i]->size() * sizeof(std::uint32_t));
    }
    return true;
  };
  if (!fill(pieces_, look.chunks) || !fill(sketch_, look.sketch)) return true;
  for (std::vector<Piece>* pieces : {&pieces_, &sketch_}) {
    for (Piece& piece : *pieces) {
      if (piece.nextLook) piece.look = std::move(piece.nextLook);
    }
  }
  look_ = state_.look;
  state_.colorChange = 0;
  QMetaObject::invokeMethod(item_, &GcodeItem::beginColorChange, Qt::QueuedConnection);
  return false;
}

void GcodeRenderer::updateUniforms(QRhiResourceUpdateBatch* updates) {
  const SceneUniforms scene = state_.scene.uniforms(rhi()->clipSpaceCorrMatrix());
  updates->updateDynamicBuffer(scene_.get(), 0, sizeof(scene), &scene);
  PrintUniforms print;
  print.time = {state_.time, state_.secondsPerSecond, state_.cooled, state_.heat};
  print.layers = {state_.lowestStart, state_.upperStart, state_.dimming, 0};
  print.show = {static_cast<float>(state_.hiddenTypes), state_.colorChange, state_.travels, 0};
  print.nozzle = SceneUniforms::vector(state_.nozzleAt, state_.nozzle);
  print.hot = SceneUniforms::color(state_.hot);
  print.view = SceneUniforms::color(state_.scene.background);
  print.view[3] = state_.pixel;
  updates->updateDynamicBuffer(print_.get(), 0, sizeof(print), &print);

  // While new colors are on their way, the palette still belongs to the old ones.
  const bool isWaiting = state_.look != look_;
  const GcodePalette& before = isWaiting ? before_ : state_.before;
  const GcodePalette& now = isWaiting ? now_ : state_.now;
  if (before == before_ && now == now_) return;
  before_ = before;
  now_ = now;
  QImage image(256, 2, QImage::Format_RGBA8888);
  for (int x = 0; x < 256; ++x) {
    image.setPixel(x, 0, before_[static_cast<std::size_t>(x)] | 0xff000000U);
    image.setPixel(x, 1, now_[static_cast<std::size_t>(x)] | 0xff000000U);
  }
  updates->uploadTexture(palettes_.get(), image);
}

void GcodeRenderer::render(QRhiCommandBuffer* commands) {
  const QColor clear = state_.scene.background;
  if (!isUsable_) {
    commands->beginPass(renderTarget(), clear, {1, 0});
    commands->endPass();
    return;
  }
  QRhiResourceUpdateBatch* updates = rhi()->nextResourceUpdateBatch();
  const bool isMoreToCome = upload(updates);
  updateUniforms(updates);

  commands->beginPass(renderTarget(), clear, {1, 0}, updates);
  const QSize size = renderTarget()->pixelSize();
  commands->setViewport({0, 0, static_cast<float>(size.width()), static_cast<float>(size.height())});
  drawLines(commands);
  ground_.draw(commands);
  if (state_.travels > 0) drawTravels(commands);
  if (state_.nozzle > 0) {
    commands->setGraphicsPipeline(nozzlePipeline_.get());
    commands->setShaderResources();
    commands->draw(kNozzleVertices);
    commands->setGraphicsPipeline(glowPipeline_.get());
    commands->setShaderResources();
    commands->draw(4);
  }
  commands->endPass();
  if (isMoreToCome) update();
}

void GcodeRenderer::drawLines(QRhiCommandBuffer* commands) {
  commands->setGraphicsPipeline(linePipeline_.get());
  commands->setShaderResources();
  // If there are too many lines, there are fewer while it moves, and where it would make no difference.
  const bool hasSketch =
      !sketch_.empty() && sketch_.size() == pieces_.size() && sketch_.back().lines != nullptr;
  for (std::size_t i = 0; i < pieces_.size(); ++i) {
    const Bounds& bounds = pieces_[i].chunk->bounds;
    if (isOutside(bounds, state_.scene.matrix)) continue;
    const bool isEnough =
        state_.isMoving || distance(state_.scene.eye, bounds) * state_.pixel > model_->sketchError;
    const Piece& piece = hasSketch && isEnough ? sketch_[i] : pieces_[i];
    if (!piece.lines || !piece.look) continue;
    // Only what is between the lowest layer and now.
    const auto& lines = piece.chunk->lines;
    const auto first =
        std::ranges::lower_bound(lines, state_.lowestStart, {}, &GcodeLine::start) - lines.begin();
    const auto last = std::ranges::lower_bound(lines, state_.time, {}, &GcodeLine::start) - lines.begin();
    if (last <= first) continue;
    const std::array<QRhiCommandBuffer::VertexInput, 2> inputs = {
        {{piece.lines.get(), static_cast<quint32>(static_cast<std::size_t>(first) * sizeof(GcodeLine))},
         {piece.look.get(), static_cast<quint32>(static_cast<std::size_t>(first) * sizeof(std::uint32_t))}}};
    commands->setVertexInput(0, inputs.size(), inputs.data(), indices_.get(), 0,
                             QRhiCommandBuffer::IndexUInt16);
    commands->drawIndexed(kIndices.size(), static_cast<quint32>(last - first));
  }
}

void GcodeRenderer::drawTravels(QRhiCommandBuffer* commands) {
  commands->setGraphicsPipeline(travelPipeline_.get());
  commands->setShaderResources();
  for (const Piece& piece : pieces_) {
    if (!piece.travels) continue;
    const auto& travels = piece.chunk->travels;
    const auto first =
        std::ranges::lower_bound(travels, state_.upperStart, {}, &GcodeTravel::start) - travels.begin();
    const auto last =
        std::ranges::lower_bound(travels, state_.time, {}, &GcodeTravel::start) - travels.begin();
    if (last <= first) continue;
    const QRhiCommandBuffer::VertexInput input(
        piece.travels.get(), static_cast<quint32>(static_cast<std::size_t>(first) * sizeof(GcodeTravel)));
    commands->setVertexInput(0, 1, &input);
    commands->draw(2, static_cast<quint32>(last - first));
  }
}

}  // namespace peek
