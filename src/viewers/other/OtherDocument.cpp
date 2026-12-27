#include "viewers/other/OtherDocument.hpp"

#include "core/FileDetails.hpp"
#include "core/Format.hpp"
#include "shell/Launcher.hpp"

namespace peek {

using Qt::StringLiterals::operator""_s;

const ViewerType OtherDocument::kType = {
    .name = "other",
    .qml = QUrl(u"qrc:/qt/qml/Peek/Viewers/Other/OtherView.qml"_s),
    .match = [](const FileInfo&) { return 1; },
    .create = [](const FileInfo& info, const Context& context) -> std::unique_ptr<Document> {
      return std::make_unique<OtherDocument>(info, context);
    },
    .preload = Preload::kAlways,
    .keys = KeyGroup::kDocument,
    .side = Side::kBinary,
};

OtherDocument::OtherDocument(const FileInfo& info, const Context& context)
    : Document(info), jobs_(context.jobs), bytes_(context.jobs, info) {
  QString facts = kind();
  if (info.isRegular()) facts += u" · "_s + formatSize(info.stat.stx_size);
  setFacts(facts);
}

void OtherDocument::load(JobPriority priority) {
  reading_ = jobs_.run(
      priority, this, [info = info()](const std::stop_token&) { return describeFile(info); },
      [this](QVariantList details) {
        details_ = std::move(details);
        Q_EMIT loaded();
        setStage(Stage::kReady);
      });
}

void OtherDocument::activate() {
  reading_.setPriority(JobPriority::kInteractive);
  if (info().isFolder()) return;  // Return goes into it, if it comes from Thunar
  // The answer may have changed since the last time.
  asking_ = jobs_.run(
      JobPriority::kInteractive, this,
      [info = info()](const std::stop_token&) {
        const auto program = launcher::findProgram(info, {});
        return program ? program->name : QString();
      },
      [this](const QString& program) {
        program_ = program;
        Q_EMIT programChanged();
      });
}

QString OtherDocument::kind() const {
  if (info().isBrokenLink()) return u"Broken link"_s;
  const QString comment = info().mime.comment();
  return comment.isEmpty() ? u"File"_s : comment.first(1).toUpper() + comment.sliced(1);
}

QString OtherDocument::note() const {
  if (!info().isLocal()) return u"Only files on this computer have a preview."_s;
  if (info().problem && !info().isBrokenLink()) return errorSentence(info().problem->kind);
  return {};
}

}  // namespace peek
