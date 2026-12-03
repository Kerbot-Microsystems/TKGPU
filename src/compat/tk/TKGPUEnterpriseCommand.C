#include "TKGPUEnterpriseCommand.H"
#include "TKGPUWindow.H"
#include "../../core/TKGPUCoreInternal.H"
#include "../../platform/enterprise/TKGPUA11y.H"
#include "../../platform/enterprise/TKGPUVideoSurface.H"
#include "../../platform/enterprise/TKGPUWebView.H"
#include "../../widgets/image/TKGPUImageRegistry.H"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void tg_enterprise_cleanup_interp(Tcl_Interp *i) {
    tg_a11y_cleanup_interp(i);
    tg_webview_cleanup_interp(i);
}

int tg_enterprise_command(Tcl_Interp *i, size_t n, char **a) {
    if(!strcmp(a[0], "tkgpu::a11y")) {
        if(n < 2) return tg_set_result(i, "usage: tkgpu::a11y status|set_name|set_role|get|announce ...", TG_ERROR);
        if(!strcmp(a[1], "status") && n == 2) {
            return tg_set_result(i, tg_a11y_backend_name(), TG_OK);
        }
        if(!strcmp(a[1], "set_name") && n == 4) {
            return tg_a11y_set_name(i, a[2], a[3]) ? tg_set_result(i, "", TG_OK) : tg_set_result(i, "a11y set_name failed", TG_ERROR);
        }
        if(!strcmp(a[1], "set_role") && n == 4) {
            return tg_a11y_set_role(i, a[2], a[3]) ? tg_set_result(i, "", TG_OK) : tg_set_result(i, "a11y set_role failed", TG_ERROR);
        }
        if(!strcmp(a[1], "get") && n == 3) {
            char buf[768];
            if(!tg_a11y_get_info(i, a[2], buf, sizeof buf)) return tg_set_result(i, "unknown widget for a11y get", TG_ERROR);
            return tg_set_result(i, buf, TG_OK);
        }
        if(!strcmp(a[1], "tree") && (n == 2 || n == 3)) {
            char *buf = (char *)calloc(1, 32768u);
            if(!buf) return tg_set_result(i, "out of memory", TG_ERROR);
            int ok = tg_a11y_dump_tree(i, n == 3 ? a[2] : ".", buf, 32768u);
            int rc = ok ? tg_set_result(i, buf, TG_OK) : tg_set_result(i, "a11y tree failed", TG_ERROR);
            free(buf);
            return rc;
        }
        if(!strcmp(a[1], "announce") && n == 3) {
            tg_window *w = Tk_MainWindow(i);
            return tg_a11y_announce(w, a[2]) ? tg_set_result(i, "", TG_OK) : tg_set_result(i, "a11y announce failed", TG_ERROR);
        }
        return tg_set_result(i, "unsupported tkgpu::a11y subcommand", TG_ERROR);
    }

    if(!strcmp(a[0], "tkgpu::video")) {
        if(n < 2) return tg_set_result(i, "usage: tkgpu::video test_pattern|stats ...", TG_ERROR);
        if(!strcmp(a[1], "stats") && n == 2) {
            tg_video_stats st;
            tg_video_get_stats(&st);
            char buf[128];
            snprintf(buf, sizeof buf, "frames %" PRIu64 " bytes %" PRIu64, st.frames, st.bytes);
            return tg_set_result(i, buf, TG_OK);
        }
        if(!strcmp(a[1], "test_pattern") && (n == 5 || n == 6)) {
            tg_ui *u = tg_interp_ui(i);
            const tg_image_slot *slot = u ? tg_image_find(u, a[2]) : NULL;
            if(!slot || !slot->photo) return tg_set_result(i, "unknown photo image", TG_ERROR);
            int w = atoi(a[3]), h = atoi(a[4]);
            unsigned frame = n == 6 ? (unsigned)strtoul(a[5], NULL, 10) : 0u;
            if(tg_video_push_test_nv12(slot->photo, w, h, frame) != TG_OK) {
                return tg_set_result(i, "video test_pattern failed", TG_ERROR);
            }
            if(i->tk_invalidate && i->tk_host) i->tk_invalidate(i->tk_host);
            return tg_set_result(i, "", TG_OK);
        }
        return tg_set_result(i, "unsupported tkgpu::video subcommand", TG_ERROR);
    }

    if(!strcmp(a[0], "tkgpu::webview")) {
        if(n < 2) return tg_set_result(i, "usage: tkgpu::webview probe|attach|detach|navigate|set_html|eval|status ...", TG_ERROR);
        if(!strcmp(a[1], "probe") && n == 2) {
            return tg_set_result(i, tg_webview_probe(), TG_OK);
        }
        if(!strcmp(a[1], "attach") && n == 3) {
            return tg_webview_attach(i, a[2]) ? tg_set_result(i, "1", TG_OK) : tg_set_result(i, "webview attach failed", TG_ERROR);
        }
        if(!strcmp(a[1], "detach") && n == 3) {
            return tg_webview_detach(i, a[2]) ? tg_set_result(i, "", TG_OK) : tg_set_result(i, "webview not attached", TG_ERROR);
        }
        if(!strcmp(a[1], "navigate") && n == 4) {
            return tg_webview_navigate(i, a[2], a[3]) ? tg_set_result(i, "", TG_OK) : tg_set_result(i, "webview navigate failed", TG_ERROR);
        }
        if(!strcmp(a[1], "set_html") && n == 4) {
            return tg_webview_set_html(i, a[2], a[3]) ? tg_set_result(i, "", TG_OK) : tg_set_result(i, "webview set_html failed", TG_ERROR);
        }
        if(!strcmp(a[1], "eval") && n == 4) {
            return tg_set_result(i, tg_webview_eval(i, a[2], a[3]) ? "1" : "0", TG_OK);
        }
        if(!strcmp(a[1], "post_message") && n == 4) {
            return tg_webview_post_message(i, a[2], a[3]) ? tg_set_result(i, "1", TG_OK) : tg_set_result(i, "webview post_message failed", TG_ERROR);
        }
        if(!strcmp(a[1], "inject_message") && n == 4) {
            return tg_webview_inject_message(i, a[2], a[3]) ? tg_set_result(i, "1", TG_OK) : tg_set_result(i, "webview inject_message failed", TG_ERROR);
        }
        if(!strcmp(a[1], "pop_message") && n == 3) {
            char *buf = (char *)calloc(1, 65536u);
            if(!buf) return tg_set_result(i, "out of memory", TG_ERROR);
            int ok = tg_webview_pop_message(i, a[2], buf, 65536u);
            int rc = tg_set_result(i, ok ? buf : "", TG_OK);
            free(buf);
            return rc;
        }
        if(!strcmp(a[1], "status") && n == 3) {
            char buf[1536];
            if(!tg_webview_status(i, a[2], buf, sizeof buf)) return tg_set_result(i, "webview status failed", TG_ERROR);
            return tg_set_result(i, buf, TG_OK);
        }
        return tg_set_result(i, "unsupported tkgpu::webview subcommand", TG_ERROR);
    }

    return -1;
}
