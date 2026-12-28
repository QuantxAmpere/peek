#include "core/Settings.hpp"

#include <algorithm>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

constexpr auto kFocusAfterOpen = "focusAfterOpen"_L1;
constexpr auto kHideThunar = "hideThunar"_L1;
constexpr auto kBringThunarBack = "bringThunarBack"_L1;
constexpr auto kAutoplay = "autoplay"_L1;
constexpr auto kVideoWaveform = "videoWaveform"_L1;
constexpr auto kWrapLines = "wrapLines"_L1;
constexpr auto kAnimations = "animations"_L1;
constexpr auto kStepAnimation = "stepAnimation"_L1;
constexpr auto kTerminal = "terminal"_L1;
constexpr auto kTextSize = "textSize"_L1;
constexpr auto kBinaryTextSize = "binaryTextSize"_L1;
constexpr auto kRememberZoom = "rememberZoom"_L1;

constexpr int kDefaultTextSize = 13;

}  // namespace

Settings::Settings(JobPool& jobs, const QString& path, QObject* parent) : QObject(parent), file_(jobs, path) {
  connect(&file_, &JsonFile::changedOutside, this, &Settings::changed);
  file_.watch();
}

QString Settings::focusAfterOpen() const {
  return file_.value(kFocusAfterOpen).toString() == "thunar"_L1 ? u"thunar"_s : u"program"_s;
}

bool Settings::hideThunar() const {
  return file_.value(kHideThunar).toBool(false);
}

bool Settings::bringThunarBack() const {
  return hideThunar() && file_.value(kBringThunarBack).toBool(false);
}

bool Settings::autoplay() const {
  return file_.value(kAutoplay).toBool(true);
}

bool Settings::wrapLines() const {
  return file_.value(kWrapLines).toBool(false);
}

bool Settings::videoWaveform() const {
  return file_.value(kVideoWaveform).toBool(false);
}

bool Settings::animations() const {
  return file_.value(kAnimations).toBool(true);
}

QString Settings::stepAnimation() const {
  return file_.value(kStepAnimation).toString() == "plane"_L1 ? u"plane"_s : u"points"_s;
}

QString Settings::terminal() const {
  const QString command = file_.value(kTerminal).toString().trimmed();
  return command.isEmpty() ? u"kitty --single-instance"_s : command;
}

int Settings::textSize() const {
  return size(kTextSize);
}

int Settings::binaryTextSize() const {
  return size(kBinaryTextSize);
}

bool Settings::rememberZoom() const {
  return file_.value(kRememberZoom).toBool(true);
}

void Settings::setFocusAfterOpen(const QString& target) {
  set(kFocusAfterOpen, target);
}

void Settings::setHideThunar(bool enabled) {
  set(kHideThunar, enabled);
}

void Settings::setBringThunarBack(bool enabled) {
  set(kBringThunarBack, enabled);
}

void Settings::setAutoplay(bool enabled) {
  set(kAutoplay, enabled);
}

void Settings::setWrapLines(bool enabled) {
  set(kWrapLines, enabled);
}

void Settings::setVideoWaveform(bool enabled) {
  set(kVideoWaveform, enabled);
}

void Settings::setAnimations(bool enabled) {
  set(kAnimations, enabled);
}

void Settings::setStepAnimation(const QString& kind) {
  set(kStepAnimation, kind);
}

void Settings::setTerminal(const QString& command) {
  set(kTerminal, command);
}

void Settings::setTextSize(int pixels) {
  set(kTextSize, std::clamp(pixels, kSmallestText, kLargestText));
}

void Settings::setBinaryTextSize(int pixels) {
  set(kBinaryTextSize, std::clamp(pixels, kSmallestText, kLargestText));
}

void Settings::setRememberZoom(bool enabled) {
  set(kRememberZoom, enabled);
}

int Settings::size(QLatin1StringView key) const {
  return std::clamp(file_.value(key).toInt(kDefaultTextSize), kSmallestText, kLargestText);
}

void Settings::set(QLatin1StringView key, const QJsonValue& value) {
  if (file_.value(key) == value) return;
  file_.setValue(key, value);
  Q_EMIT changed();
}

}  // namespace peek
