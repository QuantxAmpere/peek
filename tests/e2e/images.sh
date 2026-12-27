#!/usr/bin/env bash
# viewers: image
# Looking at images: zoom, pan, turn, and what happens to broken ones.
# shellcheck source=tests/e2e/lib.sh
source "$(dirname "$0")/lib.sh"

magick -size 750x500 plasma:fractal -resize 3000x2000! "$files/a.jpg"
magick -size 40x30 gradient:red-blue "$files/b.png"
cp "$(dirname "$0")/../data/three-frames.gif" "$files/c.gif"
echo '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 10 5"><circle cx="5" cy="2.5" r="2"/></svg>' >"$files/d.svg"
printf '\x89PNG\r\n\x1a\nnothing' >"$files/e.png"
start_daemon
start_thunar

press Home space
expect_file "Space opens the photo" a.jpg
expect "all of it is in the window" '.viewer == "image" and .stage == "ready" and .zoom < 1 and .rotation == 0'
fit=$(peek --state | jq .zoom)
shot photo
press plus plus
expect "plus makes it larger" ".zoom > $fit * 1.2"
press r
expect "r turns it" '.rotation == 90'
press R R
expect "R turns it back and on" '.rotation == 270'
press r 0
expect "0 shows all of it again" "(.zoom - $fit | fabs) < 0.001 and .rotation == 0"
press plus plus plus plus plus plus plus plus
before=$(peek --state | jq '.scroll[0]')
press l l l
expect "l pans to the right" ".scroll[0] > $before + 10"

press p
expect_file "p goes on" b.png
expect "small images keep their size" '.stage == "ready" and .zoom == 1'
press p
expect_file "an animation" c.gif
press p
expect_file "a drawing" d.svg
expect "it is as large as the window" '.stage == "ready" and .zoom > 50'
shot drawing
press p
expect_file "a broken image" e.png
expect "its details are shown instead" '.stage == "failed" and .error != null'
shot broken-image
press o
press Escape
expect_closed "Escape closes"

press Home space
expect_file "it opens again" a.jpg
peek --quit
wait "$daemon_pid" || fail "peek --quit does not end the daemon while something is shown"
echo "ok: the daemon can be ended while something is shown"
