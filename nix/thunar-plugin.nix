# The part that Thunar loads. Build it with the same nixpkgs as Thunar itself.
{
  lib,
  pkgs,
  stdenv,
  cmake,
  ninja,
  pkg-config,
}:
stdenv.mkDerivation {
  pname = "peek-thunar-plugin";
  version = "0.1.0";
  src = ../plugin;

  nativeBuildInputs = [
    cmake
    ninja
    pkg-config
  ];
  buildInputs = (import ./libraries.nix { inherit pkgs; }).pluginLibraries;

  meta = {
    description = "Opens peek with the Space key in Thunar";
    license = lib.licenses.agpl3Plus;
    platforms = lib.platforms.linux;
  };
}
