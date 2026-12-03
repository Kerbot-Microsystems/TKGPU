#include "TKGPUSvg.H"
#include "../../platform/display/TKGPUDisplayScale.H"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TG_SVG_MAX_PTS = 4096, TG_SVG_MAX_DIM = 2048 };

typedef struct { float x, y; } svg_pt;

typedef struct {
    unsigned char *rgba;
    int width, height;
    float vx, vy, vw, vh;
    float sx, sy;
} svg_ctx;

static int parse_svg_color(const char *s, uint32_t *rgb, int *has_color) {
    if(!s || !*s) return 0;
    while(*s && isspace((unsigned char)*s)) s++;
    if(!strcmp(s, "none") || !strcmp(s, "transparent")) { *has_color = 0; return 1; }
    static const struct { const char *name; uint32_t col; } table[] = {
        {"black", 0x000000u}, {"white", 0xffffffu}, {"red", 0xff0000u}, {"green", 0x008000u},
        {"lime", 0x00ff00u}, {"blue", 0x0000ffu}, {"gray", 0x808080u}, {"grey", 0x808080u},
        {"yellow", 0xffff00u}, {"cyan", 0x00ffffu}, {"magenta", 0xff00ffu}, {"orange", 0xffa500u}
    };
    for(size_t k = 0; k < sizeof table / sizeof table[0]; k++) {
        if(!strcmp(s, table[k].name)) { *rgb = table[k].col; *has_color = 1; return 1; }
    }
    if(s[0] == '#') {
        size_t len = strlen(s);
        if(len == 4) {
            unsigned r = 0, g = 0, b = 0;
            if(sscanf(s + 1, "%1x%1x%1x", &r, &g, &b) == 3) {
                *rgb = ((r * 17u) << 16) | ((g * 17u) << 8) | (b * 17u);
                *has_color = 1;
                return 1;
            }
        } else if(len == 7) {
            unsigned v = 0;
            if(sscanf(s + 1, "%6x", &v) == 1) {
                *rgb = v & 0xffffffu;
                *has_color = 1;
                return 1;
            }
        }
    }
    return 0;
}

static void blend_px(svg_ctx *ctx, int x, int y, uint32_t rgb, unsigned alpha) {
    if(x < 0 || y < 0 || x >= ctx->width || y >= ctx->height || alpha == 0) return;
    if(alpha > 255u) alpha = 255u;
    unsigned char *dst = ctx->rgba + ((size_t)y * (size_t)ctx->width + (size_t)x) * 4u;
    unsigned sr = (rgb >> 16) & 255u, sg = (rgb >> 8) & 255u, sb = rgb & 255u;
    unsigned da = dst[3];
    if(da == 0) {
        dst[0] = (unsigned char)sr;
        dst[1] = (unsigned char)sg;
        dst[2] = (unsigned char)sb;
        dst[3] = (unsigned char)alpha;
        return;
    }
    unsigned inv = 255u - alpha;
    unsigned out_a = alpha + (da * inv + 127u) / 255u;
    if(out_a == 0) return;
    dst[0] = (unsigned char)((sr * alpha + (unsigned)dst[0] * da * inv / 255u + out_a / 2u) / out_a);
    dst[1] = (unsigned char)((sg * alpha + (unsigned)dst[1] * da * inv / 255u + out_a / 2u) / out_a);
    dst[2] = (unsigned char)((sb * alpha + (unsigned)dst[2] * da * inv / 255u + out_a / 2u) / out_a);
    dst[3] = (unsigned char)(out_a > 255u ? 255u : out_a);
}

