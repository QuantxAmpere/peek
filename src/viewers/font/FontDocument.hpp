#pragma once

#include <QTimer>
#include <QVariantList>
#include <functional>

#include "session/Document.hpp"
#include "session/ViewerRegistry.hpp"
#include "viewers/font/FontFace.hpp"
#include "viewers/font/FontFacts.hpp"
#include "viewers/font/GlyphRows.hpp"

namespace peek {

// A file with one or more fonts, one of which is shown.
class FontDocument : public Document {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents come from the session")
  Q_PROPERTY(QString family READ family NOTIFY loaded)
  Q_PROPERTY(QString letters READ letters NOTIFY loaded)
  Q_PROPERTY(QVariantList details READ details NOTIFY loaded)  // {label, value}
  Q_PROPERTY(QVariantList faces READ faces NOTIFY loaded)      // {value, label}; empty if there is only one
  Q_PROPERTY(QString face READ face WRITE setFace NOTIFY loaded)
  Q_PROPERTY(QVariantList axes READ axes NOTIFY loaded)            // {name, least, most, usual}
  Q_PROPERTY(QList<double> places READ places NOTIFY lookChanged)  // where the axes are
  Q_PROPERTY(QVariantList instances READ instances NOTIFY loaded)  // {value, label}
  Q_PROPERTY(QString instance READ instance WRITE setInstance NOTIFY lookChanged)
  Q_PROPERTY(QString sample MEMBER sample_ NOTIFY sampleChanged)  // can be edited
  Q_PROPERTY(peek::GlyphRows* glyphs READ glyphs CONSTANT)

 public:
  static const ViewerType kType;

  FontDocument(const FileInfo& info, const Context& context);

  void load(JobPriority priority) override;
  void activate() override;
  qint64 memoryCost() const override;

  QString family() const { return facts_.family; }

  QString letters() const { return facts_.letters; }

  QVariantList details() const;
  QVariantList faces() const;

  QString face() const { return QString::number(index_); }

  void setFace(const QString& index);
  QVariantList axes() const;

  QList<double> places() const { return places_; }

  Q_INVOKABLE void setPlace(int axis, double place);
  QVariantList instances() const;
  QString instance() const;  // the number of the one that it looks like now; else empty
  void setInstance(const QString& index);

  GlyphRows* glyphs() { return &rows_; }

  QString glyphName(std::uint32_t glyph) const { return font_ ? font_->glyphName(glyph) : QString(); }

  // Runs in a job with the font, and hands the result to `done`. `wish` gets the look that is set now.
  template <typename Value>
  Job draw(QObject* context, FontWish wish, std::function<Value(FontFace&, const FontWish&)> work,
           std::function<void(const Value&)> done) {
    if (!font_) return {};
    wish.axes = {places_.cbegin(), places_.cend()};
    return jobs_.run(
        JobPriority::kInteractive, context,
        [font = font_, wish = std::move(wish), work = std::move(work)](const std::stop_token&) {
          return work(*font, wish);
        },
        [done = std::move(done)](const Value& value) { done(value); });
  }

 Q_SIGNALS:
  void loaded();
  void lookChanged();
  void sampleChanged();

 private:
  struct Loaded {
    QByteArray data;
    std::shared_ptr<FontFace> font;
    FontFacts facts;
    QStringList faces;
  };

  static Result<Loaded> read(const QByteArray& path, QByteArray data, int index, QStringList faces);
  void open(JobPriority priority);
  void take(Loaded loaded);

  JobPool& jobs_;
  GlyphRows rows_;
  QByteArray data_;
  std::shared_ptr<FontFace> font_;
  FontFacts facts_;
  QStringList faces_;
  int index_ = 0;
  QList<double> places_;
  QString sample_;
  QTimer rest_;  // all glyphs follow when the look stands still
  Job loading_;
};

}  // namespace peek
