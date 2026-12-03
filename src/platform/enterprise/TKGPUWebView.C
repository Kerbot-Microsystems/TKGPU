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
#include <objbase.h>
#elif defined(__linux__) && !defined(__ANDROID__)
#include <dlfcn.h>
#endif

enum { TG_WEBVIEW_LIMIT = 16, TG_WV_QUEUE_CAP = 32 };

typedef struct webview_slot webview_slot;

#if defined(_WIN32) && !defined(TKGPU_LEGACY_WINDOWS)
typedef struct wv2_env wv2_env;
typedef struct wv2_ctrl wv2_ctrl;
typedef struct wv2_core wv2_core;
typedef struct wv2_msg_args wv2_msg_args;
typedef struct wv2_env_handler wv2_env_handler;
typedef struct wv2_ctrl_handler wv2_ctrl_handler;
typedef struct wv2_msg_handler wv2_msg_handler;

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(wv2_env *, REFIID, void **);
    ULONG   (STDMETHODCALLTYPE *AddRef)(wv2_env *);
    ULONG   (STDMETHODCALLTYPE *Release)(wv2_env *);
    HRESULT (STDMETHODCALLTYPE *CreateCoreWebView2Controller)(wv2_env *, HWND, wv2_ctrl_handler *);
} wv2_env_vtbl;
struct wv2_env { const wv2_env_vtbl *lpVtbl; };

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(wv2_ctrl *, REFIID, void **);
    ULONG   (STDMETHODCALLTYPE *AddRef)(wv2_ctrl *);
    ULONG   (STDMETHODCALLTYPE *Release)(wv2_ctrl *);
    HRESULT (STDMETHODCALLTYPE *get_IsVisible)(wv2_ctrl *, BOOL *);
    HRESULT (STDMETHODCALLTYPE *put_IsVisible)(wv2_ctrl *, BOOL);
    HRESULT (STDMETHODCALLTYPE *get_Bounds)(wv2_ctrl *, RECT *);
    HRESULT (STDMETHODCALLTYPE *put_Bounds)(wv2_ctrl *, RECT);
    HRESULT (STDMETHODCALLTYPE *get_ZoomFactor)(wv2_ctrl *, double *);
    HRESULT (STDMETHODCALLTYPE *put_ZoomFactor)(wv2_ctrl *, double);
    HRESULT (STDMETHODCALLTYPE *add_ZoomFactorChanged)(wv2_ctrl *, void *, int64_t *);
    HRESULT (STDMETHODCALLTYPE *remove_ZoomFactorChanged)(wv2_ctrl *, int64_t);
    HRESULT (STDMETHODCALLTYPE *SetBoundsAndZoomFactor)(wv2_ctrl *, RECT, double);
    HRESULT (STDMETHODCALLTYPE *MoveFocus)(wv2_ctrl *, int);
    HRESULT (STDMETHODCALLTYPE *add_MoveFocusRequested)(wv2_ctrl *, void *, int64_t *);
    HRESULT (STDMETHODCALLTYPE *remove_MoveFocusRequested)(wv2_ctrl *, int64_t);
    HRESULT (STDMETHODCALLTYPE *add_GotFocus)(wv2_ctrl *, void *, int64_t *);
    HRESULT (STDMETHODCALLTYPE *remove_GotFocus)(wv2_ctrl *, int64_t);
    HRESULT (STDMETHODCALLTYPE *add_LostFocus)(wv2_ctrl *, void *, int64_t *);
    HRESULT (STDMETHODCALLTYPE *remove_LostFocus)(wv2_ctrl *, int64_t);
    HRESULT (STDMETHODCALLTYPE *add_AcceleratorKeyPressed)(wv2_ctrl *, void *, int64_t *);
    HRESULT (STDMETHODCALLTYPE *remove_AcceleratorKeyPressed)(wv2_ctrl *, int64_t);
    HRESULT (STDMETHODCALLTYPE *get_ParentWindow)(wv2_ctrl *, HWND *);
    HRESULT (STDMETHODCALLTYPE *put_ParentWindow)(wv2_ctrl *, HWND);
    HRESULT (STDMETHODCALLTYPE *NotifyParentWindowPositionChanged)(wv2_ctrl *);
    HRESULT (STDMETHODCALLTYPE *Close)(wv2_ctrl *);
    HRESULT (STDMETHODCALLTYPE *get_CoreWebView2)(wv2_ctrl *, wv2_core **);
} wv2_ctrl_vtbl;
struct wv2_ctrl { const wv2_ctrl_vtbl *lpVtbl; };

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(wv2_msg_args *, REFIID, void **);
    ULONG   (STDMETHODCALLTYPE *AddRef)(wv2_msg_args *);
    ULONG   (STDMETHODCALLTYPE *Release)(wv2_msg_args *);
    HRESULT (STDMETHODCALLTYPE *get_Source)(wv2_msg_args *, LPWSTR *);
    HRESULT (STDMETHODCALLTYPE *get_WebMessageAsJson)(wv2_msg_args *, LPWSTR *);
    HRESULT (STDMETHODCALLTYPE *TryGetWebMessageAsString)(wv2_msg_args *, LPWSTR *);
} wv2_msg_args_vtbl;
struct wv2_msg_args { const wv2_msg_args_vtbl *lpVtbl; };

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(wv2_core *, REFIID, void **);
    ULONG   (STDMETHODCALLTYPE *AddRef)(wv2_core *);
    ULONG   (STDMETHODCALLTYPE *Release)(wv2_core *);
    HRESULT (STDMETHODCALLTYPE *get_Settings)(wv2_core *, void **);
    HRESULT (STDMETHODCALLTYPE *get_Source)(wv2_core *, LPWSTR *);
    HRESULT (STDMETHODCALLTYPE *Navigate)(wv2_core *, LPCWSTR);
    HRESULT (STDMETHODCALLTYPE *NavigateToString)(wv2_core *, LPCWSTR);
    void *pad[21]; /* Navigation / ContentLoading / SourceChanged / History / DocumentTitle / Script handlers */
    HRESULT (STDMETHODCALLTYPE *ExecuteScript)(wv2_core *, LPCWSTR, void *);
    void *pad2[2]; /* CapturePreview, Reload */
    HRESULT (STDMETHODCALLTYPE *PostWebMessageAsJson)(wv2_core *, LPCWSTR);
    HRESULT (STDMETHODCALLTYPE *PostWebMessageAsString)(wv2_core *, LPCWSTR);
    HRESULT (STDMETHODCALLTYPE *add_WebMessageReceived)(wv2_core *, wv2_msg_handler *, int64_t *);
} wv2_core_vtbl;
struct wv2_core { const wv2_core_vtbl *lpVtbl; };

