#define WIN32_LEAN_AND_MEAN
#include "TKGPUDesktop.H"
#include "../../core/TKGPUList.H"
#include <windows.h>
#include <shellapi.h>
#include <objbase.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TG_DESKTOP_SLOTS = 32 };

typedef struct {
    tg_window *window;
    int tray_active;
    int drop_enabled;
    char *drop_files;
} desktop_slot;

static desktop_slot g_slots[TG_DESKTOP_SLOTS];

static desktop_slot *slot_for(const tg_window *w, int create) {
    if(!w) return NULL;
    desktop_slot *empty = NULL;
    for(size_t k = 0; k < TG_DESKTOP_SLOTS; k++) {
        if(g_slots[k].window == w) return &g_slots[k];
        if(!g_slots[k].window && !empty) empty = &g_slots[k];
    }
    if(create && empty) {
        memset(empty, 0, sizeof *empty);
        empty->window = (tg_window *)w;
        return empty;
    }
    return NULL;
}

static int utf8_to_wide(const char *s, WCHAR *out, int cap) {
    if(!s || !out || cap <= 0) return 0;
#ifdef TKGPU_LEGACY_WINDOWS
    return MultiByteToWideChar(CP_UTF8, 0, s, -1, out, cap) > 0;
#else
    return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, -1, out, cap) > 0;
#endif
}

static int wide_to_utf8(const WCHAR *s, char *out, int cap) {
    if(!s || !out || cap <= 0) return 0;
    return WideCharToMultiByte(CP_UTF8, 0, s, -1, out, cap, NULL, NULL) > 0;
}

int tg_desktop_drop_enable(tg_window *w, int enabled) {
    if(!w || !w->native) return 0;
    HMODULE shell32 = GetModuleHandleA("shell32.dll");
    if(!shell32) shell32 = LoadLibraryA("shell32.dll");
    typedef void (WINAPI *fn_drag_accept)(HWND, BOOL);
    fn_drag_accept accept_fn = shell32 ? (fn_drag_accept)(void *)GetProcAddress(shell32, "DragAcceptFiles") : NULL;
    if(!accept_fn) return 0;
    desktop_slot *slot = slot_for(w, 1);
    if(!slot) return 0;
    accept_fn((HWND)w->native, enabled ? TRUE : FALSE);
    slot->drop_enabled = enabled != 0;
    return 1;
}

void tg_desktop_drop_set_files(tg_window *w, const char *tcl_list) {
    desktop_slot *slot = slot_for(w, 1);
    if(!slot) return;
    free(slot->drop_files);
    slot->drop_files = NULL;
    if(tcl_list && *tcl_list) {
        size_t len = strlen(tcl_list);
        slot->drop_files = (char *)malloc(len + 1u);
        if(slot->drop_files) memcpy(slot->drop_files, tcl_list, len + 1u);
    }
}

int tg_desktop_drop_get_files(const tg_window *w, char *out, size_t cap) {
    if(!out || !cap) return 0;
    out[0] = 0;
    desktop_slot *slot = slot_for(w, 0);
    if(!slot || !slot->drop_files) return 1;
    size_t len = strlen(slot->drop_files);
    if(len >= cap) len = cap - 1u;
    memcpy(out, slot->drop_files, len);
    out[len] = 0;
    return 1;
}

static HICON tray_icon_for_window(tg_window *w) {
    if(w && w->icon_small) return (HICON)w->icon_small;
    if(w && w->icon_big) return (HICON)w->icon_big;
    HICON icon = (HICON)LoadImageA(GetModuleHandleA(NULL), MAKEINTRESOURCEA(101), IMAGE_ICON, 16, 16, LR_SHARED);
    if(!icon) icon = LoadIconA(NULL, IDI_APPLICATION);
    return icon;
}

