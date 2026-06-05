#!/bin/sh
DIR="$(dirname "$0")"
cd "$DIR" || exit 1

[ -z "$PLATFORM" ] && PLATFORM="tg5040"
[ -z "$LOGS_PATH" ] && LOGS_PATH="/mnt/SDCARD/.userdata/$PLATFORM/logs"

mkdir -p "$LOGS_PATH"
chmod a+rw /dev/snd/* 2>/dev/null

export LD_LIBRARY_PATH="$DIR:$DIR/bin:$DIR/bin/$PLATFORM:$LD_LIBRARY_PATH"
export HOME="/mnt/SDCARD/.userdata/$PLATFORM"

"$DIR/bin/$PLATFORM/fms-midi-sync.elf" >> "$LOGS_PATH/fms-midi-sync.txt" 2>&1
