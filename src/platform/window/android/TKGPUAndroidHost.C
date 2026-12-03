#include "TKGPUAndroidHost.H"
#include "../../../compat/tk/TKGPUWindow.H"
#include "../../time/TKGPUClock.H"
#include "TKGPUUtf8.H"
#include <stdlib.h>
#include <string.h>

#ifdef __ANDROID__
#include <android/native_window.h>
#include <android/native_window_jni.h>
#include <jni.h>
#endif

typedef struct {
    tg_window *owner;
    int width;
    int height;
    unsigned dpi;
    int visible;
    void *surface; /* ANativeWindow * on __ANDROID__ */
} tg_android_window;

static tg_android_window *g_active_android = NULL;
static char g_android_clip[8192];
static int g_touch_down_x = 0, g_touch_down_y = 0, g_touch_active = 0;

static void android_present_canvas(tg_android_window *n, tg_canvas *canvas) {
    if(!n || !canvas) return;
#ifdef __ANDROID__
    ANativeWindow *aw = (ANativeWindow *)n->surface;
    if(!aw) return;
    int cw = tg_canvas_width(canvas), ch = tg_canvas_height(canvas);
    if(cw <= 0 || ch <= 0) return;
    ANativeWindow_setBuffersGeometry(aw, cw, ch, WINDOW_FORMAT_RGBA_8888);
    ANativeWindow_Buffer buf;
    if(ANativeWindow_lock(aw, &buf, NULL) != 0) return;
    const uint32_t *src = tg_canvas_pixels(canvas);
    int copy_w = cw < buf.width ? cw : buf.width;
    int copy_h = ch < buf.height ? ch : buf.height;
    uint32_t *dst = (uint32_t *)buf.bits;
    for(int y = 0; y < copy_h; y++) {
        const uint32_t *srow = src + (size_t)y * (size_t)cw;
        uint32_t *drow = dst + (size_t)y * (size_t)buf.stride;
        for(int x = 0; x < copy_w; x++) {
            uint32_t p = srow[x]; /* 0x00RRGGBB -> ABGR little-endian RGBA_8888 */
            uint32_t r = (p >> 16) & 0xffu;
            uint32_t g = (p >> 8) & 0xffu;
            uint32_t b = p & 0xffu;
            drow[x] = 0xff000000u | (b << 16) | (g << 8) | r;
        }
    }
    ANativeWindow_unlockAndPost(aw);
#else
    (void)n; (void)canvas;
#endif
}

int TKGPU_AndroidAttachSurface(void *anative_window, int width, int height, unsigned dpi) {
    if(!g_active_android) return 0;
#ifdef __ANDROID__
    if(g_active_android->surface) {
        ANativeWindow_release((ANativeWindow *)g_active_android->surface);
        g_active_android->surface = NULL;
    }
    if(anative_window) {
        ANativeWindow_acquire((ANativeWindow *)anative_window);
        g_active_android->surface = anative_window;
        if(width <= 0) width = ANativeWindow_getWidth((ANativeWindow *)anative_window);
        if(height <= 0) height = ANativeWindow_getHeight((ANativeWindow *)anative_window);
    }
#else
    g_active_android->surface = anative_window;
#endif
    TKGPU_AndroidResize(width, height, dpi);
    return 1;
}

void TKGPU_AndroidDetachSurface(void) {
    if(!g_active_android) return;
#ifdef __ANDROID__
    if(g_active_android->surface) {
        ANativeWindow_release((ANativeWindow *)g_active_android->surface);
    }
#endif
    g_active_android->surface = NULL;
}

void TKGPU_AndroidResize(int width, int height, unsigned dpi) {
    if(!g_active_android) return;
    if(width > 0) g_active_android->width = width;
    if(height > 0) g_active_android->height = height;
    if(dpi >= 72u && dpi <= 960u) {
        g_active_android->dpi = dpi;
        if(g_active_android->owner) tg_window_apply_dpi(g_active_android->owner, dpi);
    }
    if(g_active_android->owner) {
        g_active_android->owner->dirty = 1;
        g_active_android->owner->layout_dirty = 1;
    }
}

void TKGPU_AndroidTouch(int action, int x, int y, int pointer_id) {
    (void)pointer_id;
    if(!g_active_android || !g_active_android->owner) return;
    /* Android MotionEvent actions: 0=DOWN, 1=UP, 2=MOVE, 3=CANCEL */
    if(action == 0) {
        g_touch_active = 1;
        g_touch_down_x = x;
        g_touch_down_y = y;
        tg_window_input(g_active_android->owner, TG_POINTER_MOVE, x, y, 0);
        tg_window_input(g_active_android->owner, TG_POINTER_DOWN, x, y, 1u);
    } else if(action == 2) {
        tg_window_input(g_active_android->owner, TG_POINTER_MOVE, x, y, g_touch_active ? 1u : 0u);
    } else if(action == 1 || action == 3) {
        g_touch_active = 0;
        tg_window_input(g_active_android->owner, TG_POINTER_UP, x, y, 1u);
    }
}

