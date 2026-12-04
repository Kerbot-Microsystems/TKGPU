#define _POSIX_C_SOURCE 200809L
#include "TKGPUWaylandInternal.H"
#include "TKGPUWaylandShm.H"
#include "TKGPUWaylandOutput.H"
#include "TKGPUWaylandInput.H"
#include "TKGPUWaylandData.H"
#include "TKGPUWaylandIme.H"
#include "TKGPUWaylandEgl.H"
#include "../../time/TKGPUClock.H"
#include <errno.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>

static void wm_base_ping(void *data, struct xdg_wm_base *wm_base, uint32_t serial) {
    (void)data;
    xdg_wm_base_pong(wm_base, serial);
}

static const struct xdg_wm_base_listener g_wm_base_listener = {
    wm_base_ping
};

static void registry_global(void *data, struct wl_registry *registry,
                            uint32_t name, const char *interface, uint32_t version) {
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n || !interface) return;
    if(!strcmp(interface, wl_compositor_interface.name) && !n->compositor) {
        uint32_t v = version < 4 ? version : 4;
#ifdef WL_SURFACE_PREFERRED_BUFFER_SCALE_SINCE_VERSION
        if(version >= 6) v = 6;
#endif
        n->compositor = (struct wl_compositor *)wl_registry_bind(registry, name, &wl_compositor_interface, v);
    } else if(!strcmp(interface, wl_shm_interface.name) && !n->shm_global) {
        n->shm_global = (struct wl_shm *)wl_registry_bind(registry, name, &wl_shm_interface, 1);
    } else if(!strcmp(interface, xdg_wm_base_interface.name) && !n->wm_base) {
        uint32_t v = version < 2 ? version : 2;
        n->wm_base = (struct xdg_wm_base *)wl_registry_bind(registry, name, &xdg_wm_base_interface, v);
        if(n->wm_base) xdg_wm_base_add_listener(n->wm_base, &g_wm_base_listener, n);
    } else if(!strcmp(interface, wl_seat_interface.name)) {
        tg_wl_input_bind_seat(n, registry, name, version);
    } else if(!strcmp(interface, wl_output_interface.name)) {
        tg_wl_output_bind(n, registry, name, version);
    } else if(!strcmp(interface, wl_data_device_manager_interface.name)) {
        tg_wl_data_bind_manager(n, registry, name, version);
    }
#ifdef TKGPU_WL_HAVE_TEXT_INPUT
    else if(!strcmp(interface, zwp_text_input_manager_v3_interface.name)) {
        tg_wl_ime_bind_manager(n, registry, name, version);
    }
#endif
#ifdef TKGPU_WL_HAVE_VIEWPORTER
    else if(!strcmp(interface, wp_viewporter_interface.name) && !n->viewporter) {
        n->viewporter = (struct wp_viewporter *)wl_registry_bind(registry, name, &wp_viewporter_interface, 1);
    }
#endif
#ifdef TKGPU_WL_HAVE_FRACTIONAL_SCALE
    else if(!strcmp(interface, wp_fractional_scale_manager_v1_interface.name) && !n->fractional_mgr) {
        n->fractional_mgr = (struct wp_fractional_scale_manager_v1 *)wl_registry_bind(
            registry, name, &wp_fractional_scale_manager_v1_interface, 1);
    }
#endif
#ifdef TKGPU_WL_HAVE_XDG_DECORATION
    else if(!strcmp(interface, zxdg_decoration_manager_v1_interface.name) && !n->decoration_mgr) {
        n->decoration_mgr = (struct zxdg_decoration_manager_v1 *)wl_registry_bind(
            registry, name, &zxdg_decoration_manager_v1_interface, 1);
    }
#endif
}

static void registry_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
    (void)registry;
    tg_wl_output_remove((tg_wl_window *)data, name);
}

static const struct wl_registry_listener g_registry_listener = {
    registry_global,
    registry_global_remove
};

