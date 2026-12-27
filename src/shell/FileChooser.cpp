#include "shell/FileChooser.hpp"

#include <QtGui/private/qdesktopunixservices_p.h>
#include <QtGui/private/qguiapplication_p.h>
#include <qpa/qplatformintegration.h>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QGuiApplication>
#include <QRandomGenerator>
#include <QWindow>
#include <utility>

#include "core/FileUri.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

const QString kService = u"org.freedesktop.portal.Desktop"_s;
const QString kRequest = u"org.freedesktop.portal.Request"_s;
const QString kResponse = u"Response"_s;

// What the desktop calls the window that asks, so that the dialog lies in front of it.
QString nameOfWindow() {
  QWindow* window = QGuiApplication::focusWindow();
  auto* services =
      dynamic_cast<QDesktopUnixServices*>(QGuiApplicationPrivate::platformIntegration()->services());
  return window != nullptr && services != nullptr ? services->portalWindowIdentifier(window) : QString();
}

}  // namespace

FileChooser::~FileChooser() {
  if (request_.isEmpty()) return;
  stopListening();
  // Nobody waits for the answer any more, so the dialog goes away.
  QDBusConnection::sessionBus().send(
      QDBusMessage::createMethodCall(kService, request_, kRequest, u"Close"_s));
}

void FileChooser::save(const QString& title, const QByteArray& folder, const QString& name, Done done) {
  if (!request_.isEmpty()) return;
  done_ = std::move(done);
  QDBusConnection bus = QDBusConnection::sessionBus();
  if (!bus.isConnected()) {
    finish(Outcome::kMissing);
    return;
  }
  // The answer could come before the reply to the call, so its place is agreed on in advance.
  const QString token = u"peek%1"_s.arg(QRandomGenerator::global()->generate());
  request_ = u"/org/freedesktop/portal/desktop/request/%1/%2"_s.arg(
      bus.baseService().remove(0, 1).replace(u'.', u'_'), token);
  bus.connect(kService, request_, kRequest, kResponse, this, SLOT(answered(uint, QVariantMap)));

  auto call = QDBusMessage::createMethodCall(kService, u"/org/freedesktop/portal/desktop"_s,
                                             u"org.freedesktop.portal.FileChooser"_s, u"SaveFile"_s);
  // Paths end with a zero there.
  call << nameOfWindow() << title
       << QVariantMap{{u"handle_token"_s, token},
                      {u"current_name"_s, name},
                      {u"current_folder"_s, QByteArray(folder).append('\0')}};
  auto* watcher = new QDBusPendingCallWatcher(bus.asyncCall(call), this);
  connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher* reply) {
    reply->deleteLater();
    if (reply->isError() && !request_.isEmpty()) finish(Outcome::kMissing);
  });
}

void FileChooser::answered(uint response, const QVariantMap& results) {
  const QStringList uris = results.value(u"uris"_s).toStringList();
  const auto path = uris.isEmpty() ? std::nullopt : pathFromUri(uris.first().toUtf8());
  if (response == 0 && path)
    finish(Outcome::kChosen, *path);
  else
    finish(Outcome::kCancelled);
}

void FileChooser::finish(Outcome outcome, const QByteArray& path) {
  if (!request_.isEmpty()) stopListening();
  request_.clear();
  if (const Done done = std::exchange(done_, {})) done(outcome, path);
}

void FileChooser::stopListening() {
  QDBusConnection::sessionBus().disconnect(kService, request_, kRequest, kResponse, this,
                                           SLOT(answered(uint, QVariantMap)));
}

}  // namespace peek