static void draw_aa_segment(svg_ctx *ctx, float x0, float y0, float x1, float y1, float half_w, uint32_t rgb, unsigned alpha) {
    float min_x = fminf(x0, x1) - half_w - 1.5f;
    float max_x = fmaxf(x0, x1) + half_w + 1.5f;
    float min_y = fminf(y0, y1) - half_w - 1.5f;
    float max_y = fmaxf(y0, y1) + half_w + 1.5f;
    int ix0 = (int)floorf(min_x); if(ix0 < 0) ix0 = 0;
    int iy0 = (int)floorf(min_y); if(iy0 < 0) iy0 = 0;
    int ix1 = (int)ceilf(max_x); if(ix1 >= ctx->width) ix1 = ctx->width - 1;
    int iy1 = (int)ceilf(max_y); if(iy1 >= ctx->height) iy1 = ctx->height - 1;
    float dx = x1 - x0, dy = y1 - y0;
    float len2 = dx * dx + dy * dy;

    for(int y = iy0; y <= iy1; y++) {
        float py = (float)y + 0.5f;
        for(int x = ix0; x <= ix1; x++) {
            float px = (float)x + 0.5f;
            float t = len2 > 1e-6f ? ((px - x0) * dx + (py - y0) * dy) / len2 : 0.0f;
            if(t < 0.0f) t = 0.0f; else if(t > 1.0f) t = 1.0f;
            float cx = x0 + dx * t - px, cy = y0 + dy * t - py;
            float d = sqrtf(cx * cx + cy * cy) - half_w;
            float cov = 0.5f - d;
            if(cov > 0.0f) {
                if(cov > 1.0f) cov = 1.0f;
                blend_px(ctx, x, y, rgb, (unsigned)(cov * (float)alpha + 0.5f));
            }
        }
    }
}

static int cmp_float(const void *a, const void *b) {
    float fa = *(const float *)a, fb = *(const float *)b;
    return fa < fb ? -1 : fa > fb ? 1 : 0;
}

static void fill_polygon_aa(svg_ctx *ctx, const svg_pt *pts, size_t n, uint32_t rgb, unsigned alpha) {
    if(n < 3 || alpha == 0) return;
    float min_y = pts[0].y, max_y = pts[0].y;
    for(size_t k = 1; k < n; k++) {
        if(pts[k].y < min_y) min_y = pts[k].y;
        if(pts[k].y > max_y) max_y = pts[k].y;
    }
    int iy0 = (int)floorf(min_y); if(iy0 < 0) iy0 = 0;
    int iy1 = (int)ceilf(max_y); if(iy1 >= ctx->height) iy1 = ctx->height - 1;
    float xs[256];
    float *row_cov = (float *)calloc((size_t)ctx->width, sizeof(float));
    if(!row_cov) return;

    /* 4-subrow vertical supersampling with exact coverage accumulation per scanline. */
    for(int y = iy0; y <= iy1; y++) {
        memset(row_cov, 0, (size_t)ctx->width * sizeof(float));
        int min_x = ctx->width, max_x = -1;
        for(int sub = 0; sub < 4; sub++) {
            float sy = (float)y + ((float)sub + 0.5f) * 0.25f;
            size_t count = 0;
            for(size_t k = 0; k < n && count < 255u; k++) {
                svg_pt a = pts[k], b = pts[(k + 1u) % n];
                if((a.y <= sy && b.y > sy) || (b.y <= sy && a.y > sy)) {
                    xs[count++] = a.x + (sy - a.y) * (b.x - a.x) / (b.y - a.y);
                }
            }
            if(count < 2) continue;
            qsort(xs, count, sizeof(float), cmp_float);
            for(size_t k = 0; k + 1 < count; k += 2u) {
                int x0 = (int)floorf(xs[k]);
                int x1 = (int)ceilf(xs[k + 1]);
                if(x0 < 0) x0 = 0;
                if(x1 >= ctx->width) x1 = ctx->width - 1;
                if(x0 < min_x) min_x = x0;
                if(x1 > max_x) max_x = x1;
                for(int x = x0; x <= x1; x++) {
                    float cov = fminf((float)(x + 1), xs[k + 1]) - fmaxf((float)x, xs[k]);
                    if(cov > 0.0f) {
                        if(cov > 1.0f) cov = 1.0f;
                        row_cov[x] += cov * 0.25f;
                    }
                }
            }
        }
        for(int x = min_x; x <= max_x; x++) {
            if(row_cov[x] > 0.0f) {
                float c = row_cov[x] > 1.0f ? 1.0f : row_cov[x];
                blend_px(ctx, x, y, rgb, (unsigned)(c * (float)alpha + 0.5f));
            }
        }
    }
    free(row_cov);
}

