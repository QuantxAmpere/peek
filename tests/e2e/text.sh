#!/usr/bin/env bash
# viewers: code csv json markdown
# Reading texts: code, a table, a tree and a page of Markdown.
# shellcheck source=tests/e2e/lib.sh
source "$(dirname "$0")/lib.sh"

{
  echo '#include <vector>'
  echo "// $(printf 'word %.0s' {1..600})"
  for i in {1..2000}; do echo "int number$i = $i; // $i"; done
} >"$files/a.cpp"
{
  echo 'name,number'
  for i in {1..2000}; do echo "row $i,$i"; done
} >"$files/b.csv"
jq -n '[range(500) | {id: ., name: "n", url: "https://example.org"}]' >"$files/c.json"
echo '{"a": [1, 2,, 3]}' >"$files/d.json"
echo '[To the end](#chapter-150)' >"$files/e.md"
for i in {1..200}; do printf '# Chapter %s\n\nSome **text**.\n\n' "$i"; done >>"$files/e.md"
start_daemon
start_thunar

press Home space
expect_file "Space opens source code" a.cpp
expect "as code" '.viewer == "code" and .stage == "ready"'
shot text-code
press Page_Down
expect "Page Down scrolls" '.scroll[1] > 300'
press plus
expect "plus makes it larger" '.zoom > 1.05'
press End
expect "End goes to the end" '.scroll[1] > 30000'
end=$(peek --state | jq '.scroll[1]')
press w End
expect "w makes long lines go on in the next row" ".scroll[1] > $end + 100"
press Home
shot text-wrapped
press w End
expect "and not any more" ".scroll[1] == $end"
press p
expect_file "p goes on" b.csv
expect "to a table" '.viewer == "csv" and .stage == "ready" and .zoom > 1.05 and .scroll[1] == 0'
shot text-csv
press End
expect "End goes to the end" '.scroll[1] > 30000'
press p
expect_file "p goes on" c.json
expect "to a tree" '.viewer == "json" and .stage == "ready"'
shot text-json
press End
expect "that scrolls" '.scroll[1] > 5000'
sleep 0.7
end=$(peek --state | jq '.scroll[1]')
press Home
mouse "move 450 335" click "sleep 200"
press End
expect "a click opens a branch" ".scroll[1] > $end + 40 and .scroll[1] < $end + 200"
press Home
wtype -M ctrl -s 700 -m ctrl &
mouse "sleep 200" "move 440 287" click "sleep 700"
wait $!
press End
expect "Ctrl and a click opens everything below" ".scroll[1] > $end + 5000"
press s
expect "s shows the text of it" '.scroll[1] < 100'
press p
expect_file "p goes on" d.json
expect "to a broken file that is shown nevertheless" '.viewer == "json" and .stage == "ready" and .error == null'
shot text-broken
press p
expect_file "p goes on" e.md
expect "to a page" '.viewer == "markdown" and .stage == "ready"'
shot text-markdown
mouse "move 890 320" click
expect "a link leads to its heading" '.scroll[1] > 5000'
mouse "wheel -3"
press End
expect "that scrolls" '.scroll[1] > 5000'
press minus minus
expect "minus makes it smaller" '.zoom < 0.95'
press space
expect_closed "Space closes"
