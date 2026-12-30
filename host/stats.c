// Memory figures of a level: every block of the hunk, the zone and the C heap, by the code that asked for it.
// EF_STAT="200,900": prints them at these frames, for tools/memtab.py. EF_QUIT=<frame>.
#include <dlfcn.h>
#include <malloc.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "softgl.h"
void *__libc_malloc(size_t);
void *__libc_memalign(size_t, size_t);
void  __libc_free(void *);

enum { HUNK, ZONE, HEAP, KINDS };
#define SLOTS 8192
static struct { void *who; int kind, count; long size; } tab[SLOTS];
static long now[KINDS], peak[KINDS], hunk_total_peak;
// All of it together: the hunk with its temporary blocks, the zone's blocks and the C heap, less the two pools themselves.
static long hunk_all, pools, need_peak, need_level;
static void need(void) { const long t = hunk_all + now[ZONE] + now[HEAP] - pools; if (t > need_peak) need_peak = t; if (t > need_level) need_level = t; }
void ef_pool(long size) { pools += size; }
static void name(char *out, void *who);
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int slot(int kind, void *who) {
    unsigned h = ((uintptr_t)who * 2654435761u >> 12) + kind;
    for (;; h++) {
        h &= SLOTS - 1;
        if (tab[h].who == who && tab[h].kind == kind && tab[h].count >= 0) return h;
        if (!tab[h].who) { tab[h].who = who, tab[h].kind = kind; return h; }
    }
}
static int note(int kind, long size, void *who) {
    const int s = slot(kind, who);
    tab[s].size += size, tab[s].count++;
    if ((now[kind] += size) > peak[kind]) peak[kind] = now[kind];
    need();
    return s;
}
void ef_hunk(int size, void *who) { pthread_mutex_lock(&lock); note(HUNK, size, who); pthread_mutex_unlock(&lock); }
static void *peak_who[4];
void ef_hunk_total(int t) { hunk_all = t; need(); if (t > hunk_total_peak) { hunk_total_peak = t; peak_who[0] = __builtin_return_address(1), peak_who[1] = __builtin_return_address(2), peak_who[2] = __builtin_return_address(3); } }
void ef_hunk_clear(void) {
    for (int i = 0; i < SLOTS; i++) if (tab[i].kind == HUNK) tab[i].size = tab[i].count = 0;
    now[HUNK] = peak[HUNK] = hunk_total_peak = 0;
}
static long zone_big[2]; static void *zone_who[2];
void ef_zone(int size, void *who) { if (size > 300000) { zone_big[0] = zone_big[1], zone_who[0] = zone_who[1], zone_big[1] = size, zone_who[1] = who; } if ((now[ZONE] += size) > peak[ZONE]) peak[ZONE] = now[ZONE]; if (who) { int s = slot(ZONE, who); tab[s].size += size, tab[s].count++; } }

// The C heap: 16 bytes before each block say how large and whose. The badge's heap rounds in its own way: +8 a block here.
typedef struct { uint32_t magic, size, slot, base; } head_t;
#define MAGIC 0x45464845
#define FENCE 16  // bytes after a block that nobody may write
static void *give(size_t size, size_t align, void *who) {
    size_t pad = align > 16 ? align : 16;
    char *b = pad > 16 ? __libc_memalign(pad, size + pad + FENCE) : __libc_malloc(size + 16 + FENCE);
    if (!b) return NULL;
    head_t *h = (head_t *)(b + pad) - 1;
    h->magic = MAGIC, h->size = size, h->base = (uintptr_t)b;
    memset((char *)(h + 1) + size, 0xa5, FENCE);
    pthread_mutex_lock(&lock);
    h->slot = note(HEAP, size + 8, who);
    pthread_mutex_unlock(&lock);
    return h + 1;
}
void *malloc(size_t n) { return give(n, 16, __builtin_return_address(0)); }
void *calloc(size_t a, size_t b) { void *p = give(a * b, 16, __builtin_return_address(0)); if (p) memset(p, 0, a * b); return p; }
void  free(void *p) {
    if (!p) return;
    head_t *h = (head_t *)p - 1;
    if (h->magic != MAGIC) return;
    h->magic = 0;
    for (int i = 0; i < FENCE; i++) {
        if (((uint8_t *)p)[h->size + i] == 0xa5) continue;
        char n[300];
        name(n, tab[h->slot].who);
        printf("HEAP: written past the end of a block of %u bytes, from %s\n", h->size, n);
        break;
    }
    pthread_mutex_lock(&lock);
    tab[h->slot].size -= h->size + 8, tab[h->slot].count--, now[HEAP] -= h->size + 8;
    pthread_mutex_unlock(&lock);
    __libc_free((void *)(uintptr_t)h->base);
}
void *realloc(void *p, size_t n) {
    if (!p) return give(n, 16, __builtin_return_address(0));
    const size_t old = ((head_t *)p - 1)->size;
    void *q = give(n, 16, __builtin_return_address(0));
    if (q) memcpy(q, p, old < n ? old : n), free(p);
    return q;
}
void *memalign(size_t a, size_t n) { return give(n, a, __builtin_return_address(0)); }
void *aligned_alloc(size_t a, size_t n) { return give(n, a, __builtin_return_address(0)); }
int   posix_memalign(void **p, size_t a, size_t n) { *p = give(n, a, __builtin_return_address(0)); return *p ? 0 : 12; }

