#ifndef TKGPU_WIN_DPI_H
#define TKGPU_WIN_DPI_H
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif

/* Initialize process DPI awareness once using runtime-resolved Win32/Shcore APIs.
   Zero static imports: safe on Windows 95/98/XP/ReactOS as well as Windows 10/11. */
void tg_win_dpi_init(void);

/* Human-readable active awareness mode: "per-monitor-v2", "per-monitor",
   "system", or "unaware". */
const char *tg_win_dpi_awareness_name(void);

/* Enable non-client DPI scaling on Per-Monitor v1 hosts during WM_NCCREATE. */
void tg_win_enable_nc_dpi_scaling(HWND hwnd);

/* Query the effective DPI for a window's current monitor. */
unsigned tg_win_dpi_for_window(HWND hwnd);

/* DPI-aware AdjustWindowRectEx wrapper with automatic fallback. */
BOOL tg_win_adjust_rect_for_dpi(RECT *rect, DWORD style, BOOL has_menu, DWORD ex_style, unsigned dpi);

/* DPI-aware GetSystemMetrics wrapper with automatic fallback. */
int tg_win_system_metric_for_dpi(int index, unsigned dpi);

/* Query the pixel dimensions of the monitor containing hwnd. */
int tg_win_monitor_size(HWND hwnd, int *width, int *height);

#endif
