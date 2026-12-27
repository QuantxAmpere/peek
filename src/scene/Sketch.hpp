#pragma once

#include <rhi/qrhi.h>
#include <memory>
#include <vector>

#include "scene/MeshSource.hpp"

namespace peek {

// What there is of a model besides its surface: its edges as lines, and its points while nothing else is
// known. For renderers of 3D views; lives on the render thread.
class Sketch {
 public:
  struct Look {
    float edges = 0;    // opacity
    float cloud = 0;    // opacity
    float settled = 0;  // 0 to 1: how far the points have come on their way
    float scan = -1;  // 0 to 1: where the bright line in the cloud is, from bottom to top; negative: nowhere
    float scale = 1;  // pixels of the screen per pixel of the interface
  };

  // `uniforms` holds a SceneUniforms.
  bool create(QRhi* rhi, QRhiRenderTarget* target, int samples, QRhiBuffer* uniforms);
  void setSource(const MeshSource* source);
  // Sends what is new to the graphics card.
  void prepare(QRhi* rhi, QRhiResourceUpdateBatch* updates, const Look& look, const Bounds& bounds,
               QSize view);
  void draw(QRhiCommandBuffer* commands);

 private:
  // Two points for each instance.
  struct Lines {
    std::shared_ptr<const void> of;
    std::unique_ptr<QRhiBuffer> buffer;  // null until it is uploaded
    const void* data = nullptr;
    quint32 count = 0;
  };

  std::unique_ptr<QRhiGraphicsPipeline> makePipeline(QRhi* rhi, QRhiRenderTarget* target, int samples,
                                                     const QString& shader) const;
  static void upload(QRhi* rhi, QRhiResourceUpdateBatch* updates, Lines& lines);

  Look look_;
  Lines edges_;
  std::vector<Lines> clouds_;
  std::unique_ptr<QRhiBuffer> uniforms_;
  std::unique_ptr<QRhiShaderResourceBindings> bindings_;
  std::unique_ptr<QRhiGraphicsPipeline> edgePipeline_;
  std::unique_ptr<QRhiGraphicsPipeline> cloudPipeline_;
};

}  // namespace peek