static int get_attr(const char *tag, const char *attr, char *out, size_t cap) {
    size_t alen = strlen(attr);
    const char *p = tag;
    while(*p) {
        while(*p && !isspace((unsigned char)*p) && *p != '/' && *p != '>') p++;
        while(*p && isspace((unsigned char)*p)) p++;
        if(!*p || *p == '>' || *p == '/') break;
        const char *name = p;
        while(*p && *p != '=' && !isspace((unsigned char)*p) && *p != '>') p++;
        size_t nlen = (size_t)(p - name);
        while(*p && isspace((unsigned char)*p)) p++;
        if(*p != '=') continue;
        p++;
        while(*p && isspace((unsigned char)*p)) p++;
        char quote = (*p == '"' || *p == '\'') ? *p++ : 0;
        const char *val = p;
        if(quote) {
            while(*p && *p != quote) p++;
        } else {
            while(*p && !isspace((unsigned char)*p) && *p != '>' && *p != '/') p++;
        }
        size_t vlen = (size_t)(p - val);
        if(quote && *p == quote) p++;
        if(nlen == alen && strncmp(name, attr, alen) == 0) {
            if(vlen >= cap) vlen = cap - 1u;
            memcpy(out, val, vlen);
            out[vlen] = 0;
            return 1;
        }
    }
    return 0;
}

static float get_attr_f(const char *tag, const char *attr, float def) {
    char buf[64];
    if(!get_attr(tag, attr, buf, sizeof buf)) return def;
    return (float)atof(buf);
}

static float read_num(const char **p, int *ok) {
    while(**p && (isspace((unsigned char)**p) || **p == ',')) (*p)++;
    if(!**p) { *ok = 0; return 0.0f; }
    char *end = NULL;
    float v = strtof(*p, &end);
    if(end == *p) { *ok = 0; return 0.0f; }
    *p = end;
    *ok = 1;
    return v;
}

static svg_pt map_pt(const svg_ctx *ctx, float x, float y) {
    return (svg_pt){(x - ctx->vx) * ctx->sx, (y - ctx->vy) * ctx->sy};
}

static void stroke_polyline(svg_ctx *ctx, const svg_pt *pts, size_t n, int closed, float sw, uint32_t rgb, unsigned alpha) {
    if(n < 2 || sw <= 0.0f || alpha == 0) return;
    float hw = sw * 0.5f;
    for(size_t k = 0; k + 1 < n; k++) {
        draw_aa_segment(ctx, pts[k].x, pts[k].y, pts[k + 1].x, pts[k + 1].y, hw, rgb, alpha);
    }
    if(closed && n >= 3) {
        draw_aa_segment(ctx, pts[n - 1].x, pts[n - 1].y, pts[0].x, pts[0].y, hw, rgb, alpha);
    }
}

