#include "scene/MeshRenderer.hpp"

#include <algorithm>
#include <array>

#include "core/Trace.hpp"
#include "scene/MeshItem.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

// Three corners of 16 bytes each, and about 8 MB, which takes 1 to 2 ms.
constexpr std::size_t kVerticesPerFrame = std::size_t{3} * 170'000;
constexpr float kBand = 0.05F;  // of the height, for the reveal

template <typename Value>
std::unique_ptr<QRhiBuffer> upload(QRhi* rhi, QRhiResourceUpdateBatch* updates, std::span<const Value> values) {
  std::unique_ptr<QRhiBuffer> buffer(rhi->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, static_cast<quint32>(values.size_bytes())));
  if (!buffer->create()) return nullptr;
  // Without a copy: the mesh stays in memory for longer than this takes.
  updates->uploadStaticBuffer(buffer.get(), QByteArray::fromRawData(reinterpret_cast<const char*>(values.data()), static_cast<qsizetype>(values.size_bytes())));
  return buffer;
}

}  // namespace

void MeshRenderer::initialize(QRhiCommandBuffer* commands) {
  if (uniforms_) return;  // only the size changed
  uniforms_.reset(rhi()->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, sizeof(SceneUniforms)));
  noColor_.reset(rhi()->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, sizeof(QRgb)));
  if (!uniforms_->create() || !noColor_->create()) return;
  QRhiResourceUpdateBatch* updates = rhi()->nextResourceUpdateBatch();
  constexpr QRgb kNone = 0;
  updates->uploadStaticBuffer(noColor_.get(), &kNone);

  bindings_.reset(rhi()->newShaderResourceBindings());
  bindings_->setBindings({QRhiShaderResourceBinding::uniformBuffer(0, QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage, uniforms_.get())});
  if (!bindings_->create()) return;
  plain_ = makePipeline(false);
  colored_ = makePipeline(true);
  isUsable_ = plain_ && colored_ && ground_.create(rhi(), renderTarget(), renderTarget()->sampleCount(), bindings_.get(), updates) && sketch_.create(rhi(), renderTarget(), renderTarget()->sampleCount(), uniforms_.get());
  commands->resourceUpdate(updates);
}

std::unique_ptr<QRhiGraphicsPipeline> MeshRenderer::makePipeline(bool hasColors) {
  std::unique_ptr<QRhiGraphicsPipeline> pipeline(rhi()->newGraphicsPipeline());
  pipeline->setDepthTest(true);
  pipeline->setDepthWrite(true);
  pipeline->setSampleCount(renderTarget()->sampleCount());
  pipeline->setShaderStages({{QRhiShaderStage::Vertex, readShader(u":/peek/scene/shaders/mesh.vert.qsb"_s)}, {QRhiShaderStage::Fragment, readShader(u":/peek/scene/shaders/mesh.frag.qsb"_s)}});
  QRhiVertexInputLayout layout;
  // Without colors, all vertices get the same one.
  layout.setBindings({{sizeof(MeshVertex)}, {sizeof(QRgb), hasColors ? QRhiVertexInputBinding::PerVertex : QRhiVertexInputBinding::PerInstance}});
  layout.setAttributes({{0, 0, QRhiVertexInputAttribute::Float3, 0}, {0, 1, QRhiVertexInputAttribute::UInt, offsetof(MeshVertex, normal)}, {1, 2, QRhiVertexInputAttribute::UNormByte4, 0}});
  pipeline->setVertexInputLayout(layout);
  pipeline->setShaderResourceBindings(bindings_.get());
  pipeline->setRenderPassDescriptor(renderTarget()->renderPassDescriptor());
  return pipeline->create() ? std::move(pipeline) : nullptr;
}

void MeshRenderer::synchronize(QQuickRhiItem* item) {
  const auto* view = static_cast<MeshItem*>(item);
  scene_ = view->scene();
  reveal_ = static_cast<float>(view->reveal());
  wireframe_ = static_cast<float>(view->wireframe());
  built_ = view->built();
  sketchLook_ = view->sketch();
  const MeshSource* source = view->source();
  sketch_.setSource(source);
  static const MeshSource::Meshes kNone;
  const MeshSource::Meshes& groups = source == nullptr ? kNone : source->groups();
  // More of the same model comes at the end.
  const bool goesOn = groups.size() >= groups_.size() && (groups_.empty() || groups_.front() == groups.front());
  groups_ = groups;
  if (goesOn) return;
  pieces_.clear();
  group_ = 0;
  uploaded_ = 0;
}

