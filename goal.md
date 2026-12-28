# peek

Select a file in Thunar, press Space, and see it instantly. Like Quick Look on macOS, but with more formats, and it looks
better.

This file says what peek should do and how it should feel. It does not say how to build it.

## Opening and closing

- Space in Thunar opens a preview of the selected file or folder.
- The preview opens on the current workspace, centered on the current monitor, in the foreground, and takes the focus.
- Escape closes it. Space closes it too. The mouse stays where it is.
- The window can be moved around.
- Thunar stays Thunar: typing a space while renaming, searching or entering a path still types a space.

## Moving through files

- `u` `i` `o` `p` go to other files while the preview is open. They work like `h` `j` `k` `l`, one row up.
- Buttons in the middle of the top row do the same as `u` and `p`, and show which file of how many this is.
- After the last file comes the first one again, and the other way around. Holding a key stops at the end.
- They move the real selection in Thunar, so both windows always show the same file.
- If the selection changes in any other way, such as a click in Thunar, the preview follows.

## Keys and mouse inside a preview

- The mouse wheel and Page Up / Page Down scroll PDFs and other long files.
- The mouse wheel also scrubs audio and video.
- The arrow keys and `h` `j` `k` `l` move inside the file, and scrub audio and video.
- `shift` with `+` / `-` zooms in and out: PDF, video, images and so on. In text-based previews it zooms the text, and in binary
  files the bytes. So does `ctrl` with the mouse wheel. The new text size stays, also after a restart.
- The window keeps the size that I gave it until I change my mind, also after a restart.
- Tab, or a click in the top row, switches between text and binary: a file with a strange name can be read as text, and a text file
  can be looked at as bytes.

## Opening a file for real

- Return opens the previewed file in its default program, whatever its type, and closes the preview. Everything that is shown as
  text opens in the default text editor, also CSV and Markdown; only HTML opens in its own program.
- A setting decides where the focus goes then: to the newly opened window, or back to Thunar to preview and open more files.

## Speed

- The window is there at most 150 ms after pressing Space, before the desktop's opening animation starts. Without an
  animation, 200 ms in total is the limit.
- It should feel like there is no delay at all.
- Everything is prepared in the background after login, so the first preview of a format is not slower than the next ones.
- Once open, everything is buttery smooth: zooming images, scrubbing video, scrolling documents, rotating models.
- Lean: no Electron-like bloat, no huge memory use while nothing is open.

## Look

- Follows the active desktop theme (the GTK theme that themez sets), including when it changes.
- Futuristic. Content builds itself up with animations instead of popping in or showing a spinner.
- Text and documents first show the outlines of where the content will be, then the content fills them.
- 3D models that must be converted first, such as STEP, show the conversion as an animation. A setting gives them the animation of STL
  files instead.
- It should look intended, never slow. An animation covers waiting time and never adds any.

## Formats

### Images
- Common image formats and vector images.
- Zoom, pan, rotate.
- Quick filters: black and white, hue, saturation, brightness.
- Save and save as. The original changes only when saving.

### Video
- Play, pause, instant scrubbing, volume and mute.
- Optional waveform of the audio.

### Audio
- Waveform, play, pause, scrubbing, volume and mute.

### PDF

**The most important viewer.**

- Scrolling is perfectly smooth. Pages are not drawn again on every scroll, which is what makes Chrome's own PDF viewer bad.
  pdf.js is the minimum to match.
- All pages scroll as one document, with visible gaps between them.
- Zoom stays smooth and ends up sharp.
- Remembers the last position, so closing it by accident loses nothing.

### Text and data
- Markdown, beautifully rendered.
- CSV as a beautiful table.
- JSON, rendered nicely.
- Source code with proper syntax highlighting.

### Office
- Documents (docx), spreadsheets (xlsx) and presentations (pptx).

### 3D
- STL and STEP, and more mesh formats if possible.
- Rotate, zoom and pan the model, and view its mesh.

### G-code
- A 3D view of the toolpath. This one should be crazy cool.

### Fonts
- See what a font looks like.

### Archives
- See what is inside without unpacking.

### Folders
- Permissions, file count, disk usage and other useful information.

## Settings

- A gear button on the preview opens the settings in a modal.
- First setting: where the focus goes after opening a file with Return.
- The default text size, one for text and an independent one for binary files, and whether a zoomed text size is remembered.
- Hide Thunar after opening a file with Return, and, only if that is on, bring it back at the same place when the window of that
  program is closed.

## Later

- HTML, rendered as a page. Which web engine to use, Chromium or a lighter one, gets decided then. Suggestion: no internet
  access for a previewed page, with a button to allow it.
- EPUB.
- Settings for the PDF viewer, such as the page gaps.

## Open questions

Not decided yet. The suggestions are what gets built until someone says otherwise.

- **Return on a folder:** suggestion: go into it in the same Thunar window.
- **Several selected files:** suggestion: `u` `i` `o` `p` go through only those files.
