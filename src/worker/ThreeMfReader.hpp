#pragma once

#include <QByteArray>
#include <QColor>
#include <QHash>
#include <QMatrix4x4>
#include <QVector3D>
#include <array>
#include <optional>
#include <unordered_map>
#include <vector>

#include "core/Error.hpp"
#include "worker/MeshBuilder.hpp"
#include "worker/XmlTags.hpp"

namespace peek {

// Reads 3MF files. Assimp does as well, but not those whose objects are in files of their own, which is what
// OrcaSlicer and Bambu Studio write. Their colors of the filaments are used too.
class ThreeMfReader {
 public:
  static Result<Mesh> read(const QByteArray& path);

 private:
  using Colors = std::array<QRgb, 3>;

  // An object at some place: an item on the bed, or a part of another object.
  struct Placed {
    QByteArray file;
    int id = 0;
    QMatrix4x4 transform;
  };

  struct Object {
    std::vector<QVector3D> points;
    std::vector<std::array<int, 3>> triangles;
    std::vector<Colors> colors;  // as many as triangles, or none
    std::vector<Placed> parts;
    QRgb color = 0;
  };

  struct Model {
    double unit = 1;  // millimeters
    std::unordered_map<int, Object> objects;
    std::unordered_map<int, std::vector<QRgb>> palettes;
    std::vector<Placed> items;
  };

  // What the slicers write next to the model.
  struct SlicerPart {
    int extruder = 0;
    bool isShape = true;  // not something that only changes settings
  };

  bool unpack(const QByteArray& path);
  QByteArray mainModel() const;
  static Model parse(const QByteArray& name, const QByteArray& xml);
  static void readTriangle(const XmlTags& tags, const Model& model, Object& object, int palette, int color);
  void readSlicerSettings();
  void place(const Placed& item, const QMatrix4x4& parent, std::pair<int, int> path, int depth);

  QHash<QByteArray, QByteArray> files_;
  QHash<QByteArray, Model> models_;
  QHash<std::pair<int, int>, SlicerPart> slicerParts_;  // object and part; part 0 is the object itself
  std::vector<QRgb> filaments_;
  MeshBuilder builder_;
  std::int64_t parts_ = 0;
  std::int64_t triangles_ = 0;
};

}  // namespace peek
