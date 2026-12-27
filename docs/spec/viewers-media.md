# Viewers: images, video, audio, fonts

## Images

Everything that `QImageReader` can read with the plugins in the dev shell (`qtimageformats`, `kimageformats`: JPEG, PNG, WebP,
AVIF, HEIC, JPEG XL, TIFF, PSD, EXR, XCF, camera RAW, …), and SVG. Shown with `TileSurface`.

- **First picture fast.** In this order, showing whatever comes first and replacing it by the better one:
  1. The thumbnail of the desktop: `$XDG_CACHE_HOME/thumbnails/{xx-large,x-large,large,normal}/<md5 of the URI>.png`, if its
     `Thumb::MTime` fits.
     Else the one that the camera has put into the file (Exiv2). Only for images from 4 megapixels on.
  2. JPEG: the rows as they are decoded, with libjpeg-turbo, because `QImageReader` only returns whole images. Decoding small
     first does not help: most of the time goes into unpacking, which is the same for every size. The half, quarter, … sizes
     grow row by row as well.
  3. The full image. Files that end when the job is cancelled (`CancellableFile`) stop every decoder.
- A selected image is loaded completely up to 50 megapixels, larger ones when they are shown.
- `setAutoTransform(true)`, convert to sRGB if there is a profile, allocation limit 2 GB. From the full image, build half,
  quarter, … sizes in a job; `render` cuts tiles from the best one.
- Opens so that all of it fits, never larger than 100 %. Zoom 5 % to 6400 %; small drawings up to 64 times the size that
  fits. Above 300 % show hard pixels. Transparent parts have a quiet checkerboard. Double click: fit or 100 %.
- Rotating turns the view with an animation (`normal`).
- Header: width × height, megapixels; camera, lens, exposure from EXIF if there are any.
- Animated GIF, WebP and AVIF play (`FramePlayer`, which decodes a few frames ahead in jobs; `AnimatedImage` would do it on the
  GUI thread), and cannot be edited.
- **SVG:** librsvg, `rsvg_handle_render_document` with cairo into each tile. `RsvgHandle` is used by one thread at a time, so
  keep one per worker. Opens at the size of the window. `svgz` too.

### Editing

`e` opens a panel on the right: black and white (switch), brightness, contrast, saturation (-100 to 100), hue (-180° to 180°),
reset. All of them are one 4x5 color matrix, computed by `ColorAdjustments::matrix()` in the order brightness, contrast,
saturation or gray, hue. The GPU uses it for the preview and the CPU for saving, so both give the same (a test compares them, at
most 1 of 255 apart). Weights for gray: 0.2126, 0.7152, 0.0722.

- Brightness doubles or halves the light at 100 and -100. Contrast makes the distance to the middle gray up to three times as large.
  Hue is `hue-rotate()` of CSS.
- Rotation and adjustments of an image are kept (`ImageEdits`, the newest 20 images), also when moving on without
  saving. The header shows a dot next to the name while something is not saved.
- **Save** (`ctrl` + `s`) writes the original again, only if its format can be written; otherwise it does Save as. Work on the
  full image in a job, write with `QSaveFile` to the same folder, keep the permissions. JPEG with quality 95, WebP and AVIF 90.
- **Save as** (`ctrl` + `shift` + `s`): the file dialog of the desktop, with `name-edited.ext` suggested. It is the one of the portal
  (`org.freedesktop.portal.FileChooser`, `FileChooser` in `shell/`). Without a portal the panel shows a field for the path, which
  never replaces a file. If the name has an ending that cannot be written, `.jpg` is suggested, or `.png` with transparent parts.
- Copy EXIF, XMP, IPTC with Exiv2, set the orientation to normal, and drop the thumbnail inside, which would be the old one. The
  image is saved in sRGB, with 16 bits per color if it had them. JPEG has no transparent parts, they become white. If the new
  format has no place for EXIF, a line says that it is gone.
- If the file has changed on disk since it was opened, ask before overwriting it.
- `Document::saved` tells the session about it. It opens the file again and keeps the old picture until the new one is complete.
- Afterwards the preview shows the saved file, and a line says what was saved where. Errors say why and lose nothing.

## Video

libmpv, one for all videos and sounds (`Player`). It starts with the first one and ends 25 seconds after the last one was
closed, because decoding on the graphics card holds 300 MB.

