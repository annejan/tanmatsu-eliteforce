// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A test run with nobody at the keys, from /sd/eliteforce/autorun.txt (on the PC: EF_TOUR=<file>). The file:
//
//   map <name> <seconds> <watchdog, seconds>
//   <milliseconds> <command>
//
// and so on for the next map. The clock of the lines starts with the first picture of the mission. The watchdog starts
// with the load: when it ends, the app goes back to the launcher, whatever the engine does. A command is one of the
// engine's, or: "measure" (count the pictures from here), "stop" (count no more), "shot <name>" (a picture to the card),
// "reload <name>" (load the saved game, and say how long it takes), "await" (the same for a load that the next key begins in the
// menu), "player" (a line with the player's place, health and
// ammunition: the same before a save and after its load), "key <name>" (press it for one picture),
// "pad <names>" (a made-up gamepad has these down from now on, "A+LX=255"; "pad" alone lets go).
//
// "map - <seconds> <watchdog>" is the menu instead of a mission.
//
// The clock stands still while a cutscene is skipped (+button2 in one) and while a saved game loads. Pictures without
// the mission's world on them are not measured. A line with BAD tells of what makes a result worthless.
//
// The file is renamed before the run, and so a crash cannot start it again. The last line of a run is "AUTORUN done".
#include "client/client.h"

#include <stdlib.h>
#include "softgl.h"
#include "ef_port.h"

#ifdef ESP_PLATFORM
#include <sys/stat.h>
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tpk_display.h"
#include "tpk_sdlog.h"
#define FILE_NOW  EF_BASE "/autorun.txt"
#define FILE_DONE EF_BASE "/autorun-done.txt"
#define SHOTS     EF_BASE "/shots"
#define say       tpk_sdlog_printf
static uint32_t now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }
#else
#include <stdio.h>
#define say printf
void            ef_host_shot(const char* name);
void            ef_host_quit(void);
static uint32_t now_ms(void) { return Sys_Milliseconds(); }
#endif

#define MAX_LINES 300
#define MAX_TIMES 6000
static struct { int ms; char text[60]; } lines[MAX_LINES];  // ms -1: a new map
static int      num_lines, at;
static bool     on;
static char     map[32];
static int      seconds, watchdog;
static uint32_t load_from, first_picture, last_picture;
static bool     loading, measuring;
static uint16_t times[MAX_TIMES];  // of the pictures, in units of 0.1 ms
static int      num_times;
static uint32_t dropped_before, late_before, measured_ms;
static int64_t  last_us;
static size_t   low_psram, low_internal;
static volatile uint32_t deadline;  // 0: none

static uint32_t skip_from, reload_from;  // 0: not now
static int      loads;                   // ef_loads before the reload
static int      after_load;              // pictures of the mission since then
static bool     menu;                    // no mission
static int      views, blind, seen;      // of ef_world_views; pictures without and with the world while measuring
static uint64_t triangles;
static bool     bad;
static int      key_down;                // of "key"

int         SP_IsActive(void);
const char* SP_PlayerLine(void);
int         SP_IsLoading(void);
extern int ef_loads;        // qcommon/ef_card.c
extern int ef_world_views;  // the renderer counts them

bool ef_tour_on(void) { return on; }

void ef_tour_end(const char* why);

#ifdef ESP_PLATFORM
// On a stack in internal RAM and above the engine: it must also run when the engine never comes back.
static void watchdog_task(void* arg) {
    (void)arg;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(500));
        const uint32_t d = deadline;
        if (d != 0 && (int32_t)(now_ms() - d) > 0) {
            ef_tour_end("the watchdog ended it");
        }
    }
}
#endif

bool ef_tour_read(void) {
#ifdef ESP_PLATFORM
    FILE* f = fopen(FILE_NOW, "r");
#else
    FILE* f = getenv("EF_TOUR") ? fopen(getenv("EF_TOUR"), "r") : NULL;
#endif
    char line[120];
    if (f == NULL) return false;
    while (num_lines < MAX_LINES && fgets(line, sizeof line, f) != NULL) {
        int n = 0;
        line[strcspn(line, "\r\n")] = '\0';
        if (strncmp(line, "map ", 4) == 0) {
            lines[num_lines].ms = -1;
            Q_strncpyz(lines[num_lines++].text, line + 4, sizeof lines[0].text);
        } else if (sscanf(line, "%d %n", &lines[num_lines].ms, &n) == 1 && n > 0 && line[n] != '\0') {
            Q_strncpyz(lines[num_lines++].text, line + n, sizeof lines[0].text);
        }
    }
    fclose(f);
    on = num_lines > 0 && lines[0].ms == -1;
#ifdef ESP_PLATFORM
    remove(FILE_DONE);
    rename(FILE_NOW, FILE_DONE);
    mkdir(SHOTS, 0777);
#endif
    say("AUTORUN start: %d lines\n", num_lines);
#ifdef ESP_PLATFORM
    if (on) {
        deadline = now_ms() + 120 * 1000u;  // for the start of the engine
        xTaskCreatePinnedToCore(watchdog_task, "ef-watchdog", 4096, NULL, 9, NULL, 1);
    }
#endif
    return on;
}

