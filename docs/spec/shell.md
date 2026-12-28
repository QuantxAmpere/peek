# Shell: window, keys, opening, settings

## Window

One `QQuickWindow` for the whole life of the daemon, with application id `peek`, without its own frame
(`Qt::FramelessWindowHint`; Hyprland draws border, shadow and rounding). It is hidden and shown, never destroyed, with
`setPersistentGraphics(true)` and `setPersistentSceneGraph(true)`.

- Size: the one that someone last gave it, otherwise 72 % of the monitor's width and height, at most 1800x1200, at least 640x420. It
  does not change when moving between files. It is kept in `state.json`, so it survives a restart. On a monitor that is too small
  for it, the window is smaller for as long as it is there, and the size is not forgotten.
- The compositor centers it and puts it on the current workspace (window rule in [packaging.md](packaging.md)).
- Moving: dragging the header calls `startSystemMove()`. Resizing: `startSystemResize()` at the edges, 6 pixels wide.
- When the compositor closes the window, that is the same as Escape.

## Keys

`KeyMap` is one table, checked by a test for conflicts. A dialog that is open gets the keys first, and Escape closes it.
Letters are matched by the character they type, not by their position.

| Key | Everywhere |
|---|---|
| Escape, Space | Close |
| Return | Open in the default program, or in the text editor if the preview shows text |
| `u` `i` `o` `p` | Previous column, next row, previous row, next column in Thunar, like `h` `j` `k` `l` one row up |
| `+` `-`, with or without Shift, `ctrl` + wheel | Zoom; in text-based viewers the text size |
| `0` | Back to the normal zoom |
| `,` | Settings |
| Tab | Text or bytes, for files that can be seen as both; see below |

`h` `j` `k` `l` and the arrows always do the same as each other:

| Viewer | Arrows, `hjkl` | Wheel | Others |
|---|---|---|---|
| Documents, tables, lists | Scroll | Scroll | Page Up / Down, `ctrl` + `u` / `d`, Home / End, `g` / `G` |
| Markdown, JSON | Scroll | Scroll | `s` source |
| Code, also as the source of Markdown and JSON | Scroll | Scroll | `w` wrap lines |
| Spreadsheets | Scroll | Scroll | Tab and `shift` + Tab, or `ctrl` + Page Down / Up, change the sheet |
| Images | Pan, when larger than the window | Zoom at the pointer | `r` / `shift` + `r` rotate, `e` edit, `ctrl` + `s` save, `ctrl` + `shift` + `s` save as |
| Video, audio | ← → 5 seconds, ↑ ↓ 1 minute | Scrub | `s` play or pause, `m` mute, `shift` + ↑ ↓ volume, `w` waveform |
| 3D | Rotate; with `shift` pan | Zoom at the pointer | `f` fit, `w` wireframe, `e` edges (STEP) |
| G-code | ↑ ↓ layers, ← → moves | Zoom at the pointer | `s` play, `c` colors, `t` travel moves, `f` fit, Page Up / Down ten layers, Home / End |

A control that has the focus, such as a slider of the edit panel, takes the keys that it understands first: ← → change it by one,
with `shift` by ten. All others keep their meaning, and Escape gives the focus back.

Scrolling with a held key is one continuous movement, not steps. The wheel over the volume button changes the volume.

## Text and bytes

Everything that is text (code, Markdown, JSON, CSV) can also be seen as bytes, and everything unknown also as text. Whoever teaches
what a file is needs the first, and a file with a strange name the second. The header shows a switch with the two sides, "Text" and
"Binary"; a click on it or Tab changes the side. That counts for this file: the next one opens the way that fits it best.

- `ViewerType::side` says how a viewer shows a file. The other side of text is the viewer `binary` (all bytes, nothing else), the
  other side of everything unknown is the viewer `code`, and back leads to the viewer that the file would get anyway.
- Files with a viewer for something else (images, PDF, 3D, …) have no switch.
- A file that could not be opened shows the error card with its bytes, and can be read as text from there.

## Opening

Return closes the preview at once and opens the file:

1. Folder, opened from Thunar: send `enter`, and give Thunar the focus.
2. Shown as text (code, Markdown, JSON, CSV, or anything else switched to text): the program for `text/plain`, whatever is set for the
   type of the file, so `code.py.bak` and a CSV file go to the editor. Only web pages (`text/html`) go on to the next step.
3. `g_file_query_default_handler()` finds the program. If there is none and the MIME type inherits `text/plain`, use the
   editor, as without a program for `text/plain`: `$VISUAL`, `$EDITOR`, then `nvim`, in a terminal.
4. Programs with `Terminal=true` (Neovim, for example) run in the terminal from the settings. GLib only knows a fixed list of
   terminals without kitty, so build the command from the desktop file's `Exec` line yourself.
5. Start it with `systemd-run --user --scope --collect --quiet --`, otherwise it would be killed whenever the daemon
   restarts. Without systemd, start it directly.

