#pragma once

#include <QHash>
#include <QImage>
#include <QObject>
#include <memory>
#include <utility>
#include <vector>

#include "core/JobPool.hpp"
#include "ui/IconTheme.hpp"

namespace peek {

// The icons for kinds of files, the same as in Thunar. Drawn in jobs and kept from then on.
class FileIcons : public QObject {
  Q_OBJECT

 public:
  explicit FileIcons(JobPool& jobs, QObject* parent = nullptr);

  static FileIcons* instance();

  // The icon if it is there. Otherwise null, and ready() follows.
  QImage find(const QString& mimeType, int size);

  bool eventFilter(QObject* watched, QEvent* event) override;

 Q_SIGNALS:
  void ready();  // also when the icons are different ones now

 private:
  void checkTheme();

  JobPool& jobs_;
  QString themeName_;
  std::shared_ptr<const IconTheme> theme_;  // null until the first job has read it
  QHash<std::pair<QString, int>, QImage> images_;
  std::vector<Job> drawing_;
};

}  // namespace peek
