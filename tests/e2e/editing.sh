#!/usr/bin/env bash
# viewers: image
# Editing images: turn them, change their colors, and save them.
# shellcheck source=tests/e2e/lib.sh
source "$(dirname "$0")/lib.sh"

magick -size 400x200 xc:'rgb(200,100,50)' "$files/a.png"
magick -size 300x300 xc:'rgb(10,200,90)' "$files/b.png"
cp "$(dirname "$0")/../data/three-frames.gif" "$files/c.gif"
start_daemon
start_thunar

# The color in the middle of the image, which moves to the left when the panel is open.
seen() { grim -g "$1,800 1x1" -t ppm - | magick ppm:- -format '%[fx:round(255*u.r)] %[fx:round(255*u.g)] %[fx:round(255*u.b)]' info:; }
in_file() { magick "$1" -format '%[fx:round(255*p{50,50}.r)] %[fx:round(255*p{50,50}.g)] %[fx:round(255*p{50,50}.b)]' info:; }
same() { # <what> <color> <color>, at most 1 apart
  read -r r1 g1 b1 <<<"$2"
  read -r r2 g2 b2 <<<"$3"
  for by in $((r1 - r2)) $((g1 - g2)) $((b1 - b2)); do [ "${by#-}" -le 1 ] || fail "$1: $2 is not $3"; done
  echo "ok: $1"
}

press Home space
expect_file "Space opens an image" a.png
expect "all of it" '.viewer == "image" and .stage == "ready" and (.unsaved | not)'
same "in its colors" "$(seen 1280)" "200 100 50"
press r e Right Right
expect "r turns it and e opens the panel, whose first slider has the keys" '.rotation == 90 and .unsaved'
press shift+Right shift+Right Tab shift+Left Tab shift+Right Tab shift+Right shift+Right
sleep 0.3
shot editing
colors=$(seen 1140)
[ "$colors" != "200 100 50" ] || fail "the colors did not change"
press Escape
sleep 0.4
same "Escape only closes the panel" "$(seen 1280)" "$colors"
expect "and the preview stays" .visible

press p
expect_file "p goes on" b.png
expect "to one that is not changed" '.unsaved | not'
press e
sleep 0.4
press Right u
expect_file "u goes back" a.png
expect "to the changed one" '.rotation == 90 and .unsaved'
[ "$(in_file "$files/a.png")" = "200 100 50" ] || fail "the file has changed before saving"
press ctrl+s
expect "ctrl + s saves it" '.stage == "ready" and .rotation == 0 and (.unsaved | not)'
sleep 0.3
shot saved
same "as it was seen" "$(in_file "$files/a.png")" "$colors"
[ "$(identify -format '%wx%h' "$files/a.png")" = 200x400 ] || fail "it was not turned"
same "and it is seen as it was saved" "$(seen 1140)" "$colors"

# Somebody else writes to it.
press r
magick -size 100x100 xc:'rgb(1,2,3)' "$files/a.png"
press ctrl+s
sleep 0.5
shot overwrite
[ "$(in_file "$files/a.png")" = "1 2 3" ] || fail "it was overwritten without asking"
press ctrl+shift+s
sleep 0.8
shot save-as
[ -e "$files/a-edited.png" ] && fail "it was saved without asking where"
press Return
expect_file "saving with another name goes on to that file" a-edited.png
expect "which is not changed" '.stage == "ready" and (.unsaved | not)'
press Escape Escape
expect_closed "Escape closes the panel and then the preview"
