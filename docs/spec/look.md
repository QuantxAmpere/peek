# Look

A precise instrument made of light: thin lines, clear numbers, things that assemble themselves. No neon, no fake terminal
text, no glow for its own sake. Everything takes its colors from the theme, so it looks right with every one of them.

## Theme

`Theme` is a QML singleton backed by C++. The sources, best first:

1. `QGuiApplication::palette()` and `font()`. With `QT_QPA_PLATFORMTHEME=gtk3` they follow the GTK theme, also while running
   (`QEvent::ApplicationPaletteChange`, `ApplicationFontChange`).
2. The colors of kitty, for code and data: `$XDG_CONFIG_HOME/system-theme/current/kitty-theme.conf` (written by themez), else
   `$XDG_CONFIG_HOME/kitty/current-theme.conf`. Lines like `color4 #8bbcdb`, `foreground`, `background`, and
   `font_family family='…' style='…'` for the monospace font. Watch the folder, not the file, because it gets replaced.
3. Built-in: Gruvbox dark or light, by the brightness of the palette's window color.

| Token | From | Used for |
|---|---|---|
| `background` | palette `Window` | Window |
| `surface` | `background` mixed 6 % with `text` | Header, bars, panels, code blocks |
| `text`, `textDim` | palette `WindowText`; 62 % mixed into `background` | Text; labels, line numbers |
| `accent`, `onAccent` | palette `Highlight`, `HighlightedText` | Progress, selection, outlines, edges of models |
| `line` | `text` at 14 % | Separators, table lines |
| `error`, `warning`, `success` | kitty `color1`, `color3`, `color2` | Messages |
| `code[0..15]` | kitty `color0..15` | Highlighting, JSON types, line types of G-code |
| `fontUi`, `fontMono` | application font; kitty font, else `QFontDatabase::FixedFont` | |

Every text color must have a contrast of 4.5 against what is behind it, `textDim` 3. If a theme breaks that, move the color
toward `text` until it fits. Unit-test that with all built-in palettes.

A change of the theme fades over 160 ms and must not load the document again.

## Layout

```
┌────────────────────────────────────────────────────────────┐
│ ▣  report.pdf        PDF · 2.4 MB · 21 pages     3 / 12  ⚙ │  header, 44 px, drag to move the window
├────────────────────────────────────────────────────────────┤
│                                                            │
│                         content                            │  reaches all edges, no margin
│                                                            │
│                    ⟨ − 100 % + │ ⟳ … ⟩                     │  toolbar of the viewer, floats, 40 px
└────────────────────────────────────────────────────────────┘
```

- Header: icon from the icon theme (`QIcon::fromTheme(mime.iconName())`, the same as in Thunar), name (cut in the middle when
  too long, so that the extension stays), facts from the viewer, position when several files are selected, gear.
- The toolbar fades in when the mouse moves and out after 1.5 seconds. Every button shows its key in a tooltip.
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
- The first input (scroll, zoom, key) finishes any running reveal at once.
- Animations run on the render thread: shader uniforms, or `Animator` types for opacity, scale and position. No animated
  layout, no animated width of a text.

| Content | While loading | Reveal |
|---|---|---|
| Text, Markdown, code | Bars at the real line lengths and indents, from the first 64 KB; a sheen moves over them | Bars turn into text from top to bottom |
| PDF, Office | Page frames in their real size, then a thin box around every block of the page | Boxes fill with the page |
| Tables, JSON, archives | Grid lines draw themselves; bars in the cells | Row by row, 12 ms apart, only the first screen |
| Images | Thumbnail if there is one, else frame with the real proportions and corner marks | Sharpens (blur to none) |
| Video, audio | Frame; waveform bars grow as they are computed | Picture fades in |
| STL and other meshes | Bounding box with dimension lines | A scan plane rises: wireframe below it, solid behind |
| STEP | Cloud of points from the file, then edges, then faces ([viewers-3d.md](viewers-3d.md#step)) | |
| G-code | Print bed draws itself | The part prints itself in 1.2 seconds |
| Folders | Numbers count up while the folder is being read | |
| Fonts | | The outline of the big letter draws itself, then fills |

`Outline` is the shared item for it: a list of rectangles, drawn as one node with a shader (fill, thin border, sheen by
`time`, `progress` for the change into content).

Moving to the next file: the content changes with a fade of `quick`, no sliding. While a move key is held there is none.
