# Status

Created for target baseline:

```text
NextUI-20260407-0 2fc849a
```

## Implemented

- Standalone NextUI PAK metadata and launcher.
- Minimal command-line PAK app:
  - `status`
  - `enable`
  - `disable`
  - `toggle`
- Config state under:

```text
/mnt/SDCARD/.userdata/shared/fms-midi-sync
```

- Runtime bridge module:
  - reads raw USB MIDI realtime bytes from `/dev/midi*` and scanned `/dev/snd/midiC*D*` raw MIDI devices
  - translates MIDI Start/Clock/Stop to FMS `02/01/03`
  - passes MIDI clock through 1:1 because FMS GBA sync expects 24 PPQN
  - queues bytes for delivery before `core.run()`
  - preserves a queued byte if gpSP/FMS has not re-armed serial receive yet
  - uses a gpSP serial push function discovered via `dlsym`
  - logs lifecycle, MIDI open/read errors, start/stop, and periodic counters to:

```text
/mnt/SDCARD/.userdata/shared/fms-midi-sync/bridge.log
```

- Concrete gpSP patch:
  - exports `gpsp_fms_serial_push_byte`
  - injects bytes into armed normal 8-bit serial receive
  - writes `SIODATA8`, clears `SIOCNT` start, and flags serial IRQ
- Concrete MinArch patch:
  - compiles `workspace/all/fms-midi/fms_midi_bridge.c`
  - starts/stops the bridge with core lifecycle
  - calls the bridge before each emulated frame
  - shows in-game toast notifications for MIDI connect/waiting, first clock, start, stop, and missing gpSP hook
  - adds an `Options > FMS MIDI` status page with device path and clock/queue/send counters
- Pre-patched-source overlay under `workspace/`.
- Already-modified replacement source files under `prepatched/`.
- Pak staging script that ships patched binaries under:
  - `bin/<version>-<platform>/patched`
- On-device backup/restore of the original system files on first enable.
- Pak launcher output is logged to:

```text
/mnt/SDCARD/.userdata/<platform>/logs/fms-midi-sync.txt
```

## Validated Locally

The PAK app and runtime bridge compile with the local host compiler:

```sh
cc -Wall -Wextra -std=gnu99 -I src src/main.c src/config.c
cc -Wall -Wextra -std=gnu99 -I runtime -c runtime/fms_midi_bridge.c
```

Patch validity checked against the local `NextUI` checkout:

```sh
git apply --reverse --check ../nextui-fms-midi-sync/patches/minarch/001-fms-midi-bridge.patch
git apply --reverse --check ../../../../../../nextui-fms-midi-sync/patches/gpsp/001-fms-serial-injection.patch
```

## Still Required

- Test on-device with FMS set to `SYNC GBA IN` and a USB MIDI clock source.

## Built Release

Created a combined Pak for `tg5040` and `tg5050`:

```text
dist/FMS MIDI Sync.pak
dist/FMS MIDI Sync.pak.zip
```

Included patched binaries:

```text
bin/NextUI-20260407-0-2fc849a-tg5040/patched/minarch.elf
bin/NextUI-20260407-0-2fc849a-tg5040/patched/gpsp_libretro.so
bin/NextUI-20260407-0-2fc849a-tg5050/patched/minarch.elf
bin/NextUI-20260407-0-2fc849a-tg5050/patched/gpsp_libretro.so
```

Both gpSP builds export `gpsp_fms_serial_push_byte`.
