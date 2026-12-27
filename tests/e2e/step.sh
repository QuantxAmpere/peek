#!/usr/bin/env bash
# viewers: mesh
# CAD models, and what happens when converting one goes wrong.
# shellcheck source=tests/e2e/lib.sh
source "$(dirname "$0")/lib.sh"

data=$(dirname "$0")/../data
"$data/make-step" "$files/a.step" 4
"$data/make-step" "$files/b.step" 40
printf 'ISO-10303-21;\nHEADER;\nENDSEC;\nDATA;\n#1=CARTES' >"$files/c.step"
echo 'after all of them' >"$files/d.txt"
start_daemon
start_thunar

press Home space
expect_file "Space opens a STEP file" a.step
expect "as a model" '.viewer == "mesh" and .stage == "ready"'
sleep 0.8
shot step
[ "$(find "$XDG_CACHE_HOME/peek/mesh" -type f | wc -l)" = 1 ] || fail "only the result should be in the cache"
press e
sleep 0.4
shot step-without-edges

press p
expect_file "p goes on" b.step
expect "to a large one, whose points are there first" '.viewer == "mesh" and .stage == "partial"'
worker=$(pgrep -P "$daemon_pid" -f 'peek-worker step') || fail "nothing converts it"
kill -KILL "$worker"
expect "without its worker it cannot be shown" '.error != null'
shot step-crash
press p
expect_file "but everything else can" c.step
expect "a broken one is an error, too" '.error != null'
press p
expect_file "and p still goes on" d.txt
expect "to the text" '.viewer == "code" and .stage == "ready"'
press Escape
expect_closed "Escape closes"
