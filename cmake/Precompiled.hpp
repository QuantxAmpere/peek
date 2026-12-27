// The large headers that many files need, as far as a library has them. Files still include what they use
// themselves.
#pragma once

#include <QObject>
#include <QString>
#include <QVariant>
#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#if __has_include(<QQuickItem>)
#include <QtQml/qqmlprivate.h>
#include <QQuickItem>
#include <QQuickWindow>
#endif
#if __has_include(<catch2/catch_test_macros.hpp>)
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#endif
