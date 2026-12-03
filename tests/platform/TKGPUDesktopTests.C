#include "TKGPUCompat.H"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if(!(x)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #x); return 1; } } while(0)

int main(void) {
    Tcl_Interp *i = Tcl_CreateInterp();
    CHECK(i);
    if(Tk_Init(i) != 0) {
        Tcl_DeleteInterp(i);
        return 77;
    }

    /* Drag-and-drop enable, simulated <<DropFiles>> event, and file list roundtrip. */
    CHECK(Tcl_Eval(i, "tkgpu::drop enable . 1") == 0);
    CHECK(Tcl_Eval(i, "set dropped 0; bind . <<DropFiles>> {incr dropped}") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::drop simulate . {{/tmp/mission.plan} {/tmp/drone.obj}}; update") == 0);
    CHECK(Tcl_Eval(i, "set dropped") == 0 && !strcmp(Tcl_GetStringResult(i), "1"));
    CHECK(Tcl_Eval(i, "tkgpu::drop files .") == 0 && strstr(Tcl_GetStringResult(i), "mission.plan") != NULL);

    /* System tray add / update / remove lifecycle. */
    CHECK(Tcl_Eval(i, "tkgpu::tray add . {Kerbot Drone Telemetry}") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::tray update . {Connected 98%}") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::tray remove .") == 0);

    /* Rich clipboard image & HTML roundtrip. */
    CHECK(Tcl_Eval(i, "image create photo clip_src -width 4 -height 4; image create photo clip_dst -width 1 -height 1") == 0);
    CHECK(Tcl_Eval(i, "clip_src put #ff2244 -to 0 0 4 4") == 0);
    if(Tcl_Eval(i, "tkgpu::clipboard put_image clip_src") == 0 && !strcmp(Tcl_GetStringResult(i), "1")) {
        CHECK(Tcl_Eval(i, "tkgpu::clipboard formats") == 0 && strstr(Tcl_GetStringResult(i), "image") != NULL);
        CHECK(Tcl_Eval(i, "tkgpu::clipboard get_image clip_dst") == 0 && !strcmp(Tcl_GetStringResult(i), "1"));
        CHECK(Tcl_Eval(i, "image width clip_dst") == 0 && !strcmp(Tcl_GetStringResult(i), "4"));
    }
    if(Tcl_Eval(i, "tkgpu::clipboard put_html {<b>Kerbot</b>}") == 0 && !strcmp(Tcl_GetStringResult(i), "1")) {
        CHECK(Tcl_Eval(i, "tkgpu::clipboard get_html") == 0 && strstr(Tcl_GetStringResult(i), "<b>Kerbot</b>") != NULL);
    }

    Tcl_DeleteInterp(i);
    puts("Desktop integration (DnD, tray, rich clipboard) passed");
    return 0;
}
