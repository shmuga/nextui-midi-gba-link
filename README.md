# NextUI FMS MIDI Sync

Standalone NextUI PAK project for syncing `fms.gba` from USB MIDI clock.

Target baseline:

```text
NextUI-20260407-0 2fc849a
```

## Goal

```text
USB MIDI realtime messages -> gpSP normal GBA serial -> fms.gba SYNC GBA IN
```

FMS link protocol:

| MIDI | FMS GBA serial byte |
| --- | --- |
| Start `0xFA` | `0x02` |
| Clock `0xF8` | `0x01` |
| Stop `0xFC` | `0x03` |
| Continue `0xFB` | `0x02` initially, subject to testing |

FMS GBA sync mode expects 24 PPQN. MIDI realtime clock is also 24 PPQN, so the
bridge sends MIDI clock ticks 1:1 as `0x01`.

FMS must be set to:

```text
SYNC GBA IN
```

## Repository Layout

```text
src/               PAK app source for enable/disable/status UI
runtime/           MinArch-side MIDI bridge source
workspace/         pre-patched-source overlay copied into NextUI
prepatched/        already-modified NextUI source files for reference/replacement
patches/gpsp/      gpSP normal serial injection patch
patches/minarch/   MinArch integration patch
scripts/           helper scripts for applying patches/building
files.conf         system files the PAK replaces
pak.json           NextUI PAK metadata
launch.sh          PAK launcher
```

## Build Model

This repo is standalone, but building patched runtime binaries still requires a full NextUI source checkout at the matching baseline.
NextUI builds these ARM binaries through LoveRetro Docker toolchain images.

High-level flow:

```sh
git clone <NextUI source>
cd NextUI

# Apply this repo's workspace overlay and patches.
../nextui-fms-midi-sync/scripts/apply_to_nextui.sh "$PWD"

make build-core PLATFORM=tg5040 CORE=gpsp
make build-core PLATFORM=tg5050 CORE=gpsp
make all
```

The resulting release PAK should include patched:

```text
bin/minarch.elf
cores/gpsp_libretro.so
```

On first enable, the Pak backs up the current installed system files into its
`state/<platform>/original/` directory. Disable restores from that backup.
The release folder therefore only needs patched files:

```text
bin/NextUI-20260407-0-2fc849a-<platform>/patched/minarch.elf
bin/NextUI-20260407-0-2fc849a-<platform>/patched/gpsp_libretro.so
```

After building the app and patched NextUI binaries, stage a Pak folder with:

```sh
scripts/package_pak.sh /path/to/NextUI tg5040
scripts/package_pak.sh /path/to/NextUI tg5050
```

The PAK install model should match `nextui-netplay`: the end user copies a
`.pak` folder to the SD card, but that folder must contain prebuilt patched
runtime binaries. A PAK alone cannot change gpSP serial behavior unless it
ships those replacement binaries.

## Current Status

The code in this repo provides:

- a PAK app scaffold with enable/disable/status state handling
- ALSA raw MIDI realtime parser
- MinArch runtime bridge module
- concrete patches for MinArch and gpSP against `NextUI-20260407-0 2fc849a`
- a `workspace/` source overlay containing the new bridge source and common gpSP patch
- a `prepatched/` tree containing already-modified MinArch source files

The patches have been validated with `git apply --reverse --check` against a
patched local NextUI checkout at `2fc849a`.
