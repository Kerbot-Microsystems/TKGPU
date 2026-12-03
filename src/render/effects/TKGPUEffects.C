#include "TKGPUEffects.H"
#include "TKGPURaster.H"
#include "../TKGPUFrameBufferInternal.H"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static int clamp_radius(tg_rect r, int radius) {
    if(radius <= 0 || r.w <= 0 || r.h <= 0) return 0;
    int lim = (r.w < r.h ? r.w : r.h) / 2;
    if(radius > lim) radius = lim;
    if(radius > 64) radius = 64;
    return radius;
}

/* Signed distance from point (px, py) to rounded box centered at (cx, cy)
   with half-extents (hx, hy) and corner radius rad. Negative inside. */
static float sdf_rounded_box(float px, float py, float cx, float cy, float hx, float hy, float rad) {
    float qx = fabsf(px - cx) - (hx - rad);
    float qy = fabsf(py - cy) - (hy - rad);
    float ox = qx > 0.0f ? qx : 0.0f;
    float oy = qy > 0.0f ? qy : 0.0f;
    float out_d = sqrtf(ox * ox + oy * oy);
    float in_d = qx > qy ? qx : qy;
    if(in_d > 0.0f) in_d = 0.0f;
    return out_d + in_d - rad;
}

static unsigned coverage_alpha(float dist, unsigned max_alpha) {
    float cov = 0.5f - dist;
    if(cov <= 0.0f) return 0u;
    if(cov >= 1.0f) return max_alpha;
    return (unsigned)(cov * (float)max_alpha + 0.5f);
}

static void fill_alpha_clipped(tg_canvas *c, tg_rect clip, tg_rect r, uint32_t rgb, unsigned alpha) {
    tg_rect q;
    if(tg_rect_intersect(clip, r, &q)) tg_canvas_fill_alpha(c, q, rgb, alpha);
}

void tg_effect_fill_rounded_rect(tg_canvas *c, tg_rect clip, tg_rect r, int radius, uint32_t rgb, unsigned alpha) {
    if(!c || r.w <= 0 || r.h <= 0 || alpha == 0) return;
    if(alpha > 255u) alpha = 255u;
    int rad = clamp_radius(r, radius);
    if(rad == 0) {
        if(alpha == 255u) tg_raster_fill(c, clip, r, rgb);
        else fill_alpha_clipped(c, clip, r, rgb, alpha);
        return;
    }
    tg_rect q;
    if(!tg_rect_intersect(clip, r, &q)) return;

    /* Fast solid center band (zero SDF work in interior rows!). */
    int mid_top = r.y + rad;
    int mid_bot = r.y + r.h - rad;
    if(mid_bot > mid_top) {
        tg_rect mid = {r.x, mid_top, r.w, mid_bot - mid_top};
        if(alpha == 255u) tg_raster_fill(c, q, mid, rgb);
        else fill_alpha_clipped(c, q, mid, rgb, alpha);
    }

    float cx = (float)r.x + (float)r.w * 0.5f;
    float cy = (float)r.y + (float)r.h * 0.5f;
    float hx = (float)r.w * 0.5f;
    float hy = (float)r.h * 0.5f;
    float fr = (float)rad;

    for(int y = q.y; y < q.y + q.h; y++) {
        if(y >= mid_top && y < mid_bot) continue;
        float py = (float)y + 0.5f;
        /* Solid middle span between left/right corner arcs */
        int span_l = r.x + rad;
        int span_r = r.x + r.w - rad;
        if(span_r > span_l) {
            tg_rect span = {span_l, y, span_r - span_l, 1};
            if(alpha == 255u) tg_raster_fill(c, q, span, rgb);
            else fill_alpha_clipped(c, q, span, rgb, alpha);
        }
        for(int side = 0; side < 2; side++) {
            int x0 = side == 0 ? q.x : (span_r > q.x ? span_r : q.x);
            int x1 = side == 0 ? (span_l < q.x + q.w ? span_l : q.x + q.w) : (q.x + q.w);
            for(int x = x0; x < x1; x++) {
                float d = sdf_rounded_box((float)x + 0.5f, py, cx, cy, hx, hy, fr);
                unsigned a = coverage_alpha(d, alpha);
                if(a) fill_alpha_clipped(c, q, (tg_rect){x, y, 1, 1}, rgb, a);
            }
        }
    }
}

