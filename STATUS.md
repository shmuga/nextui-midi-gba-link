# Status

Target baseline:

```text
NextUI-20260407-0 2fc849a
```

## Implemented

- Standalone NextUI pak for `tg5040`.
- On-device enable/disable/toggle/status app.
- Automatic backup/restore for replaced files.
- MinArch runtime MIDI bridge.
- In-game `Options -> FMS MIDI` page with:
  - bridge mode
  - MIDI device selection
  - connection and counter diagnostics
- `MIDI -> GBA` mode:
  - reads USB raw MIDI realtime messages
  - maps MIDI clock/start/stop to FMS GBA serial bytes `01/02/03`
  - supports gpSP and mGBA serial receive injection
- `GBA -> MIDI` mode:
  - detects FMS outgoing GBA serial bytes `01/02/03`
  - writes MIDI realtime clock/start/stop to the selected raw MIDI device
- Release logging compiled out.
- Patched targets:

```text
/mnt/SDCARD/.system/tg5040/bin/minarch.elf
/mnt/SDCARD/.system/tg5040/cores/gpsp_libretro.so
/mnt/SDCARD/Emus/tg5040/MGBA.pak/mgba_libretro.so
```

## Built Release

```text
dist/FMS MIDI Sync.pak
dist/FMS MIDI Sync.pak.zip
```

## Important Caveat

This pak replaces emulator/front-end binaries. Users should back up the SD card, or at least the patched files listed in `README.md`, before installing.

gpSP is the recommended core for FMS sync timing. mGBA support is included but should be treated as experimental until more on-device timing tests are done.
