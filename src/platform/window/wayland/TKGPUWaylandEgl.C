#include "TKGPUWaylandEgl.H"
#include <stdlib.h>
#include <string.h>

#ifdef TKGPU_WL_HAVE_EGL
#include <wayland-egl.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>

typedef struct {
    struct wl_egl_window *win;
    EGLDisplay dpy;
    EGLContext ctx;
    EGLSurface surf;
    GLuint prog, tex;
    int width, height;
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
    e->dpy = eglGetDisplay((EGLNativeDisplayType)n->display);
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
    glDeleteShader(vs); glDeleteShader(fs);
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
    glBindTexture(GL_TEXTURE_2D, e->tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, e->rgba);
    static const GLfloat quad[8] = { -1,-1, 1,-1, -1,1, 1,1 };
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, quad);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    return eglSwapBuffers(e->dpy, e->surf) == EGL_TRUE;
}

void tg_wl_egl_destroy(tg_wl_window *n) {
    if(!n || !n->egl_state) return;
    wl_egl_state *e = (wl_egl_state *)n->egl_state;
    if(e->dpy != EGL_NO_DISPLAY) {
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
void tg_wl_egl_destroy(tg_wl_window *n) { (void)n; }
#endif
