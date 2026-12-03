#include "TKGPUScene3DCommand.H"
#include "TKGPUWindow.H"
#include "../../core/TKGPUCoreInternal.H"
#include "../../core/TKGPUList.H"
#include "../../render/scene3d/TKGPUViewport3D.H"
#include "../../widgets/image/TKGPUImageRegistry.H"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TG_SCENE3D_LIMIT = 32 };

typedef struct {
    Tcl_Interp *owner;
    char name[64];
    tg_scene3d *scene;
} scene3d_slot;

static scene3d_slot g_scenes[TG_SCENE3D_LIMIT];

static scene3d_slot *find_slot(Tcl_Interp *i, const char *name) {
    for(size_t k = 0; k < TG_SCENE3D_LIMIT; k++) {
        if(g_scenes[k].scene && g_scenes[k].owner == i && !strcmp(g_scenes[k].name, name)) {
            return &g_scenes[k];
        }
    }
    return NULL;
}

static int parse_hex_rgb(const char *s, uint32_t *out) {
    if(!s || s[0] != '#' || strlen(s) != 7) return 0;
    char *end = NULL;
    unsigned long v = strtoul(s + 1, &end, 16);
    if(!end || *end) return 0;
    *out = (uint32_t)(v & 0xffffffu);
    return 1;
}

void tg_scene3d_cleanup_interp(Tcl_Interp *i) {
    for(size_t k = 0; k < TG_SCENE3D_LIMIT; k++) {
        if(g_scenes[k].scene && g_scenes[k].owner == i) {
            tg_scene3d_destroy(g_scenes[k].scene);
            memset(&g_scenes[k], 0, sizeof g_scenes[k]);
        }
    }
}

