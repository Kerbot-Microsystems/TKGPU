#include "canvas.h"
#include <assert.h>
static int calls;
static tg_rect last;
static int record(void *ctx, tg_rect r, uint32_t color, unsigned alpha) {
  (void)ctx;
  assert(color == 0x123456UL && alpha == 255);
  last = r;
  return ++calls == 3 ? TG_ERROR : TG_OK;
}
int main(void) {
  tg_canvas view = {0};
  tg_rect partial = {-4, 8, 20, 9}, outside = {11, 0, 1, 1};
  view.w = view.h = 10;
  view.sink = record;
  tg_canvas_clear(&view, 0xff123456UL);
  assert(calls == 1 && last.w == 10 && last.h == 10);
  tg_canvas_fill(&view, partial, 0x123456UL);
  assert(calls == 2 && last.x == 0 && last.y == 8 && last.w == 10 &&
         last.h == 2);
  tg_canvas_fill(&view, outside, 0);
  assert(calls == 2);
  tg_canvas_clear(&view, 0x123456UL);
  tg_canvas_clear(&view, 0);
  assert(view.sink_failed && calls == 3);
  return 0;
}