static void render_path(svg_ctx *ctx, const char *d, int has_fill, uint32_t fill_rgb,
                        int has_stroke, uint32_t stroke_rgb, float sw, unsigned alpha) {
    svg_pt *pts = (svg_pt *)malloc(TG_SVG_MAX_PTS * sizeof *pts);
    if(!pts) return;
    size_t count = 0;
    const char *p = d;
    char cmd = 0;
    float cx = 0, cy = 0, sx = 0, sy = 0;

    while(*p) {
        while(*p && (isspace((unsigned char)*p) || *p == ',')) p++;
        if(!*p) break;
        if(isalpha((unsigned char)*p)) cmd = *p++;
        int ok = 1;
        if(cmd == 'M' || cmd == 'm' || cmd == 'L' || cmd == 'l') {
            float x = read_num(&p, &ok), y = read_num(&p, &ok);
            if(!ok) break;
            if(cmd == 'm' || cmd == 'l') { x += cx; y += cy; }
            if(cmd == 'M' || cmd == 'm') {
                if(count >= 2) {
                    if(has_fill && count >= 3) fill_polygon_aa(ctx, pts, count, fill_rgb, alpha);
                    if(has_stroke) stroke_polyline(ctx, pts, count, 0, sw, stroke_rgb, alpha);
                }
                count = 0; sx = x; sy = y;
                cmd = (cmd == 'M') ? 'L' : 'l';
            }
            cx = x; cy = y;
            if(count < TG_SVG_MAX_PTS) pts[count++] = map_pt(ctx, cx, cy);
        } else if(cmd == 'H' || cmd == 'h') {
            float x = read_num(&p, &ok); if(!ok) break;
            cx = (cmd == 'h') ? cx + x : x;
            if(count < TG_SVG_MAX_PTS) pts[count++] = map_pt(ctx, cx, cy);
        } else if(cmd == 'V' || cmd == 'v') {
            float y = read_num(&p, &ok); if(!ok) break;
            cy = (cmd == 'v') ? cy + y : y;
            if(count < TG_SVG_MAX_PTS) pts[count++] = map_pt(ctx, cx, cy);
        } else if(cmd == 'Q' || cmd == 'q') {
            float x1 = read_num(&p, &ok), y1 = read_num(&p, &ok);
            float x2 = read_num(&p, &ok), y2 = read_num(&p, &ok);
            if(!ok) break;
            if(cmd == 'q') { x1 += cx; y1 += cy; x2 += cx; y2 += cy; }
            for(int s = 1; s <= 12; s++) {
                float t = (float)s / 12.0f, it = 1.0f - t;
                float bx = it * it * cx + 2.0f * it * t * x1 + t * t * x2;
                float by = it * it * cy + 2.0f * it * t * y1 + t * t * y2;
                if(count < TG_SVG_MAX_PTS) pts[count++] = map_pt(ctx, bx, by);
            }
            cx = x2; cy = y2;
        } else if(cmd == 'C' || cmd == 'c') {
            float x1 = read_num(&p, &ok), y1 = read_num(&p, &ok);
            float x2 = read_num(&p, &ok), y2 = read_num(&p, &ok);
            float x3 = read_num(&p, &ok), y3 = read_num(&p, &ok);
            if(!ok) break;
            if(cmd == 'c') { x1 += cx; y1 += cy; x2 += cx; y2 += cy; x3 += cx; y3 += cy; }
            for(int s = 1; s <= 16; s++) {
                float t = (float)s / 16.0f, it = 1.0f - t;
                float bx = it*it*it*cx + 3*it*it*t*x1 + 3*it*t*t*x2 + t*t*t*x3;
                float by = it*it*it*cy + 3*it*it*t*y1 + 3*it*t*t*y2 + t*t*t*y3;
                if(count < TG_SVG_MAX_PTS) pts[count++] = map_pt(ctx, bx, by);
            }
            cx = x3; cy = y3;
        } else if(cmd == 'Z' || cmd == 'z') {
            if(has_fill && count >= 3) fill_polygon_aa(ctx, pts, count, fill_rgb, alpha);
            if(has_stroke && count >= 2) stroke_polyline(ctx, pts, count, 1, sw, stroke_rgb, alpha);
            count = 0; cx = sx; cy = sy; cmd = 0;
        } else {
            break;
        }
    }
    if(count >= 2) {
        if(has_fill && count >= 3) fill_polygon_aa(ctx, pts, count, fill_rgb, alpha);
        if(has_stroke) stroke_polyline(ctx, pts, count, 0, sw, stroke_rgb, alpha);
    }
    free(pts);
}

