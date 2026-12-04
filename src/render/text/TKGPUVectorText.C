/* Standalone outline fallback. Only the pinned embedded font is parsed.
   No API accepts arbitrary font bytes: stb_truetype is not a font sandbox. */
#include "TKGPUVectorText.H"
#include "TKGPURaster.H"
#include "TKGPUUtf8.H"
#include "../../core/TKGPUList.H"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#ifdef TKGPU_VECTOR_TEXT
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "../../../third_party/stb/stb_truetype.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
#include "TKGPUEmbeddedFont.H"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static CRITICAL_SECTION mutex;
static volatile LONG mutex_state;
static void lock(void) {
    if(InterlockedCompareExchange(&mutex_state,1,0)==0) {
        InitializeCriticalSection(&mutex); InterlockedExchange(&mutex_state,2);
    } else while(InterlockedCompareExchange(&mutex_state,2,2)!=2) Sleep(0);
    EnterCriticalSection(&mutex);
}
#define UNLOCK() LeaveCriticalSection(&mutex)
#else
#include <pthread.h>
static pthread_mutex_t mutex=PTHREAD_MUTEX_INITIALIZER;
static void lock(void) { pthread_mutex_lock(&mutex); }
#define UNLOCK() pthread_mutex_unlock(&mutex)
#endif
/* Bounded, shared cache. Keys include glyph, physical pixel size and color.
   Text measurement/hit testing never allocates glyph bitmaps. */
