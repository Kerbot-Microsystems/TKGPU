#include "TKGPUA11y.H"
#include "TKGPULinuxAtSpi.H"
#include "../../core/TKGPUCoreInternal.H"
#include "../../core/TKGPUList.H"
#include "../../widgets/TKGPUWidgetInternal.H"
#include <stddef.h>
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

static int kind_supports_invoke(tg_kind kind) {
    return kind == TG_BUTTON || kind == TG_CHECKBUTTON || kind == TG_RADIOBUTTON || kind == TG_MENUBUTTON;
}

static int kind_supports_value(tg_kind kind) {
    return kind == TG_ENTRY || kind == TG_TEXT || kind == TG_SPINBOX || kind == TG_COMBOBOX || kind == TG_LABEL;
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
    snprintf(out, cap, "name {%s} role {%s} enabled %d invoke %d value %d",
             name, role, g->state != TG_STATE_DISABLED ? 1 : 0,
             kind_supports_invoke(g->kind), kind_supports_value(g->kind));
    return 1;
}

static void dump_node(Tcl_Interp *i, const tg_ui *u, tg_id id, char *out, size_t cap, int depth) {
    if(depth > 24) return;
    const tg_widget *g = tg_ui_get(u, id);
    if(!g) return;
    const a11y_entry *e = find_entry(i, g->path, 0);
    const char *name = (e && e->name[0]) ? e->name : (g->text[0] ? g->text : g->path);
    const char *role = (e && e->role[0]) ? e->role : default_role_for_kind(g->kind);
    char item[768];
    snprintf(item, sizeof item, "path {%s} role {%s} name {%s} enabled %d bounds {%d %d %d %d} invoke %d value %d",
             g->path, role, name, g->state != TG_STATE_DISABLED ? 1 : 0,
             g->rect.x, g->rect.y, g->rect.w, g->rect.h,
             kind_supports_invoke(g->kind), kind_supports_value(g->kind));
    (void)tg_list_append(out, cap, item);

    size_t order[TG_WIDGET_LIMIT];
    size_t count = tg_sibling_order(u, id, order);
    for(size_t k = 0; k < count; k++) {
        dump_node(i, u, u->items[order[k]].id, out, cap, depth + 1);
    }
}

int tg_a11y_dump_tree(Tcl_Interp *i, const char *root_path, char *out, size_t cap) {
    if(!i || !out || !cap) return 0;
    out[0] = 0;
    tg_ui *u = tg_interp_ui(i);
    if(!u) return 0;
    tg_id root = tg_ui_find(u, (root_path && *root_path) ? root_path : ".");
    if(!root) return 0;
    dump_node(i, u, root, out, cap, 0);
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
typedef BSTR (WINAPI *fn_sys_alloc_string)(const OLECHAR *);
typedef SAFEARRAY *(WINAPI *fn_sa_create_vector)(VARTYPE, LONG, ULONG);
typedef HRESULT (WINAPI *fn_sa_put_element)(SAFEARRAY *, LONG *, void *);

static volatile LONG g_uia_state = 0;
static fn_uia_return_provider g_uia_return_provider = NULL;
static fn_uia_host_from_hwnd g_uia_host_from_hwnd = NULL;
static fn_uia_raise_event g_uia_raise_event = NULL;
static fn_sys_alloc_string g_sys_alloc_string = NULL;
static fn_sa_create_vector g_sa_create_vector = NULL;
static fn_sa_put_element g_sa_put_element = NULL;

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
        HMODULE oleaut = GetModuleHandleA("oleaut32.dll");
        if(!oleaut) oleaut = LoadLibraryA("oleaut32.dll");
        if(oleaut) {
            g_sys_alloc_string = (fn_sys_alloc_string)(void *)GetProcAddress(oleaut, "SysAllocString");
            g_sa_create_vector = (fn_sa_create_vector)(void *)GetProcAddress(oleaut, "SafeArrayCreateVector");
            g_sa_put_element = (fn_sa_put_element)(void *)GetProcAddress(oleaut, "SafeArrayPutElement");
        }
        InterlockedExchange(&g_uia_state, 2);
    } else {
        while(InterlockedCompareExchange(&g_uia_state, 2, 2) != 2) Sleep(0);
    }
}