void tg_effect_stroke_rounded_rect(tg_canvas *c, tg_rect clip, tg_rect r, int radius, int thickness, uint32_t rgb, unsigned alpha) {
    if(!c || r.w <= 0 || r.h <= 0 || thickness <= 0 || alpha == 0) return;
    if(alpha > 255u) alpha = 255u;
    int rad = clamp_radius(r, radius);
    if(rad == 0) {
        int lim = r.w < r.h ? r.w / 2 : r.h / 2;
        if(lim > thickness) lim = thickness;
        for(int b = 0; b < lim; b++) {
            tg_rect br = {r.x + b, r.y + b, r.w - 2 * b, r.h - 2 * b};
            fill_alpha_clipped(c, clip, (tg_rect){br.x, br.y, br.w, 1}, rgb, alpha);
            fill_alpha_clipped(c, clip, (tg_rect){br.x, br.y + br.h - 1, br.w, 1}, rgb, alpha);
            fill_alpha_clipped(c, clip, (tg_rect){br.x, br.y, 1, br.h}, rgb, alpha);
            fill_alpha_clipped(c, clip, (tg_rect){br.x + br.w - 1, br.y, 1, br.h}, rgb, alpha);
        }
        return;
    }
    tg_rect q;
    if(!tg_rect_intersect(clip, r, &q)) return;

    float cx = (float)r.x + (float)r.w * 0.5f;
    float cy = (float)r.y + (float)r.h * 0.5f;
    float hx = (float)r.w * 0.5f;
    float hy = (float)r.h * 0.5f;
    float fr = (float)rad;
    float t = (float)thickness;

    for(int y = q.y; y < q.y + q.h; y++) {
        float py = (float)y + 0.5f;
        int inside_y = (y >= r.y + rad + thickness && y < r.y + r.h - rad - thickness);
        for(int x = q.x; x < q.x + q.w; x++) {
            if(inside_y && x >= r.x + thickness && x < r.x + r.w - thickness) {
                x = r.x + r.w - thickness - 1;
                continue;
            }
            float d = sdf_rounded_box((float)x + 0.5f, py, cx, cy, hx, hy, fr);
            float outer = 0.5f - d;
            float inner = 0.5f + (d + t);
            float cov = outer < inner ? outer : inner;
            if(cov > 0.0f) {
                if(cov > 1.0f) cov = 1.0f;
                unsigned a = (unsigned)(cov * (float)alpha + 0.5f);
                if(a) fill_alpha_clipped(c, q, (tg_rect){x, y, 1, 1}, rgb, a);
            }
        }
    }
}

void tg_effect_drop_shadow(tg_canvas *c, tg_rect clip, tg_rect r, int radius, int blur_px, int offset_y, uint32_t rgb, unsigned max_alpha) {
    if(!c || r.w <= 0 || r.h <= 0 || blur_px <= 0 || max_alpha == 0) return;
    if(blur_px > 32) blur_px = 32;
    if(max_alpha > 255u) max_alpha = 255u;
    int rad = clamp_radius(r, radius);
    tg_rect bounds = {r.x - blur_px, r.y + offset_y - blur_px, r.w + blur_px * 2, r.h + blur_px * 2};
    tg_rect q;
    if(!tg_rect_intersect(clip, bounds, &q)) return;

    float cx = (float)r.x + (float)r.w * 0.5f;
    float cy = (float)(r.y + offset_y) + (float)r.h * 0.5f;
    float hx = (float)r.w * 0.5f;
    float hy = (float)r.h * 0.5f;
    float fr = (float)rad;
    float inv_blur = 1.0f / (float)blur_px;

    for(int y = q.y; y < q.y + q.h; y++) {
        float py = (float)y + 0.5f;
        for(int x = q.x; x < q.x + q.w; x++) {
            /* Skip pixels strictly covered by the opaque foreground container. */
            if(x >= r.x + rad && x < r.x + r.w - rad && y >= r.y + rad && y < r.y + r.h - rad) {
                x = r.x + r.w - rad - 1;
                continue;
            }
            float d = sdf_rounded_box((float)x + 0.5f, py, cx, cy, hx, hy, fr);
            if(d >= (float)blur_px) continue;
            float t = d <= 0.0f ? 1.0f : 1.0f - d * inv_blur;
            float smooth = t * t * (3.0f - 2.0f * t);
            unsigned a = (unsigned)(smooth * (float)max_alpha + 0.5f);
            if(a) fill_alpha_clipped(c, q, (tg_rect){x, y, 1, 1}, rgb, a);
        }
    }
}

static uint32_t lerp_rgb(uint32_t a, uint32_t b, float t) {
    if(t <= 0.0f) return a;
    if(t >= 1.0f) return b;
    unsigned ar = (a >> 16) & 255u, ag = (a >> 8) & 255u, ab = a & 255u;
    unsigned br = (b >> 16) & 255u, bg = (b >> 8) & 255u, bb = b & 255u;
    unsigned r = (unsigned)((float)ar + ((float)br - (float)ar) * t + 0.5f);
    unsigned g = (unsigned)((float)ag + ((float)bg - (float)ag) * t + 0.5f);
    unsigned bl = (unsigned)((float)ab + ((float)bb - (float)ab) * t + 0.5f);
    return (r << 16) | (g << 8) | bl;
}

