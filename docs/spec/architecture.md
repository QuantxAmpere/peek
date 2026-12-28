# Architecture

## Processes

```
Thunar ── libpeek-thunar.so ──┐ unix socket         ┌── peek-worker   one per STEP or mesh file, killed to cancel
                              ├──────────────► peek ┤
        peek <file> ──────────┘   the daemon        └── soffice       one at a time, converts Office files to PDF
```

- **`peek --daemon`** is the resident program: window, viewers, preloading. One per session, started by systemd.
- **`peek <path>...`** sends the paths to the daemon, starts one if none runs, and exits.
  `peek --state` prints the daemon's state as JSON (for tests), `peek --quit` ends it, `peek --bench <name> <file>` runs a
  benchmark in a window of its own ([performance.md](performance.md)).
- **`libpeek-thunar.so`** is loaded into Thunar ([thunar-plugin.md](thunar-plugin.md)).
- **`peek-worker <job> <input> <output>`** reads the formats whose libraries crash or hang on bad files (OpenCASCADE,
  assimp). It limits itself with `RLIMIT_AS` (6 GB) and `RLIMIT_CPU` (120 s) and dies with its parent (`PR_SET_PDEATHSIG`).

MuPDF, mpv, FFmpeg, image and font libraries run inside the daemon, on threads. They are hardened against bad files, and
speed matters more there. If the daemon crashes anyway, systemd restarts it and the plugin reconnects.

## Folders

```
src/core/       Result, Error, JobPool, FileInfo, Trace, Settings, DiskCache. No Qt Quick.
src/ipc/        Protocol, Server, Client
src/mesh/       Mesh, MeshFile, StlReader. No Qt Quick
src/session/    Session, DocumentStore, ViewerRegistry, WarmUp
src/shell/      PreviewWindow, KeyMap, Compositor, Launcher
src/theme/      Theme, KittyColors, Motion
src/ui/         Main.qml, Header.qml, SettingsDialog.qml, and other shared QML
src/blocks/     TileSurface, Scroller, FlowItem, RowsItem, … (building-blocks.md)
src/scene/      Views of 3D models: camera, ground, MeshItem
src/text/       Reading, highlighting and showing text; what the viewers for code, CSV, JSON and Markdown share
src/viewers/    one folder per viewer: C++, QML, shaders
src/app/        main.cpp and the wiring
src/worker/     peek-worker
plugin/         the Thunar plugin. Uses GLib and GTK only and shares no code with src/
tests/          mirrors src/; tests/e2e for the ones in tools/headless; tests/data for sample files
```

Each folder in `src/` is a static library (`peek_core`, `peek_viewer_pdf`, …) and, if it has QML, a QML module
(`Peek.Ui`, `Peek.Viewers.Pdf`). Dependencies only go up this list: `core` knows nobody, `app` knows everybody, viewers do
not know each other. `WorkerProcess` in `core` runs `peek-worker`. The one exception: Office uses the PDF viewer. Spreadsheets use the same table as CSV, from `blocks`.

## Documents and viewers

A **document** is one opened file: it loads in the background and holds the data. A **viewer** is the QML that shows a
document. Preloading only creates documents, so it touches neither QML nor the GPU.

```cpp
class Document : public QObject {
  Q_OBJECT
 public:
  enum class Stage {
    kLoading,  // nothing to show yet; the viewer shows its outline or loading animation
    kPartial,  // something real is there: a thumbnail, the first pages, the first rows
    kReady,    // everything that the first screen needs is there
    kFailed,   // error() says why
  };
  // Starts loading. Called once, on the GUI thread; must return in under 1 ms.
  virtual void load(JobPriority priority) = 0;
  // A preload turns into the real thing: raises the priority of the running jobs and starts what preloading left out.
  virtual void activate() = 0;
  // Not visible any more: stop playback, drop what is quick to get back.
  virtual void deactivate() = 0;
  virtual qint64 memoryCost() const = 0;
 signals:
  void stageChanged();
};

struct ViewerType {
  QByteArrayView name;                                     // "pdf"
  QUrl qml;                                                // the root item has `required property Document document`
  int (*match)(const FileInfo&);                           // 0 = no, higher wins; content beats extension
  std::unique_ptr<Document> (*create)(FileInfo, Context&);
  Preload preload;                                         // kAlways, kAfterPause (150 ms), kNever
};
```

`ViewerRegistry` holds the types in a plain list written in `app/`. The highest match wins; "everything else" always
matches with 1. A `kFailed` document is shown by the error card, which offers the "everything else" viewer below it.

`DocumentStore` keeps documents by key (URI, size, modification time in ns): the shown one, the preloaded one, and the four
last shown ones up to 512 MB together. On every opening the key is compared with the file again. 30 seconds after the
window closes everything goes, followed by `malloc_trim(0)`.

One instance of each viewer's QML exists from the warm-up on and stays. Moving to another file sets its `document`.

## Jobs

```cpp
class JobPool {
 public:
  // Runs `work` on a worker thread and hands its result to `done` on the GUI thread, unless `context` is gone or the job was
  // cancelled by then. `work` must look at the token at least every 20 ms.
  template <typename Work, typename Done>
  Job run(JobPriority priority, QObject* context, Work work, Done done);
};
```