- **`PictureMaker`** lets mpv draw into textures, in a thread and an OpenGL context of its own (`Qt::AA_ShareOpenGLContexts`),
  and `VideoItem` shows the newest one. So a slow picture never holds up the interface, and the first one can be drawn before
  the window opens.
- **`StillReader`** gets single pictures out of the file with FFmpeg: only those that can be decoded alone, on the processor,
  27 ms for 4K. They are what makes it feel quick, because mpv needs 70 ms for the same and 500 ms for its first start.
- Options: `config=no`, `vo=libmpv`, `hwdec=auto-safe`, `keep-open=yes`, `ytdl=no`, `load-scripts=no` and none of the scripts
  that are built in, `osc=no`, `input-default-bindings=no`, `audio-display=no`, `sub-auto=fuzzy`, `access-references=no` (a file
  must not make it read others or the network). On NVIDIA `gpu-hwdec-interop=cuda`, because trying all others takes 350 ms.
- mpv is only called in ways that do not wait for it. Events of the file before are recognized by their playlist entry.
- Opening: the first picture comes from `StillReader`, also when preloading, and mpv takes over once its own is drawn. If mpv has
  to start first, that waits until the window is there (60 ms), or until a file has been selected for a second: starting CUDA
  holds up everything that draws, for up to 200 ms. Then `pause=no`, if `autoplay` is on.
- Closing: `stop`, which frees the decoder. Nothing may be heard after the window is gone.
- **Scrubbing:** on press, remember whether it plays, and pause. While dragging, `StillReader` shows the newest place, one at a
  time (`Latest`). When the pointer rests for 60 ms, and on release: `seek <t> absolute+exact`. The handle follows the pointer,
  not mpv.
- The wheel scrubs too: 2 seconds per step, by touchpad 1 second per 40 pixels, same way of seeking. So do the arrow keys.
- Controls: a bar at the bottom with play, time, scrubber, length, volume with mute; hides after 1.5 seconds without mouse
  movement while playing. A click on the picture plays or pauses. Zoom scales the picture (`0` resets).
- Volume and mute are remembered (`state.json`), start at 70 %.
- Header: size, frame rate, codec, length.
- `w` or the setting shows the waveform above the scrubber, 56 pixels high; it is a scrubber as well.
- The development build decodes on the processor, because CUDA hangs next to the address sanitizer. `tools/bench-video` uses the
  release build. `PEEK_AUDIO_OUTPUT=null`, which `tools/headless` sets, keeps tests silent.

## Audio

The same player without a picture. In the middle the waveform, large, over the whole width; above it title, artist and album
from the tags, and the cover (FFmpeg: stream with `AV_DISPOSITION_ATTACHED_PIC`). Behind everything the colors of the cover, flowing
into each other, at 18 %.

### Waveform

A job with FFmpeg: decode the first audio stream, mix to mono float, and keep minimum, maximum and RMS for 4096 pieces of the
whole length. Publish every 16 ms, cache the result as `waveform`. If there is more than expected, two pieces become one.

Drawn as one node with a color per corner (a shader would save nothing for 600 bars): bars 2 pixels wide with 1 pixel between
them, peaks in `accent` at 45 %, RMS full, what is still to come at 60 % of that, a line at the pointer with its time. New bars
grow from the middle in `normal`.

## Fonts

`ttf otf ttc otc woff woff2`. FreeType reads and draws them, HarfBuzz shapes the samples (`FontFace`), all in jobs, as pictures.
`QFontDatabase::addApplicationFont` would be less work, but removing a font again makes Qt forget all fonts of the interface.

- Left: "Ag" at 160 pixels, whose outline draws itself first; family, style, version, designer, license, number of glyphs.
- Right: "The quick brown fox…" in 12, 16, 24, 36, 48, 72 pixels. If the font lacks Latin letters, use its own sample text (name
  ID 19) or its first letters. A click on it lets one write something else.
- Below, all glyphs in a grid (`GlyphRows`, a picture per row, 56 pixels each) with headings per Unicode block. The one under the
  pointer is shown large in place of "Ag", with code point and name (ICU, which Qt has loaded anyway).
- Variable fonts: a slider for each axis, and buttons for the named instances. They begin with "Regular" if there is one.
- Collections: buttons for each font inside.
