#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <vector>

#include "blocks/RowProvider.hpp"

namespace peek {

class EntryRows;

// The one row with the names of the columns.
class EntryHeader : public RowProvider {
  Q_OBJECT
  QML_ANONYMOUS

 public:
  explicit EntryHeader(const EntryRows& rows) : rows_(rows) {}

  qint64 count() const override { return 1; }

  void pieces(qint64 row, const RowMetrics& metrics, std::vector<RowPiece>& into) override;

 private:
  const EntryRows& rows_;
};

}  // namespace peek
