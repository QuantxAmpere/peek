{
  description = "peek – instant file previews for Thunar on Hyprland";

  # The same release as the system: the Thunar plugin is loaded into the installed Thunar, so both must be built against
  # the same glib and GTK.
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-26.05";

  outputs =
    { self, nixpkgs, ... }:
    let
      inherit (nixpkgs) lib;
      systems = [
        "x86_64-linux"
        "aarch64-linux"
      ];
      forAll = f: lib.genAttrs systems (system: f nixpkgs.legacyPackages.${system});
    in
    {
      packages = forAll (pkgs: {
        default = pkgs.callPackage ./nix/package.nix { };
        thunar-plugin = pkgs.callPackage ./nix/thunar-plugin.nix { };
      });

      nixosModules.default = import ./nix/module.nix { inherit (self) packages; };

      devShells = forAll (
        pkgs:
        let
          shared = import ./nix/libraries.nix { inherit pkgs; };
        in
        {
          # clangStdenv, so that the compiler, clang-tidy and clangd agree on every flag and header.
          default = (pkgs.mkShell.override { stdenv = pkgs.clangStdenv; }) {
            nativeBuildInputs =
              shared.tools
              ++ (with pkgs; [
                ccache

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
                dconf # changes the theme
                imagemagick
                ffmpeg-headless # makes videos and sounds for the tests

                # tests/tools/pointer: a mouse for tools/headless
                wayland
                wayland-scanner
                wlr-protocols

                # Started by peek
                libreoffice
              ]);

            buildInputs = shared.qtPlugins ++ shared.libraries ++ shared.pluginLibraries;

            # Qt looks here for plugins and QML modules of programs that are not packaged, such as build/dev/bin/peek.
            QT_PLUGIN_PATH = lib.makeSearchPath "lib/qt-6/plugins" shared.qtPlugins;
            QML_IMPORT_PATH = "${pkgs.qt6.qtdeclarative}/lib/qt-6/qml";

            GSETTINGS_SCHEMA_DIR = shared.settingsSchemas;
            GIO_EXTRA_MODULES = "${pkgs.dconf.lib}/lib/gio/modules";

            # The syntax grammars and their queries; peek looks for them here.
            PEEK_GRAMMARS = pkgs.callPackage ./grammars.nix { };

            shellHook = ''
              unset LD_LIBRARY_PATH # libraries of another nixpkgs in there would win over the ones linked here
            '';
          };
        }
      );
    };
}
