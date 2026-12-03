#define _POSIX_C_SOURCE 200809L
#include "TKGPUWaylandInput.H"
#include "TKGPUWaylandData.H"
#include "TKGPUWaylandIme.H"
#include "../../../widgets/TKGPUWidgetInternal.H"
#include "TKGPUUtf8.H"
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

enum {
    TG_WL_BTN_LEFT   = 0x110u,
    TG_WL_BTN_RIGHT  = 0x111u,
    TG_WL_BTN_MIDDLE = 0x112u
};

static const char *resolve_cursor_name(tg_wl_window *n) {
    if(!n || !n->owner || !n->pointer_valid) return "left_ptr";
    tg_ui *u = tg_interp_ui(n->owner->interp);
    if(!u) return "left_ptr";
    const tg_widget *hit = tg_ui_get(u, tg_ui_hit(u, n->pointer_x, n->pointer_y));
    const tg_widget *g = hit;
    const char *name = NULL;
    while(g) {
        if(g->cursor_name[0]) { name = g->cursor_name; break; }
        g = tg_ui_get(u, g->parent);
    }
    if(name) {
        if(!strcmp(name, "hand2") || !strcmp(name, "hand1") || !strcmp(name, "hand")) return "hand2";
        if(!strcmp(name, "xterm") || !strcmp(name, "ibeam")) return "xterm";
        if(!strcmp(name, "watch") || !strcmp(name, "wait")) return "watch";
        if(!strcmp(name, "fleur") || !strcmp(name, "move") || !strcmp(name, "size_all")) return "fleur";
        if(!strcmp(name, "cross") || !strcmp(name, "crosshair")) return "crosshair";
        if(!strcmp(name, "sb_h_double_arrow") || !strcmp(name, "size_we")) return "sb_h_double_arrow";
        if(!strcmp(name, "sb_v_double_arrow") || !strcmp(name, "size_ns")) return "sb_v_double_arrow";
        if(!strcmp(name, "bottom_right_corner") || !strcmp(name, "size_nw_se")) return "bottom_right_corner";
        if(!strcmp(name, "bottom_left_corner") || !strcmp(name, "size_ne_sw")) return "bottom_left_corner";
        if(!strcmp(name, "no") || !strcmp(name, "not_allowed")) return "not-allowed";
    } else if(hit && (hit->kind == TG_ENTRY || hit->kind == TG_TEXT)) {
        return "xterm";
    } else if(hit && hit->kind == TG_SIZEGRIP) {
        return "bottom_right_corner";
    }
    if(u->drag_tree) return "sb_h_double_arrow";
    return "left_ptr";
}

void tg_wl_input_update_cursor(tg_wl_window *n) {
#ifdef TKGPU_WL_HAVE_CURSOR
    if(!n || !n->pointer || !n->compositor || !n->shm_global || !n->pointer_valid) return;
    int scale = n->integer_scale > 0 ? n->integer_scale : 1;
    if(!n->cursor_theme || n->cursor_theme_scale != scale) {
        if(n->cursor_theme) wl_cursor_theme_destroy(n->cursor_theme);
        n->cursor_theme = wl_cursor_theme_load(NULL, 24 * scale, n->shm_global);
        n->cursor_theme_scale = scale;
        n->cursor_name[0] = 0;
    }
    if(!n->cursor_theme) return;
    if(!n->cursor_surface) n->cursor_surface = wl_compositor_create_surface(n->compositor);
    if(!n->cursor_surface) return;
    const char *want = resolve_cursor_name(n);
    if(!strcmp(n->cursor_name, want)) return;
    struct wl_cursor *cursor = wl_cursor_theme_get_cursor(n->cursor_theme, want);
    if(!cursor) cursor = wl_cursor_theme_get_cursor(n->cursor_theme, "default");
    if(!cursor) cursor = wl_cursor_theme_get_cursor(n->cursor_theme, "left_ptr");
    if(!cursor || !cursor->image_count) return;
    struct wl_cursor_image *img = cursor->images[0];
    struct wl_buffer *buf = wl_cursor_image_get_buffer(img);
    if(!buf) return;
    wl_surface_set_buffer_scale(n->cursor_surface, scale);
    wl_surface_attach(n->cursor_surface, buf, 0, 0);
    wl_surface_damage(n->cursor_surface, 0, 0, (int)img->width, (int)img->height);
    wl_surface_commit(n->cursor_surface);
    wl_pointer_set_cursor(n->pointer, n->pointer_enter_serial, n->cursor_surface,
                          (int)img->hotspot_x / scale, (int)img->hotspot_y / scale);
    strncpy(n->cursor_name, want, sizeof n->cursor_name - 1);
    n->cursor_name[sizeof n->cursor_name - 1] = 0;
#else
    (void)n;
#endif
}

