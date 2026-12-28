#!/usr/bin/env bash
# viewers: code
# Thunar stays Thunar: a space is a space wherever text is typed. Also several files, and the command line.
# shellcheck source=tests/e2e/lib.sh
source "$(dirname "$0")/lib.sh"

echo 1 >"$files/one two.txt"
echo 2 >"$files/three.txt"
echo 3 >"$files/zebra.txt"
start_daemon
start_thunar

# The dialog for a new folder, by the menu. The one for renaming is the same kind, but F2 from wtype does not open it.
wtype -s 150 -k Home -s 200 -k F10 -s 300 -k Down -s 50 -k Down -s 50 -k Down -s 50 -k Return -s 700 -M ctrl -k a -m ctrl -s 50 "new name" -s 100 -k Return -s 400
[ -d "$files/new name" ] || fail "a dialog does not type a space: $(ls "$files")"
expect_closed "Space types in a dialog"

wtype -s 100 "new n" -s 200 -k Escape -s 200
expect_closed "Space types while searching"

press ctrl+a space
expect "Space opens all selected files" '.visible and .count == 4 and .index == 0'
press p i p
expect "p and i go through them" '.index == 3'
press p
expect "the first one comes after the last one" '.index == 0'
press u u
expect "and the other way around" '.index == 2'
shot several-files
press Escape
expect_closed "Escape closes"

wtype -s 100 -M ctrl -k l -m ctrl -s 300 "/a b" -s 100 -k Escape -s 200
expect_closed "Space types in the location bar"

peek "$files/three.txt"
expect "the command line opens files" ".visible"
