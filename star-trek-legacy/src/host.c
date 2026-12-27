// Linux i386 host for the USA retail executable and its private runtime DLLs.
#define _GNU_SOURCE
#include <asm/ldt.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <malloc.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/ucontext.h>
#include <time.h>
#include <unistd.h>

typedef uint32_t U;
typedef uint16_t W;
typedef uint64_t Q;
#define WIN __attribute__((stdcall, force_align_arg_pointer))
#define COUNT(x) (sizeof(x) / sizeof((x)[0]))
#define API(name, words) case id_##name
#define STR(x) ((char *)(x))
#define PTR(x) ((void *)(x))
#define WORD(x) (*(U *)(x))
#define LOG(...) fprintf(stderr, __VA_ARGS__)
struct Module {
    const char *name;
    U base, size, entry;
};
struct Section {
    U base, size, flags;
};
struct Binding {
    U slot, target;
};
struct Symbol {
    const char *dll, *name;
    U code, thunk;
};
struct MissionExport {
    U base;
    const char *name;
    U address;
};
#include "bindings.h"

static int trace;
static U wndProc;
static __thread U lastError, tls[1024], teb[1024];
static U tlsCount = 1;
static const char command[] = "C:\\Legacy.exe";
static char commandLine[96];
static W wideCommand[96];

static void fatal(const char *why) {
    perror(why);
    _exit(2);
}
static void crash(int sig, siginfo_t *info, void *ctx) {
    greg_t *r = ((ucontext_t *)ctx)->uc_mcontext.gregs;
    LOG("Legacy signal %d at %08x address %p eax=%x ecx=%x edx=%x esp=%x\n", sig, r[REG_EIP], info->si_addr,
        r[REG_EAX], r[REG_ECX], r[REG_EDX], r[REG_ESP]);
    _exit(128 + sig);
}
static void setupThread(void) {
    teb[0] = ~0u;
    pthread_attr_t attr;
    void *base;
    size_t size;
    if (pthread_getattr_np(pthread_self(), &attr) || pthread_attr_getstack(&attr, &base, &size))
        fatal("stack");
    pthread_attr_destroy(&attr);
    teb[1] = (U)base + size;
    teb[2] = (U)base;
    teb[6] = (U)teb;
    teb[8] = getpid();
    teb[9] = syscall(SYS_gettid);
    struct user_desc desc = {
        .entry_number = -1, .base_addr = (U)teb, .limit = 4095, .seg_32bit = 1, .useable = 1};
    if (syscall(SYS_set_thread_area, &desc))
        fatal("set_thread_area");
    W fs = desc.entry_number * 8 + 3;
    __asm__ volatile("mov %0,%%fs" ::"r"(fs));
}
static Q usec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (Q)ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
}
static U WIN create9(U version);
static U missionLoad(U index);
static unsigned moduleRefs[COUNT(modules)];
static U freeLibrary(U base);
static U module(const char *name, int loadLibrary) {
    if (!name)
        return 0x400000;
    if (strrchr(name, 92))
        name = strrchr(name, 92) + 1;
    if (!strcasecmp(name, "d3d9.dll"))
        return 0x60900000;
    if (trace > 1)
        LOG("Module %s\n", name);
    for (U i = 0; i < COUNT(modules); ++i)
        if (!strcasecmp(name, modules[i].name))
            return i <= exeIndex   ? modules[i].base
                   : loadLibrary   ? missionLoad(i)
                   : moduleRefs[i] ? modules[i].base
                                   : 0;
    for (U i = 0; i < COUNT(symbols); ++i)
        if (!strcasecmp(name, symbols[i].dll))
            return 0x60000000 + i;
    return 0;
}
static U lengthW(const W *s) {
    U n = 0;
    while (s[n])
        n++;
    return n;
}
static char *narrow(const W *w) {
    static __thread char text[4][1024];
    static __thread unsigned index;
    if (!w)
        return NULL;
    char *s = text[index++ % 4];
    U i = 0;
    for (; i < 1023 && w[i]; i++)
        s[i] = w[i] < 128 ? w[i] : '?';
    s[i] = 0;
    return s;
}
static U convert(U src, U size, U dst, U capacity, int wide) {
    if (size == ~0u)
        size = (wide ? strlen(STR(src)) : lengthW(PTR(src))) + 1;
    if (!dst || !capacity)
        return size;
    if (capacity < size) {
        lastError = 122;
        return 0;
    }
    for (U i = 0; i < size; i++) {
        if (wide)
            ((W *)dst)[i] = ((unsigned char *)src)[i];
        else
            STR(dst)[i] = ((W *)src)[i];
    }
    return size;
}
static U lookup(U handle, const char *name) {
    if ((U)name < 65536)
        return 0;
    for (U i = 0; i < COUNT(missionExports); i++)
        if (missionExports[i].base == handle && !strcmp(name, missionExports[i].name)) {
            if (trace)
                LOG("Mission %x %s\n", handle, name);
            return missionExports[i].address;
        }
    if (handle == 0x60900000 && !strcmp(name, "Direct3DCreate9"))
        return (U)create9;
    if (trace > 1)
        LOG("Lookup %s\n", name);
    for (U i = 0; i < COUNT(symbols); i++)
        if (!strcmp(name, symbols[i].name) && module(symbols[i].dll, 0) == handle)
            return symbols[i].thunk;
    return 0;
}

