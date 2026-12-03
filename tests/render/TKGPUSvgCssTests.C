#include "TKGPUCompat.H"
#include "TKGPUPhoto.H"
#include "../../src/render/svg/TKGPUSvg.H"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if(!(x)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #x); return 1; } } while(0)

int main(void) {
    /* 1. Standalone C99 SVG parser & 4x supersampled AA rasterizer. */
    static const char *drone_svg =
        "<svg viewBox='0 0 64 64'>"
        "<rect x='4' y='4' width='56' height='56' rx='10' fill='#1e293b' stroke='#38bdf8' stroke-width='2'/>"
        "<circle cx='18' cy='18' r='7' fill='#22c55e'/>"
        "<circle cx='46' cy='18' r='7' fill='#22c55e'/>"
        "<circle cx='18' cy='46' r='7' fill='#ef4444'/>"
        "<circle cx='46' cy='46' r='7' fill='#ef4444'/>"
        "<path d='M 18 18 L 46 46 M 46 18 L 18 46' stroke='#f8fafc' stroke-width='3'/>"
        "<polygon points='32,22 39,36 25,36' fill='#fbbf24'/>"
        "</svg>";

    tg_photo *icon1x = tg_photo_create(64, 64);
    tg_photo *icon2x = tg_photo_create(128, 128);
    CHECK(icon1x && icon2x);
    CHECK(tg_svg_render_photo(drone_svg, icon1x, 64, 64, 96u) == TG_OK);
    CHECK(tg_svg_render_photo(drone_svg, icon2x, 64, 64, 192u) == TG_OK);

    const unsigned char *p1 = tg_photo_pixels(icon1x);
    int opaque = 0;
    for(int k = 0; k < 64 * 64; k++) {
        if(p1[k * 4 + 3] > 200) opaque++;
    }
    CHECK(opaque > 2500);
    /* Inside top-left rotor circle at (14, 18) (off the white diagonal arm) should be green (#22c55e). */
    const unsigned char *rotor = p1 + (18 * 64 + 14) * 4;
    CHECK(rotor[1] > 170 && rotor[0] < 80);

    tg_photo_destroy(icon1x);
    tg_photo_destroy(icon2x);

    /* 2. Tcl tkgpu::svg and tkgpu::css declarative state transitions. */
    Tcl_Interp *i = Tcl_CreateInterp();
    CHECK(i);
    if(Tk_Init(i) != 0) {
        Tcl_DeleteInterp(i);
        return 77;
    }

    CHECK(Tcl_Eval(i, "image create photo svg_ico -width 48 -height 48") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::svg render svg_ico {<svg viewBox='0 0 32 32'><circle cx='16' cy='16' r='12' fill='#38bdf8'/></svg>} 48 48") == 0);

    CHECK(Tcl_Eval(i, "button .go -text {Launch} -background #223344 -foreground #ffffff; pack .go") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::css rule .go normal -bg #223344 -fg #ffffff -radius 6 -shadow 2 -duration 100") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::css rule .go hover  -bg #38bdf8 -fg #000000 -radius 14 -shadow 8 -duration 100") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::css rule .go active -bg #0284c7 -fg #ffffff -radius 10 -shadow 4 -duration 80") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::css state .go hover") == 0);
    /* Advance halfway (50 ms) and confirm smooth interpolation is active. */
    CHECK(Tcl_Eval(i, "tkgpu::css tick 50") == 0 && atoi(Tcl_GetStringResult(i)) >= 1);
    /* Advance to completion (100 ms) and verify target corner radius/shadow converged. */
    CHECK(Tcl_Eval(i, "tkgpu::css tick 100") == 0);
    CHECK(Tcl_Eval(i, ".go cget -radius") == 0 && atoi(Tcl_GetStringResult(i)) == 14);
    CHECK(Tcl_Eval(i, ".go cget -shadow") == 0 && atoi(Tcl_GetStringResult(i)) == 8);
    CHECK(Tcl_Eval(i, "tkgpu::css clear .go") == 0);

    Tcl_DeleteInterp(i);
    puts("Vector SVG renderer and declarative CSS state transition tests passed");
    return 0;
}
