#pragma once

#include <rhi/qrhi.h>
#include <QQuickRhiItemRenderer>
#include <memory>
#include <vector>

#include "mesh/Mesh.hpp"
#include "scene/Ground.hpp"
#include "scene/Scene.hpp"

namespace peek {

// Draws the mesh of a MeshItem, on the render thread.
class MeshRenderer : public QQuickRhiItemRenderer {
 protected:
  void initialize(QRhiCommandBuffer* commands) override;
  void synchronize(QQuickRhiItem* item) override;
  void render(QRhiCommandBuffer* commands) override;

 private:
  // A mesh goes to the graphics card in pieces, one per frame.
  struct Piece {
    std::unique_ptr<QRhiBuffer> vertices;
    std::unique_ptr<QRhiBuffer> colors;
    quint32 count = 0;
  };

  bool uploadNext(QRhiResourceUpdateBatch* updates);
  std::unique_ptr<QRhiGraphicsPipeline> makePipeline(bool hasColors);

  SceneState scene_;
  float reveal_ = 1;
  float wireframe_ = 0;
  std::shared_ptr<const Mesh> mesh_;
  std::vector<Piece> pieces_;
  std::size_t uploaded_ = 0;  // vertices

  std::unique_ptr<QRhiBuffer> uniforms_;
  std::unique_ptr<QRhiBuffer> noColor_;
  std::unique_ptr<QRhiShaderResourceBindings> bindings_;
  std::unique_ptr<QRhiGraphicsPipeline> plain_;
  std::unique_ptr<QRhiGraphicsPipeline> colored_;
  Ground ground_;
  bool isUsable_ = false;
};

}  // namespace peek