/* Official UI Automation COM interface IIDs. */
static const GUID tg_iid_iunknown = {0x00000000,0x0000,0x0000,{0xC0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
static const GUID tg_iid_uia_simple = {0xD6DD68D1,0x86FD,0x4332,{0x86,0x66,0x9A,0xBE,0xDE,0xA2,0xD2,0x4C}};
static const GUID tg_iid_uia_fragment = {0xF7063DA8,0x8359,0x439C,{0x92,0x97,0xBB,0xC5,0x29,0x9A,0x7D,0x87}};
static const GUID tg_iid_uia_frag_root = {0x620CE2A5,0xAB8F,0x40A9,{0x86,0xCB,0xDE,0x3C,0x75,0x59,0x9B,0x58}};
static const GUID tg_iid_uia_invoke = {0x54FCB24B,0xE18E,0x47A2,{0xB4,0xD3,0xEC,0xCB,0xE7,0x75,0x99,0xA2}};
static const GUID tg_iid_uia_value = {0xC7935180,0x6FB3,0x4201,{0xB1,0x74,0x7D,0xF7,0x3A,0xDB,0xF6,0x4A}};

typedef struct { double left, top, width, height; } tg_uia_rect;

typedef struct tg_uia_node tg_uia_node;

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(void *, REFIID, void **);
    ULONG   (STDMETHODCALLTYPE *AddRef)(void *);
    ULONG   (STDMETHODCALLTYPE *Release)(void *);
    HRESULT (STDMETHODCALLTYPE *get_ProviderOptions)(void *, int *);
    HRESULT (STDMETHODCALLTYPE *GetPatternProvider)(void *, int, IUnknown **);
    HRESULT (STDMETHODCALLTYPE *GetPropertyValue)(void *, int, VARIANT *);
    HRESULT (STDMETHODCALLTYPE *get_HostRawElementProvider)(void *, void **);
} tg_uia_simple_vtbl;

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(void *, REFIID, void **);
    ULONG   (STDMETHODCALLTYPE *AddRef)(void *);
    ULONG   (STDMETHODCALLTYPE *Release)(void *);
    HRESULT (STDMETHODCALLTYPE *Navigate)(void *, int, void **);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeId)(void *, SAFEARRAY **);
    HRESULT (STDMETHODCALLTYPE *get_BoundingRectangle)(void *, tg_uia_rect *);
    HRESULT (STDMETHODCALLTYPE *GetEmbeddedFragmentRoots)(void *, SAFEARRAY **);
    HRESULT (STDMETHODCALLTYPE *SetFocus)(void *);
    HRESULT (STDMETHODCALLTYPE *get_FragmentRoot)(void *, void **);
} tg_uia_fragment_vtbl;

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(void *, REFIID, void **);
    ULONG   (STDMETHODCALLTYPE *AddRef)(void *);
    ULONG   (STDMETHODCALLTYPE *Release)(void *);
    HRESULT (STDMETHODCALLTYPE *ElementProviderFromPoint)(void *, double, double, void **);
    HRESULT (STDMETHODCALLTYPE *GetFocus)(void *, void **);
} tg_uia_frag_root_vtbl;

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(void *, REFIID, void **);
    ULONG   (STDMETHODCALLTYPE *AddRef)(void *);
    ULONG   (STDMETHODCALLTYPE *Release)(void *);
    HRESULT (STDMETHODCALLTYPE *Invoke)(void *);
} tg_uia_invoke_vtbl;

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(void *, REFIID, void **);
    ULONG   (STDMETHODCALLTYPE *AddRef)(void *);
    ULONG   (STDMETHODCALLTYPE *Release)(void *);
    HRESULT (STDMETHODCALLTYPE *SetValue)(void *, LPCWSTR);
    HRESULT (STDMETHODCALLTYPE *get_Value)(void *, BSTR *);
    HRESULT (STDMETHODCALLTYPE *get_IsReadOnly)(void *, BOOL *);
} tg_uia_value_vtbl;

