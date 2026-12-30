// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The second half of the program that run.sh makes: the first is tools/raster/rvsim.c with the whole address space as memory.
// It loads efgame.plg or efui.plg as port/ef_modules.c does, beside the app's own code, runs its constructors, asks its first entry
// point for the table of functions, runs its destructors, and does it all again with only the start values read anew.
//   modtest <chip's ROM.elf> <application.elf> <module.plg> <words in the table that the engine hands over> <functions in the module's>
// components/modules/module_head.h, with the badge's pointers of 32 bits
typedef struct {
    uint32_t magic, version;
    char     app_elf_sha256[65], name[15];
    uint32_t link_address, data, file_end, end, ctors, ctors_end, entries, run_exits;
} head_t;
#include <sys/mman.h>

#define STOP  0xF0000000u  // a return address that ends a call
#define TABLE 0xF1000000u  // functions of the engine: one address each
#define STACK 0xF3000000u
#define HEAP  0xE0000000u
#define TLS   0xF4000000u

static uint32_t heap_at, blocks, freed, engine_calls;
typedef struct { uint32_t at; int kind; } hook_t;
static hook_t hooks[8];
static int    num_hooks;

static void back(uint32_t result) { x[10] = result; pc = x[1]; }
static uint32_t block(uint32_t size) {
    const uint32_t at = heap_at + 16;
    *(uint32_t*)(ram + heap_at) = size;
    heap_at = (at + size + 15) & ~15u;
    blocks++;
    return at;
}
// True when this address is not the badge's code but something done here
static int hook(void) {
    if (pc >= TABLE && pc < TABLE + 0x10000) { engine_calls++; back(0); return 1; }
    for (int i = 0; i < num_hooks; i++) {
        if (hooks[i].at != pc) continue;
        uint32_t p;
        switch (hooks[i].kind) {
            case 0: p = block(x[10]); memset(ram + p, 0xA5, x[10]); back(p); break;
            case 1: p = block(x[10] * x[11]); memset(ram + p, 0, x[10] * x[11]); back(p); break;
            case 2: p = block(x[11]); if (x[10]) { const uint32_t old = *(uint32_t*)(ram + x[10] - 16); memcpy(ram + p, ram + x[10], old < x[11] ? old : x[11]); freed++; } back(p); break;
            case 3: freed += x[10] != 0; back(0); break;
        }
        return 1;
    }
    return 0;
}

static uint8_t* load_elf(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); const long n = ftell(f); rewind(f);
    uint8_t* e = malloc(n);
    if (fread(e, 1, n, f) != (size_t)n) exit(1);
    fclose(f);
    const Elf32_Ehdr* h = (Elf32_Ehdr*)e;
    // By section: fill_image.py has emptied some that a segment still counts
    for (int k = 0; k < h->e_shnum; k++) {
        const Elf32_Shdr* s = (Elf32_Shdr*)(e + h->e_shoff) + k;
        if ((s->sh_flags & SHF_ALLOC) && s->sh_type != SHT_NOBITS && s->sh_size) memcpy(ram + s->sh_addr, e + s->sh_offset, s->sh_size);
    }
    return e;
}
static uint32_t find(const uint8_t* e, const char* name) {
    const Elf32_Ehdr* h = (Elf32_Ehdr*)e;
    for (int k = 0; k < h->e_shnum; k++) {
        const Elf32_Shdr* s = (Elf32_Shdr*)(e + h->e_shoff) + k;
        if (s->sh_type != SHT_SYMTAB) continue;
        const char* text = (char*)e + ((Elf32_Shdr*)(e + h->e_shoff))[s->sh_link].sh_offset;
        for (uint32_t q = 0; q < s->sh_size / sizeof(Elf32_Sym); q++) {
            const Elf32_Sym* y = (Elf32_Sym*)(e + s->sh_offset) + q;
            if (y->st_shndx && !strcmp(text + y->st_name, name)) return y->st_value;
        }
    }
    return 0;
}
static uint32_t call(uint32_t at, uint32_t a0) {
    x[1] = STOP; x[2] = STACK; x[4] = TLS; x[10] = a0; pc = at;
    run_loop();
    if (x[2] != STACK) { fprintf(stderr, "the stack is not as before after %08x\n", at); exit(2); }
    return x[10];
}

