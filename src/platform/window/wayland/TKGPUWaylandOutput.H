#ifndef TKGPU_WAYLAND_OUTPUT_H
#define TKGPU_WAYLAND_OUTPUT_H

#include "TKGPUWaylandInternal.H"

/* Bind a newly advertised wl_output global and track its scale & mode. */
void tg_wl_output_bind(tg_wl_window *n, struct wl_registry *registry, uint32_t name, uint32_t version);
void tg_wl_output_remove(tg_wl_window *n, uint32_t name);
void tg_wl_output_destroy_all(tg_wl_window *n);

/* Attach wl_surface enter/leave + optional wp_fractional_scale_v1 listeners. */
void tg_wl_surface_attach_scale(tg_wl_window *n);

/* Recompute scale_120, integer_scale, pixel_w/pixel_h, and propagate DPI to TKGPU. */
void tg_wl_output_recompute_scale(tg_wl_window *n);

/* Query current active monitor dimensions in physical pixels. */
int tg_wl_output_screen_size(const tg_wl_window *n, int *width, int *height);

#endif
