#ifndef FMS_MIDI_SYNC_CONFIG_H
#define FMS_MIDI_SYNC_CONFIG_H

#define APP_NAME "FMS MIDI Sync"
#define APP_VERSION "0.1.0"

#define STATE_DIR "/mnt/SDCARD/.userdata/shared/fms-midi-sync"
#define CONFIG_FILE STATE_DIR "/config"
#define ENABLED_FILE STATE_DIR "/enabled"

typedef struct {
    int enabled;
    int mode;
    int midi_device_index;
    int clock_divider;
    int clock_multiplier;
} FmsMidiConfig;

int config_load(FmsMidiConfig* cfg);
int config_save(const FmsMidiConfig* cfg);
int config_set_enabled(int enabled);

#endif
