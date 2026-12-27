#pragma once

#include <rhi/qrhi.h>
#include <memory>

namespace peek {

// The grid that a model stands on. For renderers of 3D views; lives on the render thread.
class Ground {
 public:
  // `uniforms` holds a SceneUniforms at binding 0.
  bool create(QRhi* rhi, QRhiRenderTarget* target, int samples, QRhiShaderResourceBindings* uniforms,
              QRhiResourceUpdateBatch* updates);
  void draw(QRhiCommandBuffer* commands);

 private:
  std::unique_ptr<QRhiBuffer> corners_;
  std::unique_ptr<QRhiGraphicsPipeline> pipeline_;
};

}  // namespace peek
