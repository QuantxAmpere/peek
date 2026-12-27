#include "theme/Theme.hpp"

#include <QEvent>
#include <QFile>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QPalette>
#include <QStandardPaths>
#include <chrono>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;
using std::chrono_literals::operator""ms;

constexpr auto kSettle = 40ms;

Theme*& instanceSlot() {
  static Theme* instance = nullptr;
  return instance;
}

QString configFolder(const QString& name) {
  return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u'/' + name;
}

QStringList kittyFiles() {
  return {configFolder(u"system-theme/current/kitty-theme.conf"_s),
          configFolder(u"kitty/current-theme.conf"_s)};
}

// themez writes it for the programs of KDE.
QString schemeFile() {
  return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
         u"/color-schemes/themez.colors"_s;
}

std::optional<SchemeColors> readScheme() {
  QFile file(schemeFile());
  if (!file.open(QIODevice::ReadOnly)) return std::nullopt;
  return SchemeColors::parse(file.readAll());
}

std::optional<KittyColors> readKittyFiles() {
  for (const QString& path : kittyFiles()) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) continue;
    if (auto colors = KittyColors::parse(file.readAll())) return colors;
  }
  return std::nullopt;
}

Palette::Desktop desktopColors() {
  const QPalette palette = QGuiApplication::palette();
  return {.window = palette.color(QPalette::Active, QPalette::Window),
          .windowText = palette.color(QPalette::Active, QPalette::WindowText),
          .highlight = palette.color(QPalette::Active, QPalette::Highlight),
          .highlightedText = palette.color(QPalette::Active, QPalette::HighlightedText)};
}

}  // namespace

Theme::Theme(JobPool& jobs, QObject* parent) : QObject(parent), jobs_(jobs), files_(readThemeFiles()) {
  settleTimer_.setSingleShot(true);
  settleTimer_.setInterval(kSettle);
  connect(&settleTimer_, &QTimer::timeout, this, &Theme::readFiles);
  watchFiles();
  connect(&watcher_, &QFileSystemWatcher::directoryChanged, this, [this] { settleTimer_.start(); });
  connect(&watcher_, &QFileSystemWatcher::fileChanged, this, [this] { settleTimer_.start(); });
  qGuiApp->installEventFilter(this);

  fade_.setStartValue(0.0);
  fade_.setEndValue(1.0);
  fade_.setEasingCurve(QEasingCurve::OutCubic);
  connect(&fade_, &QVariantAnimation::valueChanged, this, [this](const QVariant& progress) {
    shown_ = Palette::mix(from_, to_, progress.toDouble());
    Q_EMIT changed();
  });
  update(false);
}

Theme* Theme::instance() {
  return instanceSlot();
}

Theme* Theme::create(QQmlEngine* /*engine*/, QJSEngine* /*scriptEngine*/) {
  QJSEngine::setObjectOwnership(instanceSlot(), QJSEngine::CppOwnership);
  return instanceSlot();
}

void Theme::setInstance(Theme* instance) {
  instanceSlot() = instance;
}

QColor Theme::code(int index) const {
  return shown_.code.at(static_cast<std::size_t>(index));
}

bool Theme::eventFilter(QObject* watched, QEvent* event) {
  const bool isTheme =
      event->type() == QEvent::ApplicationPaletteChange || event->type() == QEvent::ApplicationFontChange;
  if (isTheme && watched == qGuiApp) settleTimer_.start();
  return QObject::eventFilter(watched, event);
}

void Theme::update(bool fade) {
  const Palette::Desktop desktop = desktopColors();
  const bool isDark = desktop.window.lightnessF() < 0.5F;
  const Palette next =
      Palette::make(desktop, files_.kitty.value_or(KittyColors::gruvbox(isDark)), files_.scheme);
  if (next != to_) {
    fade_.stop();
    from_ = shown_;
    to_ = next;
    if (fade && fade_.duration() > 0) {
      fade_.start();
    } else {
      shown_ = to_;
      Q_EMIT changed();
    }
  }

  const QFont ui = QGuiApplication::font();
  QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
  if (files_.kitty && QFontDatabase::hasFamily(files_.kitty->fontFamily)) {
    mono.setFamily(files_.kitty->fontFamily);
    if (!files_.kitty->fontStyle.isEmpty()) mono.setStyleName(files_.kitty->fontStyle);
  }
  if (ui == fontUi_ && mono == fontMono_) return;
  fontUi_ = ui;
  fontMono_ = mono;
  Q_EMIT fontsChanged();
}

Theme::Files Theme::readThemeFiles() {
  return {.kitty = readKittyFiles(), .scheme = readScheme()};
}

void Theme::watchFiles() {
  // Kitty's file gets replaced, so the folders are watched, and the ones above, because `current` may be a
  // link that moves. The scheme is written in place, which only shows on the file itself.
  for (const QString& path : {configFolder(u"system-theme"_s), configFolder(u"system-theme/current"_s),
                              configFolder(u"kitty"_s), schemeFile()}) {
    if (QFile::exists(path)) watcher_.addPath(path);
  }
}

void Theme::readFiles() {
  reading_ = jobs_.run(
      JobPriority::kInteractive, this, [](const std::stop_token&) { return readThemeFiles(); },
      [this](Files files) {
        watchFiles();
        files_ = std::move(files);
        update(true);
      });
}

}  // namespace peek
