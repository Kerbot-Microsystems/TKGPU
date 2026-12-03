#include "TKGPUWinDpi.H"
#include "../../display/TKGPUDisplayScale.H"
#include <string.h>

#ifndef TKGPU_LEGACY_WINDOWS
typedef HANDLE tg_dpi_ctx;
#define TG_DPI_CTX_UNAWARE              ((tg_dpi_ctx)(LONG_PTR)-1)
#define TG_DPI_CTX_SYSTEM_AWARE         ((tg_dpi_ctx)(LONG_PTR)-2)
#define TG_DPI_CTX_PER_MONITOR_AWARE    ((tg_dpi_ctx)(LONG_PTR)-3)
#define TG_DPI_CTX_PER_MONITOR_AWARE_V2 ((tg_dpi_ctx)(LONG_PTR)-4)

typedef BOOL (WINAPI *fn_set_process_dpi_ctx)(tg_dpi_ctx);
typedef tg_dpi_ctx (WINAPI *fn_get_thread_dpi_ctx)(void);
typedef BOOL (WINAPI *fn_are_dpi_ctx_equal)(tg_dpi_ctx, tg_dpi_ctx);
typedef int (WINAPI *fn_get_awareness_from_ctx)(tg_dpi_ctx);
typedef BOOL (WINAPI *fn_set_process_dpi_aware)(void);
typedef UINT (WINAPI *fn_get_dpi_for_window)(HWND);
typedef BOOL (WINAPI *fn_adjust_rect_for_dpi)(LPRECT, DWORD, BOOL, DWORD, UINT);
typedef int (WINAPI *fn_get_metrics_for_dpi)(int, UINT);
typedef BOOL (WINAPI *fn_enable_nc_dpi_scaling)(HWND);
typedef HRESULT (WINAPI *fn_set_process_dpi_awareness)(int);
typedef HRESULT (WINAPI *fn_get_dpi_for_monitor)(HMONITOR, int, UINT *, UINT *);

static volatile LONG g_win_dpi_state = 0;
static fn_get_dpi_for_window g_get_dpi_for_window = NULL;
static fn_adjust_rect_for_dpi g_adjust_rect_for_dpi = NULL;
static fn_get_metrics_for_dpi g_get_metrics_for_dpi = NULL;
static fn_enable_nc_dpi_scaling g_enable_nc_dpi_scaling = NULL;
static fn_get_dpi_for_monitor g_get_dpi_for_monitor = NULL;
static fn_get_thread_dpi_ctx g_get_thread_dpi_ctx = NULL;
static fn_are_dpi_ctx_equal g_are_dpi_ctx_equal = NULL;
static fn_get_awareness_from_ctx g_get_awareness_from_ctx = NULL;
static int g_configured_mode = 0; /* 0=unaware, 1=system, 2=per-monitor, 3=per-monitor-v2 */

static HMODULE load_system_shcore(void) {
    WCHAR path[MAX_PATH];
    UINT n = GetSystemDirectoryW(path, MAX_PATH);
    const WCHAR tail[] = L"\\shcore.dll";
    if(!n || n >= MAX_PATH || n + (sizeof tail / sizeof tail[0]) > MAX_PATH) return NULL;
    for(size_t k = 0; k < sizeof tail / sizeof tail[0]; k++) path[n + k] = tail[k];
    return LoadLibraryW(path);
}

static int eq_ci(const char *a, const char *b) {
    while(*a && *b) {
        char ca = *a >= 'A' && *a <= 'Z' ? (char)(*a - 'A' + 'a') : *a;
        char cb = *b >= 'A' && *b <= 'Z' ? (char)(*b - 'A' + 'a') : *b;
        if(ca != cb) return 0;
        a++; b++;
    }
    return *a == 0 && *b == 0;
}

