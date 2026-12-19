// SPDX-License-Identifier: GPL-2.0-or-later
// Single-threaded, local play with the game, cgame and UI VMs from baseq3.
#include <dirent.h>
#include <pthread.h>
#include <signal.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "client/client.h"
#include "unix/linux_local.h"

int Sys_Milliseconds(void)
{
    static int64_t start = -1;
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    int64_t ms = ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
    if (start < 0)
        start = ms;
    return (int)(ms - start);
}

void Sys_Print(const char *msg)
{
    fputs(msg, stdout);
    fflush(stdout);
}

void Sys_Error(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);
    fputc('\n', stderr);
    exit(1);
}

void Sys_Quit(void)
{
    IN_Shutdown();
    exit(0);
}

void Sys_Init(void)
{
    Cvar_Set("arch", "krnl x86_64");
    Cvar_Set("username", Sys_GetCurrentUser());
    IN_Init();
}

char *Sys_GetCurrentUser(void) { return "player"; }
char *Sys_GetClipboardData(void) { return NULL; }
int Sys_GetProcessorId(void) { return CPUID_GENERIC; }
unsigned Sys_ProcessorCount(void) { return 1; }
qboolean Sys_CheckCD(void) { return qtrue; }
qboolean Sys_LowPhysicalMemory(void) { return qfalse; }
void Sys_ShowConsole(int level, qboolean quitOnClose) {}
void Sys_BeginProfiling(void) {}

#define EVENT_COUNT 256
static sysEvent_t events[EVENT_COUNT];
static unsigned head, tail;

void Sys_QueEvent(int time, sysEventType_t type, int value, int value2,
                  int length, void *ptr)
{
    sysEvent_t *ev = &events[head % EVENT_COUNT];
    if (head - tail == EVENT_COUNT) {
        if (ev->evPtr)
            Z_Free(ev->evPtr);
        tail++;
    }
    *ev = (sysEvent_t){ time ? time : Sys_Milliseconds(), type, value,
                        value2, length, ptr };
    head++;
}

sysEvent_t Sys_GetEvent(void)
{
    if (head == tail) {
        Sys_SendKeyEvents();
        IN_Frame();
    }
    if (head != tail)
        return events[tail++ % EVENT_COUNT];
    return (sysEvent_t){ .evTime = Sys_Milliseconds(), .evType = SE_NONE };
}

char *Sys_Cwd(void)
{
    static char path[MAX_OSPATH];
    return getcwd(path, sizeof(path)) ? path : ".";
}

char *Sys_DefaultCDPath(void) { return ""; }
char *Sys_DefaultInstallPath(void) { return Sys_Cwd(); }
char *Sys_DefaultHomePath(void) { return Sys_Cwd(); }
void Sys_Mkdir(const char *path) { mkdir(path, 0777); }

#define FILE_LIMIT 4095
// Only wildcard searches descend into subdirectories. Return relative names.
static void list_files(const char *directory, const char *prefix, const char *ext,
                       char *filter, qboolean dirs, char **list, int *count)
{
    DIR *dir = opendir(directory);
    if (!dir)
        return;
    struct dirent *entry;
    size_t suffix = strlen(ext);
    while (*count < FILE_LIMIT && (entry = readdir(dir))) {
        char path[MAX_OSPATH], relative[MAX_OSPATH];
        struct stat st;
        const char *name = entry->d_name;
        if (!strcmp(name, ".") || !strcmp(name, ".."))
            continue;
        if (snprintf(path, sizeof(path), "%s/%s", directory, name) >= (int)sizeof(path)
            || lstat(path, &st) != 0)
            continue;
        if (filter) {
            if (snprintf(relative, sizeof(relative), "%s%s%s", prefix,
                         *prefix ? "/" : "", name) >= (int)sizeof(relative))
                continue;
            if (S_ISDIR(st.st_mode))
                list_files(path, relative, ext, filter, dirs, list, count);
            if (*count < FILE_LIMIT && Com_FilterPath(filter, relative, qfalse))
                list[(*count)++] = CopyString(relative);
        } else {
            size_t len = strlen(name);
            if (S_ISDIR(st.st_mode) == dirs && len >= suffix &&
                !Q_stricmp(name + len - suffix, ext))
                list[(*count)++] = CopyString(name);
        }
    }
    closedir(dir);
}

char **Sys_ListFiles(const char *directory, const char *extension, char *filter,
                     int *numfiles, qboolean wantsubs)
{
    if (!extension)
        extension = "";
    if (!strcmp(extension, "/")) {
        extension = "";
        wantsubs = qtrue;
    }
    char **list = Z_Malloc((FILE_LIMIT + 1) * sizeof(*list));
    *numfiles = 0;
    list_files(directory, "", extension, filter, wantsubs, list, numfiles);
    if (!*numfiles) {
        Z_Free(list);
        return NULL;
    }
    list[*numfiles] = NULL;
    return list;
}

