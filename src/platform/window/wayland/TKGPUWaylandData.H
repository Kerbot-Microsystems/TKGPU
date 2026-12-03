#ifndef TKGPU_WAYLAND_DATA_H
#define TKGPU_WAYLAND_DATA_H

#include "TKGPUWaylandInternal.H"

void tg_wl_data_bind_manager(tg_wl_window *n, struct wl_registry *registry, uint32_t name, uint32_t version);
void tg_wl_data_attach_seat(tg_wl_window *n);
void tg_wl_data_destroy(tg_wl_window *n);

int tg_wl_clipboard_put(tg_wl_window *n, const char *utf8);
int tg_wl_clipboard_get(tg_wl_window *n, char *out, size_t cap);

#endif
