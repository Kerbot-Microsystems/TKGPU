#include "TKGPUWaylandEgl.H"
#include <stdlib.h>
#include <string.h>

#ifdef TKGPU_WL_HAVE_EGL
#include <wayland-egl.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#ifdef TKGPU_WL_DIRECT_GLES2
#include "../../../render/gpu/TKGPUGles2.H"
#endif

typedef struct {
    struct wl_egl_window *win;
    EGLDisplay dpy;
    EGLContext ctx;
    EGLSurface surf;
    GLuint prog, tex;
#ifdef TKGPU_WL_DIRECT_GLES2
    tg_gles2 *renderer;
    uint64_t last_hits,last_uploads,last_bytes;
#endif
    int width, height, upload_width, upload_height;
    unsigned char *rgba;
} wl_egl_state;

static GLuint compile_shader(GLenum type, const char *src) {
    GLuint s = glCreateShader(type);
    if(!s) return 0;
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if(!ok) { glDeleteShader(s); return 0; }
    return s;
}

static wl_egl_state *create_egl(tg_wl_window *n, int w, int h) {
    wl_egl_state *e = (wl_egl_state *)calloc(1, sizeof *e);
    if(!e) return NULL;
    PFNEGLGETPLATFORMDISPLAYEXTPROC platform_display=(PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
    e->dpy = platform_display?platform_display(EGL_PLATFORM_WAYLAND_EXT,n->display,NULL):eglGetDisplay((EGLNativeDisplayType)n->display);
    if(e->dpy == EGL_NO_DISPLAY || !eglInitialize(e->dpy, NULL, NULL)) goto fail;
    if(!eglBindAPI(EGL_OPENGL_ES_API)) goto fail;
    EGLint cfg_attrs[] = {
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
        EGL_NONE
    };
    EGLConfig cfg; EGLint ncfg = 0;
    if(!eglChooseConfig(e->dpy, cfg_attrs, &cfg, 1, &ncfg) || ncfg < 1) goto fail;
    EGLint ctx_attrs[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
    e->ctx = eglCreateContext(e->dpy, cfg, EGL_NO_CONTEXT, ctx_attrs);
    if(e->ctx == EGL_NO_CONTEXT) goto fail;
    e->win = wl_egl_window_create(n->surface, w, h);
    if(!e->win) goto fail;
    e->surf = eglCreateWindowSurface(e->dpy, cfg, (EGLNativeWindowType)e->win, NULL);
    if(e->surf == EGL_NO_SURFACE) goto fail;
    if(!eglMakeCurrent(e->dpy, e->surf, e->surf, e->ctx)) goto fail;
    eglSwapInterval(e->dpy, 0);

    static const char *vsrc =
        "attribute vec2 p; varying vec2 uv;"
        "void main(){ uv = vec2(p.x*0.5+0.5, 0.5-p.y*0.5); gl_Position = vec4(p,0.0,1.0); }";
    static const char *fsrc =
        "precision mediump float; varying vec2 uv; uniform sampler2D t;"
        "void main(){ gl_FragColor = vec4(texture2D(t, uv).rgb, 1.0); }";
    GLuint vs = compile_shader(GL_VERTEX_SHADER, vsrc);
    GLuint fs = compile_shader(GL_FRAGMENT_SHADER, fsrc);
    if(!vs || !fs) { if(vs) glDeleteShader(vs); if(fs) glDeleteShader(fs); goto fail; }
    e->prog = glCreateProgram();
    glAttachShader(e->prog, vs); glAttachShader(e->prog, fs);
    glBindAttribLocation(e->prog, 0, "p");
    glLinkProgram(e->prog);
    GLint linked=0;glGetProgramiv(e->prog,GL_LINK_STATUS,&linked);
    glDeleteShader(vs); glDeleteShader(fs);
    if(!linked)goto fail;
    glGenTextures(1, &e->tex);
    glBindTexture(GL_TEXTURE_2D, e->tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    e->width = w; e->height = h;
    return e;
fail:
    n->egl_state = e;
    tg_wl_egl_destroy(n);
    return NULL;
}

int tg_wl_egl_present(tg_wl_window *n, tg_canvas *canvas) {
    if(!n || !n->surface || !canvas) return 0;
    int w = tg_canvas_width(canvas), h = tg_canvas_height(canvas);
    if(w <= 0 || h <= 0) return 0;
    wl_egl_state *e = (wl_egl_state *)n->egl_state;
    if(!e) {
        e = create_egl(n, w, h);
        if(!e) return 0;
        n->egl_state = e;
    }
    if(!eglMakeCurrent(e->dpy, e->surf, e->surf, e->ctx)) return 0;
    if(e->width != w || e->height != h) {
        wl_egl_window_resize(e->win, w, h, 0, 0);
        free(e->rgba); e->rgba = NULL;
        e->width = w; e->height = h;
    }
    if(!e->rgba) {
        e->rgba = (unsigned char *)malloc((size_t)w * (size_t)h * 4u);
        if(!e->rgba) return 0;
    }
    const uint32_t *src = tg_canvas_pixels(canvas);
    for(size_t k = 0; k < (size_t)w * (size_t)h; k++) {
        uint32_t p = src[k];
        e->rgba[k * 4 + 0] = (unsigned char)((p >> 16) & 255u);
        e->rgba[k * 4 + 1] = (unsigned char)((p >> 8) & 255u);
        e->rgba[k * 4 + 2] = (unsigned char)(p & 255u);
        e->rgba[k * 4 + 3] = 255u;
    }
    glViewport(0, 0, w, h);
    glUseProgram(e->prog);
    /* The direct renderer leaves VBOs and alpha blending bound. Restore the
       complete upload pipeline before using client-memory fullscreen vertices. */
    glBindBuffer(GL_ARRAY_BUFFER,0);
    glDisableVertexAttribArray(1);glDisableVertexAttribArray(2);
    glDisable(GL_BLEND);glDisable(GL_SCISSOR_TEST);glDisable(GL_DEPTH_TEST);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, e->tex);
    if(e->upload_width!=w||e->upload_height!=h) {
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,NULL);
        if(glGetError()!=GL_NO_ERROR)return 0;
        e->upload_width=w;e->upload_height=h;
    }
    glTexSubImage2D(GL_TEXTURE_2D,0,0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,e->rgba);
    static const GLfloat quad[8] = { -1,-1, 1,-1, -1,1, 1,1 };
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, quad);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    return glGetError()==GL_NO_ERROR&&eglSwapBuffers(e->dpy, e->surf) == EGL_TRUE;
}