- `Job` is movable, cancels when destroyed, and can change its priority while it waits.
- `kInteractive` has `max(4, cores / 2)` threads. `kPreload` has two of its own with nice 10 and idle disk priority.
- Partial results go out through `done` more than once (`emit` argument of `work`), at most every 16 ms.
- The GUI thread and the render thread never touch files, decode or wait. In debug builds a watchdog logs every event that
  takes the GUI thread longer than 8 ms.

## Errors

`template <typename T> using Result = std::expected<T, Error>;`, with
`struct Error { enum class Kind { kNotFound, kNoPermission, kEncrypted, kBroken, kUnsupported, kTooLarge, kCancelled, kInternal }; QString detail; }`.
The error card shows one plain sentence per kind plus `detail` in small print. `kCancelled` is never shown.

## FileInfo

`FileInfo` has the URI, local path (if any), name, `statx` result, symlink target, MIME type and the first 4 KB. It is
probed in a job, and `Session` waits up to 20 ms for it before it shows the window without. Names are bytes, not text: keep
paths as `QByteArray`, and only convert for display (`QFile::decodeName`). MIME type: `QMimeDatabase` with name and content;
for text-like types the content decides (a `.ts` file can be TypeScript or video).

Not local (trash:///, sftp:// without a FUSE mount): the "everything else" viewer says so.

## Protocol

`$XDG_RUNTIME_DIR/peek/socket`, folder mode 0700. Each message is one line of JSON with a `type`. Lines over 1 MB close the
connection, unknown types and fields are ignored. Files are always URIs, because names need not be valid UTF-8. `view` is a
number that the plugin gives each Thunar view. Times are `CLOCK_MONOTONIC` in nanoseconds.

| To the daemon | Fields | Meaning |
|---|---|---|
| `hello` | `role`: `thunar` or `cli`, `version`: 1 | First message; another version closes the connection |
| `selection` | `view`, `uris`, `index`, `count` | The selection changed. For a single file: its place among all that the view shows, from 0 |
| `preview` | `view`, `uris`, `index`, `count`, `time` | Space was pressed. From the command line: `view` is null |
| `gone` | `view` | The view was closed |
| `state`, `quit` | | Command line only |

| To the plugin | Fields | Meaning |
|---|---|---|
| `move` | `view`, `dx`, `dy`, `wrap` | Select the neighbor, `dx` and `dy` are -1, 0 or 1. Both the same: the next or previous file in their order. `wrap` is 1 if the first file comes after the last one, otherwise 0 |
| `enter` | `view`, `uri` | Go into this folder |
| `close`, `hide`, `show` | `view` | What to do with the window of this view, see [shell.md](shell.md#hiding-thunar) |

`state` answers with
`{"visible", "uri", "viewer", "stage", "error", "index", "count", "place": {"index", "count"}, "zoom", "scroll": [x, y], "memory"}`.

## Session

`Session` decides what is shown. It has no window and no socket of its own, only interfaces, so that all of this is tested
without a display.

| Event | Hidden | Shown |
|---|---|---|
| `selection`, one file | Preload it, by the type's rule | From the view it was opened from: show it. Other views: ignore |
| `selection`, empty | Cancel the preload | Keep the current file |
| `selection`, several | Preload the first | Keep the current file |
| `preview` | Show it | Close, if it is the same file; show it otherwise |
| Move key, one file | | Send `move`, wait for the `selection` that follows |
| Button for the next or previous file | | The same as a move key, but always in the order of the files |
| Move key, several files | | Go through the list, `u` and `o` back, `i` and `p` forward. Do not send `move` |
| `gone` or plugin disconnects | Cancel the preload | Keep showing; move keys do nothing |
| Close key, window closed | | Hide, start the 30 second timer |

- The newest event always wins. Loading of a file that is no longer wanted is cancelled at once.
- After the last file comes the first one, and the other way around, with buttons and keys. Only a key that is held stops there.
- Holding a move key must not pile up work: at most one `move` is on its way; the next one goes out when its `selection` has
  arrived or after 50 ms. A file is only loaded once the selection has stayed on it for 30 ms, unless it is the first change
  after a pause.
- While the next file loads, the old one stays for up to 60 ms; then the new one's outline takes over.

## Files that peek writes

| Path | Content |
|---|---|
| `$XDG_CONFIG_HOME/peek/settings.json` | Settings ([shell.md](shell.md#settings)) |
| `$XDG_STATE_HOME/peek/positions.json` | Last position per path of a file, the newest 500 |
| `$XDG_STATE_HOME/peek/state.json` | Volume, mute, window size |
| `$XDG_CACHE_HOME/peek/<kind>/<hash>` | `office` (PDF, `xlsx`), `mesh`, `waveform`. `office-profile` is the profile of LibreOffice |

The hash is SHA-256 over URI, size, modification time in ns and a format version. `DiskCache` keeps 2 GB, deletes the least
recently used, and cleans up 10 seconds after the start at the lowest priority. Every file is written to a temporary name
and renamed. A cache file that cannot be read counts as missing.
