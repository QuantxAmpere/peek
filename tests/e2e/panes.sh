#!/usr/bin/env bash
# viewers: code
# The split view, and a selection that changes in Thunar itself while the preview is open.
# shellcheck source=tests/e2e/lib.sh
source "$(dirname "$0")/lib.sh"

focus_thunar() {
  swaymsg '[app_id="(?i)thunar"] focus' >/dev/null
  sleep 0.3
}

for name in b c d e; do echo "$name" >"$files/$name.txt"; done
start_daemon
start_thunar

press Home space
expect_file "Space opens the first file" b.txt
focus_thunar
press Right
expect_file "the preview follows a selection made in Thunar" c.txt
press End
expect_file "and another one" e.txt
press space
expect_closed "Space in Thunar closes it"

press F3
sleep 0.5
shot split-view
press Home space
expect_file "Space works in the second half" b.txt
press p
expect_file "p moves the selection there" c.txt
press Escape
expect_closed "Escape closes"
