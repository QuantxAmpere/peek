#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QFont>
#include <QPointer>
#include <QQuickItem>
#include <QTextLayout>
#include <map>
#include <memory>
#include <vector>

#include "blocks/RowProvider.hpp"

namespace peek {

// Draws the rows of a RowProvider that are in view. Makes no difference between a hundred rows and a hundred
// million: a row exists only while it is seen, or about to be.
class RowsItem : public QQuickItem {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(peek::RowProvider* rows READ rows WRITE setRows NOTIFY rowsChanged)
  // How far it is scrolled, in pixels of the interface.
  Q_PROPERTY(double down MEMBER down_ WRITE setDown NOTIFY placeChanged)
  Q_PROPERTY(double across MEMBER across_ WRITE setAcross NOTIFY placeChanged)
  Q_PROPERTY(double rowHeight MEMBER rowHeight_ WRITE setRowHeight NOTIFY lookChanged)
  Q_PROPERTY(double fontSize MEMBER fontSize_ WRITE setFontSize NOTIFY lookChanged)
  Q_PROPERTY(bool striped MEMBER isStriped_ WRITE setStriped NOTIFY lookChanged)
  Q_PROPERTY(bool bold MEMBER isBold_ WRITE setBold NOTIFY lookChanged)
  // Of a monospaced one.
  Q_PROPERTY(double characterWidth READ characterWidth NOTIFY lookChanged)

 public:
  explicit RowsItem(QQuickItem* parent = nullptr);
  ~RowsItem() override;
  Q_DISABLE_COPY_MOVE(RowsItem)

  RowProvider* rows() const { return rows_; }

  void setRows(RowProvider* rows);
  void setDown(double down);
  void setAcross(double across);
  void setRowHeight(double height);
  void setFontSize(double size);
  void setStriped(bool striped);
  void setBold(bool bold);

  double characterWidth() const { return character_; }

  // Where the texts of the rows in view are, for the outline that turns into them.
  Q_INVOKABLE QList<QRectF> boxes();

 Q_SIGNALS:
  void rowsChanged();
  void placeChanged();
  void lookChanged();

 protected:
  void updatePolish() override;
  QSGNode* updatePaintNode(QSGNode* node, UpdatePaintNodeData* data) override;
  void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
  void itemChange(ItemChange change, const ItemChangeData& data) override;

 private:
  class Node;
  struct Layout;

  // A row whose text is laid out and waits for its node.
  struct Built {
    std::vector<Layout> layouts;
    std::vector<std::pair<QRectF, QColor>> swatches;
    std::vector<std::pair<QRectF, QImage>> pictures;
  };

  // What is known about a row that has a node.
  struct Row {
    double left = 0;  // the range that it was built for
    double right = 0;
    bool isStale = false;  // shows something old until it is built again
  };

  void readFonts();
  void rebuildAll();
  bool covers(const Row& row) const;
  RowMetrics metrics(double around) const;
  void build(qint64 index);
  QTextCharFormat formatOf(const TextStyle& style) const;

  QPointer<RowProvider> rows_;
  double down_ = 0;
  double across_ = 0;
  double rowHeight_ = 20;
  double fontSize_ = 13;
  bool isStriped_ = false;
  bool isBold_ = false;

  QFont mono_;
  QFont ui_;
  double character_ = 8;
  double monoAscent_ = 0;
  double monoHeight_ = 0;
  double uiHeight_ = 0;

  std::map<qint64, Row> known_;
  std::map<qint64, Built> built_;
  bool isAllNew_ = false;         // the nodes that are there are of no use any more
  std::vector<RowPiece> pieces_;  // kept, so that nothing is allocated for every row
};

}  // namespace peek
