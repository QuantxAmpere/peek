#include "viewers/media/PictureMaker.hpp"

#include <mpv/client.h>
#include <mpv/render_gl.h>

#include <QGuiApplication>
#include <QOpenGLExtraFunctions>
#include <string>
#include <vector>

#include "viewers/media/Mpv.hpp"

namespace peek {

PictureMaker::PictureMaker(std::shared_ptr<mpv_handle> mpv) : mpv_(std::move(mpv)) {
  // Surfaces may only be created here, everything else happens in the thread.
  surface_.create();
  thread_.setObjectName("video");
  worker_.moveToThread(&thread_);
  thread_.start();
  QMetaObject::invokeMethod(&worker_, [this] { create(); });
}

PictureMaker::~PictureMaker() {
  QMetaObject::invokeMethod(&worker_, [this] { destroy(); }, Qt::BlockingQueuedConnection);
  thread_.quit();
  thread_.wait();
}

void PictureMaker::create() {
  context_ = std::make_unique<QOpenGLContext>();
  context_->setShareContext(QOpenGLContext::globalShareContext());
  if (!context_->create() || !context_->makeCurrent(&surface_)) {
    qWarning("There is no OpenGL for videos.");
    return;
  }
  gl_ = context_->extraFunctions();
  mpv_opengl_init_params functions{
      .get_proc_address =
          [](void* /*context*/, const char* name) {
            return reinterpret_cast<void*>(QOpenGLContext::currentContext()->getProcAddress(name));
          },
      .get_proc_address_ctx = nullptr};
  std::string api = MPV_RENDER_API_TYPE_OPENGL;
  int isAdvanced = 1;
  std::vector<mpv_render_param> parameters = {
      {.type = MPV_RENDER_PARAM_API_TYPE, .data = api.data()},
      {.type = MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, .data = &functions},
      {.type = MPV_RENDER_PARAM_ADVANCED_CONTROL, .data = &isAdvanced}};
  // Decoding on AMD and Intel needs it.
  if (const auto* wayland = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>())
    parameters.push_back({.type = MPV_RENDER_PARAM_WL_DISPLAY, .data = wayland->display()});
  parameters.push_back({.type = MPV_RENDER_PARAM_INVALID, .data = nullptr});
  // mpv would try every way of decoding on a graphics card, and some take long and keep a lot of memory for
  // nothing.
  if (!kDecodesOnCard)
    mpv_set_option_string(mpv_.get(), "gpu-hwdec-interop", "no");
  else if (QByteArrayView(reinterpret_cast<const char*>(gl_->glGetString(GL_VENDOR))).startsWith("NVIDIA"))
    mpv_set_option_string(mpv_.get(), "gpu-hwdec-interop", "cuda");
  if (const int code = mpv_render_context_create(&render_, mpv_.get(), parameters.data()); code < 0) {
    qWarning("mpv cannot draw: %s", mpv_error_string(code));
    render_ = nullptr;
    return;
  }
  mpv_render_context_set_update_callback(
      render_,
      [](void* data) {
        auto* self = static_cast<PictureMaker*>(data);
        QMetaObject::invokeMethod(&self->worker_, [self] { self->draw(false); }, Qt::QueuedConnection);
      },
      this);
  Q_EMIT created();
}

void PictureMaker::destroy() {
  if (render_ != nullptr) mpv_render_context_free(render_);
  if (gl_ != nullptr) {
    for (Slot& slot : slots_)
      prepare(slot, {});
    context_->doneCurrent();
  }
  context_.reset();
  mpv_.reset();
}

void PictureMaker::setSize(const QSize& size) {
  {
    const QMutexLocker lock(&mutex_);
    if (size_ == size) return;
    size_ = size;
  }
  QMetaObject::invokeMethod(&worker_, [this] { draw(true); }, Qt::QueuedConnection);
}

void PictureMaker::sync() {
  QMetaObject::invokeMethod(&worker_, [this] { Q_EMIT reached(); }, Qt::QueuedConnection);
}

void PictureMaker::forget() {
  const QMutexLocker lock(&mutex_);
  newest_.reset();
  hasPicture_ = false;
  hasStill_ = false;
}

void PictureMaker::showStill(const QImage& still) {
  {
    const QMutexLocker lock(&mutex_);
    hasStill_ = true;
  }
  QMetaObject::invokeMethod(&worker_, [this, still] { upload(still); }, Qt::QueuedConnection);
}

void PictureMaker::showVideo() {
  {
    const QMutexLocker lock(&mutex_);
    if (!std::exchange(hasStill_, false)) return;
  }
  QMetaObject::invokeMethod(&worker_, [this] { draw(true); }, Qt::QueuedConnection);
}

// Another size, or none at all.
void PictureMaker::prepare(Slot& slot, const QSize& size) {
  if (slot.fence != nullptr) gl_->glDeleteSync(static_cast<GLsync>(std::exchange(slot.fence, nullptr)));
  if (slot.size == size) return;
  if (slot.texture != 0) {
    gl_->glDeleteFramebuffers(1, &slot.framebuffer);
    gl_->glDeleteTextures(1, &slot.texture);
  }
  slot = {};
  if (size.isEmpty()) return;
  slot.size = size;
  gl_->glGenTextures(1, &slot.texture);
  gl_->glBindTexture(GL_TEXTURE_2D, slot.texture);
  gl_->glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, size.width(), size.height());
  gl_->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  gl_->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  gl_->glBindTexture(GL_TEXTURE_2D, 0);
  gl_->glGenFramebuffers(1, &slot.framebuffer);
  gl_->glBindFramebuffer(GL_FRAMEBUFFER, slot.framebuffer);
  gl_->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, slot.texture, 0);
  gl_->glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void PictureMaker::draw(bool isForced) {
  if (render_ == nullptr) return;
  const bool isNew = (mpv_render_context_update(render_) & MPV_RENDER_UPDATE_FRAME) != 0;
  QSize size;
  bool isHidden = false;
  {
    const QMutexLocker lock(&mutex_);
    size = size_;
    isHidden = hasStill_;
    hasPicture_ |= isNew;
    if (size.isEmpty() || (!isNew && !(isForced && hasPicture_))) return;
  }
  // mpv goes on only when somebody has taken its picture.
  int isSkipped = isHidden ? 1 : 0;
  if (!isHidden) prepare(slots_[next_], size);
  mpv_opengl_fbo target{.fbo = static_cast<int>(slots_[next_].framebuffer),
                        .w = size.width(),
                        .h = size.height(),
                        .internal_format = GL_RGBA8};
  std::array<mpv_render_param, 3> parameters = {
      {{.type = MPV_RENDER_PARAM_OPENGL_FBO, .data = &target},
       {.type = MPV_RENDER_PARAM_SKIP_RENDERING, .data = &isSkipped},
       {.type = MPV_RENDER_PARAM_INVALID, .data = nullptr}}};
  mpv_render_context_render(render_, parameters.data());
  if (!isHidden) publish(false);
}

