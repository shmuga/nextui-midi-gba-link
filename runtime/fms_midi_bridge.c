#include "fms_midi_bridge.h"

#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define FMS_CONFIG_ENABLED_FILE "/mnt/SDCARD/.userdata/shared/fms-midi-sync/enabled"
#define FMS_CONFIG_FILE "/mnt/SDCARD/.userdata/shared/fms-midi-sync/config"
#define FMS_BRIDGE_LOG_FILE "/mnt/SDCARD/.userdata/shared/fms-midi-sync/bridge.log"
#define FMS_MIDI_QUEUE_SIZE 1024
#define FMS_MIDI_MAX_DEVICES 16
#ifndef FMS_MIDI_DEBUG
#define FMS_MIDI_DEBUG 0
#endif

#define MIDI_CLOCK    0xf8
#define MIDI_START    0xfa
#define MIDI_CONTINUE 0xfb
#define MIDI_STOP     0xfc

#define FMS_SYNC_CLOCK 0x01
#define FMS_SYNC_START 0x02
#define FMS_SYNC_STOP  0x03

#define FMS_MODE_MIDI_TO_GBA 0
#define FMS_MODE_GBA_TO_MIDI 1

static struct {
    pthread_t thread;
    pthread_mutex_t mutex;
    volatile int running;
    volatile int enabled;
    int mode;
    int midi_connected;
    int midi_device_index;
    int midi_device_count;
    int midi_fd;
    char midi_path[128];
    uint64_t raw_byte_count;
    uint8_t queue[FMS_MIDI_QUEUE_SIZE];
    unsigned read_idx;
    unsigned write_idx;
    int (*serial_push_fn)(uint8_t value);
    uint64_t midi_clock_count;
    uint64_t midi_start_count;
    uint64_t midi_stop_count;
    uint64_t queued_count;
    uint64_t coalesced_count;
    uint64_t dropped_count;
    uint64_t sent_count;
    uint64_t blocked_count;
    uint64_t frame_count;
} bridge = {
    .mutex = PTHREAD_MUTEX_INITIALIZER,
    .midi_device_index = -1,
    .midi_fd = -1,
};

#if FMS_MIDI_DEBUG
static void bridge_log_impl(const char* fmt, ...) {
    FILE* fp = fopen(FMS_BRIDGE_LOG_FILE, "a");
    if (!fp) return;

    time_t now = time(NULL);
    struct tm tm_now;
    localtime_r(&now, &tm_now);
    fprintf(fp, "%04d-%02d-%02d %02d:%02d:%02d ",
            tm_now.tm_year + 1900, tm_now.tm_mon + 1, tm_now.tm_mday,
            tm_now.tm_hour, tm_now.tm_min, tm_now.tm_sec);

    va_list ap;
    va_start(ap, fmt);
    vfprintf(fp, fmt, ap);
    va_end(ap);

    fputc('\n', fp);
    fclose(fp);
}
#define bridge_log(...) bridge_log_impl(__VA_ARGS__)
#else
#define bridge_log(...) do {} while (0)
#endif

static int file_exists(const char* path) {
    return access(path, F_OK) == 0;
}

static void refresh_enabled_from_file(void) {
    bridge.enabled = file_exists(FMS_CONFIG_ENABLED_FILE);
}

static void config_read_runtime(void) {
    FILE* fp = fopen(FMS_CONFIG_FILE, "r");
    int index = -1;
    int mode = FMS_MODE_MIDI_TO_GBA;
    if (!fp) {
        pthread_mutex_lock(&bridge.mutex);
        bridge.midi_device_index = index;
        bridge.mode = mode;
        pthread_mutex_unlock(&bridge.mutex);
        return;
    }

    char key[64];
    int value;
    while (fscanf(fp, "%63[^=]=%d\n", key, &value) == 2) {
        if (strcmp(key, "midi_device_index") == 0) {
            index = value;
        } else if (strcmp(key, "mode") == 0) {
            mode = value ? FMS_MODE_GBA_TO_MIDI : FMS_MODE_MIDI_TO_GBA;
        }
    }
    fclose(fp);

    pthread_mutex_lock(&bridge.mutex);
    bridge.midi_device_index = index;
    bridge.mode = mode;
    pthread_mutex_unlock(&bridge.mutex);
}