static void name(char *out, void *who) {
    Dl_info i;
    if (dladdr(who, &i) && i.dli_fname) {
        const char *s = strrchr(i.dli_fname, '/');
        const int   so = strstr(i.dli_fname, ".so") != NULL;
        sprintf(out, "%s 0x%lx", s ? s + 1 : i.dli_fname, (unsigned long)((char *)who - (so ? (char *)i.dli_fbase : 0)));
    } else sprintf(out, "? %p", who);
}
void ef_reset_peaks(void) { peak[ZONE] = now[ZONE], peak[HEAP] = now[HEAP], hunk_total_peak = now[HUNK]; }
void ef_poses(void);
void ef_stats(const char *why) {
    ef_poses();
    static const char *k[] = {"HUNK", "ZONE", "HEAP"};
    printf("[need] %s: now %ld, most since the last line %ld, most of the run %ld\n", why, hunk_all + now[ZONE] + now[HEAP] - pools, need_level, need_peak);
    need_level = 0;
    char n[300];
    printf("[mem] == %s hunk %ld loadpeak %ld zone %ld zonepeak %ld heap %ld heappeak %ld tex %u texfail %u\n", why, now[HUNK],
           hunk_total_peak, now[ZONE], peak[ZONE], now[HEAP], peak[HEAP], sgl_stats.tex_bytes, sgl_stats.tex_failed);
    for (int i = 0; i < 2; i++) if (zone_big[i]) name(n, zone_who[i]), printf("[zone] large block %ld %s\n", zone_big[i], n);
    for (int i = 0; i < 3; i++) name(n, peak_who[i]), printf("[peak] %s\n", n);
    for (int i = 0; i < SLOTS; i++)
        if (tab[i].who && (tab[i].size > 2000 || tab[i].size < -2000)) name(n, tab[i].who), printf("[mem] %s %ld %d %s\n", k[tab[i].kind], tab[i].size, tab[i].count, n);
    fflush(stdout);
}
void ef_frame_hook(int frame) {
    static const char *at; static int quit = -1;
    if (quit < 0) at = getenv("EF_STAT"), quit = getenv("EF_QUIT") ? atoi(getenv("EF_QUIT")) : 0;
    if (at && frame == atoi(at)) { sprintf((char[32]){0}, "%d", frame); char w[32]; sprintf(w, "frame %d", frame); ef_stats(w); at = strchr(at, ','); if (at) at++; }
    if (quit && frame >= quit) { printf("[quit] %d\n", frame); fflush(stdout); _exit(0); }
}
#pragma weak pose_reads
#pragma weak pose_asks
#pragma weak pose_most
#pragma weak pose_pictures
#pragma weak pose_pictures_with_reads
extern int pose_reads, pose_asks, pose_most, pose_pictures, pose_pictures_with_reads;
void ef_poses(void) {
    if (&pose_reads) printf("[pose] pictures %d asks %d reads of 8 KB %d, in %d pictures, most in one %d\n", pose_pictures, pose_asks, pose_reads, pose_pictures_with_reads, pose_most);
}
