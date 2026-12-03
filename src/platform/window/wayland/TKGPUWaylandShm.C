#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "TKGPUWaylandShm.H"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/syscall.h>
#ifndef MFD_CLOEXEC
#define MFD_CLOEXEC 0x0001u
#endif
#endif

static void shm_buffer_release(void *data, struct wl_buffer *buffer) {
    (void)buffer;
    tg_wl_shm_slot *slot = (tg_wl_shm_slot *)data;
    if(slot) slot->busy = 0;
}

static const struct wl_buffer_listener g_shm_buffer_listener = {
    shm_buffer_release
};

static int create_shm_fd(size_t size) {
    int fd = -1;
#if defined(__linux__) && defined(SYS_memfd_create)
    fd = (int)syscall(SYS_memfd_create, "tkgpu-wl-shm", MFD_CLOEXEC);
#endif
    if(fd < 0) {
        static unsigned seq = 0;
        char name[64];
        for(unsigned attempt = 0; attempt < 32; attempt++) {
            snprintf(name, sizeof name, "/tkgpu-wl-%ld-%u", (long)getpid(), ++seq);
            fd = shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0600);
            if(fd >= 0) {
                (void)shm_unlink(name);
                int flags = fcntl(fd, F_GETFD);
                if(flags >= 0) (void)fcntl(fd, F_SETFD, flags | FD_CLOEXEC);
                break;
            }
            if(errno != EEXIST) return -1;
        }
    }
    if(fd < 0) return -1;
    int rc;
    do {
        rc = ftruncate(fd, (off_t)size);
    } while(rc < 0 && errno == EINTR);
    if(rc < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

static void release_slot(tg_wl_shm_slot *slot) {
    if(!slot) return;
    if(slot->buffer) {
        wl_buffer_destroy(slot->buffer);
        slot->buffer = NULL;
    }
    if(slot->data && slot->size > 0) {
        munmap(slot->data, slot->size);
    }
    slot->data = NULL;
    slot->size = 0;
    slot->width = 0;
    slot->height = 0;
    slot->stride = 0;
    slot->busy = 0;
}

void tg_wl_shm_destroy(tg_wl_shm *shm) {
    if(!shm) return;
    release_slot(&shm->slots[0]);
    release_slot(&shm->slots[1]);
}

static int ensure_slot(struct wl_shm *shm_global, tg_wl_shm_slot *slot, int width, int height) {
    if(!shm_global || !slot || width <= 0 || height <= 0 || width > 16384 || height > 16384) return 0;
    if(slot->buffer && slot->data && slot->width == width && slot->height == height) return 1;
    release_slot(slot);
    int stride = width * 4;
    size_t size = (size_t)stride * (size_t)height;
    int fd = create_shm_fd(size);
    if(fd < 0) return 0;
    void *mem = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if(mem == MAP_FAILED) {
        close(fd);
        return 0;
    }
    struct wl_shm_pool *pool = wl_shm_create_pool(shm_global, fd, (int)size);
    close(fd);
    if(!pool) {
        munmap(mem, size);
        return 0;
    }
    struct wl_buffer *buf = wl_shm_pool_create_buffer(pool, 0, width, height, stride, WL_SHM_FORMAT_XRGB8888);
    wl_shm_pool_destroy(pool);
    if(!buf) {
        munmap(mem, size);
        return 0;
    }
    wl_buffer_add_listener(buf, &g_shm_buffer_listener, slot);
    slot->buffer = buf;
    slot->data = mem;
    slot->size = size;
    slot->width = width;
    slot->height = height;
    slot->stride = stride;
    slot->busy = 0;
    return 1;
}

int tg_wl_shm_present(tg_wl_window *n, tg_canvas *canvas, int content_changed, int full_upload) {
    if(!n || !n->surface || !n->shm_global || !canvas) return 0;
    int width = tg_canvas_width(canvas);
    int height = tg_canvas_height(canvas);
    if(width <= 0 || height <= 0) return 0;

    tg_wl_shm_slot *slot = NULL;
    if(!n->shm.slots[0].busy) slot = &n->shm.slots[0];
    else if(!n->shm.slots[1].busy) slot = &n->shm.slots[1];
    else slot = &n->shm.slots[0];

    int realloced = (!slot->buffer || slot->width != width || slot->height != height);
    if(!ensure_slot(n->shm_global, slot, width, height)) return 0;

    tg_rect damage = {0, 0, width, height};
    int need_copy = full_upload || realloced || n->force_full_upload;
    if(content_changed) {
        if(need_copy) {
            tg_rect ignored;
            (void)tg_canvas_damage(canvas, &ignored);
        } else if(tg_canvas_damage(canvas, &damage)) {
            int l = damage.x < 0 ? 0 : damage.x;
            int t = damage.y < 0 ? 0 : damage.y;
            int r = damage.x + damage.w > width ? width : damage.x + damage.w;
            int b = damage.y + damage.h > height ? height : damage.y + damage.h;
            if(r > l && b > t) damage = (tg_rect){l, t, r - l, b - t};
            else need_copy = 1;
        }
    }

    /* Double-buffered slots may differ from the previous committed buffer, so
       always keep the chosen buffer completely up to date with the canvas. */
    const uint32_t *src = tg_canvas_pixels(canvas);
    if(!src) return 0;
    memcpy(slot->data, src, (size_t)width * (size_t)height * sizeof(uint32_t));

#ifdef TKGPU_WL_HAVE_VIEWPORTER
    if(n->viewport && n->logical_w > 0 && n->logical_h > 0) {
#ifdef WL_SURFACE_SET_BUFFER_SCALE_SINCE_VERSION
        if(wl_proxy_get_version((struct wl_proxy *)n->surface) >= WL_SURFACE_SET_BUFFER_SCALE_SINCE_VERSION) {
            wl_surface_set_buffer_scale(n->surface, 1);
        }
#endif
        wp_viewport_set_destination(n->viewport, n->logical_w, n->logical_h);
    } else
#endif
    {
        int bscale = n->integer_scale > 0 ? n->integer_scale : 1;
#ifdef WL_SURFACE_SET_BUFFER_SCALE_SINCE_VERSION
        if(wl_proxy_get_version((struct wl_proxy *)n->surface) >= WL_SURFACE_SET_BUFFER_SCALE_SINCE_VERSION) {
            wl_surface_set_buffer_scale(n->surface, bscale);
        }
#else
        (void)bscale;
#endif
    }

    wl_surface_attach(n->surface, slot->buffer, 0, 0);
#if defined(WL_SURFACE_DAMAGE_BUFFER_SINCE_VERSION)
    if(wl_proxy_get_version((struct wl_proxy *)n->surface) >= WL_SURFACE_DAMAGE_BUFFER_SINCE_VERSION) {
        if(need_copy) wl_surface_damage_buffer(n->surface, 0, 0, width, height);
        else wl_surface_damage_buffer(n->surface, damage.x, damage.y, damage.w, damage.h);
    } else
#endif
    {
        wl_surface_damage(n->surface, 0, 0, n->logical_w > 0 ? n->logical_w : width, n->logical_h > 0 ? n->logical_h : height);
    }

    slot->busy = 1;
    n->force_full_upload = 0;
    wl_surface_commit(n->surface);
    wl_display_flush(n->display);
    return 1;
}
