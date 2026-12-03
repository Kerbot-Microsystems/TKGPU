#ifndef TKGPU_WEBVIEW_H
#define TKGPU_WEBVIEW_H
#include "../../compat/tk/TKGPUWindow.H"
#include <stddef.h>

/* Modular embedded WebView host with full Windows WebView2 COM lifecycle and
   bidirectional JS <-> Tcl/Python messaging (<<WebMessage>>). Zero static deps. */
const char *tg_webview_probe(void);
int tg_webview_attach(Tcl_Interp *i, const char *widget_path);
int tg_webview_detach(Tcl_Interp *i, const char *widget_path);
int tg_webview_navigate(Tcl_Interp *i, const char *widget_path, const char *url);
int tg_webview_set_html(Tcl_Interp *i, const char *widget_path, const char *html);
int tg_webview_eval(Tcl_Interp *i, const char *widget_path, const char *script);
int tg_webview_post_message(Tcl_Interp *i, const char *widget_path, const char *message);
int tg_webview_inject_message(Tcl_Interp *i, const char *widget_path, const char *message);
int tg_webview_pop_message(Tcl_Interp *i, const char *widget_path, char *out, size_t cap);
void tg_webview_sync_bounds(Tcl_Interp *i);
int tg_webview_status(Tcl_Interp *i, const char *widget_path, char *out, size_t cap);
void tg_webview_cleanup_interp(Tcl_Interp *i);

#endif
