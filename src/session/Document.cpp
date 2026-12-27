#include "session/Document.hpp"

namespace peek {

QString Document::errorText() const {
  return error_ ? errorSentence(error_->kind) : QString();
}

void Document::explain(const Error& error) {
  error_ = error;
  Q_EMIT errorChanged();
}

void Document::setStage(Stage stage) {
  if (stage_ == stage) return;
  stage_ = stage;
  Q_EMIT stageChanged();
}

void Document::setUnsaved(bool isUnsaved) {
  if (isUnsaved_ == isUnsaved) return;
  isUnsaved_ = isUnsaved;
  Q_EMIT unsavedChanged();
}

void Document::setFacts(const QString& facts) {
  if (facts_ == facts) return;
  facts_ = facts;
  Q_EMIT factsChanged();
}

void Document::fail(const Error& error) {
  if (error.kind == Error::Kind::kCancelled) return;
  explain(error);
  setStage(Stage::kFailed);
}

}  // namespace peek
