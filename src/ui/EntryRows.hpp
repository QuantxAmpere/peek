#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QStringList>
#include <vector>

#include "blocks/RowProvider.hpp"
#include "ui/EntryHeader.hpp"

namespace peek {

// Files and folders as rows: the name with its icon on the left, and columns with what else is known on the
// right. They may form a tree.
class EntryRows : public RowProvider {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents have them")
  Q_PROPERTY(double width READ width WRITE setWidth NOTIFY widthChanged)  // of a row
  Q_PROPERTY(peek::RowProvider* header READ header CONSTANT)

 public:
  struct Column {
    QString title;
    double width = 0;  // at the usual font size
  };

  explicit EntryRows(QObject* parent = nullptr);

  void pieces(qint64 row, const RowMetrics& metrics, std::vector<RowPiece>& into) final;

  virtual std::vector<Column> columns() const = 0;

  double width() const { return width_; }

  void setWidth(double width);

  RowProvider* header() { return &header_; }

  // Opens or closes a folder, or with `all` opens everything in it. False if there is nothing to open.
  Q_INVOKABLE virtual bool toggle(double /*row*/, bool /*all*/) { return false; }

 Q_SIGNALS:
  void widthChanged();

 protected:
  struct Entry {
    QString name;
    QString note;       // dim, behind the name
    QStringList cells;  // one for each column
    int depth = -1;     // -1: this is no tree, and there is no room for arrows
    bool isFolder = false;
    bool hasContent = false;  // can be opened
    bool isOpen = false;
    bool isDim = false;
    bool isLocked = false;
  };

  virtual Entry entry(qint64 row) const = 0;

 private:
  EntryHeader header_;
  double width_ = 0;
};

}  // namespace peek
