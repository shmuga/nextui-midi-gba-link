#!/bin/sh
set -eu

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
PLATFORM="${PLATFORM:-tg5040}"

if [ -z "${CROSS_COMPILE:-}" ]; then
  echo "error: CROSS_COMPILE is required" >&2
  exit 1
fi

cd "$ROOT/src"
make PLATFORM="$PLATFORM"
