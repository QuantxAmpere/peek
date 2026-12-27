#include "worker/ThreeMfReader.hpp"

#include <archive.h>
#include <archive_entry.h>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <charconv>
#include <memory>

#include "worker/Units.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

constexpr qint64 kMostBytes = qint64{3} << 30;
constexpr std::int64_t kMostTriangles = 30'000'000;
constexpr int kDeepest = 16;

struct CloseArchive {
  void operator()(archive* reader) const { archive_read_free(reader); }
};

std::string_view view(const QByteArray& bytes) {
  return {bytes.constData(), static_cast<std::size_t>(bytes.size())};
}

QByteArray bytes(std::string_view text) {
  return {text.data(), static_cast<qsizetype>(text.size())};
}

QByteArray withoutSlash(QByteArray name) {
  while (name.startsWith('/'))
    name.remove(0, 1);
  return name;
}

// "#RRGGBB" or "#RRGGBBAA"
QRgb readColor(std::string_view text) {
  if (!text.starts_with('#') || text.size() < 7) return 0;
  std::uint32_t value = 0;
  const auto [end, problem] = std::from_chars(text.data() + 1, text.data() + 7, value, 16);
  return problem == std::errc() && end == text.data() + 7 ? 0xff000000U | value : 0;
}

// Twelve numbers: the images of the axes, then the translation.
QMatrix4x4 readTransform(std::string_view text) {
  std::array<float, 12> numbers = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
  const char* at = text.data();
  const char* end = at + text.size();
  for (float& number : numbers) {
    while (at != end && (*at == ' ' || *at == '\n' || *at == '\t' || *at == '\r'))
      ++at;
    const auto [next, problem] = std::from_chars(at, end, number);
    if (problem != std::errc()) return {};
    at = next;
  }
  const auto& n = numbers;
  return {n[0], n[3], n[6], n[9], n[1], n[4], n[7], n[10], n[2], n[5], n[8], n[11], 0, 0, 0, 1};
}

QRgb pick(const std::vector<QRgb>& colors, int index) {
  return index >= 0 && index < std::ssize(colors) ? colors[static_cast<std::size_t>(index)] : 0;
}

}  // namespace

bool ThreeMfReader::unpack(const QByteArray& path) {
  const std::unique_ptr<archive, CloseArchive> reader(archive_read_new());
  archive_read_support_format_zip(reader.get());
  if (archive_read_open_filename(reader.get(), path.constData(), 1 << 20) != ARCHIVE_OK) return false;
  qint64 all = 0;
  archive_entry* entry = nullptr;
  while (archive_read_next_header(reader.get(), &entry) >= ARCHIVE_WARN) {
    const QByteArray name = withoutSlash(archive_entry_pathname(entry));
    if (!name.endsWith(".model") && !name.endsWith(".rels") && !name.endsWith("_settings.config")) continue;
    QByteArray content;
    const void* data = nullptr;
    std::size_t size = 0;
    la_int64_t offset = 0;
    while (archive_read_data_block(reader.get(), &data, &size, &offset) == ARCHIVE_OK) {
      all += static_cast<qint64>(size);
      if (all > kMostBytes) return false;
      content.append(static_cast<const char*>(data), static_cast<qsizetype>(size));
    }
    files_.insert(name, content);
  }
  return !files_.isEmpty();
}

QByteArray ThreeMfReader::mainModel() const {
  const QByteArray relations = files_.value("_rels/.rels");
  XmlTags tags(view(relations));
  while (tags.next()) {
    if (tags.name() == "Relationship" && tags.attribute("Type").ends_with("/3dmodel"))
      return withoutSlash(bytes(tags.attribute("Target")));
  }
  return "3D/3dmodel.model";
}

void ThreeMfReader::readTriangle(const XmlTags& tags, const Model& model, Object& object, int palette,
                                 int color) {
  const std::array<int, 3> corners = {tags.integer("v1"), tags.integer("v2"), tags.integer("v3")};
  const auto count = static_cast<int>(object.points.size());
  if (std::ranges::any_of(corners, [&](int corner) { return corner < 0 || corner >= count; })) return;
  object.triangles.push_back(corners);

  const int first = tags.integer("p1", color);
  const auto colors = model.palettes.find(tags.integer("pid", palette));
  if (first < 0 || colors == model.palettes.end()) {
    if (!object.colors.empty()) object.colors.push_back({});
    return;
  }
  object.colors.resize(object.triangles.size() - 1);
  object.colors.push_back({pick(colors->second, first), pick(colors->second, tags.integer("p2", first)),
                           pick(colors->second, tags.integer("p3", first))});
}

