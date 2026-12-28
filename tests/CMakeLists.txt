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
  add_executable(${name} main.cpp TestContext.hpp Wait.hpp Zip.hpp ${arg_SOURCES})
  target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_definitions(${name} PRIVATE PEEK_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data")
  target_link_libraries(${name} PRIVATE peek_warnings Catch2::Catch2 Qt6::Gui ${arg_LIBRARIES})
  peek_precompile(${name})
  catch_discover_tests(${name} PROPERTIES ENVIRONMENT ASAN_OPTIONS=detect_leaks=0)
endfunction()

peek_test(core_test LIBRARIES peek_core
  SOURCES core/DiskCacheTest.cpp core/FileInfoTest.cpp core/FileUriTest.cpp core/FormatTest.cpp core/JobPoolTest.cpp core/NaturalOrderTest.cpp core/PositionsTest.cpp
    core/SettingsTest.cpp)
peek_test(mesh_test LIBRARIES peek_mesh SOURCES mesh/MeshProbeTest.cpp mesh/MeshTest.cpp)
peek_test(scene_test LIBRARIES peek_scene SOURCES scene/OrbitCameraTest.cpp)
peek_test(worker_test LIBRARIES peek_conversion SOURCES worker/CadConverterTest.cpp worker/ConversionTest.cpp)
peek_test(ipc_test LIBRARIES peek_ipc SOURCES ipc/ProtocolTest.cpp ipc/ServerTest.cpp)
peek_test(session_test LIBRARIES peek_session SOURCES session/FakeDocument.hpp session/DocumentStoreTest.cpp session/SessionTest.cpp)
peek_test(shell_test LIBRARIES peek_shell
  SOURCES shell/HyprlandCompositorTest.cpp shell/KeyMapTest.cpp shell/LauncherTest.cpp shell/ThunarHiderTest.cpp)
peek_test(theme_test LIBRARIES peek_theme SOURCES theme/PaletteTest.cpp)
peek_test(blocks_test LIBRARIES peek_blocks SOURCES blocks/FlowLayoutTest.cpp blocks/ScrollerTest.cpp blocks/TilePlanTest.cpp blocks/ZoomPanTest.cpp)
peek_test(ui_test LIBRARIES peek_ui SOURCES ui/TextSizeTest.cpp)
peek_test(text_test LIBRARIES peek_text
  SOURCES text/HighlighterTest.cpp text/LanguagesTest.cpp text/LineTextTest.cpp text/LineWrapTest.cpp text/LuaPatternTest.cpp text/TextFileTest.cpp)
peek_test(viewers_test
  LIBRARIES PkgConfig::Archive peek_viewer_archive peek_viewer_csv peek_viewer_folder peek_viewer_font peek_viewer_gcode peek_viewer_image peek_viewer_json peek_viewer_markdown peek_viewer_media peek_viewer_mesh peek_viewer_office peek_viewer_other peek_viewer_pdf
  SOURCES viewers/ArchiveTest.cpp viewers/CsvFileTest.cpp viewers/FolderTest.cpp viewers/FontTest.cpp viewers/GcodePlayerTest.cpp viewers/GcodeTest.cpp viewers/HexRowsTest.cpp viewers/ImageLoaderTest.cpp viewers/ImageSaverTest.cpp viewers/JsonTest.cpp viewers/MarkdownTest.cpp viewers/MediaTest.cpp
    viewers/NumberFormatTest.cpp viewers/OfficeDraftTest.cpp viewers/PdfTest.cpp viewers/SheetTest.cpp viewers/StepPointsTest.cpp)

# The parts of the plugin that do not need Thunar.
peek_test(plugin_test
  SOURCES plugin/GridTest.cpp plugin/JsonTest.cpp ${PROJECT_SOURCE_DIR}/plugin/Grid.cpp ${PROJECT_SOURCE_DIR}/plugin/Json.cpp)
target_include_directories(plugin_test PRIVATE ${PROJECT_SOURCE_DIR}/plugin)

# A mouse for the end-to-end tests, for compositors that let programs move it. The package is built without it.
pkg_check_modules(WaylandClient IMPORTED_TARGET wayland-client)
pkg_get_variable(wlr_protocols wlr-protocols pkgdatadir)
pkg_get_variable(wayland_scanner wayland-scanner wayland_scanner)
if(WaylandClient_FOUND AND wlr_protocols AND wayland_scanner)
  set(protocol ${CMAKE_CURRENT_BINARY_DIR}/virtual-pointer)
  set(protocol_xml ${wlr_protocols}/unstable/wlr-virtual-pointer-unstable-v1.xml)
  add_custom_command(OUTPUT ${protocol}.h ${protocol}.c DEPENDS ${protocol_xml}
    COMMAND ${wayland_scanner} client-header ${protocol_xml} ${protocol}.h
    COMMAND ${wayland_scanner} private-code ${protocol_xml} ${protocol}.c)
  add_executable(pointer tools/pointer.cpp ${protocol}.h ${protocol}.c)
  target_include_directories(pointer SYSTEM PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
  target_link_libraries(pointer PRIVATE peek_warnings PkgConfig::WaylandClient)
endif()

# With Thunar, in invisible sessions of their own.
foreach(name files editing follow gcode hiding images media models office open panes pdf replay settings sizes step text theme typing)
  add_test(NAME e2e_${name}
    COMMAND ${PROJECT_SOURCE_DIR}/tools/headless ${CMAKE_CURRENT_SOURCE_DIR}/e2e/${name}.sh ${PROJECT_BINARY_DIR})
  set_tests_properties(e2e_${name} PROPERTIES TIMEOUT 90 LABELS e2e)
endforeach()
