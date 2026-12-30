// The platform for the PC build: no window, no input, sound mixed and thrown away.
#include <dlfcn.h>
#include <unistd.h>
#include <execinfo.h>
#include "qcommon/q_shared.h"
#include "qcommon/qcommon.h"
#include "client/client.h"
#include "client/snd_local.h"
qboolean sys_headless = qfalse;
static char bin[MAX_OSPATH] = ".";
char *Sys_BinaryPath(void) { return bin; }
char *Sys_DefaultInstallPath(void) { return bin; }
char *Sys_DefaultAppPath(void) { return bin; }
char *Sys_ConsoleInput(void) { return NULL; }
char *Sys_GetClipboardData(void) { return NULL; }
void  Sys_InitPIDFile(const char *g) {}
void  Sys_RemovePIDFile(const char *g) {}
int   Sys_FileTime(char *p) { return 0; }
void  Sys_PlatformQuitToLauncher(void) {}
cpuFeatures_t Sys_GetProcessorFeatures(void) { return 0; }
void  Sys_Init(void) { Cvar_Set("arch", "null"); Cvar_Set("username", "player"); }
void  Sys_Print(const char *m) {
    for (; *m; m++) if (Q_IsColorString(m)) m++; else putchar(*m);
}
void  Sys_Quit(void) { printf("Sys_Quit\n"); fflush(stdout); _exit(0); }
void  Sys_Error(const char *f, ...) {
    va_list a; va_start(a, f); printf("Sys_Error: "); vprintf(f, a); va_end(a);
    printf("\n"); fflush(stdout); _exit(3);
}
void Sys_SigHandler(int s) {
    void *b[40]; int n = backtrace(b, 40);
    printf("SIGNAL %d\n", s); fflush(stdout);
    backtrace_symbols_fd(b, n, 1); _exit(4);
}
void *Sys_LoadDll(const char *n, qboolean u) { char p[MAX_OSPATH]; snprintf(p, sizeof p, "%s/%s", bin, n); return dlopen(p, RTLD_NOW); }
void  Sys_UnloadDll(void *h) { if (h) dlclose(h); }
void *Sys_LoadGameDll(const char *n, vmMainProc *e, intptr_t (*s)(intptr_t, ...)) { return NULL; }
qboolean vk_device_lost(void) { return qfalse; }
void vk_clear_device_lost(void) {}
int  vk_device_lost_report(char *o, int n) { return 0; }
void S_AL_InitDummy(void) {}
qboolean S_AL_Init(soundInterface_t *si) { return qfalse; }
void IN_Init(void *w) {}
void IN_Shutdown(void) {}
void IN_Restart(void) {}
void IN_SyncMousePosition(void) {}
void IN_ClearCrouchToggle(void) {}
// EF_KEYS="300 DOWNARROW,330 ENTER": presses these keys at these frames. EF_CMD="400 cmd args;500 cmd".
void ef_frame_hook(int frame);
void ef_tour_frame(void);
_Bool ef_tour_read(void);
void ef_host_quit(void) { fflush(stdout); _exit(0); }
#include "sample.h"
void lines_frame(int frame);
int ef_frame;  // plat_host.c numbers its pictures by it
void IN_Frame(void) {
    static int frame, held;
    static const char *next, *cmd;
    ef_frame = frame + 1;
    if (++frame == 1) next = getenv("EF_KEYS"), cmd = getenv("EF_CMD");
    if (held) Com_QueueEvent(0, SE_KEY, held, 0, 0, NULL);
    held = 0;
    int at; char name[32], line[256];
    if (next && *next && sscanf(next, "%d %31[^,]", &at, name) == 2 && frame >= at) {
        held = Key_StringToKeynum(name);
        printf("[key] %d %s\n", frame, name);
        Com_QueueEvent(0, SE_KEY, held, 1, 0, NULL);
        next = strchr(next, ','); if (next) next++;
    }
    while (cmd && *cmd && sscanf(cmd, "%d %255[^;]", &at, line) == 2 && frame >= at) {
        printf("[cmd] %d %s\n", frame, line);
        Cbuf_AddText(line); Cbuf_AddText("\n");
        cmd = strchr(cmd, ';'); if (cmd) cmd++;
    }
    ef_tour_frame();
    void ef_pad_frame(void);
    ef_pad_frame();
    ef_frame_hook(frame);
    sample_frame(frame);
    lines_frame(frame);
#ifdef EF_CALLS
    void calls_frame(int frame);
    calls_frame(frame);
#endif
#ifdef SGL_PATHS
    void sgl_paths(int frames);
    if (frame % 200 == 0) printf("PATHS to picture %d\n", frame), sgl_paths(200);
#endif
}
// sound: 22050 Hz stereo, taken at real time's pace and thrown away
static byte ring[16384 * 2];
qboolean SNDDMA_Init(void) {
    dma.channels = 2, dma.samples = 16384, dma.submission_chunk = 1, dma.samplebits = 16, dma.speed = 22050;
    dma.fullsamples = dma.samples / dma.channels;
    dma.buffer = ring;
    return !getenv("EF_NOSOUND");
}
int  SNDDMA_GetDMAPos(void) { return (int)((int64_t)Sys_Milliseconds() * 22050 / 1000 * 2) & 16383; }
void SNDDMA_Shutdown(void) {}
void SNDDMA_BeginPainting(void) {}
void SNDDMA_Submit(void) {}
#include "SDL.h"
int SDL_ShowSimpleMessageBox(Uint32 f, const char *t, const char *m, SDL_Window *w) { printf("BOX %s: %s\n", t, m); return 0; }
int SDL_ShowMessageBox(const SDL_MessageBoxData *d, int *b) { printf("BOX %s: %s\n", d->title, d->message); if (b) *b = 0; return 0; }
const char *SDL_GetError(void) { return ""; }

int main(int argc, char **argv) {
    static char line[MAX_STRING_CHARS];
    Q_strncpyz(bin, Sys_Dirname(argv[0]), sizeof bin);
    for (int n = 1; n < argc; n++) {
        const char *q = strchr(argv[n], ' ') ? "\"" : "";
        Q_strcat(line, sizeof line, q); Q_strcat(line, sizeof line, argv[n]); Q_strcat(line, sizeof line, q); Q_strcat(line, sizeof line, " ");
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    ef_tour_read();
    Com_Init(line);
    NET_Init();
    signal(SIGSEGV, Sys_SigHandler); signal(SIGFPE, Sys_SigHandler); signal(SIGABRT, Sys_SigHandler); signal(SIGILL, Sys_SigHandler);
    for (;;) Com_Frame();
}
qboolean GLimp_SpawnRenderThread(void (*f)(void)) { return qfalse; }
void *GLimp_RendererSleep(void) { return NULL; }
void  GLimp_FrontEndSleep(void) {}
void  GLimp_WakeRenderer(void *d) {}
void  GLimp_ShutdownRenderThread(void) {}
