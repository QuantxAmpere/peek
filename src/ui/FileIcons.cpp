#include "ui/FileIcons.hpp"

#include <QEvent>
#include <QGuiApplication>
#include <QIcon>
#include <QMimeDatabase>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

FileIcons*& instanceSlot() {
  static FileIcons* instance = nullptr;
  return instance;
}

}  // namespace

FileIcons::FileIcons(JobPool& jobs, QObject* parent) : QObject(parent), jobs_(jobs) {
  instanceSlot() = this;
  qGuiApp->installEventFilter(this);
}

// Windows hear about a new theme for icons, the application does not.
bool FileIcons::eventFilter(QObject* watched, QEvent* event) {
  if (event->type() == QEvent::ThemeChange && QIcon::themeName() != themeName_) Q_EMIT ready();
  return QObject::eventFilter(watched, event);
}

FileIcons* FileIcons::instance() {
  return instanceSlot();
}

QImage FileIcons::find(const QString& mimeType, int size) {
  checkTheme();
  const std::pair key(mimeType, size);
  const auto known = images_.constFind(key);
  if (known != images_.cend()) return *known;
  images_.insert(key, {});  // on its way

  using Drawn = std::pair<std::shared_ptr<const IconTheme>, QImage>;
  drawing_.push_back(jobs_.run(
      JobPriority::kInteractive, this,
      [mimeType, size, theme = theme_, name = themeName_](const std::stop_token&) mutable {
        if (!theme) theme = std::make_shared<const IconTheme>(name, IconTheme::systemFolders());
        const QMimeType type = QMimeDatabase().mimeTypeForName(mimeType);
        const QStringList names = {type.iconName(), type.genericIconName(), u"text-x-generic"_s, u"unknown"_s};
        QImage image = theme->render(names, size);
        return Drawn(std::move(theme), std::move(image));
      },
      [this, key](const Drawn& drawn) {
        theme_ = drawn.first;
        images_.insert(key, drawn.second);
        Q_EMIT ready();
      }));
  return {};
}

void FileIcons::checkTheme() {
  const QString name = QIcon::themeName();
  if (name == themeName_) return;
  themeName_ = name;
  theme_.reset();
  images_.clear();
  drawing_.clear();
}

}  // namespace peek
