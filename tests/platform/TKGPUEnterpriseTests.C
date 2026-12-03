#include "TKGPUCompat.H"
#include "TKGPUHost.H"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#define CHECK(x) do { if(!(x)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #x); return 1; } } while(0)

int main(void) {
    Tcl_Interp *i = Tcl_CreateInterp();
    CHECK(i);
    if(Tk_Init(i) != 0) {
        Tcl_DeleteInterp(i);
        return 77;
    }

    /* 1. Accessibility metadata + announcement + Win32 WM_GETOBJECT UIA check. */
    CHECK(Tcl_Eval(i, "tkgpu::a11y status") == 0 && Tcl_GetStringResult(i)[0] != '\0');
    char a11y_backend[64];
    snprintf(a11y_backend, sizeof a11y_backend, "%s", Tcl_GetStringResult(i));
    CHECK(Tcl_Eval(i, "button .arm -text {Arm Motors}; pack .arm") == 0);
    CHECK(Tcl_Eval(i, "entry .wp; .wp insert 0 {48.46,35.04}; pack .wp") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::a11y set_name .arm {Arm Drone Motors}") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::a11y set_role .arm button") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::a11y get .arm") == 0 && strstr(Tcl_GetStringResult(i), "Arm Drone Motors") != NULL && strstr(Tcl_GetStringResult(i), "invoke 1") != NULL);
    CHECK(Tcl_Eval(i, "tkgpu::a11y tree") == 0 && strstr(Tcl_GetStringResult(i), ".arm") != NULL && strstr(Tcl_GetStringResult(i), ".wp") != NULL);
    CHECK(Tcl_Eval(i, "tkgpu::a11y announce {Battery low: 15 percent}") == 0);
#if defined(_WIN32) && !defined(TKGPU_LEGACY_WINDOWS)
    CHECK(Tcl_Eval(i, "winfo id .") == 0);
    HWND hwnd = (HWND)(uintptr_t)strtoull(Tcl_GetStringResult(i), NULL, 0);
    CHECK(hwnd && IsWindow(hwnd));
    (void)SendMessageA(hwnd, WM_GETOBJECT, 0, (LPARAM)-25L);
#endif

    /* 2. FPV Video surface NV12 test pattern & C Host ABI direct BGRA/NV12 ingest. */
    CHECK(Tcl_Eval(i, "image create photo fpv -width 64 -height 48") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::video test_pattern fpv 64 48 1") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::video stats") == 0 && strstr(Tcl_GetStringResult(i), "frames 1") != NULL);

    /* Direct C Host ABI BGRA & NV12 frame blit test. */
    TKGPUHost *host = TKGPU_HostCreate();
    CHECK(host);
    CHECK(TKGPU_HostInit(host, 0) == TKGPU_HOST_OK);
    CHECK(TKGPU_HostEval(host, "image create photo cam -width 16 -height 16") == TKGPU_HOST_OK);
    unsigned char bgra[16 * 16 * 4];
    for(int k = 0; k < 256; k++) { bgra[k * 4 + 0] = 20; bgra[k * 4 + 1] = 140; bgra[k * 4 + 2] = 240; bgra[k * 4 + 3] = 255; }
    CHECK(TKGPU_HostPhotoBlitBGRA(host, "cam", 16, 16, bgra, 16 * 4) == TKGPU_HOST_OK);
    unsigned char rgba_out[16 * 16 * 4];
    CHECK(TKGPU_HostPhotoRead(host, "cam", 16, 16, rgba_out, sizeof rgba_out) == TKGPU_HOST_OK);
    CHECK(rgba_out[0] == 240 && rgba_out[1] == 140 && rgba_out[2] == 20 && rgba_out[3] == 255);
    unsigned char y_plane[16 * 16], uv_plane[16 * 8];
    memset(y_plane, 200, sizeof y_plane);
    memset(uv_plane, 128, sizeof uv_plane);
    CHECK(TKGPU_HostPhotoBlitNV12(host, "cam", 16, 16, y_plane, 16, uv_plane, 16) == TKGPU_HOST_OK);
    CHECK(TKGPU_HostClose(host) == TKGPU_HOST_OK);

    /* 3. Modular WebView host probe, attach, navigate, bidirectional JS bridge, status, detach. */
    CHECK(Tcl_Eval(i, "tkgpu::webview probe") == 0 && Tcl_GetStringResult(i)[0] != '\0');
    CHECK(Tcl_Eval(i, "frame .map; place .map -x 0 -y 0 -width 200 -height 150; update") == 0);
    CHECK(Tcl_Eval(i, "set ::wv_msg_hit 0; bind .map <<WebMessage>> {incr ::wv_msg_hit}") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::webview attach .map") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::webview navigate .map https://kerbot.local/map") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::webview post_message .map {\"cmd\":\"fly_to\",\"lat\":48.46}") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::webview inject_message .map {\"evt\":\"clicked\",\"id\":7}") == 0);
    CHECK(Tcl_Eval(i, "update") == 0);
    CHECK(Tcl_Eval(i, "set ::wv_msg_hit") == 0 && atoi(Tcl_GetStringResult(i)) >= 1);
    CHECK(Tcl_Eval(i, "tkgpu::webview pop_message .map") == 0 && strstr(Tcl_GetStringResult(i), "clicked") != NULL);
    CHECK(Tcl_Eval(i, "tkgpu::webview status .map") == 0 && strstr(Tcl_GetStringResult(i), "attached 1") != NULL);
    CHECK(Tcl_Eval(i, "tkgpu::webview detach .map") == 0);

    Tcl_DeleteInterp(i);
    printf("Enterprise modules passed (a11y=%s)\n", a11y_backend);
    return 0;
}
