#pragma once

#include <QByteArrayView>

#include "viewers/markdown/MarkdownBlock.hpp"

namespace peek {

// Reads Markdown as GitHub writes it.
MarkdownBlock parseMarkdown(QByteArrayView text);

}  // namespace peek
