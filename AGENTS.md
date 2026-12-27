# peek

Press Space in Thunar and see the file instantly. C++23, Qt 6 Quick (OpenGL), a small Thunar plugin, NixOS + Hyprland.

- What it should do and feel like: [goal.md](goal.md)
- How it is built: [docs/spec/](docs/spec/README.md). Read its README, then the parts your milestone names. Not everything.

## Commands

Everything runs in the dev shell: `direnv allow` once, or put `nix develop -c` in front.

```sh
cmake --preset dev && cmake --build --preset dev   # debug build with address and undefined behavior sanitizers
tools/test                                         # unit tests that are affected; name end-to-end tests to run them too
tools/format                                       # format everything
tools/check                                        # all of it: format, sizes, build, tests, clang-tidy, qmllint
tools/check --fast                                 # format, sizes and scripts; the commit hook runs this
tools/tidy                                         # the rules of .clang-tidy for what has changed since it last passed
tools/bench-all                                    # every benchmark against its budget, in some minutes; tools/bench-<kind> for one
tools/headless <command>                           # run something in an invisible session of its own
cmake --preset release && cmake --build --preset release   # for every measurement
```

- Keep the rounds short. While working: build, `tools/test`, and only the end-to-end test of what you change (`tools/test gcode`).
  `tools/check` once, when it is done. Nothing that passed runs again until something that it depends on has changed.
- Benchmarks: only those of what you changed. `nix build` only when files, dependencies or the package itself changed.
- Look at your work: `tools/headless sh -c 'build/dev/bin/peek file.png & sleep 1; grim shot.png'`.
- `wtype` needs pauses, because keys pressed right after a window opens or gets the focus are lost:
  `wtype -s 200 -k Down -s 100 -k space -s 200`. Put all keys of a sequence into one call.
- Never test in the real session. It belongs to the user, and so do the Thunar and the peek that run there.
- clangd works out of the box (`.clangd` points at `build/dev`), qmlls too.

## Code

- Functions have at most 200 lines, files at most 800, C++ and QML alike. Those are limits, not goals: split by meaning, and
  long before that if it reads better. Do not raise them.
- The linter is there to help. If a rule keeps complaining about good code, take it out of `.clang-tidy` and say so in the
  commit message, instead of bending the code around it.
- `NOLINT` is only for a false alarm or a C library that leaves no choice, always with the check's name and the reason.
- One class per file. A name says what a thing is; a comment says why, where the code cannot.
- No exceptions in our own code: `std::expected<T, Error>`. Catch the exceptions of libraries where they are called.
- Nothing slow on the GUI or render thread: no file access, no decoding, no waiting. Use `core/JobPool`.
- C handles go into `std::unique_ptr` with a deleter the moment they are created.
- No new dependency without a reason in the commit message. All of them are in `flake.nix` and `cmake/Dependencies.cmake`.
- Tests are for logic that can go wrong: parsers, state machines, layout. Sample files belong in `tests/data`, small and made
  by us. Never put anyone's private files there; this repository is public.

## Commits

- Commit when a milestone or a requested feature is done and `tools/check` passes. Do not push; the user does that.
- Message: what changed and why, in plain words. No `Co-Authored-By`, no "Generated with" lines.
- If something turns out different from the spec, change the spec in the same commit.
