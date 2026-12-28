# Look

A precise instrument made of light: thin lines, clear numbers, things that assemble themselves. No neon, no fake terminal
text, no glow for its own sake. Everything takes its colors from the theme, so it looks right with every one of them.

## Theme

`Theme` is a QML singleton backed by C++. The sources, best first:

1. `QGuiApplication::palette()` and `font()`. With `QT_QPA_PLATFORMTHEME=gtk3` they follow the GTK theme, also while running
   (`QEvent::ApplicationPaletteChange`, `ApplicationFontChange`). GTK only hears of a new theme if it finds the schemas of the
   desktop's settings, so the package brings them in `GSETTINGS_SCHEMA_DIR`, and dconf, which the NixOS module switches on.
2. The KDE color scheme that themez writes for every theme, `$XDG_DATA_HOME/color-schemes/themez.colors`: the colors that a
   Qt palette does not have. Only if its background is almost the
   palette's window color: a theme may give KDE other colors than GTK. Watch the file itself, because it is written in place.
3. The colors of kitty, for code and data: `$XDG_CONFIG_HOME/system-theme/current/kitty-theme.conf` (written by themez), else
   `$XDG_CONFIG_HOME/kitty/current-theme.conf`. Lines like `color4 #8bbcdb`, `foreground`, `background`, and
   `font_family family='…' style='…'` for the monospace font. Watch the folder, not the file, because it gets replaced.
4. Built-in, if there are no colors of kitty: Gruvbox dark or light, by the brightness of the palette's window color.

| Token | From | Used for |
|---|---|---|
| `background` | scheme `BackgroundNormal`, else palette `Window`, which Qt gets slightly wrong | Window |
| `surface` | `background` mixed 6 % with `text` | Header, bars, panels |
| `text`, `textDim` | palette `WindowText`; scheme `ForegroundInactive`, else `text` 62 % mixed into `background` | Text; labels, line numbers |
| `accent`, `onAccent` | palette `Highlight`, `HighlightedText` | Progress, selection, filled controls, outlines, edges of models. Never text: it may be as light as a marker |
| `link` | scheme `ForegroundLink`, else `accent` | Text that stands out, such as bytes that are no characters |
| `line` | `text` at 14 % | Separators, table lines |
| `error`, `warning`, `success` | scheme `ForegroundNegative`, `ForegroundNeutral`, `ForegroundPositive`, else kitty `color1`, `color3`, `color2` | Messages |
| `codeBackground`, `codeText` | kitty `background`, `foreground` | Behind code and its plain text |
| `code[0..15]` | kitty `color0..15` | Highlighting, JSON types, line types of G-code |
| `fontUi`, `fontMono` | application font; kitty font, else `monospace` | |

kitty's `text_fg_override_threshold <n> ratio` belongs to the theme as well: `codeText` and `code[]` with less contrast on
`codeBackground` become darker or lighter until they have it, like in kitty. Paper, for example, has the colors of markers there.

Other than that, peek never adjusts these colors. If something is hard to read, the theme is wrong and gets changed, so that all programs are
better for it. What peek has to do is to put colors on the background that the theme meant them for: `code[]` belongs on
`codeBackground` only, because the terminal can be dark while the windows are light.

A change of the theme fades over 160 ms and must not load the document again.

## Layout

```
┌────────────────────────────────────────────────────────────┐
│ ▣  report.pdf  PDF · 2.4 MB   ‹  3 / 12  ›               ⚙ │  header, 44 px, drag to move the window
├────────────────────────────────────────────────────────────┤
│                                                            │
│                         content                            │  reaches all edges, no margin
│                                                            │
│                    ⟨ − 100 % + │ ⟳ … ⟩                     │  toolbar of the viewer, floats, 40 px
└────────────────────────────────────────────────────────────┘
```

- Header: icon from the icon theme (the same as in Thunar), name (cut in the middle when
  too long, so that the extension stays), facts from the viewer, gear.
- In the middle of the header: `‹` and `›` for the previous and next file, and between them which one of how many this is, in
  the folder or among the selected files. Dimmed if there is no other file, and not there for a file from the command line.
- The toolbar fades in when the mouse moves and out after 1.5 seconds. Every button shows its key in a tooltip.
- There is one tooltip for the whole window (`ToolTips`). It comes after 400 ms, moves to the next button at once, and leaves 100 ms
  after the pointer. A click takes it away.
- The icons of files are found by `IconTheme` and drawn in jobs, when a file is selected. `QIcon::fromTheme` can only do that
  on the GUI thread, and drawing an SVG of some themes takes 100 ms.
- Icons: [Lucide](https://lucide.dev) SVGs (ISC license) in `src/ui/icons`, tinted by `Icon.qml`.
- Spacing in steps of 4, radius 6, numbers in tabular figures.

## Motion

`Motion` holds the only durations and curves: `quick` 90 ms, `normal` 160 ms, `slow` 260 ms, `reveal` 420 ms, all
`OutCubic`; `spring` for things that follow the hand. With `animations` off all of them are 0.

**Animation covers waiting and never adds any.** That means:

- What is ready is in the very first frame and can be used at once. A reveal plays on top of it and never blocks input.
- Was the content ready before the window opened, the reveal is short (`normal`). It only runs long while something is
  still loading.
- An animation that shows loading is driven by real progress wherever there is some.
- Every opening plays the reveal, also of what was closed a moment ago and is still loaded. Nothing is loaded again for that, and
  the camera, the place in a text, the layer of a print and the place in a film stay (`Viewer.replay`).
- The first input (scroll, zoom, key) finishes any running reveal at once.
- Animations run on the render thread: shader uniforms, or `Animator` types for opacity, scale and position. No animated
  layout, no animated width of a text.

| Content | While loading | Reveal |
|---|---|---|
| Text, Markdown, code, tables, JSON, archives | Nothing: the first rows are there faster than an outline could be | Bars at the real places of the texts turn into them from top to bottom |
| PDF, Office | Page frames in their real size, then a thin box around every block of the page | Boxes fill with the page |
| Images | Frame with the real proportions and corner marks; in it the thumbnail if there is one, and the rows that are decoded | Sharpens (blur to none) if it was ready at once |
| Video, audio | Frame; waveform bars grow as they are computed | Picture fades in |
| STL and other meshes | The ground, with a ring that runs outward over it | A scan plane rises: wireframe below it, solid behind |
| STEP | Cloud of points from the file, then edges, then faces ([viewers-3d.md](viewers-3d.md#step)); or like STL, by a setting | |
| G-code | Print bed draws itself | The part prints itself in 1.2 seconds, also while the mouse turns it; layers and moves end that at once |
| Folders | Numbers count up while the folder is being read | |
| Fonts | | The outline of the big letter draws itself, then fills |

`Outline` is the shared item for it: a list of rectangles, drawn as one node with a shader (fill, thin border, sheen by
`time`, `progress` for the change into content).

Moving to the next file: the content changes with a fade of `quick`, no sliding. While a move key is held there is none.
