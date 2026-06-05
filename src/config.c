#include "config.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void config_defaults(FmsMidiConfig* cfg) {
    memset(cfg, 0, sizeof(*cfg));
    cfg->enabled = 0;
    cfg->mode = 0;
    cfg->midi_device_index = -1;
    cfg->clock_divider = 1;
    cfg->clock_multiplier = 1;
}

static int ensure_state_dir(void) {
    if (mkdir(STATE_DIR, 0755) == 0 || errno == EEXIST) {
        return 0;
    }
    return -1;
}

int config_load(FmsMidiConfig* cfg) {
    config_defaults(cfg);

    FILE* fp = fopen(CONFIG_FILE, "r");
    if (!fp) {
        cfg->enabled = access(ENABLED_FILE, F_OK) == 0;
        return 0;
    }

    char key[64];
    int value;
    while (fscanf(fp, "%63[^=]=%d\n", key, &value) == 2) {
        if (strcmp(key, "enabled") == 0) cfg->enabled = value ? 1 : 0;
        else if (strcmp(key, "mode") == 0) cfg->mode = value ? 1 : 0;
        else if (strcmp(key, "midi_device_index") == 0) cfg->midi_device_index = value;
        else if (strcmp(key, "clock_divider") == 0) cfg->clock_divider = value > 0 ? value : 1;
        else if (strcmp(key, "clock_multiplier") == 0) cfg->clock_multiplier = value > 0 ? value : 1;
    }

    fclose(fp);
    return 0;
}

int config_save(const FmsMidiConfig* cfg) {
    if (ensure_state_dir() != 0) {
        return -1;
    }

    FILE* fp = fopen(CONFIG_FILE, "w");
    if (!fp) {
        return -1;
    }

    fprintf(fp, "enabled=%d\n", cfg->enabled ? 1 : 0);
    fprintf(fp, "mode=%d\n", cfg->mode ? 1 : 0);
    fprintf(fp, "midi_device_index=%d\n", cfg->midi_device_index);
    fprintf(fp, "clock_divider=%d\n", cfg->clock_divider > 0 ? cfg->clock_divider : 1);
    fprintf(fp, "clock_multiplier=%d\n", cfg->clock_multiplier > 0 ? cfg->clock_multiplier : 1);
    fclose(fp);

    if (cfg->enabled) {
        FILE* enabled = fopen(ENABLED_FILE, "w");
        if (enabled) fclose(enabled);
    } else {
        unlink(ENABLED_FILE);
    }

    return 0;
}

int config_set_enabled(int enabled) {
    FmsMidiConfig cfg;
    config_load(&cfg);
    cfg.enabled = enabled ? 1 : 0;
    return config_save(&cfg);
}
