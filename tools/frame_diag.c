/* LegoMovieDiag: frame-time diagnostics (temporary tool, not part of the mod).
 * Hooks IDirect3DDevice9::Present (vtable) to time frames. A watchdog thread samples the thread that presents
 * (SuspendThread + GetThreadContext) every 2 ms while the current frame is older than 25 ms, and logs, per long
 * frame, its length and the most frequent code locations (eip module/offset + first game return addresses). */
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdarg.h>

static FILE *g_log;
static CRITICAL_SECTION g_cs;
static void Log(const char *fmt, ...)
{
    va_list ap;
    if (!g_log) return;
    EnterCriticalSection(&g_cs);
    va_start(ap, fmt); vfprintf(g_log, fmt, ap); va_end(ap);
    fputc('\n', g_log); fflush(g_log);
    LeaveCriticalSection(&g_cs);
}
static int Write(uintptr_t a, const void *b, size_t n)
{
    DWORD o;
    if (!VirtualProtect((void *)a, n, PAGE_EXECUTE_READWRITE, &o)) return 0;
    memcpy((void *)a, b, n); VirtualProtect((void *)a, n, o, &o); return 1;
}

typedef HRESULT (WINAPI *CreateDeviceFn)(void *, UINT, DWORD, HWND, DWORD, void *, void **);
typedef HRESULT (WINAPI *PresentFn)(void *, const RECT *, const RECT *, HWND, const void *);
static CreateDeviceFn g_create;
static PresentFn g_present;
static volatile LONGLONG g_frame_start;      /* QPC of the last Present return */
static volatile DWORD g_main_tid;
static LARGE_INTEGER g_fq;
static volatile LONG g_frames;

static double MsSince(LONGLONG t) { LARGE_INTEGER n; QueryPerformanceCounter(&n); return (double)(n.QuadPart - t) * 1000.0 / g_fq.QuadPart; }

static HRESULT WINAPI HookPresent(void *d, const RECT *a, const RECT *b, HWND w, const void *r)
{
    HRESULT hr = g_present(d, a, b, w, r);
    LARGE_INTEGER n;
    QueryPerformanceCounter(&n);
    g_main_tid = GetCurrentThreadId();
    g_frame_start = n.QuadPart;
    InterlockedIncrement(&g_frames);
    return hr;
}
static void HookVt(void *obj, int i, void *hook, void **orig)
{
    void **slot = &(*(void ***)obj)[i];
    if (*slot == hook) return;
    *orig = *slot; Write((uintptr_t)slot, &hook, sizeof hook);
}
static HRESULT WINAPI HookCreate(void *d3d, UINT ad, DWORD t, HWND f, DWORD bh, void *pp, void **dev)
{
    HRESULT hr = g_create(d3d, ad, t, f, bh, pp, dev);
    if (SUCCEEDED(hr) && dev && *dev) HookVt(*dev, 17, (void *)HookPresent, (void **)&g_present);
    return hr;
}

/* location key: module-relative eip + first 3 exe returns */
typedef struct { char key[200]; int n; } Loc;

static void Where(uintptr_t a, char *out, size_t n)
{
    HMODULE m = NULL;
    char name[MAX_PATH] = "?", *s;
    if (a >= 0x401000 && a < 0x104a000) { snprintf(out, n, "exe:%06lx", (unsigned long)a); return; }
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)a, &m) && m) {
        GetModuleFileNameA(m, name, sizeof name);
        s = strrchr(name, '\\');
        snprintf(out, n, "%s+%lx", s ? s + 1 : name, (unsigned long)(a - (uintptr_t)m));
    } else snprintf(out, n, "?%08lx", (unsigned long)a);
}

