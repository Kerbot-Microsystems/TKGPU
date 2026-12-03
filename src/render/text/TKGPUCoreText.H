#ifndef TKGPU_CORETEXT_H
#define TKGPU_CORETEXT_H
#include "TKGPUText.H"
#include "TKGPURaster.H"

int tg_coretext_native(const char *text, int scale, unsigned active_dpi,
                       int *width, int *height,
                       tg_canvas *c, tg_rect clip, int x, int y, uint32_t rgb,
                       size_t *byte, int *pixel, int hit, size_t selection_end,
                       const char *font_spec, tg_visual_cursor *cursor);

#endif
