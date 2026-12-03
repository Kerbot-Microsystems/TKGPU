#include "TKGPULinuxBackend.H"
#include <stdlib.h>
#include <string.h>

static const tg_linux_window_ops *window_ops(const tg_window *w) {
    return w ? (const tg_linux_window_ops *)w->backend_ops : NULL;
}

static int try_backend(tg_window *w, const tg_linux_window_ops *ops) {
    if(!w || !ops || !ops->open) return 0;
    w->backend_ops = ops;
    if(ops->open(w)) return 1;
    w->backend_ops = NULL;
    return 0;
}

int tg_window_open(tg_window *w) {
    if(!w) return 0;
    const char *pref = getenv("TKGPU_WINDOW_BACKEND");
    if(pref && !strcmp(pref, "wayland")) {
#ifdef TKGPU_WAYLAND_HOST
        return try_backend(w, &tg_wayland_window_ops);
#else
        return 0;
#endif
    }
    if(pref && !strcmp(pref, "x11")) {
#ifdef TKGPU_X11_HOST
        return try_backend(w, &tg_x11_window_ops);
#else
        return 0;
#endif
    }

#ifdef TKGPU_WAYLAND_HOST
    const char *wl_disp = getenv("WAYLAND_DISPLAY");
    if(wl_disp && *wl_disp) {
        if(try_backend(w, &tg_wayland_window_ops)) return 1;
    }
#endif
#ifdef TKGPU_X11_HOST
    if(try_backend(w, &tg_x11_window_ops)) return 1;
#endif
#ifdef TKGPU_WAYLAND_HOST
    if(!wl_disp || !*wl_disp) {
        if(try_backend(w, &tg_wayland_window_ops)) return 1;
    }
#endif
    return 0;
}

void tg_window_close_native(tg_window *w) {
    const tg_linux_window_ops *ops = window_ops(w);
    if(ops && ops->close_native) ops->close_native(w);
}

void tg_window_free_native(tg_window *w) {
    const tg_linux_window_ops *ops = window_ops(w);
    if(ops && ops->free_native) ops->free_native(w);
    if(w) w->backend_ops = NULL;
}

int tg_window_poll_native(tg_window *w) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->poll_native) ? ops->poll_native(w) : 0;
}

int tg_window_set_title(tg_window *w, const char *title) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->set_title) ? ops->set_title(w, title) : 0;
}

int tg_window_set_size(tg_window *w, int width, int height) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->set_size) ? ops->set_size(w, width, height) : 0;
}

int tg_window_set_geometry(tg_window *w, int width, int height, int pos, int x, int y, int nx, int ny) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->set_geometry) ? ops->set_geometry(w, width, height, pos, x, y, nx, ny) : 0;
}

int tg_window_limits(tg_window *w) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->limits) ? ops->limits(w) : 0;
}

int tg_window_screen(tg_window *w, int *width, int *height) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->screen) ? ops->screen(w, width, height) : 0;
}

int tg_window_origin(tg_window *w, int *x, int *y) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->origin) ? ops->origin(w, x, y) : 0;
}

int tg_window_set_visible(tg_window *w, int visible) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->set_visible) ? ops->set_visible(w, visible) : 0;
}

int tg_window_override(tg_window *w, int enabled) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->override_redirect) ? ops->override_redirect(w, enabled) : 0;
}

int tg_window_custom_caption(tg_window *w, int enabled) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->custom_caption) ? ops->custom_caption(w, enabled) : 0;
}

int tg_window_caption_action(tg_window *w, int action) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->caption_action) ? ops->caption_action(w, action) : 0;
}

int tg_window_caption_state(tg_window *w) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->caption_state) ? ops->caption_state(w) : 0;
}

int tg_linux_alpha(tg_window *w, double alpha) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->alpha) ? ops->alpha(w, alpha) : 0;
}

int tg_linux_topmost(tg_window *w, int enabled) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->topmost) ? ops->topmost(w, enabled) : 0;
}

int tg_linux_focus(tg_window *w) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->focus) ? ops->focus(w) : 0;
}

int tg_linux_stack(tg_window *w, int raised) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->stack) ? ops->stack(w, raised) : 0;
}

int tg_linux_client_size(tg_window *w, int *width, int *height) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->client_size) ? ops->client_size(w, width, height) : 0;
}

int tg_linux_window_fd(const tg_window *w) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->window_fd) ? ops->window_fd(w) : -1;
}

unsigned long tg_linux_window_id(const tg_window *w) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->window_id) ? ops->window_id(w) : 0;
}

int tg_linux_clipboard_put(tg_window *w, const char *utf8) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->clipboard_put) ? ops->clipboard_put(w, utf8) : 0;
}

int tg_linux_clipboard_get(tg_window *w, char *out, size_t cap) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->clipboard_get) ? ops->clipboard_get(w, out, cap) : 0;
}

const char *tg_linux_windowing_system(const tg_window *w) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->windowing_system) ? ops->windowing_system : "x11";
}

const char *tg_window_backend_name(const tg_window *w) {
    const tg_linux_window_ops *ops = window_ops(w);
    return (ops && ops->name) ? ops->name : "none";
}

const char *tg_window_dpi_awareness_name(void) {
#if defined(TKGPU_WAYLAND_HOST) && defined(TKGPU_X11_RANDR)
    return "per-monitor-wayland-xrandr";
#elif defined(TKGPU_WAYLAND_HOST)
    return "per-monitor-wayland";
#elif defined(TKGPU_X11_RANDR)
    return "per-monitor-xrandr";
#else
    return "xft-dpi";
#endif
}