int main(int argc, char** argv) {
    if (argc != 6) return 1;
    ram = mmap(NULL, 1ull << 32, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (ram == MAP_FAILED) return perror("mmap"), 1;
    load_elf(argv[1]);
    const uint8_t* app = load_elf(argv[2]);
    // What ef_psram.c does at the app's start
    memcpy(ram + find(app, "ef_code_area"), ram + find(app, "ef_code_image"), find(app, "_ef_code_end") - find(app, "ef_code_area"));
    static const char* const names[] = {"malloc", "calloc", "realloc", "free"};
    for (int i = 0; i < 4; i++) {
        hooks[num_hooks].at = find(app, names[i]);
        hooks[num_hooks++].kind = i;
        if (!hooks[i].at) { fprintf(stderr, "the app has no %s\n", names[i]); return 1; }
    }
    x[3] = find(app, "__global_pointer$");
    const uint32_t words = atoi(argv[4]), count = atoi(argv[5]);
    for (uint32_t i = 0; i < words; i++) *(uint32_t*)(ram + TLS + 0x10000 + i * 4) = TABLE + i * 4;

    FILE* f = fopen(argv[3], "rb");
    head_t h;
    if (!f || fread(&h, sizeof h, 1, f) != 1) return perror(argv[3]), 1;
    if (h.magic != 0x504d4645u) return fprintf(stderr, "no module\n"), 1;
    uint8_t* const area = ram + h.link_address;
    const uint32_t size = h.file_end - h.link_address, whole = h.end - h.link_address;
    rewind(f);
    if (fread(area, 1, size, f) != size || fgetc(f) != EOF) { fprintf(stderr, "the file has another size than its head says\n"); return 1; }
    uint8_t* first = malloc(whole);
    uint8_t* code  = malloc(h.data - h.link_address);
    memcpy(code, area, h.data - h.link_address);
    for (int turn = 0; turn < 2; turn++) {
        if (turn) {
            fseek(f, h.data - h.link_address, SEEK_SET);
            if (fread(ram + h.data, 1, h.file_end - h.data, f) != h.file_end - h.data) return 1;
        }
        memset(ram + h.file_end, 0, h.end - h.file_end);
        heap_at = HEAP; blocks = freed = engine_calls = 0;
        uint32_t n = 0;
        for (uint32_t c = h.ctors; c < h.ctors_end; c += 4, n++) call(*(uint32_t*)(ram + c), 0);
        const uint32_t entry = *(uint32_t*)(ram + h.entries + 4);
        const uint32_t table = call(entry, words ? TLS + 0x10000 : 0);
        uint32_t inside = 0;
        for (uint32_t i = 0; i < count; i++) {
            const uint32_t v = *(uint32_t*)(ram + table + i * 4);
            inside += v >= h.link_address && v < h.data;
        }
        printf("%s, load %d: %u constructors, %u blocks; %s gives a table at %08x with %u of %u words in the module's code; %u calls to the engine\n",
               h.name, turn + 1, n, blocks, (char*)ram + *(uint32_t*)(ram + h.entries), table, inside, count, engine_calls);
        if (table < h.link_address || table >= h.end) { fprintf(stderr, "the table is not in the module\n"); return 2; }
        if (turn == 0) memcpy(first, area, whole);
        else if (memcmp(first, area, whole)) {
            uint32_t d = 0; while (first[d] == area[d]) d++;
            fprintf(stderr, "not as after the first load, from %08x\n", h.link_address + d); return 2;
        }
        const uint32_t before = freed;
        call(h.run_exits, 0);
        printf("  destructors gave %u blocks back\n", freed - before);
        if (memcmp(code, area, h.data - h.link_address)) { fprintf(stderr, "the module wrote in its code or constants\n"); return 2; }
    }
    printf("%s: the second load is the same as the first, to the byte; %llu instructions\n", h.name, (unsigned long long)count_all());
    return 0;
}
