#pragma once

#include <QString>

// The folders that peek uses, from the XDG variables. They may not exist yet.
namespace peek::paths {

QString config();   // $XDG_CONFIG_HOME/peek
QString state();    // $XDG_STATE_HOME/peek
QString cache();    // $XDG_CACHE_HOME/peek
QString runtime();  // $XDG_RUNTIME_DIR/peek
QString socket();   // the socket of the daemon in there

}  // namespace peek::paths
