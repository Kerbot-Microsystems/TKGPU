#ifndef TKGPU_GLES2_H
#define TKGPU_GLES2_H
#include "TKGPUUi.H"
/* Context-affine renderer. Caller owns a current GLES2 context/framebuffer.
   Unsupported scenes return TG_ERROR before modifying the framebuffer. */
typedef struct tg_gles2 tg_gles2;
tg_gles2 *tg_gles2_create(void);
void tg_gles2_destroy(tg_gles2 *);
/* Lost-context teardown: release CPU state; EGL context destruction owns GL objects. */
void tg_gles2_abandon(tg_gles2 *);
int tg_gles2_draw(tg_gles2 *,const tg_ui *,int,int);
void tg_gles2_counters(const tg_gles2 *,uint64_t *,uint64_t *,uint64_t *);
void tg_gles2_frame_counts(const tg_gles2 *,size_t *,unsigned *);
#endif
