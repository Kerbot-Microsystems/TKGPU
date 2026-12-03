#ifndef TKGPU_DISPLAY_SCALE_H
#define TKGPU_DISPLAY_SCALE_H
#include <stddef.h>

enum {
    TG_DPI_DEFAULT = 96,
    TG_DPI_MIN = 48,
    TG_DPI_MAX = 768
};

/* Clamp a DPI value into the supported physical range [48, 768], defaulting
   zero/invalid inputs to 96 DPI. */
unsigned tg_dpi_clamp(unsigned dpi);

/* Scale factor relative to the 96 DPI logical baseline (e.g. 1.0, 1.25, 1.5, 2.0). */
double tg_dpi_to_scale(unsigned dpi);

/* Standard Tk `tk scaling` factor: pixels per typographic point (dpi / 72.0). */
double tg_dpi_to_tk_scaling(unsigned dpi);

/* Convert a `tk scaling` value (pixels per point) back to clamped integer DPI. */
unsigned tg_tk_scaling_to_dpi(double scaling);

/* Scale/unscale integer pixel distances between 96 DPI logical units and `dpi`. */
int tg_dpi_scale_px(int px, unsigned dpi);
int tg_dpi_unscale_px(int px, unsigned dpi);

/* Convert screen pixel dimension at `dpi` into physical millimetres. */
int tg_dpi_screen_mm(int pixels, unsigned dpi);

/* Parse a Tk screen distance (pixels, p=points, i=inches, c=cm, m=mm) at `dpi`.
   Returns 1 on success and writes floating-point pixels into *out_pixels. */
int tg_dpi_parse_distance(const char *spec, unsigned dpi, double *out_pixels);

/* Thread-local active DPI used by native text shaping/measurement and font
   resolution for the window currently being laid out or painted. */
unsigned tg_text_get_active_dpi(void);
void tg_text_set_active_dpi(unsigned dpi);

#endif
