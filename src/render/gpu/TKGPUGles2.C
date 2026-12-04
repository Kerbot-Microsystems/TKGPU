#include "TKGPUGles2.H"
#include <GLES2/gl2.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
/* Ordered draws reuse the same scene recorder as D3D11. No full CPU image
   exists on this path. All retained allocations and intermediate layers are bounded. */
enum { CACHE=256, DRAWS=262144, DEPTH=8, BUDGET=64*1024*1024 };
typedef struct { GLfloat x,y,u,v; unsigned char color[4]; } vertex;
typedef struct { size_t first,count; GLuint texture; tg_rect rect; int layer,depth; } draw;
typedef struct { GLuint texture; uint32_t id; uint64_t revision,hash,age; size_t offset,bytes; int w,h; unsigned char *pixels; } texture;
typedef struct { GLuint texture; int w,h; } layer;
struct tg_gles2 {
    GLuint program,vbo,white; GLint sampler;
    vertex *vertices; size_t n,capacity; draw *draws; size_t count,draw_capacity;
    texture cache[CACHE]; layer layers[DEPTH]; unsigned nesting;
    int w,h; uint64_t tick,hits,uploads,bytes; size_t cache_bytes,layer_bytes;
};
static GLuint shader(GLenum type,const char *source) {
    GLuint id=glCreateShader(type); if(!id) return 0;
    glShaderSource(id,1,&source,NULL); glCompileShader(id);
    GLint ok;glGetShaderiv(id,GL_COMPILE_STATUS,&ok);
    if(!ok) { glDeleteShader(id);return 0; } return id;
}
static void evict(tg_gles2 *p,unsigned k) {
    texture *e=&p->cache[k]; if(e->texture) glDeleteTextures(1,&e->texture);
    p->cache_bytes-=e->bytes;free(e->pixels);memset(e,0,sizeof *e);
}
static int referenced(tg_gles2 *,GLuint);
static unsigned oldest(tg_gles2 *p) {
    unsigned at=CACHE;
    for(unsigned k=0;k<CACHE;k++) if(p->cache[k].texture&&!referenced(p,p->cache[k].texture)&&(at==CACHE||p->cache[k].age<p->cache[at].age)) at=k;
    return at;
}
static GLuint tex_new(int w,int h,const unsigned char *pixels) {
    GLuint id;glGenTextures(1,&id); if(!id)return 0;
    glBindTexture(GL_TEXTURE_2D,id);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    if(glGetError()!=GL_NO_ERROR){glDeleteTextures(1,&id);return 0;}return id;
}
tg_gles2 *tg_gles2_create(void) {
    tg_gles2 *p=calloc(1,sizeof *p);if(!p)return NULL;
    GLuint vs=shader(GL_VERTEX_SHADER,"attribute vec2 p; attribute vec2 uv; attribute vec4 color; varying vec2 t; varying vec4 c; void main(){gl_Position=vec4(p,0.,1.);t=uv;c=color;}");
    GLuint fs=shader(GL_FRAGMENT_SHADER,"precision mediump float; uniform sampler2D image; varying vec2 t; varying vec4 c; void main(){gl_FragColor=texture2D(image,t)*c;}");
    if(!vs||!fs){if(vs)glDeleteShader(vs);if(fs)glDeleteShader(fs);free(p);return NULL;}
    p->program=glCreateProgram();glAttachShader(p->program,vs);glAttachShader(p->program,fs);
    glBindAttribLocation(p->program,0,"p");glBindAttribLocation(p->program,1,"uv");glBindAttribLocation(p->program,2,"color");glLinkProgram(p->program);
    glDeleteShader(vs);glDeleteShader(fs);
    GLint ok;glGetProgramiv(p->program,GL_LINK_STATUS,&ok);if(!ok)goto fail;
    p->sampler=glGetUniformLocation(p->program,"image");
    const unsigned char white[]={255,255,255,255};p->white=tex_new(1,1,white);if(!p->white)goto fail;
    glGenBuffers(1,&p->vbo);if(!p->vbo)goto fail;return p;
fail:tg_gles2_destroy(p);return NULL;
}
void tg_gles2_destroy(tg_gles2 *p) {
    if(!p)return;
    for(unsigned k=0;k<CACHE;k++)evict(p,k);
    for(unsigned k=0;k<DEPTH;k++)if(p->layers[k].texture)glDeleteTextures(1,&p->layers[k].texture);
    if(p->white)glDeleteTextures(1,&p->white);
    if(p->vbo)glDeleteBuffers(1,&p->vbo);
    if(p->program)glDeleteProgram(p->program);
    tg_gles2_abandon(p);
}
static int reserve(tg_gles2 *p) {
    if(p->n/6>=DRAWS||p->count>=DRAWS)return TG_ERROR;
    if(p->n+6>p->capacity) {
        size_t cap=p->capacity?p->capacity*2:24576;if(cap>(size_t)DRAWS*6)cap=(size_t)DRAWS*6;
        vertex *next=realloc(p->vertices,cap*sizeof *next);if(!next)return TG_ERROR;p->vertices=next;p->capacity=cap;
    }
    if(p->count==p->draw_capacity) {
        size_t cap=p->draw_capacity?p->draw_capacity*2:1024;if(cap>DRAWS)cap=DRAWS;
        draw *next=realloc(p->draws,cap*sizeof *next);if(!next)return TG_ERROR;p->draws=next;p->draw_capacity=cap;
    }
    return TG_OK;
}
static int quad(tg_gles2 *p,tg_rect r,uint32_t rgb,unsigned alpha,GLuint texture_id,int flip) {
    if(reserve(p)!=TG_OK)return TG_ERROR;
    GLfloat l=2.f*r.x/p->w-1.f,rr=2.f*(r.x+r.w)/p->w-1.f,t=1.f-2.f*r.y/p->h,b=1.f-2.f*(r.y+r.h)/p->h;
    GLfloat top=flip?1.f:0.f,bot=flip?0.f:1.f;
    unsigned char cr=(unsigned char)(rgb>>16),cg=(unsigned char)(rgb>>8),cb=(unsigned char)rgb,ca=(unsigned char)alpha;
    vertex v[6]={{l,t,0,top,{cr,cg,cb,ca}},{rr,t,1,top,{cr,cg,cb,ca}},{l,b,0,bot,{cr,cg,cb,ca}},
      {l,b,0,bot,{cr,cg,cb,ca}},{rr,t,1,top,{cr,cg,cb,ca}},{rr,b,1,bot,{cr,cg,cb,ca}}};
    memcpy(p->vertices+p->n,v,sizeof v);
    if(p->count&&p->draws[p->count-1].layer==0&&p->draws[p->count-1].texture==texture_id)
        p->draws[p->count-1].count+=6;
    else p->draws[p->count++]=(draw){p->n,6,texture_id,r,0,0};
    p->n+=6;return TG_OK;
}
static int rectangle(void *ctx,tg_rect r,uint32_t rgb,unsigned alpha) {
    tg_gles2 *p=ctx;return quad(p,r,rgb,alpha,p->white,0);
}
static uint64_t hash_bytes(const unsigned char *data,size_t n) {
    uint64_t h=14695981039346656037ULL;for(size_t k=0;k<n;k++){h^=data[k];h*=1099511628211ULL;}return h;
}
static int image(void *ctx,tg_rect r,const unsigned char *src,size_t stride,size_t length,
                 uint32_t id,uint64_t revision,size_t offset) {
    tg_gles2 *p=ctx;
    if(!src||r.w<=0||r.h<=0||r.w>16384||r.h>16384||stride<(size_t)r.w*4||
       (size_t)(r.h-1)>SIZE_MAX/stride||(size_t)(r.h-1)*stride>length||
       (size_t)r.w*4>length-(size_t)(r.h-1)*stride)return TG_ERROR;
    size_t bytes=(size_t)r.w*r.h*4;if(bytes>BUDGET)return TG_ERROR;
    unsigned char *packed=malloc(bytes);if(!packed)return TG_ERROR;
    for(int y=0;y<r.h;y++)memcpy(packed+(size_t)y*r.w*4,src+(size_t)y*stride,(size_t)r.w*4);
    uint64_t hash=hash_bytes(packed,bytes);
    GLuint tex=0;
    for(unsigned k=0;k<CACHE;k++) {
        texture *e=&p->cache[k];
        /* Exact content comparison also protects anonymous cached glyphs from
           hash collisions and callers reusing stale revision metadata. */
        if(e->texture&&e->id==id&&e->revision==revision&&e->offset==offset&&e->w==r.w&&e->h==r.h&&
           e->hash==hash&&e->bytes==bytes&&!memcmp(e->pixels,packed,bytes)) {
            tex=e->texture;e->age=++p->tick;p->hits++;break;
        }
    }
    if(!tex) {
        while(p->cache_bytes>BUDGET-bytes) {
            unsigned k=oldest(p);if(k==CACHE){free(packed);return TG_ERROR;}evict(p,k);
        }
        unsigned slot=0;while(slot<CACHE&&p->cache[slot].texture)slot++;
        if(slot==CACHE)slot=oldest(p);
        if(slot==CACHE){free(packed);return TG_ERROR;}
        evict(p,slot);
        tex=tex_new(r.w,r.h,packed);if(!tex){free(packed);return TG_ERROR;}
        p->cache[slot]=(texture){tex,id,revision,hash,++p->tick,offset,bytes,r.w,r.h,packed};
        p->cache_bytes+=bytes;p->uploads++;p->bytes+=bytes;packed=NULL;
    }
    free(packed);
    /* A texture referenced earlier in this frame cannot be evicted before
       execution: cached handles are pinned by making a frame > cache fail. */
    return quad(p,r,0xffffff,255,tex,0);
}
static int opacity(void *ctx,tg_rect r,unsigned alpha,int begin) {
    tg_gles2 *p=ctx;
    if(reserve(p)!=TG_OK||!alpha||alpha>=255||r.w<=0||r.h<=0)return TG_ERROR;
    if(begin) {
        if(p->nesting==DEPTH)return TG_ERROR;
        p->draws[p->count++]=(draw){p->n,0,0,r,1,(int)p->nesting++};
    } else {
        if(!p->nesting)return TG_ERROR;
        int depth=(int)--p->nesting;
        /* Texture is resolved at execution, after the corresponding save. */
        size_t index=p->count;
        if(quad(p,r,0xffffff,255-alpha,0,1)!=TG_OK)return TG_ERROR;
        if(p->count==index)return TG_ERROR;
        p->draws[p->count-1].layer=2;p->draws[p->count-1].depth=depth;
    }
    return TG_OK;
}
static int referenced(tg_gles2 *p,GLuint texture_id) {
    for(size_t k=0;k<p->count;k++)if(p->draws[k].texture==texture_id)return 1;
    return 0;
}
int tg_gles2_draw(tg_gles2 *p,const tg_ui *ui,int w,int h) {
    if(!p||!ui||w<=0||h<=0||w>16384||h>16384)return TG_ERROR;
    for(unsigned k=0;;k++) { if(glGetError()==GL_NO_ERROR)break; if(k==15)return TG_ERROR; }
    p->w=w;p->h=h;p->n=p->count=p->nesting=0;
    if(tg_ui_record_composite(ui,w,h,rectangle,image,opacity,p)!=TG_OK||p->nesting)return TG_ERROR;
    /* Preallocate all opacity targets before touching the destination. */
    for(size_t k=0;k<p->count;k++)if(p->draws[k].layer==1) {
        draw *d=&p->draws[k];layer *s=&p->layers[d->depth];
        if(s->w<d->rect.w||s->h<d->rect.h) {
            int nw=s->w>d->rect.w?s->w:d->rect.w,nh=s->h>d->rect.h?s->h:d->rect.h;
            size_t bytes=(size_t)nw*nh*4,old=(size_t)s->w*s->h*4;
            if(bytes>BUDGET||p->layer_bytes-old>BUDGET-bytes)return TG_ERROR;
            GLuint next=tex_new(nw,nh,NULL);if(!next)return TG_ERROR;
            if(s->texture)glDeleteTextures(1,&s->texture);
            *s=(layer){next,nw,nh};p->layer_bytes=p->layer_bytes-old+bytes;
        }
    }
    for(size_t k=0;k<p->count;k++)if(p->draws[k].layer==2) {
        draw *d=&p->draws[k];layer *s=&p->layers[d->depth];
        for(size_t j=d->first;j<d->first+d->count;j++) {
            p->vertices[j].u*=(float)d->rect.w/s->w;
            p->vertices[j].v*=(float)d->rect.h/s->h;
        }
    }
    glViewport(0,0,w,h);glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glDisable(GL_SCISSOR_TEST);glDisable(GL_DITHER);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glEnable(GL_BLEND);glBlendEquation(GL_FUNC_ADD);
    glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(p->program);glUniform1i(p->sampler,0);glActiveTexture(GL_TEXTURE0);
    glBindBuffer(GL_ARRAY_BUFFER,p->vbo);glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)(p->n*sizeof(vertex)),p->vertices,GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);glEnableVertexAttribArray(1);glEnableVertexAttribArray(2);
    glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,sizeof(vertex),(const void *)offsetof(vertex,x));
    glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(vertex),(const void *)offsetof(vertex,u));
    glVertexAttribPointer(2,4,GL_UNSIGNED_BYTE,GL_TRUE,sizeof(vertex),(const void *)offsetof(vertex,color));
    glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
    for(size_t k=0;k<p->count;k++) {
        draw *d=&p->draws[k];
        if(d->layer==1) {
            glBindTexture(GL_TEXTURE_2D,p->layers[d->depth].texture);
            glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,d->rect.x,h-d->rect.y-d->rect.h,d->rect.w,d->rect.h);
        } else {
            glBindTexture(GL_TEXTURE_2D,d->layer==2?p->layers[d->depth].texture:d->texture);
            glDrawArrays(GL_TRIANGLES,(GLint)d->first,(GLsizei)d->count);
        }
    }
    p->bytes+=p->n*sizeof(vertex);
    return glGetError()==GL_NO_ERROR?TG_OK:TG_ERROR;
}
void tg_gles2_counters(const tg_gles2 *p,uint64_t *hits,uint64_t *uploads,uint64_t *bytes) {
    if(hits)*hits=p?p->hits:0;
    if(uploads)*uploads=p?p->uploads:0;
    if(bytes)*bytes=p?p->bytes:0;
}

void tg_gles2_frame_counts(const tg_gles2 *p,size_t *instances,unsigned *layers) {
    if(instances)*instances=p?p->n/6:0;
    if(layers) { *layers=0;if(p)for(size_t k=0;k<p->count;k++)if(p->draws[k].layer==2)(*layers)++; }
}

void tg_gles2_abandon(tg_gles2 *p) {
    if(!p)return;
    for(unsigned k=0;k<CACHE;k++)free(p->cache[k].pixels);
    free(p->vertices);free(p->draws);free(p);
}
