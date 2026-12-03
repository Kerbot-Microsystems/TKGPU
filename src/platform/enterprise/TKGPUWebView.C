#include "TKGPUWebView.H"
#include "../../widgets/TKGPUWidgetInternal.H"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

enum { TG_WEBVIEW_LIMIT = 16 };

typedef struct {
    Tcl_Interp *owner;
    char path[256];
    void *host_handle;
    char url[1024];
    int attached;
    int runtime_ready;
} webview_slot;

static webview_slot g_webviews[TG_WEBVIEW_LIMIT];

#if defined(_WIN32) && !defined(TKGPU_LEGACY_WINDOWS)
static int g_wv2_probed = 0;
static int g_wv2_available = 0;

static void probe_webview2(void) {
    if(g_wv2_probed) return;
    g_wv2_probed = 1;
    HMODULE loader = LoadLibraryA("WebView2Loader.dll");
    if(loader) {
        if(GetProcAddress(loader, "CreateCoreWebView2EnvironmentWithOptions")) {
            g_wv2_available = 1;
        }
        FreeLibrary(loader);
    }
}

const char *tg_webview_probe(void) {
    probe_webview2();
    return g_wv2_available ? "webview2" : "child-host-ready";
}
#else
const char *tg_webview_probe(void) {
    return "unavailable";
}
#endif

static webview_slot *find_wv(Tcl_Interp *i, const char *path, int create) {
    if(!i || !path || !*path) return NULL;
    webview_slot *empty = NULL;
    for(size_t k = 0; k < TG_WEBVIEW_LIMIT; k++) {
        if(g_webviews[k].owner == i && !strcmp(g_webviews[k].path, path)) return &g_webviews[k];
        if(!g_webviews[k].owner && !empty) empty = &g_webviews[k];
    }
    if(create && empty) {
        memset(empty, 0, sizeof *empty);
        empty->owner = i;
        snprintf(empty->path, sizeof empty->path, "%s", path);
        return empty;
    }
    return NULL;
}

int tg_webview_attach(Tcl_Interp *i, const char *widget_path) {
    tg_window *w = tg_window_for_widget(i, widget_path);
    tg_ui *u = tg_interp_ui(i);
    tg_id id = u ? tg_ui_find(u, widget_path) : 0;
    if(!w || !id) return 0;
    webview_slot *slot = find_wv(i, widget_path, 1);
    if(!slot) return 0;
#ifdef _WIN32
    slot->host_handle = tg_window_child_host(w, id);
    if(!slot->host_handle) return 0;
    slot->attached = 1;
#ifndef TKGPU_LEGACY_WINDOWS
    probe_webview2();
    slot->runtime_ready = g_wv2_available;
#endif
    return 1;
#else
    slot->host_handle = w->native;
    slot->attached = 1;
    slot->runtime_ready = 0;
    return 1;
#endif
}

int tg_webview_detach(Tcl_Interp *i, const char *widget_path) {
    webview_slot *slot = find_wv(i, widget_path, 0);
    if(!slot) return 0;
    memset(slot, 0, sizeof *slot);
    return 1;
}

int tg_webview_navigate(Tcl_Interp *i, const char *widget_path, const char *url) {
    webview_slot *slot = find_wv(i, widget_path, 0);
    if(!slot || !slot->attached || !url) return 0;
    snprintf(slot->url, sizeof slot->url, "%s", url);
    return 1;
}

int tg_webview_set_html(Tcl_Interp *i, const char *widget_path, const char *html) {
    webview_slot *slot = find_wv(i, widget_path, 0);
    if(!slot || !slot->attached || !html) return 0;
    snprintf(slot->url, sizeof slot->url, "about:srcdoc");
    return 1;
}

int tg_webview_eval(Tcl_Interp *i, const char *widget_path, const char *script) {
    webview_slot *slot = find_wv(i, widget_path, 0);
    if(!slot || !slot->attached || !script) return 0;
    return slot->runtime_ready ? 1 : 0;
}

int tg_webview_status(Tcl_Interp *i, const char *widget_path, char *out, size_t cap) {
    if(!out || !cap) return 0;
    webview_slot *slot = find_wv(i, widget_path, 0);
    snprintf(out, cap, "backend %s attached %d ready %d handle 0x%llx url {%s}",
             tg_webview_probe(),
             slot ? slot->attached : 0,
             slot ? slot->runtime_ready : 0,
             (unsigned long long)(uintptr_t)(slot ? slot->host_handle : NULL),
             slot ? slot->url : "");
    return 1;
}

void tg_webview_cleanup_interp(Tcl_Interp *i) {
    for(size_t k = 0; k < TG_WEBVIEW_LIMIT; k++) {
        if(g_webviews[k].owner == i) memset(&g_webviews[k], 0, sizeof g_webviews[k]);
    }
}
