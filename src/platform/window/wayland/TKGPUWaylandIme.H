#ifndef TKGPU_WAYLAND_IME_H
#define TKGPU_WAYLAND_IME_H

#include "TKGPUWaylandInternal.H"

void tg_wl_ime_bind_manager(tg_wl_window *n, struct wl_registry *registry, uint32_t name, uint32_t version);
void tg_wl_ime_attach_seat(tg_wl_window *n);
void tg_wl_ime_destroy(tg_wl_window *n);

#endif
