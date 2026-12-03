#include "TKGPUGpu3D.H"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32) && !defined(TKGPU_LEGACY_WINDOWS) && defined(TKGPU_D3D11_PRESENT)
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <d3d11.h>

typedef HRESULT (WINAPI *fn_d3d11_create)(IDXGIAdapter *, D3D_DRIVER_TYPE, HMODULE, UINT,
    const D3D_FEATURE_LEVEL *, UINT, UINT, ID3D11Device **, D3D_FEATURE_LEVEL *, ID3D11DeviceContext **);
typedef HRESULT (WINAPI *fn_d3d_compile)(const void *, SIZE_T, const char *, const void *, void *,
    const char *, const char *, UINT, UINT, ID3D10Blob **, ID3D10Blob **);

typedef struct {
    float vp[16];
    float eye[4];
    float light_dir[4];
    float params[4]; /* ambient, specular, mode, point_px */
    float viewport[4]; /* width, height, 0, 0 */
} gpu3d_cbuf;

typedef struct {
    float pos[3];
    float nrm[3];
    float col[4];
} gpu3d_vtx;

struct tg_gpu3d {
    HMODULE d3d_dll;
    ID3D11Device *device;
    ID3D11DeviceContext *ctx;
    ID3D11VertexShader *vs;
    ID3D11PixelShader *ps;
    ID3D11InputLayout *layout;
    ID3D11Buffer *cbuf;
    ID3D11Buffer *vbuf;
    size_t vbuf_cap;
    ID3D11RasterizerState *rs_solid;
    ID3D11RasterizerState *rs_wire;
    ID3D11DepthStencilState *ds_state;
    ID3D11Texture2D *color_tex;
    ID3D11RenderTargetView *rtv;
    ID3D11Texture2D *depth_tex;
    ID3D11DepthStencilView *dsv;
    ID3D11Texture2D *staging_tex;
    int width, height;
    int is_warp;
};

static HMODULE load_sys_dll(const WCHAR *tail) {
    WCHAR path[MAX_PATH];
    UINT n = GetSystemDirectoryW(path, MAX_PATH);
    size_t tlen = 0;
    while(tail[tlen]) tlen++;
    if(!n || n + tlen + 1 >= MAX_PATH) return NULL;
    for(size_t k = 0; k <= tlen; k++) path[n + k] = tail[k];
    return LoadLibraryW(path);
}

static uint32_t gpu_heatmap(float t) {
    if(t < 0.0f) t = 0.0f;
    if(t > 1.0f) t = 1.0f;
    float r = 0, g = 0, b = 0;
    if(t < 0.25f) { g = t * 4.0f; b = 1.0f; }
    else if(t < 0.5f) { g = 1.0f; b = 1.0f - (t - 0.25f) * 4.0f; }
    else if(t < 0.75f) { r = (t - 0.5f) * 4.0f; g = 1.0f; }
    else { r = 1.0f; g = 1.0f - (t - 0.75f) * 4.0f; }
    return ((unsigned)(r * 255.0f + 0.5f) << 16) |
           ((unsigned)(g * 255.0f + 0.5f) << 8) |
            (unsigned)(b * 255.0f + 0.5f);
}

static void release_targets(tg_gpu3d *g) {
    if(g->rtv) { ID3D11RenderTargetView_Release(g->rtv); g->rtv = NULL; }
    if(g->color_tex) { ID3D11Texture2D_Release(g->color_tex); g->color_tex = NULL; }
    if(g->dsv) { ID3D11DepthStencilView_Release(g->dsv); g->dsv = NULL; }
    if(g->depth_tex) { ID3D11Texture2D_Release(g->depth_tex); g->depth_tex = NULL; }
    if(g->staging_tex) { ID3D11Texture2D_Release(g->staging_tex); g->staging_tex = NULL; }
    g->width = 0; g->height = 0;
}

static int ensure_targets(tg_gpu3d *g, int width, int height) {
    if(g->width == width && g->height == height && g->rtv && g->dsv && g->staging_tex) return 1;
    release_targets(g);
    D3D11_TEXTURE2D_DESC td;
    memset(&td, 0, sizeof td);
    td.Width = (UINT)width; td.Height = (UINT)height;
    td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET;
    if(FAILED(ID3D11Device_CreateTexture2D(g->device, &td, NULL, &g->color_tex)) ||
       FAILED(ID3D11Device_CreateRenderTargetView(g->device, (ID3D11Resource *)g->color_tex, NULL, &g->rtv))) {
        release_targets(g); return 0;
    }

    td.Format = DXGI_FORMAT_D32_FLOAT;
    td.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    if(FAILED(ID3D11Device_CreateTexture2D(g->device, &td, NULL, &g->depth_tex)) ||
       FAILED(ID3D11Device_CreateDepthStencilView(g->device, (ID3D11Resource *)g->depth_tex, NULL, &g->dsv))) {
        release_targets(g); return 0;
    }

    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.Usage = D3D11_USAGE_STAGING;
    td.BindFlags = 0;
    td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    if(FAILED(ID3D11Device_CreateTexture2D(g->device, &td, NULL, &g->staging_tex))) {
        release_targets(g); return 0;
    }
    g->width = width; g->height = height;
    return 1;
}

