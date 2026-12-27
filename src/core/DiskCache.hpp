#pragma once

#include <QByteArray>
#include <QString>
#include <optional>
#include <stop_token>

#include "core/FileInfo.hpp"

namespace peek {

// What was expensive to compute from a file, in $XDG_CACHE_HOME/peek/<kind>/<hash>. Only for use in jobs,
// from any thread.
class DiskCache {
 public:
  explicit DiskCache(QString folder, qint64 most = qint64{2} * 1024 * 1024 * 1024)
      : folder_(std::move(folder)), most_(most) {}

  // LibreOffice's own settings are in here as well. They are not a result, and only of use as a whole.
  static constexpr QLatin1StringView kOfficeProfile{"office-profile"};

  const QString& folder() const { return folder_; }

  // Where the result belongs. Another version of the file or of the format gets another name.
  QString path(const QString& kind, const FileInfo& info, int version) const;

  // Empty if there is none. Counts as a use.
  std::optional<QByteArray> read(const QString& path) const;
  // Marks a file as used that somebody else reads.
  static bool use(const QString& path);
  static bool write(const QString& path, const QByteArray& data);

  // Deletes what somebody has left unfinished, and what was not used for the longest time until the rest
  // fits.
  void cleanUp(const std::stop_token& stop) const;

 private:
  QString folder_;
  qint64 most_;
};

}  // namespace peek
