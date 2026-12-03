#ifndef TKGPU_SVG_H
#define TKGPU_SVG_H
#include "TKGPUPhoto.H"

/* Render inline SVG XML into a TKGPU PhotoImage at crisp target pixel size
   (or DPI-scaled from SVG intrinsic width/height when width/height == 0). */
int tg_svg_render_photo(const char *svg_xml, tg_photo *target, int width, int height, unsigned dpi);

/* Load and render an .svg file from disk into a TKGPU PhotoImage. */
int tg_svg_load_photo(const char *file_path, tg_photo *target, int width, int height, unsigned dpi);

#endif
