#include "TKGPUCompat.H"
#include "TKGPUText.H"
#include "../../src/platform/display/TKGPUDisplayScale.H"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if(!(x)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #x); return 1; } } while(0)

static int approx(double a, double b, double eps) {
    return fabs(a - b) <= eps;
}

int main(void) {
    /* 1. Pure display DPI conversion & clamping checks. */
    CHECK(tg_dpi_clamp(0) == 96);
    CHECK(tg_dpi_clamp(10) == TG_DPI_MIN);
    CHECK(tg_dpi_clamp(9999) == TG_DPI_MAX);
    CHECK(tg_dpi_clamp(144) == 144);
    CHECK(approx(tg_dpi_to_scale(96), 1.0, 1e-6));
    CHECK(approx(tg_dpi_to_scale(144), 1.5, 1e-6));
    CHECK(approx(tg_dpi_to_scale(192), 2.0, 1e-6));
    CHECK(approx(tg_dpi_to_tk_scaling(96), 96.0 / 72.0, 1e-6));
    CHECK(approx(tg_dpi_to_tk_scaling(144), 2.0, 1e-6));
    CHECK(tg_tk_scaling_to_dpi(2.0) == 144);
    CHECK(tg_tk_scaling_to_dpi(96.0 / 72.0) == 96);
    CHECK(tg_dpi_scale_px(100, 144) == 150);
    CHECK(tg_dpi_unscale_px(150, 144) == 100);
    CHECK(tg_dpi_scale_px(6, 192) == 12);
    CHECK(tg_dpi_screen_mm(1920, 96) == 508);
    CHECK(tg_dpi_screen_mm(1920, 192) == 254);

    double px = 0.0;
    CHECK(tg_dpi_parse_distance("1i", 144, &px) && approx(px, 144.0, 1e-6));
    CHECK(tg_dpi_parse_distance("10p", 144, &px) && approx(px, 20.0, 1e-6));
    CHECK(tg_dpi_parse_distance("25.4m", 96, &px) && approx(px, 96.0, 1e-6));
    CHECK(tg_dpi_parse_distance("2.54c", 192, &px) && approx(px, 192.0, 1e-6));
    CHECK(tg_dpi_parse_distance("42", 144, &px) && approx(px, 42.0, 1e-6));
    CHECK(!tg_dpi_parse_distance("12x", 96, &px));

    tg_text_set_active_dpi(144);
    CHECK(tg_text_get_active_dpi() == 144);
    tg_text_set_active_dpi(96);
    CHECK(tg_text_get_active_dpi() == 96);

    /* 2. Native text DPI isolation check (when native text backend is active). */
    if(tg_text_native_enabled()) {
        int w96 = 0, h96 = 0, w192 = 0, h192 = 0;
#ifdef _WIN32
        const char *spec = "Tahoma 12";
#else
        const char *spec = "sans 12";
#endif
        tg_text_set_active_dpi(96);
        CHECK(tg_text_font_measure("Kerbot HiDPI", spec, &w96, &h96) == TG_OK);
        tg_text_set_active_dpi(192);
        CHECK(tg_text_font_measure("Kerbot HiDPI", spec, &w192, &h192) == TG_OK);
        CHECK(w192 > w96 && h192 > h96);
        tg_text_set_active_dpi(96);
    }

    /* 3. Live Tk scaling / winfo / <<DPIChanged>> checks. */
    Tcl_Interp *i = Tcl_CreateInterp();
    CHECK(i);
    if(Tk_Init(i) != 0) {
        fprintf(stderr, "native window unavailable (skipping live DPI checks): %s\n", Tcl_GetStringResult(i));
        Tcl_DeleteInterp(i);
        return 77;
    }

    CHECK(Tcl_Eval(i, "tkgpu::window_backend") == 0 && Tcl_GetStringResult(i)[0] != '\0');
    char backend[32], awareness[64];
    snprintf(backend, sizeof backend, "%s", Tcl_GetStringResult(i));
    CHECK(Tcl_Eval(i, "tkgpu::dpi_awareness") == 0 && Tcl_GetStringResult(i)[0] != '\0');
    snprintf(awareness, sizeof awareness, "%s", Tcl_GetStringResult(i));
    CHECK(Tcl_Eval(i, "tkgpu::dpi") == 0);
    int initial_dpi = atoi(Tcl_GetStringResult(i));
    CHECK(initial_dpi >= TG_DPI_MIN);
    CHECK(Tcl_Eval(i, "tkgpu::scale") == 0 && atof(Tcl_GetStringResult(i)) >= 0.5);

    CHECK(Tcl_Eval(i, "set dpi_hits 0; bind . <<DPIChanged>> {incr dpi_hits}") == 0);
    CHECK(Tcl_Eval(i, "tk scaling 2.0; update") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::dpi") == 0 && !strcmp(Tcl_GetStringResult(i), "144"));
    CHECK(Tcl_Eval(i, "tkgpu::scale") == 0 && approx(atof(Tcl_GetStringResult(i)), 1.5, 1e-6));
    CHECK(Tcl_Eval(i, "tk scaling") == 0 && approx(atof(Tcl_GetStringResult(i)), 2.0, 1e-6));
    CHECK(Tcl_Eval(i, "winfo fpixels . 1i") == 0 && approx(atof(Tcl_GetStringResult(i)), 144.0, 1e-6));
    CHECK(Tcl_Eval(i, "winfo pixels . 10p") == 0 && !strcmp(Tcl_GetStringResult(i), "20"));
    CHECK(Tcl_Eval(i, "winfo screenmmwidth .") == 0 && atoi(Tcl_GetStringResult(i)) > 0);
    CHECK(Tcl_Eval(i, "winfo screenmmheight .") == 0 && atoi(Tcl_GetStringResult(i)) > 0);

    CHECK(Tcl_Eval(i, "tk scaling 1.3333333333333333; update") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::dpi") == 0 && !strcmp(Tcl_GetStringResult(i), "96"));
    CHECK(Tcl_Eval(i, "winfo pixels . 10p") == 0 && !strcmp(Tcl_GetStringResult(i), "13"));
    CHECK(Tcl_Eval(i, "set dpi_hits") == 0 && atoi(Tcl_GetStringResult(i)) >= 1);

    Tcl_DeleteInterp(i);
    printf("Display scale passed (backend=%s, awareness=%s, initial_dpi=%d)\n",
           backend, awareness, initial_dpi);
    return 0;
}
