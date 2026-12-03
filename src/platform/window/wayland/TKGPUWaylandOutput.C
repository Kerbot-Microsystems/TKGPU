#include "TKGPUWaylandOutput.H"
#include <string.h>

static void output_geometry(void *data, struct wl_output *output, int32_t x, int32_t y,
                            int32_t phys_w, int32_t phys_h, int32_t subpixel,
                            const char *make, const char *model, int32_t transform) {
    (void)output; (void)x; (void)y; (void)subpixel; (void)make; (void)model; (void)transform;
    tg_wl_output_info *info = (tg_wl_output_info *)data;
    if(!info) return;
    info->phys_w = phys_w;
    info->phys_h = phys_h;
}

static void output_mode(void *data, struct wl_output *output, uint32_t flags,
                        int32_t width, int32_t height, int32_t refresh) {
    (void)output; (void)refresh;
    tg_wl_output_info *info = (tg_wl_output_info *)data;
    if(!info) return;
    if(flags & WL_OUTPUT_MODE_CURRENT) {
        info->width = width;
        info->height = height;
    }
}

static void output_done(void *data, struct wl_output *output) {
    (void)output;
    tg_wl_output_info *info = (tg_wl_output_info *)data;
    if(info && info->owner) tg_wl_output_recompute_scale(info->owner);
}

static void output_scale(void *data, struct wl_output *output, int32_t factor) {
    (void)output;
    tg_wl_output_info *info = (tg_wl_output_info *)data;
    if(!info) return;
    info->scale = factor > 0 ? factor : 1;
}

#ifdef WL_OUTPUT_NAME_SINCE_VERSION
static void output_name(void *data, struct wl_output *output, const char *name) {
    (void)data; (void)output; (void)name;
}
#endif

#ifdef WL_OUTPUT_DESCRIPTION_SINCE_VERSION
static void output_description(void *data, struct wl_output *output, const char *desc) {
    (void)data; (void)output; (void)desc;
}
#endif

static const struct wl_output_listener g_output_listener = {
    output_geometry,
    output_mode,
    output_done,
    output_scale
#ifdef WL_OUTPUT_NAME_SINCE_VERSION
    , output_name
#endif
#ifdef WL_OUTPUT_DESCRIPTION_SINCE_VERSION
    , output_description
#endif
};

void tg_wl_output_bind(tg_wl_window *n, struct wl_registry *registry, uint32_t name, uint32_t version) {
    if(!n || !registry || n->output_count >= TG_WL_MAX_OUTPUTS) return;
    uint32_t bind_ver = version < 2 ? version : 2;
#ifdef WL_OUTPUT_DESCRIPTION_SINCE_VERSION
    if(version >= 4) bind_ver = 4;
#endif
    struct wl_output *out = (struct wl_output *)wl_registry_bind(registry, name, &wl_output_interface, bind_ver);
    if(!out) return;
    tg_wl_output_info *info = &n->outputs[n->output_count++];
    memset(info, 0, sizeof *info);
    info->owner = n;
    info->name = name;
    info->output = out;
    info->scale = 1;
    wl_output_add_listener(out, &g_output_listener, info);
}

void tg_wl_output_remove(tg_wl_window *n, uint32_t name) {
    if(!n) return;
    for(unsigned k = 0; k < n->output_count; k++) {
        if(n->outputs[k].name == name) {
            if(n->outputs[k].output) wl_output_destroy(n->outputs[k].output);
            if(k + 1 < n->output_count) {
                memmove(&n->outputs[k], &n->outputs[k + 1], (n->output_count - k - 1) * sizeof n->outputs[0]);
            }
            n->output_count--;
            tg_wl_output_recompute_scale(n);
            return;
        }
    }
}

void tg_wl_output_destroy_all(tg_wl_window *n) {
    if(!n) return;
    for(unsigned k = 0; k < n->output_count; k++) {
        if(n->outputs[k].output) wl_output_destroy(n->outputs[k].output);
    }
    n->output_count = 0;
}

static void surface_enter(void *data, struct wl_surface *surface, struct wl_output *output) {
    (void)surface;
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n) return;
    for(unsigned k = 0; k < n->output_count; k++) {
        if(n->outputs[k].output == output) {
            n->outputs[k].entered = 1;
            break;
        }
    }
    tg_wl_output_recompute_scale(n);
}

static void surface_leave(void *data, struct wl_surface *surface, struct wl_output *output) {
    (void)surface;
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n) return;
    for(unsigned k = 0; k < n->output_count; k++) {
        if(n->outputs[k].output == output) {
            n->outputs[k].entered = 0;
            break;
        }
    }
    tg_wl_output_recompute_scale(n);
}

#ifdef WL_SURFACE_PREFERRED_BUFFER_SCALE_SINCE_VERSION
static void surface_preferred_buffer_scale(void *data, struct wl_surface *surface, int32_t factor) {
    (void)surface;
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n || factor <= 0) return;
    n->integer_scale = factor;
    tg_wl_output_recompute_scale(n);
}

static void surface_preferred_buffer_transform(void *data, struct wl_surface *surface, uint32_t transform) {
    (void)data; (void)surface; (void)transform;
}
#endif

