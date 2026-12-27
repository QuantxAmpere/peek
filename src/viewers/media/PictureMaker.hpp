#pragma once

#include <QImage>
#include <QMutex>
#include <QObject>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QSize>
#include <QThread>
#include <array>
#include <memory>
#include <optional>

struct mpv_handle;
struct mpv_render_context;
class QOpenGLExtraFunctions;

namespace peek {

// Lets mpv draw into textures, in a thread and an OpenGL context of its own. So the interface never waits for
// a video, and the first picture is there before the window opens.
class PictureMaker : public QObject {
  Q_OBJECT

 public:
  struct Picture {
    unsigned texture = 0;
    QSize size;
    bool isStill = false;  // the picture alone, else all of the view
  };

  explicit PictureMaker(std::shared_ptr<mpv_handle> mpv);
  ~PictureMaker() override;
  Q_DISABLE_COPY_MOVE(PictureMaker)

  // How large the pictures should be, in pixels of the screen.
  void setSize(const QSize& size);

  // The newest picture, for the thread that draws the interface, with its context being current. The one
  // before it stays as it is until the next call. Empty if there is none.
  std::optional<Picture> take();
  void forget();  // from now on there is no picture until the next one is drawn

  // Shows this one, in 32 bits of RGBX, whatever mpv draws until showVideo().
  void showStill(const QImage& still);
  void showVideo();

  // Everything that mpv has given so far is drawn when `reached` comes.
  void sync();

 Q_SIGNALS:
  void created();  // mpv can be asked to show something
  void drawn();
  void reached();

 private:
  struct Slot {
    unsigned texture = 0;
    unsigned framebuffer = 0;
    QSize size;
    void* fence = nullptr;  // the GPU has finished drawing it
    bool isStill = false;
  };

  // One is on the screen, one was just before, one is ready, and one is being drawn.
  static constexpr std::size_t kSlots = 4;

  // In the thread
  void create();
  void draw(bool isForced);
  void upload(const QImage& still);
  void publish(bool isStill);
  void prepare(Slot& slot, const QSize& size);
  void destroy();

  std::shared_ptr<mpv_handle> mpv_;
  QThread thread_;
  QObject worker_;  // lives in the thread
  QOffscreenSurface surface_;
  std::unique_ptr<QOpenGLContext> context_;
  QOpenGLExtraFunctions* gl_ = nullptr;
  mpv_render_context* render_ = nullptr;
  std::size_t next_ = 0;

  QMutex mutex_;  // guards what follows
  std::array<Slot, kSlots> slots_;
  std::optional<std::size_t> newest_;
  bool hasPicture_ = false;  // mpv has one, even if there was no size to draw it in
  QSize size_;
  bool hasStill_ = false;
};

}  // namespace peek
