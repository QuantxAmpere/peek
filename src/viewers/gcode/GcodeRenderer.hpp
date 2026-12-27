#pragma once

#include <rhi/qrhi.h>
#include <QPointer>
#include <QQuickRhiItemRenderer>
#include <memory>
#include <vector>

#include "scene/Ground.hpp"
#include "viewers/gcode/GcodeItem.hpp"

namespace peek {

// Draws the lines of a GcodeItem, on the render thread. Each of them is an instance of the same few corners.
class GcodeRenderer : public QQuickRhiItemRenderer {
 protected:
  void initialize(QRhiCommandBuffer* commands) override;
  void synchronize(QQuickRhiItem* item) override;
  void render(QRhiCommandBuffer* commands) override;

 private:
  using Buffer = std::unique_ptr<QRhiBuffer>;

  // A chunk on the graphics card.
  struct Piece {
    std::shared_ptr<const GcodeChunk> chunk;
    Buffer lines;
    Buffer look;
    Buffer travels;
    Buffer nextLook;  // goes there when all of them are ready
  };

  // kSolid can fade, but hides what is behind it; kLight does not.
  enum class Blend : std::uint8_t { kNone, kSolid, kLight };

  struct Shaders {
    QString vertex;
    QString fragment;
  };

  void takeModel(const std::shared_ptr<const GcodeModel>& model);
  static void follow(std::vector<Piece>& pieces, const GcodeChunks& chunks);
  // Uploads a few pieces. True if there are more to come.
  bool upload(QRhiResourceUpdateBatch* updates);
  bool uploadLook(QRhiResourceUpdateBatch* updates, qint64& room);
  void drawLines(QRhiCommandBuffer* commands);
  void drawTravels(QRhiCommandBuffer* commands);
  void updateUniforms(QRhiResourceUpdateBatch* updates);
  std::unique_ptr<QRhiGraphicsPipeline> makePipeline(const Shaders& shaders,
                                                     const QRhiVertexInputLayout& layout,
                                                     QRhiGraphicsPipeline::Topology topology, Blend blend);
  Buffer makeBuffer(QRhiResourceUpdateBatch* updates, const void* data, std::size_t size);

  GcodeItem::State state_;
  QPointer<GcodeItem> item_;
  std::shared_ptr<const GcodeModel> model_;
  std::vector<Piece> pieces_;
  std::vector<Piece> sketch_;
  std::shared_ptr<const GcodeLook> look_;  // that is shown
  GcodePalette before_{};                  // as in the texture
  GcodePalette now_{};

  Buffer scene_;
  Buffer print_;
  Buffer indices_;
  std::unique_ptr<QRhiTexture> palettes_;
  std::unique_ptr<QRhiSampler> sampler_;
  std::unique_ptr<QRhiShaderResourceBindings> bindings_;
  std::unique_ptr<QRhiGraphicsPipeline> linePipeline_;
  std::unique_ptr<QRhiGraphicsPipeline> travelPipeline_;
  std::unique_ptr<QRhiGraphicsPipeline> nozzlePipeline_;
  std::unique_ptr<QRhiGraphicsPipeline> glowPipeline_;
  Ground ground_;
  bool isUsable_ = false;
};

}  // namespace peek