typedef HRESULT (WINAPI *fn_create_wv2_env)(LPCWSTR, LPCWSTR, void *, wv2_env_handler *);
static HMODULE g_wv2_loader = NULL;
static fn_create_wv2_env g_wv2_create_env = NULL;
static int g_wv2_probed = 0;

static void probe_webview2(void) {
    if(g_wv2_probed) return;
    g_wv2_probed = 1;
    g_wv2_loader = LoadLibraryA("WebView2Loader.dll");
    if(g_wv2_loader) {
        g_wv2_create_env = (fn_create_wv2_env)(void *)GetProcAddress(g_wv2_loader, "CreateCoreWebView2EnvironmentWithOptions");
    }
}
#endif

struct webview_slot {
    Tcl_Interp *owner;
    char path[256];
    void *host_handle;
    char url[1024];
    char *pending_html;
    int attached;
    int runtime_ready;
    char *inbox[TG_WV_QUEUE_CAP];
    size_t inbox_head, inbox_count;
    char *outbox[TG_WV_QUEUE_CAP];
    size_t outbox_head, outbox_count;
#if defined(_WIN32) && !defined(TKGPU_LEGACY_WINDOWS)
    wv2_ctrl *controller;
    wv2_core *webview;
    int64_t msg_token;
#endif
};

static webview_slot g_webviews[TG_WEBVIEW_LIMIT];

