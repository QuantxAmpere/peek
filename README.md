# peek

Select a file in Thunar, press Space, and see it instantly. Like Quick Look on macOS, for Thunar on Hyprland.

**Status:** PDFs, images, video, audio, Markdown, source code, JSON, CSV, 3D models, STEP files, G-code, Office documents,
spreadsheets, fonts, archives and folders work. Of all other files, peek shows the details and the bytes. The
[specification](docs/spec/README.md#milestones) says what comes next, the [goal](goal.md) where it is going.

## Installing

With NixOS and flakes. Add the input and the module:

```nix
inputs.peek.url = "github:QuantxAmpere/peek"; # or "path:/home/you/projects/peek"

# in the modules of your system:
inputs.peek.nixosModules.default
{ programs.peek.enable = true; }
```

Leave out `inputs.peek.inputs.nixpkgs.follows`; the Thunar plugin is built with your system's packages anyway. Then tell
Hyprland to let the preview float (`hyprland.lua`):

```lua
-- peek opens as a floating window, centered on the active monitor. It chooses its own size.
hl.window_rule({ match = { class = '^peek$' }, float = true, center = true })
```

After switching, log in again, or run `systemctl --user start peek` and restart Thunar once with `thunar -q`. Then go through
[docs/manual-test.md](docs/manual-test.md).

## Development

NixOS or Nix with flakes:

```sh
direnv allow     # once; or enter the shell by hand with `nix develop`
cmake --preset dev && cmake --build --preset dev && tools/test --all
tools/check      # format, size limits, build, tests, linters
```

[AGENTS.md](AGENTS.md) has the rules for the code.

## License

[AGPL-3.0-or-later](LICENSE), because the PDF engine, MuPDF, is.
