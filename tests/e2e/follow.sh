#!/usr/bin/env bash
# viewers: code
# Opening, moving and closing in all three views.
# shellcheck source=tests/e2e/lib.sh
source "$(dirname "$0")/lib.sh"

mkdir "$files/a-folder"
for name in b c d e f g h i j k l m n o p q r s t; do echo "$name" >"$files/$name.txt"; done
start_daemon
start_thunar

press Home space
expect_file "Space opens the first file" a-folder
shot icon-view
press p
expect_file "p goes right" b.txt
press u
expect_file "u goes left" a-folder
press i
expect "i goes down a row" '.visible and (.uri | endswith("/a-folder") or endswith("/b.txt") | not)'
press o
expect_file "o goes back up" a-folder
press space
expect_closed "Space closes"
press Right space
expect_file "the focus is back in Thunar" b.txt
press Escape
expect_closed "Escape closes"

press ctrl+2 Home space
expect_file "Space works in the details view" a-folder
press i i
expect_file "i goes to the next row" c.txt
expect "the third of all" '.place == {"index": 2, "count": 20}'
press o
expect_file "o goes to the previous row" b.txt
press p
expect_file "p does the same as i" c.txt
press u u u
expect_file "the last file comes before the first one here as well" t.txt
press p
expect_file "and the first one after the last one" a-folder
press Escape
expect_closed "Escape closes"

press ctrl+3 Home space
expect_file "Space works in the compact view" a-folder
press i
expect_file "i goes down" b.txt
shot compact-view
press o o
expect_file "the last file comes before the first one" t.txt
press p
expect_file "and the first one after the last one" a-folder
expect "and it is the first of all" '.place == {"index": 0, "count": 20}'
mouse "move 1324 242" click
expect_file "the button goes to the next file" b.txt
expect "which is the second" '.place == {"index": 1, "count": 20}'
shot steps
mouse "move 1236 242" click
expect_file "and the other one goes back" a-folder
mouse click
expect_file "and from the first file to the last" t.txt
expect "which is the twentieth" '.place == {"index": 19, "count": 20}'
mouse "move 1324 242" click
expect_file "and the next one is the first again" a-folder
press Escape ctrl+t
sleep 0.5
press Home space
expect_file "Space works in a new tab" a-folder
