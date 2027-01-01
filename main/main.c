// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Elite Force on the Tanmatsu: the engine (components/engine) with its GL1 renderer
// on a software GL (components/softgl), and Raven's game code from two files on the
// card (components/modules).
//
// Start-up as in tanmatsu-halflife: the crash record, the SD log in
// /sd/eliteforce, the build stamp, a report of the previous crash or stall. Then
// the game data is looked for and the engine runs on a task of its own with a
// large stack in PSRAM. A heartbeat line every 5 s gives frames, free memory
// and what the renderer did.
//
// The game data: /sd/eliteforce/BaseEF/pak*.pk3 (tools/make-data.sh). The log, with the
// engine's console in it: /sd/eliteforce/log.txt.

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "badge_hid_host.h"
#include "bsp/device.h"
#include "bsp/display.h"
#include "bsp/input.h"
#include "bsp/power.h"
#include "bsp/rtc.h"
#include "bsp/storage.h"
#include "esp_app_desc.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "ef_port.h"
#include "softgl.h"
#include "tpk_audio.h"
#include "tpk_crashlog.h"
#include "tpk_display.h"
#include "tpk_profiler.h"
#include "tpk_sdlog.h"

static char const TAG[] = "eliteforce";

#define SD_ROOT  "/sd"
#define DATA_DIR EF_BASE  // the user sees /eliteforce on the card

// The engine's stack, in PSRAM: it was written for a PC's 8 MB.
#define ENGINE_STACK (512 * 1024)

static atomic_uint frames_done;

void ef_frame_done(void) {
    atomic_fetch_add(&frames_done, 1);
    tpk_crashlog_progress();
}

static esp_err_t mount_sd_card(void) {
    esp_err_t err = ESP_FAIL;
    for (int attempt = 0; attempt < 3; attempt++) {
        // The engine keeps nine pak files open and opens one again for each
        // file it streams; the default mount allows 10 files. Never format.
        err = bsp_storage_mount_advanced(BSP_STORAGE_TYPE_SDCARD, SD_ROOT, 32, false);
        if (err == ESP_OK) {
            ef_fastread_init();
            return ESP_OK;
        }
        ESP_LOGW(TAG, "SD mount attempt %d failed: %s", attempt + 1, esp_err_to_name(err));
        vTaskDelay(pdMS_TO_TICKS(300));
    }
    return err;
}

// With /sd/eliteforce/profile.on on the card, not empty, a task is sampled: the
// rasteriser on core 1 when the file begins with 1, or else the engine.
// The last minute before leaving goes to PROFILE_FILE, for
// port-kit/tools/profile_report.py.
#define PROFILE_TRIGGER DATA_DIR "/profile.on"
#define PROFILE_FILE    DATA_DIR "/profile.bin"
static bool profiling;

// Leave to the launcher, in the order the SNES port worked out.
void ef_leave(void) {
    tpk_crashlog_pause(true);
    ESP_LOGI(TAG, "Leaving");
    if (profiling) {
        profiling = false;
        tpk_profiler_stop(PROFILE_FILE);
        ESP_LOGI(TAG, "Profile written to " PROFILE_FILE);
    }
    tpk_sdlog_flush();
    tpk_audio_stop();
    ef_input_stop();
    if (!tpk_display_present_wait_ms(500)) {
        ESP_LOGW(TAG, "The last picture did not finish in 500 ms");
    }
    if (badge_hid_deinit() == ESP_OK) {
        bsp_power_set_usb_host_boost_enabled(false);
    }
    ESP_LOGI(TAG, "To the launcher");
    tpk_sdlog_flush();
    tpk_sdlog_stop();
    bsp_device_restart_to_launcher();
    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}

// The engine's exit() (-Wl,--wrap=exit): back to the launcher, not a reset
// into the same app.
void __wrap_exit(int status) {
    ESP_LOGI(TAG, "The engine quit (%d)", status);
    ef_leave();
    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}

// A screen with text, for what stops the game before it starts. The font is
// the public-domain font8x8 (font/font8x8.c): pax-gfx would cost 156K of the
// app's 50 AppFS pages.
extern const uint8_t font8x8_basic[128][8];