static int tray_call(DWORD msg, NOTIFYICONDATAW *nid) {
    HMODULE shell32 = GetModuleHandleA("shell32.dll");
    if(!shell32) shell32 = LoadLibraryA("shell32.dll");
    typedef BOOL (WINAPI *fn_shell_notify)(DWORD, PNOTIFYICONDATAW);
    fn_shell_notify fn = shell32 ? (fn_shell_notify)(void *)GetProcAddress(shell32, "Shell_NotifyIconW") : NULL;
    return (fn && fn(msg, nid)) ? 1 : 0;
}

int tg_desktop_tray_add(tg_window *w, const char *tooltip) {
    if(!w || !w->native) return 0;
    desktop_slot *slot = slot_for(w, 1);
    if(!slot) return 0;
    NOTIFYICONDATAW nid;
    memset(&nid, 0, sizeof nid);
    nid.cbSize = sizeof nid;
    nid.hWnd = (HWND)w->native;
    nid.uID = 1u;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.uCallbackMessage = TG_WM_TRAY;
    nid.hIcon = tray_icon_for_window(w);
    if(tooltip && *tooltip) {
        WCHAR wide[128];
        if(utf8_to_wide(tooltip, wide, 128)) {
            wcsncpy(nid.szTip, wide, 127);
            nid.szTip[127] = 0;
        }
    }
    int ok = tray_call(slot->tray_active ? NIM_MODIFY : NIM_ADD, &nid);
    if(ok) slot->tray_active = 1;
    return ok;
}

int tg_desktop_tray_update(tg_window *w, const char *tooltip) {
    return tg_desktop_tray_add(w, tooltip);
}

int tg_desktop_tray_remove(tg_window *w) {
    if(!w || !w->native) return 0;
    desktop_slot *slot = slot_for(w, 0);
    if(!slot || !slot->tray_active) return 1;
    NOTIFYICONDATAW nid;
    memset(&nid, 0, sizeof nid);
    nid.cbSize = sizeof nid;
    nid.hWnd = (HWND)w->native;
    nid.uID = 1u;
    (void)tray_call(NIM_DELETE, &nid);
    slot->tray_active = 0;
    return 1;
}

int tg_desktop_notify(tg_window *w, const char *title, const char *body) {
    if(!w || !w->native || !title || !body) return 0;
    desktop_slot *slot = slot_for(w, 1);
    if(!slot) return 0;
    if(!slot->tray_active) {
        if(!tg_desktop_tray_add(w, title)) return 0;
    }
    NOTIFYICONDATAW nid;
    memset(&nid, 0, sizeof nid);
    nid.cbSize = sizeof nid;
    nid.hWnd = (HWND)w->native;
    nid.uID = 1u;
    nid.uFlags = NIF_INFO;
    nid.dwInfoFlags = NIIF_INFO;
    WCHAR wtitle[64], wbody[256];
    if(utf8_to_wide(title, wtitle, 64)) { wcsncpy(nid.szInfoTitle, wtitle, 63); nid.szInfoTitle[63] = 0; }
    if(utf8_to_wide(body, wbody, 256)) { wcsncpy(nid.szInfo, wbody, 255); nid.szInfo[255] = 0; }
    return tray_call(NIM_MODIFY, &nid);
}

void tg_desktop_window_cleanup(tg_window *w) {
    desktop_slot *slot = slot_for(w, 0);
    if(!slot) return;
    if(slot->tray_active && w && w->native) (void)tg_desktop_tray_remove(w);
    free(slot->drop_files);
    memset(slot, 0, sizeof *slot);
}

