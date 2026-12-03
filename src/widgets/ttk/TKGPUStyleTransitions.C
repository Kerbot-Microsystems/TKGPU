#include "TKGPUStyleTransitions.H"
#include "../../compat/tk/TKGPUWindow.H"
#include "../../core/TKGPUCoreInternal.H"
#include "../../platform/time/TKGPUClock.H"
#include "../../render/svg/TKGPUSvg.H"
#include "../TKGPUWidgetInternal.H"
#include "../image/TKGPUImageRegistry.H"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TG_CSS_LIMIT = 256, TG_CSS_STATES = 5 };
enum { TG_CSS_NORMAL = 0, TG_CSS_HOVER = 1, TG_CSS_ACTIVE = 2, TG_CSS_FOCUS = 3, TG_CSS_DISABLED = 4 };

typedef struct {
    int defined;
    int has_bg, has_fg, has_radius, has_shadow;
    uint32_t bg, fg;
    int radius, shadow;
    uint32_t duration_ms;
} css_state_style;

typedef struct {
    Tcl_Interp *owner;
    char target[256];
    css_state_style states[TG_CSS_STATES];
    int active_state;
    int override_state;
    int transitioning;
    uint64_t start_ms;
    uint32_t duration_ms;
    uint32_t from_bg, to_bg, from_fg, to_fg;
    int from_radius, to_radius, from_shadow, to_shadow;
} css_rule_entry;

static css_rule_entry g_rules[TG_CSS_LIMIT];
static uint64_t g_css_clock_bias = 0;

static int parse_state(const char *s) {
    if(!strcmp(s, "normal") || !strcmp(s, "default")) return TG_CSS_NORMAL;
    if(!strcmp(s, "hover") || !strcmp(s, ":hover")) return TG_CSS_HOVER;
    if(!strcmp(s, "active") || !strcmp(s, ":active")) return TG_CSS_ACTIVE;
    if(!strcmp(s, "focus") || !strcmp(s, ":focus")) return TG_CSS_FOCUS;
    if(!strcmp(s, "disabled") || !strcmp(s, ":disabled")) return TG_CSS_DISABLED;
    return -1;
}

static int parse_hex(const char *s, uint32_t *out) {
    if(!s || s[0] != '#' || strlen(s) != 7) return 0;
    char *end = NULL;
    unsigned long v = strtoul(s + 1, &end, 16);
    if(!end || *end) return 0;
    *out = (uint32_t)(v & 0xffffffu);
    return 1;
}

static uint32_t lerp_color(uint32_t a, uint32_t b, double t) {
    if(t <= 0.0) return a;
    if(t >= 1.0) return b;
    unsigned r = (unsigned)((double)((a >> 16) & 255u) + ((double)((b >> 16) & 255u) - (double)((a >> 16) & 255u)) * t + 0.5);
    unsigned g = (unsigned)((double)((a >> 8) & 255u) + ((double)((b >> 8) & 255u) - (double)((a >> 8) & 255u)) * t + 0.5);
    unsigned bl = (unsigned)((double)(a & 255u) + ((double)(b & 255u) - (double)(a & 255u)) * t + 0.5);
    return (r << 16) | (g << 8) | bl;
}

static css_rule_entry *find_rule(Tcl_Interp *i, const char *target, int create) {
    css_rule_entry *empty = NULL;
    for(size_t k = 0; k < TG_CSS_LIMIT; k++) {
        if(g_rules[k].owner == i && !strcmp(g_rules[k].target, target)) return &g_rules[k];
        if(!g_rules[k].owner && !empty) empty = &g_rules[k];
    }
    if(create && empty) {
        memset(empty, 0, sizeof *empty);
        empty->owner = i;
        empty->active_state = -1;
        empty->override_state = -1;
        snprintf(empty->target, sizeof empty->target, "%s", target);
        return empty;
    }
    return NULL;
}