static void draw_text(uint16_t* pic, int w, int x, int y, uint16_t colour, const char* text) {
    for (; *text != '\0' && x + 8 <= w; text++, x += 8) {
        const uint8_t* glyph = font8x8_basic[(uint8_t)*text & 0x7f];
        for (int row = 0; row < 8; row++) {
            for (int col = 0; col < 8; col++) {
                if (glyph[row] & (1 << col)) {
                    pic[(y + row) * w + x + col] = colour;
                }
            }
        }
    }
}

static void show_message(const char* lines[], int count) {
    const int w   = SGL_MAX_W;
    const int h   = SGL_MAX_H;
    uint16_t* pic = tpk_display_alloc_buffer(w, h);
    if (pic == NULL || tpk_display_init(w, h) != ESP_OK) {
        return;
    }
    memset(pic, 0, (size_t)w * h * sizeof(uint16_t));
    for (int i = 0; i < count && 10 + i * 14 + 8 <= h; i++) {
        draw_text(pic, w, 10, 10 + i * 14, i == 0 ? 0xfc00 : 0xffff, lines[i]);
    }
    tpk_display_present(pic);
}

static void wait_for_key(void) {
    QueueHandle_t input = NULL;
    bsp_input_get_queue(&input);
    if (input == NULL) {
        return;
    }
    xQueueReset(input);
    bsp_input_event_t event;
    while (xQueueReceive(input, &event, portMAX_DELAY) == pdTRUE &&
           !(event.type == INPUT_EVENT_TYPE_NAVIGATION && event.args_navigation.state)) {
    }
}

// The engine gave up (Sys_Error): its message on the screen.
void ef_fatal(const char* text) {
    static char lines[8][48];
    const char* shown[11] = {"Elite Force stopped", ""};
    int         n         = 2;
    tpk_crashlog_pause(true);
    tpk_sdlog_flush();
    ef_input_stop();
    for (int i = 0; i < 8 && *text; i++) {
        size_t len = strcspn(text, "\n");
        if (len > 46) {
            len = 46;
        }
        memcpy(lines[i], text, len);
        lines[i][len] = '\0';
        shown[n++]    = lines[i];
        text += len + (text[len] == '\n');
    }
    if (ef_tour_on()) {
        ef_tour_end(shown[2]);  // nobody is there to press a key
    }
    shown[n++] = "Press any key to go back.";
    show_message(shown, n);
    wait_for_key();
    ef_leave();
}

static bool have_file(const char* path) {
    struct stat st;
    return stat(path, &st) == 0;
}

// Keys for a badge without a mouse, and for a gamepad (PAD0_: components/engine/port/ef_pad.c). The game's default.cfg runs
// before, so what is not here is as Raven has it: the numbers are the weapons.
static const char keys[] =
    "// Written by the app. The game reads it once: after that the keys are the player's, in efspconfig.cfg.\n"
    "bind w +forward\nbind s +back\nbind a +moveleft\nbind d +moveright\n"
    "bind UPARROW +lookup\nbind DOWNARROW +lookdown\nbind LEFTARROW +left\nbind RIGHTARROW +right\n"
    "bind SPACE +moveup\nbind c +movedown\nbind SHIFT +speed\nbind CTRL +attack\nbind ENTER +attack\nbind ALT +altattack\n"
    "bind e +use\nbind f +button2\nbind q weapprev\nbind r weapnext\nbind z +zoom\nbind x centerview\nbind TAB +info\n"
    "bind F5 \"save quik*\"\nbind F6 \"load quik\"\n"
    "bind MOUSE1 +attack\nbind MOUSE2 +altattack\nbind MOUSE3 +zoom\n"
    "bind PAD0_RIGHTTRIGGER +attack\nbind PAD0_LEFTTRIGGER +altattack\nbind PAD0_LEFTSHOULDER weapprev\n"
    "bind PAD0_RIGHTSHOULDER weapnext\nbind PAD0_A +moveup\nbind PAD0_B +movedown\nbind PAD0_X +use\nbind PAD0_Y +info\n"
    "bind PAD0_BACK +info\nbind PAD0_LEFTSTICK_CLICK +speed\nbind PAD0_RIGHTSTICK_CLICK centerview\n"
    "bind PAD0_DPAD_UP +zoom\nbind PAD0_DPAD_DOWN +button2\nbind PAD0_DPAD_LEFT weapprev\nbind PAD0_DPAD_RIGHT weapnext\n"
    "seta ui_initialsetup 1\nseta cl_run 1\nseta cl_yawspeed 160\nseta cl_pitchspeed 100\nseta cg_autoswitch 1\nseta j_lookCurve 1.5\n"
    // The engine's own values turn 720 degrees a second and know no slow walk.
    "seta j_yaw -0.0075\nseta j_pitch 0.0045\nseta j_forward -0.0045\nseta j_side 0.0045\n"
    "seta ef_keys 2\n";

