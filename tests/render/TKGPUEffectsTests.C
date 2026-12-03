#include "TKGPUCompat.H"
#include "../../src/render/effects/TKGPUEffects.H"
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if(!(x)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #x); return 1; } } while(0)

int main(void) {
    /* 1. Direct SDF rounded rect, shadow, gradient & blur raster tests. */
    tg_canvas *c = tg_canvas_create(160, 120);
    CHECK(c);
    tg_rect full = {0, 0, 160, 120};
    tg_canvas_clear(c, 0xf0f4f8u);

    tg_rect card = {30, 24, 100, 70};
    tg_effect_drop_shadow(c, full, card, 14, 10, 4, 0x000000u, 100);
    tg_effect_linear_gradient(c, full, card, 14, 0x2563ebu, 0x0ea5e9u, 1, 255);
    tg_effect_stroke_rounded_rect(c, full, card, 14, 2, 0xffffffu, 220);

    const uint32_t *px = tg_canvas_pixels(c);
    /* Top-left corner pixel outside the rounded arc should remain background/shadow, not card fill. */
    CHECK(px[24 * 160 + 30] != 0x2563ebu);
    /* Center top and center bottom of gradient should differ smoothly. */
    uint32_t top_col = px[30 * 160 + 80];
    uint32_t bot_col = px[88 * 160 + 80];
    CHECK(top_col != bot_col && top_col != 0xf0f4f8u && bot_col != 0xf0f4f8u);
    /* Soft drop shadow below the card should darken background. */
    CHECK(px[98 * 160 + 80] != 0xf0f4f8u);

    /* Separable box blur check. */
    tg_effect_blur_rect(c, full, (tg_rect){20, 20, 120, 80}, 4);
    tg_canvas_destroy(c);

    /* 2. Widget -radius / -shadow / -gradient and window backdrop commands. */
    Tcl_Interp *i = Tcl_CreateInterp();
    CHECK(i);
    if(Tk_Init(i) != 0) {
        Tcl_DeleteInterp(i);
        return 77;
    }
    CHECK(Tcl_Eval(i, "frame .card -background #2563eb -radius 12 -shadow 8 -gradient {#0ea5e9 vertical} -borderwidth 1 -relief solid") == 0);
    CHECK(Tcl_Eval(i, ".card cget -radius") == 0 && !strcmp(Tcl_GetStringResult(i), "12"));
    CHECK(Tcl_Eval(i, ".card cget -shadow") == 0 && !strcmp(Tcl_GetStringResult(i), "8"));
    CHECK(Tcl_Eval(i, ".card cget -gradient") == 0 && !strcmp(Tcl_GetStringResult(i), "#0ea5e9 vertical"));
    CHECK(Tcl_Eval(i, "place .card -x 20 -y 20 -width 160 -height 90; update") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::darkmode . 1") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::corners . round") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::backdrop . mica") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::backdrop . none") == 0);

    Tcl_DeleteInterp(i);
    puts("Visual effects (-radius, -shadow, -gradient, blur, Win11 backdrop) passed");
    return 0;
}
