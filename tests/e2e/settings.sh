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
press Tab Tab space
saved "without hiding Thunar there is no bringing it back, and Space switches" '.autoplay == false and (has("bringThunarBack") | not)'
press shift+Tab space Tab space
saved "with it there is" '.hideThunar and .bringThunarBack'
shot settings-hiding
press shift+Tab space
saved "both go together" '.hideThunar == false'
press Tab
expect "Space does not close the preview" '.visible and .settingsOpen'
press Tab Tab Return
saved "Return switches" '.animations == false'
press Return Tab Right
saved "STEP files can have another animation" '.animations and .stepAnimation == "plane"'
press shift+Tab Return
saved "but none without animations" '.animations == false'
press Tab Tab Right Right
saved "the arrow keys change a number" '.textSize == 15'
press Tab minus
saved "and so do plus and minus" '.binaryTextSize == 12'
press Tab space
saved "zooming can be forgotten" '.rememberZoom == false'
shot settings-changed
press Escape
expect "Escape closes only the dialog" '.visible and (.settingsOpen | not)'
press plus
expect "plus makes the text larger" '.zoom > 1.05'
press Tab Tab
expect "only for as long as it is there" '.zoom == 1 and .viewer == "code"'
press Escape
expect_closed "Escape closes the preview"
