#include "TKGPUViewport3D.H"
#include "../gpu/TKGPUGpu3D.H"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    TG_3D_MAX_DIM = 4096,
    TG_3D_MAX_TRIS = 262144,
    TG_3D_MAX_POINTS = 524288
};

struct tg_scene3d {
    int width, height;
    float *depth;
    unsigned char *rgba;

    tg_vec3 eye, target, up;
    float fov_deg, znear, zfar;
    tg_vec3 light_dir;
    float ambient, specular;
    uint32_t bg_rgb;
    tg_shader_mode shader;

    int show_grid, show_axes, point_size;
    float grid_extent, grid_step, axes_length;

    tg_tri3d *tris;
    size_t tri_count, tri_cap;
    tg_point3d *points;
    size_t point_count, point_cap;

    size_t rendered_tris, rendered_points;
    tg_3d_backend_mode backend_mode;
    tg_gpu3d *gpu;
    int gpu_init_tried;
    int last_used_gpu;
};

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

static uint32_t heatmap_color(float t) {
    t = clampf(t, 0.0f, 1.0f);
    float r = 0.0f, g = 0.0f, b = 0.0f;
    if(t < 0.25f) {
        float u = t * 4.0f;
        r = 0.0f; g = u; b = 1.0f;
    } else if(t < 0.5f) {
        float u = (t - 0.25f) * 4.0f;
        r = 0.0f; g = 1.0f; b = 1.0f - u;
    } else if(t < 0.75f) {
        float u = (t - 0.5f) * 4.0f;
        r = u; g = 1.0f; b = 0.0f;
    } else {
        float u = (t - 0.75f) * 4.0f;
        r = 1.0f; g = 1.0f - u; b = 0.0f;
    }
    unsigned ri = (unsigned)(r * 255.0f + 0.5f);
    unsigned gi = (unsigned)(g * 255.0f + 0.5f);
    unsigned bi = (unsigned)(b * 255.0f + 0.5f);
    return (ri << 16) | (gi << 8) | bi;
}

static int alloc_buffers(tg_scene3d *s, int width, int height) {
    if(width <= 0 || height <= 0 || width > TG_3D_MAX_DIM || height > TG_3D_MAX_DIM) return TG_ERROR;
    size_t pixels = (size_t)width * (size_t)height;
    float *depth = (float *)malloc(pixels * sizeof(float));
    unsigned char *rgba = (unsigned char *)malloc(pixels * 4u);
    if(!depth || !rgba) {
        free(depth);
        free(rgba);
        return TG_ERROR;
    }
    free(s->depth);
    free(s->rgba);
    s->depth = depth;
    s->rgba = rgba;
    s->width = width;
    s->height = height;
    return TG_OK;
}

tg_scene3d *tg_scene3d_create(int width, int height) {
    tg_scene3d *s = (tg_scene3d *)calloc(1, sizeof *s);
    if(!s) return NULL;
    if(alloc_buffers(s, width > 0 ? width : 320, height > 0 ? height : 240) != TG_OK) {
        free(s);
        return NULL;
    }
    s->eye = tg_v3(4.0f, 3.0f, 5.0f);
    s->target = tg_v3(0.0f, 0.0f, 0.0f);
    s->up = tg_v3(0.0f, 1.0f, 0.0f);
    s->fov_deg = 50.0f;
    s->znear = 0.1f;
    s->zfar = 500.0f;
    s->light_dir = tg_v3_norm(tg_v3(0.55f, 0.85f, 0.45f));
    s->ambient = 0.25f;
    s->specular = 0.35f;
    s->bg_rgb = 0x101826u;
    s->shader = TG_SHADER_PHONG;
    s->show_grid = 1;
    s->grid_extent = 5.0f;
    s->grid_step = 1.0f;
    s->show_axes = 1;
    s->axes_length = 1.5f;
    s->point_size = 2;
    return s;
}

void tg_scene3d_destroy(tg_scene3d *s) {
    if(!s) return;
    tg_gpu3d_destroy(s->gpu);
    free(s->depth);
    free(s->rgba);
    free(s->tris);
    free(s->points);
    free(s);
}
void tg_scene3d_set_backend(tg_scene3d *s, tg_3d_backend_mode mode) {
    if(s) s->backend_mode = mode;
}
const char *tg_scene3d_active_backend(const tg_scene3d *s) {
    if(!s) return "cpu";
    if(s->last_used_gpu && s->gpu) return tg_gpu3d_backend_name(s->gpu);
    return "cpu";
}

int tg_scene3d_resize(tg_scene3d *s, int width, int height) {
    if(!s) return TG_ERROR;
    if(s->width == width && s->height == height) return TG_OK;
    return alloc_buffers(s, width, height);
}

