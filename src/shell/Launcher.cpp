#include "shell/Launcher.hpp"

#include <gio/gdesktopappinfo.h>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <array>
#include <memory>
#include <vector>

#include "core/FileUri.hpp"

namespace peek::launcher {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

struct GFree {
  void operator()(void* pointer) const { g_free(pointer); }
};

struct GUnref {
  void operator()(void* object) const { g_object_unref(object); }
};

struct StrvFree {
  void operator()(char** list) const { g_strfreev(list); }
};

template <typename T>
using GObjectPointer = std::unique_ptr<T, GUnref>;

QByteArrayList splitCommand(const QByteArray& line) {
  int count = 0;
  char** words = nullptr;
  if (g_shell_parse_argv(line.constData(), &count, &words, nullptr) == FALSE) return {};
  const std::unique_ptr<char*, StrvFree> owner(words);
  QByteArrayList list;
  for (int i = 0; i < count; ++i)
    list.append(owner.get()[i]);
  return list;
}

Program editor(const FileInfo& info, const QString& terminal) {
  for (const char* variable : {"VISUAL", "EDITOR"}) {
    QByteArrayList command = splitCommand(qgetenv(variable));
    if (command.isEmpty()) continue;
    const QString name = QFileInfo(QFile::decodeName(command.first())).fileName();
    command.append(info.path);
    return {.name = name, .command = inTerminal(terminal, command)};
  }
  return {.name = u"Neovim"_s, .command = inTerminal(terminal, {"nvim", info.path})};
}

bool hasSystemd() {
  return !QStandardPaths::findExecutable(u"systemd-run"_s).isEmpty() && QFile::exists(qEnvironmentVariable("XDG_RUNTIME_DIR") + u"/systemd/private"_s);
}

// The program of a desktop file, with the file in its command.
Result<Program> programOf(GAppInfo* app, const FileInfo& info, const QString& terminal) {
  GDesktopAppInfo* desktop = G_DESKTOP_APP_INFO(app);
  const QString name = QString::fromUtf8(g_app_info_get_display_name(app));
  const std::unique_ptr<char, GFree> exec(g_desktop_app_info_get_string(desktop, "Exec"));
  QByteArrayList command = expandExec(exec.get(), info, name);
  if (command.isEmpty()) {
    return std::unexpected(Error{.kind = Error::Kind::kUnsupported, .detail = u"%1 cannot be started"_s.arg(name)});
  }
  if (g_desktop_app_info_get_boolean(desktop, "Terminal") != FALSE) command = inTerminal(terminal, command);
  return Program{.name = name, .command = command};
}

// The program that is set for plain text, whatever the file itself is.
Result<Program> findEditor(const FileInfo& info, const QString& terminal) {
  const GObjectPointer<GAppInfo> app(g_app_info_get_default_for_type("text/plain", FALSE));
  if (app == nullptr || !G_IS_DESKTOP_APP_INFO(app.get())) return editor(info, terminal);
  return programOf(app.get(), info, terminal);
}

bool isWebPage(const FileInfo& info) {
  return info.mime.inherits(u"text/html"_s) || info.mime.inherits(u"application/xhtml+xml"_s);
}

}  // namespace

Result<Program> findProgram(const FileInfo& info, const QString& terminal, OpenAs as) {
  if (as == OpenAs::kText && !isWebPage(info)) return findEditor(info, terminal);
  const GObjectPointer<GFile> file(g_file_new_for_uri(info.uri.constData()));
  const GObjectPointer<GAppInfo> app(g_file_query_default_handler(file.get(), nullptr, nullptr));
  if (app == nullptr || !G_IS_DESKTOP_APP_INFO(app.get())) {
    if (info.isRegular() && info.mime.inherits(u"text/plain"_s)) return editor(info, terminal);
    return std::unexpected(Error{.kind = Error::Kind::kUnsupported, .detail = u"No program is set for this kind of file"_s});
  }
  return programOf(app.get(), info, terminal);
}

