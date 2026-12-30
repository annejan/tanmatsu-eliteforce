// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Between the port's engine side (components/engine/port) and main/main.c. After tanmatsu-quake3 port/q3_port.h.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define EF_BASE       "/sd/eliteforce"
#define EF_SOUND_RATE 22050

void ef_run(const char* command_line);  // the engine; does not return
const char* ef_modules_load(void);      // Raven's code from the card, before ef_run(): NULL, or what is wrong
void ef_leave(void);                    // main.c: to the launcher, does not return
void ef_fatal(const char* text);        // main.c: a screen with this text, then the launcher
void ef_frame_done(void);               // main.c: a picture went to the panel
void ef_input_start(void);
void ef_input_stop(void);
void ef_fastread_init(void);
typedef struct {
    uint32_t read_calls, read_bounced, read_kb, read_ms;
    uint32_t cache_hits, cache_misses, cache_bypass;
} ef_fastread_stats_t;
void ef_fastread_stats(ef_fastread_stats_t* stats);

// ef_pad.c: a USB gamepad
void ef_pad_frame(void);  // the engine's task, once a frame
// ef_usb_test.c: a made-up one for the test runs
bool ef_usb_test_pad(const char* what);
bool ef_usb_test_on(void);

// ef_refresh.c: the panel's refreshes, and those that came late (a light-blue blink)
void     ef_refresh_log(void);
uint32_t ef_refresh_late(void);

// ef_tour.c: a run by itself, from /sd/eliteforce/autorun.txt
bool ef_tour_read(void);           // at the start of the app: true when there is one
bool ef_tour_on(void);
void ef_tour_frame(void);          // the engine's task, once a frame
void ef_tour_end(const char* why);  // leaves
