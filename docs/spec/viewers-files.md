# Viewers: folders, archives, everything else

## Folders

On the left what is known about the folder, on the right what is in it (`EntriesView`: name with icon, size, changed; folders
first, then by name; up to 5000, and how many more there are). Both are there at once:

- Permissions as `rwxr-xr-x` and `755`, with special bits; owner and group; what the user may do ("You can read and write").
- Changed, opened, created (`statx` btime). Symlink target. File system, its size and free space.
- Number of direct entries, how many of them folders, hidden ones separately (header).

Then a job counts everything below, and the numbers grow while it runs (10 times a second):

- Files, folders, size, and space on the disk (`st_blocks * 512`). Hard links count once (remember device and inode when
  `st_nlink > 1`). Do not follow symlinks, do not enter other file systems, and say how many were skipped and how many folders
  could not be read.
- `FolderCounter`: four threads with `openat` and `statx` relative to the open folder, no path strings. The newest folder goes
  first, so that few are open at a time. Preloading does not count, and closing stops it.
- Bars with the shares by kind (images, video, audio, documents, code, archives, other), and for the ten largest direct entries.
  The sizes of the folders in the list fill in.

Names are sorted by `comesBefore()`, which only looks at bytes and numbers: the rules of a language would take seconds for
500 000 names.

## Archives

`zip 7z rar tar` with all compressions, `iso cpio deb rpm jar apk whl cab xar`, and single compressed files (`gz xz zst bz2`),
where the content's name and size show. Everything else that is a ZIP file inside opens like this too, if no other viewer wants it.

- `ZipDirectory` reads the list at the end of a ZIP file itself: libarchive would go to every single file in it as well, and does
  not say how large they are packed. A ZIP file without its end, and all other formats, are read by libarchive (without the
  filters that start other programs).
- Read only the headers. For compressed tars everything has to be unpacked while reading; show the entries found so far and the
  progress by bytes read. It can be stopped between any two blocks of 256 KB. Preloading reads at most 256 MB.
- The files in the archives inside of a Debian package are shown as well.
- Tree (`EntriesView`): name, size, packed size if it is known, changed. Folders that are only implied by paths exist too. Folders
  first, then by name. One folder at the top opens by itself. Ctrl and click opens everything below.
- Header: files, unpacked size, ratio. Encrypted entries get a lock; if even the names are encrypted, the error card says so.
- Names are bytes: UTF-8 if valid, else CP437 for ZIP, else Latin-1. Show control characters and `..` as they are, nothing is ever
  written to the disk. Stop at 2 million entries with a note.

## Everything else

The viewer that always fits, also for empty files, sockets, devices, broken links and files that may not be read.

- Icon at 128 pixels, name, kind in words (`QMimeType::comment()`), size (also exact), permissions, owner, dates, symlink target,
  and whether the link is broken.
- Below that, all bytes of a regular file as hex and text, 16 per line, with the usual colors: printable `text`, zero `textDim`, others
  `accent`. `HexRows` has the first 4 KB from the start and reads the rest in pages of 64 KB when it is looked at, so a disk image
  scrolls like a small file. The text size is one of its own ([shell.md](shell.md#settings)).
- The same bytes without anything around them are the viewer `binary`, the other side of all text files
  ([shell.md](shell.md#text-and-bytes)).
- Files that are not local: name and address, and a note that only local files have a preview.
- "Return opens it with <program>".

The **error card** uses the same layout with one sentence about what went wrong on top.
