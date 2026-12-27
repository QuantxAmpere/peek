include(Catch)

# Proves that every library of the dev shell compiles, links and runs. Not a test of peek itself.
add_executable(toolchain_test toolchain_test.cpp)
target_link_libraries(toolchain_test PRIVATE
  peek_warnings Catch2::Catch2WithMain Qt6::Core Qt6::Gui Qt6::Quick assimp::assimp TKernel TKMath TKBRep TKTopAlgo
  TKMesh TKPrim PkgConfig::MuPdf PkgConfig::Mpv PkgConfig::FFmpeg PkgConfig::Rsvg PkgConfig::Exiv2 PkgConfig::TreeSitter
  PkgConfig::Md4c yyjson::yyjson PkgConfig::Archive PkgConfig::FreeType)
target_include_directories(toolchain_test SYSTEM PRIVATE ${OpenCASCADE_INCLUDE_DIR})
catch_discover_tests(toolchain_test)