int tg_wl_egl_raster(tg_wl_window *n) {
#ifdef TKGPU_WL_DIRECT_GLES2
    if(!n||!n->owner||!n->surface)return -1;
    int w=n->pixel_w,h=n->pixel_h;
    if(w<=0||h<=0||w>16384||h>16384)return 0;
    if(!tg_window_select(n->owner,w,h))return 0;
    wl_egl_state *e=n->egl_state;
    if(!e) { e=create_egl(n,w,h);if(!e)return -1;n->egl_state=e; }
    if(!eglMakeCurrent(e->dpy,e->surf,e->surf,e->ctx))return -1;
    if(e->width!=w||e->height!=h) {
        wl_egl_window_resize(e->win,w,h,0,0);free(e->rgba);e->rgba=NULL;e->width=w;e->height=h;
    }
    if(!e->renderer) { e->renderer=tg_gles2_create();if(!e->renderer)return -1; }
    if(tg_gles2_draw(e->renderer,tg_interp_ui(n->owner->interp),w,h)!=TG_OK)return 0;
    if(!eglSwapBuffers(e->dpy,e->surf))return -1;
    uint64_t hits,uploads,bytes;tg_gles2_counters(e->renderer,&hits,&uploads,&bytes);
    n->owner->gpu_texture_hits+=hits-e->last_hits;n->owner->gpu_texture_uploads+=uploads-e->last_uploads;n->owner->gpu_upload_bytes+=bytes-e->last_bytes;
    e->last_hits=hits;e->last_uploads=uploads;e->last_bytes=bytes;
    size_t instances;unsigned layers;tg_gles2_frame_counts(e->renderer,&instances,&layers);
    n->owner->gpu_instances+=instances;n->owner->gpu_layer_passes+=layers;
    n->owner->gpu_present_active=n->owner->gpu_raster_active=1;n->owner->gpu_frames++;
    n->owner->dirty=0;return 1;
#else
    (void)n;return -1;
#endif
}

void tg_wl_egl_destroy(tg_wl_window *n) {
    if(!n || !n->egl_state) return;
    wl_egl_state *e = (wl_egl_state *)n->egl_state;
#ifdef TKGPU_WL_DIRECT_GLES2
    if(e->renderer) {
        if(eglMakeCurrent(e->dpy,e->surf,e->surf,e->ctx))tg_gles2_destroy(e->renderer);
        else tg_gles2_abandon(e->renderer);
    }
#endif
    if(e->dpy != EGL_NO_DISPLAY) {
        if(eglMakeCurrent(e->dpy,e->surf,e->surf,e->ctx)) {
            if(e->tex)glDeleteTextures(1,&e->tex);
            if(e->prog)glDeleteProgram(e->prog);
        }
        eglMakeCurrent(e->dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if(e->surf != EGL_NO_SURFACE) eglDestroySurface(e->dpy, e->surf);
        if(e->ctx != EGL_NO_CONTEXT) eglDestroyContext(e->dpy, e->ctx);
        eglTerminate(e->dpy);
    }
    if(e->win) wl_egl_window_destroy(e->win);
    free(e->rgba);
    free(e);
    n->egl_state = NULL;
}
#else
int tg_wl_egl_present(tg_wl_window *n, tg_canvas *canvas) { (void)n; (void)canvas; return 0; }
int tg_wl_egl_raster(tg_wl_window *n) { (void)n;return -1; }
void tg_wl_egl_destroy(tg_wl_window *n) { (void)n; }
#endif
