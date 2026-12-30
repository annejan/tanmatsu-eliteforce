// CG="<first frame>,<last>[,<file>]": instructions (user) of these frames by the processor's counter, and where they are:
// the counter interrupts every 100,003 instructions and the address goes to the file (tools/price.py).
#define _GNU_SOURCE
#include <fcntl.h>
#include <linux/perf_event.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <ucontext.h>
#include <unistd.h>
#include "softgl.h"
static int count_fd = -1;
static uint32_t hits[400000]; static volatile int num_hits;
static void on_hit(int s, siginfo_t *i, void *c) {
    if (num_hits < 400000) hits[num_hits++] = ((ucontext_t *)c)->uc_mcontext.gregs[14];
    ioctl(count_fd, PERF_EVENT_IOC_REFRESH, 1);
}
static uint64_t count_now(void) { uint64_t v = 0; if (read(count_fd, &v, 8) != 8) v = 0; return v; }
static void sample_frame(int frame) {
    static int from = -1, to; static char file[200]; static uint64_t start, last, most; static double tris, pix, verts, states;
    if (from < 0) { const char *e = getenv("CG"); from = 0; if (e) sscanf(e, "%d,%d,%199s", &from, &to, file); }
    if (!to || frame < from) return;
    if (frame == from) {
        struct perf_event_attr a; memset(&a, 0, sizeof a);
        a.size = sizeof a, a.type = PERF_TYPE_HARDWARE, a.config = PERF_COUNT_HW_INSTRUCTIONS, a.exclude_kernel = a.exclude_hv = 1;
        a.sample_period = 100003, a.wakeup_events = 1, a.disabled = 1;
        count_fd = syscall(336, &a, 0, -1, -1, 0);
        if (count_fd < 0) { perror("perf_event_open"); _exit(5); }
        struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_sigaction = on_hit, sa.sa_flags = SA_SIGINFO | SA_RESTART; sigaction(SIGIO, &sa, 0);
        fcntl(count_fd, F_SETFL, O_ASYNC); fcntl(count_fd, 10, 0); fcntl(count_fd, F_SETOWN, getpid());
        ioctl(count_fd, PERF_EVENT_IOC_REFRESH, 1);
        start = last = count_now(); return;
    }
    const uint64_t t = count_now();
    if (t - last > most) most = t - last;
    last = t; tris += sgl_stats.tris, pix += sgl_stats.pixels, verts += sgl_stats.verts, states += sgl_stats.states;
    if (frame < to) return;
    ioctl(count_fd, PERF_EVENT_IOC_DISABLE, 0);
    const int n = to - from;
    printf("[count] %d frames, %.2f M instructions a frame, most %.2f, %.0f triangles %.0f vertices %.0f states %.0f pixels, %d samples\n", n, (t - start) / 1e6 / n, most / 1e6, tris / n, verts / n, states / n, pix / n, num_hits);
    FILE *f = fopen(file, "w");
    if (f) {
        fprintf(f, "frames %d %f\n", n, (t - start) / 1e6 / n);
        FILE *m = fopen("/proc/self/maps", "r"); char l[600];
        while (m && fgets(l, sizeof l, m)) if (strstr(l, "/")) fprintf(f, "map %s", l);
        for (int k = 0; k < num_hits; k++) fprintf(f, "%x\n", hits[k]);
        fclose(f);
    }
    fflush(stdout); _exit(0);
}
