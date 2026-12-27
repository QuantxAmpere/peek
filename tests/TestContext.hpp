#pragma once

#include <QTemporaryDir>

#include "session/ViewerRegistry.hpp"

namespace peek {

// Everything that documents may use, in a folder that nobody else sees.
struct TestContext {
  QTemporaryDir folder;
  JobPool jobs;
  Positions positions{jobs, folder.filePath(QStringLiteral("positions.json"))};
  Settings settings{jobs, folder.filePath(QStringLiteral("settings.json"))};
  JsonFile memory{jobs, folder.filePath(QStringLiteral("state.json"))};
  DiskCache cache{folder.filePath(QStringLiteral("cache"))};

  Context context() {
    return {.jobs = jobs, .positions = positions, .settings = settings, .memory = memory, .cache = cache};
  }
};

}  // namespace peek
