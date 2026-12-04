#ifndef TKGPU_VECTOR_TEXT_H
#define TKGPU_VECTOR_TEXT_H
#include "TKGPUText.H"
int tg_vector_text(const char *,int,unsigned,int *,int *,tg_canvas *,tg_rect,int,int,uint32_t,size_t *,int *,int,size_t,const char *,tg_visual_cursor *);
int tg_vector_text_available(void);
int tg_vector_text_requested(void);
#endif
