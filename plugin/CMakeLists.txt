# Runs inside Thunar: GLib, GTK and what Thunar itself uses, nothing else. Can be configured on its own, which is how the
# package builds it.
cmake_minimum_required(VERSION 3.28)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(peek-thunar LANGUAGES CXX)
  set(CMAKE_CXX_STANDARD 23)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(Thunarx REQUIRED IMPORTED_TARGET thunarx-3 exo-2 gtk+-3.0)
  add_library(peek_warnings INTERFACE)
endif()

add_library(peek_thunar MODULE Connection.cpp Connection.hpp Extension.cpp Extension.hpp GPointers.hpp Grid.cpp Grid.hpp
  Json.cpp Json.hpp Thunarx.hpp ViewWidget.cpp ViewWidget.hpp entry.cpp)
target_link_libraries(peek_thunar PRIVATE peek_warnings PkgConfig::Thunarx)
set_target_properties(peek_thunar PROPERTIES AUTOMOC OFF OUTPUT_NAME peek-thunar CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
# Thunar does not bring the runtime of the sanitizers.
set(no_sanitizers $<$<CONFIG:Debug>:-fno-sanitize=all>)
target_compile_options(peek_thunar PRIVATE ${no_sanitizers})
target_link_options(peek_thunar PRIVATE ${no_sanitizers})

install(TARGETS peek_thunar LIBRARY DESTINATION lib/thunarx-3)
