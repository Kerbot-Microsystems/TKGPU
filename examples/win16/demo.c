#include "canvas.h"
#include <windows.h>
static tg_canvas *c;

static void box(int x, int y, int w, int h, uint32_t color) {
  tg_rect area;
  area.x = x;
  area.y = y;
  area.w = w;
  area.h = h;
  tg_canvas_fill(c, area, color);
}

static void paint(int frame) {
  int j;
  tg_canvas_clear(c, 0x101319UL);
  for (j = 0; j < 96; j++) {
    unsigned phase = (j * 7 + frame * 4) % 100;
    int height = 8 + (phase < 50 ? phase : 100 - phase) * (2 + j % 2);
    box(33 + j * 8, 204 - height, 5, 2 * height,
        0xff5018UL + ((uint32_t)(j * 145 / 96) << 8));
    box(33 + j * 8, 367, 5, 2, 0x48505bUL);
  }
  box(32, 391, 768, 3, 0x393d45UL);
  box(32, 391, 1 + frame * 768L / 100, 3, 0xffbd24UL);
}

static tg_canvas view;
static int index;
static int sink(void *ctx, tg_rect p, uint32_t rgb, unsigned a) {
  RECT r;
  HBRUSH b =
      CreateSolidBrush(RGB((BYTE)(rgb >> 16), (BYTE)(rgb >> 8), (BYTE)rgb));
  r.left = p.x * 2 / 3;
  r.right = (p.x + p.w) * 2 / 3;
  r.top = p.y * 2 / 3;
  r.bottom = (p.y + p.h) * 2 / 3;
  FillRect(*(HDC *)ctx, &r, b);
  DeleteObject(b);
  return 0;
}
long FAR PASCAL __export proc(HWND w, UINT msg, WPARAM a, LPARAM b) {
  if (msg == WM_PAINT) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(w, &ps);
    HDC mem = CreateCompatibleDC(dc);
    HBITMAP img = CreateCompatibleBitmap(dc, 554, 288);
    HBITMAP orig = SelectObject(mem, img);
    view.sink_context = &mem;
    paint(index);
    BitBlt(dc, 0, 0, 554, 288, mem, 0, 0, SRCCOPY);
    SelectObject(mem, orig);
    DeleteObject(img);
    DeleteDC(mem);
    EndPaint(w, &ps);
    return 0;
  }
  if (msg == WM_TIMER) {
    index = (index + 1) % 100;
    InvalidateRect(w, NULL, 0);
    return 0;
  }
  if (msg == WM_DESTROY) {
    PostQuitMessage(0);
    return 0;
  }
  return DefWindowProc(w, msg, a, b);
}
int PASCAL WinMain(HINSTANCE h, HINSTANCE prev, LPSTR arg, int show) {
  WNDCLASS wc;
  HWND w;
  MSG m;
  RECT r = {0, 0, 554, 288};
  long style = WS_OVERLAPPEDWINDOW;
  c = &view;
  view.w = 832;
  view.h = view.y1 = 432;
  view.sink = sink;
  memset(&wc, 0, sizeof(wc));
  wc.hInstance = h;
  wc.lpfnWndProc = proc;
  wc.lpszClassName = "Spectrum";
  wc.hCursor = LoadCursor(NULL, IDC_ARROW);
  if (!prev && !RegisterClass(&wc))
    return 1;
  AdjustWindowRect(&r, style, 0);
  w = CreateWindow("Spectrum", "TKGPU  /  Spectrum", style, 40 + r.left,
                   90 + r.top, r.right - r.left, r.bottom - r.top, 0, 0, h, 0);
  if (!w)
    return 2;
  ShowWindow(w, SW_SHOW);
  UpdateWindow(w);
  SetTimer(w, 1, 300, NULL);
  while (GetMessage(&m, 0, 0, 0)) {
    TranslateMessage(&m);
    DispatchMessage(&m);
  }
  return 0;
}
