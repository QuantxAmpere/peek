#!/usr/bin/env bash
# viewers: code
# The settings dialog, with the keyboard alone.
# shellcheck source=tests/e2e/lib.sh
source "$(dirname "$0")/lib.sh"

settings=$XDG_CONFIG_HOME/peek/settings.json
saved() { # <what> <jq condition>
  local end=$((SECONDS + 5))
  until jq -e "$2" "$settings" >/dev/null 2>&1; do
    [ "$SECONDS" -lt "$end" ] || fail "$1: $(cat "$settings")"
    sleep 0.05
  done
  echo "ok: $1"
}

echo text >"$files/a.txt"
start_daemon
peek "$files/a.txt"
expect_file "the preview is open" a.txt

press comma
expect "the comma opens the settings" .settingsOpen
sleep 0.3
shot settings
press Right
saved "the arrow keys choose" '.focusAfterOpen == "thunar"'
press Tab space
saved "Space switches" '.autoplay == false'
expect "Space does not close the preview" '.visible and .settingsOpen'
press Tab Tab Return
saved "Return switches" '.animations == false'
press Escape
expect "Escape closes only the dialog" '.visible and (.settingsOpen | not)'
press Escape
expect_closed "Escape closes the preview"