static void queue_push(char **arr, size_t *head, size_t *count, const char *msg) {
    if(!msg) return;
    if(*count == TG_WV_QUEUE_CAP) {
        free(arr[*head]);
        arr[*head] = NULL;
        *head = (*head + 1u) % TG_WV_QUEUE_CAP;
        (*count)--;
    }
    size_t idx = (*head + *count) % TG_WV_QUEUE_CAP;
    size_t len = strlen(msg);
    arr[idx] = (char *)malloc(len + 1u);
    if(arr[idx]) {
        memcpy(arr[idx], msg, len + 1u);
        (*count)++;
    }
}

static int queue_pop(char **arr, size_t *head, size_t *count, char *out, size_t cap) {
    if(*count == 0 || !out || !cap) return 0;
    char *msg = arr[*head];
    arr[*head] = NULL;
    *head = (*head + 1u) % TG_WV_QUEUE_CAP;
    (*count)--;
    if(!msg) { out[0] = 0; return 1; }
    size_t len = strlen(msg);
    if(len >= cap) len = cap - 1u;
    memcpy(out, msg, len);
    out[len] = 0;
    free(msg);
    return 1;
}

static void free_slot_queues(webview_slot *slot) {
    for(size_t k = 0; k < TG_WV_QUEUE_CAP; k++) {
        free(slot->inbox[k]); slot->inbox[k] = NULL;
        free(slot->outbox[k]); slot->outbox[k] = NULL;
    }
    slot->inbox_head = slot->inbox_count = 0;
    slot->outbox_head = slot->outbox_count = 0;
    free(slot->pending_html); slot->pending_html = NULL;
}

static void deliver_incoming(webview_slot *slot, const char *utf8) {
    if(!slot || !utf8) return;
    queue_push(slot->inbox, &slot->inbox_head, &slot->inbox_count, utf8);
    if(slot->owner) {
        tg_ui *u = tg_interp_ui(slot->owner);
        tg_id id = u ? tg_ui_find(u, slot->path) : 0;
        if(u && id) {
            (void)tg_ui_post(u, (tg_event){tg_virtual_event("WebMessage"), id, 0, 0, 0});
        }
    }
}

#if defined(_WIN32) && !defined(TKGPU_LEGACY_WINDOWS)
static WCHAR *dup_wide(const char *utf8) {
    if(!utf8) return NULL;
    int need = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, NULL, 0);
    if(need <= 0) return NULL;
    WCHAR *w = (WCHAR *)malloc((size_t)need * sizeof(WCHAR));
    if(!w) return NULL;
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, w, need);
    return w;
}

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(void *, REFIID, void **);
    ULONG   (STDMETHODCALLTYPE *AddRef)(void *);
    ULONG   (STDMETHODCALLTYPE *Release)(void *);
    HRESULT (STDMETHODCALLTYPE *Invoke)(void *, HRESULT, void *);
} wv2_handler_vtbl;

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(void *, REFIID, void **);
    ULONG   (STDMETHODCALLTYPE *AddRef)(void *);
    ULONG   (STDMETHODCALLTYPE *Release)(void *);
    HRESULT (STDMETHODCALLTYPE *Invoke)(void *, wv2_core *, wv2_msg_args *);
} wv2_msg_vtbl;

struct wv2_env_handler { const wv2_handler_vtbl *lpVtbl; volatile LONG ref; webview_slot *slot; };
struct wv2_ctrl_handler { const wv2_handler_vtbl *lpVtbl; volatile LONG ref; webview_slot *slot; };
struct wv2_msg_handler { const wv2_msg_vtbl *lpVtbl; volatile LONG ref; webview_slot *slot; };

static HRESULT STDMETHODCALLTYPE com_qi(void *self, REFIID riid, void **ppv) {
    (void)riid;
    *ppv = self;
    return S_OK;
}
static ULONG STDMETHODCALLTYPE com_addref(void *self) {
    wv2_env_handler *h = (wv2_env_handler *)self;
    return (ULONG)InterlockedIncrement(&h->ref);
}
static ULONG STDMETHODCALLTYPE com_release(void *self) {
    wv2_env_handler *h = (wv2_env_handler *)self;
    ULONG n = (ULONG)InterlockedDecrement(&h->ref);
    if(n == 0) free(h);
    return n;
}

