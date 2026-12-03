#include "TKGPUDesktopCommand.H"
#include "TKGPUWindow.H"
#include "../../core/TKGPUCoreInternal.H"
#include "../../platform/desktop/TKGPUDesktop.H"
#include "../../widgets/image/TKGPUImageRegistry.H"
#ifdef _WIN32
#include "../../platform/window/win32/TKGPUWinBackdrop.H"
#endif
#include <stdlib.h>
#include <string.h>

static int parse_bool(const char *s, int *v) {
    if(!strcmp(s, "1") || !strcmp(s, "true") || !strcmp(s, "yes") || !strcmp(s, "on")) { *v = 1; return 1; }
    if(!strcmp(s, "0") || !strcmp(s, "false") || !strcmp(s, "no") || !strcmp(s, "off")) { *v = 0; return 1; }
    return 0;
}

int tg_desktop_command(Tcl_Interp *i, size_t n, char **a) {
    if(!strcmp(a[0], "tkgpu::backdrop") || !strcmp(a[0], "tkgpu::darkmode") || !strcmp(a[0], "tkgpu::corners")) {
        tg_window *w = Tk_MainWindow(i);
        size_t idx = 1;
        if(n >= 3 && a[1][0] == '.') {
            w = tg_window_for_widget(i, a[1]);
            idx = 2;
        }
        if(!w || idx + 1 != n) return tg_set_result(i, "invalid window effect arguments", TG_ERROR);
#ifdef _WIN32
        int ok = 0;
        if(!strcmp(a[0], "tkgpu::backdrop")) ok = tg_win_set_backdrop((HWND)w->native, a[idx]);
        else if(!strcmp(a[0], "tkgpu::corners")) ok = tg_win_set_corner_preference((HWND)w->native, a[idx]);
        else {
            int on = 0;
            if(!parse_bool(a[idx], &on)) return tg_set_result(i, "invalid boolean for darkmode", TG_ERROR);
            ok = tg_win_set_dark_mode((HWND)w->native, on);
        }
        return tg_set_result(i, ok ? "1" : "0", TG_OK);
#else
        return tg_set_result(i, "0", TG_OK);
#endif
    }

    if(!strcmp(a[0], "tkgpu::drop")) {
        if(n < 2) return tg_set_result(i, "usage: tkgpu::drop enable|files ?win? ?0|1?", TG_ERROR);
        tg_window *w = Tk_MainWindow(i);
        if(!strcmp(a[1], "enable")) {
            size_t idx = 2;
            if(n == 4 && a[2][0] == '.') { w = tg_window_for_widget(i, a[2]); idx = 3; }
            int on = 0;
            if(!w || idx + 1 != n || !parse_bool(a[idx], &on)) return tg_set_result(i, "invalid tkgpu::drop enable", TG_ERROR);
            return tg_set_result(i, tg_desktop_drop_enable(w, on) ? "1" : "0", TG_OK);
        }
        if(!strcmp(a[1], "files")) {
            if(n == 3 && a[2][0] == '.') w = tg_window_for_widget(i, a[2]);
            else if(n != 2) return tg_set_result(i, "invalid tkgpu::drop files", TG_ERROR);
            if(!w) return tg_set_result(i, "unknown window", TG_ERROR);
            char *buf = (char *)calloc(1, 65536u);
            if(!buf) return tg_set_result(i, "out of memory", TG_ERROR);
            (void)tg_desktop_drop_get_files(w, buf, 65536u);
            int rc = tg_set_result(i, buf, TG_OK);
            free(buf);
            return rc;
        }
        if(!strcmp(a[1], "simulate")) {
            size_t idx = 2;
            if(n == 4 && a[2][0] == '.') { w = tg_window_for_widget(i, a[2]); idx = 3; }
            if(!w || idx + 1 != n) return tg_set_result(i, "invalid tkgpu::drop simulate", TG_ERROR);
            tg_desktop_drop_set_files(w, a[idx]);
            tg_ui *u = tg_interp_ui(i);
            if(u) (void)tg_ui_post(u, (tg_event){tg_virtual_event("DropFiles"), w->root, 1, 0, 0});
            return tg_set_result(i, "", TG_OK);
        }
        return tg_set_result(i, "unknown tkgpu::drop subcommand", TG_ERROR);
    }

    if(!strcmp(a[0], "tkgpu::tray")) {
        if(n < 2) return tg_set_result(i, "usage: tkgpu::tray add|update|remove|notify ...", TG_ERROR);
        tg_window *w = Tk_MainWindow(i);
        size_t idx = 2;
        if(n >= 3 && a[2][0] == '.') { w = tg_window_for_widget(i, a[2]); idx = 3; }
        if(!w) return tg_set_result(i, "unknown window", TG_ERROR);
        if(!strcmp(a[1], "add")) {
            const char *tip = idx < n ? a[idx] : w->title;
            return tg_set_result(i, tg_desktop_tray_add(w, tip) ? "1" : "0", TG_OK);
        }
        if(!strcmp(a[1], "update") && idx < n) {
            return tg_set_result(i, tg_desktop_tray_update(w, a[idx]) ? "1" : "0", TG_OK);
        }
        if(!strcmp(a[1], "remove")) {
            return tg_set_result(i, tg_desktop_tray_remove(w) ? "1" : "0", TG_OK);
        }
        if(!strcmp(a[1], "notify") && idx + 1 < n) {
            return tg_set_result(i, tg_desktop_notify(w, a[idx], a[idx + 1]) ? "1" : "0", TG_OK);
        }
        return tg_set_result(i, "invalid tkgpu::tray arguments", TG_ERROR);
    }

    if(!strcmp(a[0], "tkgpu::notify")) {
        tg_window *w = Tk_MainWindow(i);
        if(!w || n != 3) return tg_set_result(i, "usage: tkgpu::notify <title> <body>", TG_ERROR);
        return tg_set_result(i, tg_desktop_notify(w, a[1], a[2]) ? "1" : "0", TG_OK);
    }

    if(!strcmp(a[0], "tkgpu::clipboard")) {
        if(n < 2) return tg_set_result(i, "usage: tkgpu::clipboard formats|put_image|get_image|get_files|put_html|get_html", TG_ERROR);
        if(!strcmp(a[1], "formats") && n == 2) {
            char buf[256];
            if(!tg_desktop_clipboard_formats(buf, sizeof buf)) return tg_set_result(i, "", TG_OK);
            return tg_set_result(i, buf, TG_OK);
        }
        if((!strcmp(a[1], "put_image") || !strcmp(a[1], "get_image")) && n == 3) {
            tg_ui *u = tg_interp_ui(i);
            const tg_image_slot *slot = u ? tg_image_find(u, a[2]) : NULL;
            if(!slot || !slot->photo) return tg_set_result(i, "unknown photo image", TG_ERROR);
            int ok = !strcmp(a[1], "put_image") ?
                tg_desktop_clipboard_put_image(slot->photo) :
                tg_desktop_clipboard_get_image(slot->photo);
            if(ok && !strcmp(a[1], "get_image") && i->tk_invalidate && i->tk_host) i->tk_invalidate(i->tk_host);
            return tg_set_result(i, ok ? "1" : "0", TG_OK);
        }
        if(!strcmp(a[1], "get_files") && n == 2) {
            char *buf = (char *)calloc(1, 65536u);
            if(!buf) return tg_set_result(i, "out of memory", TG_ERROR);
            (void)tg_desktop_clipboard_get_files(buf, 65536u);
            int rc = tg_set_result(i, buf, TG_OK);
            free(buf);
            return rc;
        }
        if(!strcmp(a[1], "put_html") && n == 3) {
            return tg_set_result(i, tg_desktop_clipboard_put_html(a[2]) ? "1" : "0", TG_OK);
        }
        if(!strcmp(a[1], "get_html") && n == 2) {
            char *buf = (char *)calloc(1, 65536u);
            if(!buf) return tg_set_result(i, "out of memory", TG_ERROR);
            int ok = tg_desktop_clipboard_get_html(buf, 65536u);
            int rc = tg_set_result(i, ok ? buf : "", TG_OK);
            free(buf);
            return rc;
        }
        return tg_set_result(i, "unsupported tkgpu::clipboard subcommand", TG_ERROR);
    }

    return -1;
}
