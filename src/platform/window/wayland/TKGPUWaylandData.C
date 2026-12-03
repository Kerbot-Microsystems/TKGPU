#define _POSIX_C_SOURCE 200809L
#include "TKGPUWaylandData.H"
#include "../../../core/TKGPUList.H"
#include "../../desktop/TKGPUDesktop.H"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct {
    struct wl_data_offer *offer;
    int has_utf8;
    int has_uri_list;
} wl_offer_meta;

static int hex_val(char c) {
    if(c >= '0' && c <= '9') return c - '0';
    if(c >= 'a' && c <= 'f') return c - 'a' + 10;
    if(c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static void decode_file_uri(const char *uri, char *out, size_t cap) {
    if(!strncmp(uri, "file://", 7)) uri += 7;
    size_t j = 0;
    while(*uri && j + 1 < cap) {
        if(*uri == '%' && uri[1] && uri[2]) {
            int hi = hex_val(uri[1]), lo = hex_val(uri[2]);
            if(hi >= 0 && lo >= 0) {
                out[j++] = (char)((hi << 4) | lo);
                uri += 3;
                continue;
            }
        }
        out[j++] = *uri++;
    }
    out[j] = 0;
}

static int read_offer_pipe(tg_wl_window *n, struct wl_data_offer *offer, const char *mime, char *out, size_t cap) {
    if(!n || !n->display || !offer || !mime || !out || cap < 2) return 0;
    int fds[2];
    if(pipe(fds) != 0) return 0;
    wl_data_offer_receive(offer, mime, fds[1]);
    close(fds[1]);
    wl_display_flush(n->display);

    int flags = fcntl(fds[0], F_GETFL, 0);
    if(flags >= 0) (void)fcntl(fds[0], F_SETFL, flags | O_NONBLOCK);

    size_t used = 0;
    for(int attempt = 0; attempt < 40 && used + 1 < cap; attempt++) {
        struct pollfd pfd = { fds[0], POLLIN, 0 };
        int pr = poll(&pfd, 1, 15);
        if(pr > 0 && (pfd.revents & POLLIN)) {
            ssize_t got = read(fds[0], out + used, cap - 1u - used);
            if(got > 0) used += (size_t)got;
            else if(got == 0) break;
        } else if(pr == 0) {
            if(used > 0) break;
            wl_display_dispatch_pending(n->display);
        } else {
            if(errno == EINTR) continue;
            break;
        }
    }
    close(fds[0]);
    out[used] = 0;
    return used > 0;
}

static void offer_mime(void *data, struct wl_data_offer *offer, const char *mime) {
    (void)offer;
    wl_offer_meta *m = (wl_offer_meta *)data;
    if(!m || !mime) return;
    if(!strcmp(mime, "text/plain;charset=utf-8") || !strcmp(mime, "UTF8_STRING") || !strcmp(mime, "text/plain")) {
        m->has_utf8 = 1;
    }
    if(!strcmp(mime, "text/uri-list")) {
        m->has_uri_list = 1;
    }
}

static void offer_source_actions(void *data, struct wl_data_offer *offer, uint32_t actions) {
    (void)data; (void)offer; (void)actions;
}

static void offer_action(void *data, struct wl_data_offer *offer, uint32_t dnd_action) {
    (void)data; (void)offer; (void)dnd_action;
}

static const struct wl_data_offer_listener g_offer_listener = {
    offer_mime,
    offer_source_actions,
    offer_action
};

static void device_data_offer(void *data, struct wl_data_device *dev, struct wl_data_offer *offer) {
    (void)data; (void)dev;
    if(!offer) return;
    wl_offer_meta *m = (wl_offer_meta *)calloc(1, sizeof *m);
    if(!m) return;
    m->offer = offer;
    wl_data_offer_add_listener(offer, &g_offer_listener, m);
    wl_proxy_set_user_data((struct wl_proxy *)offer, m);
}

static void free_offer(struct wl_data_offer *offer) {
    if(!offer) return;
    wl_offer_meta *m = (wl_offer_meta *)wl_proxy_get_user_data((struct wl_proxy *)offer);
    wl_data_offer_destroy(offer);
    free(m);
}

static void device_enter(void *data, struct wl_data_device *dev, uint32_t serial,
                         struct wl_surface *surface, wl_fixed_t x, wl_fixed_t y,
                         struct wl_data_offer *offer) {
    (void)dev; (void)x; (void)y;
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n) return;
    if(n->dnd_offer) { free_offer(n->dnd_offer); n->dnd_offer = NULL; }
    if(surface != n->surface || !offer) return;
    n->dnd_offer = offer;
    wl_offer_meta *m = (wl_offer_meta *)wl_proxy_get_user_data((struct wl_proxy *)offer);
    if(m && m->has_uri_list) {
        wl_data_offer_accept(offer, serial, "text/uri-list");
        if(wl_proxy_get_version((struct wl_proxy *)offer) >= WL_DATA_OFFER_SET_ACTIONS_SINCE_VERSION) {
            wl_data_offer_set_actions(offer, WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY, WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY);
        }
    } else {
        wl_data_offer_accept(offer, serial, NULL);
    }
}

static void device_leave(void *data, struct wl_data_device *dev) {
    (void)dev;
    tg_wl_window *n = (tg_wl_window *)data;
    if(n && n->dnd_offer) {
        free_offer(n->dnd_offer);
        n->dnd_offer = NULL;
    }
}

static void device_motion(void *data, struct wl_data_device *dev, uint32_t time, wl_fixed_t x, wl_fixed_t y) {
    (void)data; (void)dev; (void)time; (void)x; (void)y;
}

static void device_drop(void *data, struct wl_data_device *dev) {
    (void)dev;
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n || !n->dnd_offer || !n->owner) return;
    char *raw = (char *)calloc(1, 65536u);
    char *list = (char *)calloc(1, 65536u);
    if(raw && list && read_offer_pipe(n, n->dnd_offer, "text/uri-list", raw, 65536u)) {
        char *p = raw;
        int count = 0;
        while(*p) {
            char *eol = p;
            while(*eol && *eol != '\r' && *eol != '\n') eol++;
            char saved = *eol;
            *eol = 0;
            if(*p && *p != '#') {
                char decoded[4096];
                decode_file_uri(p, decoded, sizeof decoded);
                if(decoded[0] && tg_list_append(list, 65536u, decoded)) count++;
            }
            p = saved ? eol + 1 : eol;
            while(*p == '\r' || *p == '\n') p++;
        }
        if(count > 0) {
            tg_desktop_drop_set_files(n->owner, list);
            if(n->owner->interp) {
                tg_ui *u = tg_interp_ui(n->owner->interp);
                if(u) (void)tg_ui_post(u, (tg_event){tg_virtual_event("DropFiles"), n->owner->root, count, 0, 0});
            }
        }
    }
    free(raw);
    free(list);
    if(wl_proxy_get_version((struct wl_proxy *)n->dnd_offer) >= WL_DATA_OFFER_FINISH_SINCE_VERSION) {
        wl_data_offer_finish(n->dnd_offer);
    }
    free_offer(n->dnd_offer);
    n->dnd_offer = NULL;
}