#include "files.h"
#include "sync.h"
#include "bridge.h"
#include "graphics.h"
#include "sound.h"
U platform(U index, U *r) {
    const struct Symbol *sym = symbols + index;
    U a = r[1], b = r[2], c = r[3], d = r[4], e = r[5], f = r[6];
    if (trace > 1)
        LOG("%08x %s %x %x %x %x\n", r[0], sym->name, a, b, c, d);
    switch (sym->code) {
#include "system.inc"
#include "mmio.inc"
#include "window.inc"
        API(GetVersion, 0) : return 0x0a280105;
        API(GetVersionExW, 1) : API(GetVersionExA, 1) : if (WORD(a) < 20) return 0;
        memset(PTR(a + 4), 0, WORD(a) - 4);
        memcpy(PTR(a + 4), (U[]){5, 1, 2600, 2}, 16);
        return 1;
        API(GetStartupInfoA, 1) : memset(PTR(a), 0, 68);
        WORD(a) = 68;
        return 0;
        API(GetModuleHandleA, 1)
            : API(LoadLibraryA, 1) : return module(STR(a), sym->code == id_LoadLibraryA);
        API(GetModuleHandleW, 1)
            : API(LoadLibraryW, 1) : return module(narrow(PTR(a)), sym->code == id_LoadLibraryW);
        API(GetProcAddress, 2) : return lookup(a, STR(b));
        API(GetCommandLineA, 0) : return (U)commandLine;
        API(GetCommandLineW, 0) : return (U)wideCommand;
        API(GetModuleFileNameA, 3) : return snprintf(PTR(b), c, "%s", command);
        API(GetModuleFileNameW, 3) : return convert((U)command, ~0u, b, c, 1) ? strlen(command) : 0;
        API(GetEnvironmentStringsW, 0) : return (U)u"PATH=C:\\\0";
        API(GetEnvironmentStrings, 0) : return (U) "PATH=C:\\\0";
        API(GetEnvironmentVariableA, 3) : lastError = 203;
        return 0;
        API(FreeEnvironmentStringsA, 1)
            : API(FreeEnvironmentStringsW, 1) : API(DisableThreadLibraryCalls, 1) : return 1;
        API(FreeLibrary, 1) : return freeLibrary(a);
        API(GetStdHandle, 1) : return 0;
        API(GetFileType, 1) : return 2;
        API(GetACP, 0) : API(GetOEMCP, 0) : return 1252;
        API(GetCPInfo, 2) : memset(PTR(b), 0, 20);
        WORD(b) = 1;
        return 1;
        API(MultiByteToWideChar, 6) : return convert(c, d, e, f, 1);
        API(WideCharToMultiByte, 8) : return convert(c, d, e, f, 0);
        API(GetStringTypeW, 4) : memset(PTR(d), 0, 2 * c);
        return 1;
        API(GetStringTypeA, 5) : memset(PTR(e), 0, 2 * d);
        return 1;
        API(lstrlenW, 1) : return lengthW(PTR(a));
        API(GetTickCount, 0) : API(timeGetTime, 0) : return usec() / 1000;
        API(QueryPerformanceCounter, 1) : *(Q *)a = usec();
        return 1;
        API(QueryPerformanceFrequency, 1) : *(Q *)a = 1000000;
        return 1;
        API(GetSystemTimeAsFileTime, 1) : *(Q *)a = (time(NULL) + 11644473600ULL) * 10000000ULL;
        return 0;
        API(GetCurrentProcessId, 0) : return getpid();
        API(GetCurrentThreadId, 0) : return syscall(SYS_gettid);
        API(GetCurrentProcess, 0) : return ~0u;
        API(GetCurrentThread, 0) : return -2;
        API(GetLastError, 0) : return lastError;
        API(SetLastError, 1) : lastError = a;
        return 0;
        API(TlsAlloc, 0) : return tlsCount < 1024 ? __sync_fetch_and_add(&tlsCount, 1) : ~0u;
        API(TlsFree, 1) : if (a >= 1024) return 0;
        tls[a] = 0;
        return 1;
        API(TlsSetValue, 2) : if (a >= 1024) return 0;
        tls[a] = b;
        return 1;
        API(TlsGetValue, 1) : lastError = 0;
        return a < 1024 ? tls[a] : 0;
        API(InterlockedIncrement, 1) : return __sync_add_and_fetch((U *)a, 1);
        API(InterlockedDecrement, 1) : return __sync_sub_and_fetch((U *)a, 1);
        API(InitializeCriticalSection, 1) : {
            pthread_mutexattr_t attr;
            pthread_mutexattr_init(&attr);
            pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
            pthread_mutex_init(PTR(a), &attr);
            pthread_mutexattr_destroy(&attr);
            return 1;
        }
        API(EnterCriticalSection, 1) : return pthread_mutex_lock(PTR(a));
        API(LeaveCriticalSection, 1) : return pthread_mutex_unlock(PTR(a));
        API(DeleteCriticalSection, 1) : return pthread_mutex_destroy(PTR(a));
        API(HeapCreate, 3) : API(GetProcessHeap, 0) : return 5;
        API(HeapDestroy, 1) : return 1;
        API(HeapAlloc, 3) : return (U)((b & 8) ? calloc(1, c) : malloc(c));
        API(HeapFree, 3) : free(PTR(c));
        return 1;
        API(HeapSize, 3) : return malloc_usable_size(PTR(c));
        API(HeapReAlloc, 4) : return (U)realloc(PTR(c), d);
        API(VirtualAlloc, 4) : {
            if (a && !(c & 0x2000))
                return a;
            void *p = mmap(PTR(a), b, PROT_READ | PROT_WRITE,
                           MAP_PRIVATE | MAP_ANONYMOUS | (a ? MAP_FIXED_NOREPLACE : 0), -1, 0);
            return p == MAP_FAILED ? 0 : (U)p;
        }
        API(VirtualFree, 3) : if (c == 0x4000 && b) madvise(PTR(a), b, MADV_DONTNEED);
        return 1;
        API(OutputDebugStringA, 1) : LOG("%s", STR(a));
        return 0;
        API(MessageBoxA, 4) : LOG("%s | %s\n", STR(c), STR(b));
        return 1;
        API(MessageBoxW, 4) : LOG("%s | %s\n", narrow(PTR(c)), narrow(PTR(b)));
        return 1;
        API(Sleep, 1) : usleep(a * 1000);
        return 0;
        API(ExitProcess, 1) : API(TerminateProcess, 2) : if (!check && frames) _exit(a);
        LOG("Process exited before menu validation\n");
        _exit(4);
    default:
        LOG("Unsupported %s!%s called from %08x\n", sym->dll, sym->name, r[0]);
        _exit(3);
    }
}

