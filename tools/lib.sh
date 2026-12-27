# shellcheck shell=bash
# Shared by the tools; source it from the root of the project.

# The files of a kind that git knows about or would add, one per line: sources <pattern...>
sources() {
  git ls-files --cached --others --exclude-standard -- "$@" | while read -r file; do
    [ ! -f "$file" ] || echo "$file"
  done
}

cpp_files() { sources '*.cpp' '*.hpp' '*.h'; }
qml_files() { sources '*.qml'; }
shell_files() { sources '*.sh' 'tools/*' '.githooks/*' 'tests/data/make-*' | xargs -r grep -lE '^#!/usr/bin/env bash|shell=bash'; }
nix_files() { sources '*.nix'; }
