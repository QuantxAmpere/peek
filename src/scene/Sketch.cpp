#include "scene/Sketch.hpp"

#include <algorithm>

#include "scene/Scene.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

constexpr quint32 kPerInstance = 2 * sizeof(QVector3D);
constexpr float kEdgeWidth = 1.3F;
constexpr float kPointSize = 2.2F;

static_assert(sizeof(CloudPoint) == kPerInstance);

struct Uniforms {
  SceneUniforms::Vector edges{};  // width and height of the view, width of a line, opacity
  SceneUniforms::Vector cloud{};  // size of a point, opacity, how far they have settled
  SceneUniforms::Vector scan{};   // height, width of the band
};

}  // namespace

bool Sketch::create(QRhi* rhi, QRhiRenderTarget* target, int samples, QRhiBuffer* uniforms) {
  uniforms_.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, sizeof(Uniforms)));
  if (!uniforms_->create()) return false;
  constexpr auto kBoth = QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage;
  bindings_.reset(rhi->newShaderResourceBindings());
  bindings_->setBindings({QRhiShaderResourceBinding::uniformBuffer(0, kBoth, uniforms),
                          QRhiShaderResourceBinding::uniformBuffer(1, kBoth, uniforms_.get())});
  if (!bindings_->create()) return false;
  edgePipeline_ = makePipeline(rhi, target, samples, u"edge"_s);
  cloudPipeline_ = makePipeline(rhi, target, samples, u"cloud"_s);
  return edgePipeline_ && cloudPipeline_;
}

std::unique_ptr<QRhiGraphicsPipeline> Sketch::makePipeline(QRhi* rhi, QRhiRenderTarget* target, int samples,
                                                           const QString& shader) const {
  std::unique_ptr<QRhiGraphicsPipeline> pipeline(rhi->newGraphicsPipeline());
  QRhiGraphicsPipeline::TargetBlend blend;
  blend.enable = true;
  blend.srcColor = QRhiGraphicsPipeline::One;
  blend.dstColor = QRhiGraphicsPipeline::OneMinusSrcAlpha;
  blend.srcAlpha = QRhiGraphicsPipeline::One;
  blend.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha;
  pipeline->setTargetBlends({blend});
  pipeline->setTopology(QRhiGraphicsPipeline::TriangleStrip);
  pipeline->setDepthTest(true);
  pipeline->setDepthWrite(false);
  pipeline->setSampleCount(samples);
  const QString path = u":/peek/scene/shaders/"_s + shader;
  pipeline->setShaderStages({{QRhiShaderStage::Vertex, readShader(path + u".vert.qsb"_s)},
                             {QRhiShaderStage::Fragment, readShader(path + u".frag.qsb"_s)}});
  QRhiVertexInputLayout layout;
  layout.setBindings({{kPerInstance, QRhiVertexInputBinding::PerInstance}});
  layout.setAttributes({{0, 0, QRhiVertexInputAttribute::Float3, 0},
                        {0, 1, QRhiVertexInputAttribute::Float3, sizeof(QVector3D)}});
  pipeline->setVertexInputLayout(layout);
  pipeline->setShaderResourceBindings(bindings_.get());
  pipeline->setRenderPassDescriptor(target->renderPassDescriptor());
  return pipeline->create() ? std::move(pipeline) : nullptr;
}

void Sketch::setSource(const MeshSource* source) {
  const std::shared_ptr<const Mesh> edges = source == nullptr ? nullptr : source->edges();
  if (edges_.of != edges) {
    edges_ = {.of = edges, .buffer = nullptr, .data = nullptr, .count = 0};
    if (edges) {
      edges_.data = edges->edges.data();
      edges_.count = static_cast<quint32>(edges->edges.size() / 2);
    }
  }
  static const MeshSource::Clouds kNone;
  const MeshSource::Clouds& clouds = source == nullptr ? kNone : source->clouds();
  // A cloud grows at its end, or is a new one.
  if (clouds.size() < clouds_.size() || (!clouds_.empty() && clouds_.front().of != clouds.front()))
    clouds_.clear();
  for (std::size_t i = clouds_.size(); i < clouds.size(); ++i)
    clouds_.push_back({.of = clouds[i],
                       .buffer = nullptr,
                       .data = clouds[i]->points.data(),
                       .count = static_cast<quint32>(clouds[i]->points.size())});
}

void Sketch::upload(QRhi* rhi, QRhiResourceUpdateBatch* updates, Lines& lines) {
  if (lines.buffer || lines.count == 0) return;
  const quint32 size = lines.count * kPerInstance;
  lines.buffer.reset(rhi->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, size));
  if (!lines.buffer->create()) {
    lines = {};
    return;
  }
  // Without a copy: `of` keeps it.
  updates->uploadStaticBuffer(lines.buffer.get(),
                              QByteArray::fromRawData(static_cast<const char*>(lines.data), size));
}

void Sketch::prepare(QRhi* rhi, QRhiResourceUpdateBatch* updates, const Look& look, const Bounds& bounds,
                     QSize view) {
  look_ = look;
  if (look.edges > 0) upload(rhi, updates, edges_);
  if (look.cloud > 0) std::ranges::for_each(clouds_, [&](Lines& each) { upload(rhi, updates, each); });
  Uniforms uniforms;
  uniforms.edges = {static_cast<float>(view.width()), static_cast<float>(view.height()),
                    kEdgeWidth * look.scale, look.edges};
  uniforms.cloud = {kPointSize * look.scale, look.cloud, look.settled, 0};
  const float height = std::max(1e-6F, bounds.size().z());
  const float band = height * 0.06F;
  // Far below the model if there is none.
  uniforms.scan = {look.scan < 0 ? bounds.low.z() - (height * 1000)
                                 : bounds.low.z() - band + (look.scan * (height + (2 * band))),
                   band, 0, 0};
  updates->updateDynamicBuffer(uniforms_.get(), 0, sizeof(uniforms), &uniforms);
}

void Sketch::draw(QRhiCommandBuffer* commands) {
  const auto drawLines = [commands](const Lines& lines) {
    if (!lines.buffer) return;
    const QRhiCommandBuffer::VertexInput input(lines.buffer.get(), 0);
    commands->setVertexInput(0, 1, &input);
    commands->draw(4, lines.count);
  };
  if (look_.edges > 0 && edges_.buffer) {
    commands->setGraphicsPipeline(edgePipeline_.get());
    commands->setShaderResources();
    drawLines(edges_);
  }
  if (look_.cloud > 0 && !clouds_.empty()) {
    commands->setGraphicsPipeline(cloudPipeline_.get());
    commands->setShaderResources();
    std::ranges::for_each(clouds_, drawLines);
  }
}

}  // namespace peek
