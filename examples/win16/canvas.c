/* Sink-only subset for segmented memory. No full-frame pixel allocation. */
#include "canvas.h"
void tg_canvas_fill(tg_canvas *c, tg_rect q, uint32_t rgb) {
  tg_rect bounds, visible;
  if (!c || !c->sink || c->sink_failed)
    return;
  bounds.x = bounds.y = 0;
  bounds.w = c->w;
  bounds.h = c->h;
  if (!tg_rect_intersect(q, bounds, &visible))
    return;
  if (c->sink(c->sink_context, visible, rgb & 0xffffffUL, 255) != TG_OK)
    c->sink_failed = 1;
}
void tg_canvas_clear(tg_canvas *c, uint32_t rgb) {
  tg_rect bounds;
  if (!c)
    return;
  bounds.x = bounds.y = 0;
  bounds.w = c->w;
  bounds.h = c->h;
  tg_canvas_fill(c, bounds, rgb);
}
