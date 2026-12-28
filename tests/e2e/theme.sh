#!/usr/bin/env bash
# viewers: code gcode
# The preview follows the theme of the desktop while it is open.
# shellcheck source=tests/e2e/lib.sh
source "$(dirname "$0")/lib.sh"

unset GTK_THEME # it would win over the settings
theme() { dconf write /org/gnome/desktop/interface/gtk-theme "'$1'"; }
header() { grim -g "390,230 1780x30" -t ppm - | sha256sum; }
echo text >"$files/a.txt"
theme Adwaita
start_daemon
peek "$files/a.txt"
expect_file "a text is shown" a.txt
sleep 1
light=$(header)
shot theme-light
theme Adwaita-dark
sleep 1
[ "$(header)" != "$light" ] || fail "the preview does not follow the theme"
echo "ok: it follows the theme"
shot theme-dark
theme Adwaita
sleep 1
shot theme-light-again
[ "$(header)" = "$light" ] || fail "the first theme looks different when it comes back"
echo "ok: and back, with the same font"

# The colors of the terminal change as well, and then an open preview looks as if it had been opened with them.
terminal() { # <foreground> <background> <all others>
  {
    printf 'foreground %s\nbackground %s\ntext_fg_override_threshold 5.0 ratio\n' "$1" "$2"
    printf "color%s $3\n" {0..15}
  } >"$XDG_RUNTIME_DIR/kitty.conf"
  mkdir -p "$XDG_CONFIG_HOME/system-theme/current"
  mv "$XDG_RUNTIME_DIR/kitty.conf" "$XDG_CONFIG_HOME/system-theme/current/kitty-theme.conf"
}
# Without the header.
view() { grim -g "380,280 1800x1080" "$XDG_RUNTIME_DIR/$1.png"; }
# Apart from rounding, and from what shimmers at the edges of lines in 3D.
same() {
  local different
  different=$(compare -fuzz 3% -metric AE "$XDG_RUNTIME_DIR/$1.png" "$XDG_RUNTIME_DIR/$2.png" null: 2>&1 || true)
  awk -v count="${different%% *}" 'BEGIN { exit !(count + 0 < 300) }'
}
printf 'word = other + 1  # note\n' >"$files/b.py"
printf ';LAYER_CHANGE\n;TYPE:Outer wall\nG1 X10 Y10 Z0.2 F9000\nG1 X90 Y10 E1\nG1 X90 Y90 E2\n' >"$files/c.gcode"
for name in b.py c.gcode; do
  terminal '#e8e2d0' '#16222b' '#8bbcdb'
  peek "$files/$name"
  expect_file "$name is shown" "$name"
  sleep 3 # until it has built itself up
  view before
  terminal '#1b1916' '#d3cdbc' '#f7e473'
  sleep 1
  view switched
  shot "theme-$name-switched"
  ! same before switched || fail "$name does not follow the terminal"
  peek --quit
  wait "$daemon_pid"
  start_daemon
  peek "$files/$name"
  expect_file "$name is shown again" "$name"
  sleep 3
  shot "theme-$name-fresh"
  view fresh
  same switched fresh || fail "$name has kept some of its colors"
  echo "ok: $name follows the terminal"
done
peek --quit
