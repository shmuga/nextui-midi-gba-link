# NextUI FMS MIDI Sync

NextUI pak for syncing the GBA FM synth `fms.gba` with USB MIDI on TrimUI Smart Pro.

Target baseline:

```text
NextUI-20260407-0 2fc849a
```

## Warning

This pak mutates your NextUI install. It replaces MinArch and patched GBA emulator binaries on the SD card.

Back up your SD card, or at minimum the files listed in [Backup Before Installing](#backup-before-installing), before enabling the pak. The pak has an automatic restore path, but a manual backup is the safer fallback if the SD card is removed during install, the NextUI version does not match, or a later update changes emulator paths.

## What It Does

This pak patches NextUI MinArch plus the GBA cores so FMS GBA link sync can be bridged to USB MIDI.

Supported modes:

| Mode | FMS setting | Result |
| --- | --- | --- |
| `MIDI -> GBA` | `SYNC GBA IN` | external MIDI clock/start/stop controls FMS |
| `GBA -> MIDI` | `SYNC GBA OUT` | FMS acts as master clock and sends MIDI clock/start/stop |

Protocol mapping:

| FMS GBA byte | Meaning | MIDI realtime |
| --- | --- | --- |
| `0x01` | tick | Clock `0xF8` |
| `0x02` | start | Start `0xFA` |
| `0x03` | stop | Stop `0xFC` |

FMS GBA sync expects 24 PPQN. MIDI clock is also 24 PPQN, so clock ticks are passed 1:1.

## Requirements

- TrimUI Smart Pro / NextUI platform `tg5040`.
- NextUI version exactly:

```text
NextUI-20260407-0 2fc849a
```

- `fms.gba`.
- A class-compliant USB MIDI device visible to Linux as raw MIDI:
  - usually `/dev/snd/midiC*D*`
  - fallback paths `/dev/midi1` or `/dev/midi`
- USB host setup that works on the TrimUI Smart Pro.
- For `MIDI -> GBA`: a MIDI clock source such as M8, Ableton via USB MIDI interface, or another hardware/software MIDI clock source.
- For `GBA -> MIDI`: a MIDI destination that accepts realtime clock/start/stop from the TrimUI USB host.

Patched emulator targets included:

- gpSP: `/mnt/SDCARD/.system/tg5040/cores/gpsp_libretro.so`
- mGBA: `/mnt/SDCARD/Emus/tg5040/MGBA.pak/mgba_libretro.so`

gpSP currently behaves better for FMS sync. mGBA support is included, but use gpSP first when debugging timing.

## Install

1. Mount the NextUI SD card on your computer.

2. Back up the files listed in [Backup Before Installing](#backup-before-installing). This matters because enabling the pak overwrites emulator binaries.

3. Copy this zip to the SD card:

```text
dist/FMS MIDI Sync.pak.zip
```

4. Unzip it so the folder ends up here:

```text
/Volumes/NEXTUI/Tools/tg5040/FMS MIDI Sync.pak
```

On the device this path is:

```text
/mnt/SDCARD/Tools/tg5040/FMS MIDI Sync.pak
```

5. Eject the SD card cleanly and boot NextUI.

6. Open:

```text
Tools -> FMS MIDI Sync
```

7. Run the pak once to enable it. The pak backs up original files on first enable and installs patched files.

8. Launch `fms.gba`.

9. Open the in-game MinArch menu, then:

```text
Options -> FMS MIDI
```

10. Set:

- `Mode` to `MIDI -> GBA` or `GBA -> MIDI`
- `MIDI Device` to `Auto` or a specific raw MIDI device

11. In FMS, set sync mode:

- `SYNC GBA IN` when using `MIDI -> GBA`
- `SYNC GBA OUT` when using `GBA -> MIDI`

## Backup Before Installing

The pak backs up replaced files into its own state directory, but it is still smart to make a manual backup before testing.

Recommended folders/files to back up from the SD card:

```text
/Volumes/NEXTUI/.system/tg5040/bin/minarch.elf
/Volumes/NEXTUI/.system/tg5040/cores/gpsp_libretro.so
/Volumes/NEXTUI/Emus/tg5040/MGBA.pak/mgba_libretro.so
/Volumes/NEXTUI/Tools/tg5040
```

Or simply back up the full SD card `/.system` folder before installing.

## Uninstall / Restore

Run the same pak again from:

```text
Tools -> FMS MIDI Sync
```

If it is enabled, running it toggles it off and restores the backed up original files.

The pak stores state under:

```text
/mnt/SDCARD/.userdata/shared/fms-midi-sync
```

Pak launcher output is written to:

```text
/mnt/SDCARD/.userdata/tg5040/logs/fms-midi-sync.txt
```

Runtime bridge logging is compiled out in release builds.

## Build From Source

This repo is standalone, but patched runtime binaries still require a matching NextUI source checkout.

Apply patches to a local NextUI checkout:

```sh
scripts/apply_to_nextui.sh /path/to/NextUI
```

Build patched components with the LoveRetro NextUI Docker toolchain, then package:

```sh
scripts/build_pak_app.sh tg5040
scripts/package_pak.sh /path/to/NextUI tg5040
```

The packaged artifact is:

```text
dist/FMS MIDI Sync.pak
dist/FMS MIDI Sync.pak.zip
```

## Repository Layout

```text
src/               pak app source for enable/disable/status
runtime/           MinArch-side MIDI bridge source
workspace/         source overlay copied into NextUI
prepatched/        already-modified NextUI source files for reference
patches/minarch/   MinArch integration patch
patches/gpsp/      gpSP serial bridge patch
patches/mgba/      mGBA serial bridge patch
scripts/           apply/build/package helpers
files.conf         files replaced by the pak
pak.json           NextUI pak metadata
launch.sh          pak launcher
```