int tg_desktop_win_message(tg_window *w, HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, LRESULT *out_result) {
    (void)hwnd;
    if(!w) return 0;
    if(msg == WM_DROPFILES) {
        HDROP drop = (HDROP)wp;
        HMODULE shell32 = GetModuleHandleA("shell32.dll");
        typedef UINT (WINAPI *fn_query_file_w)(HDROP, UINT, LPWSTR, UINT);
        typedef void (WINAPI *fn_drag_finish)(HDROP);
        fn_query_file_w qfn = shell32 ? (fn_query_file_w)(void *)GetProcAddress(shell32, "DragQueryFileW") : NULL;
        fn_drag_finish ffn = shell32 ? (fn_drag_finish)(void *)GetProcAddress(shell32, "DragFinish") : NULL;
        if(qfn && ffn) {
            UINT count = qfn(drop, 0xFFFFFFFFu, NULL, 0);
            size_t cap = 65536u;
            char *list = (char *)calloc(1, cap);
            if(list) {
                WCHAR wpath[4096];
                char upath[8192];
                for(UINT k = 0; k < count && k < 512u; k++) {
                    if(qfn(drop, k, wpath, 4096) > 0 && wide_to_utf8(wpath, upath, (int)sizeof upath)) {
                        (void)tg_list_append(list, cap, upath);
                    }
                }
                tg_desktop_drop_set_files(w, list);
                free(list);
                if(w->interp) {
                    tg_ui *u = tg_interp_ui(w->interp);
                    if(u) (void)tg_ui_post(u, (tg_event){tg_virtual_event("DropFiles"), w->root, (int)count, 0, 0});
                }
            }
            ffn(drop);
        }
        if(out_result) *out_result = 0;
        return 1;
    }
    if(msg == TG_WM_TRAY) {
        UINT ev = (UINT)LOWORD(lp);
        if(w->interp) {
            tg_ui *u = tg_interp_ui(w->interp);
            if(u) {
                if(ev == WM_LBUTTONUP || ev == WM_LBUTTONDBLCLK) {
                    (void)tg_ui_post(u, (tg_event){tg_virtual_event("TrayClick"), w->root, 1, ev == WM_LBUTTONDBLCLK ? 2 : 1, 0});
                } else if(ev == WM_RBUTTONUP || ev == WM_CONTEXTMENU) {
                    (void)tg_ui_post(u, (tg_event){tg_virtual_event("TrayMenu"), w->root, 3, 0, 0});
                }
            }
        }
        if(out_result) *out_result = 0;
        return 1;
    }
    return 0;
}

/* ---- Rich Clipboard (Image CF_DIB, Files CF_HDROP, HTML Format) ---- */

static UINT html_clipboard_format(void) {
    static UINT fmt = 0;
    if(!fmt) fmt = RegisterClipboardFormatA("HTML Format");
    return fmt;
}

int tg_desktop_clipboard_formats(char *out, size_t cap) {
    if(!out || !cap) return 0;
    out[0] = 0;
    if(IsClipboardFormatAvailable(CF_UNICODETEXT) || IsClipboardFormatAvailable(CF_TEXT)) {
        (void)tg_list_append(out, cap, "text");
    }
    if(IsClipboardFormatAvailable(CF_DIB)) {
        (void)tg_list_append(out, cap, "image");
    }
    if(IsClipboardFormatAvailable(CF_HDROP)) {
        (void)tg_list_append(out, cap, "files");
    }
    UINT html_fmt = html_clipboard_format();
    if(html_fmt && IsClipboardFormatAvailable(html_fmt)) {
        (void)tg_list_append(out, cap, "html");
    }
    return 1;
}

