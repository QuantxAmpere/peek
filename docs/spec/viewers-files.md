# Viewers: folders, archives, everything else

## Folders

Top: icon, name, path, and the facts in two columns. They are there at once:

- Permissions as `rwxr-xr-x` and `755`, with special bits; owner and group; what the user may do ("you can read and write").
- Changed, opened, created (`statx` btime). Symlink target. File system, its size and free space.
- Number of direct entries, how many of them folders, hidden ones separately.

Then a job counts everything below, and the numbers grow while it runs (10 times a second):

- Files, folders, size, and space on the disk (`st_blocks * 512`). Hard links count once (remember device and inode when
  `st_nlink > 1`). Do not follow symlinks, do not enter other file systems, and say how many were skipped and how many folders
  could not be read.
- Four threads with `openat` and `statx` relative to the open folder, no path strings. Preloading does not count.
- A bar with the shares by kind (images, video, audio, documents, code, archives, other), and the ten largest direct entries, each
  with its own bar.

Below: the direct entries as rows (name, size, changed), folders first, up to 5000.

## Archives

libarchive: `zip 7z rar tar` with all compressions, `iso cpio deb rpm jar apk whl cab xar`, and single compressed files (`gz xz zst
bz2`), where the content's name and size show.

- Read only the headers. ZIP with the seekable reader, so only its end is read. For compressed tars everything has to be
  unpacked while reading; show the entries found so far and the progress by bytes read.
- Tree with `RowProvider`: name, size, packed size, changed. Folders that are only implied by paths exist too. Folders first, then
  by name. One folder at the top opens by itself.
- Header: files, unpacked size, ratio. Encrypted entries get a lock; if even the names are encrypted, the error card says so.
- Names are bytes: UTF-8 if valid, else CP437 for ZIP, else Latin-1. Show control characters and `..` as they are, nothing is ever
  written to the disk. Stop at 2 million entries with a note.

## Everything else

The viewer that always fits, also for empty files, sockets, devices, broken links and files that may not be read.

- Icon at 128 pixels, name, kind in words (`QMimeType::comment()`), size (also exact), permissions, owner, dates, symlink target,
  and whether the link is broken.
- For regular files the first 4 KB as hex and text, 16 bytes per line, with the usual colors: printable `text`, zero `textDim`, others
  `accent`.
- Files that are not local: name and address, and a note that only local files have a preview.
- "Return opens it with <program>".

The **error card** uses the same layout with one sentence about what went wrong on top.
