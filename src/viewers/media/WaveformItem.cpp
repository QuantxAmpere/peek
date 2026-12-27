#include "viewers/media/WaveformItem.hpp"

#include <QQuickWindow>
#include <QSGGeometryNode>
#include <QSGVertexColorMaterial>
#include <array>
#include <cmath>
#include <span>

namespace peek {
namespace {

// In pixels of the interface.
constexpr double kBar = 2;
constexpr double kStep = 3;
constexpr double kPeaks = 0.45;     // opacity of the loudest, around the average
constexpr double kNotPlayed = 0.6;  // and of everything that is still to come

using Vertex = QSGGeometry::ColoredPoint2D;

// A color with its opacity multiplied in, as the scene graph wants it.
void paint(Vertex& vertex, const QColor& color, double opacity) {
  const double alpha = static_cast<double>(color.alphaF()) * opacity;
  const auto part = [alpha](float value) {
    return static_cast<uchar>(std::lround(static_cast<double>(value) * alpha * 255));
  };
  vertex.r = part(color.redF());
  vertex.g = part(color.greenF());
  vertex.b = part(color.blueF());
  vertex.a = static_cast<uchar>(std::lround(alpha * 255));
}

void setQuad(std::span<Vertex> corners, const QRectF& area) {
  const std::array points = {area.topLeft(),  area.topRight(),    area.bottomLeft(),
                             area.topRight(), area.bottomRight(), area.bottomLeft()};
  for (std::size_t i = 0; i < points.size(); ++i) {
    corners[i].x = static_cast<float>(points[i].x());
    corners[i].y = static_cast<float>(points[i].y());
  }
}

}  // namespace

WaveformItem::WaveformItem(QQuickItem* parent) : QQuickItem(parent) {
  setFlag(ItemHasContents);
  clock_.setItem(this);
  connect(&clock_, &FrameClock::tick, this, &WaveformItem::grow);
}

void WaveformItem::setDocument(MediaDocument* document) {
  if (document_ == document) return;
  if (document_) disconnect(document_, nullptr, this, nullptr);
  document_ = document;
  bars_.clear();
  if (document_) connect(document_, &MediaDocument::waveformChanged, this, &WaveformItem::measure);
  Q_EMIT documentChanged();
  measure();
}

void WaveformItem::setDuration(double seconds) {
  if (duration_ == seconds) return;
  duration_ = seconds;
  Q_EMIT changed();
  measure();
}

void WaveformItem::setPosition(double seconds) {
  if (position_ == seconds) return;
  position_ = seconds;
  Q_EMIT changed();
  update();
}

void WaveformItem::setColor(const QColor& color) {
  if (color_ == color) return;
  color_ = color;
  Q_EMIT changed();
  update();
}

void WaveformItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
  QQuickItem::geometryChange(newGeometry, oldGeometry);
  measure();
}

void WaveformItem::measure() {
  const auto count = static_cast<std::size_t>(std::max(0.0, width() / kStep));
  // Another width is no reason to grow everything again.
  const bool isNew = bars_.empty();
  const bool isResized = !isNew && bars_.size() != count;
  bars_.resize(count);
  const double seconds = count > 0 ? duration_ / static_cast<double>(count) : 0;
  bool isGrowing = false;
  for (std::size_t i = 0; i < count; ++i) {
    Bar& bar = bars_[i];
    const auto piece = document_ && seconds > 0
                           ? document_->waveform().between(static_cast<double>(i) * seconds,
                                                           static_cast<double>(i + 1) * seconds)
                           : std::nullopt;
    bar.piece = piece.value_or(Waveform::Piece());
    if (!piece) bar.grown = 0;
    if (piece && (isResized || growing_ == 0)) bar.grown = 1;
    isGrowing |= piece && bar.grown < 1;
  }
  if (isGrowing) clock_.start();
  update();
}

void WaveformItem::grow(double seconds) {
  bool isGrowing = false;
  for (Bar& bar : bars_) {
    if (bar.grown >= 1 || (bar.piece.low == 0 && bar.piece.high == 0)) continue;
    bar.grown = growing_ > 0 ? std::min(1.0, bar.grown + (seconds * 1000 / growing_)) : 1;
    isGrowing |= bar.grown < 1;
  }
  if (!isGrowing) clock_.stop();
  update();
}

QSGNode* WaveformItem::updatePaintNode(QSGNode* node, UpdatePaintNodeData* /*data*/) {
  auto* bars = static_cast<QSGGeometryNode*>(node);
  if (bars == nullptr) {
    bars = new QSGGeometryNode;
    auto* geometry = new QSGGeometry(QSGGeometry::defaultAttributes_ColoredPoint2D(), 0);
    geometry->setDrawingMode(QSGGeometry::DrawTriangles);
    geometry->setVertexDataPattern(QSGGeometry::DynamicPattern);
    bars->setGeometry(geometry);
    bars->setMaterial(new QSGVertexColorMaterial);
    bars->setFlags(QSGNode::OwnsGeometry | QSGNode::OwnsMaterial);
  }
  constexpr std::size_t kQuad = 6;
  bars->geometry()->allocate(static_cast<int>(bars_.size() * kQuad * 2));
  const std::span vertices(bars->geometry()->vertexDataAsColoredPoint2D(), bars_.size() * kQuad * 2);
  const double middle = height() / 2;
  const double ratio = window()->effectiveDevicePixelRatio();
  // Whole pixels of the screen, so that all bars look the same, and at least one so that silence is a line.
  const auto half = [&](double part) { return std::max(0.5, std::round(part * middle * ratio)) / ratio; };
  const double played = duration_ > 0 ? position_ / duration_ * static_cast<double>(bars_.size()) : 0;
  for (std::size_t i = 0; i < bars_.size(); ++i) {
    const Bar& bar = bars_[i];
    const double grown = 1 - std::pow(1 - bar.grown, 3);
    const double x = static_cast<double>(i) * kStep;
    const double up = half(bar.piece.high * grown);
    const double down = half(-bar.piece.low * grown);
    const double loud = half(bar.piece.loudness * grown);
    // The bar that is being played turns bright bit by bit.
    const double brightness =
        kNotPlayed + ((1 - kNotPlayed) * std::clamp(played - static_cast<double>(i), 0.0, 1.0));
    const auto peaks = vertices.subspan(i * kQuad * 2, kQuad);
    const auto average = vertices.subspan((i * kQuad * 2) + kQuad, kQuad);
    setQuad(peaks, QRectF(x, middle - up, kBar, up + down));
    setQuad(average, QRectF(x, middle - std::min(loud, up), kBar, std::min(loud, up) + std::min(loud, down)));
    for (Vertex& vertex : peaks)
      paint(vertex, color_, kPeaks * brightness);
    for (Vertex& vertex : average)
      paint(vertex, color_, brightness);
  }
  bars->markDirty(QSGNode::DirtyGeometry);
  return bars;
}

}  // namespace peek
