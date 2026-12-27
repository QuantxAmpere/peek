# Specification

How [peek](../../goal.md) gets built. `goal.md` says what it should do; where the two disagree, `goal.md` wins and this
gets corrected.

"Must" is a requirement. Numbers without a comment are starting values that may be tuned by eye. Signatures show the
intended shape; better names or details are fine, another architecture is not.

| Part | Content |
|---|---|
| [architecture.md](architecture.md) | Processes, folders, jobs, documents, protocol, caches, errors |
| [thunar-plugin.md](thunar-plugin.md) | The part inside Thunar |
| [shell.md](shell.md) | Window, keys, moving through files, opening, focus, settings |
| [look.md](look.md) | Theme, layout, animations |
| [performance.md](performance.md) | Budgets, warm-up, preloading, how to measure |
| [building-blocks.md](building-blocks.md) | What several viewers share: tiles, scrolling, text, rows, tables |
| [viewers-documents.md](viewers-documents.md) | PDF, Office, code, Markdown, JSON, CSV and spreadsheets |
| [viewers-media.md](viewers-media.md) | Images, video, audio, fonts |
| [viewers-3d.md](viewers-3d.md) | Meshes, STEP, G-code |
| [viewers-files.md](viewers-files.md) | Folders, archives, everything else |
| [packaging.md](packaging.md) | Nix package, NixOS module, installation |

## Decisions

| Decision | Reason |
|---|---|
| A resident program plus a Thunar plugin, no fork | The plugin can do everything that is needed; see "Verified" |
| C++23 and Qt 6.11 Quick | Animations, text, video and custom 3D in one scene drawn by the GPU; the theme comes for free |
| OpenGL, not Vulkan | mpv's render API needs it, and the first frame comes sooner (1 ms against 4 ms) |
| MuPDF, not PDFium | About as fast on one thread, but can draw one page on several threads and opens files in under 1 ms |
| License AGPL-3.0-or-later | MuPDF's license |
| Formats that are risky to parse load in `peek-worker` | A broken STEP file must not take the preview down |
| No web engine | HTML comes later; Markdown is drawn natively |
| The system's nixpkgs release, not unstable | The plugin must match the installed Thunar |

## Verified

Tried out on the target machine on 2026-12-27 (RTX 3070 Mobile, driver 595.71, Ryzen 7 5800H, 2560x1600 at 165 Hz, Thunar
4.20.9, Hyprland 0.56.2), with throwaway code. Rely on these.

- An out-of-tree plugin gets Space before Thunar does, in the icon, compact and details view, in new tabs too.
- Typing a space in type-ahead search, the location bar and the rename dialog still works, without any special case.
- `notify::selected-files` on a view reports every change of the selection. It often fires twice, first with an empty list.
- Setting `selected-files` selects, moves the cursor and scrolls, also while Thunar does not have the focus.
- Setting `current-directory` on the Thunar window enters a folder in the same tab.
- A hidden `QQuickWindow` shows its first frame 1 ms after `show()`. The very first time takes 142 ms, or 23 ms when
  `grabWindow()` was called on the hidden window before.
- A bare Qt Quick window takes about 200 MB of memory (PSS), most of it Qt, GTK and the NVIDIA driver.
- MuPDF at 1600 pixels page width: median 16 ms per page on 8 threads for heavy portfolios (48-66 ms on one), 1-22 ms for
  normal documents, 217 ms for the worst page.
- STEP, 2.5 MB with 1870 faces: 181 ms reading, 717 ms converting, 127 ms meshing.
- LibreOffice: 1 s to start, 2.5 s more for a docx, 5 s more for a pptx. Works without network in `unshare -rn`.
- `hyprctl dispatch 'hl.dsp.focus({ window = "address:0x…" })'` focuses a window. With a Lua configuration the old syntax
  (`focuswindow address:…`) is an error.
- The address sanitizer takes over `dlopen()`, so NVIDIA's driver does not find its own parts and OpenGL does not start.
  `tools/headless` sets `LD_LIBRARY_PATH` for that. The program itself sets `protect_shadow_gap=0`.
- `wtype` numbers its keys in the order of their first use, and GTK keeps the numbers of an earlier call. `press` in
  `tests/e2e/lib.sh` names all keys every time, so that they stay the same.
