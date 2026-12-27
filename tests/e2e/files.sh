#!/usr/bin/env bash
# viewers: archive code folder font
# Folders, archives and fonts.
# shellcheck source=tests/e2e/lib.sh
source "$(dirname "$0")/lib.sh"

mkdir -p "$files/a/deep/er" "$files/b/one/two"
for i in {1..300}; do echo "$i" >"$files/a/file $i.txt"; done
head -c 100000 /dev/zero >"$files/a/deep/er/large.bin"
for i in {1..200}; do echo "$i" >"$files/b/one/two/$i.txt"; done
tar -C "$files/b" -czf "$files/c.tar.gz" one
rm -r "$files/b"
cp "$(fc-match --format='%{file}' 'sans:lang=en:scalable=true:fontformat=TrueType')" "$files/d.ttf"
chmod u+w "$files/d.ttf"
printf 'PK\3\4 and then nothing useful' >"$files/e.zip"
start_daemon
start_thunar

press Home space
expect_file "Space opens a folder" a
expect "as a folder" '.viewer == "folder" and .stage == "ready"'
sleep 0.3
shot files-folder
press Page_Down
expect "Page Down scrolls through its files" '.scroll[1] > 300'
press plus
expect "plus makes them larger" '.zoom > 1.05'

press p
expect_file "p goes on" c.tar.gz
expect "to an archive" '.viewer == "archive" and .stage == "ready" and .scroll[1] == 0'
shot files-archive
press End
expect "whose only folder is open" '.scroll[1] > 1000'
press Home
mouse "move 600 308" click
press End
expect "a click closes it" '.scroll[1] == 0'
mouse "move 600 308" click
sleep 0.3
press End
expect "and another one opens it" '.scroll[1] > 1000'
shot files-archive-open

press p
expect_file "p goes on" d.ttf
expect "to a font" '.viewer == "font" and .stage == "ready"'
shot files-font
press End
expect "with all its glyphs" '.scroll[1] > 300'
press Home
mouse "move 1200 500" click
press h i n t
shot files-font-edited
expect_file "letters go into the sentence, not to the next file" d.ttf
press Escape
expect "Escape ends writing" '.visible'

press p
expect_file "p goes on" e.zip
expect "to a broken archive" '.error != null'
press p
press Escape
expect_closed "Escape closes"
