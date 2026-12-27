#pragma once

#include <QMap>

#include "session/ViewerRegistry.hpp"

namespace peek::test {

// A document that loads when the test says so.
class FakeDocument : public Document {
  Q_OBJECT

 public:
  explicit FakeDocument(const FileInfo& info) : Document(info) { all().insert(info.uri, this); }

  ~FakeDocument() override {
    if (all().value(info().uri) == this) all().remove(info().uri);
  }
  Q_DISABLE_COPY_MOVE(FakeDocument)

  void load(JobPriority priority) override {
    loadedAs = priority;
    if (instant) setStage(Stage::kReady);
  }

  void activate() override { isActive = true; }

  void deactivate() override { isActive = false; }

  qint64 memoryCost() const override { return cost; }

  void finish() { setStage(Stage::kReady); }

  void breakDown() { fail({.kind = Error::Kind::kBroken, .detail = {}}); }

  // The living ones, by URI.
  static QMap<QByteArray, FakeDocument*>& all() {
    static QMap<QByteArray, FakeDocument*> documents;
    return documents;
  }

  static inline bool instant = true;
  static inline qint64 cost = 0;

  JobPriority loadedAs = JobPriority::kPreload;
  bool isActive = false;
};

inline ViewerType fakeType(QByteArrayView name, int (*match)(const FileInfo&),
                           Preload preload = Preload::kAlways, Side side = Side::kNone) {
  return {.name = name,
          .qml = {},
          .match = match,
          .create = [](const FileInfo& info, const Context&) -> std::unique_ptr<Document> {
            return std::make_unique<FakeDocument>(info);
          },
          .preload = preload,
          .side = side};
}

inline FileInfo fakeFile(const QByteArray& uri) {
  FileInfo info;
  info.uri = uri;
  info.path = "/fake";
  info.exists = true;
  info.stat.stx_mode = S_IFREG;
  info.head = "head";
  return info;
}

}  // namespace peek::test
