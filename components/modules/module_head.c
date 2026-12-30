// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Compiled into each module: its head (module.ld.in puts it first), and the list of destructors that the C library would keep
// for a program. EF_MODULE_ENTRIES names the module's entry points: X(name) X(name)
#include "module_head.h"

#include <stdlib.h>

extern char                  __module_start[], __module_data[], __module_file_end[], __module_end[];
extern const ef_module_run_t __module_ctors[], __module_ctors_end[];

typedef struct {
    void (*run)(void*);
    void* arg;
} exit_t;
static exit_t* exits;
static int     num_exits, max_exits;

void* __dso_handle = &__dso_handle;

int __cxa_atexit(void (*run)(void*), void* arg, void* dso) {
    (void)dso;
    if (num_exits == max_exits) {
        exit_t* more = realloc(exits, (max_exits + 32) * sizeof(exit_t));
        if (more == NULL) return -1;
        exits = more;
        max_exits += 32;
    }
    exits[num_exits++] = (exit_t){run, arg};
    return 0;
}

int atexit(void (*run)(void)) { return __cxa_atexit((void (*)(void*))run, NULL, NULL); }

static void run_exits(void) {
    while (num_exits > 0) {
        const exit_t e = exits[--num_exits];
        e.run(e.arg);
    }
    free(exits);
    exits     = NULL;
    max_exits = 0;
}

#define X(n) extern char n[];
EF_MODULE_ENTRIES
#undef X
#define X(n) {#n, n},
static const ef_module_entry_t entries[] = {EF_MODULE_ENTRIES{NULL, NULL}};

__attribute__((section(".ef_module_head"), used)) const ef_module_head_t ef_module_head = {
    .magic          = EF_MODULE_MAGIC,
    .version        = EF_MODULE_VERSION,
    .app_elf_sha256 = EF_MODULE_SHA,
    .name           = EF_MODULE_NAME,
    .link_address   = (uint32_t)__module_start,
    .data           = (uint32_t)__module_data,
    .file_end       = (uint32_t)__module_file_end,
    .end            = (uint32_t)__module_end,
    .ctors          = __module_ctors,
    .ctors_end      = __module_ctors_end,
    .entries        = entries,
    .run_exits      = run_exits,
};