int tg_desktop_clipboard_put_image(const tg_photo *photo) {
    if(!photo) return 0;
    int w = tg_photo_width(photo), h = tg_photo_height(photo);
    const unsigned char *src = tg_photo_pixels((tg_photo *)photo);
    if(w <= 0 || h <= 0 || !src) return 0;
    size_t img_bytes = (size_t)w * (size_t)h * 4u;
    size_t total = sizeof(BITMAPINFOHEADER) + img_bytes;
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, total);
    if(!mem) return 0;
    unsigned char *dst = (unsigned char *)GlobalLock(mem);
    if(!dst) { GlobalFree(mem); return 0; }
    BITMAPINFOHEADER *bh = (BITMAPINFOHEADER *)dst;
    memset(bh, 0, sizeof *bh);
    bh->biSize = sizeof *bh;
    bh->biWidth = w;
    bh->biHeight = h; /* Bottom-up DIB for maximum Windows app compatibility. */
    bh->biPlanes = 1;
    bh->biBitCount = 32;
    bh->biCompression = BI_RGB;
    bh->biSizeImage = (DWORD)img_bytes;
    unsigned char *pix = dst + sizeof *bh;
    for(int y = 0; y < h; y++) {
        const unsigned char *srow = src + (size_t)(h - 1 - y) * (size_t)w * 4u;
        unsigned char *drow = pix + (size_t)y * (size_t)w * 4u;
        for(int x = 0; x < w; x++) {
            drow[x * 4 + 0] = srow[x * 4 + 2];
            drow[x * 4 + 1] = srow[x * 4 + 1];
            drow[x * 4 + 2] = srow[x * 4 + 0];
            drow[x * 4 + 3] = srow[x * 4 + 3];
        }
    }
    GlobalUnlock(mem);
    if(!OpenClipboard(NULL)) { GlobalFree(mem); return 0; }
    EmptyClipboard();
    if(!SetClipboardData(CF_DIB, mem)) { CloseClipboard(); GlobalFree(mem); return 0; }
    CloseClipboard();
    return 1;
}

int tg_desktop_clipboard_get_image(tg_photo *photo) {
    if(!photo || !IsClipboardFormatAvailable(CF_DIB)) return 0;
    if(!OpenClipboard(NULL)) return 0;
    HANDLE h = GetClipboardData(CF_DIB);
    if(!h) { CloseClipboard(); return 0; }
    const unsigned char *raw = (const unsigned char *)GlobalLock(h);
    if(!raw) { CloseClipboard(); return 0; }
    const BITMAPINFOHEADER *bh = (const BITMAPINFOHEADER *)raw;
    int w = (int)bh->biWidth;
    int top_down = bh->biHeight < 0;
    int hh = top_down ? -(int)bh->biHeight : (int)bh->biHeight;
    int ok = 0;
    if(bh->biSize >= sizeof(BITMAPINFOHEADER) && w > 0 && hh > 0 && w <= 8192 && hh <= 8192 &&
       bh->biCompression == BI_RGB && (bh->biBitCount == 32 || bh->biBitCount == 24)) {
        size_t bpp = (size_t)(bh->biBitCount / 8);
        size_t src_stride = (((size_t)w * bpp) + 3u) & ~3u;
        const unsigned char *src = raw + bh->biSize;
        unsigned char *rgba = (unsigned char *)malloc((size_t)w * (size_t)hh * 4u);
        if(rgba) {
            for(int y = 0; y < hh; y++) {
                int sy = top_down ? y : (hh - 1 - y);
                const unsigned char *srow = src + (size_t)sy * src_stride;
                unsigned char *drow = rgba + (size_t)y * (size_t)w * 4u;
                for(int x = 0; x < w; x++) {
                    drow[x * 4 + 0] = srow[(size_t)x * bpp + 2];
                    drow[x * 4 + 1] = srow[(size_t)x * bpp + 1];
                    drow[x * 4 + 2] = srow[(size_t)x * bpp + 0];
                    drow[x * 4 + 3] = bpp == 4 ? srow[(size_t)x * bpp + 3] : 255u;
                }
            }
            const int offs[4] = {0, 1, 2, 3};
            if(tg_photo_resize(photo, w, hh) == TG_OK &&
               tg_photo_put_block(photo, rgba, w * 4, 4, offs, 0, 0, w, hh, 1) == TG_OK) {
                ok = 1;
            }
            free(rgba);
        }
    }
    GlobalUnlock(h);
    CloseClipboard();
    return ok;
}