struct tg_uia_node {
    const tg_uia_simple_vtbl *simple_vtbl;
    const tg_uia_fragment_vtbl *fragment_vtbl;
    const tg_uia_frag_root_vtbl *frag_root_vtbl;
    const tg_uia_invoke_vtbl *invoke_vtbl;
    const tg_uia_value_vtbl *value_vtbl;
    volatile LONG ref_count;
    HWND hwnd;
    tg_window *window;
    tg_id widget_id; /* 0 = window root fragment */
};

static tg_uia_node *node_from_simple(void *p) { return (tg_uia_node *)((char *)p - offsetof(tg_uia_node, simple_vtbl)); }
static tg_uia_node *node_from_frag(void *p) { return (tg_uia_node *)((char *)p - offsetof(tg_uia_node, fragment_vtbl)); }
static tg_uia_node *node_from_root(void *p) { return (tg_uia_node *)((char *)p - offsetof(tg_uia_node, frag_root_vtbl)); }
static tg_uia_node *node_from_invoke(void *p) { return (tg_uia_node *)((char *)p - offsetof(tg_uia_node, invoke_vtbl)); }
static tg_uia_node *node_from_value(void *p) { return (tg_uia_node *)((char *)p - offsetof(tg_uia_node, value_vtbl)); }

static tg_uia_node *create_uia_node(tg_window *w, HWND hwnd, tg_id widget_id);

static const tg_widget *node_widget(const tg_uia_node *node) {
    if(!node || !node->window || !node->window->interp || !node->widget_id) return NULL;
    tg_ui *u = tg_interp_ui(node->window->interp);
    return u ? tg_ui_get(u, node->widget_id) : NULL;
}

static int uia_control_type_for_role(const char *role) {
    if(!role) return 50033; /* Pane */
    if(!strcmp(role, "button")) return 50000;
    if(!strcmp(role, "checkbox")) return 50002;
    if(!strcmp(role, "combobox")) return 50003;
    if(!strcmp(role, "edit")) return 50004;
    if(!strcmp(role, "list")) return 50008;
    if(!strcmp(role, "menu")) return 50009;
    if(!strcmp(role, "progressbar")) return 50012;
    if(!strcmp(role, "radiobutton")) return 50013;
    if(!strcmp(role, "scrollbar")) return 50014;
    if(!strcmp(role, "slider")) return 50015;
    if(!strcmp(role, "tab")) return 50018;
    if(!strcmp(role, "text")) return 50020;
    if(!strcmp(role, "tree")) return 50023;
    if(!strcmp(role, "window")) return 50032;
    return 50033;
}

static BSTR alloc_bstr_utf8(const char *text) {
    if(!text || !g_sys_alloc_string) return NULL;
    WCHAR wide[512];
    if(MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, 512) <= 0) return NULL;
    return g_sys_alloc_string(wide);
}