static int resolve_widget_state(const tg_ui *u, const tg_widget *w, const css_rule_entry *e) {
    if(e->override_state >= 0 && e->override_state < TG_CSS_STATES) return e->override_state;
    if(w->state == TG_STATE_DISABLED && e->states[TG_CSS_DISABLED].defined) return TG_CSS_DISABLED;
    if(u->pressed == w->id && e->states[TG_CSS_ACTIVE].defined) return TG_CSS_ACTIVE;
    if(u->hover == w->id && e->states[TG_CSS_HOVER].defined) return TG_CSS_HOVER;
    if(u->focus == w->id && e->states[TG_CSS_FOCUS].defined) return TG_CSS_FOCUS;
    return TG_CSS_NORMAL;
}

int tg_css_tick_interp(Tcl_Interp *i, uint64_t now_ms) {
    if(!i) return 0;
    tg_ui *u = tg_interp_ui(i);
    if(!u) return 0;
    int changed = 0;
    for(size_t k = 0; k < TG_CSS_LIMIT; k++) {
        css_rule_entry *e = &g_rules[k];
        if(e->owner != i) continue;
        tg_id id = tg_ui_find(u, e->target);
        tg_widget *w = id ? tg_lookup(u, id) : NULL;
        if(!w) continue;
        int want = resolve_widget_state(u, w, e);
        const css_state_style *st = &e->states[want];
        if(!st->defined) st = &e->states[TG_CSS_NORMAL];
        if(!st->defined) continue;

        if(want != e->active_state) {
            e->from_bg = w->bg;
            e->to_bg = st->has_bg ? st->bg : w->bg;
            e->from_fg = w->explicit_fg ? w->fg : 0xf0f5ffu;
            e->to_fg = st->has_fg ? st->fg : e->from_fg;
            e->from_radius = w->corner_radius;
            e->to_radius = st->has_radius ? st->radius : w->corner_radius;
            e->from_shadow = w->shadow_blur;
            e->to_shadow = st->has_shadow ? st->shadow : w->shadow_blur;
            e->start_ms = now_ms;
            e->duration_ms = st->duration_ms;
            e->active_state = want;
            e->transitioning = 1;
        }
        if(e->transitioning) {
            double t = 1.0;
            if(e->duration_ms > 0 && now_ms > e->start_ms) {
                t = (double)(now_ms - e->start_ms) / (double)e->duration_ms;
                if(t > 1.0) t = 1.0;
            } else if(e->duration_ms > 0 && now_ms <= e->start_ms) {
                t = 0.0;
            }
            /* Smooth cubic ease-out */
            double inv = 1.0 - t;
            double eased = 1.0 - inv * inv * inv;
            if(st->has_bg) w->bg = lerp_color(e->from_bg, e->to_bg, eased);
            if(st->has_fg) { w->fg = lerp_color(e->from_fg, e->to_fg, eased); w->explicit_fg = 1; }
            if(st->has_radius) w->corner_radius = (int)((double)e->from_radius + ((double)e->to_radius - (double)e->from_radius) * eased + 0.5);
            if(st->has_shadow) w->shadow_blur = (int)((double)e->from_shadow + ((double)e->to_shadow - (double)e->from_shadow) * eased + 0.5);
            if(t >= 1.0) e->transitioning = 0;
            changed = 1;
        }
    }
    if(changed && i->tk_invalidate && i->tk_host) i->tk_invalidate(i->tk_host);
    return changed;
}

void tg_css_cleanup_interp(Tcl_Interp *i) {
    for(size_t k = 0; k < TG_CSS_LIMIT; k++) {
        if(g_rules[k].owner == i) memset(&g_rules[k], 0, sizeof g_rules[k]);
    }
}

