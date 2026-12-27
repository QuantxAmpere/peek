#pragma once

#include <QByteArrayView>
#include <optional>

#include "blocks/Ink.hpp"

namespace peek {

// The look of a capture of a highlight query, "keyword.function" for example. Nothing if it has none.
std::optional<TextStyle> styleOfCapture(QByteArrayView name);

}  // namespace peek