static void config_write_runtime(void) {
    pthread_mutex_lock(&bridge.mutex);
    int index = bridge.midi_device_index;
    int mode = bridge.mode;
    pthread_mutex_unlock(&bridge.mutex);

    FILE* fp = fopen(FMS_CONFIG_FILE, "w");
    if (!fp) return;
    fprintf(fp, "enabled=%d\n", file_exists(FMS_CONFIG_ENABLED_FILE) ? 1 : 0);
    fprintf(fp, "mode=%d\n", mode ? 1 : 0);
    fprintf(fp, "midi_device_index=%d\n", index);
    fprintf(fp, "clock_divider=1\n");
    fprintf(fp, "clock_multiplier=1\n");
    fclose(fp);
}

static int queue_is_full(void) {
    return ((bridge.write_idx + 1) % FMS_MIDI_QUEUE_SIZE) == bridge.read_idx;
}

static int queue_is_empty(void) {
    return bridge.read_idx == bridge.write_idx;
}

static unsigned queue_len_locked(void) {
    if (bridge.write_idx >= bridge.read_idx) {
        return bridge.write_idx - bridge.read_idx;
    }
    return FMS_MIDI_QUEUE_SIZE - bridge.read_idx + bridge.write_idx;
}

static unsigned queue_len(void) {
    unsigned len;
    pthread_mutex_lock(&bridge.mutex);
    len = queue_len_locked();
    pthread_mutex_unlock(&bridge.mutex);
    return len;
}

static void set_midi_connected(const char* path) {
    pthread_mutex_lock(&bridge.mutex);
    bridge.midi_connected = path && path[0];
    if (bridge.midi_connected) {
        snprintf(bridge.midi_path, sizeof(bridge.midi_path), "%s", path);
    } else {
        bridge.midi_path[0] = '\0';
    }
    pthread_mutex_unlock(&bridge.mutex);
}

static int queue_contains_locked(uint8_t value) {
    unsigned idx = bridge.read_idx;
    while (idx != bridge.write_idx) {
        if (bridge.queue[idx] == value) return 1;
        idx = (idx + 1) % FMS_MIDI_QUEUE_SIZE;
    }
    return 0;
}

static void queue_clear_locked(void) {
    bridge.read_idx = bridge.write_idx = 0;
}

static void queue_push_clock(void) {
    pthread_mutex_lock(&bridge.mutex);
    if (queue_contains_locked(FMS_SYNC_CLOCK)) {
        bridge.coalesced_count++;
    } else if (!queue_is_full()) {
        bridge.queue[bridge.write_idx] = FMS_SYNC_CLOCK;
        bridge.write_idx = (bridge.write_idx + 1) % FMS_MIDI_QUEUE_SIZE;
        bridge.queued_count++;
    } else {
        bridge.dropped_count++;
    }
    pthread_mutex_unlock(&bridge.mutex);
}

static void queue_push_transport(uint8_t value) {
    pthread_mutex_lock(&bridge.mutex);
    queue_clear_locked();
    bridge.queue[bridge.write_idx] = value;
    bridge.write_idx = (bridge.write_idx + 1) % FMS_MIDI_QUEUE_SIZE;
    bridge.queued_count++;
    pthread_mutex_unlock(&bridge.mutex);
}

static int queue_peek(uint8_t* value) {
    int ok = 0;
    pthread_mutex_lock(&bridge.mutex);
    if (!queue_is_empty()) {
        *value = bridge.queue[bridge.read_idx];
        ok = 1;
    }
    pthread_mutex_unlock(&bridge.mutex);
    return ok;
}

static void queue_drop(void) {
    pthread_mutex_lock(&bridge.mutex);
    if (!queue_is_empty()) {
        bridge.read_idx = (bridge.read_idx + 1) % FMS_MIDI_QUEUE_SIZE;
    }
    pthread_mutex_unlock(&bridge.mutex);
}

static int try_push_serial(uint8_t value) {
    int (*push_fn)(uint8_t value);
    pthread_mutex_lock(&bridge.mutex);
    push_fn = bridge.serial_push_fn;
    pthread_mutex_unlock(&bridge.mutex);

    if (!push_fn) return 0;
    return push_fn(value) > 0;
}

static int add_device(char names[][128], int count, int max_names, const char* path) {
    if (!path || !path[0] || count >= max_names) return count;
    for (int i = 0; i < count; i++) {
        if (strcmp(names[i], path) == 0) return count;
    }
    snprintf(names[count], 128, "%s", path);
    return count + 1;
}

