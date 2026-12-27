#!/usr/bin/env bash
# viewers: gcode
# Prints that can be turned, and played.
# shellcheck source=tests/e2e/lib.sh
source "$(dirname "$0")/lib.sh"

"$(dirname "$0")/../data/make-gcode" "$files/a.gcode" 0.05
printf 'G21\nG90\nG0 X0 Y0 Z5\nM3 S1000\nG1 Z-1 F100\nG1 X50 F600\nG1 Y50\nG1 X0\nG1 Y0\nG0 Z5\n' >"$files/b.nc"
mkdir -p "$files/z/Metadata"
cp "$files/a.gcode" "$files/z/Metadata/plate_1.gcode"
head -c 300000 "$files/a.gcode" >"$files/z/Metadata/plate_2.gcode"
python3 -m zipfile -c "$files/c.gcode.3mf" "$files/z/Metadata/"
rm -r "$files/z"
start_daemon
start_thunar

press Home space
expect_file "Space opens G-code" a.gcode
expect "as a print" '.viewer == "gcode" and .stage == "ready"'
sleep 0.4
shot gcode-builds
sleep 1.4
expect "that ends with its last layer" '.scroll[1] == 399'
shot gcode
press Down Down
expect "the arrow keys go through the layers" '.scroll[1] == 397'
mouse "move 1200 900" sleep\ 200 down "drag 1400 800 200" up
expect "the mouse turns it" '.scroll[0] < -70'
mouse "move 2140 290" sleep\ 200 "move 2146 298" sleep\ 200 down "drag 2146 800 200" up
expect "and drags the layers" '.scroll[1] > 150 and .scroll[1] < 250'
press s
sleep 0.8
shot gcode-plays
press s c t
sleep 0.6
shot gcode-speed
press End
expect "End shows all of it" '.scroll[1] == 399'

press p
expect_file "p goes on" b.nc
expect "to the paths of a mill" '.viewer == "gcode" and .stage == "ready" and .error == null'
press p
expect_file "p goes on" c.gcode.3mf
expect "to an archive with two plates" '.viewer == "gcode" and .stage == "ready"'
press Escape
expect_closed "Escape closes"
