#include "shell/Compositor.hpp"

#include <QFile>

#include "shell/HyprlandCompositor.hpp"

namespace peek {

using Qt::StringLiterals::operator""_s;

std::unique_ptr<Compositor> Compositor::create() {
  const QString instance = qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE");
  const QString folder = qEnvironmentVariable("XDG_RUNTIME_DIR") + u"/hypr/"_s + instance;
  if (!instance.isEmpty() && QFile::exists(folder)) return std::make_unique<HyprlandCompositor>(folder);
  return std::make_unique<NullCompositor>();
}

}  // namespace peek
