// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Raven's two modules, files on the card (components/modules), for the bridge (upstream sp/): in place of sp_clink.c, which has
// dlopen(). Both lie in PSRAM for the whole run, each in an area of its own, at the address that it was linked for.
// The game counts on a fresh image after each load: its variables get their start values, and its constructors run.
// At the unload its destructors run; they give memory back.
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "ef_port.h"
#include "esp_app_desc.h"
#include "esp_attr.h"
#include "esp_cache.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "module_head.h"
#include "tpk_crashlog.h"
#include "tpk_profiler.h"

static const char TAG[] = "modules";

extern void Com_Printf(const char* fmt, ...);
extern void Com_Error(int level, const char* fmt, ...);

typedef void (*sp_printf_t)(const char* fmt, ...);
sp_printf_t SP_ComPrintf(void) { return Com_Printf; }
void        SP_ComError(int level, const char* fmt, ...) {
    char    b[2048];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof(b), fmt, a);
    va_end(a);
    Com_Error(level, "%s", b);
}

// Code and variables of each, whole. link_module.py reads the addresses and the sizes from the app's ELF file.
EXT_RAM_BSS_ATTR __attribute__((aligned(128))) uint8_t ef_game_area[EF_GAME_AREA_KB * 1024];
EXT_RAM_BSS_ATTR __attribute__((aligned(128))) uint8_t ef_ui_area[EF_UI_AREA_KB * 1024];

typedef struct {
    const char* file;
    uint8_t*    area;
    size_t      room;
    char        path[80];
    bool        fresh, loaded;  // fresh: the variables are as in the file
} module_t;
static module_t modules[2] = {{.file = "efgame.plg", .area = ef_game_area, .room = sizeof(ef_game_area)},
                              {.file = "efui.plg", .area = ef_ui_area, .room = sizeof(ef_ui_area)}};
static char     error[160];

static const ef_module_head_t* head(const module_t* m) { return (const ef_module_head_t*)m->area; }

// From the file to where it is linked, from..to (addresses)
static bool read_part(const module_t* m, uint32_t from, uint32_t to) {
    const int fd = open(m->path, O_RDONLY);
    bool      ok = fd >= 0 && lseek(fd, from - (uint32_t)m->area, SEEK_SET) >= 0;
    while (ok && from < to) {
        const size_t  want = to - from < 256 * 1024 ? to - from : 256 * 1024;
        const ssize_t got  = read(fd, (void*)from, want);
        ok = got > 0;
        from += ok ? (uint32_t)got : 0;
        tpk_crashlog_progress();
    }
    if (fd >= 0) close(fd);
    return ok;
}

// The first file of this app's build: in the folder of the app repository, or beside the game's data. A file of another
// build would call into the wrong places of this app.
static bool find(module_t* m) {
    static const char* const dirs[] = {"/sd/apps/com.annejan.eliteforce", "/int/apps/com.annejan.eliteforce", EF_BASE};
    char                     sha[65];
    bool                     other = false;
    esp_app_get_elf_sha256(sha, sizeof(sha));  // the first characters of it (CONFIG_APP_RETRIEVE_LEN_ELF_SHA)
    for (size_t i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++) {
        ef_module_head_t h;
        snprintf(m->path, sizeof(m->path), "%s/%s", dirs[i], m->file);
        const int fd = open(m->path, O_RDONLY);
        if (fd < 0) continue;
        const bool whole = read(fd, &h, sizeof(h)) == sizeof(h) && h.magic == EF_MODULE_MAGIC && h.version == EF_MODULE_VERSION;
        close(fd);
        if (whole && strlen(sha) >= 8 && strncmp(h.app_elf_sha256, sha, strlen(sha)) == 0 && h.link_address == (uint32_t)m->area &&
            h.data <= h.file_end && h.file_end <= h.end && h.end - h.link_address <= m->room) {
            return true;
        }
        ESP_LOGW(TAG, "%s is not of this app (%s): %.16s", m->path, sha, whole ? h.app_elf_sha256 : "no module");
        other = true;
    }
    snprintf(error, sizeof(error), other ? "%s is of another version" : "%s is missing", m->file);
    return false;
}

// Before the engine starts, on a stack in internal RAM. NULL, or what is wrong.
const char* ef_modules_load(void) {
    for (int i = 0; i < 2; i++) {
        module_t*     m  = &modules[i];
        const int64_t t0 = esp_timer_get_time();
        if (!find(m)) return error;
        ef_module_head_t h = {0};
        bool             ok = read_part(m, (uint32_t)m->area, (uint32_t)m->area + sizeof(h));
        memcpy(&h, m->area, sizeof(h));
        ok = ok && read_part(m, h.link_address, h.file_end);
        // The code came in through the data cache: write it to PSRAM, and drop what the instruction cache holds of the range
        const size_t size = (h.file_end - h.link_address + 127) & ~(size_t)127;
        ok = ok && esp_cache_msync(m->area, size, ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_TYPE_DATA) == ESP_OK &&
             esp_cache_msync(m->area, size, ESP_CACHE_MSYNC_FLAG_DIR_M2C | ESP_CACHE_MSYNC_FLAG_TYPE_INST) == ESP_OK;
        if (!ok) {
            snprintf(error, sizeof(error), "%s could not be read", m->file);
            return error;
        }
        m->fresh = true;
        ESP_LOGI(TAG, "%s: %u bytes in %u ms, %u with its variables, room %u", m->path, (unsigned)(h.file_end - h.link_address),
                 (unsigned)((esp_timer_get_time() - t0) / 1000), (unsigned)(h.end - h.link_address), (unsigned)m->room);
    }
    // Addresses in the game module count as code in the record of a stall and in the profile; both take one range.
    tpk_crashlog_code_range(ef_game_area, (void*)head(&modules[0])->data);
    tpk_profiler_code_range(ef_game_area, (void*)head(&modules[0])->data);
    return NULL;
}

const char* SP_ModulePath(const char* soname) { return soname; }
void*       SP_ModuleLoad(const char* path, int global) {
    (void)global;
    module_t* m = strstr(path, "efui") != NULL ? &modules[1] : &modules[0];
    if (m->loaded) return m;
    const ef_module_head_t* h = head(m);
    if (!m->fresh && !read_part(m, h->data, h->file_end)) {
        snprintf(error, sizeof(error), "%s could not be read", m->file);
        return NULL;
    }
    memset((void*)h->file_end, 0, h->end - h->file_end);
    m->fresh  = false;
    m->loaded = true;
    for (const ef_module_run_t* c = h->ctors; c < h->ctors_end; c++) {
        if (*c != NULL) (*c)();
    }
    return m;
}
void* SP_ModuleSym(void* h, const char* name) {
    for (const ef_module_entry_t* e = h != NULL ? head(h)->entries : NULL; e != NULL && e->name != NULL; e++) {
        if (strcmp(e->name, name) == 0) return e->at;
    }
    return NULL;
}
void SP_ModuleUnload(void* h) {
    module_t* m = h;
    if (m == NULL || !m->loaded) return;
    head(m)->run_exits();
    m->loaded = false;
}
const char* SP_ModuleError(void) { return error; }

static TaskHandle_t engine_task;
void                ef_modules_task(void) { engine_task = xTaskGetCurrentTaskHandle(); }
int                 SP_IsMainThread(void) { return xTaskGetCurrentTaskHandle() == engine_task; }