static void pointer_enter(void *data, struct wl_pointer *pointer, uint32_t serial,
                          struct wl_surface *surface, wl_fixed_t sx, wl_fixed_t sy) {
    (void)pointer;
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n || surface != n->surface) return;
    n->pointer_enter_serial = serial;
    n->last_input_serial = serial;
    n->pointer_x = tg_wl_to_phys(wl_fixed_to_double(sx), n->scale_120);
    n->pointer_y = tg_wl_to_phys(wl_fixed_to_double(sy), n->scale_120);
    n->pointer_valid = 1;
#ifdef TKGPU_WL_HAVE_CURSOR
    n->cursor_name[0] = 0;
#endif
    tg_wl_input_update_cursor(n);
    if(n->owner) tg_window_input(n->owner, TG_POINTER_MOVE, n->pointer_x, n->pointer_y, n->mods);
}

static void pointer_leave(void *data, struct wl_pointer *pointer, uint32_t serial,
                          struct wl_surface *surface) {
    (void)pointer; (void)serial;
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n || surface != n->surface) return;
    n->pointer_valid = 0;
    if(n->owner) tg_window_input(n->owner, TG_POINTER_EXIT, n->pointer_x, n->pointer_y, 0);
}

static void pointer_motion(void *data, struct wl_pointer *pointer, uint32_t time,
                           wl_fixed_t sx, wl_fixed_t sy) {
    (void)pointer; (void)time;
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n) return;
    n->pointer_x = tg_wl_to_phys(wl_fixed_to_double(sx), n->scale_120);
    n->pointer_y = tg_wl_to_phys(wl_fixed_to_double(sy), n->scale_120);
    n->pointer_valid = 1;
    if(n->owner) tg_window_input(n->owner, TG_POINTER_MOVE, n->pointer_x, n->pointer_y, n->mods);
    tg_wl_input_update_cursor(n);
}

static void pointer_button(void *data, struct wl_pointer *pointer, uint32_t serial,
                           uint32_t time, uint32_t button, uint32_t state) {
    (void)pointer; (void)time;
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n || !n->owner) return;
    n->last_input_serial = serial;
    uint32_t btn = button == TG_WL_BTN_RIGHT ? 3u : button == TG_WL_BTN_MIDDLE ? 2u : button == TG_WL_BTN_LEFT ? 1u : 0u;
    if(!btn) return;
    if(state == WL_POINTER_BUTTON_STATE_PRESSED && btn == 1u && n->toplevel && n->seat) {
        tg_ui *u = tg_interp_ui(n->owner->interp);
        const tg_widget *g = u ? tg_ui_get(u, tg_ui_hit(u, n->pointer_x, n->pointer_y)) : NULL;
        if(g && g->kind == TG_SIZEGRIP && g->state != TG_STATE_DISABLED) {
            xdg_toplevel_resize(n->toplevel, n->seat, serial, XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM_RIGHT);
            wl_display_flush(n->display);
            return;
        }
        if(n->csd_enabled && (!g || g->id == n->owner->root)) {
            int cap_h = tg_dpi_scale_px(28, n->owner->dpi);
            if(n->pointer_y >= 0 && n->pointer_y < cap_h) {
                xdg_toplevel_move(n->toplevel, n->seat, serial);
                wl_display_flush(n->display);
                return;
            }
        }
    }
    tg_window_input(n->owner,
                    state == WL_POINTER_BUTTON_STATE_PRESSED ? TG_POINTER_DOWN : TG_POINTER_UP,
                    n->pointer_x, n->pointer_y, btn | n->mods);
}

