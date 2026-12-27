#pragma once

#include "session/Document.hpp"
#include "session/ViewerRegistry.hpp"
#include "viewers/other/HexRows.hpp"

namespace peek {

// A file that has a viewer of its own, but whose bytes someone wants to see.
class BinaryDocument : public Document {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents come from the session")
  Q_PROPERTY(peek::HexRows* bytes READ bytes CONSTANT)

 public:
  static const ViewerType kType;

  BinaryDocument(const FileInfo& info, const Context& context);

  void load(JobPriority /*priority*/) override { setStage(Stage::kReady); }

  void activate() override {}

  qint64 memoryCost() const override { return bytes_.memoryCost(); }

  HexRows* bytes() { return &bytes_; }

 private:
  HexRows bytes_;
};

}  // namespace peek
