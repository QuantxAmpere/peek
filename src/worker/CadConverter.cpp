#include "worker/CadConverter.hpp"

#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepBndLib.hxx>
#include <BRepMesh_IncrementalMesh.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <GCPnts_AbscissaPoint.hxx>
#include <GCPnts_TangentialDeflection.hxx>
#include <QFile>
#include <RWMesh_FaceIterator.hxx>
#include <Standard_Failure.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedDataMapOfShapeListOfShape.hxx>
#include <TopoDS.hxx>
#include <XCAFDoc_ShapeTool.hxx>
#include <XCAFPrs_DocumentExplorer.hxx>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <unordered_map>
#include <vector>

#include "mesh/MeshFile.hpp"
#include "worker/CadFile.hpp"
#include "worker/MeshBuilder.hpp"
#include "worker/Output.hpp"

namespace peek {
namespace {

using Clock = std::chrono::steady_clock;
using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;
using std::chrono_literals::operator""ms;

constexpr double kAngle = 0.35;           // between two triangles, radians
constexpr double kAngleOfEdges = 0.2;     // between two lines
constexpr double kDeflection = 0.001;     // of the diagonal of everything
constexpr double kNoMatterHowFar = 1e10;  // the angle alone decides
constexpr auto kPatience = 60ms;          // the daemon gets what is there this often

// One solid, or whatever else a file has, at one of the places where it is used.
struct Part {
  TDF_Label label;
  TopLoc_Location place;
  XCAFPrs_Style style;
  TopoDS_Shape shape;
};

QVector3D vector(const gp_Pnt& point) {
  return {static_cast<float>(point.X()), static_cast<float>(point.Y()), static_cast<float>(point.Z())};
}

std::vector<Part> partsOf(const Handle(TDocStd_Document) & document) {
  std::vector<Part> parts;
  for (XCAFPrs_DocumentExplorer nodes(document, XCAFPrs_DocumentExplorerFlags_OnlyLeafNodes); nodes.More(); nodes.Next()) {
    const XCAFPrs_DocumentNode& node = nodes.Current();
    Part part{.label = node.RefLabel, .place = node.Location, .style = node.Style, .shape = XCAFDoc_ShapeTool::GetShape(node.RefLabel)};
    if (!part.shape.IsNull()) parts.push_back(std::move(part));
  }
  return parts;
}

std::int64_t solidsIn(const TopoDS_Shape& shape) {
  std::int64_t count = 0;
  for (TopExp_Explorer solids(shape, TopAbs_SOLID); solids.More(); solids.Next())
    ++count;
  return std::max<std::int64_t>(1, count);
}

struct Edge {
  std::vector<gp_Pnt> points;
  double length = 0;
  double diameter = 0;  // of a circle
};

// All edges of a shape as lines from point to point.
std::vector<Edge> edgesOf(const TopoDS_Shape& shape) {
  std::vector<Edge> lines;
  TopTools_IndexedDataMapOfShapeListOfShape edges;
  TopExp::MapShapesAndUniqueAncestors(shape, TopAbs_EDGE, TopAbs_FACE, edges);
  for (int i = 1; i <= edges.Extent(); ++i) {
    const TopoDS_Edge& edge = TopoDS::Edge(edges.FindKey(i));
    if (BRep_Tool::Degenerated(edge)) continue;
    // Where a cylinder closes there is no edge to see.
    const TopTools_ListOfShape& faces = edges.FindFromIndex(i);
    if (faces.Extent() == 1 && BRep_Tool::IsClosed(edge, TopoDS::Face(faces.First()))) continue;
    const BRepAdaptor_Curve curve(edge);
    if (std::abs(curve.FirstParameter()) > kNoMatterHowFar || std::abs(curve.LastParameter()) > kNoMatterHowFar) continue;
    const GCPnts_TangentialDeflection points(curve, kAngleOfEdges, kNoMatterHowFar);
    Edge& line = lines.emplace_back();
    line.length = GCPnts_AbscissaPoint::Length(curve);
    if (curve.GetType() == GeomAbs_Circle) line.diameter = 2 * curve.Circle().Radius();
    for (int point = 1; point <= points.NbPoints(); ++point)
      line.points.push_back(points.Value(point));
  }
  return lines;
}

float diameterOf(const TopoDS_Face& face) {
  const BRepAdaptor_Surface surface(face, false);
  return surface.GetType() == GeomAbs_Cylinder ? static_cast<float>(2 * surface.Cylinder().Radius()) : 0;
}

QRgb colorOf(const RWMesh_FaceIterator& face) {
  if (!face.HasFaceColor()) return 0;
  double red = 0;
  double green = 0;
  double blue = 0;
  face.FaceColor().GetRGB().Values(red, green, blue, Quantity_TOC_sRGB);
  return qRgba(static_cast<int>(std::lround(red * 255)), static_cast<int>(std::lround(green * 255)), static_cast<int>(std::lround(blue * 255)), 255);
}

class Conversion {
 public:
  Conversion(std::vector<Part> parts, const QString& output) : parts_(std::move(parts)), output_(output), stream_(output + u".stream"_s) {}

