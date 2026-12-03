#ifndef TKGPU_WEBVIEW_H
#define TKGPU_WEBVIEW_H
#include "../../compat/tk/TKGPUWindow.H"
#include <stddef.h>

/* Modular embedded WebView host (dynamic WebView2Loader.dll probe on Windows,
   zero static dependencies; binds cleanly to TKGPU child native host HWND). */
const char *tg_webview_probe(void);
int tg_webview_attach(Tcl_Interp *i, const char *widget_path);
int tg_webview_detach(Tcl_Interp *i, const char *widget_path);
int tg_webview_navigate(Tcl_Interp *i, const char *widget_path, const char *url);
int tg_webview_set_html(Tcl_Interp *i, const char *widget_path, const char *html);
int tg_webview_eval(Tcl_Interp *i, const char *widget_path, const char *script);
int tg_webview_status(Tcl_Interp *i, const char *widget_path, char *out, size_t cap);
void tg_webview_cleanup_interp(Tcl_Interp *i);

#endif
