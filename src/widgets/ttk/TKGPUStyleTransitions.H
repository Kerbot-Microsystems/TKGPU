#ifndef TKGPU_STYLE_TRANSITIONS_H
#define TKGPU_STYLE_TRANSITIONS_H
#include "TKGPUCompat.H"
#include <stddef.h>
#include <stdint.h>

/* Declarative CSS-like widget state styling (normal/hover/active/focus/disabled)
   with automatic smooth color, corner-radius, and shadow interpolation. */
int tg_svg_css_command(Tcl_Interp *i, size_t n, char **a);
int tg_css_tick_interp(Tcl_Interp *i, uint64_t now_ms);
void tg_css_cleanup_interp(Tcl_Interp *i);

#endif