No program found: the preview stays and a line at the bottom says so.

## Focus

The preview takes the focus when it opens. When it closes without opening anything, the focus goes back to the Thunar window
that it came from. Hyprland does that by itself once the window of peek is gone, and leaves the mouse where it is. Its dispatcher
would move the mouse into the middle of the window, so it is only used if another window has the focus 100 ms later. Never change a
setting of Hyprland for this: they count for all programs.

After Return, `focusAfterOpen` decides:

- `program`: a new window gets the focus from the compositor by itself. If the program was running already and only shows an
  `urgent` event within 3 seconds, focus that window.
- `thunar`: focus Thunar at once, and again after the first `openwindow` event of the next 10 seconds that is not from peek.

## Hiding Thunar

With `hideThunar`, the window of Thunar that the file was opened from goes away. `ThunarHider` decides when:

1. The first window that opens within 10 seconds after Return is the one of the program; so is one that was there already and is
   `urgent` within 3 seconds. Only then Thunar goes away: if the program does not start, nothing is lost. The program gets the focus,
   whatever `focusAfterOpen` says.
2. Without `bringThunarBack`, the window is closed as if with its button. Thunar asks before closing several tabs.
3. With `bringThunarBack`, it is only hidden, by the plugin, and keeps everything: folder, selection, scroll position, tabs. When the
   window of the program is closed, it is shown again and gets the focus. Every window of Thunar has a program of its own.
4. If the program's first window closes within these 10 seconds and it had opened another one, that one counts: LibreOffice shows a
   picture while it starts.
5. If the daemon ends, the plugin shows all hidden windows at once. A window must never get lost.

This needs a compositor that tells about windows. With `NullCompositor`, Thunar stays where it is. In `tools/headless`,
`tests/tools/hyprland` makes sway talk like Hyprland.

## Compositor

```cpp
class Compositor {  // HyprlandCompositor, and NullCompositor for everything else
 public:
  virtual std::optional<QSize> currentMonitorSize() const = 0;  // kept up to date by events, never asks
  virtual void rememberOrigin() = 0;                            // the active window when Space was pressed
  virtual void focusOrigin() = 0;
  virtual void focusNextWindow(Target target) = 0;              // the rules under "Focus"

 Q_SIGNALS:                                                     // of all programs but peek
  void windowOpened(const QByteArray& window, const QByteArray& program);
  void windowClosed(const QByteArray& window);
};
```

Hyprland: requests go to `$XDG_RUNTIME_DIR/hypr/$HYPRLAND_INSTANCE_SIGNATURE/.socket.sock` (one connection per request, for
example `j/activewindow`), events come from `.socket2.sock` as lines like `openwindow>>address,workspace,class,title`,
`closewindow>>address`, `urgent>>address`, `activewindowv2>>address`, `focusedmonv2>>name,workspace`. All asynchronous. Focus with
`dispatch hl.dsp.focus({ window = "address:0x…" })`; if the answer is not `ok`, use `dispatch focuswindow address:0x…` from
then on (configuration not in Lua).

## Settings

`settings.json`. Missing or broken values fall back to the default, and unknown ones survive saving. Changes from outside
are picked up while running.

| Key | Default | In the dialog |
|---|---|---|
| `focusAfterOpen`: `program` or `thunar` | `program` | "After opening a file, focus: the program / Thunar" |
| `hideThunar` | `false` | "Hide Thunar after opening a file" |
| `bringThunarBack` | `false` | "Bring Thunar back when that window closes", only together with the one above |
| `autoplay` | `true` | "Play video and audio right away" |
| `videoWaveform` | `false` | "Show the waveform in videos" |
| `wrapLines` | `false` | Not there: `w` in a text changes it |
| `animations` | `true` | "Animations" |
| `stepAnimation`: `points` or `plane` | `points` | "Animation of STEP files: Points, edges, faces / Like STL", also for IGES and BREP |
| `terminal` | `kitty --single-instance` | "Terminal for programs that need one" |
| `textSize`: pixels, 6 to 48 | 13 | "Text size" |
| `binaryTextSize`: pixels, 6 to 48 | 13 | "Text size of the binary view" |
| `rememberZoom` | `true` | "Remember the text size after zooming" |

**Text sizes.** `TextSizes` in `ui/` has two of them, one for everything that is rows of text (code, Markdown, JSON, tables, lists of
files) and one for bytes. Each begins with the size from the settings; `+`, `-` and `ctrl` + wheel change it for all viewers of its
kind, and `0` goes back. With `rememberZoom`, the zoomed size is kept in `state.json`; without, the next file starts with the size
from the settings. A new size in the settings counts at once. The first row that is seen stays where it is.

The gear in the header opens the dialog: a panel in the middle over the dimmed preview, every change applies and saves at
once, Escape or a click outside closes it. It can be used with Tab, arrows and Return alone.