int tg_desktop_clipboard_get_files(char *out, size_t cap) {
    if(!out || !cap) return 0;
    out[0] = 0;
    if(!IsClipboardFormatAvailable(CF_HDROP)) return 0;
    HMODULE shell32 = GetModuleHandleA("shell32.dll");
    if(!shell32) shell32 = LoadLibraryA("shell32.dll");
    typedef UINT (WINAPI *fn_query_file_w)(HDROP, UINT, LPWSTR, UINT);
    fn_query_file_w qfn = shell32 ? (fn_query_file_w)(void *)GetProcAddress(shell32, "DragQueryFileW") : NULL;
    if(!qfn || !OpenClipboard(NULL)) return 0;
    HDROP drop = (HDROP)GetClipboardData(CF_HDROP);
    int ok = 0;
    if(drop) {
        UINT count = qfn(drop, 0xFFFFFFFFu, NULL, 0);
        WCHAR wpath[4096];
        char upath[8192];
        for(UINT k = 0; k < count && k < 512u; k++) {
            if(qfn(drop, k, wpath, 4096) > 0 && wide_to_utf8(wpath, upath, (int)sizeof upath)) {
                (void)tg_list_append(out, cap, upath);
            }
        }
        ok = 1;
    }
    CloseClipboard();
    return ok;
}

int tg_desktop_clipboard_put_html(const char *html) {
    if(!html) return 0;
    UINT fmt = html_clipboard_format();
    if(!fmt) return 0;
    const char *prefix = "<html><body><!--StartFragment-->";
    const char *suffix = "<!--EndFragment--></body></html>";
    size_t hlen = strlen(html);
    size_t header_len = 105; /* Fixed-width CF_HTML header */
    size_t start_html = header_len;
    size_t start_frag = start_html + strlen(prefix);
    size_t end_frag = start_frag + hlen;
    size_t end_html = end_frag + strlen(suffix);
    size_t total = end_html + 1u;
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, total);
    if(!mem) return 0;
    char *dst = (char *)GlobalLock(mem);
    if(!dst) { GlobalFree(mem); return 0; }
    snprintf(dst, total,
             "Version:0.9\r\nStartHTML:%010zu\r\nEndHTML:%010zu\r\nStartFragment:%010zu\r\nEndFragment:%010zu\r\n%s%s%s",
             start_html, end_html, start_frag, end_frag, prefix, html, suffix);
    GlobalUnlock(mem);
    if(!OpenClipboard(NULL)) { GlobalFree(mem); return 0; }
    EmptyClipboard();
    if(!SetClipboardData(fmt, mem)) { CloseClipboard(); GlobalFree(mem); return 0; }
    CloseClipboard();
    return 1;
}