// False if there is nothing left to do.
bool MeshRenderer::uploadNext(QRhiResourceUpdateBatch* updates) {
  std::size_t left = kVerticesPerFrame;
  while (group_ < groups_.size() && left > 0) {
    const Mesh& mesh = *groups_[group_];
    const std::size_t count = std::min(left, mesh.vertices.size() - uploaded_);
    if (count > 0) {
      Piece piece;
      piece.count = static_cast<quint32>(count);
      piece.vertices = upload(rhi(), updates, mesh.vertices.subspan(uploaded_, count));
      if (!mesh.colors.empty()) piece.colors = upload(rhi(), updates, mesh.colors.subspan(uploaded_, count));
      // Without memory on the graphics card, a part of the model is missing.
      if (piece.vertices && (mesh.colors.empty() || piece.colors)) pieces_.push_back(std::move(piece));
    }
    uploaded_ += count;
    left -= count;
    if (uploaded_ < mesh.vertices.size()) continue;
    ++group_;
    uploaded_ = 0;
  }
  return group_ < groups_.size();
}

void MeshRenderer::drawPieces(QRhiCommandBuffer* commands) const {
  double left = built_ * 3;
  const QRhiGraphicsPipeline* last = nullptr;
  for (const Piece& piece : pieces_) {
    if (left < 3) return;
    QRhiGraphicsPipeline* pipeline = piece.colors ? colored_.get() : plain_.get();
    if (pipeline != last) {
      commands->setGraphicsPipeline(pipeline);
      commands->setShaderResources();
      last = pipeline;
    }
    const std::array<QRhiCommandBuffer::VertexInput, 2> inputs = {{{piece.vertices.get(), 0}, {piece.colors ? piece.colors.get() : noColor_.get(), 0}}};
    commands->setVertexInput(0, inputs.size(), inputs.data());
    const auto count = static_cast<quint32>(std::min<double>(left, piece.count));
    commands->draw(count - (count % 3));
    left -= piece.count;
  }
}

void MeshRenderer::render(QRhiCommandBuffer* commands) {
  const QColor clear = scene_.background;
  if (!isUsable_) {
    commands->beginPass(renderTarget(), clear, {1, 0});
    commands->endPass();
    return;
  }
  QRhiResourceUpdateBatch* updates = rhi()->nextResourceUpdateBatch();
  const bool isMoreToCome = uploadNext(updates);

  SceneUniforms uniforms = scene_.uniforms(rhi()->clipSpaceCorrMatrix());
  const float height = std::max(1e-6F, scene_.bounds.size().z());
  const float band = height * kBand;
  // Far above the model when it is done.
  const float plane = reveal_ >= 1 ? scene_.bounds.high.z() + (height * 1000) : scene_.bounds.low.z() - band + (reveal_ * (height + (2 * band)));
  uniforms.look = {plane, band, wireframe_, 0};
  updates->updateDynamicBuffer(uniforms_.get(), 0, sizeof(uniforms), &uniforms);
  sketch_.prepare(rhi(), updates, sketchLook_, scene_.bounds, renderTarget()->pixelSize());

  commands->beginPass(renderTarget(), clear, {1, 0}, updates);
  const QSize size = renderTarget()->pixelSize();
  commands->setViewport({0, 0, static_cast<float>(size.width()), static_cast<float>(size.height())});
  drawPieces(commands);
  sketch_.draw(commands);
  ground_.draw(commands);
  commands->endPass();
  if (isMoreToCome) update();
  if (trace::enabled()) traceLook();
}

void MeshRenderer::traceLook() const {
  double triangles = 0;
  for (const Piece& piece : pieces_)
    triangles += static_cast<double>(piece.count) / 3;
  trace::event("model", {{"reveal"_L1, reveal_}, {"triangles"_L1, std::min(built_, triangles)}, {"edges"_L1, sketchLook_.edges}, {"cloud"_L1, sketchLook_.cloud}, {"settled"_L1, sketchLook_.settled}, {"scan"_L1, sketchLook_.scan}});
}

}  // namespace peek