void tg_scene3d_clear(tg_scene3d *s) {
    if(!s) return;
    s->tri_count = 0;
    s->point_count = 0;
}

void tg_scene3d_set_camera(tg_scene3d *s, tg_vec3 eye, tg_vec3 target, tg_vec3 up, float fov_deg) {
    if(!s) return;
    s->eye = eye;
    s->target = target;
    s->up = up;
    s->fov_deg = clampf(fov_deg, 10.0f, 140.0f);
}

void tg_scene3d_orbit(tg_scene3d *s, float yaw_deg, float pitch_deg, float distance, tg_vec3 target) {
    if(!s) return;
    float yr = yaw_deg * 3.14159265358979323846f / 180.0f;
    float pr = clampf(pitch_deg, -85.0f, 85.0f) * 3.14159265358979323846f / 180.0f;
    float d = distance > 0.2f ? distance : 0.2f;
    float cp = cosf(pr);
    s->target = target;
    s->eye = tg_v3(target.x + d * cp * sinf(yr), target.y + d * sinf(pr), target.z + d * cp * cosf(yr));
    s->up = tg_v3(0.0f, 1.0f, 0.0f);
}

void tg_scene3d_set_light(tg_scene3d *s, tg_vec3 dir, float ambient, float specular) {
    if(!s) return;
    s->light_dir = tg_v3_norm(dir);
    s->ambient = clampf(ambient, 0.0f, 1.0f);
    s->specular = clampf(specular, 0.0f, 1.0f);
}

void tg_scene3d_set_background(tg_scene3d *s, uint32_t rgb) { if(s) s->bg_rgb = rgb & 0xffffffu; }
void tg_scene3d_set_shader(tg_scene3d *s, tg_shader_mode mode) { if(s) s->shader = mode; }
void tg_scene3d_set_grid(tg_scene3d *s, int enabled, float extent, float step) {
    if(!s) return;
    s->show_grid = enabled != 0;
    if(extent > 0.1f) s->grid_extent = extent;
    if(step > 0.05f) s->grid_step = step;
}
void tg_scene3d_set_axes(tg_scene3d *s, int enabled, float length) {
    if(!s) return;
    s->show_axes = enabled != 0;
    if(length > 0.05f) s->axes_length = length;
}
void tg_scene3d_set_point_size(tg_scene3d *s, int radius) {
    if(!s) return;
    s->point_size = radius < 1 ? 1 : radius > 6 ? 6 : radius;
}

int tg_scene3d_add_triangle(tg_scene3d *s, tg_tri3d tri) {
    if(!s || s->tri_count >= TG_3D_MAX_TRIS) return TG_ERROR;
    if(s->tri_count == s->tri_cap) {
        size_t cap = s->tri_cap ? s->tri_cap * 2u : 256u;
        if(cap > TG_3D_MAX_TRIS) cap = TG_3D_MAX_TRIS;
        tg_tri3d *next = (tg_tri3d *)realloc(s->tris, cap * sizeof *next);
        if(!next) return TG_ERROR;
        s->tris = next;
        s->tri_cap = cap;
    }
    s->tris[s->tri_count++] = tri;
    return TG_OK;
}

int tg_scene3d_add_point(tg_scene3d *s, tg_point3d pt) {
    if(!s || s->point_count >= TG_3D_MAX_POINTS) return TG_ERROR;
    if(s->point_count == s->point_cap) {
        size_t cap = s->point_cap ? s->point_cap * 2u : 1024u;
        if(cap > TG_3D_MAX_POINTS) cap = TG_3D_MAX_POINTS;
        tg_point3d *next = (tg_point3d *)realloc(s->points, cap * sizeof *next);
        if(!next) return TG_ERROR;
        s->points = next;
        s->point_cap = cap;
    }
    s->points[s->point_count++] = pt;
    return TG_OK;
}