static DWORD WINAPI Watchdog(void *arg)
{
    Loc locs[64]; int nloc = 0, samples = 0;
    LONGLONG cur = 0;
    double longest = 0;
    (void)arg;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    for (;;) {
        LONGLONG fs = g_frame_start;
        double age;
        Sleep(1);
        if (!fs || !g_main_tid) continue;
        if (fs != cur) {                                   /* a new frame started: report the previous long one */
            if (samples) {
                LARGE_INTEGER n; QueryPerformanceCounter(&n);
                Log("LONG FRAME %.0f ms (frame %ld), %d samples:", (double)(fs - cur) * 1000.0 / g_fq.QuadPart,
                    g_frames, samples);
                for (int k = 0; k < 6; k++) {               /* top locations */
                    int best = -1;
                    for (int i = 0; i < nloc; i++) if (locs[i].n > 0 && (best < 0 || locs[i].n > locs[best].n)) best = i;
                    if (best < 0) break;
                    Log("   %3d  %s", locs[best].n, locs[best].key);
                    locs[best].n = -locs[best].n;
                }
            }
            cur = fs; nloc = 0; samples = 0; longest = 0;
            continue;
        }
        age = MsSince(fs);
        if (age < 25.0 || samples >= 400) continue;
        {
            HANDLE th = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, g_main_tid);
            CONTEXT c; char key[200]; int len;
            if (!th) continue;
            c.ContextFlags = CONTEXT_CONTROL;
            if (SuspendThread(th) != (DWORD)-1) {
                /* while the thread is suspended: only copy raw values (no loader, heap or CRT calls: the
                 * suspended thread may hold their locks) */
                DWORD eip = 0, rets[8]; int nr = 0, ok = 0;
                if (GetThreadContext(th, &c)) {
                    DWORD *sp = (DWORD *)c.Esp;
                    MEMORY_BASIC_INFORMATION mi;
                    eip = c.Eip; ok = 1;
                    if (VirtualQuery(sp, &mi, sizeof mi) && mi.State == MEM_COMMIT) {
                        DWORD *end = (DWORD *)((char *)mi.BaseAddress + mi.RegionSize);
                        for (DWORD *q = sp; q < end && q < sp + 4096 && nr < 8; q++)
                            if (*q >= 0x401000 && *q < 0x104a000) rets[nr++] = *q;
                    }
                }
                ResumeThread(th);
                if (ok) {
                    char w[64];
                    Where(eip, w, sizeof w);
                    len = snprintf(key, sizeof key, "%s |", w);
                    for (int i = 0; i < nr; i++) len += snprintf(key + len, sizeof key - len, " %06lx", rets[i]);
                    samples++;
                    {
                        int i;
                        for (i = 0; i < nloc && strcmp(locs[i].key, key); i++);
                        if (i == nloc && nloc < 64) { strcpy(locs[nloc].key, key); locs[nloc].n = 0; nloc++; }
                        if (i < nloc) locs[i].n++;
                    }
                }
            }
            CloseHandle(th);
            if (age > longest) longest = age;
        }
    }
    return 0;
}

static DWORD WINAPI Init(void *arg)
{
    typedef void *(WINAPI *C9)(UINT);
    HMODULE d = LoadLibraryA("d3d9.dll");
    C9 c = d ? (C9)(void *)GetProcAddress(d, "Direct3DCreate9") : NULL;
    void *o = c ? c(32) : NULL;
    (void)arg;
    if (!o) { Log("Direct3DCreate9 failed"); return 0; }
    HookVt(o, 16, (void *)HookCreate, (void **)&g_create);
    ((ULONG (WINAPI *)(void *))(*(void ***)o)[2])(o);
    Log("hooks on; long frame = 25 ms or more");
    CloseHandle(CreateThread(NULL, 0, Watchdog, NULL, 0, NULL));
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD r, LPVOID x)
{
    char p[MAX_PATH], *s;
    (void)x;
    if (r != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(inst);
    InitializeCriticalSection(&g_cs);
    QueryPerformanceFrequency(&g_fq);
    GetModuleFileNameA(inst, p, MAX_PATH); s = strrchr(p, '\\'); if (s) *s = 0;
    strcat(p, "\\LegoMovieDiag.log");
    g_log = fopen(p, "w");
    Log("LegoMovieDiag");
    CloseHandle(CreateThread(NULL, 0, Init, NULL, 0, NULL));
    return TRUE;
}