int tg_svg_render_photo(const char *svg_xml, tg_photo *target, int width, int height, unsigned dpi) {
    if(!svg_xml || !*svg_xml || !target) return TG_ERROR;
    const char *svg_tag = strstr(svg_xml, "<svg");
    if(!svg_tag) return TG_ERROR;
    const char *svg_end = strchr(svg_tag, '>');
    if(!svg_end) return TG_ERROR;

    char head[1024];
    size_t hlen = (size_t)(svg_end - svg_tag);
    if(hlen >= sizeof head) hlen = sizeof head - 1u;
    memcpy(head, svg_tag, hlen); head[hlen] = 0;

    float vx = 0, vy = 0, vw = get_attr_f(head, "width", 24.0f), vh = get_attr_f(head, "height", 24.0f);
    char vb[128];
    if(get_attr(head, "viewBox", vb, sizeof vb)) {
        float a = 0, b = 0, c = 0, d = 0;
        if(sscanf(vb, "%f %f %f %f", &a, &b, &c, &d) == 4 && c > 0.0f && d > 0.0f) {
            vx = a; vy = b; vw = c; vh = d;
        }
    }
    if(vw <= 0.0f) vw = 24.0f;
    if(vh <= 0.0f) vh = 24.0f;

    unsigned d = tg_dpi_clamp(dpi);
    int out_w = width > 0 ? width : tg_dpi_scale_px((int)(vw + 0.5f), d);
    int out_h = height > 0 ? height : tg_dpi_scale_px((int)(vh + 0.5f), d);
    if(out_w < 1) out_w = 1;
    if(out_h < 1) out_h = 1;
    if(out_w > TG_SVG_MAX_DIM || out_h > TG_SVG_MAX_DIM) return TG_ERROR;

    svg_ctx ctx = {0};
    ctx.width = out_w; ctx.height = out_h;
    ctx.vx = vx; ctx.vy = vy; ctx.vw = vw; ctx.vh = vh;
    ctx.sx = (float)out_w / vw; ctx.sy = (float)out_h / vh;
    ctx.rgba = (unsigned char *)calloc((size_t)out_w * (size_t)out_h * 4u, 1u);
    if(!ctx.rgba) return TG_ERROR;

    float avg_scale = (ctx.sx + ctx.sy) * 0.5f;
    const char *p = svg_end + 1;
    while((p = strchr(p, '<')) != NULL) {
        p++;
        if(*p == '/' || *p == '!' || *p == '?') continue;
        const char *end = strchr(p, '>');
        if(!end) break;
        size_t tlen = (size_t)(end - p);
        char *tag = (char *)malloc(tlen + 1u);
        if(!tag) break;
        memcpy(tag, p, tlen); tag[tlen] = 0;
        p = end + 1;

        char name[32] = "";
        size_t ni = 0;
        while(tag[ni] && !isspace((unsigned char)tag[ni]) && tag[ni] != '/' && ni + 1 < sizeof name) {
            name[ni] = tag[ni]; ni++;
        }
        name[ni] = 0;

        char fbuf[64], sbuf[64];
        uint32_t fill_rgb = 0x000000u, stroke_rgb = 0x000000u;
        int has_fill = 1, has_stroke = 0;
        if(get_attr(tag, "fill", fbuf, sizeof fbuf)) (void)parse_svg_color(fbuf, &fill_rgb, &has_fill);
        if(get_attr(tag, "stroke", sbuf, sizeof sbuf)) (void)parse_svg_color(sbuf, &stroke_rgb, &has_stroke);
        float sw = get_attr_f(tag, "stroke-width", 1.0f) * avg_scale;
        float op = get_attr_f(tag, "opacity", 1.0f);
        if(op < 0.0f) op = 0.0f;
        if(op > 1.0f) op = 1.0f;
        unsigned alpha = (unsigned)(op * 255.0f + 0.5f);

        if(!strcmp(name, "rect")) {
            float rx = get_attr_f(tag, "x", 0.0f), ry = get_attr_f(tag, "y", 0.0f);
            float rw = get_attr_f(tag, "width", 0.0f), rh = get_attr_f(tag, "height", 0.0f);
            float rad = get_attr_f(tag, "rx", get_attr_f(tag, "ry", 0.0f));
            svg_pt tl = map_pt(&ctx, rx, ry), br = map_pt(&ctx, rx + rw, ry + rh);
            float px_r = rad * avg_scale;
            float cx = (tl.x + br.x) * 0.5f, cy = (tl.y + br.y) * 0.5f;
            float hx = (br.x - tl.x) * 0.5f, hy = (br.y - tl.y) * 0.5f;
            if(px_r > fminf(hx, hy)) px_r = fminf(hx, hy);
            int ix0 = (int)floorf(tl.x - sw - 2), iy0 = (int)floorf(tl.y - sw - 2);
            int ix1 = (int)ceilf(br.x + sw + 2), iy1 = (int)ceilf(br.y + sw + 2);
            if(ix0 < 0) ix0 = 0;
            if(iy0 < 0) iy0 = 0;
            if(ix1 >= out_w) ix1 = out_w - 1;
            if(iy1 >= out_h) iy1 = out_h - 1;
            for(int y = iy0; y <= iy1; y++) {
                for(int x = ix0; x <= ix1; x++) {
                    float qx = fabsf((float)x + 0.5f - cx) - (hx - px_r);
                    float qy = fabsf((float)y + 0.5f - cy) - (hy - px_r);
                    float ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0;
                    float ind = qx > qy ? qx : qy; if(ind > 0) ind = 0;
                    float dist = sqrtf(ox * ox + oy * oy) + ind - px_r;
                    if(has_fill) {
                        float cov = 0.5f - dist;
                        if(cov > 0.0f) blend_px(&ctx, x, y, fill_rgb, (unsigned)(fminf(cov, 1.0f) * (float)alpha + 0.5f));
                    }
                    if(has_stroke && sw > 0.0f) {
                        float cov = 0.5f - (fabsf(dist) - sw * 0.5f);
                        if(cov > 0.0f) blend_px(&ctx, x, y, stroke_rgb, (unsigned)(fminf(cov, 1.0f) * (float)alpha + 0.5f));
                    }
                }
            }
        } else if(!strcmp(name, "circle") || !strcmp(name, "ellipse")) {
            float cx0 = get_attr_f(tag, "cx", 0.0f), cy0 = get_attr_f(tag, "cy", 0.0f);
            float rx = !strcmp(name, "circle") ? get_attr_f(tag, "r", 0.0f) : get_attr_f(tag, "rx", 0.0f);
            float ry = !strcmp(name, "circle") ? rx : get_attr_f(tag, "ry", 0.0f);
            svg_pt poly[64];
            for(int k = 0; k < 64; k++) {
                float a = (float)k * (6.28318530718f / 64.0f);
                poly[k] = map_pt(&ctx, cx0 + rx * cosf(a), cy0 + ry * sinf(a));
            }
            if(has_fill) fill_polygon_aa(&ctx, poly, 64, fill_rgb, alpha);
            if(has_stroke) stroke_polyline(&ctx, poly, 64, 1, sw, stroke_rgb, alpha);
        } else if(!strcmp(name, "line")) {
            if(has_stroke) {
                svg_pt a = map_pt(&ctx, get_attr_f(tag, "x1", 0), get_attr_f(tag, "y1", 0));
                svg_pt b = map_pt(&ctx, get_attr_f(tag, "x2", 0), get_attr_f(tag, "y2", 0));
                draw_aa_segment(&ctx, a.x, a.y, b.x, b.y, sw * 0.5f, stroke_rgb, alpha);
            }
        } else if(!strcmp(name, "polygon") || !strcmp(name, "polyline")) {
            char pbuf[2048];
            if(get_attr(tag, "points", pbuf, sizeof pbuf)) {
                svg_pt poly[512]; size_t n = 0;
                const char *q = pbuf; int ok = 1;
                while(n < 512) {
                    float x = read_num(&q, &ok), y = read_num(&q, &ok);
                    if(!ok) break;
                    poly[n++] = map_pt(&ctx, x, y);
                }
                int closed = !strcmp(name, "polygon");
                if(has_fill && n >= 3) fill_polygon_aa(&ctx, poly, n, fill_rgb, alpha);
                if(has_stroke && n >= 2) stroke_polyline(&ctx, poly, n, closed, sw, stroke_rgb, alpha);
            }
        } else if(!strcmp(name, "path")) {
            char *dbuf = (char *)malloc(tlen + 1u);
            if(dbuf) {
                if(get_attr(tag, "d", dbuf, tlen + 1u)) {
                    render_path(&ctx, dbuf, has_fill, fill_rgb, has_stroke, stroke_rgb, sw, alpha);
                }
                free(dbuf);
            }
        }
        free(tag);
    }

    int rc = TG_OK;
    if(tg_photo_width(target) != out_w || tg_photo_height(target) != out_h) {
        rc = tg_photo_resize(target, out_w, out_h);
    }
    if(rc == TG_OK) {
        const int offs[4] = {0, 1, 2, 3};
        rc = tg_photo_put_block(target, ctx.rgba, out_w * 4, 4, offs, 0, 0, out_w, out_h, 1);
    }
    free(ctx.rgba);
    return rc;
}

int tg_svg_load_photo(const char *file_path, tg_photo *target, int width, int height, unsigned dpi) {
    if(!file_path || !*file_path || !target) return TG_ERROR;
    FILE *fp = fopen(file_path, "rb");
    if(!fp) return TG_ERROR;
    if(fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return TG_ERROR; }
    long sz = ftell(fp);
    if(sz <= 0 || sz > 2 * 1024 * 1024) { fclose(fp); return TG_ERROR; }
    rewind(fp);
    char *xml = (char *)malloc((size_t)sz + 1u);
    if(!xml) { fclose(fp); return TG_ERROR; }
    size_t got = fread(xml, 1, (size_t)sz, fp);
    fclose(fp);
    xml[got] = 0;
    int rc = tg_svg_render_photo(xml, target, width, height, dpi);
    free(xml);
    return rc;
}
