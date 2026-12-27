{
  description = "peek – instant file previews for Thunar on Hyprland";

  # The same release as the system: the Thunar plugin is loaded into the installed Thunar, so both must be built against
  # the same glib and GTK.
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-26.05";

  outputs =
    { nixpkgs, ... }:
    let
      inherit (nixpkgs) lib;
      systems = [
        "x86_64-linux"
        "aarch64-linux"
      ];
      forAll = f: lib.genAttrs systems (system: f nixpkgs.legacyPackages.${system});
    in
    {
      devShells = forAll (pkgs: {
        # clangStdenv, so that the compiler, clang-tidy and clangd agree on every flag and header.
        default = (pkgs.mkShell.override { stdenv = pkgs.clangStdenv; }) {
          nativeBuildInputs = with pkgs; [
            # Build
            cmake
            ninja
            pkg-config
            mold
            ccache
            qt6.qtshadertools # compiles shaders

            # Lint, format, LSP
            clang-tools # clangd, clang-tidy, clang-format, matching the compiler
            nixfmt
            shellcheck
            shfmt

            # Debug and profile
            gdb
            samply

            # tools/headless
            dbus
            sway-unwrapped
            wtype
            grim
            jq
            imagemagick

            # Started by peek
            libreoffice
          ];

          buildInputs = with pkgs; [
            # Interface
            qt6.qtbase
            qt6.qtdeclarative
            qt6.qtwayland
            qt6.qtimageformats
            qt6.qtsvg
            kdePackages.kimageformats

            # Viewers
            mupdf
            mpv-unwrapped
            libass # mpv.pc asks for it
            ffmpeg
            librsvg
            exiv2
            tree-sitter
            md4c
            yyjson
            libarchive
            assimp
            opencascade-occt
            freetype
            fontconfig

            # Thunar plugin
            thunar-unwrapped
            gtk3
            xfce4-exo
            libxfce4util

            catch2_3
          ];

          # Qt looks here for plugins and QML modules of programs that are not packaged, such as build/dev/bin/peek.
          QT_PLUGIN_PATH = lib.makeSearchPath "lib/qt-6/plugins" (
            with pkgs;
            [
              qt6.qtbase
              qt6.qtwayland
              qt6.qtimageformats
              qt6.qtsvg
              kdePackages.kimageformats
            ]
          );
          QML_IMPORT_PATH = "${pkgs.qt6.qtdeclarative}/lib/qt-6/qml";

          # The syntax grammars and their queries; peek looks for them here.
          PEEK_GRAMMARS = pkgs.callPackage ./grammars.nix { };

          # Runs tools/check before each commit.
          shellHook = ''
            unset LD_LIBRARY_PATH # libraries of another nixpkgs in there would win over the ones linked here
            git config core.hooksPath .githooks 2>/dev/null || true
          '';
        };
      });
    };
}
