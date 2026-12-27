#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QObject>
#include <QPointer>
#include <vector>

#include "blocks/RowProvider.hpp"

namespace peek {

// The numbers next to the rows of something else.
class RowNumbers : public RowProvider {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(peek::RowProvider* of READ of WRITE setOf NOTIFY ofChanged)
  Q_PROPERTY(double width MEMBER width_ WRITE setWidth NOTIFY widthChanged)
  Q_PROPERTY(bool code MEMBER isCode_ WRITE setCode NOTIFY widthChanged)  // on the background of code

 public:
  explicit RowNumbers(QObject* parent = nullptr) : RowProvider(parent) {}

  RowProvider* of() const { return of_; }

  void setOf(RowProvider* of);
  void setWidth(double width);
  void setCode(bool isCode);

  qint64 count() const override { return of_ ? of_->count() : 0; }

  void pieces(qint64 row, const RowMetrics& metrics, std::vector<RowPiece>& into) override;

 Q_SIGNALS:
  void ofChanged();
  void widthChanged();

 private:
  QPointer<RowProvider> of_;
  double width_ = 40;
  bool isCode_ = false;
};

}  // namespace peek