static int build_pipeline(tg_gpu3d *g) {
    static const char hlsl[] =
        "cbuffer CB : register(b0) {\n"
        "  row_major float4x4 vp;\n"
        "  float4 eye;\n"
        "  float4 light_dir;\n"
        "  float4 params;\n"
        "  float4 viewport;\n"
        "};\n"
        "struct VI { float3 pos:POSITION; float3 nrm:NORMAL; float4 col:COLOR; };\n"
        "struct PI { float4 sv:SV_POSITION; float3 wp:TEXCOORD0; float3 nrm:TEXCOORD1; float4 col:COLOR; };\n"
        "PI vs_main(VI i) {\n"
        "  PI o;\n"
        "  float4 p = float4(i.pos, 1.0);\n"
        "  o.sv = mul(p, vp);\n"
        "  o.sv.z = (o.sv.z + o.sv.w) * 0.5;\n"
        "  o.wp = i.pos;\n"
        "  o.nrm = i.nrm;\n"
        "  o.col = i.col;\n"
        "  return o;\n"
        "}\n"
        "float4 ps_main(PI i) : SV_TARGET {\n"
        "  if(params.z > 4.5) {\n"
        "    float d = saturate(1.0 - i.sv.z);\n"
        "    return float4(d, d, d, 1.0);\n"
        "  }\n"
        "  if(i.col.a < 0.5) return float4(i.col.rgb, 1.0);\n"
        "  float3 n = normalize(i.nrm);\n"
        "  float3 l = normalize(light_dir.xyz);\n"
        "  float ndl = dot(n, l);\n"
        "  if(ndl < 0.0) ndl = -ndl * 0.25;\n"
        "  float diff = params.x + (1.0 - params.x) * ndl;\n"
        "  float spec = 0.0;\n"
        "  if(params.z < 0.5 && ndl > 0.0 && params.y > 0.0) {\n"
        "    float3 v = normalize(eye.xyz - i.wp);\n"
        "    float3 h = normalize(l + v);\n"
        "    spec = pow(max(dot(n, h), 0.0), 24.0) * params.y;\n"
        "  }\n"
        "  return float4(saturate(i.col.rgb * diff + spec), 1.0);\n"
        "}\n";

    HMODULE comp = load_sys_dll(L"\\d3dcompiler_47.dll");
    if(!comp) comp = load_sys_dll(L"\\d3dcompiler_43.dll");
    if(!comp) return 0;
    fn_d3d_compile compile = (fn_d3d_compile)(void *)GetProcAddress(comp, "D3DCompile");
    ID3D10Blob *vsb = NULL, *psb = NULL;
    int ok = 0;
    if(!compile ||
       FAILED(compile(hlsl, sizeof hlsl - 1, NULL, NULL, NULL, "vs_main", "vs_4_0", 0, 0, &vsb, NULL)) || !vsb ||
       FAILED(compile(hlsl, sizeof hlsl - 1, NULL, NULL, NULL, "ps_main", "ps_4_0", 0, 0, &psb, NULL)) || !psb) {
        goto done;
    }
    void *vp = vsb->lpVtbl->GetBufferPointer(vsb), *pp = psb->lpVtbl->GetBufferPointer(psb);
    SIZE_T vn = vsb->lpVtbl->GetBufferSize(vsb), pn = psb->lpVtbl->GetBufferSize(psb);
    if(FAILED(ID3D11Device_CreateVertexShader(g->device, vp, vn, NULL, &g->vs)) ||
       FAILED(ID3D11Device_CreatePixelShader(g->device, pp, pn, NULL, &g->ps))) goto done;

    D3D11_INPUT_ELEMENT_DESC desc[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0}
    };
    if(FAILED(ID3D11Device_CreateInputLayout(g->device, desc, 3, vp, vn, &g->layout))) goto done;

    D3D11_BUFFER_DESC cbd;
    memset(&cbd, 0, sizeof cbd);
    cbd.ByteWidth = (UINT)((sizeof(gpu3d_cbuf) + 15u) & ~15u);
    cbd.Usage = D3D11_USAGE_DYNAMIC;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if(FAILED(ID3D11Device_CreateBuffer(g->device, &cbd, NULL, &g->cbuf))) goto done;

    D3D11_RASTERIZER_DESC rd;
    memset(&rd, 0, sizeof rd);
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.DepthClipEnable = TRUE;
    if(FAILED(ID3D11Device_CreateRasterizerState(g->device, &rd, &g->rs_solid))) goto done;
    rd.FillMode = D3D11_FILL_WIREFRAME;
    if(FAILED(ID3D11Device_CreateRasterizerState(g->device, &rd, &g->rs_wire))) goto done;

    D3D11_DEPTH_STENCIL_DESC dsd;
    memset(&dsd, 0, sizeof dsd);
    dsd.DepthEnable = TRUE;
    dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    dsd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    if(FAILED(ID3D11Device_CreateDepthStencilState(g->device, &dsd, &g->ds_state))) goto done;
    ok = 1;
