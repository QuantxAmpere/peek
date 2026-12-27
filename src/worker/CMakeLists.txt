# peek-worker: converts files with libraries that crash or hang on bad ones. The library is for the tests.
peek_library(peek_conversion
  SOURCES AssimpReader.cpp AssimpReader.hpp MeshBuilder.cpp MeshBuilder.hpp Output.cpp Output.hpp ThreeMfReader.cpp ThreeMfReader.hpp Units.hpp XmlTags.cpp XmlTags.hpp
  LIBRARIES peek_mesh assimp::assimp PkgConfig::Archive)

qt_add_executable(peek-worker main.cpp)
target_link_libraries(peek-worker PRIVATE peek_warnings peek_conversion)
install(TARGETS peek-worker)
