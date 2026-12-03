#ifndef TKGPU_VIDEO_SURFACE_H
#define TKGPU_VIDEO_SURFACE_H
#include "TKGPUPhoto.H"
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint64_t frames;
    uint64_t bytes;
} tg_video_stats;

/* Fast direct video frame ingestion into any TKGPU PhotoImage. */
int tg_video_blit_bgra(tg_photo *target, int width, int height, const unsigned char *bgra, size_t stride);
int tg_video_blit_rgba(tg_photo *target, int width, int height, const unsigned char *rgba, size_t stride);
int tg_video_blit_nv12(tg_photo *target, int width, int height,
                       const unsigned char *y_plane, size_t y_stride,
                       const unsigned char *uv_plane, size_t uv_stride);

/* Diagnostic / benchmark FPV NV12 test pattern generator. */
int tg_video_push_test_nv12(tg_photo *target, int width, int height, unsigned frame_index);
void tg_video_get_stats(tg_video_stats *out);

#endif
