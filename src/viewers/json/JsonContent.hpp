#pragma once

#include <QUrl>
#include <memory>

#include "blocks/RowProvider.hpp"
#include "core/JobPool.hpp"
#include "viewers/json/JsonRows.hpp"

namespace peek {

// The open rows of a JSON file for a RowsView.
class JsonContent : public RowProvider {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents have them")

 public:
  explicit JsonContent(JobPool& jobs, QObject* parent = nullptr) : RowProvider(parent), jobs_(jobs) {}

  const std::shared_ptr<const JsonRows>& rows() const { return rows_; }

  void setRows(std::shared_ptr<const JsonRows> rows);

  qint64 count() const override { return rows_ ? static_cast<qint64>(rows_->all().size()) : 0; }

  void pieces(qint64 index, const RowMetrics& metrics, std::vector<RowPiece>& into) override;

  // Opens or closes a row, or with `all` opens everything below. False if there is nothing in it.
  Q_INVOKABLE bool toggle(double at, bool all);
  // The address behind the text at this place, if it is one. `character` is the width of one.
  Q_INVOKABLE QUrl linkAt(double at, double x, double character) const;
  // The whole string, if it does not fit into its row.
  Q_INVOKABLE QString longTextAt(double at) const;

 private:
  const JsonRow* rowAt(double row) const;

  JobPool& jobs_;
  std::shared_ptr<const JsonRows> rows_;
  Job toggling_;
};

}  // namespace peek
