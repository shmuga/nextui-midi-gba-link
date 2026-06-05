#include "fileops.h"

#include <errno.h>
#include <libgen.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define FMS_DIR_MAX 1024
#define FMS_PATH_MAX 2048

static int mkdir_p_for_file(const char* path) {
    char tmp[FMS_PATH_MAX];
    snprintf(tmp, sizeof(tmp), "%s", path);

    char* slash = strrchr(tmp, '/');
    if (!slash) return 0;
    *slash = '\0';

    for (char* p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(tmp, 0755) != 0 && errno != EEXIST) return -1;
            *p = '/';
        }
    }

    if (mkdir(tmp, 0755) != 0 && errno != EEXIST) return -1;
    return 0;
}

static int copy_file(const char* src, const char* dst) {
    printf("copy %s -> %s\n", src, dst);
    FILE* in = fopen(src, "rb");
    if (!in) {
        fprintf(stderr, "missing source: %s\n", src);
        return -1;
    }

    if (mkdir_p_for_file(dst) != 0) {
        fprintf(stderr, "failed to create destination dir: %s\n", dst);
        fclose(in);
        return -1;
    }

    FILE* out = fopen(dst, "wb");
    if (!out) {
        fprintf(stderr, "failed to open destination: %s\n", dst);
        fclose(in);
        return -1;
    }

    char buf[16384];
    size_t got;
    int ok = 0;
    while ((got = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, got, out) != got) {
            ok = -1;
            break;
        }
    }
    if (ferror(in)) ok = -1;

    fclose(in);
    if (fclose(out) != 0) ok = -1;

    if (ok != 0) {
        fprintf(stderr, "failed to copy %s -> %s\n", src, dst);
        return -1;
    }

    chmod(dst, 0755);
    return 0;
}

static const char* base_name(const char* path) {
    const char* slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

static void expand_target_path(char* dst, size_t dst_size, const char* platform, const char* rel) {
    if (rel[0] != '/') {
        snprintf(dst, dst_size, "/mnt/SDCARD/.system/%s/%s", platform, rel);
        return;
    }

    size_t out = 0;
    for (const char* in = rel; *in && out + 1 < dst_size; in++) {
        if (in[0] == '%' && in[1] == 'p') {
            for (const char* p = platform; *p && out + 1 < dst_size; p++) {
                dst[out++] = *p;
            }
            in++;
        } else {
            dst[out++] = *in;
        }
    }
    dst[out] = '\0';
}

static void backup_name_from_path(char* dst, size_t dst_size, const char* path) {
    size_t out = 0;
    const char* in = path;
    while (*in == '/') in++;

    for (; *in && out + 1 < dst_size; in++) {
        char c = *in;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '.' || c == '-') {
            dst[out++] = c;
        } else {
            dst[out++] = '_';
        }
    }
    dst[out] = '\0';
}

static int backup_file_set(const char* pak_dir, const char* platform) {
    char conf_path[FMS_DIR_MAX];
    snprintf(conf_path, sizeof(conf_path), "%s/files.conf", pak_dir);

    FILE* conf = fopen(conf_path, "r");
    if (!conf) {
        fprintf(stderr, "missing files.conf: %s\n", conf_path);
        return -1;
    }

    char backup_dir[FMS_DIR_MAX];
    snprintf(backup_dir, sizeof(backup_dir), "%s/state/%s/original", pak_dir, platform);

    char line[256];
    int copied = 0;
    int failed = 0;

    while (fgets(line, sizeof(line), conf)) {
        char* nl = strchr(line, '\n');
        if (nl) *nl = '\0';
        if (line[0] == '\0' || line[0] == '#') continue;

        int optional = 0;
        char* rel = line;
        if (rel[0] == '?') {
            optional = 1;
            rel++;
        }
        if (rel[0] == '\0') continue;

        char src[FMS_PATH_MAX];
        char backup_name[FMS_PATH_MAX];
        char dst[FMS_PATH_MAX];
        expand_target_path(src, sizeof(src), platform, rel);
        backup_name_from_path(backup_name, sizeof(backup_name), src);
        snprintf(dst, sizeof(dst), "%s/%s", backup_dir, backup_name);

        if (optional && access(src, F_OK) != 0) {
            printf("optional target missing, skip backup: %s\n", src);
            continue;
        }

        if (access(dst, F_OK) == 0) {
            printf("backup exists: %s\n", dst);
            copied++;
            continue;
        }

        if (copy_file(src, dst) != 0) failed = 1;
        else copied++;
    }

    fclose(conf);

    if (failed || copied == 0) return -1;
    return 0;
}

static int apply_file_set(const char* pak_dir, const char* platform, const char* src_dir) {
    char conf_path[FMS_DIR_MAX];
    snprintf(conf_path, sizeof(conf_path), "%s/files.conf", pak_dir);

    FILE* conf = fopen(conf_path, "r");
    if (!conf) {
        fprintf(stderr, "missing files.conf: %s\n", conf_path);
        return -1;
    }

    char line[256];
    int copied = 0;
    int failed = 0;

    while (fgets(line, sizeof(line), conf)) {
        char* nl = strchr(line, '\n');
        if (nl) *nl = '\0';
        if (line[0] == '\0' || line[0] == '#') continue;

        int optional = 0;
        char* rel = line;
        if (rel[0] == '?') {
            optional = 1;
            rel++;
        }
        if (rel[0] == '\0') continue;

        char dst[FMS_PATH_MAX];
        char src[FMS_PATH_MAX];
        char backup_name[FMS_PATH_MAX];
        expand_target_path(dst, sizeof(dst), platform, rel);
        backup_name_from_path(backup_name, sizeof(backup_name), dst);
        snprintf(src, sizeof(src), "%s/%s", src_dir, backup_name);
        if (access(src, F_OK) != 0) {
            snprintf(src, sizeof(src), "%s/%s", src_dir, base_name(rel));
        }

        if (optional && (access(src, F_OK) != 0 || access(dst, F_OK) != 0)) {
            printf("optional target unavailable, skip apply: %s\n", rel);
            continue;
        }

        if (copy_file(src, dst) != 0) failed = 1;
        else copied++;
    }

    fclose(conf);

    if (failed || copied == 0) return -1;
    return 0;
}

int fileops_install_patched(const char* pak_dir, const char* platform) {
    char patched_dir[FMS_DIR_MAX];
    snprintf(patched_dir, sizeof(patched_dir), "%s/bin/%s-%s/patched",
             pak_dir, FMS_NEXTUI_VERSION_ID, platform);

    printf("install platform=%s version=%s\n", platform, FMS_NEXTUI_VERSION_ID);
    if (backup_file_set(pak_dir, platform) != 0) {
        return -1;
    }

    return apply_file_set(pak_dir, platform, patched_dir);
}

int fileops_restore_original(const char* pak_dir, const char* platform) {
    char backup_dir[FMS_DIR_MAX];
    snprintf(backup_dir, sizeof(backup_dir), "%s/state/%s/original", pak_dir, platform);
    printf("restore platform=%s from=%s\n", platform, backup_dir);
    return apply_file_set(pak_dir, platform, backup_dir);
}
