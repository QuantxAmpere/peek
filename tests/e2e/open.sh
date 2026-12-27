#!/usr/bin/env bash
# viewers: code
# Return, and what happens when a part of peek goes away.
# shellcheck source=tests/e2e/lib.sh
source "$(dirname "$0")/lib.sh"

mkdir "$files/folder"
echo inside >"$files/folder/inside.txt"
echo text >"$files/text file.txt"
head -c 100 /dev/zero >"$files/unknown.qqq"
opened=$XDG_RUNTIME_DIR/opened
mkdir -p "$XDG_DATA_HOME/applications" "$XDG_CONFIG_HOME"
cat >"$XDG_DATA_HOME/applications/test-editor.desktop" <<END
[Desktop Entry]
Type=Application
Name=Test Editor
Exec=cp %f $opened
MimeType=text/plain;
END
printf '[Default Applications]\ntext/plain=test-editor.desktop\n' >"$XDG_CONFIG_HOME/mimeapps.list"
start_daemon
start_thunar

press Home Right space
expect_file "a text file is shown" "text%20file.txt"
press Return
expect_closed "Return closes the preview"
sleep 0.3
cmp -s "$opened" "$files/text file.txt" || fail "the program did not get the file"
echo "ok: Return opens the program"

press Right space Return
expect_file "without a program the preview stays" unknown.qqq
sleep 0.3
shot no-program
press Escape

press Home space
expect_file "a folder is shown" folder
press Return
expect_closed "Return on a folder closes the preview"
sleep 0.5
press Home space
expect_file "and goes into it" inside.txt
press Escape
expect_closed "Escape closes"

crash "$daemon_pid"
press space
expect_file "Space starts the daemon again" inside.txt
press Escape
expect_closed "Escape closes"

crash "$thunar_pid"
start_thunar
press End space
expect_file "a new Thunar works too" unknown.qqq
peek --quit