static void load(void) {
    for (U i = 0; i < COUNT(modules); ++i) {
        const struct Module *m = modules + i;
        char path[128];
        snprintf(path, sizeof(path), "../build/%s.map", m->name);
        int fd = open(path, O_RDONLY);
        if (fd < 0 || mmap(PTR(m->base), m->size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_FIXED_NOREPLACE,
                           fd, 0) == MAP_FAILED)
            fatal(path);
        close(fd);
    }
    for (U i = 0; i < COUNT(bindings); ++i)
        WORD(bindings[i].slot) = bindings[i].target;
    for (U i = 0; i < COUNT(sections); ++i) {
        const struct Section *s = sections + i;
        int prot = PROT_READ;
        if (s->flags & 0x20000000)
            prot |= PROT_EXEC;
        if (s->flags & 0x80000000)
            prot |= PROT_WRITE;
        if (mprotect(PTR(s->base), s->size, prot))
            fatal("section");
    }
}
__asm__(".global _start\n_start: xor %ebp,%ebp; pop %esi; mov %esp,%ecx; and $-16,%esp; push %eax; push "
        "%esp; push %edx; push $0; push $0; push %ecx; push %esi; push $main; call __libc_start_main; hlt");
int main(int argc, char **argv) {
    trace = getenv("STL_VERBOSE") ? 2 : argc > 1 && !strcmp(argv[1], "trace");
    check = argc > 1 && strcmp(argv[1], "run");
    silent = getenv("STL_SILENT") != NULL;
    if (getenv("STL_1080P")) {
        width = viewport[2] = 1920;
        height = viewport[3] = 1080;
    }
    snprintf(commandLine, sizeof(commandLine), "%s%s%s", command, width == 1920 ? " -res 1920 1080" : "",
             silent ? " -noMusic -nods" : "");
    convert((U)commandLine, ~0u, (U)wideCommand, COUNT(wideCommand), 1);
    if (check)
        alarm(180);
    struct sigaction sa = {.sa_sigaction = crash, .sa_flags = SA_SIGINFO};
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGILL, &sa, NULL);
    sigaction(SIGFPE, &sa, NULL);
    setupThread();
    load();
    catalog();
    if (!check)
        initSaves();
    LOG("Star Trek Legacy USA 1.0 | Linux i386 | %u import slots\n", COUNT(bindings));
    for (U i = 0; i < exeIndex; ++i) {
        const struct Module *m = modules + i;
        LOG("Initializing %s\n", m->name);
        if (!((U(WIN *)(U, U, U))m->entry)(m->base, 1, 0))
            return 2;
    }

    LOG("Starting Legacy.exe\n");
    return ((int (*)(void))modules[exeIndex].entry)();
}

