# What peek is built with, shared by the package and the development shell.
{ pkgs }:
{
  tools = with pkgs; [
    cmake
    ninja
    pkg-config
    mold
    qt6.qtshadertools # compiles shaders
  ];

  # Qt finds these while running, by QT_PLUGIN_PATH.
  qtPlugins = with pkgs; [
    qt6.qtbase
    qt6.qtwayland
    qt6.qtimageformats
    qt6.qtsvg
    kdePackages.kimageformats
  ];

  libraries = with pkgs; [
    # Interface
    qt6.qtdeclarative
    glib

    # Viewers
    mupdf
    mpv-unwrapped
    libass # mpv.pc asks for it
    ffmpeg
    librsvg
    libjpeg
    exiv2
    tree-sitter
    md4c
    yyjson
    libarchive
    assimp
    opencascade-occt
    freetype
    harfbuzz
    icu
    fontconfig

    catch2_3
  ];

  # GTK, which the colors come from, only follows the settings of the desktop if it knows what they look like.
  settingsSchemas = "${pkgs.glib.getSchemaPath pkgs.gsettings-desktop-schemas}";

  # The Thunar plugin alone.
  pluginLibraries = with pkgs; [
    thunar-unwrapped
    gtk3
    xfce4-exo
    libxfce4util
  ];
}