static HRESULT STDMETHODCALLTYPE on_web_message(void *self, wv2_core *sender, wv2_msg_args *args) {
    (void)sender;
    wv2_msg_handler *h = (wv2_msg_handler *)self;
    if(!h || !h->slot || !h->slot->attached || !args) return S_OK;
    LPWSTR wmsg = NULL;
    if(FAILED(args->lpVtbl->TryGetWebMessageAsString(args, &wmsg)) || !wmsg) {
        (void)args->lpVtbl->get_WebMessageAsJson(args, &wmsg);
    }
    if(wmsg) {
        int need = WideCharToMultiByte(CP_UTF8, 0, wmsg, -1, NULL, 0, NULL, NULL);
        if(need > 0) {
            char *utf8 = (char *)malloc((size_t)need);
            if(utf8) {
                WideCharToMultiByte(CP_UTF8, 0, wmsg, -1, utf8, need, NULL, NULL);
                deliver_incoming(h->slot, utf8);
                free(utf8);
            }
        }
        CoTaskMemFree(wmsg);
    }
    return S_OK;
}

static const wv2_msg_vtbl g_msg_vtbl = { com_qi, com_addref, com_release, on_web_message };

static void flush_wv2_slot(webview_slot *slot) {
    if(!slot || !slot->webview || !slot->controller) return;
    if(slot->host_handle && IsWindow((HWND)slot->host_handle)) {
        RECT cr;
        if(GetClientRect((HWND)slot->host_handle, &cr)) {
            slot->controller->lpVtbl->put_Bounds(slot->controller, cr);
            slot->controller->lpVtbl->put_IsVisible(slot->controller, TRUE);
        }
    }
    if(slot->pending_html) {
        WCHAR *wh = dup_wide(slot->pending_html);
        if(wh) { slot->webview->lpVtbl->NavigateToString(slot->webview, wh); free(wh); }
        free(slot->pending_html); slot->pending_html = NULL;
    } else if(slot->url[0] && strcmp(slot->url, "about:srcdoc") != 0) {
        WCHAR *wu = dup_wide(slot->url);
        if(wu) { slot->webview->lpVtbl->Navigate(slot->webview, wu); free(wu); }
    }
    char outbuf[4096];
    while(queue_pop(slot->outbox, &slot->outbox_head, &slot->outbox_count, outbuf, sizeof outbuf)) {
        WCHAR *wm = dup_wide(outbuf);
        if(wm) { slot->webview->lpVtbl->PostWebMessageAsString(slot->webview, wm); free(wm); }
    }
}

static HRESULT STDMETHODCALLTYPE on_ctrl_created(void *self, HRESULT hr, void *ctrl_ptr) {
    wv2_ctrl_handler *h = (wv2_ctrl_handler *)self;
    if(SUCCEEDED(hr) && ctrl_ptr && h && h->slot && h->slot->attached) {
        wv2_ctrl *ctrl = (wv2_ctrl *)ctrl_ptr;
        ctrl->lpVtbl->AddRef(ctrl);
        h->slot->controller = ctrl;
        if(SUCCEEDED(ctrl->lpVtbl->get_CoreWebView2(ctrl, &h->slot->webview)) && h->slot->webview) {
            wv2_msg_handler *mh = (wv2_msg_handler *)calloc(1, sizeof *mh);
            if(mh) {
                mh->lpVtbl = &g_msg_vtbl; mh->ref = 1; mh->slot = h->slot;
                h->slot->webview->lpVtbl->add_WebMessageReceived(h->slot->webview, mh, &h->slot->msg_token);
                com_release(mh);
            }
            h->slot->runtime_ready = 1;
            flush_wv2_slot(h->slot);
        }
    }
    return S_OK;
}

static const wv2_handler_vtbl g_ctrl_vtbl = { com_qi, com_addref, com_release, on_ctrl_created };