  Result<void> run() {
    if (!stream_.open(QIODevice::WriteOnly)) return std::unexpected(notWritten());
    for (const Part& part : parts_)
      count_ += solidsIn(part.shape);
    if (!sendEdges()) return std::unexpected(notWritten());
    const double deflection = std::max(1e-6, kDeflection * diagonal());
    for (const Part& part : parts_) {
      // A shape that was meshed already keeps its triangles, also at another place.
      const BRepMesh_IncrementalMesh mesher(part.shape, deflection, false, kAngle, true);
      addFaces(part);
      if (Clock::now() - lastSent_ >= kPatience && !sendFaces()) return std::unexpected(notWritten());
    }
    if (!sendFaces()) return std::unexpected(notWritten());
    const std::optional<Mesh> mesh = all_.finish(count_);
    if (!mesh || mesh->vertices.empty()) return std::unexpected(Error{.kind = Error::Kind::kBroken, .detail = u"There is no surface in it."_s});
    if (!MeshFile::write(output_, *mesh)) return std::unexpected(notWritten());
    return {};
  }

 private:
  static Error notWritten() { return {.kind = Error::Kind::kInternal, .detail = u"The result could not be written."_s}; }

  bool send(QLatin1StringView what, MeshBuilder& builder) {
    const std::optional<Mesh> mesh = builder.finish(1);
    lastSent_ = Clock::now();
    if (!mesh) return true;
    const auto block = MeshFile::append(stream_, *mesh);
    if (!block || !stream_.flush()) return false;
    Output::block(what, block->offset, block->size);
    return true;
  }

  bool sendEdges() {
    std::unordered_map<TopoDS_Shape, std::vector<Edge>, TopTools_ShapeMapHasher, TopTools_ShapeMapHasher> known;
    MeshBuilder edges;
    std::vector<QVector3D> line;
    for (const Part& part : parts_) {
      const auto [found, isNew] = known.try_emplace(part.shape);
      if (isNew) found->second = edgesOf(part.shape);
      const double scale = std::abs(part.place.Transformation().ScaleFactor());
      for (const Edge& edge : found->second) {
        line.clear();
        for (const gp_Pnt& point : edge.points) {
          line.push_back(vector(point.Transformed(part.place.Transformation())));
          bounds_.add(line.back());
        }
        const auto length = static_cast<float>(edge.length * scale);
        const auto diameter = static_cast<float>(edge.diameter * scale);
        edges.addEdge(line, length, diameter);
        all_.addEdge(line, length, diameter);
      }
    }
    return send("edges"_L1, edges);
  }

  bool sendFaces() {
    const bool isSent = send("faces"_L1, group_);
    group_ = {};
    return isSent;
  }

  // A ball has no edges.
  double diagonal() const {
    if (bounds_.radius() > 0) return static_cast<double>(bounds_.size().length());
    Bnd_Box box;
    for (const Part& part : parts_)
      BRepBndLib::Add(part.shape, box);
    return box.IsVoid() ? 1 : std::sqrt(box.SquareExtent());
  }

  void addFaces(const Part& part) {
    for (RWMesh_FaceIterator face(part.label, part.place, true, part.style); face.More(); face.Next()) {
      if (face.IsEmptyMesh()) continue;
      const float diameter = diameterOf(face.Face());
      group_.beginFace(diameter);
      all_.beginFace(diameter);
      const QRgb color = colorOf(face);
      for (int i = face.ElemLower(); i <= face.ElemUpper(); ++i) {
        const Poly_Triangle triangle = face.TriangleOriented(i);
        std::array<MeshBuilder::Corner, 3> corners;
        for (int corner = 0; corner < 3; ++corner) {
          const int node = triangle.Value(corner + 1);
          MeshBuilder::Corner& at = corners[static_cast<std::size_t>(corner)];
          at.position = vector(face.NodeTransformed(node));
          if (face.HasNormals()) at.normal = vector(face.NormalTransformed(node).XYZ());
          at.color = color;
        }
        group_.add(corners);
        all_.add(corners);
      }
    }
  }

  std::vector<Part> parts_;
  QString output_;
  QFile stream_;
  std::int64_t count_ = 0;
  Bounds bounds_;
  MeshBuilder all_;
  MeshBuilder group_;
  Clock::time_point lastSent_ = Clock::now();
};

}  // namespace

Result<void> CadConverter::convert(const QByteArray& path, const QString& output) {
  try {
    const auto document = readCadFile(path);
    if (!document) return std::unexpected(document.error());
    return Conversion(partsOf(*document), output).run();
  } catch (const Standard_Failure& problem) {
    return std::unexpected(Error{.kind = Error::Kind::kBroken, .detail = QString::fromUtf8(problem.GetMessageString())});
  }
}

}  // namespace peek
