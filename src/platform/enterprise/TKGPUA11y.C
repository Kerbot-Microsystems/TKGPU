#include "TKGPUA11y.H"
#include "../../widgets/TKGPUWidgetInternal.H"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TG_A11Y_LIMIT = 512 };

typedef struct {
    Tcl_Interp *owner;
    char path[256];
    char name[256];
    char role[64];
} a11y_entry;

static a11y_entry g_a11y[TG_A11Y_LIMIT];
static char g_last_announcement[512];

static a11y_entry *find_entry(Tcl_Interp *i, const char *path, int create) {
    if(!i || !path || !*path) return NULL;
    a11y_entry *empty = NULL;
    for(size_t k = 0; k < TG_A11Y_LIMIT; k++) {
        if(g_a11y[k].owner == i && !strcmp(g_a11y[k].path, path)) return &g_a11y[k];
        if(!g_a11y[k].owner && !empty) empty = &g_a11y[k];
    }
    if(create && empty) {
        memset(empty, 0, sizeof *empty);
        empty->owner = i;
        snprintf(empty->path, sizeof empty->path, "%s", path);
        return empty;
    }
    return NULL;
}

static const char *default_role_for_kind(tg_kind kind) {
    switch(kind) {
    case TG_BUTTON: case TG_MENUBUTTON: return "button";
    case TG_LABEL: case TG_MESSAGE: return "text";
    case TG_ENTRY: case TG_TEXT: case TG_SPINBOX: return "edit";
    case TG_CHECKBUTTON: return "checkbox";
    case TG_RADIOBUTTON: return "radiobutton";
    case TG_COMBOBOX: return "combobox";
    case TG_LISTBOX: return "list";
    case TG_TREEVIEW: return "tree";
    case TG_NOTEBOOK: return "tab";
    case TG_PROGRESS: return "progressbar";
    case TG_SCALE: return "slider";
    case TG_SCROLLBAR: return "scrollbar";
    case TG_MENU: return "menu";
    case TG_CANVAS: return "graphic";
    case TG_TOPLEVEL: return "window";
    default: return "pane";
    }
}

int tg_a11y_set_name(Tcl_Interp *i, const char *widget_path, const char *name) {
    a11y_entry *e = find_entry(i, widget_path, 1);
    if(!e || !name) return 0;
    snprintf(e->name, sizeof e->name, "%s", name);
    return 1;
}

int tg_a11y_set_role(Tcl_Interp *i, const char *widget_path, const char *role) {
    a11y_entry *e = find_entry(i, widget_path, 1);
    if(!e || !role) return 0;
    snprintf(e->role, sizeof e->role, "%s", role);
    return 1;
}

int tg_a11y_get_info(Tcl_Interp *i, const char *widget_path, char *out, size_t cap) {
    if(!i || !widget_path || !out || !cap) return 0;
    tg_ui *u = tg_interp_ui(i);
    const tg_widget *g = u ? tg_ui_get(u, tg_ui_find(u, widget_path)) : NULL;
    if(!g) return 0;
    const a11y_entry *e = find_entry(i, widget_path, 0);
    const char *name = (e && e->name[0]) ? e->name : (g->text[0] ? g->text : g->path);
    const char *role = (e && e->role[0]) ? e->role : default_role_for_kind(g->kind);
    snprintf(out, cap, "name {%s} role {%s} enabled %d", name, role, g->state != TG_STATE_DISABLED ? 1 : 0);
    return 1;
}

void tg_a11y_cleanup_interp(Tcl_Interp *i) {
    for(size_t k = 0; k < TG_A11Y_LIMIT; k++) {
        if(g_a11y[k].owner == i) memset(&g_a11y[k], 0, sizeof g_a11y[k]);
    }
}

#if defined(_WIN32) && !defined(TKGPU_LEGACY_WINDOWS)
#include <oaidl.h>
#include <oleauto.h>

typedef LRESULT (WINAPI *fn_uia_return_provider)(HWND, WPARAM, LPARAM, void *);
typedef HRESULT (WINAPI *fn_uia_host_from_hwnd)(HWND, void **);
typedef HRESULT (WINAPI *fn_uia_raise_event)(void *, int);

