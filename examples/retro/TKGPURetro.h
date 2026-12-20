#ifndef TKGPU_RETRO_H
#define TKGPU_RETRO_H
#include <stddef.h>
typedef struct { unsigned char *bytes; size_t used,capacity; } TKGPUStream;
/* Packed 64x32, MSB first. A rectangle either fits as a whole or fails. */
static inline int tkgpu_rect(TKGPUStream *s,int x,int y,int w,int h,int on){
 int row,b,lo,hi;
 if(!s||!s->bytes||s->used>=s->capacity||w<=0||h<=0)return 0;
 if(x>=64||y>=32||x<=-w||y<=-h)return 1;
 if(x<0){w+=x;x=0;}
 if(y<0){h+=y;y=0;}
 if(w>64-x)w=64-x;
 if(h>32-y)h=32-y;
 lo=x/8;hi=(x+w-1)/8;
 if((size_t)(hi-lo+1)*h*4>s->capacity-s->used-1)return 0;
 for(row=y;row<y+h;row++)for(b=lo;b<=hi;b++){
  unsigned mask=255;
  if(b==lo)mask&=255u>>(x%8);
  if(b==hi)mask&=255u<<(7-((x+w-1)%8));
  s->bytes[s->used++]=1;
  s->bytes[s->used++]=(unsigned char)(row*8+b);
  s->bytes[s->used++]=(unsigned char)~mask;
  s->bytes[s->used++]=on?(unsigned char)mask:0;
 }
 s->bytes[s->used]=0;
 return 1;
}
#endif