int tg_desktop_clipboard_get_html(char *out, size_t cap) {
    if(!out || !cap) return 0;
    out[0] = 0;
    UINT fmt = html_clipboard_format();
    if(!fmt || !IsClipboardFormatAvailable(fmt) || !OpenClipboard(NULL)) return 0;
    HANDLE h = GetClipboardData(fmt);
    int ok = 0;
    if(h) {
        const char *raw = (const char *)GlobalLock(h);
        if(raw) {
            const char *start = strstr(raw, "<!--StartFragment-->");
            const char *end = start ? strstr(start, "<!--EndFragment-->") : NULL;
            if(start && end && end > start + 20) {
                start += 20;
                size_t len = (size_t)(end - start);
                if(len >= cap) len = cap - 1u;
                memcpy(out, start, len);
                out[len] = 0;
                ok = 1;
            } else {
                size_t len = strlen(raw);
                if(len >= cap) len = cap - 1u;
                memcpy(out, raw, len);
                out[len] = 0;
                ok = 1;
            }
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return ok;
}

/* ---- Modern Vista+ COM IFileOpenDialog / IFileSaveDialog (Zero static deps) ---- */

#ifndef TKGPU_LEGACY_WINDOWS
typedef struct tg_shell_item tg_shell_item;
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(tg_shell_item *, REFIID, void **);
    ULONG   (STDMETHODCALLTYPE *AddRef)(tg_shell_item *);
    ULONG   (STDMETHODCALLTYPE *Release)(tg_shell_item *);
    HRESULT (STDMETHODCALLTYPE *BindToHandler)(tg_shell_item *, void *, REFGUID, REFIID, void **);
    HRESULT (STDMETHODCALLTYPE *GetParent)(tg_shell_item *, tg_shell_item **);
    HRESULT (STDMETHODCALLTYPE *GetDisplayName)(tg_shell_item *, DWORD, LPWSTR *);
    HRESULT (STDMETHODCALLTYPE *GetAttributes)(tg_shell_item *, DWORD, DWORD *);
    HRESULT (STDMETHODCALLTYPE *Compare)(tg_shell_item *, tg_shell_item *, DWORD, int *);
} tg_shell_item_vtbl;
struct tg_shell_item { const tg_shell_item_vtbl *lpVtbl; };

typedef struct tg_file_dialog tg_file_dialog;
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(tg_file_dialog *, REFIID, void **);
    ULONG   (STDMETHODCALLTYPE *AddRef)(tg_file_dialog *);
    ULONG   (STDMETHODCALLTYPE *Release)(tg_file_dialog *);
    HRESULT (STDMETHODCALLTYPE *Show)(tg_file_dialog *, HWND);
    HRESULT (STDMETHODCALLTYPE *SetFileTypes)(tg_file_dialog *, UINT, const void *);
    HRESULT (STDMETHODCALLTYPE *SetFileTypeIndex)(tg_file_dialog *, UINT);
    HRESULT (STDMETHODCALLTYPE *GetFileTypeIndex)(tg_file_dialog *, UINT *);
    HRESULT (STDMETHODCALLTYPE *Advise)(tg_file_dialog *, void *, DWORD *);
    HRESULT (STDMETHODCALLTYPE *Unadvise)(tg_file_dialog *, DWORD);
    HRESULT (STDMETHODCALLTYPE *SetOptions)(tg_file_dialog *, DWORD);
    HRESULT (STDMETHODCALLTYPE *GetOptions)(tg_file_dialog *, DWORD *);
    HRESULT (STDMETHODCALLTYPE *SetDefaultFolder)(tg_file_dialog *, tg_shell_item *);
    HRESULT (STDMETHODCALLTYPE *SetFolder)(tg_file_dialog *, tg_shell_item *);
    HRESULT (STDMETHODCALLTYPE *GetFolder)(tg_file_dialog *, tg_shell_item **);
    HRESULT (STDMETHODCALLTYPE *GetCurrentSelection)(tg_file_dialog *, tg_shell_item **);
    HRESULT (STDMETHODCALLTYPE *SetFileName)(tg_file_dialog *, LPCWSTR);
    HRESULT (STDMETHODCALLTYPE *GetFileName)(tg_file_dialog *, LPWSTR *);
    HRESULT (STDMETHODCALLTYPE *SetTitle)(tg_file_dialog *, LPCWSTR);
    HRESULT (STDMETHODCALLTYPE *SetOkButtonLabel)(tg_file_dialog *, LPCWSTR);
    HRESULT (STDMETHODCALLTYPE *SetFileNameLabel)(tg_file_dialog *, LPCWSTR);
    HRESULT (STDMETHODCALLTYPE *GetResult)(tg_file_dialog *, tg_shell_item **);
} tg_file_dialog_vtbl;
struct tg_file_dialog { const tg_file_dialog_vtbl *lpVtbl; };

static const GUID tg_clsid_file_open  = {0xDC1C5A9C,0xE88A,0x4dde,{0xA5,0xA1,0x60,0xF8,0x2A,0x20,0xAE,0xF7}};
static const GUID tg_clsid_file_save  = {0xC0B4E2F3,0xBA21,0x4773,{0x8D,0xBA,0x33,0x5E,0xC9,0x46,0xEB,0x8B}};
static const GUID tg_iid_file_dialog  = {0x42f85136,0xdb7e,0x439c,{0x85,0xf1,0xe4,0x07,0x5d,0x13,0x5f,0xc8}};
static const GUID tg_iid_shell_item   = {0x43826d1e,0xe718,0x42ee,{0xbc,0x55,0xa1,0xe2,0x61,0xc3,0x7b,0xfe}};