- `QGuiApplication::quit()` asks the window first, which never closes. Use `exit(0)`.
- Hyprland cannot run invisibly on NVIDIA, so `tools/headless` uses sway. What only Hyprland does is behind an interface
  ([shell.md](shell.md#compositor)) and gets a short manual test by the user.

## Milestones

In this order. Each one ends with something that works, `tools/check` passing, and one commit or more. Do not start the
next one with a "done when" still open; if one cannot be met, write down why, here, and ask the user.

### 0. Development environment (done)

Dev shell, build, linters, formatter, size limits, commit hook, `tools/headless`.

### 1. Space opens a window (done)

Read: architecture, thunar-plugin, shell, look, performance, viewers-files ("Everything else"), packaging.

Daemon, command line, protocol, plugin, session, window with header, theme, jobs, the "everything else" viewer,
`tools/bench-open`, Nix package and NixOS module. Return opens files, and the settings have their dialog.

Done when:
- In `tools/headless`: Space opens, `u` `i` `o` `p` move Thunar's selection and the preview follows, a changed selection in
  Thunar updates the preview, Space and Escape close, Return opens. All of that as an automated test.
- `tools/bench-open`: 60 ms or less from the key press to the first frame (95th percentile).
- Killing the daemon and pressing Space again works. Killing and restarting Thunar works.
- `nix build` works and the user has been told how to install it ([packaging.md](packaging.md)).

### 2. Images (done)

Read: building-blocks (tiles, zoom), viewers-media (images). Images and SVG with zoom, pan and rotate, and the reveal
animations. Filters and saving come in milestone 11.

Done when: a 100-megapixel image zooms without a dropped frame, a 24-megapixel JPEG shows something within 100 ms of the
key press without having been preloaded, and SVG stays sharp at every zoom.

### 3. PDF

Read: building-blocks, viewers-documents (PDF). The most important viewer; take the time.

Done when: every number under "PDF" in [performance.md](performance.md#pdf) is met with the benchmark, **and the user has
scrolled through their own PDFs and says it is at least as smooth as pdf.js**.

*Built, and all numbers are met. Open: the user's own PDFs ([manual test](../manual-test.md), step 10), which nobody else can
judge. The user asked to go on with the next milestones in the meantime.*

### 4. Text (done)

Read: building-blocks (text, rows, tables), viewers-documents. Code, Markdown, JSON, CSV.

Done when: a 20 MB log, a 200 MB CSV, a 50 MB JSON file and a 1 MB Markdown file open within the budget and scroll without
dropped frames, and highlighting matches the theme.

*Built; all of it is met (`tools/bench-text`).*

### 5. Video and audio (done)

Read: viewers-media. Done when: dragging the scrubber on a 4K H.264 file follows the mouse with 20 new pictures per second
or more, waveforms appear within 100 ms and fill in, and memory is back to idle after closing.

*Built; all of it is met (`tools/bench-video`). "Back to idle" means within the 50 MB of the budget, because the graphics driver
keeps some of it.*

### 6. Folders, archives, fonts (done)

Read: viewers-files, viewers-media (fonts). Done when: a folder with 500 000 files keeps the interface smooth while it is
being counted, and a 10 GB tar.gz can be closed at any moment.

*Built; both are met (`tools/bench-files`). The tar.gz was tried by hand, because it takes too much room to be made for every
benchmark: nothing of the reading was left in the second after closing.*

### 7. Meshes (done)

Read: viewers-3d. STL first, then the other mesh formats. Done when: an STL with 2 million triangles turns at the full
frame rate and a 20 MB STL is visible within 150 ms.

*Built; both are met (`tools/bench-models`).*

### 8. G-code (done)

Read: viewers-3d (G-code). Done when: a file with 5 million moves turns at the full frame rate, the layer slider follows the
mouse, the simulation plays, **and the user finds it crazy cool**.

*Built; the first three are met (`tools/bench-gcode`), and the user is in love with it. Tried with the output of
OrcaSlicer 2.3.2 for a Voron; the words of Bambu Studio, PrusaSlicer and Cura are only tested with small pieces, a real file of each
would be a good test.*

### 9. Sizes that stay, and both sides of a file (done)

Read: shell (window, keys, settings), viewers-files ("Everything else"), viewers-documents (code). Asked for by the user on
2026-12-27, after trying out milestone 8.

Done when:
- A window that someone resized has that size again after a restart, also if it was opened on a smaller monitor in between.
- The settings have the text size, an independent one for bytes, and whether zooming is remembered. Zooming works in the byte
  view as well, and a zoomed size survives other files, other formats and a restart, unless that is switched off.
- Tab and a click in the header switch between text and bytes, for text files and for unknown ones, and `code.py.bak` opens as
  Python.

*Built; all of it is an automated test (`tests/e2e/sizes.sh`).*

### 10. STEP and Office

Read: viewers-3d (STEP), viewers-documents (Office, spreadsheets). Done when: the point cloud shows within 150 ms, a second
opening of the same STEP or Office file takes no longer than any other file, and a crash of the worker shows an error card
while everything else keeps working.

*Built and measured; the numbers are in [performance.md](performance.md). `tests/e2e/step.sh` and `office.sh` test the rest.*

### 11. Image editing and polish

Read: viewers-media (editing). Filters, save, save as. Then go through `goal.md` line by line with the user.

*Built (`tests/e2e/editing.sh`), and every line of `goal.md` compared with what is there. Whether it feels right is up to the user.*

### 12. Hiding Thunar

Read: shell (opening, focus, settings, compositor). Asked for by the user on 2026-12-27.

Done when: with "Hide Thunar after opening a file", Return makes the Thunar window go away once the program's window is there, and
with "Bring Thunar back when that window closes", closing it brings Thunar back to the same folder with the same file selected.
The second can only be chosen together with the first. Both are off by default.

*Built; all of it is an automated test (`tests/e2e/hiding.sh`), with sway in the place of Hyprland.*
