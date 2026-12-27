#include "core/Settings.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

constexpr auto kFocusAfterOpen = "focusAfterOpen"_L1;
constexpr auto kAutoplay = "autoplay"_L1;
constexpr auto kVideoWaveform = "videoWaveform"_L1;
constexpr auto kAnimations = "animations"_L1;
constexpr auto kTerminal = "terminal"_L1;

}  // namespace

Settings::Settings(JobPool& jobs, const QString& path, QObject* parent) : QObject(parent), file_(jobs, path) {
  connect(&file_, &JsonFile::changedOutside, this, &Settings::changed);
  file_.watch();
}

QString Settings::focusAfterOpen() const {
  return file_.value(kFocusAfterOpen).toString() == "thunar"_L1 ? u"thunar"_s : u"program"_s;
}

bool Settings::autoplay() const {
  return file_.value(kAutoplay).toBool(true);
}

bool Settings::videoWaveform() const {
  return file_.value(kVideoWaveform).toBool(false);
}

bool Settings::animations() const {
  return file_.value(kAnimations).toBool(true);
}

QString Settings::terminal() const {
  const QString command = file_.value(kTerminal).toString().trimmed();
  return command.isEmpty() ? u"kitty --single-instance"_s : command;
}

void Settings::setFocusAfterOpen(const QString& target) {
  set(kFocusAfterOpen, target);
}

void Settings::setAutoplay(bool enabled) {
  set(kAutoplay, enabled);
}

void Settings::setVideoWaveform(bool enabled) {
  set(kVideoWaveform, enabled);
}

void Settings::setAnimations(bool enabled) {
  set(kAnimations, enabled);
}

void Settings::setTerminal(const QString& command) {
  set(kTerminal, command);
}

void Settings::set(QLatin1StringView key, const QJsonValue& value) {
  if (file_.value(key) == value) return;
  file_.setValue(key, value);
  Q_EMIT changed();
}

}  // namespace peek
