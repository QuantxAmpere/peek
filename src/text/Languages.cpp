#include "text/Languages.hpp"

#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

struct Table {
  QHash<QString, QByteArray> extensions;
  QHash<QString, QByteArray> names;
  QHash<QString, QByteArray> programs;
  QHash<QString, QByteArray> languages;
};

Table readTable() {
  Table table;
  QFile file(u":/peek/text/languages.json"_s);
  if (!file.open(QIODevice::ReadOnly)) return table;
  const QJsonObject languages = QJsonDocument::fromJson(file.readAll()).object();
  for (auto language = languages.begin(); language != languages.end(); ++language) {
    const QByteArray name = language.key().toLatin1();
    table.languages.insert(language.key(), name);
    const auto read = [&](QLatin1StringView key, QHash<QString, QByteArray>& into) {
      const QJsonArray words = language.value().toObject().value(key).toArray();
      for (const auto& word : words)
        into.insert(word.toString(), name);
    };
    read("extensions"_L1, table.extensions);
    read("names"_L1, table.names);
    read("programs"_L1, table.programs);
  }
  return table;
}

const Table& table() {
  static const Table kTable = readTable();
  return kTable;
}

// "python3" of "#!/usr/bin/env -S python3 -u".
QString programOf(QByteArrayView firstLine) {
  if (!firstLine.startsWith("#!")) return {};
  const QList<QByteArray> words = firstLine.sliced(2).toByteArray().simplified().split(' ');
  QString program;
  for (const QByteArray& word : words) {
    program = QFileInfo(QString::fromUtf8(word)).fileName();
    if (program != "env"_L1 && !program.startsWith(u'-') && !program.contains(u'=')) break;
  }
  return program;
}

// "code.py" of "code.py.bak" and "code.py~".
QString original(QString name) {
  static const QSet<QString> kCopies = {u"backup"_s, u"bak"_s,  u"disabled"_s, u"dist"_s, u"example"_s,
                                        u"old"_s,    u"orig"_s, u"sample"_s,   u"save"_s};
  while (true) {
    const qsizetype dot = name.lastIndexOf(u'.');
    if (name.size() > 1 && name.endsWith(u'~'))
      name.chop(1);
    else if (dot > 0 && kCopies.contains(name.sliced(dot + 1).toLower()))
      name.truncate(dot);
    else
      return name;
  }
}

}  // namespace

QByteArray languageOf(const QString& name, QByteArrayView firstLine) {
  const Table& all = table();
  const QString fileName = original(name);
  if (const auto found = all.names.constFind(fileName); found != all.names.cend()) return *found;
  const QString extension = QFileInfo(fileName).suffix().toLower();
  if (const auto found = all.extensions.constFind(extension); found != all.extensions.cend()) return *found;
  // Dockerfile.dev, for example
  const QString stem = fileName.section(u'.', 0, 0);
  if (const auto found = all.names.constFind(stem); !stem.isEmpty() && found != all.names.cend())
    return *found;
  QString program = programOf(firstLine);
  if (const auto found = all.programs.constFind(program); found != all.programs.cend()) return *found;
  // python3.13, for example
  while (!program.isEmpty() && (program.back().isDigit() || program.back() == u'.'))
    program.chop(1);
  return all.programs.value(program);
}

QByteArray languageCalled(const QString& name) {
  static const QHash<QString, QByteArray> kOthers = {
      {u"c++"_s, "cpp"},        {u"c#"_s, "c_sharp"},
      {u"csharp"_s, "c_sharp"}, {u"shell"_s, "bash"},
      {u"console"_s, "bash"},   {u"docker"_s, "dockerfile"},
      {u"golang"_s, "go"},      {u"objc"_s, "c"},
      {u"openscad"_s, "c"},     {u"verilog"_s, "systemverilog"},
      {u"terraform"_s, "hcl"},  {u"qmljs"_s, "qmljs"}};
  const QString low = name.toLower();
  const Table& all = table();
  if (const auto found = all.languages.constFind(low); found != all.languages.cend()) return *found;
  if (const auto found = kOthers.constFind(low); found != kOthers.cend()) return *found;
  if (const auto found = all.programs.constFind(low); found != all.programs.cend()) return *found;
  return all.extensions.value(low);
}

}  // namespace peek