int tg_scene3d_add_box(tg_scene3d *s, tg_mat4 xform, float sx, float sy, float sz, uint32_t rgb) {
    float hx = sx * 0.5f, hy = sy * 0.5f, hz = sz * 0.5f;
    static const float faces[6][15] = {
        /* 4 corners (x,y,z) + normal (nx,ny,nz) */
        {-1,-1, 1,  1,-1, 1,  1, 1, 1, -1, 1, 1,  0, 0, 1},
        { 1,-1,-1, -1,-1,-1, -1, 1,-1,  1, 1,-1,  0, 0,-1},
        {-1, 1, 1,  1, 1, 1,  1, 1,-1, -1, 1,-1,  0, 1, 0},
        {-1,-1,-1,  1,-1,-1,  1,-1, 1, -1,-1, 1,  0,-1, 0},
        { 1,-1, 1,  1,-1,-1,  1, 1,-1,  1, 1, 1,  1, 0, 0},
        {-1,-1,-1, -1,-1, 1, -1, 1, 1, -1, 1,-1, -1, 0, 0}
    };
    static const float uvs[4][2] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};
    for(int f = 0; f < 6; f++) {
        tg_vec3 n = tg_m4_mul_dir(xform, tg_v3(faces[f][12], faces[f][13], faces[f][14]));
        tg_vertex3d q[4];
        for(int k = 0; k < 4; k++) {
            tg_vec3 p = tg_m4_mul_point(xform, tg_v3(faces[f][k * 3] * hx, faces[f][k * 3 + 1] * hy, faces[f][k * 3 + 2] * hz));
            q[k] = (tg_vertex3d){p.x, p.y, p.z, n.x, n.y, n.z, uvs[k][0], uvs[k][1], rgb};
        }
        if(tg_scene3d_add_triangle(s, (tg_tri3d){{q[0], q[1], q[2]}}) != TG_OK) return TG_ERROR;
        if(tg_scene3d_add_triangle(s, (tg_tri3d){{q[0], q[2], q[3]}}) != TG_OK) return TG_ERROR;
    }
    return TG_OK;
}

int tg_scene3d_add_drone(tg_scene3d *s, tg_vec3 pos, float roll_deg, float pitch_deg, float yaw_deg, float scale) {
    if(!s) return TG_ERROR;
    float rad = 3.14159265358979323846f / 180.0f;
    float sc = scale > 0.01f ? scale : 1.0f;
    tg_mat4 base = tg_m4_mul(tg_m4_translate(pos.x, pos.y, pos.z),
        tg_m4_mul(tg_m4_rotate_y(yaw_deg * rad),
        tg_m4_mul(tg_m4_rotate_x(pitch_deg * rad),
        tg_m4_mul(tg_m4_rotate_z(roll_deg * rad), tg_m4_scale(sc, sc, sc)))));

    /* Central airframe body & battery canopy */
    if(tg_scene3d_add_box(s, base, 0.75f, 0.24f, 1.05f, 0x2c3e50u) != TG_OK) return TG_ERROR;
    if(tg_scene3d_add_box(s, tg_m4_mul(base, tg_m4_translate(0.0f, 0.16f, -0.05f)), 0.50f, 0.14f, 0.65f, 0x3b82f6u) != TG_OK) return TG_ERROR;
    /* Forward FPV camera pod */
    if(tg_scene3d_add_box(s, tg_m4_mul(base, tg_m4_translate(0.0f, -0.04f, -0.62f)), 0.26f, 0.20f, 0.22f, 0xf59e0bu) != TG_OK) return TG_ERROR;

    /* Two diagonal X-frame arms */
    tg_mat4 arm1 = tg_m4_mul(base, tg_m4_rotate_y(45.0f * rad));
    tg_mat4 arm2 = tg_m4_mul(base, tg_m4_rotate_y(-45.0f * rad));
    if(tg_scene3d_add_box(s, arm1, 2.30f, 0.08f, 0.12f, 0x64748bu) != TG_OK) return TG_ERROR;
    if(tg_scene3d_add_box(s, arm2, 2.30f, 0.08f, 0.12f, 0x64748bu) != TG_OK) return TG_ERROR;

    /* 4 motor housings & propeller discs (front=emerald, rear=crimson) */
    static const float motors[4][3] = {
        {-0.80f, 0.08f, -0.80f},
        { 0.80f, 0.08f, -0.80f},
        {-0.80f, 0.08f,  0.80f},
        { 0.80f, 0.08f,  0.80f}
    };
    for(int m = 0; m < 4; m++) {
        uint32_t mcol = m < 2 ? 0x10b981u : 0xef4444u;
        tg_mat4 mp = tg_m4_mul(base, tg_m4_translate(motors[m][0], motors[m][1], motors[m][2]));
        if(tg_scene3d_add_box(s, mp, 0.22f, 0.22f, 0.22f, mcol) != TG_OK) return TG_ERROR;
        tg_mat4 prop = tg_m4_mul(base, tg_m4_translate(motors[m][0], motors[m][1] + 0.15f, motors[m][2]));
        if(tg_scene3d_add_box(s, prop, 0.72f, 0.025f, 0.10f, 0xe2e8f0u) != TG_OK) return TG_ERROR;
        if(tg_scene3d_add_box(s, tg_m4_mul(prop, tg_m4_rotate_y(90.0f * rad)), 0.72f, 0.025f, 0.10f, 0xe2e8f0u) != TG_OK) return TG_ERROR;
    }
    return TG_OK;
}

