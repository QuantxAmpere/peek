#pragma once

#include <QHash>
#include <QSet>
#include <memory>

#include "blocks/FlowSource.hpp"
#include "core/JobPool.hpp"
#include "viewers/markdown/MarkdownLayouter.hpp"

namespace peek {

// A Markdown document for a FlowItem: laid out again whenever the width, the size or the theme changes, and
// loads its pictures when they come into view.
class MarkdownSource : public FlowSource {
  Q_OBJECT

 public:
  MarkdownSource(JobPool& jobs, QByteArray folder, QObject* parent = nullptr);

  // The document, laid out with view().
  void set(std::shared_ptr<const MarkdownBlock> document, std::shared_ptr<const FlowLayout> layout);

  std::shared_ptr<const FlowLayout> layout() const override { return layout_; }

  QImage picture(const QString& source) override;

  void setView(double width, double scale);
  void toggle(int details);

  const MarkdownView& view() const { return view_; }

  // Makes layouters for jobs, with the fonts and colors of now.
  std::function<FlowLayout(const MarkdownBlock&, const std::stop_token&)> layouter() const;

  // Drops the pictures; they come back when they are looked at.
  void dropPictures() { pictures_.clear(); }

 private:
  void layOut();

  JobPool& jobs_;
  QByteArray folder_;  // where its pictures are, seen from there
  MarkdownView view_;
  std::shared_ptr<const MarkdownBlock> document_;
  std::shared_ptr<const FlowLayout> layout_;
  Job layingOut_;
  QHash<QString, QImage> pictures_;
  std::map<QString, Job> loading_;
};

}  // namespace peek
