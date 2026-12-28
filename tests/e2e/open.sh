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
cat >"$XDG_DATA_HOME/applications/test-other.desktop" <<END
[Desktop Entry]
Type=Application
Name=Test Other
Exec=cp %f $opened.other
MimeType=text/html;text/csv;application/x-trash;
END
printf '[Default Applications]\ntext/plain=test-editor.desktop\n%s\n' \
  "$(printf '%s=test-other.desktop\n' text/html text/csv application/x-trash)" >"$XDG_CONFIG_HOME/mimeapps.list"
start_daemon
start_thunar

press Home Right space
expect_file "a text file is shown" "text%20file.txt"
press Return
expect_closed "Return closes the preview"
sleep 0.3
cmp -s "$opened" "$files/text file.txt" || fail "the program did not get the file"
echo "ok: Return opens the program"

press Right space
expect_file "a file that no program opens is shown" unknown.qqq
# Keys go to Thunar until the window is there.
wait_window '.focused and .app_id == "peek"'
press Return
expect_file "without a program the preview stays" unknown.qqq
sleep 0.3
shot no-program
press Escape
expect_closed "Escape closes it"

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
press Escape
expect_closed "Escape closes"

# What is shown as text goes to the editor, whatever is set for the file; as bytes it goes to its own program.
kinds=$XDG_RUNTIME_DIR/kinds
mkdir "$kinds"
for name in code.py.bak notes.md page.html table.csv; do echo "a,b" >"$kinds/$name"; done
opens() { # <name> <file that the program writes> [key before Return]
  rm -f "$opened" "$opened.other"
  peek "$kinds/$1"
  expect_file "$1 is shown" "$1"
  press "${@:3}" Return
  expect_closed "Return closes the preview"
  local end=$((SECONDS + 3))
  until cmp -s "$2" "$kinds/$1"; do
    [ "$SECONDS" -lt "$end" ] || fail "$1 went to the wrong program"
    sleep 0.05
  done
  echo "ok: $1 goes to the right program"
}
opens code.py.bak "$opened"
opens table.csv "$opened"
opens notes.md "$opened"
opens page.html "$opened.other"
opens code.py.bak "$opened.other" Tab
peek --quit
