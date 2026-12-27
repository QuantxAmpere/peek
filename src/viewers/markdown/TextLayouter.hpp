#pragma once

#include <QColor>
#include <QFont>
#include <QTextLayout>
#include <memory>

#include "blocks/FlowLayout.hpp"
#include "theme/Palette.hpp"
#include "viewers/markdown/MarkdownBlock.hpp"

namespace peek {

struct TextLook {
  double size = 16;  // pixels
  bool isBold = false;
  QColor color;
  Qt::Alignment alignment = Qt::AlignLeft;
};

// Breaks a text with several styles into lines and puts it into a FlowLayout, with what lies behind and on
// it: the boxes of code and keys, and the links.
class TextLayouter {
 public:
  TextLayouter(const QFont& ui, const QFont& mono, const Palette& palette)
      : ui_(ui), mono_(mono), palette_(palette) {}

  struct Laid {
    std::shared_ptr<QTextLayout> layout;
    double width = 0;
    double height = 0;
  };

  Laid lay(const MarkdownText& text, const TextLook& look, double width) const;
  // Appends it to the fragments.
  void place(const Laid& laid, const MarkdownText& text, QPointF at, FlowLayout& into) const;

  const Palette& palette() const { return palette_; }

  const QFont& ui() const { return ui_; }

  const QFont& mono() const { return mono_; }

 private:
  QTextCharFormat formatOf(const MarkdownFormat& format, const TextLook& look) const;

  QFont ui_;
  QFont mono_;
  Palette palette_;
};

}  // namespace peek
