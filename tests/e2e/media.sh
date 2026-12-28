#!/usr/bin/env bash
# viewers: media
# Playing a video and a sound. Nothing of it is heard: tools/headless has no sound.
# shellcheck source=tests/e2e/lib.sh
source "$(dirname "$0")/lib.sh"

make() { ffmpeg -hide_banner -loglevel error -y "$@"; }
sound='aevalsrc=0.8*sin(2*PI*330*t)*abs(sin(t)):d=60'
make -f lavfi -i testsrc2=s=640x360:r=30:d=60 -f lavfi -i "$sound" -g 30 -c:v libx264 -preset ultrafast -pix_fmt yuv420p \
  -c:a aac "$files/a.mp4"
cp "$files/a.mp4" "$files/a2.mp4"
make -f lavfi -i "$sound" -metadata title="A long evening" -metadata artist=Someone "$files/b.flac"
printf '\0\0\0\30ftypmp42 and then nothing useful' >"$files/c.mp4"
start_daemon
start_thunar

state_file() { jq -e "$2" "$XDG_STATE_HOME/peek/state.json" >/dev/null || fail "$1: $(cat "$XDG_STATE_HOME/peek/state.json")"; }
place() { peek --state | jq '.scroll[0]'; }

press Home space
expect_file "Space opens a video" a.mp4
expect "in the player" '.viewer == "media" and .stage == "ready"'
expect "that plays by itself" '.scroll[0] > 0.3'
shot media-video
press s
before=$(place)
sleep 0.5
expect "s pauses" ".scroll[0] == $before"
press Right Right
expect "the right arrow goes on" ".scroll[0] > $before + 9.9 and .scroll[0] < $before + 10.1"
press Up
expect "up goes on by a minute, but not over the end" '.scroll[0] == 60'
press h
expect "h goes back" '.scroll[0] == 55'
# The scrubber lies at the bottom, 1000 pixels wide.
mouse "move 1280 1344" "sleep 100" down "drag 1100 1344 300"
expect "dragging the scrubber" '.scroll[0] > 12 and .scroll[0] < 25'
shot media-scrub
mouse up "sleep 300" "move 1280 800" "wheel 2"
expect "the wheel goes on" '.scroll[0] > 16 and .scroll[0] < 29'
press plus plus
expect "plus makes it larger" '.zoom > 3.3'
press 0
before=$(place)
mouse click
expect "a click plays" ".scroll[0] > $before + 0.3"
press w
sleep 0.5
shot media-waveform
press m shift+Down
sleep 1.2 # it is written after a second
state_file "volume" '.volume == 65 and .muted == false'
jq -e '.videoWaveform == true' "$XDG_CONFIG_HOME/peek/settings.json" >/dev/null || fail "the setting for the waveform"
echo "ok: volume and waveform are remembered"

press p
expect_file "p goes on" a2.mp4
sleep 1
shot media-next-waveform
[ "$(find "$XDG_CACHE_HOME/peek/waveform" -type f | wc -l)" = 2 ] || fail "the next video has no waveform"
echo "ok: the next video has its waveform too"
press p
expect_file "p goes on" b.flac
expect "to a sound that plays" '.viewer == "media" and .stage == "ready" and .scroll[0] > 0.3'
shot media-sound
mouse "move 2000 800" click
expect "a click into the waveform" '.scroll[0] > 40'
press l l l l l l
expect "it stops at the end" '.scroll[0] == 60'
press s
expect "and starts again" '.scroll[0] > 0.2 and .scroll[0] < 10'

press p
expect_file "p goes on" c.mp4
expect "to a broken video" '.error != null'
shot media-broken
press space
expect_closed "Space closes"
press space
expect "it opens again" '.visible'
press Escape
expect_closed "Escape closes"