void Sys_FreeFileList(char **list)
{
    if (!list)
        return;
    int i;
    for (i = 0; list[i]; ++i)
        Z_Free(list[i]);
    Z_Free(list);
}

void Sys_BeginStreamedFile(fileHandle_t f, int ahead) {}
void Sys_EndStreamedFile(fileHandle_t f) {}
int Sys_StreamedRead(void *buffer, int size, int count, fileHandle_t f)
{
    return FS_Read(buffer, size * count, f);
}
void Sys_StreamSeek(fileHandle_t f, int offset, int origin) { FS_Seek(f, offset, origin); }

void *Sys_LoadDll(const char *name, char *path, int (**entry)(int, ...),
                  int (*syscall)(int, ...)) { return NULL; }
void Sys_UnloadDll(void *handle) {}

// The engine handles localhost loopback before reaching these hooks.
void NET_Init(void) {}
void NET_Shutdown(void) {}
void NET_Restart(void) {}
void NET_Config(qboolean enabled) {}
void NET_Sleep(int ms) { if (ms > 0) usleep(ms * 1000); }
void Sys_SendPacket(int len, const void *data, netadr_t to) {}
qboolean Sys_StringToAdr(const char *s, netadr_t *a) { return qfalse; }
qboolean Sys_IsLANAddress(netadr_t a) { return a.type == NA_LOOPBACK; }
void Sys_ShowIP(void) {}

qboolean SNDDMA_Init(void) { return qfalse; }
int SNDDMA_GetDMAPos(void) { return 0; }
void SNDDMA_BeginPainting(void) {}
void SNDDMA_Submit(void) {}
void SNDDMA_Shutdown(void) {}

void Com_Memcpy(void *d, const void *s, size_t n) { memcpy(d, s, n); }
void Com_Memset(void *d, int val, size_t n) { memset(d, val, n); }
void Snd_Memset(void *d, int val, size_t n) { memset(d, val, n); }
long Q_ftol(float f) { return (long)f; }
void Sys_SnapVector(float *v)
{
    int i;
    for (i = 0; i < 3; ++i)
        v[i] = rintf(v[i]);
}

// The main thread can block in filesystem or GPU calls. Keep the deadline
// independent of the frame loop and leave a second for process teardown.
static void *benchmark_watchdog(void *unused)
{
    int remaining;
    while ((remaining = 29000 - Sys_Milliseconds()) > 0)
        usleep(remaining * 1000);
    kill(getpid(), SIGKILL);
    return NULL;
}

int main(int argc, char **argv)
{
    size_t size = 1;
    int i;
    for (i = 1; i < argc; ++i)
        size += strlen(argv[i]) + 1;
    char *cmd = malloc(size);
    if (!cmd)
        Sys_Error("Unable to allocate command line");
    cmd[0] = 0;
    for (i = 1; i < argc; ++i) {
        if (i > 1)
            strcat(cmd, " ");
        strcat(cmd, argv[i]);
    }
    // The engine retains pointers into the command line for startup commands.
    Sys_Milliseconds(); // Start the wall clock before game initialization.
    int benchmark = 0;
    for (i = 1; i + 2 < argc; ++i)
        if (!Q_stricmp(argv[i], "+set") && !Q_stricmp(argv[i + 1], "timedemo"))
            benchmark = atoi(argv[i + 2]) != 0;
    if (benchmark) {
        pthread_t watchdog;
        if (pthread_create(&watchdog, NULL, benchmark_watchdog, NULL))
            Sys_Error("Cannot start timedemo watchdog");
        pthread_detach(watchdog);
    }
    Com_Init(cmd);
    NET_Init();

    for (;;) {
        Com_Frame();
        if (benchmark) {
            int now = Sys_Milliseconds();
            int elapsed = now - clc.timeDemoStart;
            // Leave room for startup and shutdown inside the external watchdog.
            if (now >= 25000 || (clc.timeDemoStart && elapsed >= 20000)) {
                if (!clc.demoplaying || !clc.timeDemoStart || !clc.timeDemoFrames || elapsed <= 0)
                    Sys_Error("Timedemo budget expired before playback");
                Com_Printf("Timedemo sample: %d frames, %.3f seconds: %.1f fps\n",
                           clc.timeDemoFrames, elapsed / 1000.0, clc.timeDemoFrames * 1000.0 / elapsed);
                Com_Quit_f();
            }
        }
    }
}
