#include "viewers/media/Mpv.hpp"

#include <mpv/client.h>

#include <QByteArray>
#include <clocale>
#include <utility>
#include <vector>

namespace peek {

std::shared_ptr<mpv_handle> createMpv() {
  // mpv refuses to work if numbers are written with a comma.
  std::setlocale(LC_NUMERIC, "C");
  std::shared_ptr<mpv_handle> handle(mpv_create(), [](mpv_handle* mpv) {
    if (mpv != nullptr) mpv_terminate_destroy(mpv);
  });
  if (!handle) return handle;
  const std::vector<std::pair<const char*, const char*>> options = {
      {"config", "no"},
      {"load-scripts", "no"},
      // Scripts that come with it. Each one would run in a thread of its own.
      {"load-auto-profiles", "no"},
      {"load-commands", "no"},
      {"load-console", "no"},
      {"load-context-menu", "no"},
      {"load-positioning", "no"},
      {"load-select", "no"},
      {"load-stats-overlay", "no"},
      {"osc", "no"},
      {"ytdl", "no"},
      {"osd-level", "0"},
      {"input-default-bindings", "no"},
      {"terminal", "no"},
      {"vo", "libmpv"},
      {"hwdec", kDecodesOnCard ? "auto-safe" : "no"},
      {"keep-open", "yes"},
      {"idle", "yes"},
      {"pause", "yes"},
      {"audio-display", "no"},
      {"sub-auto", "fuzzy"},
      {"access-references", "no"},  // a file must not make it open others, or the network
      {"border-background", "color"},
      {"background", "color"},
      {"audio-client-name", "peek"},
  };
  for (const auto& [name, value] : options) {
    if (const int code = mpv_set_option_string(handle.get(), name, value); code < 0)
      qWarning("mpv does not take %s=%s: %s", name, value, mpv_error_string(code));
  }
  // Tests must not be heard.
  if (const QByteArray output = qgetenv("PEEK_AUDIO_OUTPUT"); !output.isEmpty())
    mpv_set_option_string(handle.get(), "ao", output.constData());
  if (const int code = mpv_initialize(handle.get()); code < 0) {
    qWarning("mpv does not start: %s", mpv_error_string(code));
    return nullptr;
  }
  return handle;
}

}  // namespace peek