static void device_selection(void *data, struct wl_data_device *dev, struct wl_data_offer *offer) {
    (void)dev;
    tg_wl_window *n = (tg_wl_window *)data;
    if(!n) return;
    if(n->selection_offer && n->selection_offer != offer) free_offer(n->selection_offer);
    n->selection_offer = offer;
}

static const struct wl_data_device_listener g_data_device_listener = {
    device_data_offer,
    device_enter,
    device_leave,
    device_motion,
    device_drop,
    device_selection
};

static void source_target(void *data, struct wl_data_source *src, const char *mime) { (void)data; (void)src; (void)mime; }
static void source_send(void *data, struct wl_data_source *src, const char *mime, int32_t fd) {
    (void)src; (void)mime;
    tg_wl_window *n = (tg_wl_window *)data;
    if(n && n->clip_text) {
        size_t len = strlen(n->clip_text);
        size_t off = 0;
        while(off < len) {
            ssize_t w = write(fd, n->clip_text + off, len - off);
            if(w <= 0) break;
            off += (size_t)w;
        }
    }
    close(fd);
}
static void source_cancelled(void *data, struct wl_data_source *src) {
    tg_wl_window *n = (tg_wl_window *)data;
    if(n && n->data_source == src) n->data_source = NULL;
    wl_data_source_destroy(src);
}
static void source_dnd_drop(void *data, struct wl_data_source *src) { (void)data; (void)src; }
static void source_dnd_finished(void *data, struct wl_data_source *src) { (void)data; (void)src; }
static void source_action(void *data, struct wl_data_source *src, uint32_t act) { (void)data; (void)src; (void)act; }

