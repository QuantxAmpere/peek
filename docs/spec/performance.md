# Performance

"Buttery smooth" is a requirement with numbers. They count for the `release` preset, on the 2560x1600 screen at 165 Hz, where
a frame has 6 ms.

## Budgets

| What | 95th percentile | Never above |
|---|---|---|
| Space to first frame of the window | 60 ms | 150 ms |
| Space to content, preloaded | 80 ms | 150 ms |
| Space to content, not preloaded: images, text, PDF up to 50 MB, folders, STL up to 20 MB | 150 ms | 300 ms |
| Move key to content, preloaded or small | 50 ms | 150 ms |
| Frames that miss their time while scrolling, zooming, rotating, scrubbing | 0.5 % | 3 in a row |
| Daemon idle: CPU | 0, no timers running | |
| Daemon idle: memory (PSS) | 350 MB | 450 MB |
| Memory 60 seconds after closing a large file | idle + 50 MB | |
| Warm-up after login | 5 s of CPU time at nice 10 | |

"Content" is the first frame with something real from the file, not an outline.

### PDF

Measured with `peek --bench pdf-scroll <file>` on the test set below.

- No frame does any rasterization. Uploading textures takes at most 2 ms per frame.
- While scrolling at up to 6000 px/s, every visible part of a page shows at least the low-resolution picture, always, after
  the first 300 ms.
- Within 120 ms after scrolling or zooming stops, everything visible is sharp (95th percentile; 300 ms for pages that take
  longer than 150 ms to draw).
- Zooming with the wheel changes the picture in the next frame.
- Reopening a PDF lands on the same place in the first content frame.

Measured on 2026-12-27 with `tools/bench-pdf`: no blank page in any file, at most 0.2 % missed frames, sharp after 59 ms (text),
143 ms (vectors) and 243 ms (photos).

Test set: MuPDF makes it itself (`tests/data/make-pdfs`): 300 pages of text, 40 pages with large photos, 20 pages with 20 000
vector paths each, 3000 short pages, one A0 poster, pages of different sizes. The user's own files are the final test.

### Images

Measured with `tools/bench-image`, on photos that it makes itself.

- A JPEG of 24 megapixels that was not preloaded shows something within 100 ms. (Its first rows. Progressive JPEGs only have
  rows after the whole file was unpacked.)
- Zooming an image of 100 megapixels misses no frame (`peek --bench image-zoom <file>`).

## Text

Test set: `tests/data/make-texts`: a log of 20 MB, a CSV file of 200 MB, JSON of 50 MB, Markdown of 1 MB, C++ of 4 MB. Measured
on 2026-12-27 with `tools/bench-text`, scrolling with up to 11 000 pixels per second: at most 0.24 % missed frames, never two
in a row. The content is there after at most 132 ms, not preloaded (JSON; the others need less than 25 ms).

Fonts are what makes the first opening slow: Qt loads each size and style anew in every thread. So the files that
the viewers warm up with contain every style that they use, and the warm-up waits until they are loaded.

## Video and audio

Measured on 2026-12-27 with `tools/bench-video`, on a video of 4K at 60 pictures per second and an hour of MP3:

- Dragging the scrubber shows 28 new pictures per second, and scrubbing with the wheel misses 0.12 % of the frames.
- The first picture is there after less than 100 ms, not preloaded. It moves about half a second after the first video was opened,
  later ones after 110 ms.
- The waveform starts after 18 ms.
- Memory half a minute after closing: 25 MB more than before. While a 4K video is open, 610 MB.

## Folders, archives, fonts

Measured on 2026-12-27 with `tools/bench-files`, on a folder with 500 000 files, 125 000 of them in 250 folders: it is listed
after 350 ms, and scrolling while the files are counted misses 0.3 % of the frames. Its name, permissions and file system are there
after 30 ms.

## Models

Measured on 2026-12-27 with `tools/bench-models`: turning a model with 2 million triangles misses 0.1 % of the frames, and an STL
file of 20 MB is there after 18 ms. One with 100 MB takes 61 ms. The points of a STEP file of 8 MB
that was never opened before are there after 30 ms, 42 ms at most.

## Office

