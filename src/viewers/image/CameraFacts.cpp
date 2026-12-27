#include "viewers/image/CameraFacts.hpp"

#include <QStringList>
#include <cmath>
#include <exiv2/exiv2.hpp>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

QString text(const Exiv2::ExifData& data, const char* key) {
  const auto entry = data.findKey(Exiv2::ExifKey(key));
  return entry == data.end() ? QString() : QString::fromStdString(entry->toString()).trimmed();
}

double number(const Exiv2::ExifData& data, const char* key) {
  const auto entry = data.findKey(Exiv2::ExifKey(key));
  if (entry == data.end() || entry->count() == 0) return 0;
  const auto value = static_cast<double>(entry->toFloat());
  return std::isfinite(value) ? value : 0;
}

QString rounded(double value) {
  return QString::number(value, 'g', 3);
}

}  // namespace

QString cameraFacts(const QByteArray& path) {
  QStringList facts;
  try {
    const auto image = Exiv2::ImageFactory::open(path.toStdString());
    image->readMetadata();
    const Exiv2::ExifData& data = image->exifData();
    const QString make = text(data, "Exif.Image.Make");
    const QString model = text(data, "Exif.Image.Model");
    // Most models already start with the name of the company.
    const QString company = make.section(u' ', 0, 0);
    const bool isNamed = company.isEmpty() || model.startsWith(company, Qt::CaseInsensitive);
    facts << (isNamed ? model : company + u' ' + model).trimmed();
    facts << text(data, "Exif.Photo.LensModel");
    const double length = number(data, "Exif.Photo.FocalLength");
    if (length > 0) facts << rounded(length) + u" mm"_s;
    const double aperture = number(data, "Exif.Photo.FNumber");
    if (aperture > 0) facts << u"f/"_s + rounded(aperture);
    const double time = number(data, "Exif.Photo.ExposureTime");
    if (time > 0) facts << (time < 0.3 ? u"1/%1 s"_s.arg(std::lround(1 / time)) : rounded(time) + u" s"_s);
    const double speed = number(data, "Exif.Photo.ISOSpeedRatings");
    if (speed > 0) facts << u"ISO %1"_s.arg(std::lround(speed));
  } catch (const std::exception&) {
    return {};  // files without any metadata end here as well
  }
  facts.removeAll(QString());
  return facts.join(u" · "_s);
}

}  // namespace peek