Result<void> openLink(const QUrl& url) {
  const QByteArray scheme = url.scheme().toLatin1();
  if (scheme != "https" && scheme != "http" && scheme != "mailto") {
    return std::unexpected(Error{.kind = Error::Kind::kUnsupported, .detail = u"peek does not open %1 links"_s.arg(url.scheme())});
  }
  const GObjectPointer<GAppInfo> app(g_app_info_get_default_for_uri_scheme(scheme.constData()));
  if (app == nullptr || !G_IS_DESKTOP_APP_INFO(app.get())) return std::unexpected(Error{.kind = Error::Kind::kUnsupported, .detail = u"No program is set for links"_s});
  FileInfo link;
  link.uri = url.toEncoded();
  const auto program = programOf(app.get(), link, {});
  if (!program) return std::unexpected(program.error());
  return start(*program);
}

Result<void> start(const Program& program) {
  QByteArrayList command = program.command;
  if (hasSystemd()) command = QByteArrayList{"systemd-run", "--user", "--scope", "--collect", "--quiet", "--"} + command;

  // Not QProcess, which only knows arguments that are text.
  QByteArrayList environment;
  for (const QString& variable : cleanEnvironment(QProcessEnvironment::systemEnvironment()).toStringList()) {
    environment.append(QFile::encodeName(variable));
  }
  const auto pointers = [](QByteArrayList& list) {
    std::vector<char*> result;
    for (QByteArray& entry : list)
      result.push_back(entry.data());
    result.push_back(nullptr);
    return result;
  };
  constexpr auto kFlags = static_cast<GSpawnFlags>(G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL);
  GError* error = nullptr;
  const bool started = g_spawn_async(QFile::encodeName(QDir::homePath()).constData(), pointers(command).data(), pointers(environment).data(), kFlags, nullptr, nullptr, nullptr, &error) != FALSE;
  if (started) return {};
  const QString reason = QString::fromUtf8(error->message);
  g_error_free(error);
  return std::unexpected(Error{.kind = Error::Kind::kInternal, .detail = u"%1 could not be started: %2"_s.arg(program.name, reason)});
}

QByteArrayList expandExec(const QByteArray& exec, const FileInfo& info, const QString& name) {
  const QByteArray path = info.isLocal() ? info.path : info.uri;
  QByteArrayList command;
  bool hasFile = false;
  for (const QByteArray& word : splitCommand(exec)) {
    if (word == "%i") continue;
    QByteArray expanded;
    for (qsizetype i = 0; i < word.size(); ++i) {
      if (word.at(i) != '%' || i + 1 == word.size()) {
        expanded += word.at(i);
        continue;
      }
      const char code = word.at(++i);
      if (code == 'f' || code == 'F') expanded += path;
      if (code == 'u' || code == 'U') expanded += info.uri;
      if (code == 'c') expanded += name.toUtf8();
      if (code == '%') expanded += '%';
      hasFile = hasFile || QByteArrayView("fFuU").contains(code);
    }
    command.append(expanded);
  }
  if (!command.isEmpty() && !hasFile) command.append(path);
  return command;
}

QByteArrayList inTerminal(const QString& terminal, const QByteArrayList& command) {
  return splitCommand(QFile::encodeName(terminal)) + command;
}

QProcessEnvironment cleanEnvironment(QProcessEnvironment environment) {
  constexpr std::array kLists = {"GSETTINGS_SCHEMA_DIR"_L1, "QT_PLUGIN_PATH"_L1, "NIXPKGS_QT6_QML_IMPORT_PATH"_L1, "QML_IMPORT_PATH"_L1};
  for (const QString variable : kLists) {
    // The session itself only has profiles in here, such as /run/current-system/sw/lib/qt-6/plugins.
    QStringList entries = environment.value(variable).split(u':', Qt::SkipEmptyParts);
    entries.removeIf([](const QString& entry) { return entry.startsWith("/nix/store/"_L1); });
    if (entries.isEmpty()) {
      environment.remove(variable);
    } else {
      environment.insert(variable, entries.join(u':'));
    }
  }
  environment.remove(u"PEEK_GRAMMARS"_s);
  return environment;
}

}  // namespace peek::launcher
