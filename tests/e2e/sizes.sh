#!/usr/bin/env bash
# viewers: code other
# What stays the way someone has made it: the size of the window and of the text. And the two sides of a file.
# shellcheck source=tests/e2e/lib.sh
source "$(dirname "$0")/lib.sh"

mkdir "$files/sizes"
for i in {1..300}; do echo "print('line $i')"; done >"$files/sizes/a.py.bak"
echo 'Some text, and an ü.' >"$files/sizes/b.txt"
head -c 300000 "$build/bin/peek" >"$files/sizes/c.bin"

restart_daemon() {
  peek --quit
  wait "$daemon_pid" || true
  start_daemon
}
window() { # prints the size of the window
  swaymsg -t get_tree | jq -r '.. | objects | select(.app_id? == "peek") | "\(.window_rect.width)x\(.window_rect.height)"'
}
expect_window() { # <what> <size>
  local end=$((SECONDS + 5))
  until [ "$(window)" = "$2" ]; do
    [ "$SECONDS" -lt "$end" ] || fail "$1: $(window) instead of $2"
    sleep 0.05
  done
  echo "ok: $1"
}

start_daemon
peek "$files/sizes/a.py.bak"
expect "a copy of a script opens as text" '.viewer == "code" and .stage == "ready"'
sleep 0.4
shot sizes-text
press Tab
expect "Tab shows its bytes" '.viewer == "binary" and .stage == "ready"'
press End
expect "that scroll" '.scroll[1] > 1000'
shot sizes-binary
press Tab
expect "and Tab goes back" '.viewer == "code"'

press plus plus plus
expect "plus makes text larger" '.zoom > 1.3 and .zoom < 1.35'
press Tab
expect "but not bytes" '.viewer == "binary" and .zoom == 1'
press minus
expect "which have their own size" '.zoom > 0.9 and .zoom < 0.92'
press Escape
expect_closed "Escape closes"
peek "$files/sizes/b.txt"
expect "the next text is as large" '.viewer == "code" and .zoom > 1.3'
swaymsg '[app_id="peek"] resize set 1000 700' >/dev/null
expect_window "the window can be resized" 1000x700
sleep 0.2
press Escape
expect_closed "Escape closes"
restart_daemon
peek "$files/sizes/c.bin"
expect "unknown files open as bytes, in the size from before the restart" '.viewer == "other" and .zoom < 0.92'
expect_window "and so does the window" 1000x700
shot sizes-other
press Page_Down End
expect "all bytes are there" '.scroll[1] > 200000'
shot sizes-other-end
mouse "move 1638 472" click
expect "a click in the header shows them as text" '.viewer == "code" and .zoom > 1.3'
sleep 0.2
shot sizes-spelled
press 0
expect "0 goes back to the size from the settings" '.zoom == 1'
press Escape
expect_closed "Escape closes"

# On a monitor that is too small, the window fits, but its size is not forgotten.
swaymsg output HEADLESS-1 resolution 900x650 >/dev/null
sleep 0.5
peek "$files/sizes/b.txt"
expect_window "a small monitor makes it smaller" 900x650
press Escape
expect_closed "Escape closes"
swaymsg output HEADLESS-1 resolution 2560x1600 >/dev/null
sleep 0.5
peek "$files/sizes/b.txt"
expect_window "for as long as it is there" 1000x700
