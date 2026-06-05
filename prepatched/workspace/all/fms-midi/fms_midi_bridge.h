#ifndef FMS_MIDI_BRIDGE_H
#define FMS_MIDI_BRIDGE_H

#include <stdint.h>

typedef struct FmsMidiBridgeStatus {
    int enabled;
    int mode;
    int midi_connected;
    int serial_hook;
    int midi_device_index;
    int midi_device_count;
    char midi_path[128];
    uint64_t midi_clock_count;
    uint64_t midi_start_count;
    uint64_t midi_stop_count;
    uint64_t queued_count;
    uint64_t coalesced_count;
    uint64_t sent_count;
    uint64_t dropped_count;
    uint64_t blocked_count;
    unsigned queue_len;
} FmsMidiBridgeStatus;

void FmsMidiBridge_init(void);
void FmsMidiBridge_quit(void);
void FmsMidiBridge_update(void);
int FmsMidiBridge_isEnabled(void);
void FmsMidiBridge_getStatus(FmsMidiBridgeStatus* status);
int FmsMidiBridge_listDevices(char names[][128], int max_names);
void FmsMidiBridge_setDeviceIndex(int index);
void FmsMidiBridge_setMode(int mode);
void FmsMidiBridge_setSerialPushFn(int (*push_fn)(uint8_t value));
void FmsMidiBridge_handleSerialOut(uint8_t value);

#endif
