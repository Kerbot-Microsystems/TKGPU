#include "TKGPUVideoSurface.H"
#include <stdlib.h>
#include <string.h>

static uint64_t g_video_frames = 0;
static uint64_t g_video_bytes = 0;

static unsigned char clamp_u8(int v) {
    return (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v);
}

static int photo_put_rgba(tg_photo *target, const unsigned char *rgba, int w, int h) {
    const int offs[4] = {0, 1, 2, 3};
    return tg_photo_put_block(target, rgba, w * 4, 4, offs, 0, 0, w, h, 1);
}

int tg_video_blit_rgba(tg_photo *target, int width, int height, const unsigned char *rgba, size_t stride) {
    if(!target || !rgba || width <= 0 || height <= 0 || width > 8192 || height > 8192) return TG_ERROR;
    if(stride < (size_t)width * 4u) return TG_ERROR;
    if(tg_photo_width(target) != width || tg_photo_height(target) != height) {
        if(tg_photo_resize(target, width, height) != TG_OK) return TG_ERROR;
    }
    const int offs[4] = {0, 1, 2, 3};
    int rc = tg_photo_put_block(target, rgba, (int)stride, 4, offs, 0, 0, width, height, 1);
    if(rc != TG_OK) return rc;
    g_video_frames++;
    g_video_bytes += (uint64_t)width * (uint64_t)height * 4u;
    return TG_OK;
}

int tg_video_blit_bgra(tg_photo *target, int width, int height, const unsigned char *bgra, size_t stride) {
    if(!target || !bgra || width <= 0 || height <= 0 || width > 8192 || height > 8192) return TG_ERROR;
    if(stride < (size_t)width * 4u) return TG_ERROR;
    if(tg_photo_width(target) != width || tg_photo_height(target) != height) {
        if(tg_photo_resize(target, width, height) != TG_OK) return TG_ERROR;
    }
    size_t total = (size_t)width * (size_t)height * 4u;
    unsigned char *rgba = (unsigned char *)malloc(total);
    if(!rgba) return TG_ERROR;
    for(int y = 0; y < height; y++) {
        const unsigned char *s = bgra + (size_t)y * stride;
        unsigned char *d = rgba + (size_t)y * (size_t)width * 4u;
        for(int x = 0; x < width; x++) {
            d[x * 4 + 0] = s[x * 4 + 2];
            d[x * 4 + 1] = s[x * 4 + 1];
            d[x * 4 + 2] = s[x * 4 + 0];
            d[x * 4 + 3] = 255u;
        }
    }
    int rc = photo_put_rgba(target, rgba, width, height);
    free(rgba);
    if(rc == TG_OK) {
        g_video_frames++;
        g_video_bytes += (uint64_t)total;
    }
    return rc;
}

/* Fast integer BT.601 NV12 (Y + interleaved UV) -> RGBA conversion for hardware
   video decoder surfaces (DXVA2 / D3D11VA / VA-API / NVDEC / FFmpeg). */
int tg_video_blit_nv12(tg_photo *target, int width, int height,
                       const unsigned char *y_plane, size_t y_stride,
                       const unsigned char *uv_plane, size_t uv_stride) {
    if(!target || !y_plane || !uv_plane || width <= 0 || height <= 0 || width > 8192 || height > 8192) return TG_ERROR;
    if(y_stride < (size_t)width || uv_stride < (size_t)((width + 1) & ~1)) return TG_ERROR;
    if(tg_photo_width(target) != width || tg_photo_height(target) != height) {
        if(tg_photo_resize(target, width, height) != TG_OK) return TG_ERROR;
    }
    size_t total = (size_t)width * (size_t)height * 4u;
    unsigned char *rgba = (unsigned char *)malloc(total);
    if(!rgba) return TG_ERROR;

    for(int y = 0; y < height; y++) {
        const unsigned char *yr = y_plane + (size_t)y * y_stride;
        const unsigned char *uvr = uv_plane + (size_t)(y >> 1) * uv_stride;
        unsigned char *dst = rgba + (size_t)y * (size_t)width * 4u;
        for(int x = 0; x < width; x++) {
            int c = (int)yr[x] - 16;
            if(c < 0) c = 0;
            int u = (int)uvr[(x & ~1) + 0] - 128;
            int v = (int)uvr[(x & ~1) + 1] - 128;
            int c298 = 298 * c;
            dst[x * 4 + 0] = clamp_u8((c298 + 409 * v + 128) >> 8);
            dst[x * 4 + 1] = clamp_u8((c298 - 100 * u - 208 * v + 128) >> 8);
            dst[x * 4 + 2] = clamp_u8((c298 + 516 * u + 128) >> 8);
            dst[x * 4 + 3] = 255u;
        }
    }
    int rc = photo_put_rgba(target, rgba, width, height);
    free(rgba);
    if(rc == TG_OK) {
        g_video_frames++;
        g_video_bytes += (uint64_t)width * (uint64_t)height * 3u / 2u;
    }
    return rc;
}

int tg_video_push_test_nv12(tg_photo *target, int width, int height, unsigned frame_index) {
    if(!target || width < 2 || height < 2 || width > 2048 || height > 2048) return TG_ERROR;
    int ew = width & ~1, eh = height & ~1;
    size_t y_bytes = (size_t)ew * (size_t)eh;
    size_t uv_bytes = (size_t)ew * (size_t)(eh / 2);
    unsigned char *y_plane = (unsigned char *)malloc(y_bytes);
    unsigned char *uv_plane = (unsigned char *)malloc(uv_bytes);
    if(!y_plane || !uv_plane) { free(y_plane); free(uv_plane); return TG_ERROR; }

    for(int y = 0; y < eh; y++) {
        for(int x = 0; x < ew; x++) {
            y_plane[(size_t)y * (size_t)ew + (size_t)x] = (unsigned char)(16 + (((x + (int)frame_index * 4) * 219) / ew) % 220);
        }
    }
    for(int y = 0; y < eh / 2; y++) {
        for(int x = 0; x < ew; x += 2) {
            uv_plane[(size_t)y * (size_t)ew + (size_t)x + 0] = (unsigned char)(64 + (y * 128) / (eh / 2));
            uv_plane[(size_t)y * (size_t)ew + (size_t)x + 1] = (unsigned char)(192 - (x * 128) / ew);
        }
    }
    int rc = tg_video_blit_nv12(target, ew, eh, y_plane, (size_t)ew, uv_plane, (size_t)ew);
    free(y_plane);
    free(uv_plane);
    return rc;
}

void tg_video_get_stats(tg_video_stats *out) {
    if(!out) return;
    out->frames = g_video_frames;
    out->bytes = g_video_bytes;
}
