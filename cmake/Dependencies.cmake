# Every library that peek uses. All of them come from the dev shell in flake.nix.
find_package(Qt6 6.11 REQUIRED COMPONENTS Core DBus Gui Network Quick Qml ShaderTools Test)
# For QRhi, which 3D views draw with. It may change with every version of Qt, but peek is always built for the one that it
# runs with.
set(QT_NO_PRIVATE_MODULE_WARNING ON)
find_package(Qt6 REQUIRED COMPONENTS GuiPrivate)
find_package(OpenCASCADE 7.9.3 EXACT REQUIRED) # its config file accepts only the exact version
find_package(assimp 6 REQUIRED)
find_package(yyjson REQUIRED) # its .pc file is broken in nixpkgs
find_package(Catch2 3 REQUIRED)
find_package(PkgConfig REQUIRED)

pkg_check_modules(MuPdf REQUIRED IMPORTED_TARGET mupdf)
pkg_check_modules(Mpv REQUIRED IMPORTED_TARGET mpv)
pkg_check_modules(FFmpeg REQUIRED IMPORTED_TARGET libavformat libavcodec libavutil libswresample libswscale)
pkg_check_modules(Rsvg REQUIRED IMPORTED_TARGET librsvg-2.0)
pkg_check_modules(Jpeg REQUIRED IMPORTED_TARGET libjpeg) # row by row, which QImageReader cannot do
pkg_check_modules(Exiv2 REQUIRED IMPORTED_TARGET exiv2)
pkg_check_modules(TreeSitter REQUIRED IMPORTED_TARGET tree-sitter)
pkg_check_modules(Md4c REQUIRED IMPORTED_TARGET md4c)

pkg_check_modules(Archive REQUIRED IMPORTED_TARGET libarchive)
pkg_check_modules(FreeType REQUIRED IMPORTED_TARGET freetype2 fontconfig)
pkg_check_modules(HarfBuzz REQUIRED IMPORTED_TARGET harfbuzz) # shapes the text of fonts that are shown
pkg_check_modules(Icu REQUIRED IMPORTED_TARGET icu-uc) # the names of characters

pkg_check_modules(Gio REQUIRED IMPORTED_TARGET gio-2.0 gio-unix-2.0) # default programs, and where remote files are mounted

# Only for the Thunar plugin, which runs inside Thunar and must not pull in anything else.
pkg_check_modules(Thunarx REQUIRED IMPORTED_TARGET thunarx-3 exo-2 gtk+-3.0)
