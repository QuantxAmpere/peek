# shellcheck shell=bash
# Shared by the end-to-end tests. They run inside of tools/headless, with the build directory as first argument:
#
#   tools/headless tests/e2e/follow.sh build/dev
set -euo pipefail

build=$(realpath "${1:?the build directory is missing}")
export PATH=$build/bin:$PATH QT_FORCE_STDERR_LOGGING=1
export THUNARX_ENABLE_CUSTOM_DIRS=TRUE THUNARX_DIRS=$build/plugin
files=$(mktemp -d "$XDG_RUNTIME_DIR/files.XXXX")
# Stop these by their number only: the user's own Thunar and peek have the same names.
daemon_pid=''
thunar_pid=''
export daemon_pid thunar_pid

fail() {
  echo "FAILED: $*" >&2
  echo "state: $(peek --state 2>&1)" >&2
  tail -n 20 "$XDG_RUNTIME_DIR"/*.log >&2 || true
  [ -z "${PEEK_E2E_SHOTS:-}" ] || grim "$PEEK_E2E_SHOTS/failed-$$.png"
  exit 1
}

# Waits until the state fulfills a jq condition: expect <what> <condition>
expect() {
  local end=$((SECONDS + 8))
  until peek --state 2>/dev/null | jq -e "$2" >/dev/null; do
    [ "$SECONDS" -lt "$end" ] || fail "$1 ($2)"
    sleep 0.02
  done
  echo "ok: $1"
}

expect_file() { expect "$1" ".visible and (.uri // \"\" | endswith(\"/$2\"))"; } # <what> <name>
expect_closed() { expect "$1" '.visible | not'; }

shot() { [ -z "${PEEK_E2E_SHOTS:-}" ] || grim "$PEEK_E2E_SHOTS/$1.png"; } # <name>

# wtype numbers its keys in the order of their first use, and GTK remembers which key a number was in an earlier call. So
# every call names all keys in the same order, by releasing them, which does nothing.
all_keys=(space Escape Return Home End Left Right Up Down Tab BackSpace F3 F10 comma plus R minus Page_Up Page_Down)
for key in {a..z} {0..9}; do all_keys+=("$key"); done

# All keys of a sequence in one call; a key right after a window opened or got the focus would be lost.
press() {
  local arguments=() key
  for key in "${all_keys[@]}"; do arguments+=(-p "$key"); done
  arguments+=(-s 150)
  for key in "$@"; do
    [[ " ${all_keys[*]} " == *" ${key##*+} "* ]] || fail "$key is missing in all_keys"
    case $key in
      ctrl+shift+*) arguments+=(-M ctrl -M shift -k "${key##*+}" -m shift -m ctrl) ;;
      ctrl+*) arguments+=(-M ctrl -k "${key#ctrl+}" -m ctrl) ;;
      shift+*) arguments+=(-M shift -k "${key#shift+}" -m shift) ;;
      *) arguments+=(-k "$key") ;;
    esac
    arguments+=(-s 100)
  done
  wtype "${arguments[@]}"
}

wait_window() { # <jq condition on a window of sway's tree>
  local end=$((SECONDS + 15))
  until swaymsg -t get_tree | jq -e "[.. | objects | select(.pid?) | select($1)] | length > 0" >/dev/null; do
    [ "$SECONDS" -lt "$end" ] || fail "no window: $1"
    sleep 0.05
  done
}

start_daemon() {
  peek --daemon 2>>"$XDG_RUNTIME_DIR/peek.log" &
  daemon_pid=$!
  expect "the daemon answers" '.visible == false'
}

start_thunar() { # [folder]
  thunar "${1:-$files}" 2>>"$XDG_RUNTIME_DIR/thunar.log" &
  thunar_pid=$!
  wait_window '(.app_id // "") | test("thunar"; "i")'
  sleep 0.6 # it reads the folder after the window is there
}

# Crashes one of the two that this test has started.
crash() { # <pid>
  kill -KILL "$1"
  wait "$1" 2>/dev/null || true
}

# The mouse: a line for tests/tools/pointer.cpp per argument. The window lies in the middle of the screen of 2560x1600 and is
# 1800x1160 large with its header of 48.
mouse() { # <command>...
  if [ -z "${pointer_input:-}" ]; then
    mkfifo "$XDG_RUNTIME_DIR/pointer"
    pointer 2560x1600 <"$XDG_RUNTIME_DIR/pointer" &
    exec {pointer_input}>"$XDG_RUNTIME_DIR/pointer"
    sleep 0.3 # programs have to notice that there is one
  fi
  printf '%s\n' "$@" >&"$pointer_input"
  sleep 0.1
}
