#include "worker/AssimpReader.hpp"

#include <assimp/config.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <assimp/Importer.hpp>
#include <cmath>
#include <vector>

#include "worker/MeshBuilder.hpp"
#include "worker/Units.hpp"
#include "worker/XmlTags.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

constexpr int kLargestPicture = 1024;  // only the corners of the triangles take their colors from it

// Millimeters per unit of the file.
double unitOf(const aiScene& scene, const QByteArray& path, const QString& suffix) {
  if (suffix == u"gltf" || suffix == u"glb" || suffix == u"dae")
    return 1000;  // assimp converts the last one to meters
  if (suffix == u"fbx") {
    // In centimeters.
    float number = 1;
    double exact = 1;
    if (scene.mMetaData != nullptr && scene.mMetaData->Get("UnitScaleFactor", number))
      exact = static_cast<double>(number);
    else if (scene.mMetaData != nullptr)
      scene.mMetaData->Get("UnitScaleFactor", exact);
    return std::isfinite(exact) && exact > 0 ? exact * 10 : 10;
  }
  if (suffix == u"amf") {
    QFile file(QFile::decodeName(path));
    if (!file.open(QIODevice::ReadOnly)) return 1;
    const QByteArray head = file.read(4096);
    XmlTags tags({head.constData(), static_cast<std::size_t>(head.size())});
    while (tags.next()) {
      if (tags.name() == "amf") return millimetersPer(tags.attribute("unit"));
    }
  }
  return 1;
}

// Assimp turns these so that Y is up.
bool hasYUp(const QString& suffix) {
  return suffix == u"gltf" || suffix == u"glb" || suffix == u"fbx" || suffix == u"dae";
}

aiMatrix4x4 placementOf(double unit, bool isTurned) {
  const auto scale = static_cast<ai_real>(unit);
  if (!isTurned) return {scale, 0, 0, 0, 0, scale, 0, 0, 0, 0, scale, 0, 0, 0, 0, 1};
  // What is ahead of the viewer goes to the back.
  return {scale, 0, 0, 0, 0, 0, -scale, 0, 0, scale, 0, 0, 0, 0, 0, 1};
}

QImage smaller(const QImage& image) {
  if (image.isNull()) return {};
  const bool isLarge = image.width() > kLargestPicture || image.height() > kLargestPicture;
  return (isLarge
              ? image.scaled(kLargestPicture, kLargestPicture, Qt::KeepAspectRatio, Qt::SmoothTransformation)
              : image)
      .convertToFormat(QImage::Format_ARGB32);
}

struct Material {
  bool hasColor = false;
  QColor color = Qt::white;
  QImage picture;
};

class SceneReader {
 public:
  SceneReader(const aiScene& scene, const QDir& folder, const aiMatrix4x4& placement)
      : scene_(scene), folder_(folder), placement_(placement) {}

  std::optional<Mesh> read() {
    for (unsigned int i = 0; i < scene_.mNumMaterials; ++i)
      materials_.push_back(readMaterial(*scene_.mMaterials[i]));
    visit(*scene_.mRootNode, placement_);
    return builder_.finish(parts_);
  }

 private:
  QImage readPicture(const aiString& path) const {
    if (const aiTexture* inside = scene_.GetEmbeddedTexture(path.C_Str())) {
      const auto* data = reinterpret_cast<const uchar*>(inside->pcData);
      if (inside->mHeight == 0) return smaller(QImage::fromData(data, static_cast<int>(inside->mWidth)));
      const QImage raw(data, static_cast<int>(inside->mWidth), static_cast<int>(inside->mHeight),
                       QImage::Format_ARGB32);
      return smaller(raw.copy());
    }
    // Only from where the model is, and what is below it.
    const QString name = QDir::cleanPath(QString::fromUtf8(path.C_Str()).replace(u'\\', u'/'));
    if (QDir::isAbsolutePath(name) || name.startsWith(u".."_s)) return {};
    QImageReader reader(folder_.filePath(name));
    reader.setAutoTransform(true);
    return smaller(reader.read());
  }

  Material readMaterial(const aiMaterial& from) const {
    Material material;
    aiColor4D color;
    aiString name;
    from.Get(AI_MATKEY_NAME, name);
    if (from.Get(AI_MATKEY_BASE_COLOR, color) == AI_SUCCESS ||
        from.Get(AI_MATKEY_COLOR_DIFFUSE, color) == AI_SUCCESS) {
      const auto limited = [](float value) {
        return std::isfinite(value) ? std::clamp(value, 0.0F, 1.0F) : 1.0F;
      };
      material.color = QColor::fromRgbF(limited(color.r), limited(color.g), limited(color.b));
      // Assimp makes up a gray one for files without any.
      const bool isMadeUp = color.r == color.g && color.g == color.b && std::abs(color.r - 0.6F) < 0.001F;
      material.hasColor = !isMadeUp && name != aiString(AI_DEFAULT_MATERIAL_NAME);
    }
    aiString path;
    if (from.GetTexture(aiTextureType_BASE_COLOR, 0, &path) == AI_SUCCESS ||
        from.GetTexture(aiTextureType_DIFFUSE, 0, &path) == AI_SUCCESS)
      material.picture = readPicture(path);
    return material;
  }

