#define _POSIX_C_SOURCE 200809L
#include "TKGPUDesktop.H"
#include "../../core/TKGPUList.H"
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

enum { TG_DESKTOP_SLOTS = 32 };

typedef struct {
    tg_window *window;
    int drop_enabled;
    int tray_active;
    char *drop_files;
} desktop_slot;

static desktop_slot g_slots[TG_DESKTOP_SLOTS];
static unsigned char *g_clip_rgba = NULL;
static int g_clip_w = 0, g_clip_h = 0;
static char *g_clip_html = NULL;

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

int tg_desktop_drop_enable(tg_window *w, int enabled) {
    desktop_slot *slot = slot_for(w, 1);
    if(!slot) return 0;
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

int tg_desktop_tray_add(tg_window *w, const char *tooltip) {
    (void)tooltip;
    desktop_slot *slot = slot_for(w, 1);
    if(!slot) return 0;
    slot->tray_active = 1;
    return 1;
}

int tg_desktop_tray_update(tg_window *w, const char *tooltip) {
    return tg_desktop_tray_add(w, tooltip);
}

int tg_desktop_tray_remove(tg_window *w) {
    desktop_slot *slot = slot_for(w, 0);
    if(slot) slot->tray_active = 0;
    return 1;
}

int tg_desktop_notify(tg_window *w, const char *title, const char *body) {
    (void)w;
    if(!title || !body) return 0;
    pid_t pid = fork();
    if(pid == 0) {
#ifdef __APPLE__
        char *argv[] = {(char *)"osascript", (char *)"-e", (char *)"on run argv\ndisplay notification (item 2 of argv) with title (item 1 of argv)\nend run", (char *)title, (char *)body, NULL};
        execvp("osascript", argv);
#else
        char *argv[] = {(char *)"notify-send", (char *)"--", (char *)title, (char *)body, NULL};
        execvp("notify-send", argv);
#endif
        _exit(127);
    }
    if(pid < 0) return 0;
    int status = 0;
    (void)waitpid(pid, &status, 0);
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

int tg_desktop_clipboard_formats(char *out, size_t cap) {
    if(!out || !cap) return 0;
    out[0] = 0;
    if(g_clip_rgba && g_clip_w > 0 && g_clip_h > 0) (void)tg_list_append(out, cap, "image");
    if(g_clip_html && g_clip_html[0]) (void)tg_list_append(out, cap, "html");
    return 1;
}

int tg_desktop_clipboard_put_image(const tg_photo *photo) {
    if(!photo) return 0;
    int w = tg_photo_width(photo), h = tg_photo_height(photo);
    const unsigned char *src = tg_photo_pixels((tg_photo *)photo);
    if(w <= 0 || h <= 0 || !src) return 0;
    size_t bytes = (size_t)w * (size_t)h * 4u;
    unsigned char *copy = (unsigned char *)malloc(bytes);
    if(!copy) return 0;
    memcpy(copy, src, bytes);
    free(g_clip_rgba);
    g_clip_rgba = copy;
    g_clip_w = w;
    g_clip_h = h;
    return 1;
}

int tg_desktop_clipboard_get_image(tg_photo *photo) {
    if(!photo || !g_clip_rgba || g_clip_w <= 0 || g_clip_h <= 0) return 0;
    if(tg_photo_resize(photo, g_clip_w, g_clip_h) != TG_OK) return 0;
    const int offs[4] = {0, 1, 2, 3};
    return tg_photo_put_block(photo, g_clip_rgba, g_clip_w * 4, 4, offs, 0, 0, g_clip_w, g_clip_h, 1) == TG_OK;
}

int tg_desktop_clipboard_get_files(char *out, size_t cap) {
    if(!out || !cap) return 0;
    out[0] = 0;
    return 0;
}

int tg_desktop_clipboard_put_html(const char *html) {
    if(!html) return 0;
    size_t len = strlen(html);
    char *copy = (char *)malloc(len + 1u);
    if(!copy) return 0;
    memcpy(copy, html, len + 1u);
    free(g_clip_html);
    g_clip_html = copy;
    return 1;
}

int tg_desktop_clipboard_get_html(char *out, size_t cap) {
    if(!out || !cap || !g_clip_html) return 0;
    size_t len = strlen(g_clip_html);
    if(len >= cap) len = cap - 1u;
    memcpy(out, g_clip_html, len);
    out[len] = 0;
    return 1;
}

int tg_desktop_modern_file_dialog(void *owner_hwnd, int mode, const char *title,
                                  const char *initial_dir, const char *initial_file,
                                  char *out, size_t cap) {
    (void)owner_hwnd; (void)mode; (void)title; (void)initial_dir; (void)initial_file; (void)out; (void)cap;
    return -1;
}

void tg_desktop_window_cleanup(tg_window *w) {
    desktop_slot *slot = slot_for(w, 0);
    if(!slot) return;
    free(slot->drop_files);
    memset(slot, 0, sizeof *slot);
}
