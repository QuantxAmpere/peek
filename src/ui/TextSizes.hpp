#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QObject>
#include <QQmlEngine>

#include "ui/TextSize.hpp"

namespace peek {

// The sizes that zooming changes, for all viewers together. Bytes have one of their own.
class TextSizes : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(peek::TextSize* text READ text CONSTANT)
  Q_PROPERTY(peek::TextSize* binary READ binary CONSTANT)

 public:
  TextSizes(Settings& settings, JsonFile& memory);

  // For the QML engine, which would otherwise create one of its own.
  static TextSizes* create(QQmlEngine* engine, QJSEngine* scriptEngine);
  static void setInstance(TextSizes* instance);

  TextSize* text() { return &text_; }

  TextSize* binary() { return &binary_; }

  void nextFile();

 private:
  TextSize text_;
  TextSize binary_;
};

}  // namespace peek
