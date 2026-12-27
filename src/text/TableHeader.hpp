#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <vector>

#include "blocks/RowProvider.hpp"

namespace peek {

class TableContent;

// The one row with the names of the columns.
class TableHeader : public RowProvider {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Tables have them")

 public:
  explicit TableHeader(const TableContent& table) : table_(table) {}

  qint64 count() const override { return 1; }

  void pieces(qint64 row, const RowMetrics& metrics, std::vector<RowPiece>& into) override;

  qint64 numberOf(qint64 /*row*/) const override { return 0; }

  bool isWide() const override { return true; }

 private:
  const TableContent& table_;
};

}  // namespace peek
