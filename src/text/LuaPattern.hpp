#pragma once

#include <QByteArrayView>
#include <QRegularExpression>

namespace peek {

// A pattern of Lua as a regular expression. The queries of nvim-treesitter are full of them.
QRegularExpression fromLuaPattern(QByteArrayView pattern);

}  // namespace peek