void TKGPU_AndroidScroll(int x, int y, int delta) {
    if(!g_active_android || !g_active_android->owner || delta == 0) return;
    tg_window_input(g_active_android->owner, TG_WHEEL, x, y, (uint32_t)(uint16_t)(int16_t)delta);
}

void TKGPU_AndroidKey(int android_keycode, int down) {
    if(!g_active_android || !g_active_android->owner) return;
    uint32_t key = 0;
    switch(android_keycode) {
    case 67: key = TG_KEY_BACKSPACE; break; /* KEYCODE_DEL */
    case 112: key = TG_KEY_DELETE; break;   /* KEYCODE_FORWARD_DEL */
    case 66: key = TG_KEY_RETURN; break;    /* KEYCODE_ENTER */
    case 61: key = TG_KEY_TAB; break;       /* KEYCODE_TAB */
    case 111: key = TG_KEY_ESCAPE; break;   /* KEYCODE_ESCAPE */
    case 19: key = TG_KEY_ARROW_UP; break;  /* KEYCODE_DPAD_UP */
    case 20: key = TG_KEY_ARROW_DOWN; break;/* KEYCODE_DPAD_DOWN */
    case 21: key = TG_KEY_LEFT; break;      /* KEYCODE_DPAD_LEFT */
    case 22: key = TG_KEY_RIGHT; break;     /* KEYCODE_DPAD_RIGHT */
    case 122: key = TG_KEY_HOME; break;     /* KEYCODE_MOVE_HOME */
    case 123: key = TG_KEY_END; break;      /* KEYCODE_MOVE_END */
    default: break;
    }
    if(key) tg_window_input(g_active_android->owner, down ? TG_KEY_DOWN : TG_KEY_UP, 0, 0, key);
}

void TKGPU_AndroidText(const char *utf8) {
    if(!g_active_android || !g_active_android->owner || !utf8) return;
    size_t len = strlen(utf8), off = 0;
    while(off < len) {
        uint32_t scalar = 0; size_t used = 0;
        if(tg_utf8_decode((const unsigned char *)utf8 + off, len - off, &scalar, &used) != TG_OK) break;
        if(scalar >= 32u && scalar != 127u && scalar <= 0x10ffffu) {
            tg_window_input(g_active_android->owner, TG_TEXT_INPUT, 0, 0, scalar);
        }
        off += used;
    }
}

int TKGPU_AndroidClipboardPut(const char *utf8) {
    if(!utf8) return 0;
    size_t len = strlen(utf8);
    if(len >= sizeof g_android_clip) len = sizeof g_android_clip - 1u;
    memcpy(g_android_clip, utf8, len);
    g_android_clip[len] = 0;
    return 1;
}

int TKGPU_AndroidClipboardGet(char *out, size_t cap) {
    if(!out || !cap || !g_android_clip[0]) return 0;
    size_t len = strlen(g_android_clip);
    if(len >= cap) len = cap - 1u;
    memcpy(out, g_android_clip, len);
    out[len] = 0;
    return 1;
}

#ifdef __ANDROID__
/* Ready-to-use JNI entrypoints for com.kerbot.tkgpu.TKGPUAndroidView */
JNIEXPORT void JNICALL Java_com_kerbot_tkgpu_TKGPUAndroidView_nativeAttachSurface(
    JNIEnv *env, jclass cls, jobject surface, jint width, jint height, jint dpi) {
    (void)cls;
    ANativeWindow *aw = surface ? ANativeWindow_fromSurface(env, surface) : NULL;
    if(aw) {
        TKGPU_AndroidAttachSurface(aw, (int)width, (int)height, dpi > 0 ? (unsigned)dpi : 160u);
        ANativeWindow_release(aw);
    } else {
        TKGPU_AndroidDetachSurface();
    }
}

JNIEXPORT void JNICALL Java_com_kerbot_tkgpu_TKGPUAndroidView_nativeResize(
    JNIEnv *env, jclass cls, jint width, jint height, jint dpi) {
    (void)env; (void)cls;
    TKGPU_AndroidResize((int)width, (int)height, dpi > 0 ? (unsigned)dpi : 160u);
}

JNIEXPORT void JNICALL Java_com_kerbot_tkgpu_TKGPUAndroidView_nativeTouch(
    JNIEnv *env, jclass cls, jint action, jint x, jint y, jint pointerId) {
    (void)env; (void)cls;
    TKGPU_AndroidTouch((int)action, (int)x, (int)y, (int)pointerId);
}

JNIEXPORT void JNICALL Java_com_kerbot_tkgpu_TKGPUAndroidView_nativeScroll(
    JNIEnv *env, jclass cls, jint x, jint y, jint delta) {
    (void)env; (void)cls;
    TKGPU_AndroidScroll((int)x, (int)y, (int)delta);
}