void tg_effect_linear_gradient(tg_canvas *c, tg_rect clip, tg_rect r, int radius, uint32_t rgb_start, uint32_t rgb_end, int vertical, unsigned alpha) {
    if(!c || r.w <= 0 || r.h <= 0 || alpha == 0) return;
    if(alpha > 255u) alpha = 255u;
    int rad = clamp_radius(r, radius);
    tg_rect q;
    if(!tg_rect_intersect(clip, r, &q)) return;

    float cx = (float)r.x + (float)r.w * 0.5f;
    float cy = (float)r.y + (float)r.h * 0.5f;
    float hx = (float)r.w * 0.5f;
    float hy = (float)r.h * 0.5f;
    float fr = (float)rad;
    float denom = vertical ? (float)(r.h > 1 ? r.h - 1 : 1) : (float)(r.w > 1 ? r.w - 1 : 1);

    for(int y = q.y; y < q.y + q.h; y++) {
        float py = (float)y + 0.5f;
        if(vertical && rad == 0) {
            uint32_t col = lerp_rgb(rgb_start, rgb_end, (float)(y - r.y) / denom);
            if(alpha == 255u) tg_raster_fill(c, q, (tg_rect){q.x, y, q.w, 1}, col);
            else fill_alpha_clipped(c, q, (tg_rect){q.x, y, q.w, 1}, col, alpha);
            continue;
        }
        for(int x = q.x; x < q.x + q.w; x++) {
            unsigned a = alpha;
            if(rad > 0) {
                float d = sdf_rounded_box((float)x + 0.5f, py, cx, cy, hx, hy, fr);
                a = coverage_alpha(d, alpha);
                if(!a) continue;
            }
            float t = vertical ? (float)(y - r.y) / denom : (float)(x - r.x) / denom;
            uint32_t col = lerp_rgb(rgb_start, rgb_end, t);
            fill_alpha_clipped(c, q, (tg_rect){x, y, 1, 1}, col, a);
        }
    }
}

void tg_effect_blur_rect(tg_canvas *c, tg_rect clip, tg_rect r, int radius) {
    if(!c || !c->p || r.w <= 0 || r.h <= 0 || radius <= 0) return;
    if(radius > 24) radius = 24;
    tg_rect bounds = {0, c->y0, c->w, c->y1 - c->y0};
    tg_rect q, tmp;
    if(!tg_rect_intersect(clip, r, &tmp) || !tg_rect_intersect(tmp, bounds, &q)) return;
    if(q.w <= 1 || q.h <= 1) return;

    size_t count = (size_t)q.w * (size_t)q.h;
    if(count > 4u * 1024u * 1024u) return;
    uint32_t *scratch = (uint32_t *)malloc(count * sizeof(uint32_t));
    if(!scratch) return;

    int win = radius * 2 + 1;
    for(int pass = 0; pass < 2; pass++) {
        /* Horizontal pass -> scratch */
        for(int y = 0; y < q.h; y++) {
            const uint32_t *row = c->p + (size_t)(q.y + y) * (size_t)c->w + (size_t)q.x;
            uint32_t *dst = scratch + (size_t)y * (size_t)q.w;
            unsigned sr = 0, sg = 0, sb = 0;
            for(int k = -radius; k <= radius; k++) {
                int sx = k < 0 ? 0 : k >= q.w ? q.w - 1 : k;
                uint32_t p = row[sx];
                sr += (p >> 16) & 255u; sg += (p >> 8) & 255u; sb += p & 255u;
            }
            for(int x = 0; x < q.w; x++) {
                dst[x] = ((sr / (unsigned)win) << 16) | ((sg / (unsigned)win) << 8) | (sb / (unsigned)win);
                int rem = x - radius; if(rem < 0) rem = 0;
                int add = x + radius + 1; if(add >= q.w) add = q.w - 1;
                uint32_t pr = row[rem], pa = row[add];
                sr = sr - ((pr >> 16) & 255u) + ((pa >> 16) & 255u);
                sg = sg - ((pr >> 8) & 255u) + ((pa >> 8) & 255u);
                sb = sb - (pr & 255u) + (pa & 255u);
            }
        }
        /* Vertical pass -> canvas */
        for(int x = 0; x < q.w; x++) {
            unsigned sr = 0, sg = 0, sb = 0;
            for(int k = -radius; k <= radius; k++) {
                int sy = k < 0 ? 0 : k >= q.h ? q.h - 1 : k;
                uint32_t p = scratch[(size_t)sy * (size_t)q.w + (size_t)x];
                sr += (p >> 16) & 255u; sg += (p >> 8) & 255u; sb += p & 255u;
            }
            for(int y = 0; y < q.h; y++) {
                c->p[(size_t)(q.y + y) * (size_t)c->w + (size_t)(q.x + x)] =
                    ((sr / (unsigned)win) << 16) | ((sg / (unsigned)win) << 8) | (sb / (unsigned)win);
                int rem = y - radius; if(rem < 0) rem = 0;
                int add = y + radius + 1; if(add >= q.h) add = q.h - 1;
                uint32_t pr = scratch[(size_t)rem * (size_t)q.w + (size_t)x];
                uint32_t pa = scratch[(size_t)add * (size_t)q.w + (size_t)x];
                sr = sr - ((pr >> 16) & 255u) + ((pa >> 16) & 255u);
                sg = sg - ((pr >> 8) & 255u) + ((pa >> 8) & 255u);
                sb = sb - (pr & 255u) + (pa & 255u);
            }
        }
    }
    tg_canvas_mark_damage(c, q.x, q.y, q.w, q.h);
    free(scratch);
}