void ef_tour_end(const char* why) {
    deadline = 0;
    if (skip_from != 0) say("AUTORUN BAD %s: a scene was still being skipped after %u ms\n", map, (unsigned)(now_ms() - skip_from)), bad = true;
    if (reload_from != 0) say("AUTORUN BAD %s: the saved game did not load\n", map), bad = true;
    say("AUTORUN done: %s%s\n", why, bad ? "; there are BAD lines" : "");
#ifdef ESP_PLATFORM
    ef_leave();
#else
    ef_host_quit();
#endif
}

static int by_time(const void* a, const void* b) { return *(const uint16_t*)a - *(const uint16_t*)b; }

static void start_map(void) {
    if (at >= num_lines) {
        ef_tour_end("all maps seen");
        return;
    }
    map[0] = '\0', seconds = 60, watchdog = 300;
    sscanf(lines[at++].text, "%31s %d %d", map, &seconds, &watchdog);
    say("AUTORUN map %s, %d s, watchdog %d s\n", map, seconds, watchdog);
    deadline  = now_ms() + watchdog * 1000u;
    load_from = now_ms();
    loading = true, measuring = false;
    num_times = 0, measured_ms = 0, blind = 0, seen = 0, triangles = 0;
    skip_from = reload_from = 0;
    low_psram = low_internal = (size_t)-1;
    menu = strcmp(map, "-") == 0;
    if (menu) loading = false, first_picture = last_picture = load_from;
    else Cbuf_AddText(va("efsp %s\n", map));
}

static void memory(void) {
#ifdef ESP_PLATFORM
    const size_t p = heap_caps_get_free_size(MALLOC_CAP_SPIRAM), i = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    if (p < low_psram) low_psram = p;
    if (i < low_internal) low_internal = i;
#endif
}

static uint32_t late(void) {
#ifdef ESP_PLATFORM
    return ef_refresh_late();
#else
    return 0;
#endif
}

static void report(void) {
    if (blind > 0) {
        say("AUTORUN BAD %s: %d of %d pictures did not show the mission; they are not counted\n", map, blind, blind + seen);
        bad = true;
    }
    if (num_times == 0) {
        say("AUTORUN %s: no picture was measured\n", map);
        return;
    }
    qsort(times, num_times, sizeof times[0], by_time);
    const int tenth = num_times / 10 ? num_times / 10 : 1;
    float     slow = 0;
    for (int i = num_times - tenth; i < num_times; i++) slow += times[i];
    say("AUTORUN %s: %d pictures in %u ms; median %.1f fps, slowest tenth %.1f fps (from %.1f), slowest %.1f ms\n", map, num_times,
        (unsigned)measured_ms, 10000.f / times[num_times / 2], 10000.f / (slow / tenth), 10000.f / times[num_times - tenth],
        times[num_times - 1] / 10.f);
    say("AUTORUN %s: %u triangles a picture\n", map, (unsigned)(triangles / (seen ? seen : 1)));
    say("AUTORUN %s: lowest free PSRAM %u, internal %u; triangles dropped %u; late refreshes %u; textures %u KB, %u failed\n", map,
        (unsigned)low_psram, (unsigned)low_internal, (unsigned)(sgl_stats.dropped - dropped_before), (unsigned)(late() - late_before),
        (unsigned)(sgl_stats.tex_bytes / 1024), (unsigned)sgl_stats.tex_failed);
}