  static QRgb colorAt(const aiMesh& mesh, const Material& material, unsigned int index) {
    if (mesh.HasVertexColors(0)) {
      const aiColor4D& color = mesh.mColors[0][index];
      const auto part = [](float value) {
        return static_cast<int>(
            std::lround(std::clamp(std::isfinite(value) ? value : 0.0F, 0.0F, 1.0F) * 255));
      };
      return qRgb(part(color.r), part(color.g), part(color.b));
    }
    if (material.picture.isNull() || !mesh.HasTextureCoords(0))
      return material.hasColor ? material.color.rgb() : 0;
    const aiVector3D& at = mesh.mTextureCoords[0][index];
    if (!std::isfinite(at.x) || !std::isfinite(at.y)) return material.color.rgb();
    const auto place = [](float part, int size) {
      return std::clamp(static_cast<int>((part - std::floor(part)) * static_cast<float>(size)), 0, size - 1);
    };
    const QRgb pixel = material.picture.pixel(place(at.x, material.picture.width()),
                                              place(1 - at.y, material.picture.height()));
    const auto product = [](int one, int other) { return one * other / 255; };
    return qRgb(product(qRed(pixel), material.color.red()), product(qGreen(pixel), material.color.green()),
                product(qBlue(pixel), material.color.blue()));
  }

  void visit(const aiNode& node, const aiMatrix4x4& parent) {
    const aiMatrix4x4 matrix = parent * node.mTransformation;
    for (unsigned int i = 0; i < node.mNumMeshes; ++i)
      add(*scene_.mMeshes[node.mMeshes[i]], matrix);
    for (unsigned int i = 0; i < node.mNumChildren; ++i)
      visit(*node.mChildren[i], matrix);
  }

  void add(const aiMesh& mesh, const aiMatrix4x4& matrix) {
    if ((mesh.mPrimitiveTypes & aiPrimitiveType_TRIANGLE) == 0) return;
    ++parts_;
    const aiMatrix3x3 turn = aiMatrix3x3(matrix).Inverse().Transpose();
    const Material& material = materials_[mesh.mMaterialIndex];
    for (unsigned int i = 0; i < mesh.mNumFaces; ++i) {
      const aiFace& face = mesh.mFaces[i];
      if (face.mNumIndices != 3) continue;
      std::array<MeshBuilder::Corner, 3> corners;
      for (unsigned int j = 0; j < 3; ++j) {
        const unsigned int index = face.mIndices[j];
        const aiVector3D at = matrix * mesh.mVertices[index];
        const aiVector3D normal = mesh.HasNormals() ? turn * mesh.mNormals[index] : aiVector3D();
        corners[j] = {.position = {at.x, at.y, at.z},
                      .normal = {normal.x, normal.y, normal.z},
                      .color = colorAt(mesh, material, index)};
      }
      builder_.add(corners);
    }
  }

  const aiScene& scene_;
  QDir folder_;
  aiMatrix4x4 placement_;
  std::vector<Material> materials_;
  MeshBuilder builder_;
  std::int64_t parts_ = 0;
};

}  // namespace

Result<Mesh> readWithAssimp(const QByteArray& path) {
  Assimp::Importer importer;
  importer.SetPropertyInteger(AI_CONFIG_PP_SBP_REMOVE, aiPrimitiveType_POINT | aiPrimitiveType_LINE);
  const aiScene* scene = importer.ReadFile(path.constData(), aiProcess_Triangulate | aiProcess_SortByPType);
  if (scene == nullptr || scene->mRootNode == nullptr)
    return std::unexpected(
        Error{.kind = Error::Kind::kBroken, .detail = QString::fromUtf8(importer.GetErrorString())});

  const QFileInfo file(QFile::decodeName(path));
  const QString suffix = file.suffix().toLower();
  const aiMatrix4x4 placement = placementOf(unitOf(*scene, path, suffix), hasYUp(suffix));
  std::optional<Mesh> mesh = SceneReader(*scene, file.dir(), placement).read();
  if (!mesh)
    return std::unexpected(Error{.kind = Error::Kind::kBroken, .detail = u"There are no triangles in it."_s});
  return *std::move(mesh);
}

}  // namespace peek