Measured on 2026-12-27 with `tools/bench-office`, on files that were never opened before: the draft of a text or of slides, or the
spreadsheet itself, is there after 53 ms, 79 ms at most. Of a spreadsheet with 200 000 rows, the first ones are there after 104 ms,
because only the beginning of the sheet is unpacked for them, and all after 3 seconds. LibreOffice needs 1.5 to 4 seconds for the
real pages.

## G-code

Measured on 2026-12-27 with `tools/bench-gcode`: with 5 million moves, turning, dragging the layers and playing each miss 0 to 0.2 % of
the frames. Reading runs at 220 to 260 MB per second: the 137 MB of that file take 0.6 seconds, and the first layers are there long
before. Such a print takes 450 MB of memory while it is shown. 11 MB of G-code are there after 2 ms, 55 ms at most.

## Memory

glibc keeps freed memory per thread and raises its own limits for that, so `main.cpp` sets them: four arenas, at most 4 MB unused at
the end of each, and blocks of 4 MB and more straight from the system. That leaves 25 MB instead of up to 80 MB after a video, and
saves 15 MB when idle.

## Preloading

`Session` starts loading when a file is selected, before Space. `Preload` of the type decides:

| Rule | Types |
|---|---|
| `kAlways` | Images, PDF, text and everything made of it, fonts, folder (details, not the counting), archives, video and audio (opened, paused at the first picture, silent) |
| `kAfterPause`: selected for 150 ms | STL and other meshes, G-code, STEP, Office |
| `kNever` | Files that are not local |

Preloading reads at most 256 MB, uses only the two preload threads (except the worker process and LibreOffice, which get nice
10), and is cancelled when the selection changes. Finished caches (mesh, Office) stay.

## Warm-up

2 seconds after the daemon has started, one step at a time and only while nothing is shown:

1. Create the window and call `grabWindow()` while it is hidden. That creates the OpenGL context and compiles the shaders.
   *Verified: brings the first opening from 142 ms to 23 ms.*
2. For each viewer: create its QML, give it a tiny built-in document (`src/viewers/<name>/warmup.*`, a few KB), grab a frame.
3. Create the mpv handle and its render context.
4. Run `peek-worker` and `soffice --version` once, so that their files are in the page cache.

When a preview is requested in the middle of it, the warm-up pauses after the current step (none may take over 150 ms).

## Rules for smooth frames

- Create textures in the `BGRA8` premultiplied format, off the render thread as `QImage`, and hand over at most 2 ms worth of
  uploads per frame. The rest waits for the next frame.
- `updatePaintNode` reuses nodes and allocates nothing while scrolling.
- No `ShaderEffectSource`, `layer.enabled` or `clip` with rounded corners on large content.
- Only ask for a new frame when something changes. A still preview draws nothing.
- Data that jobs hand over is moved, not copied.

## Measuring

`PEEK_TRACE=<file>` writes one line of JSON per event with its `CLOCK_MONOTONIC` time: `key` (the plugin's `time`),
`request`, `show`, `first_frame`, `content`, `ready`, `job`, `slow_event`, `missed_frame`, and `model` for every frame of a 3D model:
how much of its points, edges and faces is seen. It costs nothing when off.

- `tools/bench-open [files...]` starts Thunar, the plugin and the daemon in `tools/headless`, presses Space 20 times per file,
  cold and preloaded, and prints the median, the 95th percentile and the maximum of the times above.
- `peek --bench <pdf-scroll|text-scroll|image-zoom|video-scrub|model-turn|layer-drag|print> <file>` plays a fixed script of input
  for 10 seconds and prints JSON: frames, missed, longest gap, 95th percentile, and what applies of `blank_ms`, `sharp_after_ms`,
  `pictures_per_second`.
- The script always asks for the next frame, because a pause would look like a missed one.
- `tools/bench-all` runs every benchmark against the budgets and fails if one is not met. It takes minutes, so run it
  before a release. Before a commit, run only the benchmarks of what it changes (`tools/bench-gcode`), and put their numbers into the
  commit message.

Frame times come from `QQuickWindow::frameSwapped`; the headless screen runs at 165 Hz too. Before believing a bad number, run
it three times (`tools/bench-pdf` does that by itself), and look at it with `samply record`. The first run of a file is the
worst one: up to 0.7 % instead of 0.1 % of the frames, probably because the graphics card has not clocked up yet.