int tg_scene3d_command(Tcl_Interp *i, size_t n, char **a) {
    if(strcmp(a[0], "tkgpu::scene3d")) return -1;
    if(n < 3) return tg_set_result(i, "usage: tkgpu::scene3d <subcommand> <name> ...", TG_ERROR);

    if(!strcmp(a[1], "create")) {
        if(strlen(a[2]) >= sizeof g_scenes[0].name || find_slot(i, a[2])) {
            return tg_set_result(i, "invalid or duplicate 3D scene name", TG_ERROR);
        }
        int w = n >= 4 ? atoi(a[3]) : 640;
        int h = n >= 5 ? atoi(a[4]) : 480;
        scene3d_slot *free_slot = NULL;
        for(size_t k = 0; k < TG_SCENE3D_LIMIT; k++) {
            if(!g_scenes[k].scene) { free_slot = &g_scenes[k]; break; }
        }
        if(!free_slot) return tg_set_result(i, "3D scene table full", TG_ERROR);
        tg_scene3d *s = tg_scene3d_create(w, h);
        if(!s) return tg_set_result(i, "cannot create 3D scene", TG_ERROR);
        free_slot->owner = i;
        strcpy(free_slot->name, a[2]);
        free_slot->scene = s;
        return tg_set_result(i, a[2], TG_OK);
    }

    scene3d_slot *slot = find_slot(i, a[2]);
    if(!slot) return tg_set_result(i, "unknown 3D scene", TG_ERROR);
    tg_scene3d *s = slot->scene;

    if(!strcmp(a[1], "destroy") && n == 3) {
        tg_scene3d_destroy(s);
        memset(slot, 0, sizeof *slot);
        return tg_set_result(i, "", TG_OK);
    }
    if(!strcmp(a[1], "clear") && n == 3) {
        tg_scene3d_clear(s);
        return tg_set_result(i, "", TG_OK);
    }
    if(!strcmp(a[1], "resize") && n == 5) {
        if(tg_scene3d_resize(s, atoi(a[3]), atoi(a[4])) != TG_OK) return tg_set_result(i, "invalid 3D viewport size", TG_ERROR);
        return tg_set_result(i, "", TG_OK);
    }
    if(!strcmp(a[1], "camera") && (n == 9 || n == 10)) {
        tg_vec3 eye = tg_v3((float)atof(a[3]), (float)atof(a[4]), (float)atof(a[5]));
        tg_vec3 tgt = tg_v3((float)atof(a[6]), (float)atof(a[7]), (float)atof(a[8]));
        float fov = n == 10 ? (float)atof(a[9]) : 50.0f;
        tg_scene3d_set_camera(s, eye, tgt, tg_v3(0.0f, 1.0f, 0.0f), fov);
        return tg_set_result(i, "", TG_OK);
    }
    if(!strcmp(a[1], "orbit") && (n == 6 || n == 9)) {
        tg_vec3 tgt = n == 9 ? tg_v3((float)atof(a[6]), (float)atof(a[7]), (float)atof(a[8])) : tg_v3(0, 0, 0);
        tg_scene3d_orbit(s, (float)atof(a[3]), (float)atof(a[4]), (float)atof(a[5]), tgt);
        return tg_set_result(i, "", TG_OK);
    }
    if(!strcmp(a[1], "light") && (n == 6 || n == 7 || n == 8)) {
        tg_vec3 dir = tg_v3((float)atof(a[3]), (float)atof(a[4]), (float)atof(a[5]));
        float amb = n >= 7 ? (float)atof(a[6]) : 0.25f;
        float spec = n >= 8 ? (float)atof(a[7]) : 0.35f;
        tg_scene3d_set_light(s, dir, amb, spec);
        return tg_set_result(i, "", TG_OK);
    }
    if(!strcmp(a[1], "background") && n == 4) {
        uint32_t rgb = 0;
        if(!parse_hex_rgb(a[3], &rgb)) return tg_set_result(i, "invalid hex background color", TG_ERROR);
        tg_scene3d_set_background(s, rgb);
        return tg_set_result(i, "", TG_OK);
    }
    if(!strcmp(a[1], "shader") && n == 4) {
        tg_shader_mode mode = TG_SHADER_PHONG;
        if(!strcmp(a[3], "phong")) mode = TG_SHADER_PHONG;
        else if(!strcmp(a[3], "lambert")) mode = TG_SHADER_LAMBERT;
        else if(!strcmp(a[3], "flat")) mode = TG_SHADER_FLAT;
        else if(!strcmp(a[3], "wireframe")) mode = TG_SHADER_WIREFRAME;
        else if(!strcmp(a[3], "textured")) mode = TG_SHADER_TEXTURED;
        else if(!strcmp(a[3], "depth")) mode = TG_SHADER_DEPTH;
        else return tg_set_result(i, "unknown shader mode", TG_ERROR);
        tg_scene3d_set_shader(s, mode);
        return tg_set_result(i, "", TG_OK);
    }
    if(!strcmp(a[1], "grid") && (n == 4 || n == 6)) {
        float ext = n == 6 ? (float)atof(a[4]) : 5.0f;
        float step = n == 6 ? (float)atof(a[5]) : 1.0f;
        tg_scene3d_set_grid(s, atoi(a[3]), ext, step);
        return tg_set_result(i, "", TG_OK);
    }
    if(!strcmp(a[1], "axes") && (n == 4 || n == 5)) {
        float len = n == 5 ? (float)atof(a[4]) : 1.5f;
        tg_scene3d_set_axes(s, atoi(a[3]), len);
        return tg_set_result(i, "", TG_OK);
    }
    if(!strcmp(a[1], "drone") && (n == 3 || n == 6 || n == 9 || n == 10)) {
        tg_vec3 pos = n >= 6 ? tg_v3((float)atof(a[3]), (float)atof(a[4]), (float)atof(a[5])) : tg_v3(0, 0, 0);
        float roll = n >= 9 ? (float)atof(a[6]) : 0.0f;
        float pitch = n >= 9 ? (float)atof(a[7]) : 0.0f;
        float yaw = n >= 9 ? (float)atof(a[8]) : 0.0f;
        float sc = n == 10 ? (float)atof(a[9]) : 1.0f;
        if(tg_scene3d_add_drone(s, pos, roll, pitch, yaw, sc) != TG_OK) return tg_set_result(i, "failed to add drone mesh", TG_ERROR);
        return tg_set_result(i, "", TG_OK);
    }
    if(!strcmp(a[1], "load_obj") && (n == 4 || n == 5 || n == 6)) {
        uint32_t rgb = 0x94a3b8u;
        if(n >= 5 && !parse_hex_rgb(a[4], &rgb)) return tg_set_result(i, "invalid mesh color", TG_ERROR);
        float sc = n == 6 ? (float)atof(a[5]) : 1.0f;
        if(tg_scene3d_load_obj(s, a[3], rgb, sc) != TG_OK) return tg_set_result(i, "failed to load OBJ mesh", TG_ERROR);
        return tg_set_result(i, "", TG_OK);
    }
    if(!strcmp(a[1], "points") && (n == 4 || n == 5 || n == 6)) {
        if(n >= 5) tg_scene3d_set_point_size(s, atoi(a[4]));
        int use_rgb = (n == 6 && !strcmp(a[5], "rgb"));
        const char *cur = a[3];
        char sx[32], sy[32], sz[32], scol[32];
        while(tg_list_next(&cur, sx, sizeof sx) == 1 &&
              tg_list_next(&cur, sy, sizeof sy) == 1 &&
              tg_list_next(&cur, sz, sizeof sz) == 1) {
            tg_point3d pt = {(float)atof(sx), (float)atof(sy), (float)atof(sz), 1.0f, 0x38bdf8u, 0};
            if(use_rgb && tg_list_next(&cur, scol, sizeof scol) == 1 && parse_hex_rgb(scol, &pt.rgb)) {
                pt.use_rgb = 1;
            }
            if(tg_scene3d_add_point(s, pt) != TG_OK) break;
        }
        return tg_set_result(i, "", TG_OK);
    }
    if(!strcmp(a[1], "render") && (n == 4 || n == 5)) {
        tg_ui *u = tg_interp_ui(i);
        const tg_image_slot *dst = u ? tg_image_find(u, a[3]) : NULL;
        const tg_image_slot *tex = (u && n == 5) ? tg_image_find(u, a[4]) : NULL;
        if(!dst || !dst->photo) return tg_set_result(i, "unknown target photo image", TG_ERROR);
        if(tg_scene3d_render_photo(s, dst->photo, tex ? tex->photo : NULL) != TG_OK) {
            return tg_set_result(i, "3D render failed", TG_ERROR);
        }
        if(i->tk_invalidate && i->tk_host) i->tk_invalidate(i->tk_host);
        return tg_set_result(i, "", TG_OK);
    }
    if(!strcmp(a[1], "backend") && n == 4) {
        if(!strcmp(a[3], "auto")) tg_scene3d_set_backend(s, TG_3D_BACKEND_AUTO);
        else if(!strcmp(a[3], "cpu")) tg_scene3d_set_backend(s, TG_3D_BACKEND_CPU);
        else if(!strcmp(a[3], "gpu")) tg_scene3d_set_backend(s, TG_3D_BACKEND_GPU);
        else return tg_set_result(i, "unknown 3D backend (auto|cpu|gpu)", TG_ERROR);
        return tg_set_result(i, "", TG_OK);
    }
    if(!strcmp(a[1], "stats") && n == 3) {
        tg_scene3d_stats st;
        tg_scene3d_get_stats(s, &st);
        char b[320];
        snprintf(b, sizeof b, "triangles %zu points %zu rendered_tris %zu rendered_points %zu width %d height %d backend %s",
                 st.triangle_count, st.point_count, st.rendered_triangles, st.rendered_points,
                 st.width, st.height, tg_scene3d_active_backend(s));
        return tg_set_result(i, b, TG_OK);
    }
    return tg_set_result(i, "unsupported tkgpu::scene3d subcommand", TG_ERROR);
}