static HRESULT STDMETHODCALLTYPE on_env_created(void *self, HRESULT hr, void *env_ptr) {
    wv2_env_handler *h = (wv2_env_handler *)self;
    if(SUCCEEDED(hr) && env_ptr && h && h->slot && h->slot->attached && h->slot->host_handle) {
        wv2_env *env = (wv2_env *)env_ptr;
        wv2_ctrl_handler *ch = (wv2_ctrl_handler *)calloc(1, sizeof *ch);
        if(ch) {
            ch->lpVtbl = &g_ctrl_vtbl; ch->ref = 1; ch->slot = h->slot;
            env->lpVtbl->CreateCoreWebView2Controller(env, (HWND)h->slot->host_handle, ch);
            com_release(ch);
        }
    }
    return S_OK;
}

static const wv2_handler_vtbl g_env_vtbl = { com_qi, com_addref, com_release, on_env_created };

const char *tg_webview_probe(void) {
    probe_webview2();
    return g_wv2_create_env ? "webview2" : "child-host-ready";
}
#elif defined(__ANDROID__)
const char *tg_webview_probe(void) { return "android-webview-bridge"; }
#elif defined(TKGPU_IOS_HOST)
const char *tg_webview_probe(void) { return "ios-wkwebview"; }
#elif defined(__linux__)
const char *tg_webview_probe(void) {
    static int probed = 0, has_wk = 0;
    if(!probed) {
        probed = 1;
        void *h = dlopen("libwebkit2gtk-4.1.so.0", RTLD_LAZY | RTLD_LOCAL);
        if(!h) h = dlopen("libwebkit2gtk-4.0.so.37", RTLD_LAZY | RTLD_LOCAL);
        if(h) { has_wk = 1; dlclose(h); }
    }
    return has_wk ? "webkit2gtk" : "unavailable";
}
#elif defined(__APPLE__)
const char *tg_webview_probe(void) { return "wkwebview-ready"; }
#else
const char *tg_webview_probe(void) { return "unavailable"; }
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
    if(g_wv2_create_env && !slot->controller) {
        (void)CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
        wv2_env_handler *eh = (wv2_env_handler *)calloc(1, sizeof *eh);
        if(eh) {
            eh->lpVtbl = &g_env_vtbl; eh->ref = 1; eh->slot = slot;
            (void)g_wv2_create_env(NULL, NULL, NULL, eh);
            com_release(eh);
        }
    }
#endif
    return 1;
#else
    slot->host_handle = w->native;
    slot->attached = 1;
    return 1;
#endif
}

int tg_webview_detach(Tcl_Interp *i, const char *widget_path) {
    webview_slot *slot = find_wv(i, widget_path, 0);
    if(!slot) return 0;
#if defined(_WIN32) && !defined(TKGPU_LEGACY_WINDOWS)
    if(slot->webview) { slot->webview->lpVtbl->Release(slot->webview); slot->webview = NULL; }
    if(slot->controller) { slot->controller->lpVtbl->Close(slot->controller); slot->controller->lpVtbl->Release(slot->controller); slot->controller = NULL; }
#endif
    free_slot_queues(slot);
    memset(slot, 0, sizeof *slot);
    return 1;
}

int tg_webview_navigate(Tcl_Interp *i, const char *widget_path, const char *url) {
    webview_slot *slot = find_wv(i, widget_path, 0);
    if(!slot || !slot->attached || !url) return 0;
    snprintf(slot->url, sizeof slot->url, "%s", url);
#if defined(_WIN32) && !defined(TKGPU_LEGACY_WINDOWS)
    if(slot->webview) {
        WCHAR *wu = dup_wide(url);
        if(wu) { slot->webview->lpVtbl->Navigate(slot->webview, wu); free(wu); }
    }
#endif
    return 1;
}

