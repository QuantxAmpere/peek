#!/usr/bin/env bash
# viewers: pdf
# Reading a PDF: scrolling, zooming, coming back to the same place, and files that cannot be shown.
# shellcheck source=tests/e2e/lib.sh
source "$(dirname "$0")/lib.sh"

data=$(dirname "$0")/../data
parts=()
for _ in {1..20}; do parts+=("$data/pages.pdf" 1-3); done
mutool merge -o "$files/a.pdf" "${parts[@]}"
cp "$data/locked.pdf" "$files/b.pdf"
printf '%%PDF-1.7\nnothing' >"$files/c.pdf"
start_daemon
start_thunar

press Home space
expect_file "Space opens the document" a.pdf
expect "at its start" '.viewer == "pdf" and .stage == "ready" and .scroll[1] == 0'
fit=$(peek --state | jq .zoom)
shot pdf
press Page_Down Page_Down
expect "Page Down scrolls" '.scroll[1] > 1000'
press End
expect "End goes to the end" '.scroll[1] > 50000'
press plus plus
expect "plus makes it larger" ".zoom > $fit * 1.15"
press 0
expect "0 fits the width again" "(.zoom - $fit | fabs) < 0.001"
press Home Page_Down
expect "Home goes to the start" '.scroll[1] > 500 and .scroll[1] < 2000'
sleep 0.7
place=$(peek --state | jq '.scroll[1]')

press p
expect_file "p goes on" b.pdf
expect "a document with a password is explained" '.stage == "failed" and (.error | test("password"))'
shot pdf-password
press p
expect_file "a broken document" c.pdf
expect "is explained" '.stage == "failed" and .error != null'
press space
expect_closed "Space closes"
press Home space
expect_file "the first one again" a.pdf
expect "shows the same place" "(.scroll[1] - $place | fabs) < 2"

peek --quit
wait "$daemon_pid" || fail "peek --quit"
start_daemon
peek "$files/a.pdf"
expect "also after a restart" ".stage == \"ready\" and (.scroll[1] - $place | fabs) < 2"
