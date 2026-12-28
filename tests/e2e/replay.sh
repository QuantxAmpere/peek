#!/usr/bin/env bash
# viewers: mesh gcode code
# What builds itself up does so on every opening, also if the file is still loaded.
# shellcheck source=tests/e2e/lib.sh
source "$(dirname "$0")/lib.sh"

data=$(dirname "$0")/../data
{
  echo 'solid a'
  for corners in '0 0 0 40 0 0 0 40 0' '0 0 0 0 0 40 40 0 0' '0 0 0 0 40 0 0 0 40' '40 0 0 0 0 40 0 40 0'; do
    read -ra at <<<"$corners"
    printf 'facet normal 0 0 0\nouter loop\nvertex %s %s %s\nvertex %s %s %s\nvertex %s %s %s\nendloop\nendfacet\n' "${at[@]}"
  done
  echo 'endsolid a'
} >"$files/a.stl"
"$data/make-step" "$files/b.step" 4
printf ';LAYER_CHANGE\n;TYPE:Outer wall\nG1 X10 Y10 Z0.2 F9000\nG1 X90 Y10 E1\nG1 X90 Y90 E2\n' >"$files/c.gcode"
for line in {1..200}; do printf "%s %0150d\n" "$line" 0; done >"$files/d.txt"
start_daemon

# Without the header and the toolbar, which comes and goes on its own.
view() { grim -g "760,300 1300x850" -t ppm - | sha256sum; }
empty=$(view) # no window yet
for name in a.stl b.step c.gcode d.txt; do
  peek "$files/$name"
  expect_file "$name is shown" "$name"
  expect "all of it" '.stage == "ready"'
  sleep 3
  settled=$(view)
  shot "replay-$name-settled"
  # One picture during the animation is enough. The computer may be too busy to get it the first time.
  moves=
  for try in {1..8}; do
    peek "$files/$name"
    expect_closed "$name is closed"
    peek "$files/$name"
    for _ in {1..4}; do
      now=$(view)
      if [ "$now" != "$settled" ] && [ "$now" != "$empty" ]; then moves=1; fi
    done
    [ -z "$moves" ] || break
  done
  [ -n "$moves" ] || fail "$name does not build itself up again"
  shot "replay-$name-$try"
  sleep 2.5
  [ "$(view)" = "$settled" ] || fail "$name does not look as before"
  echo "ok: $name builds itself up again"
  peek --quit
  wait "$daemon_pid"
  start_daemon
done
peek --quit