static void xdg_surface_configure(void *data, struct xdg_surface *xdg_surface, uint32_t serial) {
    tg_wl_window *n = (tg_wl_window *)data;
    xdg_surface_ack_configure(xdg_surface, serial);
    if(!n) return;
    n->configured = 1;
    if(n->pending_logical_w > 0 && n->pending_logical_h > 0 &&
       (n->pending_logical_w != n->logical_w || n->pending_logical_h != n->logical_h)) {
        n->logical_w = n->pending_logical_w;
        n->logical_h = n->pending_logical_h;
        tg_wl_output_recompute_scale(n);
    } else if(n->owner) {
        n->owner->dirty = 1;
        n->force_full_upload = 1;
    }
}

static const struct xdg_surface_listener g_xdg_surface_listener = {
    xdg_surface_configure
};

static void xdg_toplevel_configure(void *data, struct xdg_toplevel *toplevel,
                                   int32_t width, int32_t height, struct wl_array *states) {
    (void)toplevel; (void)states;
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n) return;
    if(width > 0 && height > 0) {
        n->pending_logical_w = width;
        n->pending_logical_h = height;
    }
}

static void xdg_toplevel_close(void *data, struct xdg_toplevel *toplevel) {
    (void)toplevel;
    tg_wl_window *n = (tg_wl_window *)data;
    if(n && n->owner) tg_window_request_close(n->owner);
}

#ifdef XDG_TOPLEVEL_CONFIGURE_BOUNDS_SINCE_VERSION
static void xdg_toplevel_configure_bounds(void *data, struct xdg_toplevel *toplevel,
                                          int32_t width, int32_t height) {
    (void)data; (void)toplevel; (void)width; (void)height;
}
#endif

#ifdef XDG_TOPLEVEL_WM_CAPABILITIES_SINCE_VERSION
static void xdg_toplevel_wm_capabilities(void *data, struct xdg_toplevel *toplevel,
                                         struct wl_array *capabilities) {
    (void)data; (void)toplevel; (void)capabilities;
}
#endif

static const struct xdg_toplevel_listener g_xdg_toplevel_listener = {
    xdg_toplevel_configure,
    xdg_toplevel_close
#ifdef XDG_TOPLEVEL_CONFIGURE_BOUNDS_SINCE_VERSION
    , xdg_toplevel_configure_bounds
#endif
#ifdef XDG_TOPLEVEL_WM_CAPABILITIES_SINCE_VERSION
    , xdg_toplevel_wm_capabilities
#endif
};

#ifdef TKGPU_WL_HAVE_XDG_DECORATION
static void decoration_configure(void *data, struct zxdg_toplevel_decoration_v1 *dec, uint32_t mode) {
    (void)dec;
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n) return;
    n->csd_enabled = (mode == ZXDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE) ? 1 : 0;
}

static const struct zxdg_toplevel_decoration_v1_listener g_decoration_listener = {
    decoration_configure
};
#endif

