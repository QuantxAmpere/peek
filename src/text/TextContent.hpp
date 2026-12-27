#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QObject>
#include <map>
#include <memory>

#include "blocks/RowProvider.hpp"
#include "core/JobPool.hpp"
#include "text/Highlighter.hpp"
#include "text/LineText.hpp"
#include "text/LineWrap.hpp"
#include "text/TextFile.hpp"

namespace peek {

// The lines of a text for a TextView. Finds out their colors while they are being looked at.
class TextContent : public RowProvider {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents have them")
  Q_PROPERTY(double longestLine READ longestLine NOTIFY countChanged)  // about, in characters
  // Longer lines go on in the next row. 0: they do not.
  Q_PROPERTY(int columns READ columns WRITE setColumns NOTIFY columnsChanged)

 public:
  explicit TextContent(JobPool& jobs, QObject* parent = nullptr) : RowProvider(parent), jobs_(jobs) {}

  const std::shared_ptr<const TextFile>& file() const { return file_; }

  // A longer version of the text that is there already keeps its colors.
  void setFile(std::shared_ptr<const TextFile> file);
  void setLanguage(const QByteArray& language, JobPriority priority);
  void setPriority(JobPriority priority);

  qint64 count() const override;
  qint64 numberOf(qint64 row) const override;

  qint64 largestNumber() const override { return file_ ? file_->lineCount() : 0; }

  int columns() const { return columns_; }

  void setColumns(int columns);

  Q_INVOKABLE double lineOf(double row) const;
  Q_INVOKABLE double rowOf(double line) const;

  void pieces(qint64 row, const RowMetrics& metrics, std::vector<RowPiece>& into) override;

  bool isWide() const override { return longestLine() > kWide; }

  double longestLine() const;

 Q_SIGNALS:
  void columnsChanged();
  void aboutToWrap();  // rows still are what they were
  void wrapped();

 private:
  static constexpr int kWide = 1000;                     // characters of a line that is not laid out as a whole
  static constexpr qint64 kBlock = 128;                  // lines that get their colors together
  static constexpr qint64 kAtOnce = qint64{256} * 1024;  // bytes that are wrapped within a frame

  void askFor(qint64 block);
  void findColors(qint64 block);
  void wrap();
  void setRows(LineRows rows);
  LineText lineText(qint64 line);
  void addPart(qint64 row, const RowMetrics& metrics, std::vector<RowPiece>& into);

  JobPool& jobs_;
  std::shared_ptr<const TextFile> file_;
  std::shared_ptr<const SyntaxTree> tree_;
  std::map<qint64, LineSpans> colors_;  // by block
  std::map<qint64, Job> coloring_;
  Job parsing_;
  Job wrapping_;
  LineRows rows_;  // empty: every line is a row
  int columns_ = 0;
};

}  // namespace peek
