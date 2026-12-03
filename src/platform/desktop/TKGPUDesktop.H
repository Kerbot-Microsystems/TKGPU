#ifndef TKGPU_DESKTOP_H
#define TKGPU_DESKTOP_H
#include "../../compat/tk/TKGPUWindow.H"
#include "TKGPUPhoto.H"
#include <stddef.h>

/* Drag-and-drop file integration (WM_DROPFILES on Windows, XDND on Linux X11). */
int tg_desktop_drop_enable(tg_window *w, int enabled);
void tg_desktop_drop_set_files(tg_window *w, const char *tcl_list);
int tg_desktop_drop_get_files(const tg_window *w, char *out, size_t cap);

/* System tray icon & native OS notifications. */
int tg_desktop_tray_add(tg_window *w, const char *tooltip);
int tg_desktop_tray_update(tg_window *w, const char *tooltip);
int tg_desktop_tray_remove(tg_window *w);
int tg_desktop_notify(tg_window *w, const char *title, const char *body);

/* Rich clipboard formats (image, file list, HTML). */
int tg_desktop_clipboard_formats(char *out, size_t cap);
int tg_desktop_clipboard_put_image(const tg_photo *photo);
int tg_desktop_clipboard_get_image(tg_photo *photo);
int tg_desktop_clipboard_get_files(char *out, size_t cap);
int tg_desktop_clipboard_put_html(const char *html);
int tg_desktop_clipboard_get_html(char *out, size_t cap);

/* Modern Vista+ COM IFileOpenDialog / IFileSaveDialog helper.
   mode: 0=open file, 1=save file, 2=select folder.
   Returns 1=selected, 0=cancelled, -1=unavailable (fallback to legacy dialog). */
int tg_desktop_modern_file_dialog(void *owner_hwnd, int mode, const char *title,
                                  const char *initial_dir, const char *initial_file,
                                  char *out, size_t cap);

/* Release per-window desktop integration resources (tray icon, drop buffer). */
void tg_desktop_window_cleanup(tg_window *w);

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
enum { TG_WM_TRAY = WM_APP + 0x42 };
int tg_desktop_win_message(tg_window *w, HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, LRESULT *out_result);
#endif

#endif