void tg_win_dpi_init(void) {
    if(InterlockedCompareExchange(&g_win_dpi_state, 1, 0) == 0) {
        HMODULE user32 = GetModuleHandleA("user32.dll");
        if(user32) {
            g_get_dpi_for_window = (fn_get_dpi_for_window)(void *)GetProcAddress(user32, "GetDpiForWindow");
            g_adjust_rect_for_dpi = (fn_adjust_rect_for_dpi)(void *)GetProcAddress(user32, "AdjustWindowRectExForDpi");
            g_get_metrics_for_dpi = (fn_get_metrics_for_dpi)(void *)GetProcAddress(user32, "GetSystemMetricsForDpi");
            g_enable_nc_dpi_scaling = (fn_enable_nc_dpi_scaling)(void *)GetProcAddress(user32, "EnableNonClientDpiScaling");
            g_get_thread_dpi_ctx = (fn_get_thread_dpi_ctx)(void *)GetProcAddress(user32, "GetThreadDpiAwarenessContext");
            g_are_dpi_ctx_equal = (fn_are_dpi_ctx_equal)(void *)GetProcAddress(user32, "AreDpiAwarenessContextsEqual");
            g_get_awareness_from_ctx = (fn_get_awareness_from_ctx)(void *)GetProcAddress(user32, "GetAwarenessFromDpiAwarenessContext");
        }
        HMODULE shcore = load_system_shcore();
        if(shcore) {
            g_get_dpi_for_monitor = (fn_get_dpi_for_monitor)(void *)GetProcAddress(shcore, "GetDpiForMonitor");
        }

        char mode_env[32] = "";
        DWORD env_n = GetEnvironmentVariableA("TKGPU_DPI_AWARENESS", mode_env, sizeof mode_env);
        int opt_out = (env_n > 0 && env_n < sizeof mode_env) &&
            (eq_ci(mode_env, "0") || eq_ci(mode_env, "off") || eq_ci(mode_env, "unaware") || eq_ci(mode_env, "none"));
        int force_system = (env_n > 0 && env_n < sizeof mode_env) && eq_ci(mode_env, "system");

        if(!opt_out) {
            fn_set_process_dpi_ctx set_ctx = user32 ?
                (fn_set_process_dpi_ctx)(void *)GetProcAddress(user32, "SetProcessDpiAwarenessContext") : NULL;
            fn_set_process_dpi_awareness set_shcore = shcore ?
                (fn_set_process_dpi_awareness)(void *)GetProcAddress(shcore, "SetProcessDpiAwareness") : NULL;
            fn_set_process_dpi_aware set_legacy = user32 ?
                (fn_set_process_dpi_aware)(void *)GetProcAddress(user32, "SetProcessDPIAware") : NULL;

            if(force_system) {
                if(set_ctx && set_ctx(TG_DPI_CTX_SYSTEM_AWARE)) g_configured_mode = 1;
                else if(set_shcore && SUCCEEDED(set_shcore(1))) g_configured_mode = 1;
                else if(set_legacy && set_legacy()) g_configured_mode = 1;
            } else {
                if(set_ctx && set_ctx(TG_DPI_CTX_PER_MONITOR_AWARE_V2)) g_configured_mode = 3;
                else if(set_ctx && set_ctx(TG_DPI_CTX_PER_MONITOR_AWARE)) g_configured_mode = 2;
                else if(set_shcore && SUCCEEDED(set_shcore(2))) g_configured_mode = 2;
                else if(set_legacy && set_legacy()) g_configured_mode = 1;
            }
        }
        InterlockedExchange(&g_win_dpi_state, 2);
    } else {
        while(InterlockedCompareExchange(&g_win_dpi_state, 2, 2) != 2) Sleep(0);
    }
}

const char *tg_win_dpi_awareness_name(void) {
    tg_win_dpi_init();
    if(g_get_thread_dpi_ctx) {
        tg_dpi_ctx ctx = g_get_thread_dpi_ctx();
        if(g_are_dpi_ctx_equal) {
            if(g_are_dpi_ctx_equal(ctx, TG_DPI_CTX_PER_MONITOR_AWARE_V2)) return "per-monitor-v2";
            if(g_are_dpi_ctx_equal(ctx, TG_DPI_CTX_PER_MONITOR_AWARE)) return "per-monitor";
            if(g_are_dpi_ctx_equal(ctx, TG_DPI_CTX_SYSTEM_AWARE)) return "system";
            if(g_are_dpi_ctx_equal(ctx, TG_DPI_CTX_UNAWARE)) return "unaware";
        }
        if(g_get_awareness_from_ctx) {
            int level = g_get_awareness_from_ctx(ctx);
            if(level == 2) return "per-monitor";
            if(level == 1) return "system";
            if(level == 0) return "unaware";
        }
    }
    if(g_configured_mode == 3) return "per-monitor-v2";
    if(g_configured_mode == 2) return "per-monitor";
    if(g_configured_mode == 1) return "system";
    return "unaware";
}