int FmsMidiBridge_listDevices(char names[][128], int max_names) {
    int count = 0;
    if (!names || max_names <= 0) return 0;

    glob_t matches;
    memset(&matches, 0, sizeof(matches));
    if (glob("/dev/snd/midiC*D*", 0, NULL, &matches) == 0) {
        for (size_t i = 0; i < matches.gl_pathc; i++) {
            count = add_device(names, count, max_names, matches.gl_pathv[i]);
        }
    }
    globfree(&matches);

    count = add_device(names, count, max_names, "/dev/midi1");
    count = add_device(names, count, max_names, "/dev/midi");

    return count;
}

static int open_selected_raw_midi(void) {
    static time_t last_scan_log;
    char devices[FMS_MIDI_MAX_DEVICES][128];
    int count = FmsMidiBridge_listDevices(devices, FMS_MIDI_MAX_DEVICES);

    pthread_mutex_lock(&bridge.mutex);
    bridge.midi_device_count = count;
    int selected = bridge.midi_device_index;
    int mode = bridge.mode;
    pthread_mutex_unlock(&bridge.mutex);

    if (selected >= count) selected = -1;
    int flags = (mode == FMS_MODE_GBA_TO_MIDI) ? O_RDWR : O_RDONLY;

    if (selected >= 0) {
        int fd = open(devices[selected], flags | O_NONBLOCK);
        if (fd >= 0) {
            set_midi_connected(devices[selected]);
            bridge_log("midi_open index=%d path=%s", selected, devices[selected]);
            return fd;
        }
        bridge_log("midi_open_failed index=%d path=%s errno=%d", selected, devices[selected], errno);
    } else {
        for (int i = 0; i < count; i++) {
            int fd = open(devices[i], flags | O_NONBLOCK);
            if (fd >= 0) {
                set_midi_connected(devices[i]);
                bridge_log("midi_open index=%d path=%s", i, devices[i]);
                return fd;
            }
        }
    }
    time_t now = time(NULL);
    if (now - last_scan_log >= 10) {
        bridge_log("midi_scan no readable raw midi device");
        last_scan_log = now;
    }
    return -1;
}

static void handle_midi_byte(uint8_t value) {
    bridge.raw_byte_count++;

    switch (value) {
    case MIDI_START:
    case MIDI_CONTINUE:
        bridge.midi_start_count++;
        pthread_mutex_lock(&bridge.mutex);
        queue_clear_locked();
        pthread_mutex_unlock(&bridge.mutex);
        if (try_push_serial(FMS_SYNC_START)) {
            bridge.sent_count++;
            bridge_log("midi_%s -> fms_start direct",
                       value == MIDI_START ? "start" : "continue");
        } else {
            queue_push_transport(FMS_SYNC_START);
            bridge_log("midi_%s -> fms_start queue=%u",
                       value == MIDI_START ? "start" : "continue", queue_len());
        }
        break;
    case MIDI_CLOCK:
        bridge.midi_clock_count++;
        if (try_push_serial(FMS_SYNC_CLOCK)) {
            bridge.sent_count++;
        } else {
            queue_push_clock();
        }
        break;
    case MIDI_STOP:
        bridge.midi_stop_count++;
        pthread_mutex_lock(&bridge.mutex);
        queue_clear_locked();
        pthread_mutex_unlock(&bridge.mutex);
        if (try_push_serial(FMS_SYNC_STOP)) {
            bridge.sent_count++;
            bridge_log("midi_stop -> fms_stop direct");
        } else {
            queue_push_transport(FMS_SYNC_STOP);
            bridge_log("midi_stop -> fms_stop queue=%u", queue_len());
        }
        break;
    default:
        break;
    }
}

static void send_midi_realtime(uint8_t value) {
    pthread_mutex_lock(&bridge.mutex);
    if (bridge.midi_fd < 0) {
        bridge.blocked_count++;
        pthread_mutex_unlock(&bridge.mutex);
        return;
    }
    if (write(bridge.midi_fd, &value, 1) == 1) {
        bridge.sent_count++;
    } else {
        bridge.blocked_count++;
    }
    pthread_mutex_unlock(&bridge.mutex);
}

