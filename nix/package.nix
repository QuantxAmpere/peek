# The program: daemon, command line and everything that they need while running.
{
  lib,
  pkgs,
  clangStdenv,
  qt6,
  libreoffice,
  util-linux,
  shared-mime-info,
  makeFontsConf,
  dejavu_fonts,
}:
let
  shared = import ./libraries.nix { inherit pkgs; };
in
clangStdenv.mkDerivation {
  pname = "peek";
  version = "0.1.0";

  src = lib.fileset.toSource {
    root = ../.;
    fileset = lib.fileset.unions [
      ../CMakeLists.txt
      ../cmake
      ../src
      ../plugin
      ../tests
    ];
  };

  nativeBuildInputs = shared.tools ++ [ qt6.wrapQtAppsHook ];
  # The plugin gets a package of its own, but its tests run here.
  buildInputs = shared.qtPlugins ++ shared.libraries ++ shared.pluginLibraries;

  cmakeBuildType = "RelWithDebInfo";

  doCheck = true;
  # The end-to-end tests need a graphics card.
  checkPhase = ''
    runHook preCheck
    export QT_PLUGIN_PATH=${lib.makeSearchPath "lib/qt-6/plugins" shared.qtPlugins} HOME=$TMPDIR
    export XDG_DATA_DIRS=${shared-mime-info}/share PEEK_GRAMMARS=${pkgs.callPackage ../grammars.nix { }}
    export FONTCONFIG_FILE=${makeFontsConf { fontDirectories = [ dejavu_fonts ]; }}
    ctest --output-on-failure --label-exclude e2e -j $NIX_BUILD_CORES
    runHook postCheck
  '';

  postInstall = ''
    rm -r $out/lib/thunarx-3
    rmdir --ignore-fail-on-non-empty $out/lib
  '';

  # A terminal may set LD_LIBRARY_PATH to libraries of another nixpkgs, and then the program would not even start.
  qtWrapperArgs = [
    "--unset LD_LIBRARY_PATH"
    "--prefix GSETTINGS_SCHEMA_DIR : ${shared.settingsSchemas}"
    "--set PEEK_GRAMMARS ${pkgs.callPackage ../grammars.nix { }}"
    "--suffix PATH : ${
      lib.makeBinPath [
        libreoffice
        util-linux
      ]
    }"
  ];

  meta = {
    description = "Instant file previews for Thunar";
    license = lib.licenses.agpl3Plus;
    mainProgram = "peek";
    platforms = lib.platforms.linux;
  };
}