static const struct wl_surface_listener g_surface_listener = {
    surface_enter,
    surface_leave
#ifdef WL_SURFACE_PREFERRED_BUFFER_SCALE_SINCE_VERSION
    , surface_preferred_buffer_scale
    , surface_preferred_buffer_transform
#endif
};

#ifdef TKGPU_WL_HAVE_FRACTIONAL_SCALE
static void fractional_preferred_scale(void *data, struct wp_fractional_scale_v1 *obj, uint32_t scale) {
    (void)obj;
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n || scale == 0) return;
    n->fractional_scale_120 = scale;
    tg_wl_output_recompute_scale(n);
}

static const struct wp_fractional_scale_v1_listener g_fractional_listener = {
    fractional_preferred_scale
};
#endif

void tg_wl_surface_attach_scale(tg_wl_window *n) {
    if(!n || !n->surface) return;
    wl_surface_add_listener(n->surface, &g_surface_listener, n);
#ifdef TKGPU_WL_HAVE_VIEWPORTER
    if(n->viewporter && !n->viewport) {
        n->viewport = wp_viewporter_get_viewport(n->viewporter, n->surface);
    }
#endif
#ifdef TKGPU_WL_HAVE_FRACTIONAL_SCALE
    if(n->fractional_mgr && !n->fractional_scale) {
        n->fractional_scale = wp_fractional_scale_manager_v1_get_fractional_scale(n->fractional_mgr, n->surface);
        if(n->fractional_scale) {
            wp_fractional_scale_v1_add_listener(n->fractional_scale, &g_fractional_listener, n);
        }
    }
#endif
}

void tg_wl_output_recompute_scale(tg_wl_window *n) {
    if(!n) return;
    int max_int_scale = 0;
    for(unsigned k = 0; k < n->output_count; k++) {
        if(n->outputs[k].entered && n->outputs[k].scale > max_int_scale) {
            max_int_scale = n->outputs[k].scale;
        }
    }
    if(max_int_scale <= 0 && n->integer_scale > 0) max_int_scale = n->integer_scale;
    if(max_int_scale <= 0) {
        for(unsigned k = 0; k < n->output_count; k++) {
            if(n->outputs[k].scale > max_int_scale) max_int_scale = n->outputs[k].scale;
        }
    }
    if(max_int_scale <= 0) max_int_scale = 1;
    if(max_int_scale > 8) max_int_scale = 8;

    unsigned next_scale_120 = (unsigned)max_int_scale * 120u;
    int use_fractional = 0;
#if defined(TKGPU_WL_HAVE_FRACTIONAL_SCALE) && defined(TKGPU_WL_HAVE_VIEWPORTER)
    if(n->fractional_scale_120 >= 60u && n->fractional_scale_120 <= 960u && n->viewport) {
        next_scale_120 = n->fractional_scale_120;
        use_fractional = 1;
    }
#endif

    n->integer_scale = max_int_scale;
    int scale_changed = (n->scale_120 != next_scale_120);
    n->scale_120 = next_scale_120;

    int next_pw = use_fractional ? tg_wl_to_phys((double)n->logical_w, next_scale_120) : (n->logical_w * max_int_scale);
    int next_ph = use_fractional ? tg_wl_to_phys((double)n->logical_h, next_scale_120) : (n->logical_h * max_int_scale);
    if(next_pw < 1) next_pw = 1;
    if(next_ph < 1) next_ph = 1;
    if(next_pw > 16384) next_pw = 16384;
    if(next_ph > 16384) next_ph = 16384;

    int size_changed = (next_pw != n->pixel_w || next_ph != n->pixel_h);
    n->pixel_w = next_pw;
    n->pixel_h = next_ph;

    if(n->owner) {
        unsigned next_dpi = tg_dpi_clamp((next_scale_120 * (unsigned)TG_DPI_DEFAULT + 60u) / 120u);
        if(!n->owner->dpi_override && next_dpi != n->owner->dpi) {
            (void)tg_window_apply_dpi(n->owner, next_dpi);
        }
        if(scale_changed || size_changed) {
            n->force_full_upload = 1;
            n->owner->dirty = 1;
            n->owner->layout_dirty = 1;
            if(n->configured) {
                tg_window_input(n->owner, TG_CONFIGURE, n->pixel_w, n->pixel_h, 0);
            }
        }
    }
}

int tg_wl_output_screen_size(const tg_wl_window *n, int *width, int *height) {
    if(!n || !width || !height) return 0;
    for(unsigned k = 0; k < n->output_count; k++) {
        if(n->outputs[k].entered && n->outputs[k].width > 0 && n->outputs[k].height > 0) {
            *width = n->outputs[k].width;
            *height = n->outputs[k].height;
            return 1;
        }
    }
    for(unsigned k = 0; k < n->output_count; k++) {
        if(n->outputs[k].width > 0 && n->outputs[k].height > 0) {
            *width = n->outputs[k].width;
            *height = n->outputs[k].height;
            return 1;
        }
    }
    *width = 1920;
    *height = 1080;
    return 1;
}