static void* midi_thread_main(void* arg) {
    (void)arg;
    unsigned enabled_poll = 0;

    while (bridge.running) {
        if (enabled_poll == 0) {
            refresh_enabled_from_file();
        }
        enabled_poll = (enabled_poll + 1) % 8;

        if (!bridge.enabled) {
            if (bridge.midi_fd >= 0) {
                bridge_log("disabled: closing midi fd");
                close(bridge.midi_fd);
                bridge.midi_fd = -1;
                set_midi_connected(NULL);
            }
            usleep(250000);
            enabled_poll = 0;
            continue;
        }

        if (bridge.midi_fd < 0) {
            bridge.midi_fd = open_selected_raw_midi();
            if (bridge.midi_fd < 0) {
                usleep(500000);
                continue;
            }
        }

        pthread_mutex_lock(&bridge.mutex);
        int mode = bridge.mode;
        pthread_mutex_unlock(&bridge.mutex);

        if (mode == FMS_MODE_GBA_TO_MIDI) {
            usleep(10000);
            continue;
        }

        struct pollfd pfd = {
            .fd = bridge.midi_fd,
            .events = POLLIN,
        };

        int pr = poll(&pfd, 1, 50);
        if (pr < 0) {
            if (errno != EINTR) {
                bridge_log("midi_poll_error errno=%d", errno);
                close(bridge.midi_fd);
                bridge.midi_fd = -1;
                set_midi_connected(NULL);
            }
            continue;
        }
        if (pr == 0 || !(pfd.revents & POLLIN)) {
            if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) {
                bridge_log("midi_poll_disconnect revents=0x%x", pfd.revents);
                close(bridge.midi_fd);
                bridge.midi_fd = -1;
                set_midi_connected(NULL);
            }
            continue;
        }

        uint8_t buf[64];
        ssize_t got = read(bridge.midi_fd, buf, sizeof(buf));
        if (got <= 0) {
            if (got < 0 && errno != EAGAIN && errno != EINTR) {
                bridge_log("midi_read_error errno=%d", errno);
                close(bridge.midi_fd);
                bridge.midi_fd = -1;
                set_midi_connected(NULL);
            }
            continue;
        }

        for (ssize_t i = 0; i < got; i++) {
            handle_midi_byte(buf[i]);
        }
    }

    return NULL;
}

void FmsMidiBridge_init(void) {
    static int initialized;
    if (initialized) return;
    initialized = 1;

    bridge.running = 1;
    refresh_enabled_from_file();
    config_read_runtime();
    bridge_log("init enabled=%d midi_device_index=%d", bridge.enabled, bridge.midi_device_index);
    pthread_create(&bridge.thread, NULL, midi_thread_main, NULL);
}

void FmsMidiBridge_quit(void) {
    if (!bridge.running) return;
    bridge_log("quit clocks=%llu starts=%llu stops=%llu queued=%llu coalesced=%llu sent=%llu dropped=%llu blocked=%llu queue=%u",
               (unsigned long long)bridge.midi_clock_count,
               (unsigned long long)bridge.midi_start_count,
               (unsigned long long)bridge.midi_stop_count,
               (unsigned long long)bridge.queued_count,
               (unsigned long long)bridge.coalesced_count,
               (unsigned long long)bridge.sent_count,
               (unsigned long long)bridge.dropped_count,
               (unsigned long long)bridge.blocked_count,
               queue_len());
    bridge.running = 0;
    pthread_join(bridge.thread, NULL);
    if (bridge.midi_fd >= 0) {
        close(bridge.midi_fd);
        bridge.midi_fd = -1;
        set_midi_connected(NULL);
    }
}

void FmsMidiBridge_update(void) {
    uint8_t value;
    int sent = 0;

    bridge.frame_count++;
    if (!bridge.enabled) return;
    if (!bridge.serial_push_fn) return;
    if (bridge.mode != FMS_MODE_MIDI_TO_GBA) return;

    while (sent < 64 && queue_peek(&value)) {
        int push_result = bridge.serial_push_fn(value);
        if (push_result <= 0) {
            bridge.blocked_count++;
            if (bridge.blocked_count <= 64 || (bridge.blocked_count % 256) == 0) {
                bridge_log("serial_block value=%02x result=%d blocked=%llu queue=%u",
                           value, push_result, (unsigned long long)bridge.blocked_count, queue_len());
            }
            break;
        }
        queue_drop();
        bridge.sent_count++;
        sent++;
    }

    if ((bridge.frame_count % 3600) == 0) {
        bridge_log("stats clocks=%llu starts=%llu stops=%llu queued=%llu coalesced=%llu sent=%llu dropped=%llu blocked=%llu queue=%u",
                   (unsigned long long)bridge.midi_clock_count,
                   (unsigned long long)bridge.midi_start_count,
                   (unsigned long long)bridge.midi_stop_count,
                   (unsigned long long)bridge.queued_count,
                   (unsigned long long)bridge.coalesced_count,
                   (unsigned long long)bridge.sent_count,
                   (unsigned long long)bridge.dropped_count,
                   (unsigned long long)bridge.blocked_count,
                   queue_len());
    }
}