done:
    if(vsb) vsb->lpVtbl->Release(vsb);
    if(psb) psb->lpVtbl->Release(psb);
    FreeLibrary(comp);
    return ok;
}

int tg_gpu3d_supported(void) {
    HMODULE dll = load_sys_dll(L"\\d3d11.dll");
    if(!dll) return 0;
    FARPROC fn = GetProcAddress(dll, "D3D11CreateDevice");
    FreeLibrary(dll);
    return fn != NULL;
}

tg_gpu3d *tg_gpu3d_create(void) {
    tg_gpu3d *g = (tg_gpu3d *)calloc(1, sizeof *g);
    if(!g) return NULL;
    g->d3d_dll = load_sys_dll(L"\\d3d11.dll");
    if(!g->d3d_dll) { free(g); return NULL; }
    fn_d3d11_create create = (fn_d3d11_create)(void *)GetProcAddress(g->d3d_dll, "D3D11CreateDevice");
    if(!create) { tg_gpu3d_destroy(g); return NULL; }

    D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
    HRESULT hr = create(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, levels, 3, D3D11_SDK_VERSION,
                        &g->device, NULL, &g->ctx);
    if(FAILED(hr) || !g->device || !g->ctx) {
        hr = create(NULL, D3D_DRIVER_TYPE_WARP, NULL, 0, levels, 3, D3D11_SDK_VERSION,
                    &g->device, NULL, &g->ctx);
        g->is_warp = 1;
    }
    if(FAILED(hr) || !g->device || !g->ctx || !build_pipeline(g)) {
        tg_gpu3d_destroy(g);
        return NULL;
    }
    return g;
}

void tg_gpu3d_destroy(tg_gpu3d *g) {
    if(!g) return;
    release_targets(g);
    if(g->vbuf) ID3D11Buffer_Release(g->vbuf);
    if(g->cbuf) ID3D11Buffer_Release(g->cbuf);
    if(g->ds_state) ID3D11DepthStencilState_Release(g->ds_state);
    if(g->rs_wire) ID3D11RasterizerState_Release(g->rs_wire);
    if(g->rs_solid) ID3D11RasterizerState_Release(g->rs_solid);
    if(g->layout) ID3D11InputLayout_Release(g->layout);
    if(g->ps) ID3D11PixelShader_Release(g->ps);
    if(g->vs) ID3D11VertexShader_Release(g->vs);
    if(g->ctx) ID3D11DeviceContext_Release(g->ctx);
    if(g->device) ID3D11Device_Release(g->device);
    if(g->d3d_dll) FreeLibrary(g->d3d_dll);
    free(g);
}

const char *tg_gpu3d_backend_name(const tg_gpu3d *g) {
    if(!g || !g->device) return "cpu";
    return g->is_warp ? "d3d11-warp" : "d3d11-hardware";
}

static int ensure_vbuf(tg_gpu3d *g, size_t count) {
    if(count <= g->vbuf_cap && g->vbuf) return 1;
    if(g->vbuf) { ID3D11Buffer_Release(g->vbuf); g->vbuf = NULL; g->vbuf_cap = 0; }
    size_t cap = count < 1024u ? 1024u : count;
    D3D11_BUFFER_DESC bd;
    memset(&bd, 0, sizeof bd);
    bd.ByteWidth = (UINT)(cap * sizeof(gpu3d_vtx));
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if(FAILED(ID3D11Device_CreateBuffer(g->device, &bd, NULL, &g->vbuf))) return 0;
    g->vbuf_cap = cap;
    return 1;
}