static volatile LONG g_uia_state = 0;
static fn_uia_return_provider g_uia_return_provider = NULL;
static fn_uia_host_from_hwnd g_uia_host_from_hwnd = NULL;
static fn_uia_raise_event g_uia_raise_event = NULL;

static void uia_init(void) {
    if(InterlockedCompareExchange(&g_uia_state, 1, 0) == 0) {
        WCHAR path[MAX_PATH];
        UINT n = GetSystemDirectoryW(path, MAX_PATH);
        const WCHAR tail[] = L"\\uiautomationcore.dll";
        if(n && n < MAX_PATH && n + (sizeof tail / sizeof tail[0]) <= MAX_PATH) {
            for(size_t k = 0; k < sizeof tail / sizeof tail[0]; k++) path[n + k] = tail[k];
            HMODULE mod = LoadLibraryW(path);
            if(mod) {
                g_uia_return_provider = (fn_uia_return_provider)(void *)GetProcAddress(mod, "UiaReturnRawElementProvider");
                g_uia_host_from_hwnd = (fn_uia_host_from_hwnd)(void *)GetProcAddress(mod, "UiaHostProviderFromHwnd");
                g_uia_raise_event = (fn_uia_raise_event)(void *)GetProcAddress(mod, "UiaRaiseAutomationEvent");
            }
        }
        InterlockedExchange(&g_uia_state, 2);
    } else {
        while(InterlockedCompareExchange(&g_uia_state, 2, 2) != 2) Sleep(0);
    }
}

