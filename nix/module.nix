# programs.peek.enable = true;
{ packages }:
{
  config,
  lib,
  pkgs,
  ...
}:
let
  cfg = config.programs.peek;
in
{
  options.programs.peek = {
    enable = lib.mkEnableOption "peek, instant file previews for Thunar";
    package = lib.mkOption {
      type = lib.types.package;
      default = packages.${pkgs.stdenv.hostPlatform.system}.default;
      defaultText = lib.literalExpression "peek's own package";
      description = "The package with the program.";
    };
  };

  config = lib.mkIf cfg.enable {
    environment.systemPackages = [ cfg.package ];

    # With the system's own packages: it is loaded into the system's Thunar and has to use the same GLib and GTK.
    programs.thunar.plugins = [ (pkgs.callPackage ./thunar-plugin.nix { }) ];

    # Where themes are set, and how programs hear about a new one.
    programs.dconf.enable = lib.mkDefault true;

    systemd.user.services.peek = {
      description = "File previews for Thunar";
      partOf = [ "graphical-session.target" ];
      after = [ "graphical-session.target" ];
      wantedBy = [ "graphical-session.target" ];
      # NixOS would set a PATH with nothing but coreutils, and the programs that open files would not be found.
      environment.PATH = lib.mkForce null;
      serviceConfig = {
        ExecStart = "${lib.getExe cfg.package} --daemon";
        Restart = "always";
        RestartSec = 0.5;
        Slice = "session.slice";
      };
    };
  };
}
