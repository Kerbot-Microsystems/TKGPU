#ifndef TKGPU_WIN_BACKDROP_H
#define TKGPU_WIN_BACKDROP_H
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

/* Runtime-resolved Windows 10/11 DWM backdrop, dark titlebar, and rounded
   window corners. Zero static dwmapi.dll imports: safe on Windows 9x/XP/ReactOS. */
int tg_win_set_backdrop(HWND hwnd, const char *mode);
int tg_win_set_dark_mode(HWND hwnd, int enabled);
int tg_win_set_corner_preference(HWND hwnd, const char *mode);

#endif
