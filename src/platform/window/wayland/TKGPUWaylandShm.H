#ifndef TKGPU_WAYLAND_SHM_H
#define TKGPU_WAYLAND_SHM_H

#include "TKGPUWaylandInternal.H"

void tg_wl_shm_destroy(tg_wl_shm *shm);
int tg_wl_shm_present(tg_wl_window *n, tg_canvas *canvas, int content_changed, int full_upload);

#endif
