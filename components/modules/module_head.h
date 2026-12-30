// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The head of a module file (efgame.plg, efui.plg): its first bytes, and the first of its area in PSRAM once it is loaded.
// The file is a raw image, linked to run at the address of the app's area for it, so loading is a copy: no relocation,
// no table of symbols. After tanmatsu-descent3's d3_plugin_head.h.
//
// MIT, as it is compiled into the modules, which hold Raven's code, and into the app, which is under the GPL.
#pragma once
#include <stdint.h>

#define EF_MODULE_MAGIC   0x504d4645u  // "EFMP"
#define EF_MODULE_VERSION 1u
// link_module.py puts the SHA-256 of the app's ELF file here
#define EF_MODULE_SHA "ef-module-sha-placeholder-0123456789abcdef0123456789abcdef-01234"

typedef void (*ef_module_run_t)(void);
typedef struct {
    const char* name;  // as the bridge asks for it
    void*       at;
} ef_module_entry_t;

typedef struct {
    uint32_t magic, version;
    // Of the app that the module was linked against, in hex. The module calls the C library in the app at fixed addresses.
    char                     app_elf_sha256[65];
    char                     name[15];
    uint32_t                 link_address;  // the app's area
    uint32_t                 data;          // from here to file_end: variables with a start value, read again for a fresh start
    uint32_t                 file_end;      // link_address + the size of the file
    uint32_t                 end;           // with the zeroed variables
    const ef_module_run_t *  ctors, *ctors_end;
    const ef_module_entry_t* entries;   // the last has no name
    ef_module_run_t          run_exits;  // the destructors
} ef_module_head_t;