void tg_win_enable_nc_dpi_scaling(HWND hwnd) {
    tg_win_dpi_init();
    if(hwnd && g_enable_nc_dpi_scaling) (void)g_enable_nc_dpi_scaling(hwnd);
}

unsigned tg_win_dpi_for_window(HWND hwnd) {
    tg_win_dpi_init();
    if(hwnd && g_get_dpi_for_window) {
        UINT dpi = g_get_dpi_for_window(hwnd);
        if(dpi >= TG_DPI_MIN && dpi <= TG_DPI_MAX) return (unsigned)dpi;
    }
    if(hwnd && g_get_dpi_for_monitor) {
        HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        UINT dx = 0, dy = 0;
        if(mon && SUCCEEDED(g_get_dpi_for_monitor(mon, 0, &dx, &dy)) && dy >= TG_DPI_MIN) {
            return tg_dpi_clamp((unsigned)dy);
        }
    }
    HDC dc = GetDC(hwnd);
    unsigned dpi = TG_DPI_DEFAULT;
    if(dc) {
        int logy = GetDeviceCaps(dc, LOGPIXELSY);
        if(logy > 0) dpi = tg_dpi_clamp((unsigned)logy);
        ReleaseDC(hwnd, dc);
    }
    return dpi;
}

BOOL tg_win_adjust_rect_for_dpi(RECT *rect, DWORD style, BOOL has_menu, DWORD ex_style, unsigned dpi) {
    tg_win_dpi_init();
    if(g_adjust_rect_for_dpi) {
        return g_adjust_rect_for_dpi(rect, style, has_menu, ex_style, (UINT)tg_dpi_clamp(dpi));
    }
    return AdjustWindowRectEx(rect, style, has_menu, ex_style);
}

int tg_win_system_metric_for_dpi(int index, unsigned dpi) {
    tg_win_dpi_init();
    if(g_get_metrics_for_dpi) {
        int val = g_get_metrics_for_dpi(index, (UINT)tg_dpi_clamp(dpi));
        if(val > 0) return val;
    }
    return GetSystemMetrics(index);
}

int tg_win_monitor_size(HWND hwnd, int *width, int *height) {
    if(!width || !height) return 0;
    if(hwnd) {
        HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFO info;
        info.cbSize = sizeof info;
        if(mon && GetMonitorInfoA(mon, &info)) {
            int w = (int)(info.rcMonitor.right - info.rcMonitor.left);
            int h = (int)(info.rcMonitor.bottom - info.rcMonitor.top);
            if(w > 0 && h > 0) {
                *width = w; *height = h;
                return 1;
            }
        }
    }
    *width = GetSystemMetrics(SM_CXSCREEN);
    *height = GetSystemMetrics(SM_CYSCREEN);
    return *width > 0 && *height > 0;
}

#else

void tg_win_dpi_init(void) {}
const char *tg_win_dpi_awareness_name(void) { return "unaware"; }
void tg_win_enable_nc_dpi_scaling(HWND hwnd) { (void)hwnd; }

unsigned tg_win_dpi_for_window(HWND hwnd) {
    HDC dc = GetDC(hwnd);
    unsigned dpi = TG_DPI_DEFAULT;
    if(dc) {
        int logy = GetDeviceCaps(dc, LOGPIXELSY);
        if(logy > 0) dpi = tg_dpi_clamp((unsigned)logy);
        ReleaseDC(hwnd, dc);
    }
    return dpi;
}

BOOL tg_win_adjust_rect_for_dpi(RECT *rect, DWORD style, BOOL has_menu, DWORD ex_style, unsigned dpi) {
    (void)dpi;
    return AdjustWindowRectEx(rect, style, has_menu, ex_style);
}

int tg_win_system_metric_for_dpi(int index, unsigned dpi) {
    (void)dpi;
    return GetSystemMetrics(index);
}

int tg_win_monitor_size(HWND hwnd, int *width, int *height) {
    (void)hwnd;
    if(!width || !height) return 0;
    *width = GetSystemMetrics(SM_CXSCREEN);
    *height = GetSystemMetrics(SM_CYSCREEN);
    return *width > 0 && *height > 0;
}

#endif