void PictureMaker::upload(const QImage& still) {
  if (gl_ == nullptr || still.isNull()) return;
  const Slot& slot = slots_[next_];
  prepare(slots_[next_], still.size());
  gl_->glBindTexture(GL_TEXTURE_2D, slot.texture);
  gl_->glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, still.width(), still.height(), GL_RGBA, GL_UNSIGNED_BYTE,
                       still.constBits());
  gl_->glBindTexture(GL_TEXTURE_2D, 0);
  publish(true);
}

void PictureMaker::publish(bool isStill) {
  auto* fence = gl_->glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
  gl_->glFlush();
  {
    const QMutexLocker lock(&mutex_);
    slots_[next_].fence = fence;
    slots_[next_].isStill = isStill;
    if (isStill == hasStill_) newest_ = next_;
    next_ = (next_ + 1) % kSlots;
  }
  Q_EMIT drawn();
}

std::optional<PictureMaker::Picture> PictureMaker::take() {
  const QMutexLocker lock(&mutex_);
  if (!newest_) return std::nullopt;
  const Slot& slot = slots_[*newest_];
  // Only the GPU waits for it.
  if (slot.fence != nullptr)
    QOpenGLContext::currentContext()->extraFunctions()->glWaitSync(static_cast<GLsync>(slot.fence), 0,
                                                                   GL_TIMEOUT_IGNORED);
  return Picture{.texture = slot.texture, .size = slot.size, .isStill = slot.isStill};
}

}  // namespace peek
