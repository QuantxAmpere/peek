#include "viewers/folder/FileKinds.hpp"

#include <algorithm>
#include <string_view>
#include <unordered_map>

namespace peek {
namespace {

using std::string_view_literals::operator""sv;

constexpr std::size_t kLongest = 12;

const std::unordered_map<std::string_view, FileKind>& kinds() {
  using enum FileKind;
  static const std::unordered_map<std::string_view, FileKind> kKinds = [] {
    std::unordered_map<std::string_view, FileKind> all;
    const auto add = [&all](FileKind kind, std::initializer_list<std::string_view> endings) {
      for (const std::string_view each : endings)
        all.emplace(each, kind);
    };
    add(kImage,
        {"jpg"sv, "jpeg"sv, "png"sv,  "gif"sv,  "webp"sv, "avif"sv, "heic"sv, "heif"sv, "jxl"sv, "bmp"sv,
         "tif"sv, "tiff"sv, "svg"sv,  "svgz"sv, "ico"sv,  "psd"sv,  "xcf"sv,  "kra"sv,  "raw"sv, "cr2"sv,
         "cr3"sv, "nef"sv,  "arw"sv,  "dng"sv,  "orf"sv,  "rw2"sv,  "raf"sv,  "exr"sv,  "hdr"sv, "tga"sv,
         "dds"sv, "ktx"sv,  "ktx2"sv, "qoi"sv,  "ppm"sv,  "pgm"sv,  "eps"sv,  "ai"sv});
    add(kVideo, {"mp4"sv, "mkv"sv, "webm"sv, "mov"sv, "avi"sv, "m4v"sv, "wmv"sv, "flv"sv, "mpg"sv, "mpeg"sv,
                 "ogv"sv, "3gp"sv, "m2ts"sv, "mts"sv, "vob"sv});
    add(kAudio, {"mp3"sv, "flac"sv, "ogg"sv, "opus"sv, "wav"sv, "m4a"sv, "aac"sv, "wma"sv, "aiff"sv, "aif"sv,
                 "mid"sv, "midi"sv, "ape"sv, "wv"sv, "mka"sv});
    add(kDocument,
        {"pdf"sv,   "doc"sv,     "docx"sv, "odt"sv,  "rtf"sv,  "xls"sv,  "xlsx"sv, "ods"sv, "ppt"sv,
         "pptx"sv,  "odp"sv,     "epub"sv, "mobi"sv, "azw3"sv, "djvu"sv, "txt"sv,  "md"sv,  "tex"sv,
         "pages"sv, "numbers"sv, "key"sv,  "csv"sv,  "tsv"sv,  "ps"sv,   "typ"sv,  "log"sv});
    add(kCode,
        {"c"sv,    "h"sv,    "cc"sv,    "cpp"sv,   "cxx"sv,     "hpp"sv,   "hh"sv,    "rs"sv,   "go"sv,
         "py"sv,   "js"sv,   "mjs"sv,   "cjs"sv,   "ts"sv,      "tsx"sv,   "jsx"sv,   "vue"sv,  "svelte"sv,
         "java"sv, "kt"sv,   "scala"sv, "cs"sv,    "fs"sv,      "swift"sv, "rb"sv,    "php"sv,  "pl"sv,
         "pm"sv,   "lua"sv,  "sh"sv,    "bash"sv,  "zsh"sv,     "fish"sv,  "nix"sv,   "zig"sv,  "hs"sv,
         "ml"sv,   "clj"sv,  "ex"sv,    "exs"sv,   "erl"sv,     "r"sv,     "jl"sv,    "sql"sv,  "html"sv,
         "htm"sv,  "css"sv,  "scss"sv,  "less"sv,  "qml"sv,     "json"sv,  "jsonc"sv, "yaml"sv, "yml"sv,
         "toml"sv, "xml"sv,  "ini"sv,   "conf"sv,  "cfg"sv,     "cmake"sv, "mk"sv,    "glsl"sv, "vert"sv,
         "frag"sv, "wgsl"sv, "hlsl"sv,  "proto"sv, "graphql"sv, "ipynb"sv, "map"sv,   "lock"sv, "patch"sv,
         "diff"sv, "vim"sv,  "el"sv,    "asm"sv,   "s"sv,       "d"sv});
    add(kArchive, {"zip"sv,  "7z"sv,  "rar"sv, "tar"sv, "gz"sv,   "tgz"sv, "xz"sv,  "txz"sv, "zst"sv,
                   "tzst"sv, "bz2"sv, "tbz"sv, "lz4"sv, "lzma"sv, "br"sv,  "iso"sv, "img"sv, "cpio"sv,
                   "deb"sv,  "rpm"sv, "jar"sv, "apk"sv, "whl"sv,  "cab"sv, "xar"sv, "dmg"sv, "nar"sv});
    return all;
  }();
  return kKinds;
}

}  // namespace

FileKind kindOf(QByteArrayView name) {
  const qsizetype dot = name.lastIndexOf('.');
  // A name that begins with the only dot is a hidden file without an extension.
  if (dot <= 0) return FileKind::kOther;
  const QByteArrayView ending = name.sliced(dot + 1);
  if (ending.size() > static_cast<qsizetype>(kLongest)) return FileKind::kOther;
  std::array<char, kLongest> lower{};
  std::ranges::transform(ending, lower.begin(), [](char each) {
    return static_cast<char>(each >= 'A' && each <= 'Z' ? each - 'A' + 'a' : each);
  });
  const auto found = kinds().find(std::string_view(lower.data(), static_cast<std::size_t>(ending.size())));
  return found == kinds().end() ? FileKind::kOther : found->second;
}

const char* kindName(FileKind kind) {
  switch (kind) {
    case FileKind::kImage:
      return "Images";
    case FileKind::kVideo:
      return "Videos";
    case FileKind::kAudio:
      return "Audio";
    case FileKind::kDocument:
      return "Documents";
    case FileKind::kCode:
      return "Code";
    case FileKind::kArchive:
      return "Archives";
    case FileKind::kOther:
      return "Other";
  }
  return "Other";
}

}  // namespace peek
