# Packaging

## Flake outputs

- `packages.<system>.default`: `nix/package.nix`. `clangStdenv`, `cmake`, `ninja`, `qt6.wrapQtAppsHook`, release build, tests in
  `checkPhase` without the ones that need a GPU. The wrapper
  - sets `PEEK_GRAMMARS`,
  - adds the schemas of the desktop's settings to `GSETTINGS_SCHEMA_DIR`, so that the theme is followed ([look.md](look.md#theme)),
  - puts `libreoffice` and `util-linux` at the end of `PATH`,
  - unsets `LD_LIBRARY_PATH`. If a terminal sets it to libraries of another nixpkgs, the program does not even start.
- `packages.<system>.thunar-plugin`: `nix/thunar-plugin.nix`, builds only `plugin/`, installs to
  `$out/lib/thunarx-3/libpeek-thunar.so`.
- `nixosModules.default`: `programs.peek.enable`, which
  - installs the package,
  - adds the plugin to `programs.thunar.plugins`, built with **the system's** `pkgs`, not the flake's. It gets loaded into the
    system's Thunar and has to use the same glib and GTK,
  - switches on `programs.dconf`,
  - adds the user service.

`devShells.default` keeps working as it is; share the lists of libraries between it and the package.

## Service

```ini
[Unit]
Description=File previews for Thunar
PartOf=graphical-session.target
After=graphical-session.target

[Service]
ExecStart=<package>/bin/peek --daemon
Restart=always
RestartSec=0.5
Slice=session.slice

[Install]
WantedBy=graphical-session.target
```

It needs `WAYLAND_DISPLAY`, `HYPRLAND_INSTANCE_SIGNATURE`, `XDG_CURRENT_DESKTOP` and `QT_QPA_PLATFORMTHEME`. On the target machine all
of them are in the environment of the user manager already (checked).

## Installing

Never change the user's NixOS configuration or dotfiles. Tell them what to add, once milestone 1 is done:

- `nixos-config`: the flake as an input, its module, `programs.peek.enable = true`.
- `hyprland.lua`:

  ```lua
  -- peek opens as a floating window, centered on the active monitor. It chooses its own size.
  hl.window_rule({ match = { class = '^peek$' }, float = true, center = true })
  ```
- Restart Thunar once (`thunar -q`, then `thunar --daemon`), so that it loads the plugin.

## Test on the real desktop

`tools/headless` cannot run Hyprland, so after installing, and after every change to `HyprlandCompositor`, ask the user to go
through this list. `docs/manual-test.md` has it in words that need no knowledge of the code.

- Opens in the middle of the monitor with the pointer or focus, on both monitors, on the current workspace, in front.
- The opening animation of Hyprland looks right, without a white or empty first frame.
- Escape gives the focus back to Thunar.
- Return with `program` and with `thunar`, each with a program that opens a new window and one that is running already.
- Changing the theme with themez changes an open preview.
