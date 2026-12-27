#pragma once

#include <QColor>
#include <QSGMaterial>

namespace peek {

// How an Outline looks; see shaders/outline.frag.
class OutlineMaterial : public QSGMaterial {
 public:
  OutlineMaterial();

  QSGMaterialType* type() const override;
  QSGMaterialShader* createShader(QSGRendererInterface::RenderMode mode) const override;
  int compare(const QSGMaterial* other) const override;

  QColor fill;
  QColor edge;
  float sheen = -1;
  float progress = 0;
  float width = 1;  // of the whole item, for the light that moves over it
};

}  // namespace peek
