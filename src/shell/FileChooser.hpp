#pragma once

#include <QObject>
#include <QVariantMap>
#include <cstdint>
#include <functional>

namespace peek {

// The file dialog of the desktop, which belongs to another process: the portal of the desktop shows it.
class FileChooser : public QObject {
  Q_OBJECT

 public:
  enum class Outcome : std::uint8_t {
    kChosen,
    kCancelled,
    kMissing,  // there is no such dialog here
  };
  using Done = std::function<void(Outcome outcome, const QByteArray& path)>;

  using QObject::QObject;
  ~FileChooser() override;
  Q_DISABLE_COPY_MOVE(FileChooser)

  // Asks where to save a file. `name` in `folder` is the suggestion. Asks one thing at a time.
  void save(const QString& title, const QByteArray& folder, const QString& name, Done done);

 private:
  Q_SLOT void answered(uint response, const QVariantMap& results);

  void finish(Outcome outcome, const QByteArray& path = {});
  void stopListening();

  QString request_;  // the object that will tell the answer; empty while nothing is asked
  Done done_;
};

}  // namespace peek
