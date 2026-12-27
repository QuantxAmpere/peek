#pragma once

#include <QByteArrayView>

namespace peek {

// Whether a name comes before another one, as people expect it: "file 9" before "file 10", capitals make no
// difference. Works on the bytes, because sorting half a million names by the rules of a language takes
// seconds.
bool comesBefore(QByteArrayView first, QByteArrayView second);

}  // namespace peek
