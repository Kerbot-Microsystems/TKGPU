#ifndef TKGPU_VIEWPORT3D_H
#define TKGPU_VIEWPORT3D_H
#include "TKGPUMath3D.H"
#include "TKGPUPhoto.H"
#include <stddef.h>
#include <stdint.h>

typedef enum {
    TG_SHADER_PHONG = 0,
    TG_SHADER_LAMBERT,
    TG_SHADER_FLAT,
    TG_SHADER_WIREFRAME,
    TG_SHADER_TEXTURED,
    TG_SHADER_DEPTH
} tg_shader_mode;

typedef struct {
    float x, y, z;
    float nx, ny, nz;
    float u, v;
    uint32_t rgb;
} tg_vertex3d;

typedef struct {
    tg_vertex3d v[3];
} tg_tri3d;

typedef struct {
    float x, y, z;
    float intensity;
    uint32_t rgb;
    unsigned char use_rgb;
} tg_point3d;

typedef struct {
    size_t triangle_count;
    size_t point_count;
    size_t rendered_triangles;
    size_t rendered_points;
    int width;
    int height;
} tg_scene3d_stats;

typedef struct tg_scene3d tg_scene3d;

tg_scene3d *tg_scene3d_create(int width, int height);
void tg_scene3d_destroy(tg_scene3d *s);
int tg_scene3d_resize(tg_scene3d *s, int width, int height);
void tg_scene3d_clear(tg_scene3d *s);

void tg_scene3d_set_camera(tg_scene3d *s, tg_vec3 eye, tg_vec3 target, tg_vec3 up, float fov_deg);
void tg_scene3d_orbit(tg_scene3d *s, float yaw_deg, float pitch_deg, float distance, tg_vec3 target);
void tg_scene3d_set_light(tg_scene3d *s, tg_vec3 dir, float ambient, float specular);
void tg_scene3d_set_background(tg_scene3d *s, uint32_t rgb);
void tg_scene3d_set_shader(tg_scene3d *s, tg_shader_mode mode);
void tg_scene3d_set_grid(tg_scene3d *s, int enabled, float extent, float step);
void tg_scene3d_set_axes(tg_scene3d *s, int enabled, float length);
void tg_scene3d_set_point_size(tg_scene3d *s, int radius);

int tg_scene3d_add_triangle(tg_scene3d *s, tg_tri3d tri);
int tg_scene3d_add_box(tg_scene3d *s, tg_mat4 xform, float sx, float sy, float sz, uint32_t rgb);
int tg_scene3d_add_drone(tg_scene3d *s, tg_vec3 pos, float roll_deg, float pitch_deg, float yaw_deg, float scale);
int tg_scene3d_load_obj(tg_scene3d *s, const char *path, uint32_t rgb, float scale);
int tg_scene3d_add_point(tg_scene3d *s, tg_point3d pt);

typedef enum {
    TG_3D_BACKEND_AUTO = 0,
    TG_3D_BACKEND_CPU,
    TG_3D_BACKEND_GPU
} tg_3d_backend_mode;

void tg_scene3d_set_backend(tg_scene3d *s, tg_3d_backend_mode mode);
const char *tg_scene3d_active_backend(const tg_scene3d *s);

/* Render the scene into an RGBA byte buffer (or directly into a tg_photo).
   Optional texture photo is sampled in TG_SHADER_TEXTURED mode. */
int tg_scene3d_render_photo(tg_scene3d *s, tg_photo *target, const tg_photo *texture);
void tg_scene3d_get_stats(const tg_scene3d *s, tg_scene3d_stats *out);

#endif