static int wl_create_shell_objects(tg_wl_window *n, tg_window *w) {
    if(!n || !n->compositor || !n->wm_base) return 0;
    if(n->surface) return 1;
    n->surface = wl_compositor_create_surface(n->compositor);
    if(!n->surface) return 0;
    n->surface_id = (unsigned long)wl_proxy_get_id((struct wl_proxy *)n->surface);
    tg_wl_surface_attach_scale(n);

    n->xdg_surface = xdg_wm_base_get_xdg_surface(n->wm_base, n->surface);
    if(!n->xdg_surface) return 0;
    xdg_surface_add_listener(n->xdg_surface, &g_xdg_surface_listener, n);

    n->toplevel = xdg_surface_get_toplevel(n->xdg_surface);
    if(!n->toplevel) return 0;
    xdg_toplevel_add_listener(n->toplevel, &g_xdg_toplevel_listener, n);

    const char *app_class = getenv("TKGPU_APP_CLASS");
    xdg_toplevel_set_app_id(n->toplevel, (app_class && *app_class) ? app_class : "TKGPU");
    xdg_toplevel_set_title(n->toplevel, w->title[0] ? w->title : "tk");

#ifdef TKGPU_WL_HAVE_XDG_DECORATION
    if(n->decoration_mgr && !w->override_redirect) {
        n->decoration = zxdg_decoration_manager_v1_get_toplevel_decoration(n->decoration_mgr, n->toplevel);
        if(n->decoration) {
            zxdg_toplevel_decoration_v1_add_listener(n->decoration, &g_decoration_listener, n);
            zxdg_toplevel_decoration_v1_set_mode(n->decoration, ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
        }
    } else if(!w->override_redirect) {
        n->csd_enabled = 1;
    }
#else
    if(!w->override_redirect) n->csd_enabled = 1;
#endif

    n->configured = 0;
    wl_surface_commit(n->surface);
    wl_display_roundtrip(n->display);
    return 1;
}

static void wl_destroy_shell_objects(tg_wl_window *n) {
    if(!n) return;
    tg_wl_egl_destroy(n);
    tg_wl_shm_destroy(&n->shm);
#ifdef TKGPU_WL_HAVE_XDG_DECORATION
    if(n->decoration) { zxdg_toplevel_decoration_v1_destroy(n->decoration); n->decoration = NULL; }
#endif
#ifdef TKGPU_WL_HAVE_FRACTIONAL_SCALE
    if(n->fractional_scale) { wp_fractional_scale_v1_destroy(n->fractional_scale); n->fractional_scale = NULL; }
#endif
#ifdef TKGPU_WL_HAVE_VIEWPORTER
    if(n->viewport) { wp_viewport_destroy(n->viewport); n->viewport = NULL; }
#endif
    if(n->toplevel) { xdg_toplevel_destroy(n->toplevel); n->toplevel = NULL; }
    if(n->xdg_surface) { xdg_surface_destroy(n->xdg_surface); n->xdg_surface = NULL; }
    if(n->surface) { wl_surface_destroy(n->surface); n->surface = NULL; }
    n->configured = 0;
    n->mapped = 0;
    n->surface_id = 0;
}

static void wl_free_native(tg_window *w);

static int wl_open(tg_window *w) {
    tg_wl_window *n = calloc(1, sizeof *n);
    if(!n) return 0;
    n->owner = w;
    n->scale_120 = 120u;
    n->integer_scale = 1;
    n->logical_w = w->requested_width > 0 ? w->requested_width : 640;
    n->logical_h = w->requested_height > 0 ? w->requested_height : 480;
    n->pixel_w = n->logical_w;
    n->pixel_h = n->logical_h;

    n->display = wl_display_connect(NULL);
    if(!n->display) {
        free(n);
        return 0;
    }
    n->registry = wl_display_get_registry(n->display);
    if(!n->registry) {
        wl_display_disconnect(n->display);
        free(n);
        return 0;
    }
    wl_registry_add_listener(n->registry, &g_registry_listener, n);
    wl_display_roundtrip(n->display);
    wl_display_roundtrip(n->display);

    if(!n->compositor || !n->shm_global || !n->wm_base) {
        w->native = n;
        wl_free_native(w);
        return 0;
    }

    w->native = n;
    w->map_pending = 1;
    {
        const char *gp = getenv("TKGPU_GPU_PRESENT");
        n->gpu_present_enabled = (gp && *gp && strcmp(gp, "0") != 0) ? 1 : 0;
        const char *gr=getenv("TKGPU_GPU_RASTER");
        w->gpu_raster_enabled=gr&&!strcmp(gr,"1");
        if(w->gpu_raster_enabled)n->gpu_present_enabled=1;
    }
    tg_wl_output_recompute_scale(n);
    return 1;
}

static void wl_close_native(tg_window *w) {
    tg_wl_window *n = w ? (tg_wl_window *)w->native : NULL;
    if(n) {
        wl_destroy_shell_objects(n);
        if(n->display) wl_display_flush(n->display);
    }
    if(w) w->alive = 0;
}

static void wl_free_native(tg_window *w) {
    tg_wl_window *n = w ? (tg_wl_window *)w->native : NULL;
    if(!n) return;
    wl_close_native(w);
    tg_wl_ime_destroy(n);
    tg_wl_data_destroy(n);
    tg_wl_input_destroy(n);
    tg_wl_output_destroy_all(n);
#ifdef TKGPU_WL_HAVE_XDG_DECORATION
    if(n->decoration_mgr) { zxdg_decoration_manager_v1_destroy(n->decoration_mgr); n->decoration_mgr = NULL; }
#endif
#ifdef TKGPU_WL_HAVE_FRACTIONAL_SCALE
    if(n->fractional_mgr) { wp_fractional_scale_manager_v1_destroy(n->fractional_mgr); n->fractional_mgr = NULL; }
#endif
#ifdef TKGPU_WL_HAVE_VIEWPORTER
    if(n->viewporter) { wp_viewporter_destroy(n->viewporter); n->viewporter = NULL; }
#endif
    if(n->wm_base) { xdg_wm_base_destroy(n->wm_base); n->wm_base = NULL; }
    if(n->shm_global) { wl_shm_destroy(n->shm_global); n->shm_global = NULL; }
    if(n->compositor) { wl_compositor_destroy(n->compositor); n->compositor = NULL; }
    if(n->registry) { wl_registry_destroy(n->registry); n->registry = NULL; }
    if(n->display) { wl_display_disconnect(n->display); n->display = NULL; }
    free(n);
    w->native = NULL;
}

static int wl_pump_nonblocking(tg_wl_window *n) {
    if(!n || !n->display) return 0;
    int dispatched = 0;
    while(wl_display_prepare_read(n->display) != 0) {
        int rc = wl_display_dispatch_pending(n->display);
        if(rc < 0) return -1;
        dispatched += rc;
    }
    if(wl_display_flush(n->display) < 0 && errno != EAGAIN) {
        wl_display_cancel_read(n->display);
        return -1;
    }
    struct pollfd pfd;
    pfd.fd = wl_display_get_fd(n->display);
    pfd.events = POLLIN;
    pfd.revents = 0;
    if(poll(&pfd, 1, 0) > 0 && (pfd.revents & POLLIN)) {
        if(wl_display_read_events(n->display) < 0) return -1;
        int rc = wl_display_dispatch_pending(n->display);
        if(rc < 0) return -1;
        dispatched += rc;
    } else {
        wl_display_cancel_read(n->display);
    }
    return dispatched;
}

static int wl_poll_native(tg_window *w) {
    tg_wl_window *n = w ? (tg_wl_window *)w->native : NULL;
    if(!n || !n->display) return 0;

    int events = wl_pump_nonblocking(n);
    if(events < 0) {
        w->alive = 0;
        return 0;
    }

    if(w->map_pending && !w->withdrawn) {
        tg_window_fit_override(w);
        if(!n->surface && !wl_create_shell_objects(n, w)) return events > 0;
        w->map_pending = 0;
        n->mapped = 1;
        n->force_full_upload = 1;
        w->dirty = 1;
        w->layout_dirty = 1;
    }

    int painted = 0;
    if(!w->withdrawn && n->surface && n->configured &&
       (w->dirty || w->layout_dirty || n->force_full_upload)) {
        uint64_t begin = 0, end = 0;
        (void)tg_clock_now(&begin);
        (void)tg_window_select(w, n->pixel_w, n->pixel_h);
        int direct=0;
        if(w->gpu_raster_enabled&&!w->gpu_raster_failed) {
            direct=tg_wl_egl_raster(n);
            if(direct<0)w->gpu_raster_failed=1;
            if(direct<=0) { w->gpu_raster_active=0;w->dirty=1; }
        }
        int changed = direct>0?0:tg_window_refresh(w, n->pixel_w, n->pixel_h);
        if(direct>0) { painted=1;n->force_full_upload=0; }

        if(changed || n->force_full_upload || direct>0) {
            int ok = direct>0;
            if(!ok && n->gpu_present_enabled) {
                ok = tg_wl_egl_present(n, w->canvas);
                if(ok) {
                    w->gpu_present_active = 1;
                    w->gpu_frames++;
                    n->force_full_upload = 0;
                } else {
                    n->gpu_present_enabled = 0;
                    w->gpu_present_active = 0;
                }
            }
            if(!ok) {
                ok = tg_wl_shm_present(n, w->canvas, changed, n->force_full_upload);
            }
            if(ok) {
                painted = 1;
                (void)tg_clock_now(&end);
                w->present_frames++;
                w->last_frame_us = end >= begin ? (end - begin) * 1000u : 0u;
                w->present_time_us += w->last_frame_us;
            }
        }
    }
    return events > 0 || painted;
}

static int wl_set_title(tg_window *w, const char *title) {
    tg_wl_window *n = w ? (tg_wl_window *)w->native : NULL;
    if(!n || !title) return 0;
    if(n->toplevel) {
        xdg_toplevel_set_title(n->toplevel, title);
        wl_display_flush(n->display);
    }
    return 1;
}

static int wl_set_size(tg_window *w, int width, int height) {
    tg_wl_window *n = w ? (tg_wl_window *)w->native : NULL;
    if(!n || width <= 0 || height <= 0) return 0;
    n->logical_w = tg_wl_to_logical(width, n->scale_120);
    n->logical_h = tg_wl_to_logical(height, n->scale_120);
    n->pixel_w = width;
    n->pixel_h = height;
    n->force_full_upload = 1;
    w->dirty = 1;
    w->layout_dirty = 1;
    return 1;
}

static int wl_set_geometry(tg_window *w, int width, int height, int pos, int x, int y, int nx, int ny) {
    /* Wayland xdg_toplevel windows do not accept client-specified global screen coordinates. */
    (void)pos; (void)x; (void)y; (void)nx; (void)ny;
    return wl_set_size(w, width, height);
}

static int wl_limits(tg_window *w) {
    tg_wl_window *n = w ? (tg_wl_window *)w->native : NULL;
    if(!n) return 0;
    if(n->toplevel) {
        int min_w = tg_wl_to_logical(w->resize_x ? w->min_width : w->requested_width, n->scale_120);
        int min_h = tg_wl_to_logical(w->resize_y ? w->min_height : w->requested_height, n->scale_120);
        int max_w = (w->resize_x && w->max_width < 16384) ? tg_wl_to_logical(w->max_width, n->scale_120) :
                    (!w->resize_x ? tg_wl_to_logical(w->requested_width, n->scale_120) : 0);
        int max_h = (w->resize_y && w->max_height < 16384) ? tg_wl_to_logical(w->max_height, n->scale_120) :
                    (!w->resize_y ? tg_wl_to_logical(w->requested_height, n->scale_120) : 0);
        xdg_toplevel_set_min_size(n->toplevel, min_w, min_h);
        xdg_toplevel_set_max_size(n->toplevel, max_w, max_h);
        wl_display_flush(n->display);
    }
    return 1;
}

static int wl_screen(tg_window *w, int *width, int *height) {
    tg_wl_window *n = w ? (tg_wl_window *)w->native : NULL;
    return tg_wl_output_screen_size(n, width, height);
}

static int wl_origin(tg_window *w, int *x, int *y) {
    if(!w || !w->native || !x || !y) return 0;
    /* Wayland intentionally hides global surface coordinates from clients. */
    *x = 0;
    *y = 0;
    return 1;
}

static int wl_set_visible(tg_window *w, int visible) {
    tg_wl_window *n = w ? (tg_wl_window *)w->native : NULL;
    if(!n) return 0;
    if(visible) {
        w->map_pending = 1;
        w->dirty = 1;
        w->layout_dirty = 1;
        n->force_full_upload = 1;
    } else {
        w->map_pending = 0;
        wl_destroy_shell_objects(n);
        if(n->display) wl_display_flush(n->display);
    }
    return 1;
}

static int wl_override(tg_window *w, int enabled) {
    if(!w || !w->native) return 0;
    w->override_redirect = enabled ? 1 : 0;
    w->dirty = 1;
    w->layout_dirty = 1;
    return 1;
}

static int wl_custom_caption(tg_window *w, int enabled) {
    tg_wl_window *n = w ? (tg_wl_window *)w->native : NULL;
    if(!n) return 0;
    n->csd_enabled = enabled ? 1 : 0;
#ifdef TKGPU_WL_HAVE_XDG_DECORATION
    if(n->decoration) {
        zxdg_toplevel_decoration_v1_set_mode(n->decoration,
            enabled ? ZXDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE : ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
        wl_display_flush(n->display);
    }
#endif
    return 1;
}
static int wl_caption_action(tg_window *w, int action) {
    tg_wl_window *n = w ? (tg_wl_window *)w->native : NULL;
    if(!n || !n->toplevel) return 0;
    if(action == 2) {
        xdg_toplevel_set_minimized(n->toplevel);
        wl_display_flush(n->display);
        return 1;
    }
    if(action == 1) {
        xdg_toplevel_set_maximized(n->toplevel);
        wl_display_flush(n->display);
        return 1;
    }
    return 0;
}
static int wl_caption_state(tg_window *w) { (void)w; return 0; }
static int wl_alpha(tg_window *w, double alpha) { (void)w; (void)alpha; return 1; }
static int wl_topmost(tg_window *w, int enabled) { (void)w; (void)enabled; return 1; }
static int wl_focus(tg_window *w) { (void)w; return 1; }
static int wl_stack(tg_window *w, int raised) { (void)w; (void)raised; return 1; }

static int wl_client_size(tg_window *w, int *width, int *height) {
    tg_wl_window *n = w ? (tg_wl_window *)w->native : NULL;
    if(!n || !width || !height) return 0;
    *width = n->pixel_w;
    *height = n->pixel_h;
    return 1;
}

static int wl_window_fd(const tg_window *w) {
    const tg_wl_window *n = w ? (const tg_wl_window *)w->native : NULL;
    return (n && n->display) ? wl_display_get_fd(n->display) : -1;
}

static unsigned long wl_window_id(const tg_window *w) {
    const tg_wl_window *n = w ? (const tg_wl_window *)w->native : NULL;
    return n ? n->surface_id : 0;
}

static int wl_clipboard_put(tg_window *w, const char *utf8) {
    tg_wl_window *n = w ? (tg_wl_window *)w->native : NULL;
    return tg_wl_clipboard_put(n, utf8);
}

static int wl_clipboard_get(tg_window *w, char *out, size_t cap) {
    tg_wl_window *n = w ? (tg_wl_window *)w->native : NULL;
    return tg_wl_clipboard_get(n, out, cap);
}

const tg_linux_window_ops tg_wayland_window_ops = {
    "wayland",
    "wayland",
    wl_open,
    wl_close_native,
    wl_free_native,
    wl_poll_native,
    wl_set_title,
    wl_set_size,
    wl_set_geometry,
    wl_limits,
    wl_screen,
    wl_origin,
    wl_set_visible,
    wl_override,
    wl_custom_caption,
    wl_caption_action,
    wl_caption_state,
    wl_alpha,
    wl_topmost,
    wl_focus,
    wl_stack,
    wl_client_size,
    wl_window_fd,
    wl_window_id,
    wl_clipboard_put,
    wl_clipboard_get
};
