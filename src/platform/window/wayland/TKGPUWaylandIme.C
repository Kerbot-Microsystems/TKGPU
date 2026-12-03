#include "TKGPUWaylandIme.H"
#include "TKGPUUtf8.H"
#include <stdlib.h>
#include <string.h>

#ifdef TKGPU_WL_HAVE_TEXT_INPUT
static void ti_enter(void *data, struct zwp_text_input_v3 *ti, struct wl_surface *surface) {
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n || surface != n->surface) return;
    zwp_text_input_v3_enable(ti);
    zwp_text_input_v3_commit(ti);
}

static void ti_leave(void *data, struct zwp_text_input_v3 *ti, struct wl_surface *surface) {
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n || surface != n->surface) return;
    zwp_text_input_v3_disable(ti);
    zwp_text_input_v3_commit(ti);
}

static void ti_preedit(void *data, struct zwp_text_input_v3 *ti, const char *text, int32_t begin, int32_t end) {
    (void)data; (void)ti; (void)text; (void)begin; (void)end;
}

static void ti_commit_string(void *data, struct zwp_text_input_v3 *ti, const char *text) {
    (void)ti;
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n) return;
    free(n->ime_commit);
    n->ime_commit = NULL;
    if(text && *text) {
        size_t len = strlen(text);
        n->ime_commit = (char *)malloc(len + 1u);
        if(n->ime_commit) memcpy(n->ime_commit, text, len + 1u);
    }
}

static void ti_delete_surrounding(void *data, struct zwp_text_input_v3 *ti, uint32_t before, uint32_t after) {
    (void)data; (void)ti; (void)before; (void)after;
}

static void ti_done(void *data, struct zwp_text_input_v3 *ti, uint32_t serial) {
    (void)ti; (void)serial;
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n || !n->ime_commit || !n->owner) return;
    size_t len = strlen(n->ime_commit), off = 0;
    while(off < len) {
        uint32_t scalar = 0; size_t used = 0;
        if(tg_utf8_decode((const unsigned char *)n->ime_commit + off, len - off, &scalar, &used) != TG_OK) break;
        if(scalar >= 32u && scalar != 127u && scalar <= 0x10ffffu) {
            tg_window_input(n->owner, TG_TEXT_INPUT, 0, 0, scalar);
        }
        off += used;
    }
    free(n->ime_commit);
    n->ime_commit = NULL;
}

static const struct zwp_text_input_v3_listener g_ti_listener = {
    ti_enter,
    ti_leave,
    ti_preedit,
    ti_commit_string,
    ti_delete_surrounding,
    ti_done
};

void tg_wl_ime_bind_manager(tg_wl_window *n, struct wl_registry *registry, uint32_t name, uint32_t version) {
    (void)version;
    if(!n || !registry || n->text_input_mgr) return;
    n->text_input_mgr = (struct zwp_text_input_manager_v3 *)wl_registry_bind(
        registry, name, &zwp_text_input_manager_v3_interface, 1);
    tg_wl_ime_attach_seat(n);
}

void tg_wl_ime_attach_seat(tg_wl_window *n) {
    if(!n || !n->text_input_mgr || !n->seat || n->text_input) return;
    n->text_input = zwp_text_input_manager_v3_get_text_input(n->text_input_mgr, n->seat);
    if(n->text_input) zwp_text_input_v3_add_listener(n->text_input, &g_ti_listener, n);
}

void tg_wl_ime_destroy(tg_wl_window *n) {
    if(!n) return;
    if(n->text_input) { zwp_text_input_v3_destroy(n->text_input); n->text_input = NULL; }
    if(n->text_input_mgr) { zwp_text_input_manager_v3_destroy(n->text_input_mgr); n->text_input_mgr = NULL; }
    free(n->ime_commit); n->ime_commit = NULL;
}
#else
void tg_wl_ime_bind_manager(tg_wl_window *n, struct wl_registry *registry, uint32_t name, uint32_t version) {
    (void)n; (void)registry; (void)name; (void)version;
}
void tg_wl_ime_attach_seat(tg_wl_window *n) { (void)n; }
void tg_wl_ime_destroy(tg_wl_window *n) { (void)n; }
#endif
