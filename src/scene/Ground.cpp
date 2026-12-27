#include "scene/Ground.hpp"

#include <array>

#include "scene/Scene.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

constexpr std::array<float, 8> kCorners = {-1, -1, 1, -1, -1, 1, 1, 1};

}  // namespace

bool Ground::create(QRhi* rhi, QRhiRenderTarget* target, int samples, QRhiShaderResourceBindings* uniforms,
                    QRhiResourceUpdateBatch* updates) {
  corners_.reset(rhi->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, sizeof(kCorners)));
  if (!corners_->create()) return false;
  updates->uploadStaticBuffer(corners_.get(), kCorners.data());

  pipeline_.reset(rhi->newGraphicsPipeline());
  QRhiGraphicsPipeline::TargetBlend blend;
  blend.enable = true;
  blend.srcColor = QRhiGraphicsPipeline::One;
  blend.dstColor = QRhiGraphicsPipeline::OneMinusSrcAlpha;
  blend.srcAlpha = QRhiGraphicsPipeline::One;
  blend.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha;
  pipeline_->setTargetBlends({blend});
  pipeline_->setTopology(QRhiGraphicsPipeline::TriangleStrip);
  pipeline_->setDepthTest(true);
  pipeline_->setDepthWrite(false);
  pipeline_->setSampleCount(samples);
  pipeline_->setShaderStages(
      {{QRhiShaderStage::Vertex, readShader(u":/peek/scene/shaders/ground.vert.qsb"_s)},
       {QRhiShaderStage::Fragment, readShader(u":/peek/scene/shaders/ground.frag.qsb"_s)}});
  QRhiVertexInputLayout layout;
  layout.setBindings({{2 * sizeof(float)}});
  layout.setAttributes({{0, 0, QRhiVertexInputAttribute::Float2, 0}});
  pipeline_->setVertexInputLayout(layout);
  pipeline_->setShaderResourceBindings(uniforms);
  pipeline_->setRenderPassDescriptor(target->renderPassDescriptor());
  return pipeline_->create();
}

void Ground::draw(QRhiCommandBuffer* commands) {
  commands->setGraphicsPipeline(pipeline_.get());
  commands->setShaderResources();
  const QRhiCommandBuffer::VertexInput input(corners_.get(), 0);
  commands->setVertexInput(0, 1, &input);
  commands->draw(4);
}

}  // namespace peek