// The config of the player's own keys has them, not a config of the first builds, which had no key for "use".
static bool have_keys(void) {
    FILE* f = fopen(DATA_DIR "/BaseEF/efspconfig.cfg", "r");
    char  line[160];
    bool  have = false;
    while (f != NULL && !have && fgets(line, sizeof line, f) != NULL) have = strncmp(line, "seta ef_keys \"2\"", 17) == 0;
    if (f != NULL) fclose(f);
    return have;
}

static void engine_task(void* arg) {
    (void)arg;
    static char line[1000];
    // The picture is always 400x240; tpk_display doubles it. The sizes of the pools: NOTES.md, "Memory on the badge".
    strcpy(line, "+set com_hunkMegs 8 +set com_zoneMegs 1 +set com_soundMegs 1 +set sv_pure 0 +set s_useOpenAL 0"
                 " +set com_introplayed 1 +set com_maxfps 60 +set r_picmip 1 +set r_lodbias 1 +set r_subdivisions 12 +set r_detailtextures 0");
    const bool mine = have_keys();
    if (!mine || !have_file(DATA_DIR "/BaseEF/tanmatsu.cfg")) {  // "Default settings" in the menu reads it too
        FILE* f = fopen(DATA_DIR "/BaseEF/tanmatsu.cfg", "w");
        if (f != NULL) {
            fwrite(keys, 1, sizeof(keys) - 1, f);
            fclose(f);
        }
    }
    if (!mine) strcat(line, " +exec tanmatsu.cfg");
    // More of the command line for a test: "+efsp forge5".
    FILE* f = fopen(DATA_DIR "/args.txt", "r");
    if (f != NULL) {
        const size_t at = strlen(line);
        line[at]        = ' ';
        line[at + 1]    = '\0';
        if (fgets(line + at + 1, (int)(sizeof(line) - at - 1), f) != NULL) {
            line[strcspn(line, "\r\n")] = '\0';
        }
        fclose(f);
    }
    ESP_LOGI(TAG, "Command line: %s", line);
    ef_input_start();
    ESP_LOGI(TAG, "Before the engine: PSRAM %u free, internal %u free", (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    ef_run(line);
}

#if CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS
// Debug builds: how busy each core and our tasks were since the last line,
// from FreeRTOS's run-time counters (esp_timer microseconds), in % of one
// core. Not uxTaskGetSystemState(): it looks for the free stack of every task
// with interrupts off, and the engine's 512 KB stack made the panel's refresh
// late (build 76).
static void task_load_log(void) {
    static const char* const names[] = {"IDLE0", "IDLE1", "ef-engine", "ef-raster", "tpk-audio"};
    enum { TASKS = sizeof(names) / sizeof(names[0]) };
    static TaskHandle_t task[TASKS];
    static uint32_t     last[TASKS];
    static int64_t      last_us;
    const int64_t       now  = esp_timer_get_time();
    const float         span = (float)(now - last_us);
    char                line[200];
    int                 len = 0;
    for (int i = 0; i < TASKS; i++) {
        if (task[i] == NULL) {
            task[i] = xTaskGetHandle(names[i]);
        }
        if (task[i] == NULL) {
            continue;
        }
        TaskStatus_t info;
        vTaskGetInfo(task[i], &info, pdFALSE, eReady);  // pdFALSE: leave the stack alone
        const uint32_t time = (uint32_t)info.ulRunTimeCounter;
        len += snprintf(line + len, sizeof(line) - len, "%s%s %.1f%%", len ? ", " : "", names[i],
                        (float)(time - last[i]) * 100.0f / span);
        last[i] = time;
    }
    last_us = now;
    ESP_LOGI(TAG, "load: %s", line);
}
#endif

#ifndef EF_RELEASE
static void heartbeat(void) {
    unsigned last_frames = 0;
    uint32_t last_shown  = 0;
    int64_t  last_us     = esp_timer_get_time();
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(5000));
        const int64_t       now    = esp_timer_get_time();
        const unsigned      frames = atomic_load(&frames_done);
        tpk_display_stats_t shown;
        tpk_display_get_stats(&shown);
        const float secs = (float)(now - last_us) / 1e6f;
        // Only counters that cost nothing: a walk of the heap has interrupts
        // off long enough to make the panel's refresh late.
        ESP_LOGI(TAG, "alive: %.1f frames/s, %.1f shown; internal %u free, PSRAM %u free",
                 (frames - last_frames) / secs, (shown.presented - last_shown) / secs,
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
        const sgl_stats_t g = sgl_stats;
        ESP_LOGI(TAG, "last frame: %d triangles, %d vertices, %d states, %d dropped, %d pixels; textures %d KB, %d failed",
                 (int)g.tris, (int)g.verts, (int)g.states, (int)g.dropped, (int)g.pixels, (int)(g.tex_bytes / 1024),
                 (int)g.tex_failed);
        static sgl_stats_t before;
        const uint32_t     n = g.frames - before.frames;
        if (n > 0) {
            // A frame: the engine's core builds the next one, helps to draw
            // this one, then waits for core 1.
            const float help = (g.us_help - before.us_help) / 1e3f / n, wait = (g.us_wait - before.us_wait) / 1e3f / n;
            ESP_LOGI(TAG, "frame: %.1f ms; core 0: engine %.1f, draws %.1f, waits %.1f; core 1 draws %.1f",
                     secs * 1e3f / n, secs * 1e3f / n - help - wait, help, wait,
                     (g.us_raster - before.us_raster) / 1e3f / n);
            sgl_plat_log_work(n);
        }
        before = g;
        ef_fastread_stats_t io;
        ef_fastread_stats(&io);
        ESP_LOGI(TAG, "reads: %lu calls, %lu KB in %lu ms; sector cache %lu hits, %lu misses",
                 (unsigned long)io.read_calls, (unsigned long)io.read_kb, (unsigned long)io.read_ms,
                 (unsigned long)io.cache_hits, (unsigned long)io.cache_misses);
#if CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS
        task_load_log();
#endif
        ef_refresh_log();
        last_frames = frames;
        last_shown  = shown.presented;
        last_us     = now;
    }
}

#endif

// The stall detector restarts the app. The next start must only report that
// and go to the launcher: a stall in the start would else go on for ever.
#define STALLED 0x5a11ed03u
static RTC_NOINIT_ATTR uint32_t stall_restart;

static void on_restart(void) {
    if (strcmp(pcTaskGetName(NULL), CONFIG_TPK_CRASHLOG_WATCH_TASK_NAME) == 0) stall_restart = STALLED;
}

void app_main(void) {
    const bool crashed = tpk_crashlog_pending(), stalled = stall_restart == STALLED;
    stall_restart      = 0;
    esp_register_shutdown_handler(on_restart);

#ifndef EF_RELEASE
    // The least free memory in the log counts from here. From v6.1 on ESP-IDF counts the pool of
    // CONFIG_SPIRAM_MALLOC_RESERVE_INTERNAL as empty at first, and its own value is 64 KB too low.
    heap_caps_monitor_local_minimum_free_size_start();
#endif

    esp_err_t res = nvs_flash_init();
    if (res == ESP_ERR_NVS_NO_FREE_PAGES || res == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }

    const bsp_configuration_t bsp_configuration = {
        .display =
            {
                .requested_color_format = BSP_DISPLAY_COLOR_FORMAT_16_565RGB,
                .num_fbs                = 1,  // a second one costs 768,000 bytes; tpk_display draws into this one (port kit v0.2.1 and later)
            },
    };
    res = bsp_device_initialize(&bsp_configuration);
    if (res != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize the BSP: %s", esp_err_to_name(res));
        return;
    }

    bsp_rtc_update_time();  // the list of saved games is sorted by date

    bsp_radio_state_t radio = BSP_POWER_RADIO_STATE_OFF;
    bsp_power_get_radio_state(&radio);
    if (radio != BSP_POWER_RADIO_STATE_OFF) {
        bsp_power_set_radio_state(BSP_POWER_RADIO_STATE_OFF);
    }
    const bool have_card = mount_sd_card() == ESP_OK;
    if (have_card) {
        mkdir(DATA_DIR, 0777);
#ifndef EF_RELEASE
        tpk_sdlog_start(DATA_DIR "/log.txt", DATA_DIR "/log.old.txt");
#endif
    }
    esp_log_level_set("BADGE_HID_HOST", ESP_LOG_WARN);

    const esp_app_desc_t* app = esp_app_get_description();
    char                  elf[17];
    esp_app_get_elf_sha256(elf, sizeof(elf));
    ESP_LOGI(TAG, "Elite Force %s, ELF %s", app->version, elf);
    ESP_LOGI(TAG, "At start: internal %u free, PSRAM %u free",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));

    tpk_crashlog_report();
    tpk_crashlog_report_stall();
    tpk_sdlog_flush();
    if (crashed || stalled) {
        tpk_sdlog_stop();
        bsp_device_restart_to_launcher();
        return;
    }

    if (!have_card || !have_file(DATA_DIR "/BaseEF/pak0.pk3")) {
        ESP_LOGE(TAG, "No game data in " DATA_DIR "/BaseEF");
        tpk_sdlog_flush();
        static const char* lines[] = {
            "Elite Force: game data not found",
            "",
            "You need your own copy of the full game.",
            "tools/make-data.sh, a script for a Linux PC,",
            "makes the files for the SD card from it:",
            "  /eliteforce/BaseEF/pak0.pk3 and more.",
            "See the README:",
            "  github.com/annejan/tanmatsu-eliteforce",
            "",
            "Press any key to go back.",
        };
        show_message(lines, sizeof(lines) / sizeof(lines[0]));
        wait_for_key();
        ef_leave();
    }

    const char* wrong = ef_modules_load();
    if (wrong != NULL) {
        ESP_LOGE(TAG, "%s", wrong);
        tpk_sdlog_flush();
        const char* lines[] = {
            "Elite Force: a file of the app is not right",
            "",
            wrong,
            "",
            "efgame.plg and efui.plg belong to the app and",
            "come with it, each time the same version. Put",
            "them on the SD card in /eliteforce.",
            "",
            "Press any key to go back.",
        };
        show_message(lines, sizeof(lines) / sizeof(lines[0]));
        wait_for_key();
        ef_leave();
    }

    // The volume of the launcher, at each start: the game stores none of its own. Read here, in a task with its
    // stack in internal RAM: NVS reads the flash chip, which the engine's task must not do.
    tpk_audio_set_volume(tpk_audio_launcher_volume());

#if !CONFIG_LOG_DEFAULT_LEVEL_NONE
    // Debug builds: the speaker's volume for a quiet test, 0-100.
    FILE* quiet = fopen(DATA_DIR "/volume.txt", "r");
    if (quiet != NULL) {
        int percent = 0;
        if (fscanf(quiet, "%d", &percent) == 1) {
            tpk_audio_set_volume(percent);
            ESP_LOGI(TAG, "Speaker volume %d from volume.txt", percent);
        }
        fclose(quiet);
    }
#endif

#ifndef EF_RELEASE
    if (ef_tour_read()) {
        tpk_audio_set_volume(0);  // a run by itself makes no sound
    }
#endif
    tpk_crashlog_watch();
    TaskHandle_t engine = NULL;
    if (xTaskCreatePinnedToCoreWithCaps(engine_task, "ef-engine", ENGINE_STACK, NULL, 5, &engine, 0,
                                        MALLOC_CAP_SPIRAM) != pdPASS) {
        ESP_LOGE(TAG, "No memory for the engine's task");
        ef_leave();
    }
#ifndef EF_RELEASE
    struct stat trigger;
    if (stat(PROFILE_TRIGGER, &trigger) == 0 && trigger.st_size > 0) {  // emptied: off
        FILE* f    = fopen(PROFILE_TRIGGER, "r");
        int   core = f != NULL && fgetc(f) == '1';
        if (f != NULL) {
            fclose(f);
        }
        TaskHandle_t task = engine;
        while (core == 1 && (task = xTaskGetHandle("ef-raster")) == NULL) {  // it starts with the first picture
            vTaskDelay(pdMS_TO_TICKS(100));
        }
        profiling = true;
        tpk_profiler_start(task, core);
        ESP_LOGI(TAG, "Profiling core %d (" PROFILE_TRIGGER ")", core);
    }
    heartbeat();
#endif
}
