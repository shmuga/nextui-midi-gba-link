#!/bin/sh
set -eu

if [ "$#" -ne 2 ]; then
  echo "usage: $0 /path/to/NextUI <tg5040|tg5050>" >&2
  exit 2
fi

NEXTUI="$1"
PLATFORM="$2"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VERSION_ID="NextUI-20260407-0-2fc849a"
PAK_NAME="FMS MIDI Sync.pak"
DIST="$ROOT/dist/$PAK_NAME"
VERSION_DIR="$DIST/bin/$VERSION_ID-$PLATFORM"

case "$PLATFORM" in
  tg5040|tg5050) ;;
  *) echo "error: unsupported platform: $PLATFORM" >&2; exit 2 ;;
esac

if [ ! -d "$NEXTUI/workspace/all" ]; then
  echo "error: $NEXTUI does not look like a NextUI checkout" >&2
  exit 1
fi

APP="$ROOT/bin/$PLATFORM/fms-midi-sync.elf"
PATCHED_MINARCH="$NEXTUI/workspace/all/minarch/build/$PLATFORM/minarch.elf"
PATCHED_GPSP="$NEXTUI/workspace/$PLATFORM/cores/output/gpsp_libretro.so"
PATCHED_MGBA="$NEXTUI/workspace/$PLATFORM/cores/output/mgba_libretro.so"

for file in "$APP" "$PATCHED_MINARCH"; do
  if [ ! -f "$file" ]; then
    echo "error: missing required file: $file" >&2
    exit 1
  fi
done

rm -rf "$DIST"
mkdir -p "$DIST/bin/$PLATFORM" "$VERSION_DIR/patched"

cp "$ROOT/launch.sh" "$DIST/launch.sh"
cp "$ROOT/pak.json" "$DIST/pak.json"
cp "$ROOT/files.conf" "$DIST/files.conf"
cp "$APP" "$DIST/bin/$PLATFORM/fms-midi-sync.elf"

cp "$PATCHED_MINARCH" "$VERSION_DIR/patched/minarch.elf"
if [ -f "$PATCHED_GPSP" ]; then
  cp "$PATCHED_GPSP" "$VERSION_DIR/patched/gpsp_libretro.so"
fi
if [ -f "$PATCHED_MGBA" ]; then
  cp "$PATCHED_MGBA" "$VERSION_DIR/patched/mgba_libretro.so"
fi

echo "$DIST"
