#!/usr/bin/env bash
# viewers: office pdf csv
# Office files: first a draft, then what LibreOffice makes of them, and spreadsheets.
# shellcheck source=tests/e2e/lib.sh
source "$(dirname "$0")/lib.sh"

samples=$XDG_RUNTIME_DIR/samples
"$(dirname "$0")/../data/make-office" "$samples" >/dev/null
cp "$samples/report.docx" "$files/a.docx"
cp "$samples/talk.pptx" "$files/b.pptx"
cp "$samples/table.xlsx" "$files/c.xlsx"
cp "$samples/table.ods" "$files/d.ods"
printf 'PK\003\004 and then nothing of use' >"$files/e.docx"
# LibreOffice takes its time when the computer is busy, most of all the first time. How fast it is does not matter here.
converted() { # <what>
  local end=$((SECONDS + 25))
  until [ "$SECONDS" -ge "$end" ] || peek --state | jq -e '.stage == "ready"' >/dev/null; do sleep 0.1; done
  expect "$1" '.stage == "ready"'
}
start_daemon
start_thunar

press Home space
expect_file "Space opens a text" a.docx
expect "with a draft" '.viewer == "office" and .stage == "partial"'
sleep 0.3
shot office-draft
converted "and then the real pages"
sleep 0.6
shot office-pages
press Page_Down
expect "that can be scrolled" '.scroll[1] > 100'

press p
expect_file "p goes on" b.pptx
expect "to slides" '.viewer == "office" and .stage != "loading"'
sleep 0.3
shot office-slides-draft
converted "and their real pages"
press Page_Down
sleep 0.5
expect "Page Down goes to the next slide" '.scroll[1] > 700'
shot office-slides

press p
expect_file "p goes on" c.xlsx
expect "to a spreadsheet" '.viewer == "sheet" and .stage == "ready"'
sleep 0.4
shot office-sheet
press Page_Down
expect "that can be scrolled" '.scroll[1] > 100'
press Tab
expect "Tab goes to the next sheet" '.scroll[1] == 0 and .stage == "ready"'
sleep 0.3
shot office-second-sheet

press p
expect_file "p goes on" d.ods
expect "to a spreadsheet that LibreOffice converts" '.viewer == "sheet" and .stage == "ready"'
press p
expect_file "p goes on" e.docx
expect "to a broken file" '.error != null'

[ "$(find "$XDG_CACHE_HOME/peek/office" -mindepth 1 | wc -l)" = 3 ] || fail "only the results should be in the cache"
start=$(date +%s%N)
press u u u u
expect_file "back to the first one" a.docx
expect "which is there at once" '.stage == "ready"'
[ $((($(date +%s%N) - start) / 1000000)) -lt 2500 ] || fail "it was converted again"
press Escape
expect_closed "Escape closes"