int tg_desktop_modern_file_dialog(void *owner_hwnd, int mode, const char *title,
                                  const char *initial_dir, const char *initial_file,
                                  char *out, size_t cap) {
    if(!out || !cap) return -1;
    out[0] = 0;
    HRESULT co_hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    int uninit = SUCCEEDED(co_hr);
    if(FAILED(co_hr) && co_hr != RPC_E_CHANGED_MODE) return -1;

    tg_file_dialog *dlg = NULL;
    const GUID *clsid = (mode == 1) ? &tg_clsid_file_save : &tg_clsid_file_open;
    HRESULT hr = CoCreateInstance(clsid, NULL, CLSCTX_INPROC_SERVER, &tg_iid_file_dialog, (void **)&dlg);
    if(FAILED(hr) || !dlg) {
        if(uninit) CoUninitialize();
        return -1;
    }

    DWORD opts = 0;
    if(SUCCEEDED(dlg->lpVtbl->GetOptions(dlg, &opts))) {
        opts |= 0x00000040u; /* FOS_FORCEFILESYSTEM */
        if(mode == 2) opts |= 0x00000020u; /* FOS_PICKFOLDERS */
        if(mode == 0) opts |= 0x00001000u; /* FOS_FILEMUSTEXIST */
        dlg->lpVtbl->SetOptions(dlg, opts);
    }

    WCHAR wbuf[4096];
    if(title && *title && utf8_to_wide(title, wbuf, 4096)) {
        dlg->lpVtbl->SetTitle(dlg, wbuf);
    }
    if(initial_file && *initial_file && utf8_to_wide(initial_file, wbuf, 4096)) {
        dlg->lpVtbl->SetFileName(dlg, wbuf);
    }
    if(initial_dir && *initial_dir && utf8_to_wide(initial_dir, wbuf, 4096)) {
        HMODULE shell32 = GetModuleHandleA("shell32.dll");
        typedef HRESULT (WINAPI *fn_create_item)(PCWSTR, void *, REFIID, void **);
        fn_create_item create_item = shell32 ? (fn_create_item)(void *)GetProcAddress(shell32, "SHCreateItemFromParsingName") : NULL;
        tg_shell_item *folder = NULL;
        if(create_item && SUCCEEDED(create_item(wbuf, NULL, &tg_iid_shell_item, (void **)&folder)) && folder) {
            dlg->lpVtbl->SetFolder(dlg, folder);
            folder->lpVtbl->Release(folder);
        }
    }

    hr = dlg->lpVtbl->Show(dlg, (HWND)owner_hwnd);
    int result = 0;
    if(SUCCEEDED(hr)) {
        tg_shell_item *item = NULL;
        if(SUCCEEDED(dlg->lpVtbl->GetResult(dlg, &item)) && item) {
            LPWSTR path = NULL;
            /* SIGDN_FILESYSPATH = 0x80058000 */
            if(SUCCEEDED(item->lpVtbl->GetDisplayName(item, 0x80058000u, &path)) && path) {
                if(wide_to_utf8(path, out, (int)cap)) result = 1;
                CoTaskMemFree(path);
            }
            item->lpVtbl->Release(item);
        }
    }
    dlg->lpVtbl->Release(dlg);
    if(uninit) CoUninitialize();
    return result;
}
#else
int tg_desktop_modern_file_dialog(void *owner_hwnd, int mode, const char *title,
                                  const char *initial_dir, const char *initial_file,
                                  char *out, size_t cap) {
    (void)owner_hwnd; (void)mode; (void)title; (void)initial_dir; (void)initial_file; (void)out; (void)cap;
    return -1;
}
#endif
