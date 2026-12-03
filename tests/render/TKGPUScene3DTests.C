#include "TKGPUCompat.H"
#include "TKGPUPhoto.H"
#include "../../src/render/scene3d/TKGPUViewport3D.H"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if(!(x)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #x); return 1; } } while(0)

int main(void) {
    /* 1. Direct C 3D viewport, drone model, OBJ loader, shaders & LiDAR cloud. */
    tg_scene3d *s = tg_scene3d_create(160, 120);
    CHECK(s);
    tg_photo *out = tg_photo_create(160, 120);
    CHECK(out);
    tg_photo *tex = tg_photo_create(8, 8);
    CHECK(tex);
    unsigned char tpx[8 * 8 * 4];
    for(int k = 0; k < 64; k++) {
        tpx[k * 4 + 0] = (unsigned char)((k & 1) ? 240 : 40);
        tpx[k * 4 + 1] = 180;
        tpx[k * 4 + 2] = 90;
        tpx[k * 4 + 3] = 255;
    }
    const int offs[4] = {0, 1, 2, 3};
    CHECK(tg_photo_put_block(tex, tpx, 8 * 4, 4, offs, 0, 0, 8, 8, 1) == TG_OK);

    tg_scene3d_orbit(s, 35.0f, 25.0f, 4.5f, tg_v3(0.0f, 0.0f, 0.0f));
    CHECK(tg_scene3d_add_drone(s, tg_v3(0.0f, 0.4f, 0.0f), 8.0f, -5.0f, 20.0f, 1.0f) == TG_OK);
    for(int k = 0; k < 200; k++) {
        float x = ((float)(k % 20) - 10.0f) * 0.25f;
        float z = ((float)(k / 20) - 5.0f) * 0.3f;
        float y = 0.2f * sinf(x) * cosf(z);
        CHECK(tg_scene3d_add_point(s, (tg_point3d){x, y, z, 1.0f, 0, 0}) == TG_OK);
    }

    const tg_shader_mode modes[] = {
        TG_SHADER_PHONG, TG_SHADER_LAMBERT, TG_SHADER_FLAT,
        TG_SHADER_WIREFRAME, TG_SHADER_TEXTURED, TG_SHADER_DEPTH
    };
    for(size_t m = 0; m < sizeof modes / sizeof modes[0]; m++) {
        tg_scene3d_set_shader(s, modes[m]);
        CHECK(tg_scene3d_render_photo(s, out, tex) == TG_OK);
        tg_scene3d_stats st;
        tg_scene3d_get_stats(s, &st);
        CHECK(st.triangle_count > 50 && st.rendered_triangles > 40);
        CHECK(st.point_count == 200 && st.rendered_points > 50);
    }

    /* Verify non-background pixels were rasterized. */
    const unsigned char *px = tg_photo_pixels(out);
    int non_bg = 0;
    for(int k = 0; k < 160 * 120; k++) {
        if(px[k * 4 + 0] != 0x10 || px[k * 4 + 1] != 0x18 || px[k * 4 + 2] != 0x26) non_bg++;
    }
    CHECK(non_bg > 500);

    /* OBJ loader check via temporary file. */
    const char *obj_path = "tkgpu_test_mesh.obj";
    FILE *fp = fopen(obj_path, "w");
    CHECK(fp);
    fputs("v -1 0 -1\nv 1 0 -1\nv 1 0 1\nv -1 0 1\nf 1 2 3 4\n", fp);
    fclose(fp);
    tg_scene3d_clear(s);
    CHECK(tg_scene3d_load_obj(s, obj_path, 0x38bdf8u, 1.0f) == TG_OK);
    remove(obj_path);
    tg_scene3d_stats ost;
    tg_scene3d_get_stats(s, &ost);
    CHECK(ost.triangle_count == 2);

    tg_photo_destroy(tex);
    tg_photo_destroy(out);
    tg_scene3d_destroy(s);

    /* 2. Tcl tkgpu::scene3d command integration. */
    Tcl_Interp *i = Tcl_CreateInterp();
    CHECK(i);
    if(Tk_Init(i) != 0) {
        Tcl_DeleteInterp(i);
        return 77;
    }
    CHECK(Tcl_Eval(i, "image create photo vp3d -width 128 -height 96") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::scene3d create main3d 128 96") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::scene3d orbit main3d 30 22 4.2") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::scene3d drone main3d 0 0.2 0 5 -3 15 1.0") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::scene3d points main3d {0 0 0 1 0.5 1 -1 1.0 0.5} 2 heatmap") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::scene3d shader main3d phong") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::scene3d backend main3d auto") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::scene3d render main3d vp3d") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::scene3d stats main3d") == 0 && strstr(Tcl_GetStringResult(i), "rendered_tris") != NULL && strstr(Tcl_GetStringResult(i), "backend ") != NULL);
    char backend_stats[256];
    snprintf(backend_stats, sizeof backend_stats, "%s", Tcl_GetStringResult(i));
    CHECK(Tcl_Eval(i, "tkgpu::scene3d backend main3d cpu") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::scene3d render main3d vp3d") == 0);
    CHECK(Tcl_Eval(i, "tkgpu::scene3d stats main3d") == 0 && strstr(Tcl_GetStringResult(i), "backend cpu") != NULL);
    CHECK(Tcl_Eval(i, "tkgpu::scene3d destroy main3d") == 0);

    Tcl_DeleteInterp(i);
    printf("3D scene, OBJ loader, shaders, GPU/CPU backend, and LiDAR tests passed (%s)\n", backend_stats);
    return 0;
}
