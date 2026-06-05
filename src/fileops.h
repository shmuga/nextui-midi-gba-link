#ifndef FMS_MIDI_SYNC_FILEOPS_H
#define FMS_MIDI_SYNC_FILEOPS_H

#define FMS_NEXTUI_VERSION_ID "NextUI-20260407-0-2fc849a"

int fileops_install_patched(const char* pak_dir, const char* platform);
int fileops_restore_original(const char* pak_dir, const char* platform);

#endif
