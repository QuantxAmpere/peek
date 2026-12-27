#include "viewers/other/BinaryDocument.hpp"

#include <QLocale>

#include "core/Format.hpp"

namespace peek {

using Qt::StringLiterals::operator""_s;

const ViewerType BinaryDocument::kType = {
    .name = "binary",
    .qml = QUrl(u"qrc:/qt/qml/Peek/Viewers/Other/BinaryView.qml"_s),
    .match = [](const FileInfo&) { return 0; },  // only when someone asks for it
    .create = [](const FileInfo& info, const Context& context) -> std::unique_ptr<Document> {
      return std::make_unique<BinaryDocument>(info, context);
    },
    .preload = Preload::kNever,
    .keys = KeyGroup::kDocument,
    .side = Side::kBinary,
};

BinaryDocument::BinaryDocument(const FileInfo& info, const Context& context)
    : Document(info), bytes_(context.jobs, info) {
  const auto size = static_cast<qint64>(info.stat.stx_size);
  setFacts(size < 1000 ? formatSize(size)
                       : u"%1 bytes · %2"_s.arg(QLocale().toString(size), formatSize(size)));
}

}  // namespace peek