/* Minimal C COM IRawElementProviderSimple implementation for TKGPU windows. */
static const GUID tg_iid_iunknown = {0x00000000,0x0000,0x0000,{0xC0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
static const GUID tg_iid_uia_simple = {0xD6DD68D1,0x86FD,0x4332,{0x86,0x66,0x9A,0xBE,0xDE,0xA2,0xD2,0x4C}};

typedef struct tg_uia_provider tg_uia_provider;
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(tg_uia_provider *, REFIID, void **);
    ULONG   (STDMETHODCALLTYPE *AddRef)(tg_uia_provider *);
    ULONG   (STDMETHODCALLTYPE *Release)(tg_uia_provider *);
    HRESULT (STDMETHODCALLTYPE *get_ProviderOptions)(tg_uia_provider *, int *);
    HRESULT (STDMETHODCALLTYPE *GetPatternProvider)(tg_uia_provider *, int, IUnknown **);
    HRESULT (STDMETHODCALLTYPE *GetPropertyValue)(tg_uia_provider *, int, VARIANT *);
    HRESULT (STDMETHODCALLTYPE *get_HostRawElementProvider)(tg_uia_provider *, void **);
} tg_uia_simple_vtbl;

struct tg_uia_provider {
    const tg_uia_simple_vtbl *lpVtbl;
    volatile LONG ref_count;
    HWND hwnd;
    tg_window *window;
};

static HRESULT STDMETHODCALLTYPE uia_qi(tg_uia_provider *self, REFIID riid, void **ppv) {
    if(!ppv) return E_POINTER;
    if(!memcmp(riid, &tg_iid_iunknown, sizeof(GUID)) || !memcmp(riid, &tg_iid_uia_simple, sizeof(GUID))) {
        *ppv = self;
        InterlockedIncrement(&self->ref_count);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE uia_addref(tg_uia_provider *self) {
    return (ULONG)InterlockedIncrement(&self->ref_count);
}

static ULONG STDMETHODCALLTYPE uia_release(tg_uia_provider *self) {
    ULONG n = (ULONG)InterlockedDecrement(&self->ref_count);
    if(n == 0) free(self);
    return n;
}

static HRESULT STDMETHODCALLTYPE uia_options(tg_uia_provider *self, int *opts) {
    (void)self;
    if(!opts) return E_POINTER;
    *opts = 0x2; /* ProviderOptions_ServerSideProvider */
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE uia_pattern(tg_uia_provider *self, int pattern_id, IUnknown **ret) {
    (void)self; (void)pattern_id;
    if(ret) *ret = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE uia_property(tg_uia_provider *self, int prop_id, VARIANT *ret) {
    if(!ret) return E_POINTER;
    memset(ret, 0, sizeof *ret);
    ret->vt = VT_EMPTY;
    if(prop_id == 30003 /* UIA_ControlTypePropertyId */) {
        ret->vt = VT_I4;
        ret->lVal = 50032; /* UIA_WindowControlTypeId */
        return S_OK;
    }
    if(prop_id == 30010 /* UIA_IsEnabledPropertyId */ ||
       prop_id == 30009 /* UIA_IsKeyboardFocusablePropertyId */) {
        ret->vt = VT_BOOL;
        ret->boolVal = VARIANT_TRUE;
        return S_OK;
    }
    if(prop_id == 30005 /* UIA_NamePropertyId */ || prop_id == 30024 /* UIA_FrameworkIdPropertyId */) {
        const char *text = (prop_id == 30024) ? "TKGPU" :
            (g_last_announcement[0] ? g_last_announcement :
             (self->window && self->window->title[0] ? self->window->title : "TKGPU Window"));
        WCHAR wide[512];
        if(MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, 512) > 0) {
            HMODULE oleaut = GetModuleHandleA("oleaut32.dll");
            if(!oleaut) oleaut = LoadLibraryA("oleaut32.dll");
            typedef BSTR (WINAPI *fn_sys_alloc)(const OLECHAR *);
            fn_sys_alloc alloc_fn = oleaut ? (fn_sys_alloc)(void *)GetProcAddress(oleaut, "SysAllocString") : NULL;
            if(alloc_fn) {
                BSTR b = alloc_fn(wide);
                if(b) { ret->vt = VT_BSTR; ret->bstrVal = b; }
            }
        }
        return S_OK;
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE uia_host(tg_uia_provider *self, void **ret) {
    if(!ret) return E_POINTER;
    *ret = NULL;
    if(g_uia_host_from_hwnd && self->hwnd) {
        return g_uia_host_from_hwnd(self->hwnd, ret);
    }
    return S_OK;
}

static const tg_uia_simple_vtbl g_uia_vtbl = {
    uia_qi, uia_addref, uia_release, uia_options, uia_pattern, uia_property, uia_host
};

static tg_uia_provider *create_uia_provider(tg_window *w, HWND hwnd) {
    tg_uia_provider *p = (tg_uia_provider *)calloc(1, sizeof *p);
    if(!p) return NULL;
    p->lpVtbl = &g_uia_vtbl;
    p->ref_count = 1;
    p->hwnd = hwnd;
    p->window = w;
    return p;
}

const char *tg_a11y_backend_name(void) {
    uia_init();
    return g_uia_return_provider ? "win32-uia" : "metadata-only";
}

int tg_a11y_win_getobject(tg_window *w, HWND hwnd, WPARAM wp, LPARAM lp, LRESULT *out_result) {
    if((LONG)lp != -25L /* UiaRootObjectId */) return 0;
    uia_init();
    if(!g_uia_return_provider) return 0;
    tg_uia_provider *prov = create_uia_provider(w, hwnd);
    if(!prov) return 0;
    LRESULT lr = g_uia_return_provider(hwnd, wp, lp, prov);
    uia_release(prov);
    if(out_result) *out_result = lr;
    return 1;
}

int tg_a11y_announce(tg_window *w, const char *text) {
    if(!text) return 0;
    snprintf(g_last_announcement, sizeof g_last_announcement, "%s", text);
    uia_init();
    if(w && w->native && g_uia_raise_event) {
        tg_uia_provider *prov = create_uia_provider(w, (HWND)w->native);
        if(prov) {
            /* UIA_LiveRegionChangedEventId = 20024 */
            (void)g_uia_raise_event(prov, 20024);
            uia_release(prov);
        }
    }
    return 1;
}
#else
const char *tg_a11y_backend_name(void) {
#ifdef __linux__
    return "at-spi-metadata";
#else
    return "metadata-only";
#endif
}

int tg_a11y_announce(tg_window *w, const char *text) {
    (void)w;
    if(!text) return 0;
    snprintf(g_last_announcement, sizeof g_last_announcement, "%s", text);
    return 1;
}

#ifdef _WIN32
int tg_a11y_win_getobject(tg_window *w, HWND hwnd, WPARAM wp, LPARAM lp, LRESULT *out_result) {
    (void)w; (void)hwnd; (void)wp; (void)lp; (void)out_result;
    return 0;
}
#endif
#endif
