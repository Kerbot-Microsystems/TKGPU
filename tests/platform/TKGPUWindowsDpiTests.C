#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "TKGPUCompat.H"
#include "../../src/platform/window/win32/TKGPUWinDpi.H"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if(!(x)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #x); return 1; } } while(0)

int main(void) {
    Tcl_Interp *i = Tcl_CreateInterp();
    CHECK(i);
    CHECK(Tk_Init(i) == 0);

    CHECK(Tcl_Eval(i, "tkgpu::window_backend") == 0 && !strcmp(Tcl_GetStringResult(i), "win32"));
    CHECK(Tcl_Eval(i, "tkgpu::dpi_awareness") == 0);
    char awareness[64];
    snprintf(awareness, sizeof awareness, "%s", Tcl_GetStringResult(i));
    CHECK(awareness[0] != '\0');
#ifndef TKGPU_LEGACY_WINDOWS
    CHECK(!strcmp(awareness, "per-monitor-v2") || !strcmp(awareness, "per-monitor") || !strcmp(awareness, "system"));
#endif

    CHECK(Tcl_Eval(i, "winfo id .") == 0);
    unsigned long long raw_hwnd = strtoull(Tcl_GetStringResult(i), NULL, 0);
    HWND hwnd = (HWND)(uintptr_t)raw_hwnd;
    CHECK(hwnd && IsWindow(hwnd));

    CHECK(Tcl_Eval(i, "set dpi_events 0; bind . <<DPIChanged>> {incr dpi_events}") == 0);

    /* Simulate moving the window to a 150% (144 DPI) monitor via WM_DPICHANGED. */
    RECT suggested144 = { 40, 40, 640, 490 };
    SendMessageA(hwnd, WM_DPICHANGED, MAKEWPARAM(144, 144), (LPARAM)&suggested144);
    CHECK(Tcl_Eval(i, "update") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::dpi") == 0 && !strcmp(Tcl_GetStringResult(i), "144"));
    CHECK(Tcl_Eval(i, "winfo pixels . 12p") == 0 && !strcmp(Tcl_GetStringResult(i), "24"));
    CHECK(Tcl_Eval(i, "font measure {Tahoma 12} {PerMonitorDPI}") == 0);
    int width144 = atoi(Tcl_GetStringResult(i));
    CHECK(width144 > 0);

    /* Simulate moving back to a 100% (96 DPI) monitor via WM_DPICHANGED. */
    RECT suggested96 = { 40, 40, 440, 340 };
    SendMessageA(hwnd, WM_DPICHANGED, MAKEWPARAM(96, 96), (LPARAM)&suggested96);
    CHECK(Tcl_Eval(i, "update") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::dpi") == 0 && !strcmp(Tcl_GetStringResult(i), "96"));
    CHECK(Tcl_Eval(i, "winfo pixels . 12p") == 0 && !strcmp(Tcl_GetStringResult(i), "16"));
    CHECK(Tcl_Eval(i, "font measure {Tahoma 12} {PerMonitorDPI}") == 0);
    int width96 = atoi(Tcl_GetStringResult(i));
    CHECK(width96 > 0 && width144 > width96);
    CHECK(Tcl_Eval(i, "set dpi_events") == 0 && atoi(Tcl_GetStringResult(i)) >= 1);

    Tcl_DeleteInterp(i);
    printf("Windows Per-Monitor DPI test passed (awareness=%s, w96=%d, w144=%d)\n",
           awareness, width96, width144);
    return 0;
}
