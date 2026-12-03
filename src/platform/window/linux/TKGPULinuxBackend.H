#ifndef TKGPU_LINUX_BACKEND_H
#define TKGPU_LINUX_BACKEND_H
#include "../../../compat/tk/TKGPUWindow.H"

typedef struct tg_linux_window_ops {
    const char *name;
    const char *windowing_system;
    int (*open)(tg_window *w);
    void (*close_native)(tg_window *w);
    void (*free_native)(tg_window *w);
    int (*poll_native)(tg_window *w);
    int (*set_title)(tg_window *w, const char *title);
    int (*set_size)(tg_window *w, int width, int height);
    int (*set_geometry)(tg_window *w, int width, int height, int pos, int x, int y, int nx, int ny);
    int (*limits)(tg_window *w);
    int (*screen)(tg_window *w, int *width, int *height);
    int (*origin)(tg_window *w, int *x, int *y);
    int (*set_visible)(tg_window *w, int visible);
    int (*override_redirect)(tg_window *w, int enabled);
    int (*custom_caption)(tg_window *w, int enabled);
    int (*caption_action)(tg_window *w, int action);
    int (*caption_state)(tg_window *w);
    int (*alpha)(tg_window *w, double alpha);
    int (*topmost)(tg_window *w, int enabled);
    int (*focus)(tg_window *w);
    int (*stack)(tg_window *w, int raised);
    int (*client_size)(tg_window *w, int *width, int *height);
    int (*window_fd)(const tg_window *w);
    unsigned long (*window_id)(const tg_window *w);
    int (*clipboard_put)(tg_window *w, const char *utf8);
    int (*clipboard_get)(tg_window *w, char *out, size_t cap);
} tg_linux_window_ops;

#ifdef TKGPU_X11_HOST
extern const tg_linux_window_ops tg_x11_window_ops;
#endif

#ifdef TKGPU_WAYLAND_HOST
extern const tg_linux_window_ops tg_wayland_window_ops;
#endif

#endif
