#pragma once

#include <QByteArray>
#include <map>

#include "blocks/RowProvider.hpp"
#include "core/FileInfo.hpp"
#include "core/JobPool.hpp"

namespace peek {

// The bytes of a file as hex and as text, 16 in a row. Reads what is looked at and a bit around it, so the
// file can have any size.
class HexRows : public RowProvider {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents have them")
  Q_PROPERTY(int columns READ columns CONSTANT)  // characters in a row

 public:
  static constexpr qint64 kPerRow = 16;
  static constexpr qint64 kPageSize = qint64{64} * 1024;

  HexRows(JobPool& jobs, const FileInfo& info, QObject* parent = nullptr);

  int columns() const;

  qint64 count() const override { return (size_ + kPerRow - 1) / kPerRow; }

  void pieces(qint64 row, const RowMetrics& metrics, std::vector<RowPiece>& into) override;

  qint64 memoryCost() const { return static_cast<qint64>(pages_.size()) * kPageSize; }

 private:
  QByteArrayView bytes(qint64 row) const;  // empty if they are not there yet
  void askFor(qint64 page);
  void read(qint64 page);
  void take(qint64 page, QByteArray bytes);

  JobPool& jobs_;
  QByteArray path_;
  qint64 size_ = 0;
  int digits_ = 0;  // of an address
  QByteArray head_;
  std::map<qint64, QByteArray> pages_;
  std::map<qint64, Job> reading_;
};

}  // namespace peek