int tg_gpu3d_render(tg_gpu3d *g,
                    int width, int height,
                    tg_mat4 vp, tg_vec3 eye, tg_vec3 light_dir,
                    float ambient, float specular,
                    uint32_t bg_rgb, tg_shader_mode shader,
                    const tg_tri3d *tris, size_t tri_count,
                    const tg_point3d *points, size_t point_count, int point_size,
                    unsigned char *out_rgba) {
    if(!g || !g->device || !g->ctx || !out_rgba || width <= 0 || height <= 0) return 0;
    /* Textured mode uses CPU texture sampler cleanly until GPU texture atlas binding is added. */
    if(shader == TG_SHADER_TEXTURED) return 0;
    if(!ensure_targets(g, width, height)) return 0;

    /* Pack triangles + billboarded LiDAR point quads into a single dynamic VB. */
    size_t total_verts = tri_count * 3u + point_count * 6u;
    if(total_verts > 0 && !ensure_vbuf(g, total_verts)) return 0;

    if(total_verts > 0) {
        D3D11_MAPPED_SUBRESOURCE map;
        if(FAILED(ID3D11DeviceContext_Map(g->ctx, (ID3D11Resource *)g->vbuf, 0, D3D11_MAP_WRITE_DISCARD, 0, &map))) return 0;
        gpu3d_vtx *v = (gpu3d_vtx *)map.pData;
        size_t out_i = 0;
        for(size_t t = 0; t < tri_count; t++) {
            for(int k = 0; k < 3; k++) {
                const tg_vertex3d *src = &tris[t].v[k];
                v[out_i++] = (gpu3d_vtx){
                    {src->x, src->y, src->z},
                    {src->nx, src->ny, src->nz},
                    {(float)((src->rgb >> 16) & 255u) / 255.0f,
                     (float)((src->rgb >> 8) & 255u) / 255.0f,
                     (float)(src->rgb & 255u) / 255.0f, 1.0f}
                };
            }
        }
        if(point_count > 0) {
            float min_y = FLT_MAX, max_y = -FLT_MAX;
            for(size_t k = 0; k < point_count; k++) {
                if(points[k].y < min_y) min_y = points[k].y;
                if(points[k].y > max_y) max_y = points[k].y;
            }
            float span = (max_y - min_y) > 1e-4f ? (max_y - min_y) : 1.0f;
            float sz = 0.03f * (float)(point_size > 0 ? point_size : 1);
            for(size_t k = 0; k < point_count; k++) {
                const tg_point3d *p = &points[k];
                uint32_t col = p->use_rgb ? p->rgb : gpu_heatmap((p->y - min_y) / span);
                float r = (float)((col >> 16) & 255u) / 255.0f;
                float gr = (float)((col >> 8) & 255u) / 255.0f;
                float b = (float)(col & 255u) / 255.0f;
                gpu3d_vtx q0 = {{p->x - sz, p->y - sz, p->z}, {0,1,0}, {r, gr, b, 0.0f}};
                gpu3d_vtx q1 = {{p->x + sz, p->y - sz, p->z}, {0,1,0}, {r, gr, b, 0.0f}};
                gpu3d_vtx q2 = {{p->x + sz, p->y + sz, p->z}, {0,1,0}, {r, gr, b, 0.0f}};
                gpu3d_vtx q3 = {{p->x - sz, p->y + sz, p->z}, {0,1,0}, {r, gr, b, 0.0f}};
                v[out_i++] = q0; v[out_i++] = q1; v[out_i++] = q2;
                v[out_i++] = q0; v[out_i++] = q2; v[out_i++] = q3;
            }
        }
        ID3D11DeviceContext_Unmap(g->ctx, (ID3D11Resource *)g->vbuf, 0);
    }

    D3D11_MAPPED_SUBRESOURCE cmap;
    if(FAILED(ID3D11DeviceContext_Map(g->ctx, (ID3D11Resource *)g->cbuf, 0, D3D11_MAP_WRITE_DISCARD, 0, &cmap))) return 0;
    gpu3d_cbuf *cb = (gpu3d_cbuf *)cmap.pData;
    /* Transpose column-major tg_mat4 -> HLSL row_major mul(p, vp) */
    for(int c = 0; c < 4; c++) {
        for(int r = 0; r < 4; r++) {
            cb->vp[r * 4 + c] = vp.m[r * 4 + c];
        }
    }
    cb->eye[0] = eye.x; cb->eye[1] = eye.y; cb->eye[2] = eye.z; cb->eye[3] = 1.0f;
    cb->light_dir[0] = light_dir.x; cb->light_dir[1] = light_dir.y; cb->light_dir[2] = light_dir.z; cb->light_dir[3] = 0.0f;
    cb->params[0] = ambient; cb->params[1] = specular; cb->params[2] = (float)shader; cb->params[3] = (float)point_size;
    cb->viewport[0] = (float)width; cb->viewport[1] = (float)height; cb->viewport[2] = 0.0f; cb->viewport[3] = 0.0f;
    ID3D11DeviceContext_Unmap(g->ctx, (ID3D11Resource *)g->cbuf, 0);

    float clear_col[4] = {
        (float)((bg_rgb >> 16) & 255u) / 255.0f,
        (float)((bg_rgb >> 8) & 255u) / 255.0f,
        (float)(bg_rgb & 255u) / 255.0f,
        1.0f
    };
    ID3D11DeviceContext_OMSetRenderTargets(g->ctx, 1, &g->rtv, g->dsv);
    ID3D11DeviceContext_ClearRenderTargetView(g->ctx, g->rtv, clear_col);
    ID3D11DeviceContext_ClearDepthStencilView(g->ctx, g->dsv, D3D11_CLEAR_DEPTH, 1.0f, 0);

    D3D11_VIEWPORT vp_rect = {0.0f, 0.0f, (float)width, (float)height, 0.0f, 1.0f};
    ID3D11DeviceContext_RSSetViewports(g->ctx, 1, &vp_rect);
    ID3D11DeviceContext_RSSetState(g->ctx, shader == TG_SHADER_WIREFRAME ? g->rs_wire : g->rs_solid);
    ID3D11DeviceContext_OMSetDepthStencilState(g->ctx, g->ds_state, 0);
    ID3D11DeviceContext_IASetInputLayout(g->ctx, g->layout);
    ID3D11DeviceContext_IASetPrimitiveTopology(g->ctx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11DeviceContext_VSSetShader(g->ctx, g->vs, NULL, 0);
    ID3D11DeviceContext_PSSetShader(g->ctx, g->ps, NULL, 0);
    ID3D11DeviceContext_VSSetConstantBuffers(g->ctx, 0, 1, &g->cbuf);
    ID3D11DeviceContext_PSSetConstantBuffers(g->ctx, 0, 1, &g->cbuf);

    if(total_verts > 0) {
        UINT stride = (UINT)sizeof(gpu3d_vtx), offset = 0;
        ID3D11DeviceContext_IASetVertexBuffers(g->ctx, 0, 1, &g->vbuf, &stride, &offset);
        ID3D11DeviceContext_Draw(g->ctx, (UINT)total_verts, 0);
    }

    ID3D11DeviceContext_CopyResource(g->ctx, (ID3D11Resource *)g->staging_tex, (ID3D11Resource *)g->color_tex);
    D3D11_MAPPED_SUBRESOURCE rmap;
    if(FAILED(ID3D11DeviceContext_Map(g->ctx, (ID3D11Resource *)g->staging_tex, 0, D3D11_MAP_READ, 0, &rmap))) return 0;
    for(int y = 0; y < height; y++) {
        memcpy(out_rgba + (size_t)y * (size_t)width * 4u,
               (const unsigned char *)rmap.pData + (size_t)y * (size_t)rmap.RowPitch,
               (size_t)width * 4u);
    }
    ID3D11DeviceContext_Unmap(g->ctx, (ID3D11Resource *)g->staging_tex, 0);
    return 1;
}

#else

int tg_gpu3d_supported(void) { return 0; }
tg_gpu3d *tg_gpu3d_create(void) { return NULL; }
void tg_gpu3d_destroy(tg_gpu3d *gpu) { (void)gpu; }
const char *tg_gpu3d_backend_name(const tg_gpu3d *gpu) { (void)gpu; return "cpu"; }
int tg_gpu3d_render(tg_gpu3d *gpu, int width, int height, tg_mat4 vp, tg_vec3 eye, tg_vec3 light_dir,
                    float ambient, float specular, uint32_t bg_rgb, tg_shader_mode shader,
                    const tg_tri3d *tris, size_t tri_count,
                    const tg_point3d *points, size_t point_count, int point_size,
                    unsigned char *out_rgba) {
    (void)gpu; (void)width; (void)height; (void)vp; (void)eye; (void)light_dir;
    (void)ambient; (void)specular; (void)bg_rgb; (void)shader;
    (void)tris; (void)tri_count; (void)points; (void)point_count; (void)point_size; (void)out_rgba;
    return 0;
}

#endif
