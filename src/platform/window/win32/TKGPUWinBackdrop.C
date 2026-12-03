#include "TKGPUWinBackdrop.H"
#include <string.h>

#ifndef TKGPU_LEGACY_WINDOWS
typedef HRESULT (WINAPI *fn_dwm_set_attr)(HWND, DWORD, LPCVOID, DWORD);

static volatile LONG g_dwm_state = 0;
static fn_dwm_set_attr g_dwm_set_attr = NULL;

static void dwm_init(void) {
    if(InterlockedCompareExchange(&g_dwm_state, 1, 0) == 0) {
        WCHAR path[MAX_PATH];
        UINT n = GetSystemDirectoryW(path, MAX_PATH);
        const WCHAR tail[] = L"\\dwmapi.dll";
        if(n && n < MAX_PATH && n + (sizeof tail / sizeof tail[0]) <= MAX_PATH) {
            for(size_t k = 0; k < sizeof tail / sizeof tail[0]; k++) path[n + k] = tail[k];
            HMODULE mod = LoadLibraryW(path);
            if(mod) g_dwm_set_attr = (fn_dwm_set_attr)(void *)GetProcAddress(mod, "DwmSetWindowAttribute");
        }
        InterlockedExchange(&g_dwm_state, 2);
    } else {
        while(InterlockedCompareExchange(&g_dwm_state, 2, 2) != 2) Sleep(0);
    }
}

int tg_win_set_backdrop(HWND hwnd, const char *mode) {
    if(!hwnd || !mode) return 0;
    dwm_init();
    if(!g_dwm_set_attr) return 0;
    int value = 1; /* DWMSBT_NONE */
    if(!strcmp(mode, "auto")) value = 0;
    else if(!strcmp(mode, "none")) value = 1;
    else if(!strcmp(mode, "mica") || !strcmp(mode, "main")) value = 2;
    else if(!strcmp(mode, "acrylic") || !strcmp(mode, "transient")) value = 3;
    else if(!strcmp(mode, "tabbed") || !strcmp(mode, "mica_alt")) value = 4;
    else return 0;
    /* DWMWA_SYSTEMBACKDROP_TYPE = 38 (Windows 11 22H2+) */
    return SUCCEEDED(g_dwm_set_attr(hwnd, 38u, &value, sizeof value)) ? 1 : 0;
}

int tg_win_set_dark_mode(HWND hwnd, int enabled) {
    if(!hwnd) return 0;
    dwm_init();
    if(!g_dwm_set_attr) return 0;
    BOOL val = enabled ? TRUE : FALSE;
    /* DWMWA_USE_IMMERSIVE_DARK_MODE = 20 (Win10 20H1+ / Win11), fallback 19 (Win10 1903). */
    if(SUCCEEDED(g_dwm_set_attr(hwnd, 20u, &val, sizeof val))) return 1;
    return SUCCEEDED(g_dwm_set_attr(hwnd, 19u, &val, sizeof val)) ? 1 : 0;
}

int tg_win_set_corner_preference(HWND hwnd, const char *mode) {
    if(!hwnd || !mode) return 0;
    dwm_init();
    if(!g_dwm_set_attr) return 0;
    int value = 0; /* DWMWCP_DEFAULT */
    if(!strcmp(mode, "default")) value = 0;
    else if(!strcmp(mode, "square") || !strcmp(mode, "donotround")) value = 1;
    else if(!strcmp(mode, "round")) value = 2;
    else if(!strcmp(mode, "roundsmall")) value = 3;
    else return 0;
    /* DWMWA_WINDOW_CORNER_PREFERENCE = 33 (Windows 11+) */
    return SUCCEEDED(g_dwm_set_attr(hwnd, 33u, &value, sizeof value)) ? 1 : 0;
}
#else
int tg_win_set_backdrop(HWND hwnd, const char *mode) { (void)hwnd; (void)mode; return 0; }
int tg_win_set_dark_mode(HWND hwnd, int enabled) { (void)hwnd; (void)enabled; return 0; }
int tg_win_set_corner_preference(HWND hwnd, const char *mode) { (void)hwnd; (void)mode; return 0; }
#endif
