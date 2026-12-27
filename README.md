# peek

Select a file in Thunar, press Space, and see it instantly. Like Quick Look on macOS, for Thunar on Hyprland.

**Status:** planned, not built yet. There is a [goal](goal.md), a [specification](docs/spec/README.md) and a development
environment.

## Development

NixOS or Nix with flakes:

```sh
direnv allow     # once; or enter the shell by hand with `nix develop`
cmake --preset dev && cmake --build --preset dev && ctest --preset dev
tools/check      # format, size limits, build, tests, linters
```

[AGENTS.md](AGENTS.md) has the rules for the code.

## License

[AGPL-3.0-or-later](LICENSE), because the PDF engine, MuPDF, is.
