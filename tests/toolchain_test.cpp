#include <archive.h>
#include <assimp/version.h>
#include <fontconfig/fontconfig.h>
#include <librsvg/rsvg.h>
#include <md4c.h>
#include <mpv/client.h>
#include <mupdf/fitz.h>
#include <tree_sitter/api.h>
#include <yyjson.h>
#include <BRepMesh_IncrementalMesh.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <QtGlobal>
#include <catch2/catch_test_macros.hpp>
#include <exiv2/exiv2.hpp>

extern "C" {
#include <libavformat/avformat.h>
}

#include <memory>
#include <string_view>

TEST_CASE("Qt is the version that the project was planned for") {
  CHECK(std::string_view{qVersion()}.starts_with("6.11"));
}

TEST_CASE("OpenCASCADE meshes a shape") {
  const auto box = BRepPrimAPI_MakeBox(1.0, 2.0, 3.0).Shape();
  const BRepMesh_IncrementalMesh mesh(box, 0.1);
  CHECK(mesh.IsDone());
}

TEST_CASE("MuPDF opens a context") {
  const std::unique_ptr<fz_context, decltype(&fz_drop_context)> context(
      fz_new_context(nullptr, nullptr, FZ_STORE_DEFAULT), &fz_drop_context);
  CHECK(context != nullptr);
}

TEST_CASE("mpv starts without a display") {
  const std::unique_ptr<mpv_handle, decltype(&mpv_terminate_destroy)> mpv(mpv_create(),
                                                                          &mpv_terminate_destroy);
  REQUIRE(mpv != nullptr);
  CHECK(mpv_initialize(mpv.get()) == 0);
}

TEST_CASE("yyjson keeps the order of keys") {
  constexpr std::string_view kText = R"({"z":1,"a":2})";
  const std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> document(
      yyjson_read(kText.data(), kText.size(), YYJSON_READ_NOFLAG), &yyjson_doc_free);
  REQUIRE(document != nullptr);
  yyjson_obj_iter iterator = yyjson_obj_iter_with(yyjson_doc_get_root(document.get()));
  CHECK(std::string_view{yyjson_get_str(yyjson_obj_iter_next(&iterator))} == "z");
}

TEST_CASE("The remaining libraries are linked") {
  CHECK(aiGetVersionMajor() == 6);
  CHECK(archive_version_number() > 3'000'000);
  CHECK(avformat_version() > 0);
  CHECK(FcGetVersion() > 0);
  CHECK(Exiv2::versionNumber() > 0);
  CHECK(rsvg_handle_get_type() != 0);
  const MD_PARSER parser{};
  CHECK(parser.abi_version == 0);
  const std::unique_ptr<TSParser, decltype(&ts_parser_delete)> highlighter(ts_parser_new(),
                                                                           &ts_parser_delete);
  CHECK(highlighter != nullptr);
}
