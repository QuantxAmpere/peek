#pragma once

#include <QByteArray>
#include <QImage>
#include <QList>
#include <QString>
#include <QStringList>
#include <optional>

namespace peek {

// Finds icons in the desktop's icon theme, after the freedesktop specification.
//
// QIcon does the same, but only on the GUI thread, and drawing some themes' SVGs takes 100 ms. This one is
// for jobs.
class IconTheme {
 public:
  // `folders` are the ones that hold themes, such as /run/current-system/sw/share/icons. Reads the theme's
  // description, and those of the themes that it builds on.
  IconTheme(const QString& name, const QStringList& folders);

  // The file for the first of the names that exists, best for this size.
  std::optional<QString> find(const QStringList& names, int size) const;

  // Draws it. Null if there is none.
  QImage render(const QStringList& names, int size) const;

  static QStringList systemFolders();

 private:
  struct Directory {
    QString path;
    int smallest = 0;
    int largest = 0;
  };

  void load(const QString& name, const QStringList& folders, QStringList& loaded);
  static std::optional<QString> findIn(const QList<Directory>& theme, const QString& name, int size);

  QList<QList<Directory>> themes_;  // the theme itself first, then those it builds on
};

}  // namespace peek