static int parse_obj_index(const char *tok, int *vi, int *ti, int *ni) {
    *vi = *ti = *ni = 0;
    char *end = NULL;
    long v = strtol(tok, &end, 10);
    if(end == tok) return 0;
    *vi = (int)v;
    if(*end == '/') {
        const char *p = end + 1;
        if(*p && *p != '/') {
            *ti = (int)strtol(p, &end, 10);
            p = end;
        }
        if(*p == '/') {
            *ni = (int)strtol(p + 1, &end, 10);
        }
    }
    return 1;
}

int tg_scene3d_load_obj(tg_scene3d *s, const char *path, uint32_t rgb, float scale) {
    if(!s || !path || !*path) return TG_ERROR;
    FILE *fp = fopen(path, "r");
    if(!fp) return TG_ERROR;
    float sc = scale > 0.0f ? scale : 1.0f;

    tg_vec3 *pos = NULL, *nrm = NULL;
    float *uv = NULL;
    size_t p_cnt = 0, p_cap = 0, n_cnt = 0, n_cap = 0, t_cnt = 0, t_cap = 0;
    char line[512];
    int rc = TG_OK;

    while(fgets(line, sizeof line, fp)) {
        if(line[0] == 'v' && line[1] == ' ') {
            float x = 0, y = 0, z = 0;
            if(sscanf(line + 2, "%f %f %f", &x, &y, &z) == 3) {
                if(p_cnt == p_cap) {
                    size_t cap = p_cap ? p_cap * 2u : 256u;
                    tg_vec3 *next = (tg_vec3 *)realloc(pos, cap * sizeof *next);
                    if(!next) { rc = TG_ERROR; break; }
                    pos = next; p_cap = cap;
                }
                pos[p_cnt++] = tg_v3(x * sc, y * sc, z * sc);
            }
        } else if(line[0] == 'v' && line[1] == 'n' && line[2] == ' ') {
            float x = 0, y = 1, z = 0;
            if(sscanf(line + 3, "%f %f %f", &x, &y, &z) == 3) {
                if(n_cnt == n_cap) {
                    size_t cap = n_cap ? n_cap * 2u : 256u;
                    tg_vec3 *next = (tg_vec3 *)realloc(nrm, cap * sizeof *next);
                    if(!next) { rc = TG_ERROR; break; }
                    nrm = next; n_cap = cap;
                }
                nrm[n_cnt++] = tg_v3_norm(tg_v3(x, y, z));
            }
        } else if(line[0] == 'v' && line[1] == 't' && line[2] == ' ') {
            float u = 0, v = 0;
            if(sscanf(line + 3, "%f %f", &u, &v) == 2) {
                if(t_cnt == t_cap) {
                    size_t cap = t_cap ? t_cap * 2u : 256u;
                    float *next = (float *)realloc(uv, cap * 2u * sizeof(float));
                    if(!next) { rc = TG_ERROR; break; }
                    uv = next; t_cap = cap;
                }
                uv[t_cnt * 2u] = u;
                uv[t_cnt * 2u + 1u] = v;
                t_cnt++;
            }
        } else if(line[0] == 'f' && line[1] == ' ') {
            tg_vertex3d poly[16];
            int count = 0;
            char *p = line + 2;
            while(*p && count < 16) {
                while(*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
                if(!*p) break;
                char *start = p;
                while(*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') p++;
                if(*p) *p++ = '\0';
                int vi = 0, ti = 0, ni = 0;
                if(!parse_obj_index(start, &vi, &ti, &ni)) continue;
                int pi = vi < 0 ? (int)p_cnt + vi : vi - 1;
                if(pi < 0 || (size_t)pi >= p_cnt) continue;
                tg_vertex3d vtx = {pos[pi].x, pos[pi].y, pos[pi].z, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, rgb};
                if(ti) {
                    int txi = ti < 0 ? (int)t_cnt + ti : ti - 1;
                    if(txi >= 0 && (size_t)txi < t_cnt) {
                        vtx.u = uv[(size_t)txi * 2u];
                        vtx.v = 1.0f - uv[(size_t)txi * 2u + 1u];
                    }
                }
                if(ni) {
                    int nri = ni < 0 ? (int)n_cnt + ni : ni - 1;
                    if(nri >= 0 && (size_t)nri < n_cnt) {
                        vtx.nx = nrm[nri].x; vtx.ny = nrm[nri].y; vtx.nz = nrm[nri].z;
                    }
                }
                poly[count++] = vtx;
            }
            for(int k = 1; k + 1 < count; k++) {
                tg_tri3d tri = {{poly[0], poly[k], poly[k + 1]}};
                if(tri.v[0].nx == 0.0f && tri.v[0].ny == 1.0f && tri.v[0].nz == 0.0f && n_cnt == 0) {
                    tg_vec3 e1 = tg_v3_sub(tg_v3(tri.v[1].x, tri.v[1].y, tri.v[1].z), tg_v3(tri.v[0].x, tri.v[0].y, tri.v[0].z));
                    tg_vec3 e2 = tg_v3_sub(tg_v3(tri.v[2].x, tri.v[2].y, tri.v[2].z), tg_v3(tri.v[0].x, tri.v[0].y, tri.v[0].z));
                    tg_vec3 fn = tg_v3_norm(tg_v3_cross(e1, e2));
                    for(int j = 0; j < 3; j++) { tri.v[j].nx = fn.x; tri.v[j].ny = fn.y; tri.v[j].nz = fn.z; }
                }
                if(tg_scene3d_add_triangle(s, tri) != TG_OK) { rc = TG_ERROR; break; }
            }
            if(rc != TG_OK) break;
        }
    }
    fclose(fp);
    free(pos);
    free(nrm);
    free(uv);
    return rc;
}

static void put_pixel(tg_scene3d *s, int x, int y, float z, uint32_t rgb) {
    if(x < 0 || y < 0 || x >= s->width || y >= s->height) return;
    size_t idx = (size_t)y * (size_t)s->width + (size_t)x;
    if(z < s->depth[idx]) {
        s->depth[idx] = z;
        unsigned char *dst = s->rgba + idx * 4u;
        dst[0] = (unsigned char)((rgb >> 16) & 255u);
        dst[1] = (unsigned char)((rgb >> 8) & 255u);
        dst[2] = (unsigned char)(rgb & 255u);
        dst[3] = 255u;
    }
}

static void draw_line_3d(tg_scene3d *s, tg_mat4 vp, tg_vec3 a, tg_vec3 b, uint32_t rgb) {
    tg_vec4 ca = tg_m4_mul_v4(vp, (tg_vec4){a.x, a.y, a.z, 1.0f});
    tg_vec4 cb = tg_m4_mul_v4(vp, (tg_vec4){b.x, b.y, b.z, 1.0f});
    if(ca.w <= 0.05f || cb.w <= 0.05f) return;
    float x0 = (ca.x / ca.w * 0.5f + 0.5f) * (float)(s->width - 1);
    float y0 = (0.5f - ca.y / ca.w * 0.5f) * (float)(s->height - 1);
    float z0 = ca.z / ca.w;
    float x1 = (cb.x / cb.w * 0.5f + 0.5f) * (float)(s->width - 1);
    float y1 = (0.5f - cb.y / cb.w * 0.5f) * (float)(s->height - 1);
    float z1 = cb.z / cb.w;

    float dx = x1 - x0, dy = y1 - y0;
    int steps = (int)(fabsf(dx) > fabsf(dy) ? fabsf(dx) : fabsf(dy));
    if(steps < 1) steps = 1;
    if(steps > s->width + s->height) steps = s->width + s->height;
    float inv = 1.0f / (float)steps;
    for(int k = 0; k <= steps; k++) {
        float t = (float)k * inv;
        int px = (int)(x0 + dx * t + 0.5f);
        int py = (int)(y0 + dy * t + 0.5f);
        float pz = z0 + (z1 - z0) * t;
        if(pz >= -1.0f && pz <= 1.0f) put_pixel(s, px, py, pz - 1e-4f, rgb);
    }
}

static uint32_t shade_color(const tg_scene3d *s, uint32_t base_rgb, tg_vec3 normal, tg_vec3 world_pos, float depth_ndc) {
    if(s->shader == TG_SHADER_DEPTH) {
        float d = clampf(1.0f - (depth_ndc * 0.5f + 0.5f), 0.0f, 1.0f);
        unsigned g = (unsigned)(d * 255.0f + 0.5f);
        return (g << 16) | (g << 8) | g;
    }
    tg_vec3 n = tg_v3_norm(normal);
    float ndotl = tg_v3_dot(n, s->light_dir);
    if(ndotl < 0.0f) ndotl = -ndotl * 0.25f; /* Soft back-side fill light. */
    float diff = s->ambient + (1.0f - s->ambient) * ndotl;
    float spec = 0.0f;
    if(s->shader == TG_SHADER_PHONG && ndotl > 0.0f && s->specular > 0.0f) {
        tg_vec3 view = tg_v3_norm(tg_v3_sub(s->eye, world_pos));
        tg_vec3 halfv = tg_v3_norm(tg_v3_add(s->light_dir, view));
        float ndoth = tg_v3_dot(n, halfv);
        if(ndoth > 0.0f) spec = powf(ndoth, 24.0f) * s->specular;
    }
    float br = (float)((base_rgb >> 16) & 255u) / 255.0f;
    float bg = (float)((base_rgb >> 8) & 255u) / 255.0f;
    float bb = (float)(base_rgb & 255u) / 255.0f;
    unsigned r = (unsigned)(clampf(br * diff + spec, 0.0f, 1.0f) * 255.0f + 0.5f);
    unsigned g = (unsigned)(clampf(bg * diff + spec, 0.0f, 1.0f) * 255.0f + 0.5f);
    unsigned b = (unsigned)(clampf(bb * diff + spec, 0.0f, 1.0f) * 255.0f + 0.5f);
    return (r << 16) | (g << 8) | b;
}

static float edge_fn(float ax, float ay, float bx, float by, float cx, float cy) {
    return (cx - ax) * (by - ay) - (cy - ay) * (bx - ax);
}

int tg_scene3d_render_photo(tg_scene3d *s, tg_photo *target, const tg_photo *texture) {
    if(!s || !target) return TG_ERROR;
    size_t pixels = (size_t)s->width * (size_t)s->height;
    unsigned char br = (unsigned char)((s->bg_rgb >> 16) & 255u);
    unsigned char bg = (unsigned char)((s->bg_rgb >> 8) & 255u);
    unsigned char bb = (unsigned char)(s->bg_rgb & 255u);
    for(size_t k = 0; k < pixels; k++) {
        s->depth[k] = 2.0f;
        s->rgba[k * 4u + 0] = br;
        s->rgba[k * 4u + 1] = bg;
        s->rgba[k * 4u + 2] = bb;
        s->rgba[k * 4u + 3] = 255u;
    }
    s->rendered_tris = 0;
    s->rendered_points = 0;

    float aspect = (float)s->width / (float)(s->height > 0 ? s->height : 1);
    tg_mat4 proj = tg_m4_perspective(s->fov_deg, aspect, s->znear, s->zfar);
    tg_mat4 view = tg_m4_look_at(s->eye, s->target, s->up);
    tg_mat4 vp = tg_m4_mul(proj, view);

    s->last_used_gpu = 0;
    if(s->backend_mode != TG_3D_BACKEND_CPU && s->shader != TG_SHADER_TEXTURED) {
        if(!s->gpu && !s->gpu_init_tried) {
            s->gpu_init_tried = 1;
            s->gpu = tg_gpu3d_create();
        }
        if(s->gpu && tg_gpu3d_render(s->gpu, s->width, s->height, vp, s->eye, s->light_dir,
                                     s->ambient, s->specular, s->bg_rgb, s->shader,
                                     s->tris, s->tri_count, s->points, s->point_count, s->point_size,
                                     s->rgba)) {
            s->last_used_gpu = 1;
            s->rendered_tris = s->tri_count;
            s->rendered_points = s->point_count;
            if(tg_photo_width(target) != s->width || tg_photo_height(target) != s->height) {
                if(tg_photo_resize(target, s->width, s->height) != TG_OK) return TG_ERROR;
            }
            const int offs[4] = {0, 1, 2, 3};
            return tg_photo_put_block(target, s->rgba, s->width * 4, 4, offs, 0, 0, s->width, s->height, 1);
        }
    }

    if(s->show_grid) {
        float ext = s->grid_extent;
        float step = s->grid_step > 0.05f ? s->grid_step : 1.0f;
        int steps = (int)(ext / step);
        if(steps > 40) steps = 40;
        for(int k = -steps; k <= steps; k++) {
            float c = (float)k * step;
            uint32_t col = k == 0 ? 0x334155u : 0x1e293bu;
            draw_line_3d(s, vp, tg_v3(c, 0.0f, -ext), tg_v3(c, 0.0f, ext), col);
            draw_line_3d(s, vp, tg_v3(-ext, 0.0f, c), tg_v3(ext, 0.0f, c), col);
        }
    }
    if(s->show_axes) {
        float L = s->axes_length;
        draw_line_3d(s, vp, tg_v3(0, 0, 0), tg_v3(L, 0, 0), 0xef4444u);
        draw_line_3d(s, vp, tg_v3(0, 0, 0), tg_v3(0, L, 0), 0x22c55eu);
        draw_line_3d(s, vp, tg_v3(0, 0, 0), tg_v3(0, 0, L), 0x3b82f6u);
    }

    int tex_w = texture ? tg_photo_width(texture) : 0;
    int tex_h = texture ? tg_photo_height(texture) : 0;
    const unsigned char *tex_px = (texture && tex_w > 0 && tex_h > 0) ? tg_photo_pixels((tg_photo *)texture) : NULL;

    for(size_t t = 0; t < s->tri_count; t++) {
        const tg_tri3d *tri = &s->tris[t];
        if(s->shader == TG_SHADER_WIREFRAME) {
            tg_vec3 p0 = tg_v3(tri->v[0].x, tri->v[0].y, tri->v[0].z);
            tg_vec3 p1 = tg_v3(tri->v[1].x, tri->v[1].y, tri->v[1].z);
            tg_vec3 p2 = tg_v3(tri->v[2].x, tri->v[2].y, tri->v[2].z);
            draw_line_3d(s, vp, p0, p1, tri->v[0].rgb);
            draw_line_3d(s, vp, p1, p2, tri->v[0].rgb);
            draw_line_3d(s, vp, p2, p0, tri->v[0].rgb);
            s->rendered_tris++;
            continue;
        }
        tg_vec4 clip[3];
        float sx[3], sy[3], sz[3], inv_w[3];
        int behind = 0;
        for(int k = 0; k < 3; k++) {
            clip[k] = tg_m4_mul_v4(vp, (tg_vec4){tri->v[k].x, tri->v[k].y, tri->v[k].z, 1.0f});
            if(clip[k].w <= 0.05f) { behind = 1; break; }
            inv_w[k] = 1.0f / clip[k].w;
            sx[k] = (clip[k].x * inv_w[k] * 0.5f + 0.5f) * (float)(s->width - 1);
            sy[k] = (0.5f - clip[k].y * inv_w[k] * 0.5f) * (float)(s->height - 1);
            sz[k] = clip[k].z * inv_w[k];
        }
        if(behind) continue;

        float area = edge_fn(sx[0], sy[0], sx[1], sy[1], sx[2], sy[2]);
        if(fabsf(area) < 1e-4f) continue;
        float inv_area = 1.0f / area;

        int min_x = (int)floorf(fminf(sx[0], fminf(sx[1], sx[2])));
        int max_x = (int)ceilf(fmaxf(sx[0], fmaxf(sx[1], sx[2])));
        int min_y = (int)floorf(fminf(sy[0], fminf(sy[1], sy[2])));
        int max_y = (int)ceilf(fmaxf(sy[0], fmaxf(sy[1], sy[2])));
        if(max_x < 0 || max_y < 0 || min_x >= s->width || min_y >= s->height) continue;
        if(min_x < 0) min_x = 0;
        if(min_y < 0) min_y = 0;
        if(max_x >= s->width) max_x = s->width - 1;
        if(max_y >= s->height) max_y = s->height - 1;

        tg_vec3 flat_n = tg_v3_norm(tg_v3(
            tri->v[0].nx + tri->v[1].nx + tri->v[2].nx,
            tri->v[0].ny + tri->v[1].ny + tri->v[2].ny,
            tri->v[0].nz + tri->v[1].nz + tri->v[2].nz));
        uint32_t flat_col = s->shader == TG_SHADER_FLAT ?
            shade_color(s, tri->v[0].rgb, flat_n, tg_v3(tri->v[0].x, tri->v[0].y, tri->v[0].z), sz[0]) : 0;
        s->rendered_tris++;

        for(int y = min_y; y <= max_y; y++) {
            float py = (float)y + 0.5f;
            for(int x = min_x; x <= max_x; x++) {
                float px = (float)x + 0.5f;
                float w0 = edge_fn(sx[1], sy[1], sx[2], sy[2], px, py) * inv_area;
                float w1 = edge_fn(sx[2], sy[2], sx[0], sy[0], px, py) * inv_area;
                float w2 = 1.0f - w0 - w1;
                if(w0 < 0.0f || w1 < 0.0f || w2 < 0.0f) continue;

                float z = w0 * sz[0] + w1 * sz[1] + w2 * sz[2];
                if(z < -1.0f || z > 1.0f) continue;
                size_t idx = (size_t)y * (size_t)s->width + (size_t)x;
                if(z >= s->depth[idx]) continue;

                uint32_t rgb = tri->v[0].rgb;
                if(s->shader == TG_SHADER_FLAT) {
                    rgb = flat_col;
                } else {
                    if(s->shader == TG_SHADER_TEXTURED && tex_px) {
                        float pw = w0 * inv_w[0] + w1 * inv_w[1] + w2 * inv_w[2];
                        float u = (w0 * tri->v[0].u * inv_w[0] + w1 * tri->v[1].u * inv_w[1] + w2 * tri->v[2].u * inv_w[2]) / pw;
                        float v = (w0 * tri->v[0].v * inv_w[0] + w1 * tri->v[1].v * inv_w[1] + w2 * tri->v[2].v * inv_w[2]) / pw;
                        int tx = ((int)(u * (float)tex_w)) % tex_w; if(tx < 0) tx += tex_w;
                        int ty = ((int)(v * (float)tex_h)) % tex_h; if(ty < 0) ty += tex_h;
                        const unsigned char *tp = tex_px + ((size_t)ty * (size_t)tex_w + (size_t)tx) * 4u;
                        rgb = ((uint32_t)tp[0] << 16) | ((uint32_t)tp[1] << 8) | (uint32_t)tp[2];
                    }
                    tg_vec3 n = tg_v3(
                        w0 * tri->v[0].nx + w1 * tri->v[1].nx + w2 * tri->v[2].nx,
                        w0 * tri->v[0].ny + w1 * tri->v[1].ny + w2 * tri->v[2].ny,
                        w0 * tri->v[0].nz + w1 * tri->v[1].nz + w2 * tri->v[2].nz);
                    tg_vec3 wp = tg_v3(
                        w0 * tri->v[0].x + w1 * tri->v[1].x + w2 * tri->v[2].x,
                        w0 * tri->v[0].y + w1 * tri->v[1].y + w2 * tri->v[2].y,
                        w0 * tri->v[0].z + w1 * tri->v[1].z + w2 * tri->v[2].z);
                    rgb = shade_color(s, rgb, n, wp, z);
                }
                s->depth[idx] = z;
                unsigned char *dst = s->rgba + idx * 4u;
                dst[0] = (unsigned char)((rgb >> 16) & 255u);
                dst[1] = (unsigned char)((rgb >> 8) & 255u);
                dst[2] = (unsigned char)(rgb & 255u);
                dst[3] = 255u;
            }
        }
    }

    /* Render LiDAR / 3D point cloud with depth testing & splat radius. */
    if(s->point_count > 0) {
        float min_y = FLT_MAX, max_y = -FLT_MAX;
        for(size_t k = 0; k < s->point_count; k++) {
            if(s->points[k].y < min_y) min_y = s->points[k].y;
            if(s->points[k].y > max_y) max_y = s->points[k].y;
        }
        float span_y = (max_y - min_y) > 1e-4f ? (max_y - min_y) : 1.0f;
        int rad = s->point_size > 1 ? s->point_size - 1 : 0;

        for(size_t k = 0; k < s->point_count; k++) {
            const tg_point3d *pt = &s->points[k];
            tg_vec4 c = tg_m4_mul_v4(vp, (tg_vec4){pt->x, pt->y, pt->z, 1.0f});
            if(c.w <= 0.05f) continue;
            float inv = 1.0f / c.w;
            float nz = c.z * inv;
            if(nz < -1.0f || nz > 1.0f) continue;
            int px = (int)((c.x * inv * 0.5f + 0.5f) * (float)(s->width - 1) + 0.5f);
            int py = (int)((0.5f - c.y * inv * 0.5f) * (float)(s->height - 1) + 0.5f);
            if(px < -rad || py < -rad || px >= s->width + rad || py >= s->height + rad) continue;

            uint32_t col = pt->use_rgb ? pt->rgb : heatmap_color((pt->y - min_y) / span_y);
            for(int dy = -rad; dy <= rad; dy++) {
                for(int dx = -rad; dx <= rad; dx++) {
                    if(rad > 1 && dx * dx + dy * dy > rad * rad + 1) continue;
                    put_pixel(s, px + dx, py + dy, nz, col);
                }
            }
            s->rendered_points++;
        }
    }

    if(tg_photo_width(target) != s->width || tg_photo_height(target) != s->height) {
        if(tg_photo_resize(target, s->width, s->height) != TG_OK) return TG_ERROR;
    }
    const int offs[4] = {0, 1, 2, 3};
    return tg_photo_put_block(target, s->rgba, s->width * 4, 4, offs, 0, 0, s->width, s->height, 1);
}

void tg_scene3d_get_stats(const tg_scene3d *s, tg_scene3d_stats *out) {
    if(!out) return;
    memset(out, 0, sizeof *out);
    if(!s) return;
    out->triangle_count = s->tri_count;
    out->point_count = s->point_count;
    out->rendered_triangles = s->rendered_tris;
    out->rendered_points = s->rendered_points;
    out->width = s->width;
    out->height = s->height;
}
