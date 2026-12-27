#!/usr/bin/env bash
# viewers: code
# Thunar goes away when a program opens a file, and comes back when that is closed.
# shellcheck source=tests/e2e/lib.sh
source "$(dirname "$0")/lib.sh"

mkdir "$files/folder"
for name in a b c; do echo "$name" >"$files/folder/$name.txt"; done
mkdir -p "$XDG_DATA_HOME/applications" "$XDG_CONFIG_HOME/peek"
cat >"$XDG_RUNTIME_DIR/editor.qml" <<END
import QtQuick
Window { visible: true; title: "test editor"; Text { focus: true; text: "Escape closes"; Keys.onEscapePressed: Qt.quit() } }
END
# Programs do not get the plugins of peek, and in the development shell those are the only ones.
cat >"$XDG_RUNTIME_DIR/editor" <<END
#!/usr/bin/env bash
export QT_PLUGIN_PATH='${QT_PLUGIN_PATH:-}' QML_IMPORT_PATH='${QML_IMPORT_PATH:-}'
exec qml "$XDG_RUNTIME_DIR/editor.qml" 2>"$XDG_RUNTIME_DIR/editor.log"
END
chmod +x "$XDG_RUNTIME_DIR/editor"
cat >"$XDG_DATA_HOME/applications/test-editor.desktop" <<END
[Desktop Entry]
Type=Application
Name=Test Editor
Exec=$XDG_RUNTIME_DIR/editor %f
MimeType=text/plain;
END
printf '[Default Applications]\ntext/plain=test-editor.desktop\n' >"$XDG_CONFIG_HOME/mimeapps.list"
settings=$XDG_CONFIG_HOME/peek/settings.json
echo '{"hideThunar": true, "bringThunarBack": true}' >"$settings"

export HYPRLAND_INSTANCE_SIGNATURE=test
mkdir -p "$XDG_RUNTIME_DIR/hypr/test"
"$(dirname "$0")/../tools/hyprland" "$XDG_RUNTIME_DIR/hypr/test" 2>"$XDG_RUNTIME_DIR/hyprland.log" &
until [ -S "$XDG_RUNTIME_DIR/hypr/test/.socket.sock" ]; do sleep 0.02; done

editor='.name == "test editor"'
thunar='(.app_id // "") | test("thunar"; "i")'
gone() { # <what> <jq condition on a window>
  local end=$((SECONDS + 5))
  while swaymsg -t get_tree | jq -e "[.. | objects | select(.pid?) | select($2)] | length > 0" >/dev/null; do
    [ "$SECONDS" -lt "$end" ] || fail "$1"
    sleep 0.05
  done
  echo "ok: $1"
}

start_daemon
start_thunar "$files/folder"
press Home Right space
expect_file "the second file is shown" b.txt
press Return
wait_window "$editor"
gone "Thunar goes away when the program is there" "$thunar"
shot hidden
kill -0 "$thunar_pid" || fail "Thunar has ended"
press Escape
gone "the program is closed" "$editor"
wait_window "$thunar"
sleep 0.4
shot back
press space
expect_file "Thunar is back in the same folder with the same file" b.txt
press p
expect_file "and works as before" c.txt

press Return
wait_window "$editor"
gone "it goes away again" "$thunar"
crash "$daemon_pid"
wait_window "$thunar"
echo "ok: without peek nobody would bring it back, so it does that itself"
swaymsg "[title=\"test editor\"] kill" >/dev/null
gone "the program is closed" "$editor"

echo '{"hideThunar": true, "bringThunarBack": false}' >"$settings"
start_daemon
sleep 0.4
press space
expect_file "Space still works" c.txt
press Return
wait_window "$editor"
gone "Thunar closes" "$thunar"
press Escape
gone "the program is closed" "$editor"
sleep 0.4
swaymsg -t get_tree | jq -e "[.. | objects | select(.pid?)] | length == 0" >/dev/null || fail "a window came back"
echo "ok: and nothing comes back"
