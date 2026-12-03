#include "TKGPUX11Dpi.H"
#include "../../display/TKGPUDisplayScale.H"
#include <X11/Xresource.h>
#ifdef TKGPU_X11_RANDR
#include <X11/extensions/Xrandr.h>
#endif
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static unsigned parse_env_dpi(void) {
    const char *env = getenv("TKGPU_DPI");
    if(env && *env) {
        char *end = NULL;
        double v = strtod(env, &end);
        if(end != env && !*end && isfinite(v) && v >= (double)TG_DPI_MIN && v <= (double)TG_DPI_MAX) {
            return tg_dpi_clamp((unsigned)(v + 0.5));
        }
    }
    return 0;
}

static unsigned parse_xft_dpi(Display *display) {
    const char *rms = display ? XResourceManagerString(display) : NULL;
    if(!rms) return 0;
    const char *p = rms;
    while(*p) {
        while(*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
        if(!strncmp(p, "Xft.dpi:", 8)) {
            p += 8;
            while(*p == ' ' || *p == '\t') p++;
            char *end = NULL;
            double v = strtod(p, &end);
            if(end != p && isfinite(v) && v >= (double)TG_DPI_MIN && v <= (double)TG_DPI_MAX) {
                return tg_dpi_clamp((unsigned)(v + 0.5));
            }
        }
        while(*p && *p != '\n') p++;
    }
    return 0;
}

static unsigned parse_desktop_scale_env(void) {
    const char *s = getenv("QT_SCALE_FACTOR");
    if(!s || !*s) s = getenv("GDK_SCALE");
    if(s && *s) {
        char *end = NULL;
        double factor = strtod(s, &end);
        if(end != s && !*end && isfinite(factor) && factor >= 0.5 && factor <= 8.0) {
            return tg_dpi_clamp((unsigned)(factor * (double)TG_DPI_DEFAULT + 0.5));
        }
    }
    return 0;
}

void tg_x11_dpi_init(Display *display, Window root, tg_x11_dpi_state *state) {
    if(!state) return;
    memset(state, 0, sizeof *state);
#ifdef TKGPU_X11_RANDR
    if(!display || !root) return;
    int event_base = 0, error_base = 0;
    if(XRRQueryExtension(display, &event_base, &error_base)) {
        state->randr_available = 1;
        state->randr_event_base = event_base;
        XRRSelectInput(display, root, RRScreenChangeNotifyMask);
    }
#else
    (void)display; (void)root;
#endif
}

unsigned tg_x11_dpi_for_window(Display *display, Window root, const tg_x11_dpi_state *state,
                               int root_x, int root_y, int width, int height) {
    unsigned forced = parse_env_dpi();
    if(forced) return forced;

    unsigned xft = parse_xft_dpi(display);
    unsigned env_scale = parse_desktop_scale_env();

#ifdef TKGPU_X11_RANDR
    const char *disable_rr = getenv("TKGPU_X11_RANDR_DPI");
    int allow_rr = !(disable_rr && disable_rr[0] == '0');
    if(allow_rr && display && root && state && state->randr_available) {
        XRRScreenResources *res = XRRGetScreenResourcesCurrent(display, root);
        if(res) {
            int cx = root_x + (width > 0 ? width / 2 : 0);
            int cy = root_y + (height > 0 ? height / 2 : 0);
            unsigned matched_dpi = 0;
            unsigned min_dpi = 0, max_dpi = 0;
            int valid_outputs = 0;

            for(int k = 0; k < res->noutput; k++) {
                XRROutputInfo *out = XRRGetOutputInfo(display, res, res->outputs[k]);
                if(!out) continue;
                if(out->connection == RR_Connected && out->crtc &&
                   out->mm_width >= 100 && out->mm_width <= 3000 &&
                   out->mm_height >= 60 && out->mm_height <= 2000) {
                    XRRCrtcInfo *crtc = XRRGetCrtcInfo(display, res, out->crtc);
                    if(crtc && crtc->width > 0 && crtc->height > 0) {
                        double dx = ((double)crtc->width * 25.4) / (double)out->mm_width;
                        double dy = ((double)crtc->height * 25.4) / (double)out->mm_height;
                        double avg = (dx + dy) * 0.5;
                        /* Snap to nearest 12 DPI step (12.5% increments) to avoid
                           noisy EDID rounding (e.g. 95/97 -> 96, 142 -> 144). */
                        unsigned snapped = tg_dpi_clamp((unsigned)(((int)(avg / 12.0 + 0.5)) * 12));
                        valid_outputs++;
                        if(!min_dpi || snapped < min_dpi) min_dpi = snapped;
                        if(snapped > max_dpi) max_dpi = snapped;
                        if(cx >= crtc->x && cx < crtc->x + (int)crtc->width &&
                           cy >= crtc->y && cy < crtc->y + (int)crtc->height) {
                            matched_dpi = snapped;
                        }
                    }
                    if(crtc) XRRFreeCrtcInfo(crtc);
                }
                XRRFreeOutputInfo(out);
            }
            XRRFreeScreenResources(res);

            /* On heterogeneous multi-monitor setups, prefer the matched output's
               physical DPI; on single-monitor setups respect Xft.dpi first. */
            if(matched_dpi && (valid_outputs > 1 && max_dpi != min_dpi)) {
                return matched_dpi;
            }
            if(xft) return xft;
            if(env_scale) return env_scale;
            if(matched_dpi) return matched_dpi;
        }
    }
#else
    (void)root; (void)state; (void)root_x; (void)root_y; (void)width; (void)height;
#endif

    if(xft) return xft;
    if(env_scale) return env_scale;
    return TG_DPI_DEFAULT;
}