enum { CACHE_COUNT=256, CACHE_BYTES=8*1024*1024, TEXT_LIMIT=4096, GLYPHS=2048 };
typedef struct { int glyph,size,w,h,dx,dy; uint32_t rgb; uint64_t age; unsigned char *rgba; } entry;
static entry cache[CACHE_COUNT];
static size_t cache_bytes;
static unsigned char pins[CACHE_COUNT];
static uint64_t clock_tick;
static stbtt_fontinfo face;
static int face_ready;
int tg_vector_text_available(void) { return 1; }
int tg_vector_text_requested(void) {
#ifdef _WIN32
    char value[32]; DWORD n=GetEnvironmentVariableA("TKGPU_TEXT_BACKEND",value,sizeof value);
    return n==6&&!strcmp(value,"vector");
#else
    const char *value=getenv("TKGPU_TEXT_BACKEND"); return value&&!strcmp(value,"vector");
#endif
}
static int pixels(const char *spec,int scale,unsigned dpi) {
    double size=12.0*dpi/96.0;
    if(spec&&*spec) {
        const char *p=spec; char family[256],number[64];
        if(tg_list_next(&p,family,sizeof family)<=0)return 0;
        int item=tg_list_next(&p,number,sizeof number);
        if(item<0)return 0;
        if(item>0) {
            char *end; double value=strtod(number,&end);
            if(!*number||*end||!isfinite(value)||value==0||fabs(value)>256) return 0;
            size=value<0?-value:value*dpi/72.0;
        }
    }
    size*=scale;
    return isfinite(size)&&size>=1&&size<=512?(int)floor(size+.5):0;
}
static int supported(uint32_t cp) {
    /* This first embedded face covers simple LTR Latin/Greek/Cyrillic.
       Joining, bidi, combining and complex-script layout stays on the shaper.
       Do not silently claim OpenType shaping or substitute missing glyphs. */
    return cp>=32&&cp!=127&&!(cp>=0x300&&cp<=0x36f)&&
        !(cp>=0x590&&cp<=0x1cff)&&!(cp>=0x200b&&cp<=0x206f)&&
        !(cp>=0x2e80&&cp<=0xdfff)&&!(cp>=0xfe00&&cp<=0xfeff);
}
static entry *glyph_bitmap(int glyph,int size,uint32_t rgb,float factor) {
    unsigned slot=0;
    for(unsigned k=0;k<CACHE_COUNT;k++) {
        entry *e=&cache[k];
        if(e->rgba&&e->glyph==glyph&&e->size==size&&e->rgb==rgb) { e->age=++clock_tick; pins[k]=1;return e; }
        if(!pins[k]&&(!e->rgba||pins[slot]||(cache[slot].rgba&&e->age<cache[slot].age))) slot=k;
    }
    if(pins[slot])return NULL;
    int x0,y0,x1,y1;
    stbtt_GetGlyphBitmapBox(&face,glyph,factor,factor,&x0,&y0,&x1,&y1);
    int w=x1-x0,h=y1-y0;
    if(w<=0||h<=0||w>1024||h>1024) return NULL;
    size_t bytes=(size_t)w*h*4;
    if(bytes>CACHE_BYTES) return NULL;
    while(cache_bytes>CACHE_BYTES-bytes) {
        unsigned victim=CACHE_COUNT;
        for(unsigned k=0;k<CACHE_COUNT;k++) if(cache[k].rgba&&!pins[k]&&(victim==CACHE_COUNT||cache[k].age<cache[victim].age)) victim=k;
        if(victim==CACHE_COUNT)return NULL;
        cache_bytes-=(size_t)cache[victim].w*cache[victim].h*4;
        free(cache[victim].rgba); memset(&cache[victim],0,sizeof cache[victim]);
    }
    unsigned char *mask=malloc((size_t)w*h),*rgba=malloc(bytes);
    if(!mask||!rgba) { free(mask); free(rgba); return NULL; }
    stbtt_MakeGlyphBitmap(&face,mask,w,h,w,factor,factor,glyph);
    for(size_t k=0;k<(size_t)w*h;k++) {
        rgba[4*k]=(unsigned char)(rgb>>16); rgba[4*k+1]=(unsigned char)(rgb>>8);
        rgba[4*k+2]=(unsigned char)rgb; rgba[4*k+3]=mask[k];
    }
    free(mask);
    entry *e=&cache[slot];
    if(e->rgba) { cache_bytes-=(size_t)e->w*e->h*4; free(e->rgba); }
    *e=(entry){glyph,size,w,h,x0,y0,rgb,++clock_tick,rgba}; cache_bytes+=bytes;pins[slot]=1;
    return e;
}
int tg_vector_text(const char *text,int scale,unsigned dpi,int *width,int *height,tg_canvas *canvas,tg_rect clip,
                   int x,int y,uint32_t rgb,size_t *byte,int *pixel,int hit,size_t selection_end,
                   const char *spec,tg_visual_cursor *visual) {
    if(!text||!width||!height||scale<1||scale>16||hit<0||hit>3||x< -65536||x>65536||y< -65536||y>65536) return TG_ERROR;
    size_t length=strlen(text); if(length>=TEXT_LIMIT) return TG_ERROR;
    int size=pixels(spec,scale,dpi); if(!size) return TG_ERROR;
    int ids[GLYPHS]; size_t offsets[GLYPHS+1],count=0,pos=0; float positions[GLYPHS+1];
    lock();
    if(!face_ready) face_ready=stbtt_InitFont(&face,tg_embedded_font,0)?1:-1;
    int rc=TG_ERROR;
    if(face_ready!=1) goto done;
    while(pos<length) {
        uint32_t cp; size_t used;
        if(count>=GLYPHS||tg_utf8_decode((const unsigned char *)text+pos,length-pos,&cp,&used)!=TG_OK||!supported(cp)) goto done;
        int id=stbtt_FindGlyphIndex(&face,(int)cp); if(!id) goto done;
        offsets[count]=pos; ids[count++]=id; pos+=used;
    }
    offsets[count]=length;
    float factor=stbtt_ScaleForMappingEmToPixels(&face,(float)size),pen=0;
    int ascent,descent,gap; stbtt_GetFontVMetrics(&face,&ascent,&descent,&gap);
    *height=(int)ceilf((ascent-descent+gap)*factor);
    for(size_t k=0;k<count;k++) {
        int advance,bearing; positions[k]=pen;
        stbtt_GetGlyphHMetrics(&face,ids[k],&advance,&bearing); pen+=advance*factor;
        if(k+1<count) pen+=stbtt_GetGlyphKernAdvance(&face,ids[k],ids[k+1])*factor;
    }
    positions[count]=pen;
    if(!isfinite(pen)||pen<0||pen>65536) goto done;
    *width=(int)ceilf(pen);
    if(byte) {
        if(!pixel&&!(canvas&&selection_end)) goto done;
        size_t index=0;
        if(hit==1) {
            float at=*pixel;
            while(index<count&&at>=(positions[index]+positions[index+1])*.5f) index++;
            *byte=offsets[index];
        } else {
            while(index<=count&&offsets[index]!=*byte) index++;
            if(index>count) goto done;
            if(hit==2&&index) index--;
            if(hit==3&&index<count) index++;
            *byte=offsets[index];
            if(pixel) *pixel=(int)floorf(positions[index]+.5f);
        }
        if(canvas&&selection_end) {
            size_t end=index;
            while(end<=count&&offsets[end]!=selection_end) end++;
            if(end>count||end<index) goto done;
            tg_raster_fill(canvas,clip,(tg_rect){x+(int)floorf(positions[index]),y,
                (int)ceilf(positions[end])-(int)floorf(positions[index]),*height},rgb);
        }
        if(visual) { visual->offset=*byte; visual->index=*byte; visual->trailing=0; visual->weak=0; visual->valid=1; }
        rc=TG_OK; goto done;
    }
    if(canvas) {
        entry *ready[GLYPHS];memset(pins,0,sizeof pins);
        for(size_t k=0;k<count;k++) {
            ready[k]=glyph_bitmap(ids[k],size,rgb,factor);
            if(!ready[k]&&!stbtt_IsGlyphEmpty(&face,ids[k]))goto done;
        }
        int baseline=(int)ceilf(ascent*factor);
        for(size_t k=0;k<count;k++) {
            entry *e=ready[k];
            if(!e) {
                if(stbtt_IsGlyphEmpty(&face,ids[k])) continue;
                goto done;
            }
            if(tg_raster_blit_rgba(canvas,clip,x+(int)floorf(positions[k]+.5f)+e->dx,y+baseline+e->dy,
                e->w,e->h,e->rgba,(size_t)e->w*4,(size_t)e->w*e->h*4)!=TG_OK) goto done;
        }
    }
    rc=TG_OK;
done:
    UNLOCK(); return rc;
}
#else
int tg_vector_text_available(void) { return 0; }
int tg_vector_text_requested(void) { return 0; }
int tg_vector_text(const char *text,int scale,unsigned dpi,int *w,int *h,tg_canvas *c,tg_rect clip,
                  int x,int y,uint32_t rgb,size_t *byte,int *pixel,int hit,size_t end,const char *font,tg_visual_cursor *v) {
    (void)text;(void)scale;(void)dpi;(void)w;(void)h;(void)c;(void)clip;(void)x;(void)y;(void)rgb;
    (void)byte;(void)pixel;(void)hit;(void)end;(void)font;(void)v;return TG_ERROR;
}
#endif
