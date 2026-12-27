cmake_minimum_required(VERSION 3.28)
project(peek VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF) # clang-tidy and clangd do not understand the flags for it
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LINKER_TYPE MOLD)
set(QT_QML_GENERATE_QMLLS_INI ON) # lets qmlls find the QML modules in the build directory

include(cmake/Dependencies.cmake)
include(cmake/Warnings.cmake)
include(cmake/Targets.cmake)

qt_standard_project_setup(REQUIRES 6.11)

enable_testing()
add_subdirectory(src)
add_subdirectory(plugin)
add_subdirectory(tests)
