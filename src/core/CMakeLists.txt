peek_library(peek_core
  SOURCES DiskCache.cpp DiskCache.hpp Error.cpp Error.hpp FileDetails.cpp FileDetails.hpp FileInfo.cpp FileInfo.hpp FileUri.cpp FileUri.hpp Format.cpp Format.hpp JobPool.cpp
    JobPool.hpp JsonFile.cpp JsonFile.hpp NaturalOrder.cpp NaturalOrder.hpp Paths.cpp Parallel.hpp Paths.hpp Positions.cpp Positions.hpp Settings.cpp Settings.hpp Trace.cpp Trace.hpp WorkerProcess.cpp WorkerProcess.hpp
  LIBRARIES Qt6::Core PkgConfig::Gio)