static void pointer_axis(void *data, struct wl_pointer *pointer, uint32_t time,
                         uint32_t axis, wl_fixed_t value) {
    (void)pointer; (void)time;
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n || !n->owner || axis != WL_POINTER_AXIS_VERTICAL_SCROLL) return;
    double step = wl_fixed_to_double(value);
    if(step == 0.0) return;
    int delta = step < 0.0 ? 120 : -120;
    tg_window_input(n->owner, TG_WHEEL, n->pointer_x, n->pointer_y,
                    (uint32_t)(uint16_t)(int16_t)delta | n->mods);
}

#ifdef WL_POINTER_FRAME_SINCE_VERSION
static void pointer_frame(void *data, struct wl_pointer *pointer) { (void)data; (void)pointer; }
static void pointer_axis_source(void *data, struct wl_pointer *pointer, uint32_t src) { (void)data; (void)pointer; (void)src; }
static void pointer_axis_stop(void *data, struct wl_pointer *pointer, uint32_t time, uint32_t axis) { (void)data; (void)pointer; (void)time; (void)axis; }
static void pointer_axis_discrete(void *data, struct wl_pointer *pointer, uint32_t axis, int32_t discrete) { (void)data; (void)pointer; (void)axis; (void)discrete; }
#endif
#ifdef WL_POINTER_AXIS_VALUE120_SINCE_VERSION
static void pointer_axis_value120(void *data, struct wl_pointer *pointer, uint32_t axis, int32_t v120) { (void)data; (void)pointer; (void)axis; (void)v120; }
#endif
#ifdef WL_POINTER_AXIS_RELATIVE_DIRECTION_SINCE_VERSION
static void pointer_axis_rel_dir(void *data, struct wl_pointer *pointer, uint32_t axis, uint32_t dir) { (void)data; (void)pointer; (void)axis; (void)dir; }
#endif

static const struct wl_pointer_listener g_pointer_listener = {
    pointer_enter,
    pointer_leave,
    pointer_motion,
    pointer_button,
    pointer_axis
#ifdef WL_POINTER_FRAME_SINCE_VERSION
    , pointer_frame
    , pointer_axis_source
    , pointer_axis_stop
    , pointer_axis_discrete
#endif
#ifdef WL_POINTER_AXIS_VALUE120_SINCE_VERSION
    , pointer_axis_value120
#endif
#ifdef WL_POINTER_AXIS_RELATIVE_DIRECTION_SINCE_VERSION
    , pointer_axis_rel_dir
#endif
};

static uint32_t xkb_special_key(xkb_keysym_t sym) {
    switch(sym) {
    case XKB_KEY_Left: return TG_KEY_LEFT;
    case XKB_KEY_Right: return TG_KEY_RIGHT;
    case XKB_KEY_Home: return TG_KEY_HOME;
    case XKB_KEY_End: return TG_KEY_END;
    case XKB_KEY_BackSpace: return TG_KEY_BACKSPACE;
    case XKB_KEY_Delete: return TG_KEY_DELETE;
    case XKB_KEY_Return: case XKB_KEY_KP_Enter: return TG_KEY_RETURN;
    case XKB_KEY_Up: return TG_KEY_ARROW_UP;
    case XKB_KEY_Down: return TG_KEY_ARROW_DOWN;
    case XKB_KEY_Tab: case XKB_KEY_ISO_Left_Tab: return TG_KEY_TAB;
    case XKB_KEY_Escape: return TG_KEY_ESCAPE;
    case XKB_KEY_Prior: return TG_KEY_PRIOR;
    case XKB_KEY_Next: return TG_KEY_NEXT;
    case XKB_KEY_Insert: return TG_KEY_INSERT;
    default:
        if(sym >= XKB_KEY_F1 && sym <= XKB_KEY_F12) {
            return TG_KEY_F1 + (uint32_t)(sym - XKB_KEY_F1);
        }
        return 0;
    }
}

