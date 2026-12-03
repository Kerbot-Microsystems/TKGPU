#ifndef TKGPU_GPU3D_H
#define TKGPU_GPU3D_H
#include "../scene3d/TKGPUMath3D.H"
#include "../scene3d/TKGPUViewport3D.H"
#include <stddef.h>
#include <stdint.h>

typedef struct tg_gpu3d tg_gpu3d;

/* Probe whether a hardware (or WARP) D3D11 offscreen 3D pipeline is available. */
int tg_gpu3d_supported(void);

tg_gpu3d *tg_gpu3d_create(void);
void tg_gpu3d_destroy(tg_gpu3d *gpu);
const char *tg_gpu3d_backend_name(const tg_gpu3d *gpu);

/* Render triangles & LiDAR point cloud on GPU into an RGBA8 buffer (width*height*4).
   Returns 1 on success, 0 if unsupported or device failure (caller falls back to CPU). */
int tg_gpu3d_render(tg_gpu3d *gpu,
                    int width, int height,
                    tg_mat4 vp, tg_vec3 eye, tg_vec3 light_dir,
                    float ambient, float specular,
                    uint32_t bg_rgb, tg_shader_mode shader,
                    const tg_tri3d *tris, size_t tri_count,
                    const tg_point3d *points, size_t point_count, int point_size,
                    unsigned char *out_rgba);

#endif
