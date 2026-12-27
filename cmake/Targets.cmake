# Every folder in src/ is one static library, and a QML module too if it has QML or types for QML.

# Off for the package and for `release`, which therefore notice a header that a file forgot to include.
option(PEEK_PRECOMPILE "Read the large headers only once for each library" OFF)

function(peek_precompile name)
  if(PEEK_PRECOMPILE)
    target_precompile_headers(${name} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:${PROJECT_SOURCE_DIR}/cmake/Precompiled.hpp>")
  endif()
endfunction()

# peek_library(<name> SOURCES ... LIBRARIES ... [URI Peek.X QML ... RESOURCES ... DEPENDENCIES <QML modules of the types it uses>])
function(peek_library name)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "URI" "SOURCES;LIBRARIES;QML;RESOURCES;DEPENDENCIES")
  if(arg_URI)
    qt_add_library(${name} STATIC)
    # Without the full path of a header, the generated code would include it by its name alone.
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    # qmllint and qmlls find the modules by their path.
    string(REPLACE "." "/" path ${arg_URI})
    qt_add_qml_module(${name} URI ${arg_URI} VERSION 1.0 RESOURCE_PREFIX /qt/qml
      OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/${path} DEPENDENCIES QtQuick ${arg_DEPENDENCIES}
      SOURCES ${arg_SOURCES} QML_FILES ${arg_QML} RESOURCES ${arg_RESOURCES})
  else()
    qt_add_library(${name} STATIC ${arg_SOURCES})
  endif()
  target_include_directories(${name} PUBLIC ${PROJECT_SOURCE_DIR}/src)
  target_link_libraries(${name} PUBLIC ${arg_LIBRARIES} PRIVATE peek_warnings)
  peek_precompile(${name})
endfunction()
