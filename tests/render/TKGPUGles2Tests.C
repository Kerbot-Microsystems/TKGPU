#include "../../src/render/gpu/TKGPUGles2.H"
#include "TKGPUText.H"
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do {if(!(x)){fprintf(stderr,"FAIL %d: %s EGL=%x GL=%x\n",__LINE__,#x,eglGetError(),glGetError());return 1;}}while(0)
static int compare(tg_gles2 *gpu,tg_interp *i,int w,int h,int tolerance) {
    tg_ui *ui=tg_interp_ui(i);
    CHECK(tg_ui_arrange(ui,w,h)==TG_OK);
    tg_canvas *cpu=tg_canvas_create(w,h);CHECK(cpu);
    CHECK(tg_ui_paint(ui,cpu)==TG_OK);
    CHECK(tg_gles2_draw(gpu,ui,w,h)==TG_OK);
    unsigned char *pixels=malloc((size_t)w*h*4);CHECK(pixels);
    glPixelStorei(GL_PACK_ALIGNMENT,1);glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,pixels);CHECK(glGetError()==GL_NO_ERROR);
    const uint32_t *expected=tg_canvas_pixels(cpu);unsigned worst=0;size_t errors=0;
    for(int y=0;y<h;y++)for(int x=0;x<w;x++)for(int channel=0;channel<3;channel++) {
        int a=(expected[y*w+x]>>(16-channel*8))&255;
        int b=pixels[((size_t)(h-1-y)*w+x)*4+channel];
        unsigned diff=(unsigned)abs(a-b);if(diff>worst)worst=diff;if(diff>(unsigned)tolerance)errors++;
    }
    free(pixels);tg_canvas_destroy(cpu);
    if(errors)fprintf(stderr,"Pixel comparison: %zu errors worst=%u\n",errors,worst);
    CHECK(!errors);return 0;
}
int main(void) {
    EGLDisplay d=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if(d==EGL_NO_DISPLAY||!eglInitialize(d,NULL,NULL)){fprintf(stderr,"EGL unavailable\n");return 77;}
    CHECK(eglBindAPI(EGL_OPENGL_ES_API));
    EGLint attrs[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,
        EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
    EGLConfig cfg;EGLint count;CHECK(eglChooseConfig(d,attrs,&cfg,1,&count)&&count==1);
    EGLint context[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE},surface[]={EGL_WIDTH,128,EGL_HEIGHT,128,EGL_NONE};
    EGLContext ctx=eglCreateContext(d,cfg,EGL_NO_CONTEXT,context);CHECK(ctx!=EGL_NO_CONTEXT);
    EGLSurface target=eglCreatePbufferSurface(d,cfg,surface);CHECK(target!=EGL_NO_SURFACE);
    CHECK(eglMakeCurrent(d,target,target,ctx));printf("GLES renderer: %s\n",glGetString(GL_RENDERER));
    tg_gles2 *gpu=tg_gles2_create();CHECK(gpu);
    tg_interp *i=tg_create();CHECK(i);
    CHECK(tg_eval(i,"canvas .c -bg #102030; place .c -x 3 -y 2 -width 110 -height 100; .c create rectangle -4 0 60 30 -fill red -outline {}; .c create line 0 0 99 99 -fill white; .c create oval 18 13 47 30 -fill blue -outline {}; .c create polygon 15 50 40 55 25 90 -fill #ffff00")==TG_OK);
    CHECK(compare(gpu,i,128,128,1)==0);
    CHECK(tg_eval(i,"image create photo pic -width 4 -height 4; pic put red -to 0 0 4 4; .c create image 2 3 -image pic -anchor nw; .c create text 20 60 -anchor nw -text {Aa Hello} -font {{Noto Sans} -18} -fill white")==TG_OK);
    CHECK(compare(gpu,i,128,128,1)==0);
    uint64_t hits,uploads,bytes;tg_gles2_counters(gpu,&hits,&uploads,&bytes);CHECK(uploads>0);
    uint64_t before_uploads=uploads;
    CHECK(compare(gpu,i,128,128,1)==0);
    tg_gles2_counters(gpu,&hits,&uploads,&bytes);CHECK(hits>0&&uploads==before_uploads);
    CHECK(tg_eval(i,"pic put blue -to 0 0 4 4")==TG_OK);
    CHECK(compare(gpu,i,128,128,1)==0);
    tg_gles2_counters(gpu,&hits,&uploads,&bytes);CHECK(uploads>before_uploads);
    /* Translucent nested groups and scratch textures reused at different sizes. */
    CHECK(tg_eval(i,"frame .g -bg red -groupopacity .5; place .g -x 20 -y 20 -width 45 -height 45; frame .g.h -bg green -groupopacity .6; place .g.h -width 20 -height 25; frame .j -bg blue -groupopacity .4; place .j -x 70 -y 30 -width 30 -height 15")==TG_OK);
    CHECK(compare(gpu,i,128,128,2)==0);
    CHECK(tg_eval(i,"frame .card -bg #2563eb -radius 8 -shadow 5 -gradient {#0ea5e9 vertical}; place .card -x 40 -y 70 -width 50 -height 40")==TG_OK);
    CHECK(compare(gpu,i,128,128,2)==0);
    CHECK(compare(gpu,i,100,100,2)==0);
    /* A frame exceeding the pinned texture budget must be declined BEFORE clear/draw. */
    CHECK(tg_eval(i,"destroy .c .g .j .card; canvas .many; place .many -width 100 -height 100")==TG_OK);
    for(int k=0;k<260;k++) {
        char script[256];snprintf(script,sizeof script,"image create photo p%d -width 1 -height 1; p%d put #%06x -to 0 0; .many create image %d %d -anchor nw -image p%d",k,k,k,k%100,k/100,k);
        CHECK(tg_eval(i,script)==TG_OK);
    }
    CHECK(tg_ui_arrange(tg_interp_ui(i),100,100)==TG_OK);
    glClearColor(1,0,1,1);glClear(GL_COLOR_BUFFER_BIT);
    CHECK(tg_gles2_draw(gpu,tg_interp_ui(i),100,100)==TG_ERROR);
    unsigned char check[4];glReadPixels(10,10,1,1,GL_RGBA,GL_UNSIGNED_BYTE,check);CHECK(check[0]==255&&check[1]==0&&check[2]==255);
    tg_destroy(i);tg_gles2_destroy(gpu);eglMakeCurrent(d,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroySurface(d,target);eglDestroyContext(d,ctx);eglTerminate(d);
    puts("GLES2 pixels, ordered alpha, gradients/shadows, resize, glyph/image cache and atomic decline passed");return 0;
}
