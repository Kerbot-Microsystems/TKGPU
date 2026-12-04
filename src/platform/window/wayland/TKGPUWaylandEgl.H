#ifndef TKGPU_WAYLAND_EGL_H
#define TKGPU_WAYLAND_EGL_H

#include "TKGPUWaylandInternal.H"

/* Optional hardware EGL / GLES2 Wayland presenter (activated when
   TKGPU_GPU_PRESENT=1 and wayland-egl + EGL + GLESv2 are available). */
int tg_wl_egl_present(tg_wl_window *n, tg_canvas *canvas);
int tg_wl_egl_raster(tg_wl_window *n);
void tg_wl_egl_destroy(tg_wl_window *n);

#endif