static const struct wl_data_source_listener g_data_source_listener = {
    source_target,
    source_send,
    source_cancelled,
    source_dnd_drop,
    source_dnd_finished,
    source_action
};

void tg_wl_data_bind_manager(tg_wl_window *n, struct wl_registry *registry, uint32_t name, uint32_t version) {
    if(!n || !registry || n->data_mgr) return;
    uint32_t v = version < 3 ? version : 3;
    n->data_mgr = (struct wl_data_device_manager *)wl_registry_bind(registry, name, &wl_data_device_manager_interface, v);
    tg_wl_data_attach_seat(n);
}

void tg_wl_data_attach_seat(tg_wl_window *n) {
    if(!n || !n->data_mgr || !n->seat || n->data_device) return;
    n->data_device = wl_data_device_manager_get_data_device(n->data_mgr, n->seat);
    if(n->data_device) wl_data_device_add_listener(n->data_device, &g_data_device_listener, n);
}

void tg_wl_data_destroy(tg_wl_window *n) {
    if(!n) return;
    if(n->dnd_offer) { free_offer(n->dnd_offer); n->dnd_offer = NULL; }
    if(n->selection_offer) { free_offer(n->selection_offer); n->selection_offer = NULL; }
    if(n->data_source) { wl_data_source_destroy(n->data_source); n->data_source = NULL; }
    if(n->data_device) { wl_data_device_destroy(n->data_device); n->data_device = NULL; }
    if(n->data_mgr) { wl_data_device_manager_destroy(n->data_mgr); n->data_mgr = NULL; }
    free(n->clip_text); n->clip_text = NULL;
}

int tg_wl_clipboard_put(tg_wl_window *n, const char *utf8) {
    if(!n || !n->data_mgr || !n->data_device || !utf8) return 0;
    size_t len = strlen(utf8);
    char *copy = (char *)malloc(len + 1u);
    if(!copy) return 0;
    memcpy(copy, utf8, len + 1u);
    free(n->clip_text);
    n->clip_text = copy;
    if(n->data_source) { wl_data_source_destroy(n->data_source); n->data_source = NULL; }
    n->data_source = wl_data_device_manager_create_data_source(n->data_mgr);
    if(!n->data_source) return 0;
    wl_data_source_add_listener(n->data_source, &g_data_source_listener, n);
    wl_data_source_offer(n->data_source, "text/plain;charset=utf-8");
    wl_data_source_offer(n->data_source, "UTF8_STRING");
    wl_data_source_offer(n->data_source, "text/plain");
    wl_data_device_set_selection(n->data_device, n->data_source, n->last_input_serial);
    wl_display_flush(n->display);
    return 1;
}

int tg_wl_clipboard_get(tg_wl_window *n, char *out, size_t cap) {
    if(!n || !out || !cap) return 0;
    if(n->selection_offer) {
        if(read_offer_pipe(n, n->selection_offer, "text/plain;charset=utf-8", out, cap)) return 1;
        if(read_offer_pipe(n, n->selection_offer, "text/plain", out, cap)) return 1;
    }
    if(n->clip_text) {
        size_t len = strlen(n->clip_text);
        if(len >= cap) len = cap - 1u;
        memcpy(out, n->clip_text, len);
        out[len] = 0;
        return 1;
    }
    return 0;
}