int tg_webview_set_html(Tcl_Interp *i, const char *widget_path, const char *html) {
    webview_slot *slot = find_wv(i, widget_path, 0);
    if(!slot || !slot->attached || !html) return 0;
    snprintf(slot->url, sizeof slot->url, "about:srcdoc");
#if defined(_WIN32) && !defined(TKGPU_LEGACY_WINDOWS)
    if(slot->webview) {
        WCHAR *wh = dup_wide(html);
        if(wh) { slot->webview->lpVtbl->NavigateToString(slot->webview, wh); free(wh); }
        return 1;
    }
#endif
    free(slot->pending_html);
    size_t len = strlen(html);
    slot->pending_html = (char *)malloc(len + 1u);
    if(slot->pending_html) memcpy(slot->pending_html, html, len + 1u);
    return 1;
}

int tg_webview_eval(Tcl_Interp *i, const char *widget_path, const char *script) {
    webview_slot *slot = find_wv(i, widget_path, 0);
    if(!slot || !slot->attached || !script) return 0;
#if defined(_WIN32) && !defined(TKGPU_LEGACY_WINDOWS)
    if(slot->webview) {
        WCHAR *ws = dup_wide(script);
        if(ws) { slot->webview->lpVtbl->ExecuteScript(slot->webview, ws, NULL); free(ws); return 1; }
    }
#endif
    return slot->runtime_ready ? 1 : 0;
}

int tg_webview_post_message(Tcl_Interp *i, const char *widget_path, const char *message) {
    webview_slot *slot = find_wv(i, widget_path, 0);
    if(!slot || !slot->attached || !message) return 0;
#if defined(_WIN32) && !defined(TKGPU_LEGACY_WINDOWS)
    if(slot->webview) {
        WCHAR *wm = dup_wide(message);
        if(wm) { slot->webview->lpVtbl->PostWebMessageAsString(slot->webview, wm); free(wm); return 1; }
    }
#endif
    queue_push(slot->outbox, &slot->outbox_head, &slot->outbox_count, message);
    return 1;
}

int tg_webview_inject_message(Tcl_Interp *i, const char *widget_path, const char *message) {
    webview_slot *slot = find_wv(i, widget_path, 0);
    if(!slot || !slot->attached || !message) return 0;
    deliver_incoming(slot, message);
    return 1;
}

int tg_webview_pop_message(Tcl_Interp *i, const char *widget_path, char *out, size_t cap) {
    webview_slot *slot = find_wv(i, widget_path, 0);
    if(!slot) return 0;
    return queue_pop(slot->inbox, &slot->inbox_head, &slot->inbox_count, out, cap);
}

void tg_webview_sync_bounds(Tcl_Interp *i) {
#if defined(_WIN32) && !defined(TKGPU_LEGACY_WINDOWS)
    for(size_t k = 0; k < TG_WEBVIEW_LIMIT; k++) {
        webview_slot *s = &g_webviews[k];
        if(s->owner == i && s->attached && s->controller && s->host_handle && IsWindow((HWND)s->host_handle)) {
            RECT cr;
            if(GetClientRect((HWND)s->host_handle, &cr)) {
                s->controller->lpVtbl->put_Bounds(s->controller, cr);
            }
        }
    }
#else
    (void)i;
#endif
}

int tg_webview_status(Tcl_Interp *i, const char *widget_path, char *out, size_t cap) {
    if(!out || !cap) return 0;
    webview_slot *slot = find_wv(i, widget_path, 0);
    snprintf(out, cap, "backend %s attached %d ready %d inbox %zu outbox %zu handle 0x%llx url {%s}",
             tg_webview_probe(),
             slot ? slot->attached : 0,
             slot ? slot->runtime_ready : 0,
             slot ? slot->inbox_count : (size_t)0,
             slot ? slot->outbox_count : (size_t)0,
             (unsigned long long)(uintptr_t)(slot ? slot->host_handle : NULL),
             slot ? slot->url : "");
    return 1;
}

void tg_webview_cleanup_interp(Tcl_Interp *i) {
    for(size_t k = 0; k < TG_WEBVIEW_LIMIT; k++) {
        if(g_webviews[k].owner == i) {
            (void)tg_webview_detach(i, g_webviews[k].path);
        }
    }
}
