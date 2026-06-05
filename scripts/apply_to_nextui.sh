#!/bin/sh
set -eu

if [ "$#" -ne 1 ]; then
  echo "usage: $0 /path/to/NextUI" >&2
  exit 2
fi

NEXTUI="$1"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"

if [ ! -d "$NEXTUI/workspace/all" ]; then
  echo "error: $NEXTUI does not look like a NextUI checkout" >&2
  exit 1
fi

apply_patch_once() {
  target="$1"
  patch="$2"

  if git -C "$target" apply --check "$patch" >/dev/null 2>&1; then
    git -C "$target" apply "$patch"
    echo "applied: $patch"
    return 0
  fi

  if git -C "$target" apply --reverse --check "$patch" >/dev/null 2>&1; then
    echo "already applied: $patch"
    return 0
  fi

  echo "error: patch does not apply cleanly: $patch" >&2
  return 1
}

cp -R "$ROOT/workspace/." "$NEXTUI/workspace/"
echo "copied workspace overlay"

apply_patch_once "$NEXTUI" "$ROOT/patches/minarch/001-fms-midi-bridge.patch"

for platform in tg5040 tg5050; do
  gpsp="$NEXTUI/workspace/$platform/cores/src/gpsp"
  if [ -d "$gpsp/.git" ]; then
    apply_patch_once "$gpsp" "$ROOT/patches/gpsp/001-fms-serial-injection.patch"
    touch "$gpsp/.patched-all"
  else
    echo "gpsp source not present for $platform; NextUI will apply the copied common core patch during build"
  fi

  mgba="$NEXTUI/workspace/$platform/cores/src/mgba"
  if [ -d "$mgba/.git" ]; then
    apply_patch_once "$mgba" "$ROOT/patches/mgba/001-fms-serial-injection.patch"
    touch "$mgba/.patched-all"
  else
    echo "mgba source not present for $platform; NextUI will apply the copied common core patch during build"
  fi
done

echo "done"