static void keyboard_keymap(void *data, struct wl_keyboard *kb, uint32_t format, int32_t fd, uint32_t size) {
    (void)kb;
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n) { close(fd); return; }
    if(format != WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 || size == 0) {
        close(fd);
        return;
    }
    char *map_str = (char *)mmap(NULL, size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if(map_str == MAP_FAILED) return;
    if(!n->xkb_ctx) n->xkb_ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    if(n->xkb_ctx) {
        struct xkb_keymap *km = xkb_keymap_new_from_string(n->xkb_ctx, map_str,
            XKB_KEYMAP_FORMAT_TEXT_V1, XKB_KEYMAP_COMPILE_NO_FLAGS);
        if(km) {
            struct xkb_state *st = xkb_state_new(km);
            if(st) {
                if(n->xkb_state) xkb_state_unref(n->xkb_state);
                if(n->xkb_keymap) xkb_keymap_unref(n->xkb_keymap);
                n->xkb_keymap = km;
                n->xkb_state = st;
            } else {
                xkb_keymap_unref(km);
            }
        }
    }
    munmap(map_str, size);
}

static void keyboard_enter(void *data, struct wl_keyboard *kb, uint32_t serial,
                           struct wl_surface *surface, struct wl_array *keys) {
    (void)kb; (void)keys;
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n || surface != n->surface) return;
    n->last_input_serial = serial;
    if(n->owner) tg_window_input(n->owner, TG_FOCUS_IN, 0, 0, 0);
}

static void keyboard_leave(void *data, struct wl_keyboard *kb, uint32_t serial,
                           struct wl_surface *surface) {
    (void)kb; (void)serial;
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n || surface != n->surface) return;
    if(n->owner) tg_window_input(n->owner, TG_FOCUS_OUT, 0, 0, 0);
}

static void keyboard_key(void *data, struct wl_keyboard *kb, uint32_t serial,
                         uint32_t time, uint32_t key, uint32_t state) {
    (void)kb; (void)time;
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n || !n->owner || !n->xkb_state) return;
    n->last_input_serial = serial;
    xkb_keycode_t code = key + 8u;
    xkb_keysym_t sym = xkb_state_key_get_one_sym(n->xkb_state, code);
    uint32_t special = xkb_special_key(sym);

    if(state == WL_KEYBOARD_KEY_STATE_RELEASED) {
        if(special) tg_window_input(n->owner, TG_KEY_UP, 0, 0, special | n->mods);
        return;
    }

    if(!special && (n->mods & (TG_MOD_CONTROL | TG_MOD_ALT))) {
        uint32_t u = xkb_keysym_to_utf32(sym);
        if(u >= 32u && u <= 0x10ffffu) special = u;
    }
    if(special) {
        tg_window_input(n->owner, TG_KEY_DOWN, 0, 0, special | n->mods);
        return;
    }
    char utf8[64];
    int len = xkb_state_key_get_utf8(n->xkb_state, code, utf8, sizeof utf8);
    if(len > 0) {
        size_t off = 0;
        while(off < (size_t)len) {
            uint32_t scalar = 0;
            size_t used = 0;
            if(tg_utf8_decode((const unsigned char *)utf8 + off, (size_t)len - off, &scalar, &used) != TG_OK) break;
            if(scalar >= 32u && scalar != 127u && scalar <= 0x10ffffu) {
                tg_window_input(n->owner, TG_TEXT_INPUT, 0, 0, scalar);
            }
            off += used;
        }
    }
}