// The rule DLL imports the corresponding script. Keep both alive until the
// engine unloads them, then restore private data pages for a mission restart.
static U dependency[COUNT(modules)];
static U freeLibrary(U base) {
    for (U i = exeIndex + 1; i < COUNT(modules); ++i) {
        const struct Module *m = modules + i;
        if (m->base != base)
            continue;
        if (!moduleRefs[i])
            return 0;
        if (--moduleRefs[i])
            return 1;
        ((U(WIN *)(U, U, U))m->entry)(base, 0, 0);
        for (U j = 0; j < COUNT(sections); ++j) {
            const struct Section *s = sections + j;
            if (s->base - base < m->size && (s->flags & 0x80000000)) {
                if (madvise(PTR(s->base), s->size, MADV_DONTNEED))
                    fatal("mission reset");
                for (U k = 0; k < COUNT(bindings); ++k)
                    if (bindings[k].slot - s->base < s->size)
                        WORD(bindings[k].slot) = bindings[k].target;
            }
        }
        if (dependency[i])
            freeLibrary(dependency[i]);
        dependency[i] = 0;
        break;
    }
    return 1;
}
static U missionLoad(U index) {
    const struct Module *m = modules + index;
    if (moduleRefs[index]++)
        return m->base;
    if (strstr(m->name, ".drl")) {
        char name[96];
        snprintf(name, sizeof(name), "%s", m->name);
        strcpy(name + strlen(name) - 5, "s.dsl");
        dependency[index] = module(name, 1);
        if (!dependency[index]) {
            moduleRefs[index] = 0;
            return 0;
        }
    }
    LOG("Initializing %s\n", m->name);
    if (!((U(WIN *)(U, U, U))m->entry)(m->base, 1, 0)) {
        moduleRefs[index] = 0;
        if (dependency[index])
            freeLibrary(dependency[index]);
        return 0;
    }
    return m->base;
}
