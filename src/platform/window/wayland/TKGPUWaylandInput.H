#ifndef TKGPU_WAYLAND_INPUT_H
#define TKGPU_WAYLAND_INPUT_H

#include "TKGPUWaylandInternal.H"

void tg_wl_input_bind_seat(tg_wl_window *n, struct wl_registry *registry, uint32_t name, uint32_t version);
void tg_wl_input_destroy(tg_wl_window *n);
void tg_wl_input_update_cursor(tg_wl_window *n);

#endif