static HRESULT node_qi(tg_uia_node *node, REFIID riid, void **ppv) {
    if(!ppv) return E_POINTER;
    *ppv = NULL;
    if(!memcmp(riid, &tg_iid_iunknown, sizeof(GUID)) || !memcmp(riid, &tg_iid_uia_simple, sizeof(GUID))) {
        *ppv = &node->simple_vtbl;
    } else if(!memcmp(riid, &tg_iid_uia_fragment, sizeof(GUID))) {
        *ppv = &node->fragment_vtbl;
    } else if(node->widget_id == 0 && !memcmp(riid, &tg_iid_uia_frag_root, sizeof(GUID))) {
        *ppv = &node->frag_root_vtbl;
    } else if(node->widget_id != 0 && !memcmp(riid, &tg_iid_uia_invoke, sizeof(GUID))) {
        const tg_widget *g = node_widget(node);
        if(g && kind_supports_invoke(g->kind)) *ppv = &node->invoke_vtbl;
    } else if(node->widget_id != 0 && !memcmp(riid, &tg_iid_uia_value, sizeof(GUID))) {
        const tg_widget *g = node_widget(node);
        if(g && kind_supports_value(g->kind)) *ppv = &node->value_vtbl;
    }
    if(*ppv) {
        InterlockedIncrement(&node->ref_count);
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG node_addref(tg_uia_node *node) { return (ULONG)InterlockedIncrement(&node->ref_count); }
static ULONG node_release(tg_uia_node *node) {
    ULONG n = (ULONG)InterlockedDecrement(&node->ref_count);
    if(n == 0) free(node);
    return n;
}

/* ---- IRawElementProviderSimple ---- */
static HRESULT STDMETHODCALLTYPE simple_qi(void *p, REFIID r, void **o) { return node_qi(node_from_simple(p), r, o); }
static ULONG   STDMETHODCALLTYPE simple_addref(void *p) { return node_addref(node_from_simple(p)); }
static ULONG   STDMETHODCALLTYPE simple_release(void *p) { return node_release(node_from_simple(p)); }

static HRESULT STDMETHODCALLTYPE simple_options(void *p, int *opts) {
    (void)p;
    if(!opts) return E_POINTER;
    *opts = 0x2; /* ProviderOptions_ServerSideProvider */
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE simple_pattern(void *p, int pattern_id, IUnknown **ret) {
    if(!ret) return E_POINTER;
    *ret = NULL;
    tg_uia_node *node = node_from_simple(p);
    const tg_widget *g = node_widget(node);
    if(!g) return S_OK;
    if(pattern_id == 10000 /* UIA_InvokePatternId */ && kind_supports_invoke(g->kind)) {
        *ret = (IUnknown *)&node->invoke_vtbl;
        node_addref(node);
    } else if(pattern_id == 10002 /* UIA_ValuePatternId */ && kind_supports_value(g->kind)) {
        *ret = (IUnknown *)&node->value_vtbl;
        node_addref(node);
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE simple_property(void *p, int prop_id, VARIANT *ret) {
    if(!ret) return E_POINTER;
    memset(ret, 0, sizeof *ret);
    ret->vt = VT_EMPTY;
    tg_uia_node *node = node_from_simple(p);
    const tg_widget *g = node_widget(node);
    const a11y_entry *e = (g && node->window && node->window->interp)
        ? find_entry(node->window->interp, g->path, 0) : NULL;
    const char *role = g ? ((e && e->role[0]) ? e->role : default_role_for_kind(g->kind)) : "window";

    if(prop_id == 30003 /* UIA_ControlTypePropertyId */) {
        ret->vt = VT_I4;
        ret->lVal = uia_control_type_for_role(role);
        return S_OK;
    }
    if(prop_id == 30010 /* UIA_IsEnabledPropertyId */) {
        ret->vt = VT_BOOL;
        ret->boolVal = (!g || g->state != TG_STATE_DISABLED) ? VARIANT_TRUE : VARIANT_FALSE;
        return S_OK;
    }
    if(prop_id == 30009 /* UIA_IsKeyboardFocusablePropertyId */) {
        ret->vt = VT_BOOL;
        ret->boolVal = (!g || g->state != TG_STATE_DISABLED) ? VARIANT_TRUE : VARIANT_FALSE;
        return S_OK;
    }
    if(prop_id == 30008 /* UIA_HasKeyboardFocusPropertyId */) {
        tg_ui *u = (node->window && node->window->interp) ? tg_interp_ui(node->window->interp) : NULL;
        ret->vt = VT_BOOL;
        ret->boolVal = (u && g && tg_ui_focused(u) == g->id) ? VARIANT_TRUE : VARIANT_FALSE;
        return S_OK;
    }
    if(prop_id == 30016 /* UIA_IsControlElementPropertyId */ ||
       prop_id == 30017 /* UIA_IsContentElementPropertyId */) {
        ret->vt = VT_BOOL;
        ret->boolVal = VARIANT_TRUE;
        return S_OK;
    }
    if(prop_id == 30011 /* UIA_AutomationIdPropertyId */ && g) {
        BSTR b = alloc_bstr_utf8(g->path);
        if(b) { ret->vt = VT_BSTR; ret->bstrVal = b; }
        return S_OK;
    }
    if(prop_id == 30005 /* UIA_NamePropertyId */ || prop_id == 30024 /* UIA_FrameworkIdPropertyId */) {
        const char *text = "TKGPU";
        if(prop_id == 30005) {
            if(g) {
                text = (e && e->name[0]) ? e->name : (g->text[0] ? g->text : g->path);
            } else {
                text = g_last_announcement[0] ? g_last_announcement :
                       (node->window && node->window->title[0] ? node->window->title : "TKGPU Window");
            }
        }
        BSTR b = alloc_bstr_utf8(text);
        if(b) { ret->vt = VT_BSTR; ret->bstrVal = b; }
        return S_OK;
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE simple_host(void *p, void **ret) {
    if(!ret) return E_POINTER;
    *ret = NULL;
    tg_uia_node *node = node_from_simple(p);
    if(node->widget_id == 0 && g_uia_host_from_hwnd && node->hwnd) {
        return g_uia_host_from_hwnd(node->hwnd, ret);
    }
    return S_OK;
}

/* ---- IRawElementProviderFragment ---- */
static HRESULT STDMETHODCALLTYPE frag_qi(void *p, REFIID r, void **o) { return node_qi(node_from_frag(p), r, o); }
static ULONG   STDMETHODCALLTYPE frag_addref(void *p) { return node_addref(node_from_frag(p)); }
static ULONG   STDMETHODCALLTYPE frag_release(void *p) { return node_release(node_from_frag(p)); }

static HRESULT STDMETHODCALLTYPE frag_navigate(void *p, int direction, void **ret) {
    if(!ret) return E_POINTER;
    *ret = NULL;
    tg_uia_node *node = node_from_frag(p);
    if(!node->window || !node->window->interp) return S_OK;
    tg_ui *u = tg_interp_ui(node->window->interp);
    if(!u) return S_OK;

    tg_id cur_id = node->widget_id ? node->widget_id : node->window->root;
    size_t order[TG_WIDGET_LIMIT];

    if(direction == 0 /* NavigateDirection_Parent */) {
        if(node->widget_id == 0) return S_OK;
        const tg_widget *g = tg_ui_get(u, node->widget_id);
        if(!g) return S_OK;
        tg_id parent_id = (g->parent == node->window->root || g->parent == 0) ? 0 : g->parent;
        tg_uia_node *pn = create_uia_node(node->window, node->hwnd, parent_id);
        if(pn) *ret = &pn->fragment_vtbl;
        return S_OK;
    }
    if(direction == 3 /* FirstChild */ || direction == 4 /* LastChild */) {
        size_t count = tg_sibling_order(u, cur_id, order);
        if(count > 0) {
            tg_id cid = u->items[direction == 3 ? order[0] : order[count - 1]].id;
            tg_uia_node *cn = create_uia_node(node->window, node->hwnd, cid);
            if(cn) *ret = &cn->fragment_vtbl;
        }
        return S_OK;
    }
    if(node->widget_id != 0 && (direction == 1 /* NextSibling */ || direction == 2 /* PreviousSibling */)) {
        const tg_widget *g = tg_ui_get(u, node->widget_id);
        if(!g) return S_OK;
        size_t count = tg_sibling_order(u, g->parent, order);
        for(size_t k = 0; k < count; k++) {
            if(u->items[order[k]].id == node->widget_id) {
                if(direction == 1 && k + 1 < count) {
                    tg_uia_node *sn = create_uia_node(node->window, node->hwnd, u->items[order[k + 1]].id);
                    if(sn) *ret = &sn->fragment_vtbl;
                } else if(direction == 2 && k > 0) {
                    tg_uia_node *sn = create_uia_node(node->window, node->hwnd, u->items[order[k - 1]].id);
                    if(sn) *ret = &sn->fragment_vtbl;
                }
                break;
            }
        }
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE frag_runtime_id(void *p, SAFEARRAY **ret) {
    if(!ret) return E_POINTER;
    *ret = NULL;
    tg_uia_node *node = node_from_frag(p);
    if(node->widget_id == 0 || !g_sa_create_vector || !g_sa_put_element) return S_OK;
    SAFEARRAY *sa = g_sa_create_vector(VT_I4, 0, 2);
    if(!sa) return E_OUTOFMEMORY;
    LONG idx0 = 0, idx1 = 1;
    int v0 = 3 /* UiaAppendRuntimeId */, v1 = (int)node->widget_id;
    g_sa_put_element(sa, &idx0, &v0);
    g_sa_put_element(sa, &idx1, &v1);
    *ret = sa;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE frag_bounds(void *p, tg_uia_rect *ret) {
    if(!ret) return E_POINTER;
    memset(ret, 0, sizeof *ret);
    tg_uia_node *node = node_from_frag(p);
    if(!node->hwnd) return S_OK;
    const tg_widget *g = node_widget(node);
    if(g) {
        POINT pt = { g->rect.x, g->rect.y };
        ClientToScreen(node->hwnd, &pt);
        ret->left = (double)pt.x;
        ret->top = (double)pt.y;
        ret->width = (double)g->rect.w;
        ret->height = (double)g->rect.h;
    } else {
        RECT r;
        if(GetWindowRect(node->hwnd, &r)) {
            ret->left = (double)r.left;
            ret->top = (double)r.top;
            ret->width = (double)(r.right - r.left);
            ret->height = (double)(r.bottom - r.top);
        }
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE frag_embedded_roots(void *p, SAFEARRAY **ret) {
    (void)p;
    if(ret) *ret = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE frag_set_focus(void *p) {
    tg_uia_node *node = node_from_frag(p);
    if(node->hwnd) SetFocus(node->hwnd);
    if(node->widget_id && node->window && node->window->interp) {
        tg_ui *u = tg_interp_ui(node->window->interp);
        if(u) {
            (void)tg_ui_focus(u, node->widget_id);
            node->window->dirty = 1;
        }
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE frag_get_root(void *p, void **ret) {
    if(!ret) return E_POINTER;
    *ret = NULL;
    tg_uia_node *node = node_from_frag(p);
    tg_uia_node *root = create_uia_node(node->window, node->hwnd, 0);
    if(root) *ret = &root->frag_root_vtbl;
    return S_OK;
}

/* ---- IRawElementProviderFragmentRoot ---- */
static HRESULT STDMETHODCALLTYPE root_qi(void *p, REFIID r, void **o) { return node_qi(node_from_root(p), r, o); }
static ULONG   STDMETHODCALLTYPE root_addref(void *p) { return node_addref(node_from_root(p)); }
static ULONG   STDMETHODCALLTYPE root_release(void *p) { return node_release(node_from_root(p)); }

static HRESULT STDMETHODCALLTYPE root_from_point(void *p, double x, double y, void **ret) {
    if(!ret) return E_POINTER;
    *ret = NULL;
    tg_uia_node *node = node_from_root(p);
    if(!node->hwnd || !node->window || !node->window->interp) return S_OK;
    POINT pt = { (LONG)x, (LONG)y };
    ScreenToClient(node->hwnd, &pt);
    tg_ui *u = tg_interp_ui(node->window->interp);
    tg_id hit = u ? tg_ui_hit(u, pt.x, pt.y) : 0;
    tg_id target = (hit && hit != node->window->root) ? hit : 0;
    tg_uia_node *child = create_uia_node(node->window, node->hwnd, target);
    if(child) *ret = &child->fragment_vtbl;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE root_get_focus(void *p, void **ret) {
    if(!ret) return E_POINTER;
    *ret = NULL;
    tg_uia_node *node = node_from_root(p);
    if(!node->window || !node->window->interp) return S_OK;
    tg_ui *u = tg_interp_ui(node->window->interp);
    tg_id foc = u ? tg_ui_focused(u) : 0;
    if(foc && foc != node->window->root) {
        tg_uia_node *child = create_uia_node(node->window, node->hwnd, foc);
        if(child) *ret = &child->fragment_vtbl;
    }
    return S_OK;
}

/* ---- IInvokeProvider ---- */
static HRESULT STDMETHODCALLTYPE invoke_qi(void *p, REFIID r, void **o) { return node_qi(node_from_invoke(p), r, o); }
static ULONG   STDMETHODCALLTYPE invoke_addref(void *p) { return node_addref(node_from_invoke(p)); }
static ULONG   STDMETHODCALLTYPE invoke_release(void *p) { return node_release(node_from_invoke(p)); }

static HRESULT STDMETHODCALLTYPE invoke_do(void *p) {
    tg_uia_node *node = node_from_invoke(p);
    const tg_widget *g = node_widget(node);
    if(!g || g->state == TG_STATE_DISABLED) return E_FAIL;
    int cx = g->rect.x + g->rect.w / 2;
    int cy = g->rect.y + g->rect.h / 2;
    tg_window_input(node->window, TG_POINTER_DOWN, cx, cy, 1u);
    tg_window_input(node->window, TG_POINTER_UP, cx, cy, 1u);
    return S_OK;
}

/* ---- IValueProvider ---- */
static HRESULT STDMETHODCALLTYPE value_qi(void *p, REFIID r, void **o) { return node_qi(node_from_value(p), r, o); }
static ULONG   STDMETHODCALLTYPE value_addref(void *p) { return node_addref(node_from_value(p)); }
static ULONG   STDMETHODCALLTYPE value_release(void *p) { return node_release(node_from_value(p)); }

static HRESULT STDMETHODCALLTYPE value_set(void *p, LPCWSTR val) {
    tg_uia_node *node = node_from_value(p);
    if(!node->window || !node->window->interp || !node->widget_id || !val) return E_INVALIDARG;
    tg_ui *u = tg_interp_ui(node->window->interp);
    tg_widget *g = u ? tg_lookup(u, node->widget_id) : NULL;
    if(!g || g->state != TG_STATE_NORMAL || (g->kind != TG_ENTRY && g->kind != TG_SPINBOX && g->kind != TG_COMBOBOX)) {
        return E_FAIL;
    }
    char utf8[sizeof g->text];
    if(WideCharToMultiByte(CP_UTF8, 0, val, -1, utf8, (int)sizeof utf8, NULL, NULL) <= 0) return E_FAIL;
    snprintf(g->text, sizeof g->text, "%s", utf8);
    g->cursor = strlen(g->text);
    g->sel_first = g->sel_last = 0;
    if(g->textvariable[0]) (void)tg_var_store(node->window->interp, g->textvariable, g->text);
    node->window->dirty = 1;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE value_get(void *p, BSTR *ret) {
    if(!ret) return E_POINTER;
    *ret = NULL;
    tg_uia_node *node = node_from_value(p);
    const tg_widget *g = node_widget(node);
    if(!g) return S_OK;
    *ret = alloc_bstr_utf8(g->text);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE value_readonly(void *p, BOOL *ret) {
    if(!ret) return E_POINTER;
    tg_uia_node *node = node_from_value(p);
    const tg_widget *g = node_widget(node);
    *ret = (!g || g->state != TG_STATE_NORMAL || g->kind == TG_LABEL) ? TRUE : FALSE;
    return S_OK;
}

static const tg_uia_simple_vtbl g_simple_vtbl = {
    simple_qi, simple_addref, simple_release, simple_options, simple_pattern, simple_property, simple_host
};
static const tg_uia_fragment_vtbl g_frag_vtbl = {
    frag_qi, frag_addref, frag_release, frag_navigate, frag_runtime_id, frag_bounds, frag_embedded_roots, frag_set_focus, frag_get_root
};
static const tg_uia_frag_root_vtbl g_root_vtbl = {
    root_qi, root_addref, root_release, root_from_point, root_get_focus
};
static const tg_uia_invoke_vtbl g_invoke_vtbl = {
    invoke_qi, invoke_addref, invoke_release, invoke_do
};
static const tg_uia_value_vtbl g_value_vtbl = {
    value_qi, value_addref, value_release, value_set, value_get, value_readonly
};

static tg_uia_node *create_uia_node(tg_window *w, HWND hwnd, tg_id widget_id) {
    tg_uia_node *n = (tg_uia_node *)calloc(1, sizeof *n);
    if(!n) return NULL;
    n->simple_vtbl = &g_simple_vtbl;
    n->fragment_vtbl = &g_frag_vtbl;
    n->frag_root_vtbl = &g_root_vtbl;
    n->invoke_vtbl = &g_invoke_vtbl;
    n->value_vtbl = &g_value_vtbl;
    n->ref_count = 1;
    n->hwnd = hwnd;
    n->window = w;
    n->widget_id = widget_id;
    return n;
}

const char *tg_a11y_backend_name(void) {
    uia_init();
    return g_uia_return_provider ? "win32-uia-fragment-tree" : "metadata-only";
}

int tg_a11y_win_getobject(tg_window *w, HWND hwnd, WPARAM wp, LPARAM lp, LRESULT *out_result) {
    if((LONG)lp != -25L /* UiaRootObjectId */) return 0;
    uia_init();
    if(!g_uia_return_provider) return 0;
    tg_uia_node *prov = create_uia_node(w, hwnd, 0);
    if(!prov) return 0;
    LRESULT lr = g_uia_return_provider(hwnd, wp, lp, &prov->simple_vtbl);
    node_release(prov);
    if(out_result) *out_result = lr;
    return 1;
}

int tg_a11y_announce(tg_window *w, const char *text) {
    if(!text) return 0;
    snprintf(g_last_announcement, sizeof g_last_announcement, "%s", text);
    uia_init();
    if(w && w->native && g_uia_raise_event) {
        tg_uia_node *prov = create_uia_node(w, (HWND)w->native, 0);
        if(prov) {
            (void)g_uia_raise_event(&prov->simple_vtbl, 20024 /* UIA_LiveRegionChangedEventId */);
            node_release(prov);
        }
    }
    return 1;
}
#else
const char *tg_a11y_backend_name(void) {
#if defined(__ANDROID__)
    return "android-accessibility";
#elif defined(TKGPU_IOS_HOST)
    return "ios-uiaccessibility";
#elif defined(__linux__)
    return tg_atspi_status();
#else
    return "metadata-only";
#endif
}

int tg_a11y_announce(tg_window *w, const char *text) {
    (void)w;
    if(!text) return 0;
    snprintf(g_last_announcement, sizeof g_last_announcement, "%s", text);
#ifdef __linux__
    (void)tg_atspi_announce(text);
#endif
    return 1;
}

#ifdef _WIN32
int tg_a11y_win_getobject(tg_window *w, HWND hwnd, WPARAM wp, LPARAM lp, LRESULT *out_result) {
    (void)w; (void)hwnd; (void)wp; (void)lp; (void)out_result;
    return 0;
}
#endif
#endif