static void command(const char* text) {
    if (strcmp(text, "measure") == 0) {
        measuring      = true;
        last_us        = 0;
        dropped_before = sgl_stats.dropped;
        late_before    = late();
    } else if (strcmp(text, "stop") == 0) {
        measuring = false;
    } else if (strncmp(text, "shot ", 5) == 0) {
        measuring = false;
#ifdef ESP_PLATFORM
        const esp_err_t e = tpk_display_dump(va(SHOTS "/%s.565", text + 5), false);
        if (e == ESP_OK) say("AUTORUN picture %s: written\n", text + 5);
        else say("AUTORUN BAD picture %s: error 0x%x\n", text + 5, (unsigned)e), bad = true;
#else
        ef_host_shot(text + 5);
#endif
    } else if (strcmp(text, "await") == 0) {
        reload_from = now_ms() | 1, loads = ef_loads, after_load = 0;
    } else if (strncmp(text, "reload ", 7) == 0) {
        reload_from = now_ms() | 1, loads = ef_loads, after_load = 0;
        Cbuf_AddText(va("load %s\n", text + 7));
    } else if (strcmp(text, "player") == 0) {
        say("AUTORUN player: %s\n", SP_PlayerLine());
    } else if (strncmp(text, "pad", 3) == 0 && (text[3] == ' ' || text[3] == '\0')) {
        if (!ef_usb_test_pad(text[3] ? text + 4 : "")) say("AUTORUN BAD: no such pad \"%s\"\n", text), bad = true;
    } else if (strncmp(text, "key ", 4) == 0) {  // down for one picture
        key_down = Key_StringToKeynum(text + 4);
        if (key_down <= 0) say("AUTORUN BAD: no such key \"%s\"\n", text), bad = true, key_down = 0;
        else Com_QueueEvent(0, SE_KEY, key_down, qtrue, 0, NULL);
    } else {
        Cbuf_AddText(va("%s\n", text));
    }
}

// True while the clock of the lines stands still
static bool held(uint32_t now, bool world) {
    if (reload_from != 0) {
        if (now - reload_from > 45000) {
            say("AUTORUN BAD %s: the saved game did not load\n", map);
            bad = true, reload_from = 0;
            return false;
        }
        // The picture on the panel is one or two behind, and the first ones still have the loading screen
        if (ef_loads == loads || !SP_IsActive() || SP_IsLoading() || !world || ++after_load < 4) return true;
        say("AUTORUN %s: saved game loaded in %u ms\n", map, (unsigned)(now - reload_from));
        reload_from = 0;
    }
    if (Cvar_VariableIntegerValue("skippingCinematic")) {
        if (skip_from == 0) skip_from = now | 1;
        if (now - skip_from < 90000) return true;
        if (now - skip_from < 91000) say("AUTORUN BAD %s: the scene is still being skipped\n", map), bad = true;
        return false;
    }
    if (skip_from != 0) {
        say("AUTORUN %s: a scene was skipped in %u ms\n", map, (unsigned)(now - skip_from));
        skip_from = 0;
    }
    return false;
}

void ef_tour_frame(void) {
    static bool begun;
    static int  waited;
    if (!on) return;
    if (!begun) {
        if (++waited < 5) return;  // the menu may come up first
        begun = true;
        start_map();
        return;
    }
    if (key_down) Com_QueueEvent(0, SE_KEY, key_down, qfalse, 0, NULL), key_down = 0;
    memory();
    const uint32_t now = now_ms();
    if (loading) {
        // The command ran between the last frame and this one, all of the load in it
        if (!SP_IsActive() || clc.state != CA_ACTIVE) {
            say("AUTORUN BAD %s: did not load\n", map);
            bad = true;
            while (at < num_lines && lines[at].ms >= 0) at++;
            start_map();
            return;
        }
        loading       = false;
        views         = ef_world_views;
        first_picture = last_picture = now;
        say("AUTORUN %s: loaded in %u ms\n", map, (unsigned)(now - load_from));
#ifdef ESP_PLATFORM
        say("AUTORUN %s: free PSRAM %u, internal %u; the least since the start %u, %u\n", map,
            (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM), (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
            (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM), (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
#endif
        return;
    }
    const bool world = ef_world_views != views;
    views            = ef_world_views;
    if (held(now, world)) {
        first_picture += now - last_picture;
        last_picture = now;
        last_us      = 0;
        return;
    }
    if (measuring && !world) {
        blind++;
        last_us = 0;
    } else if (measuring) {
        seen++, triangles += sgl_stats.tris;
        const uint32_t ms = now - last_picture;
        measured_ms += ms;
#ifdef ESP_PLATFORM
        const int64_t  us = esp_timer_get_time();
        const uint32_t t  = ms > 6000 ? 60000 : (uint32_t)(us - last_us) / 100;
        if (num_times < MAX_TIMES && last_us != 0) times[num_times++] = t > 60000 ? 60000 : t;
        last_us = us;
#else
        if (num_times < MAX_TIMES) times[num_times++] = ms * 10 + 1;
#endif
    }
    last_picture = now;
    const int t = (int)(now - first_picture);
    while (at < num_lines && lines[at].ms >= 0 && t >= lines[at].ms) {
        command(lines[at++].text);
    }
    if (t >= seconds * 1000 || (!menu && !SP_IsActive())) {
        if (!menu && !SP_IsActive()) say("AUTORUN %s: the mission ended by itself after %d ms\n", map, t);
        while (at < num_lines && lines[at].ms >= 0) at++;
        if (!menu) report();
        start_map();
    }
}
