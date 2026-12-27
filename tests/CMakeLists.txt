include(Catch)

# Proves that every library of the dev shell compiles, links and runs. Not a test of peek itself.
add_executable(toolchain_test toolchain_test.cpp)
target_link_libraries(toolchain_test PRIVATE
  peek_warnings Catch2::Catch2WithMain Qt6::Core Qt6::Gui Qt6::Quick assimp::assimp TKernel TKMath TKBRep TKTopAlgo
  TKMesh TKPrim PkgConfig::MuPdf PkgConfig::Mpv PkgConfig::FFmpeg PkgConfig::Rsvg PkgConfig::Exiv2 PkgConfig::TreeSitter
  PkgConfig::Md4c yyjson::yyjson PkgConfig::Archive PkgConfig::FreeType)
target_include_directories(toolchain_test SYSTEM PRIVATE ${OpenCASCADE_INCLUDE_DIR})
catch_discover_tests(toolchain_test)

# peek_test(<name> SOURCES ... LIBRARIES ...): the tests of one folder of src/, as one program
function(peek_test name)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;LIBRARIES")
  add_executable(${name} main.cpp Wait.hpp ${arg_SOURCES})
  target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_definitions(${name} PRIVATE PEEK_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data")
  target_link_libraries(${name} PRIVATE peek_warnings Catch2::Catch2 Qt6::Gui ${arg_LIBRARIES})
  catch_discover_tests(${name} PROPERTIES ENVIRONMENT ASAN_OPTIONS=detect_leaks=0)
endfunction()

peek_test(core_test LIBRARIES peek_core
  SOURCES core/FileInfoTest.cpp core/FileUriTest.cpp core/FormatTest.cpp core/JobPoolTest.cpp core/PositionsTest.cpp
    core/SettingsTest.cpp)
peek_test(ipc_test LIBRARIES peek_ipc SOURCES ipc/ProtocolTest.cpp ipc/ServerTest.cpp)
peek_test(session_test LIBRARIES peek_session SOURCES session/FakeDocument.hpp session/DocumentStoreTest.cpp session/SessionTest.cpp)
peek_test(shell_test LIBRARIES peek_shell
  SOURCES shell/HyprlandCompositorTest.cpp shell/KeyMapTest.cpp shell/LauncherTest.cpp)
peek_test(theme_test LIBRARIES peek_theme SOURCES theme/PaletteTest.cpp)
peek_test(blocks_test LIBRARIES peek_blocks SOURCES blocks/ScrollerTest.cpp blocks/TilePlanTest.cpp blocks/ZoomPanTest.cpp)
peek_test(viewers_test LIBRARIES peek_viewer_image peek_viewer_other peek_viewer_pdf
  SOURCES viewers/HexDumpTest.cpp viewers/ImageLoaderTest.cpp viewers/PdfTest.cpp)

# The parts of the plugin that do not need Thunar.
peek_test(plugin_test
  SOURCES plugin/GridTest.cpp plugin/JsonTest.cpp ${PROJECT_SOURCE_DIR}/plugin/Grid.cpp ${PROJECT_SOURCE_DIR}/plugin/Json.cpp)
target_include_directories(plugin_test PRIVATE ${PROJECT_SOURCE_DIR}/plugin)

# With Thunar, in invisible sessions of their own.
foreach(name follow images open panes pdf settings typing)
  add_test(NAME e2e_${name}
    COMMAND ${PROJECT_SOURCE_DIR}/tools/headless ${CMAKE_CURRENT_SOURCE_DIR}/e2e/${name}.sh ${PROJECT_BINARY_DIR})
  set_tests_properties(e2e_${name} PROPERTIES TIMEOUT 90 LABELS e2e)
endforeach()