int tg_svg_css_command(Tcl_Interp *i, size_t n, char **a) {
    if(!strcmp(a[0], "tkgpu::svg")) {
        if(n < 4 || (strcmp(a[1], "render") && strcmp(a[1], "load"))) {
            return tg_set_result(i, "usage: tkgpu::svg render|load <photo> <xml_or_path> ?width height?", TG_ERROR);
        }
        tg_ui *u = tg_interp_ui(i);
        const tg_image_slot *slot = u ? tg_image_find(u, a[2]) : NULL;
        if(!slot || !slot->photo) return tg_set_result(i, "unknown photo image for tkgpu::svg", TG_ERROR);
        int w = n >= 5 ? atoi(a[4]) : 0;
        int h = n >= 6 ? atoi(a[5]) : w;
        tg_window *win = Tk_MainWindow(i);
        unsigned dpi = win ? win->dpi : 96u;
        int rc = !strcmp(a[1], "render") ?
            tg_svg_render_photo(a[3], slot->photo, w, h, dpi) :
            tg_svg_load_photo(a[3], slot->photo, w, h, dpi);
        if(rc != TG_OK) return tg_set_result(i, "SVG render failed", TG_ERROR);
        if(i->tk_invalidate && i->tk_host) i->tk_invalidate(i->tk_host);
        return tg_set_result(i, "", TG_OK);
    }

    if(!strcmp(a[0], "tkgpu::css")) {
        if((n == 2 || n == 3) && !strcmp(a[1], "tick")) {
            if(n == 3) {
                long delta = strtol(a[2], NULL, 10);
                if(delta > 0) g_css_clock_bias += (uint64_t)delta;
            }
            uint64_t now = 0; (void)tg_clock_now(&now);
            int c = tg_css_tick_interp(i, now + g_css_clock_bias);
            return tg_set_result(i, c ? "1" : "0", TG_OK);
        }
        if(n == 4 && !strcmp(a[1], "state")) {
            css_rule_entry *e = find_rule(i, a[2], 0);
            if(!e) return tg_set_result(i, "unknown css widget", TG_ERROR);
            if(!strcmp(a[3], "auto")) {
                e->override_state = -1;
            } else {
                int st = parse_state(a[3]);
                if(st < 0) return tg_set_result(i, "invalid css state", TG_ERROR);
                e->override_state = st;
            }
            uint64_t now = 0; (void)tg_clock_now(&now);
            (void)tg_css_tick_interp(i, now + g_css_clock_bias);
            return tg_set_result(i, "", TG_OK);
        }
        if(n == 3 && !strcmp(a[1], "clear")) {
            css_rule_entry *e = find_rule(i, a[2], 0);
            if(e) memset(e, 0, sizeof *e);
            return tg_set_result(i, "", TG_OK);
        }
        if(n >= 4 && !strcmp(a[1], "rule")) {
            int state = parse_state(a[3]);
            if(state < 0 || (n - 4) % 2 != 0) return tg_set_result(i, "invalid tkgpu::css rule", TG_ERROR);
            css_rule_entry *e = find_rule(i, a[2], 1);
            if(!e) return tg_set_result(i, "css rule table full", TG_ERROR);
            css_state_style st = e->states[state];
            st.defined = 1;
            for(size_t k = 4; k < n; k += 2) {
                if(!strcmp(a[k], "-bg") || !strcmp(a[k], "-background")) {
                    if(!parse_hex(a[k + 1], &st.bg)) return tg_set_result(i, "invalid css -bg color", TG_ERROR);
                    st.has_bg = 1;
                } else if(!strcmp(a[k], "-fg") || !strcmp(a[k], "-foreground")) {
                    if(!parse_hex(a[k + 1], &st.fg)) return tg_set_result(i, "invalid css -fg color", TG_ERROR);
                    st.has_fg = 1;
                } else if(!strcmp(a[k], "-radius")) {
                    int v = atoi(a[k + 1]); if(v < 0 || v > 64) return tg_set_result(i, "invalid css -radius", TG_ERROR);
                    st.radius = v; st.has_radius = 1;
                } else if(!strcmp(a[k], "-shadow")) {
                    int v = atoi(a[k + 1]); if(v < 0 || v > 32) return tg_set_result(i, "invalid css -shadow", TG_ERROR);
                    st.shadow = v; st.has_shadow = 1;
                } else if(!strcmp(a[k], "-duration")) {
                    long d = strtol(a[k + 1], NULL, 10); if(d < 0 || d > 10000) return tg_set_result(i, "invalid css -duration", TG_ERROR);
                    st.duration_ms = (uint32_t)d;
                } else {
                    return tg_set_result(i, "unsupported tkgpu::css option", TG_ERROR);
                }
            }
            e->states[state] = st;
            e->active_state = -1;
            uint64_t now = 0; (void)tg_clock_now(&now);
            (void)tg_css_tick_interp(i, now + g_css_clock_bias);
            return tg_set_result(i, "", TG_OK);
        }
        return tg_set_result(i, "usage: tkgpu::css rule|state|clear|tick ...", TG_ERROR);
    }

    return -1;
}
