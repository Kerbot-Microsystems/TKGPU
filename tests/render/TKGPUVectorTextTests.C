#include "TKGPUText.H"
#include "../../src/render/text/TKGPUVectorText.H"
#include "../../src/platform/display/TKGPUDisplayScale.H"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do {if(!(x)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);return 1;}}while(0)
int main(void) {
    CHECK(tg_vector_text_available()); CHECK(tg_text_native_enabled()); CHECK(!strcmp(tg_text_native_backend(),"vector"));
    tg_canvas *c=tg_canvas_create(512,128);CHECK(c);
    int w,h,wide,narrow,dpi2;
    CHECK(tg_text_native_measure("iii",1,&narrow,&h)==TG_OK&&h>7);
    CHECK(tg_text_native_measure("WWW",1,&wide,&h)==TG_OK&&wide>narrow*2);
    CHECK(tg_text_native_draw(c,(tg_rect){0,0,512,128},2,2,"Aa \xd0\x87\xd1\x97 \xd0\xa9\xd1\x96\xd1\x82\xd0\xba\xd0\xb8",2,0xffffff)==TG_OK);
    const uint32_t *pixels=tg_canvas_pixels(c);size_t gray=0,lit=0;
    for(size_t k=0;k<512u*128;k++){if(pixels[k])lit++;if(pixels[k]&&pixels[k]!=0xffffff)gray++;}
    CHECK(lit>100&&gray>20);
    uint32_t lower[512*128];tg_canvas_clear(c,0);
    CHECK(tg_text_native_draw(c,(tg_rect){0,0,512,128},0,0,"a",2,0xffffff)==TG_OK);
    memcpy(lower,pixels,sizeof lower);tg_canvas_clear(c,0);
    CHECK(tg_text_native_draw(c,(tg_rect){0,0,512,128},0,0,"A",2,0xffffff)==TG_OK);
    CHECK(memcmp(lower,pixels,sizeof lower)!=0);
    CHECK(tg_text_font_measure("Settings","{Noto Sans} -24",&w,&h)==TG_OK&&h>=24);
    tg_text_set_active_dpi(192);
    CHECK(tg_text_native_measure("WWW",1,&dpi2,&h)==TG_OK&&dpi2>wide*1.8);
    int absolute1,absolute2,absolute_h;
    CHECK(tg_text_font_measure("Absolute","{Noto Sans} -24",&absolute1,&absolute_h)==TG_OK);
    tg_text_set_active_dpi(96);
    CHECK(tg_text_font_measure("Absolute","{Noto Sans} -24",&absolute2,&absolute_h)==TG_OK&&absolute1==absolute2);
    CHECK(tg_text_font_measure("Named default","TkDefaultFont",&w,&h)==TG_OK);
    CHECK(tg_vector_text("A",16,768,&w,&h,NULL,(tg_rect){0},0,0,0,NULL,NULL,0,0,"TkDefaultFont",NULL)==TG_ERROR);
    int caret;size_t byte;
    CHECK(tg_text_native_caret("A\xd1\x96" "B",2,3,&caret)==TG_OK&&caret>0);
    CHECK(tg_text_native_hit("A\xd1\x96" "B",2,caret,&byte)==TG_OK&&byte==3);
    CHECK(tg_text_native_caret("A\xd1\x96" "B",2,2,&caret)==TG_ERROR);
    CHECK(tg_text_native_measure("\xff",1,&w,&h)==TG_ERROR);
    /* Complex shaping is explicitly declined by the standalone LTR fallback. */
    CHECK(tg_vector_text("\xd8\xa7",1,96,&w,&h,NULL,(tg_rect){0},0,0,0,NULL,NULL,0,0,NULL,NULL)==TG_ERROR);
    tg_canvas_clear(c,0);
    CHECK(tg_text_native_draw(c,(tg_rect){20,10,50,20},0,0,"Clipped lowercase",2,0xffffff)==TG_OK);
    for(int y=0;y<128;y++)for(int x=0;x<512;x++)if(x<20||x>=70||y<10||y>=30)CHECK(pixels[y*512+x]==0);
    for(int size=8;size<=256;size+=7) {
        char font[64];snprintf(font,sizeof font,"{Noto Sans} -%d",size);
        CHECK(tg_text_font_draw(c,(tg_rect){0,0,512,128},0,0,"Cache eviction: AaWi",font,0x123456)==TG_OK);
    }
    tg_canvas_destroy(c);puts("Standalone vector text: case, AA, UTF-8, caret, DPI, clipping and bounded cache passed");return 0;
}
