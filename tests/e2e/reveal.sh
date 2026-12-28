#!/usr/bin/env bash
# viewers: mesh
# A CAD model builds itself up in the same way on every opening, also on the first one: points, edges, faces. With the other
# animation, a plane rises through it, as through an STL file.
# shellcheck source=tests/e2e/lib.sh
source "$(dirname "$0")/lib.sh"

"$(dirname "$0")/../data/make-step" "$files/a.step" 4
export PEEK_TRACE=$XDG_RUNTIME_DIR/trace

# Did the model start with nothing but points, which moved before there were faces, and is it complete now?
builds_up() { # <what>
  expect "$1" '.visible and .stage == "ready"'
  sleep 2.5
  tac "$PEEK_TRACE" | sed '/"event":"show"/q' | tac | jq -se '
    map(select(.event == "model"))
    | any(.triangles == 0 and .cloud == 1 and .settled < 0.5)
      and any(.triangles == 0 and .settled > 0 and .settled < 1)
      and (map(select(.triangles > 0 and .edges < 1)) | length == 0)
      and (last | .triangles > 100 and .edges == 1 and .cloud == 0)' >/dev/null || fail "$1: it does not build itself up"
  echo "ok: $1: it builds itself up"
}
again() { # <what>
  press Escape
  expect_closed "Escape closes"
  press space
  builds_up "$1"
}
rises() { # <what>
  expect "$1" '.visible and .stage == "ready"'
  sleep 2
  tac "$PEEK_TRACE" | sed '/"event":"show"/q' | tac | jq -se '
    map(select(.event == "model"))
    | any(.triangles > 0 and .reveal > 0 and .reveal < 1)
      and all(.cloud == 0 and .settled == 0)
      and (map(select(.triangles == 0 and .edges > 0)) | length == 0)
      and (last | .triangles > 3 and .reveal == 1)' >/dev/null || fail "$1: no plane rises through it"
  echo "ok: $1: a plane rises through it"
}

start_daemon
start_thunar
press Home
sleep 4 # it is converted before it is opened
press space
builds_up "a model that was preloaded"
again "the same one again"
peek --quit
wait "$daemon_pid"

start_daemon
press space
builds_up "a model from the cache"
again "and that one again"
press Escape
expect_closed "Escape closes"
peek --quit
wait "$daemon_pid"

rm -r "$XDG_CACHE_HOME/peek/mesh"
start_daemon
peek "$files/a.step"
builds_up "a model that is being converted"
peek --quit
wait "$daemon_pid"

rm -r "$XDG_CACHE_HOME/peek/mesh"
mkdir -p "$XDG_CONFIG_HOME/peek"
echo '{"stepAnimation": "plane"}' >"$XDG_CONFIG_HOME/peek/settings.json"
start_daemon
peek "$files/a.step"
rises "with the other animation, a model that is being converted"
peek "$files/a.step"
expect_closed "the same file closes"
peek "$files/a.step"
rises "and that one again"
peek --quit
