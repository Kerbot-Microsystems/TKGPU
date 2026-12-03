#ifndef TKGPU_A11Y_H
#define TKGPU_A11Y_H
#include "../../compat/tk/TKGPUWindow.H"
#include <stddef.h>

/* Cross-platform semantic accessibility metadata & screen-reader bridge. */
const char *tg_a11y_backend_name(void);
int tg_a11y_set_name(Tcl_Interp *i, const char *widget_path, const char *name);
int tg_a11y_set_role(Tcl_Interp *i, const char *widget_path, const char *role);
int tg_a11y_get_info(Tcl_Interp *i, const char *widget_path, char *out, size_t cap);
int tg_a11y_dump_tree(Tcl_Interp *i, const char *root_path, char *out, size_t cap);
int tg_a11y_announce(tg_window *w, const char *text);
void tg_a11y_cleanup_interp(Tcl_Interp *i);

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
/* Handle WM_GETOBJECT (UiaRootObjectId = -25) for Windows UI Automation. */
int tg_a11y_win_getobject(tg_window *w, HWND hwnd, WPARAM wp, LPARAM lp, LRESULT *out_result);
#endif

#endif