static void keyboard_modifiers(void *data, struct wl_keyboard *kb, uint32_t serial,
                               uint32_t depressed, uint32_t latched, uint32_t locked, uint32_t group) {
    (void)kb; (void)serial;
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n || !n->xkb_state) return;
    xkb_state_update_mask(n->xkb_state, depressed, latched, locked, 0, 0, group);
    uint32_t mods = 0;
    if(xkb_state_mod_name_is_active(n->xkb_state, XKB_MOD_NAME_SHIFT, XKB_STATE_MODS_EFFECTIVE) > 0) mods |= TG_MOD_SHIFT;
    if(xkb_state_mod_name_is_active(n->xkb_state, XKB_MOD_NAME_CTRL, XKB_STATE_MODS_EFFECTIVE) > 0) mods |= TG_MOD_CONTROL;
    if(xkb_state_mod_name_is_active(n->xkb_state, XKB_MOD_NAME_ALT, XKB_STATE_MODS_EFFECTIVE) > 0) mods |= TG_MOD_ALT;
    n->mods = mods;
}

static void keyboard_repeat_info(void *data, struct wl_keyboard *kb, int32_t rate, int32_t delay) {
    (void)data; (void)kb; (void)rate; (void)delay;
}

static const struct wl_keyboard_listener g_keyboard_listener = {
    keyboard_keymap,
    keyboard_enter,
    keyboard_leave,
    keyboard_key,
    keyboard_modifiers,
    keyboard_repeat_info
};

static void seat_capabilities(void *data, struct wl_seat *seat, uint32_t caps) {
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n) return;
    if((caps & WL_SEAT_CAPABILITY_POINTER) && !n->pointer) {
        n->pointer = wl_seat_get_pointer(seat);
        if(n->pointer) wl_pointer_add_listener(n->pointer, &g_pointer_listener, n);
    } else if(!(caps & WL_SEAT_CAPABILITY_POINTER) && n->pointer) {
        wl_pointer_destroy(n->pointer);
        n->pointer = NULL;
    }
    if((caps & WL_SEAT_CAPABILITY_KEYBOARD) && !n->keyboard) {
        n->keyboard = wl_seat_get_keyboard(seat);
        if(n->keyboard) wl_keyboard_add_listener(n->keyboard, &g_keyboard_listener, n);
    } else if(!(caps & WL_SEAT_CAPABILITY_KEYBOARD) && n->keyboard) {
        wl_keyboard_destroy(n->keyboard);
        n->keyboard = NULL;
    }
}

static void seat_name(void *data, struct wl_seat *seat, const char *name) {
    (void)data; (void)seat; (void)name;
}

static const struct wl_seat_listener g_seat_listener = {
    seat_capabilities,
    seat_name
};

void tg_wl_input_bind_seat(tg_wl_window *n, struct wl_registry *registry, uint32_t name, uint32_t version) {
    if(!n || !registry || n->seat) return;
    uint32_t bind_ver = version < 5 ? version : 5;
    n->seat = (struct wl_seat *)wl_registry_bind(registry, name, &wl_seat_interface, bind_ver);
    if(n->seat) {
        wl_seat_add_listener(n->seat, &g_seat_listener, n);
        tg_wl_data_attach_seat(n);
        tg_wl_ime_attach_seat(n);
    }
}

void tg_wl_input_destroy(tg_wl_window *n) {
    if(!n) return;
    if(n->pointer) { wl_pointer_destroy(n->pointer); n->pointer = NULL; }
    if(n->keyboard) { wl_keyboard_destroy(n->keyboard); n->keyboard = NULL; }
    if(n->seat) { wl_seat_destroy(n->seat); n->seat = NULL; }
#ifdef TKGPU_WL_HAVE_CURSOR
    if(n->cursor_surface) { wl_surface_destroy(n->cursor_surface); n->cursor_surface = NULL; }
    if(n->cursor_theme) { wl_cursor_theme_destroy(n->cursor_theme); n->cursor_theme = NULL; }
#endif
    if(n->xkb_state) { xkb_state_unref(n->xkb_state); n->xkb_state = NULL; }
    if(n->xkb_keymap) { xkb_keymap_unref(n->xkb_keymap); n->xkb_keymap = NULL; }
    if(n->xkb_ctx) { xkb_context_unref(n->xkb_ctx); n->xkb_ctx = NULL; }
}
