# Viewers: documents, text, data

## PDF

Also XPS, CBZ. Built on MuPDF and `TileSurface`. **The most important viewer.** Budgets: [performance.md](performance.md#pdf).

### MuPDF

All calls live in `src/viewers/pdf/MuPdf.cpp`, behind a small class; nothing else includes `mupdf/fitz.h`.

- MuPDF reports errors with `longjmp`, which skips C++ destructors. Inside `fz_try` / `fz_always` / `fz_catch` there may only be
  plain C values. Each function wraps exactly one such block and returns a `Result`.
- One base context with real locks (`fz_locks_context` with `FZ_LOCK_MAX` mutexes) and a 256 MB store. Each worker thread uses
  its own `fz_clone_context`. A `fz_document` is used by one thread at a time (one mutex per document).
- Loading a page makes a **display list** under that mutex (median 3 ms). Drawing tiles from a display list runs on all
  threads at once, without the mutex. Keep the lists of the 40 pages seen last.
- `render`: `fz_new_pixmap_with_bbox` with exactly the tile's pixels in `fz_device_bgr`, white background, `fz_run_display_list`
  with the tile as the area. An `fz_cookie` whose `abort` is set by the stop token ends it early.
- Pages with one huge image do not get faster with more threads (217 ms), and MuPDF decodes the image again for every tile.
  So pages with a picture of more than a megapixel are drawn in blocks of 2048 pixels, from which the tiles are cut.
- The store keeps decoded pictures even after their document is gone. It is emptied with the last document.

### Behavior

- Pages below each other, 8 points apart, centered, with a thin border, on `surface`. The page on the screen is shown as
  "3 / 21" in the header.
- Opens at the width of the window, but no wider than 1100 pixels per page. Zoom from 10 % to 800 %. A double click changes
  between the whole page and the width. Dragging moves the page.
- The size of every page is needed to scroll. Read the first 20 at once and the rest in a job; until then assume the size of
  the first page. When a real size arrives, the visible page does not move.
- Links: internal ones scroll, external ones open in the browser. The pointer shows which is which.
- Outline before the first tile: the boxes of text blocks and images from the structured text.
- A preload draws the first screen in the size that pages had in the window last time, so it opens sharp. The same is done
  after closing, for the place where the user stopped. A cold start shows the preview of the first page.
- **Position:** page, offset within the page as a fraction, and zoom. Saved 500 ms after the last movement and on closing, in
  `positions.json` by path, so it also survives a new version of the file (LaTeX). Restored before the first frame.
- With a password: the error card says so. No text search and no selection for now.

## Office

`docx doc odt rtf`, `pptx ppt odp`, and as a way in for `xls ods` (see spreadsheets).

LibreOffice makes a PDF, the PDF viewer shows it. That takes 2 to 7 seconds the first time, so a **draft** comes first:

1. **Under 150 ms, draft:** read the file ourselves (`libarchive` and `QXmlStreamReader`), at most 60 000 characters or 20 slides,
   and make a small PDF of it (`Draft`, with `QTextDocument`). So the draft has real pages and the PDF viewer shows it, with
   everything that it can do.
   - `docx`, `odt`: paragraphs with the look of their styles, lists with their numbers, tables, pictures, in the size of the page.
   - `pptx`, `odp`: for each slide its size and the boxes at their place (`a:off`, `a:ext`, or that of the layout), with their text
     and pictures.
   - Old formats: no draft, a note says that LibreOffice is at work.
2. **Final:** when the first page of the real PDF is drawn, the draft on top of it fades away.

`OfficeConverter` runs `unshare -rn soffice -env:UserInstallation=file://<cache>/office-profile --headless --norestore
--convert-to pdf --outdir <temporary folder> <copy of the file>`. `unshare -rn` takes away the network, so a document cannot call
home; if it fails, run without. The copy has a plain name and keeps LibreOffice from leaving lock files next to the original. Only
one at a time, with nice 10 while preloading, 60 seconds at most, in a process group of its own, so that all of it can be ended. The
result goes into the cache as `office`. When the user moves on, let it finish, unless another Office file needs it.

Presentations open with one slide filling the window, and Page Down goes slide by slide. Everything else is the PDF viewer.

## Text and code

Everything that inherits `text/plain`, plus known names (`Makefile`, `.gitignore`, `*.scad`, …), plus whatever no other viewer wants
and has nothing but text in its first 4 KB. The endings of copies (`.bak`, `.orig`, `~`, …) do not count: `code.py.bak` is Python.

- **Loading:** read the file into memory (`TextFile`). It is not mapped: a log that gets shorter while it is shown would crash
  the whole program. Text if the first 8 KB have no NUL byte. UTF-8 if valid, UTF-16 with a byte order mark, else
  Windows-1252. The first 256 KB show as soon as they are there. Over 256 MB: the first 256 MB and a note.
  Preloading reads at most 16 MB.
- **Files that are no text** open here as well if someone asks for that ([shell.md](shell.md#text-and-bytes)). They show up the way
  vim shows them: `^@` for a zero, `^A` for other control characters, `<ff>` for what is not UTF-8, in colors of their own. After
  4096 bytes without a line break, the next line begins.
- **Showing:** `TextView`, on `codeBackground`: a `RowsView` with line numbers, tab width 4. Lines scroll sideways and are cut after
  20 000 characters. Of lines over 1000 characters only the visible part is laid out.
- **Wrapping:** `w` turns it on and off for all texts, also those opened later (`wrapLines` in the settings). A line that is too long
  goes on in the next row, below its own indentation; only its first row has a number. `LineRows` counts the rows of all lines,
  within a frame up to 256 kB and in a job above, so rows stay equally high and nothing else has to know. The line at the top stays
  there.
- **Highlighting:** tree-sitter, in a job, up to 5 MB. The plain text shows first. The query runs for blocks of 128 lines when
  one of them comes into view.

### Highlighting

`$PEEK_GRAMMARS` (`grammars.nix`) has `parser/<language>.so` with the symbol `tree_sitter_<language>`, and
`queries/<language>/highlights.scm` from nvim-treesitter. `languages.json` in `src/text` maps extensions, names and
`#!` lines to languages. There is no OpenSCAD grammar; use `c` for it.

- A query starting with `; inherits: a,b` needs the queries of `a` and `b` in front of it, recursively. Some of those exist only
  as queries (`ecma`, `jsx`, `html_tags`).
- When captures overlap, the later pattern wins; `#set! priority` beats that (default 100).
- Predicates to implement, all that the packaged queries use: `eq?`, `any-of?`, `match?`, `lua-match?`, `contains?`,
  `has-parent?`, `has-ancestor?`, each also with `not-`; the directives `set!` and `offset!`. Treat a pattern with an unknown one
  as not matching, and log it once.
- `lua-match?` has Lua patterns. Translate them to `QRegularExpression` and cache them: `%a %d %l %s %u %w %x %p` (upper case
  negates, also inside `[]`), `%` before anything else escapes it, `-` after an item is `*?`, and `{ } | \` are literal.
- Names starting with `_`, and `spell`, `nospell`, `none`, `conceal`, have no color.
- Languages inside languages (`injections.scm`): only for the code blocks of Markdown, `html`, `vue` and `svelte`; one level.

| Capture (longest match first) | Color |
|---|---|
| `comment` | `code[8]`, italic |
| `string`, `character` | `code[2]` |
| `string.escape`, `string.special`, `string.regexp` | `code[14]` |
| `number`, `boolean`, `constant` | `code[5]` |
| `keyword` | `code[1]` |
| `function`, `constructor` | `code[4]` |
| `type`, `module`, `attribute` | `code[3]` |
| `property`, `variable.member`, `tag.attribute` | `code[6]` |
| `variable.builtin`, `variable.parameter`, `label` | `code[13]` |
| `tag`, `keyword.directive`, `keyword.import` | `code[9]` |
| `operator`, `punctuation` | `codeText` |
| `markup.heading`, `markup.link` | `code[4]`, bold; `code[12]` |
| `diff.plus`, `diff.minus` | `code[2]`, `code[1]` |
| `variable` and everything else | `codeText` |

Tests: a file per language family with its expected spans, every predicate, and the Lua patterns that occur in the queries.

## Markdown

`md4c` with the GitHub dialect (tables, task lists, strikethrough, autolinks) → blocks → `FlowItem`.

- Column of at most 820 pixels in the middle, 16 px text, line height 1.6. Headings 2.0, 1.55, 1.25, 1.1 times the size, the
  first two with a line below.
- Code blocks: `codeBackground`, because that is what the colors of code were made for; highlighted, language in the corner. Too
  wide lines go on in the next one. Inline code: `surface` behind it.
- Tables with header, lines and stripes; quotes with a bar in `accent`; GitHub's `> [!NOTE]` blocks with their colors; real
  check boxes (not clickable). A table is never wider than the column: its cells wrap.
- Local pictures load in a job; space is reserved from their header, so nothing jumps. Pictures from the internet are not
  loaded; their place shows the alternative text and the host.
- Front matter becomes a small table on top. HTML: `<br>`, `<img>`, `<kbd>`, `<sub>`, `<sup>`, `<details>` work, other tags are
  dropped and their text stays. No formulas, no Mermaid; both show as code.
- Links: `#anchors` scroll, everything else opens like Return does, `http` in the browser.
- `s` shows the source. The first 48 KB are laid out first, then all of it. Over 16 MB: as text.

## JSON

`yyjson`, with comments, trailing commas, infinity and NaN allowed. It keeps the order of the keys. Also `jsonl` / `ndjson`,
where every line is a value of its own (read as one array), `ipynb` for now as JSON.

- Tree (`JsonContent` in a `RowsView`), on `codeBackground`: key like a property in code, value colored by type, closed objects
  with a summary (`{ name, version, … 14 }`, `[ 2048 ]`). The outermost level is always open; the next ones as long as there are
  at most 100 rows. Numbers show as they are written in the file.
- A click opens and closes; Return always opens the file itself. `ctrl` + click opens everything below, up to 10 000 rows.
- Strings that are colors get a swatch, links can be clicked, long strings are cut and shown in full with a click.
- A broken file shows as code with the message and the place (`yyjson_locate_pos`), scrolled there.
- `s` shows the text. Over 256 MB: as text.

## CSV

`csv`, `tsv`. Shown with `TableView`. Over 256 MB: the first 256 MB and a note.

- Separator: of `,` `;` tab `|`, the one that gives the most equal number of columns (more than 1) over the first 50 lines,
  ignoring what is in quotes. Quotes as in RFC 4180, also with line breaks inside.
- Encoding as for text. The first 256 KB show at once; a job indexes the start of every 256th row. Rows are taken apart when
  they come into view.
- Header: yes, if no cell of the first row is a number and none is empty; otherwise the columns are called A, B, C.
- Header line of the window: rows × columns, separator if it is not a comma.
- Tests: quotes, line breaks in cells, different row lengths, empty file, one column, all separators, `\r\n`.

## Spreadsheets

`xlsx`, `xlsm` directly; `xls`, `xlsb`, `ods` are converted to `xlsx` by LibreOffice first (a note until then).

- `libarchive` and `QXmlStreamReader`: `workbook.xml` (sheets), `sharedStrings.xml`, `styles.xml` (number formats, bold, fill
  color, alignment), then the first sheet. Other sheets load when their tab at the bottom is opened.
- Show the stored results of formulas, not the formulas. Dates, percent, thousands and decimals from the number format; 1900
  and 1904 date systems.
- Merged cells, column widths and frozen rows from the file. Hidden sheets, rows and columns stay hidden. Texts go on over empty
  cells next to them. Charts and pictures are left out, with a note.
- Colors of cells and texts come from the file, but the color of a text only counts on a colored cell: it was chosen for white paper.
- The table is the one of CSV (`RowsView`); `SheetHeader` shows the letters and the frozen rows, which can be several.
