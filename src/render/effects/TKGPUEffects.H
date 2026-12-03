#ifndef TKGPU_EFFECTS_H
#define TKGPU_EFFECTS_H
#include "TKGPURuntime.H"

/* Anti-aliased SDF rounded rectangle fill & border stroke. */
void tg_effect_fill_rounded_rect(tg_canvas *c, tg_rect clip, tg_rect r, int radius, uint32_t rgb, unsigned alpha);
void tg_effect_stroke_rounded_rect(tg_canvas *c, tg_rect clip, tg_rect r, int radius, int thickness, uint32_t rgb, unsigned alpha);

/* Soft SDF drop shadow around a rectangle or rounded container. */
void tg_effect_drop_shadow(tg_canvas *c, tg_rect clip, tg_rect r, int radius, int blur_px, int offset_y, uint32_t rgb, unsigned max_alpha);

/* Smooth linear gradient (vertical=1 top->bottom, vertical=0 left->right) with optional rounding. */
void tg_effect_linear_gradient(tg_canvas *c, tg_rect clip, tg_rect r, int radius, uint32_t rgb_start, uint32_t rgb_end, int vertical, unsigned alpha);

/* Fast separable box blur over a clipped canvas region (frosted-glass / backdrop blur). */
void tg_effect_blur_rect(tg_canvas *c, tg_rect clip, tg_rect r, int radius);

#endif
