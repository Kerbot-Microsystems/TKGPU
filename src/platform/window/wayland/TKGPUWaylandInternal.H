#ifndef TKGPU_WAYLAND_INTERNAL_H
#define TKGPU_WAYLAND_INTERNAL_H

#include "../../../compat/tk/TKGPUWindow.H"
#include "../linux/TKGPULinuxBackend.H"
#include "../../display/TKGPUDisplayScale.H"
#include <wayland-client.h>
#include "xdg-shell-client-protocol.h"
#ifdef TKGPU_WL_HAVE_VIEWPORTER
#include "viewporter-client-protocol.h"
#endif
#ifdef TKGPU_WL_HAVE_FRACTIONAL_SCALE
#include "fractional-scale-v1-client-protocol.h"
#endif
#ifdef TKGPU_WL_HAVE_XDG_DECORATION
#include "xdg-decoration-unstable-v1-client-protocol.h"
#endif
#ifdef TKGPU_WL_HAVE_TEXT_INPUT
#include "text-input-unstable-v3-client-protocol.h"
#endif
#ifdef TKGPU_WL_HAVE_CURSOR
#include <wayland-cursor.h>
#endif
#include <xkbcommon/xkbcommon.h>
#include <stddef.h>
#include <stdint.h>

enum { TG_WL_MAX_OUTPUTS = 16 };

typedef struct {
    struct wl_buffer *buffer;
    void *data;
    size_t size;
    int width;
    int height;
    int stride;
    int busy;
} tg_wl_shm_slot;

typedef struct {
    tg_wl_shm_slot slots[2];
} tg_wl_shm;

typedef struct {
    struct tg_wl_window *owner;
    uint32_t name;
    struct wl_output *output;
    int scale;
    int width;
    int height;
    int phys_w;
    int phys_h;
    int entered;
} tg_wl_output_info;

typedef struct tg_wl_window {
    tg_window *owner;
    struct wl_display *display;
    struct wl_registry *registry;
    struct wl_compositor *compositor;
    struct wl_shm *shm_global;
    struct xdg_wm_base *wm_base;
    struct wl_seat *seat;
    struct wl_pointer *pointer;
    struct wl_keyboard *keyboard;

    struct wl_surface *surface;
    struct xdg_surface *xdg_surface;
    struct xdg_toplevel *toplevel;
#ifdef TKGPU_WL_HAVE_VIEWPORTER
    struct wp_viewporter *viewporter;
    struct wp_viewport *viewport;
#endif
#ifdef TKGPU_WL_HAVE_FRACTIONAL_SCALE
    struct wp_fractional_scale_manager_v1 *fractional_mgr;
    struct wp_fractional_scale_v1 *fractional_scale;
#endif
#ifdef TKGPU_WL_HAVE_XDG_DECORATION
    struct zxdg_decoration_manager_v1 *decoration_mgr;
    struct zxdg_toplevel_decoration_v1 *decoration;
#endif
#ifdef TKGPU_WL_HAVE_CURSOR
    struct wl_cursor_theme *cursor_theme;
    struct wl_surface *cursor_surface;
    int cursor_theme_scale;
    char cursor_name[32];
#endif

    struct wl_data_device_manager *data_mgr;
    struct wl_data_device *data_device;
    struct wl_data_source *data_source;
    struct wl_data_offer *selection_offer;
    struct wl_data_offer *dnd_offer;
    char *clip_text;

#ifdef TKGPU_WL_HAVE_TEXT_INPUT
    struct zwp_text_input_manager_v3 *text_input_mgr;
    struct zwp_text_input_v3 *text_input;
    char *ime_commit;
#endif

    void *egl_state;
    int gpu_present_enabled;
    int csd_enabled;

    struct xkb_context *xkb_ctx;
    struct xkb_keymap *xkb_keymap;
    struct xkb_state *xkb_state;
    uint32_t mods;

    tg_wl_shm shm;
    tg_wl_output_info outputs[TG_WL_MAX_OUTPUTS];
    unsigned output_count;

    int logical_w;
    int logical_h;
    int pixel_w;
    int pixel_h;
    int pending_logical_w;
    int pending_logical_h;
    unsigned scale_120;
    unsigned fractional_scale_120;
    int integer_scale;
    int configured;
    int mapped;
    int force_full_upload;

    int pointer_x;
    int pointer_y;
    int pointer_valid;
    uint32_t pointer_enter_serial;
    uint32_t last_input_serial;
    unsigned long surface_id;
} tg_wl_window;

/* Helper: scale a logical coordinate to physical pixels using scale_120. */
static inline int tg_wl_to_phys(double logical, unsigned scale_120) {
    if(scale_120 == 0) scale_120 = 120;
    double scaled = logical * (double)scale_120 / 120.0;
    return scaled >= 0.0 ? (int)(scaled + 0.5) : (int)(scaled - 0.5);
}

static inline int tg_wl_to_logical(int phys, unsigned scale_120) {
    if(scale_120 == 0) scale_120 = 120;
    int v = (phys * 120 + (int)(scale_120 / 2)) / (int)scale_120;
    return v > 0 ? v : 1;
}

#endif
