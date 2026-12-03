#ifndef TKGPU_X11_DPI_H
#define TKGPU_X11_DPI_H
#include <X11/Xlib.h>

typedef struct {
    int randr_available;
    int randr_event_base;
} tg_x11_dpi_state;

/* Probe XRandR availability and subscribe to screen change notifications. */
void tg_x11_dpi_init(Display *display, Window root, tg_x11_dpi_state *state);

/* Resolve effective DPI for the monitor containing the window rect (root coords).
   Order of precedence: TKGPU_DPI override -> multi-monitor XRandR output DPI
   (when outputs report distinct physical DPI) -> Xft.dpi -> GDK_SCALE /
   QT_SCALE_FACTOR -> 96 DPI baseline. */
unsigned tg_x11_dpi_for_window(Display *display, Window root, const tg_x11_dpi_state *state,
                               int root_x, int root_y, int width, int height);

#endif
