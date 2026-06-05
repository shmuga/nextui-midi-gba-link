#include "config.h"
#include "fileops.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void print_status(const FmsMidiConfig* cfg) {
    printf("%s %s\n", APP_NAME, APP_VERSION);
    printf("enabled=%d\n", cfg->enabled);
    printf("mode=%s\n", cfg->mode ? "gba_to_midi" : "midi_to_gba");
    printf("midi_device_index=%d\n", cfg->midi_device_index);
    printf("clock_divider=%d\n", cfg->clock_divider);
    printf("clock_multiplier=%d\n", cfg->clock_multiplier);
    printf("target_nextui=%s\n", FMS_NEXTUI_VERSION_ID);
    printf("\n");
    printf("Runtime target: FMS SYNC GBA IN for MIDI -> GBA, GBA OUT for GBA -> MIDI\n");
}

static void print_usage(const char* argv0) {
    printf("usage: %s [toggle|status|enable|disable]\n", argv0);
}

int main(int argc, char** argv) {
    const char* command = argc > 1 ? argv[1] : "toggle";
    const char* platform = getenv("PLATFORM");
    if (!platform || !platform[0]) platform = "tg5040";

    char pak_dir[512];
    if (!getcwd(pak_dir, sizeof(pak_dir))) {
        fprintf(stderr, "failed to get pak directory\n");
        return 1;
    }

    FmsMidiConfig cfg;
    config_load(&cfg);

    if (strcmp(command, "enable") == 0) {
        if (fileops_install_patched(pak_dir, platform) != 0) return 1;
        cfg.enabled = 1;
        if (config_save(&cfg) != 0) return 1;
        printf("FMS MIDI Sync enabled\n");
    } else if (strcmp(command, "disable") == 0) {
        if (fileops_restore_original(pak_dir, platform) != 0) return 1;
        cfg.enabled = 0;
        if (config_save(&cfg) != 0) return 1;
        printf("FMS MIDI Sync disabled\n");
    } else if (strcmp(command, "toggle") == 0) {
        if (cfg.enabled) {
            if (fileops_restore_original(pak_dir, platform) != 0) return 1;
            cfg.enabled = 0;
        } else {
            if (fileops_install_patched(pak_dir, platform) != 0) return 1;
            cfg.enabled = 1;
        }
        if (config_save(&cfg) != 0) return 1;
        printf("FMS MIDI Sync %s\n", cfg.enabled ? "enabled" : "disabled");
    } else if (strcmp(command, "status") == 0) {
        print_status(&cfg);
    } else {
        print_usage(argv[0]);
        return 2;
    }

    return 0;
}