ThreeMfReader::Model ThreeMfReader::parse(const QByteArray& name, const QByteArray& xml) {
  Model model;
  Object* object = nullptr;
  std::vector<QRgb>* palette = nullptr;
  int objectPalette = -1;
  int objectColor = -1;
  XmlTags tags(view(xml));
  while (tags.next()) {
    const std::string_view tag = tags.name();
    if (tags.isEnd()) {
      if (tag == "object") object = nullptr;
      continue;
    }
    if (tag == "vertex" && object != nullptr) {
      object->points.emplace_back(static_cast<float>(tags.number("x")), static_cast<float>(tags.number("y")),
                                  static_cast<float>(tags.number("z")));
    } else if (tag == "triangle" && object != nullptr) {
      readTriangle(tags, model, *object, objectPalette, objectColor);
    } else if (tag == "object") {
      object = &model.objects[tags.integer("id")];
      objectPalette = tags.integer("pid");
      objectColor = tags.integer("pindex");
    } else if (tag == "component" && object != nullptr) {
      const QByteArray file = withoutSlash(bytes(tags.attributeOfAny("path")));
      object->parts.push_back({.file = file.isEmpty() ? name : file,
                               .id = tags.integer("objectid"),
                               .transform = readTransform(tags.attribute("transform"))});
    } else if (tag == "item") {
      const QByteArray file = withoutSlash(bytes(tags.attributeOfAny("path")));
      model.items.push_back({.file = file.isEmpty() ? name : file,
                             .id = tags.integer("objectid"),
                             .transform = readTransform(tags.attribute("transform"))});
    } else if (tag == "basematerials" || tag == "colorgroup") {
      palette = &model.palettes[tags.integer("id")];
    } else if (tag == "base" && palette != nullptr) {
      palette->push_back(readColor(tags.attribute("displaycolor")));
    } else if (tag == "color" && palette != nullptr) {
      palette->push_back(readColor(tags.attribute("color")));
    } else if (tag == "model") {
      model.unit = millimetersPer(tags.attribute("unit"));
    }
  }
  return model;
}

void ThreeMfReader::readSlicerSettings() {
  const QJsonObject project =
      QJsonDocument::fromJson(files_.value("Metadata/project_settings.config")).object();
  const QJsonArray colors = project.value("filament_colour"_L1).toArray();
  for (const auto& color : colors)
    filaments_.push_back(readColor(color.toString().toStdString()));

  const QByteArray settings = files_.value("Metadata/model_settings.config");
  XmlTags tags(view(settings));
  int object = 0;
  int part = 0;
  while (tags.next()) {
    if (tags.isEnd()) {
      if (tags.name() == "part") part = 0;
      if (tags.name() == "object") object = 0;
    } else if (tags.name() == "object") {
      object = tags.integer("id", 0);
      part = 0;
    } else if (tags.name() == "part") {
      part = tags.integer("id", 0);
      const std::string_view kind = tags.attribute("subtype");
      slicerParts_[{object, part}].isShape = kind.empty() || kind == "normal_part";
    } else if (tags.name() == "metadata" && object != 0 && tags.attribute("key") == "extruder") {
      slicerParts_[{object, part}].extruder = tags.integer("value", 0);
    }
  }
}

void ThreeMfReader::place(const Placed& item, const QMatrix4x4& parent, std::pair<int, int> path, int depth) {
  if (depth > kDeepest || triangles_ > kMostTriangles) return;
  if (!models_.contains(item.file)) models_.insert(item.file, parse(item.file, files_.value(item.file)));
  const Model& model = models_[item.file];
  const auto found = model.objects.find(item.id);
  if (found == model.objects.end()) return;
  const Object& object = found->second;
  const QMatrix4x4 transform = parent * item.transform;
  // A copy: reading another file below may move the models.
  const std::vector<Placed> parts = object.parts;

  const SlicerPart whole = slicerParts_.value({path.first, 0});
  const SlicerPart part = slicerParts_.value(path);
  if (!part.isShape) return;
  const QRgb filament = pick(filaments_, (part.extruder > 0 ? part.extruder : whole.extruder) - 1);
  if (!object.triangles.empty()) ++parts_;
  triangles_ += std::ssize(object.triangles);
  for (std::size_t i = 0; i < object.triangles.size(); ++i) {
    std::array<MeshBuilder::Corner, 3> corners;
    for (std::size_t j = 0; j < 3; ++j) {
      const QRgb own = object.colors.empty() ? 0 : object.colors[i][j];
      corners[j] = {
          .position = transform.map(object.points[static_cast<std::size_t>(object.triangles[i][j])]),
          .normal = {},
          .color = own != 0 ? own : filament};
    }
    // Mirrored, the corners go around the other way.
    if (transform.determinant() < 0) std::swap(corners[1], corners[2]);
    builder_.add(corners);
  }
  for (const Placed& each : parts)
    place(each, transform, {path.first, each.id}, depth + 1);
}

Result<Mesh> ThreeMfReader::read(const QByteArray& path) {
  ThreeMfReader reader;
  if (!reader.unpack(path))
    return std::unexpected(Error{.kind = Error::Kind::kBroken, .detail = u"The file cannot be unpacked."_s});
  reader.readSlicerSettings();
  const QByteArray name = reader.mainModel();
  reader.models_.insert(name, parse(name, reader.files_.value(name)));
  const std::vector<Placed> items = reader.models_[name].items;
  QMatrix4x4 scale;
  scale.scale(static_cast<float>(reader.models_[name].unit));
  for (const Placed& item : items)
    reader.place(item, scale, {item.id, 0}, 0);
  if (reader.triangles_ > kMostTriangles)
    return std::unexpected(Error{.kind = Error::Kind::kTooLarge, .detail = u"It has too many triangles."_s});
  std::optional<Mesh> mesh = reader.builder_.finish(reader.parts_);
  if (!mesh)
    return std::unexpected(Error{.kind = Error::Kind::kBroken, .detail = u"There are no triangles in it."_s});
  return *std::move(mesh);
}

}  // namespace peek