JNIEXPORT void JNICALL Java_com_kerbot_tkgpu_TKGPUAndroidView_nativeKey(
    JNIEnv *env, jclass cls, jint keycode, jboolean down) {
    (void)env; (void)cls;
    TKGPU_AndroidKey((int)keycode, down ? 1 : 0);
}

JNIEXPORT void JNICALL Java_com_kerbot_tkgpu_TKGPUAndroidView_nativeText(
    JNIEnv *env, jclass cls, jstring text) {
    (void)cls;
    if(!text) return;
    const char *utf = (*env)->GetStringUTFChars(env, text, NULL);
    if(utf) {
        TKGPU_AndroidText(utf);
        (*env)->ReleaseStringUTFChars(env, text, utf);
    }
}
#endif

/* ---- tg_window host contract implementation ---- */
int tg_window_open(tg_window *w) {
    if(!w) return 0;
    tg_android_window *n = (tg_android_window *)calloc(1, sizeof *n);
    if(!n) return 0;
    n->owner = w;
    n->width = w->requested_width > 0 ? w->requested_width : 1080;
    n->height = w->requested_height > 0 ? w->requested_height : 1920;
    n->dpi = w->dpi > 0 ? w->dpi : 160u;
    n->visible = 1;
    w->native = n;
    g_active_android = n;
    tg_window_apply_dpi(w, n->dpi);
    w->dirty = 1;
    w->layout_dirty = 1;
    return 1;
}

void tg_window_close_native(tg_window *w) {
    tg_android_window *n = w ? (tg_android_window *)w->native : NULL;
    if(n) {
#ifdef __ANDROID__
        if(n->surface) { ANativeWindow_release((ANativeWindow *)n->surface); n->surface = NULL; }
#endif
        if(g_active_android == n) g_active_android = NULL;
    }
    if(w) w->alive = 0;
}

void tg_window_free_native(tg_window *w) {
    tg_android_window *n = w ? (tg_android_window *)w->native : NULL;
    if(!n) return;
    tg_window_close_native(w);
    free(n);
    w->native = NULL;
}

int tg_window_poll_native(tg_window *w) {
    tg_android_window *n = w ? (tg_android_window *)w->native : NULL;
    if(!n || w->withdrawn || !n->visible) return 0;
    if(w->dirty || w->layout_dirty) {
        uint64_t begin = 0, end = 0;
        (void)tg_clock_now(&begin);
        (void)tg_window_select(w, n->width, n->height);
        int changed = tg_window_refresh(w, n->width, n->height);
        if(changed && w->canvas) {
            android_present_canvas(n, w->canvas);
            (void)tg_clock_now(&end);
            w->present_frames++;
            w->last_frame_us = end >= begin ? (end - begin) * 1000u : 0u;
            w->present_time_us += w->last_frame_us;
            return 1;
        }
    }
    return 0;
}

int tg_window_set_title(tg_window *w, const char *title) { (void)w; (void)title; return 1; }
int tg_window_set_size(tg_window *w, int width, int height) {
    tg_android_window *n = w ? (tg_android_window *)w->native : NULL;
    if(!n || width <= 0 || height <= 0) return 0;
    n->width = width; n->height = height;
    w->dirty = 1; w->layout_dirty = 1;
    return 1;
}
int tg_window_set_geometry(tg_window *w, int width, int height, int pos, int x, int y, int nx, int ny) {
    (void)pos; (void)x; (void)y; (void)nx; (void)ny;
    return tg_window_set_size(w, width, height);
}
int tg_window_limits(tg_window *w) { (void)w; return 1; }
int tg_window_screen(tg_window *w, int *width, int *height) {
    tg_android_window *n = w ? (tg_android_window *)w->native : NULL;
    if(!width || !height) return 0;
    *width = n ? n->width : 1080;
    *height = n ? n->height : 1920;
    return 1;
}
int tg_window_origin(tg_window *w, int *x, int *y) { (void)w; if(x) *x = 0; if(y) *y = 0; return 1; }
int tg_window_set_visible(tg_window *w, int visible) {
    tg_android_window *n = w ? (tg_android_window *)w->native : NULL;
    if(n) n->visible = visible ? 1 : 0;
    return 1;
}
int tg_window_override(tg_window *w, int enabled) { if(w) w->override_redirect = enabled ? 1 : 0; return 1; }
int tg_window_custom_caption(tg_window *w, int enabled) { (void)w; (void)enabled; return 0; }
int tg_window_caption_action(tg_window *w, int action) { (void)w; (void)action; return 0; }
int tg_window_caption_state(tg_window *w) { (void)w; return 0; }
const char *tg_window_backend_name(const tg_window *w) { (void)w; return "android-nativewindow"; }
const char *tg_window_dpi_awareness_name(void) { return "android-display-density"; }
