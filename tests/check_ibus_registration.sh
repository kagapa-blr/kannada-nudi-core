#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-only
set -eu

repo_root="$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)"

if ! grep -q 'ibus_bus_register_component' "$repo_root/src/platform/linux/ibus_engine.cpp"; then
  echo 'Missing IBus component registration in src/platform/linux/ibus_engine.cpp' >&2
  exit 1
fi

# File, engine name and program must match CMakeLists.txt. The suite and the keyboard
# package must not share any of them, otherwise they cannot be installed together.
check_component() {
  if ! grep -q "<name>$2</name>" "$repo_root/$1"; then
    echo "$1 is missing the engine $2" >&2
    exit 1
  fi
  if ! grep -q "<exec>$3</exec>" "$repo_root/$1"; then
    echo "$1 is missing the program $3" >&2
    exit 1
  fi
}

check_component com.kagapa.Nudi.xml nudi /usr/libexec/ibus-engine-nudi
check_component com.kagapa.NudiKeyboard.xml nudi-keyboard \
  /usr/libexec/kannada-nudi-keyboard/ibus-engine-nudi-keyboard

if grep -q 'nudi-kacheri-suite' "$repo_root/debian/control"; then
  echo 'The keyboard package must not conflict with the Nudi Kacheri Suite' >&2
  exit 1
fi

echo 'IBus registration contract is present.'
