#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QObject>
#include <QQmlEngine>
#include <QUrl>

#include "session/Document.hpp"

namespace peek {

// What the frame around the viewers shows, and what its buttons do. `Preview` in QML.
class PreviewState : public QObject {
  Q_OBJECT
  QML_NAMED_ELEMENT(Preview)
  QML_SINGLETON
  Q_PROPERTY(peek::Document* document READ document NOTIFY contentChanged)
  Q_PROPERTY(QString name READ name NOTIFY contentChanged)
  Q_PROPERTY(QString position READ position NOTIFY contentChanged)
  // "text" or "binary" for files that can be switched between the two, else empty.
  Q_PROPERTY(QString side READ side NOTIFY contentChanged)
  Q_PROPERTY(bool open READ isOpen NOTIFY openChanged)
  Q_PROPERTY(bool settingsOpen READ settingsOpen WRITE setSettingsOpen NOTIFY settingsOpenChanged)

 public:
  // Without a default: QML would rather create its own than ask create().
  explicit PreviewState(QObject* parent) : QObject(parent) {}

  // For the QML engine, which would otherwise create one of its own.
  static PreviewState* create(QQmlEngine* engine, QJSEngine* scriptEngine);
  static void setInstance(PreviewState* instance);

  Document* document() const { return document_; }

  QString name() const { return name_; }

  QString position() const { return position_; }

  QString side() const { return side_; }

  bool isOpen() const { return open_; }

  bool settingsOpen() const { return settingsOpen_; }

  void setContent(Document* document, const QString& name, const QString& position, const QString& side);
  void setOpen(bool open);
  void setSettingsOpen(bool open);

  // A line for the next content, because every new one makes the old line go away.
  void sayNext(const QString& text) { next_ = text; }

 Q_SIGNALS:
  void contentChanged();
  void openChanged();
  void settingsOpenChanged();
  void message(const QString& text);  // a line at the bottom
  void fadeRequested();               // another file has taken the place of the last one

  // From the interface
  void closeRequested();
  void sideSwitched();
  void moveRequested();
  void resizeRequested(int edges);
  void linkOpened(const QUrl& url);

 private:
  Document* document_ = nullptr;
  QString name_;
  QString position_;
  QString side_;
  bool open_ = false;
  bool settingsOpen_ = false;
  QString next_;
};

}  // namespace peek