int FmsMidiBridge_isEnabled(void) {
    return bridge.enabled;
}

void FmsMidiBridge_getStatus(FmsMidiBridgeStatus* status) {
    if (!status) return;
    pthread_mutex_lock(&bridge.mutex);
    memset(status, 0, sizeof(*status));
    status->enabled = bridge.enabled;
    status->mode = bridge.mode;
    status->midi_connected = bridge.midi_connected;
    status->serial_hook = bridge.serial_push_fn != NULL;
    status->midi_device_index = bridge.midi_device_index;
    status->midi_device_count = bridge.midi_device_count;
    snprintf(status->midi_path, sizeof(status->midi_path), "%s", bridge.midi_path);
    status->midi_clock_count = bridge.midi_clock_count;
    status->midi_start_count = bridge.midi_start_count;
    status->midi_stop_count = bridge.midi_stop_count;
    status->queued_count = bridge.queued_count;
    status->coalesced_count = bridge.coalesced_count;
    status->sent_count = bridge.sent_count;
    status->dropped_count = bridge.dropped_count;
    status->blocked_count = bridge.blocked_count;
    status->queue_len = queue_len_locked();
    pthread_mutex_unlock(&bridge.mutex);
}

void FmsMidiBridge_setDeviceIndex(int index) {
    pthread_mutex_lock(&bridge.mutex);
    if (index < -1) index = -1;
    if (bridge.midi_device_index == index) {
        pthread_mutex_unlock(&bridge.mutex);
        return;
    }
    bridge.midi_device_index = index;
    if (bridge.midi_fd >= 0) {
        close(bridge.midi_fd);
        bridge.midi_fd = -1;
        bridge.midi_connected = 0;
        bridge.midi_path[0] = '\0';
    }
    pthread_mutex_unlock(&bridge.mutex);

    config_write_runtime();
    bridge_log("midi_select index=%d", index);
}

void FmsMidiBridge_setMode(int mode) {
    pthread_mutex_lock(&bridge.mutex);
    mode = mode ? FMS_MODE_GBA_TO_MIDI : FMS_MODE_MIDI_TO_GBA;
    if (bridge.mode == mode) {
        pthread_mutex_unlock(&bridge.mutex);
        return;
    }
    bridge.mode = mode;
    queue_clear_locked();
    if (bridge.midi_fd >= 0) {
        close(bridge.midi_fd);
        bridge.midi_fd = -1;
        bridge.midi_connected = 0;
        bridge.midi_path[0] = '\0';
    }
    pthread_mutex_unlock(&bridge.mutex);

    config_write_runtime();
    bridge_log("mode_select mode=%d", mode);
}

void FmsMidiBridge_setSerialPushFn(int (*push_fn)(uint8_t value)) {
    pthread_mutex_lock(&bridge.mutex);
    bridge.serial_push_fn = push_fn;
    pthread_mutex_unlock(&bridge.mutex);
    bridge_log("serial_hook %s", push_fn ? "available" : "missing");
}

void FmsMidiBridge_handleSerialOut(uint8_t value) {
    pthread_mutex_lock(&bridge.mutex);
    int enabled = bridge.enabled;
    int mode = bridge.mode;
    pthread_mutex_unlock(&bridge.mutex);

    if (!enabled || mode != FMS_MODE_GBA_TO_MIDI) return;

    switch (value) {
    case FMS_SYNC_CLOCK:
        bridge.midi_clock_count++;
        send_midi_realtime(MIDI_CLOCK);
        break;
    case FMS_SYNC_START:
        bridge.midi_start_count++;
        send_midi_realtime(MIDI_START);
        break;
    case FMS_SYNC_STOP:
        bridge.midi_stop_count++;
        send_midi_realtime(MIDI_STOP);
        break;
    default:
        break;
    }
}
