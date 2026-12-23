// Puts the Mods tab and window on top of the game inside Present: the canvas is a texture on one quad, painted again only
// when it changed. Sliding and fading move the quad.
#include "loader.h"
#include "canvas.h"
#include <d3d11_1.h>

template <class T> static void drop(T *&p) { if (p) { p->Release(); p = nullptr; } }

static ID3D11Device *g_dev;
static ID3D11DeviceContext1 *g_cx;
static ID3DDeviceContextState *g_state;
static ID3D11Buffer *g_cb;
static ID3D11Texture2D *g_tex;
static ID3D11ShaderResourceView *g_srv;

static bool shaders(ID3D11Device *dev, const char *src, ID3D11VertexShader **vs, ID3D11PixelShader **ps) {
    typedef HRESULT(WINAPI * Compile)(const void *, SIZE_T, const char *, const void *, void *, const char *, const char *, UINT, UINT, ID3DBlob **, ID3DBlob **);
    HMODULE m = LoadLibraryW(L"d3dcompiler_47.dll");
    Compile cc = m ? (Compile)(void *)GetProcAddress(m, "D3DCompile") : nullptr;
    ID3DBlob *vb = nullptr, *pb = nullptr;
    bool ok = cc && SUCCEEDED(cc(src, strlen(src), "", nullptr, nullptr, "vs", "vs_4_0", 0, 0, &vb, nullptr)) &&
              SUCCEEDED(cc(src, strlen(src), "", nullptr, nullptr, "ps", "ps_4_0", 0, 0, &pb, nullptr)) &&
              SUCCEEDED(dev->CreateVertexShader(vb->GetBufferPointer(), vb->GetBufferSize(), nullptr, vs)) &&
              SUCCEEDED(dev->CreatePixelShader(pb->GetBufferPointer(), pb->GetBufferSize(), nullptr, ps));
    drop(vb); drop(pb);
    return ok;
}
static void gpu_drop() { drop(g_srv); drop(g_tex); drop(g_cb); drop(g_state); drop(g_cx); drop(g_dev); }

static bool gpu_init(ID3D11Device *dev) { // everything we bind lives in our own context state; the game's is untouched
    gpu_drop();
    ID3D11Device1 *d1 = nullptr; ID3D11DeviceContext *cx = nullptr;
    dev->GetImmediateContext(&cx);
    bool ok = SUCCEEDED(dev->QueryInterface(__uuidof(ID3D11Device1), (void **)&d1)) && SUCCEEDED(cx->QueryInterface(__uuidof(ID3D11DeviceContext1), (void **)&g_cx));
    drop(cx);
    D3D_FEATURE_LEVEL fl = dev->GetFeatureLevel(), out;
    UINT fg = dev->GetCreationFlags() & D3D11_CREATE_DEVICE_SINGLETHREADED ? D3D11_1_CREATE_DEVICE_CONTEXT_STATE_SINGLETHREADED : 0;
    ok = ok && SUCCEEDED(d1->CreateDeviceContextState(fg, &fl, 1, D3D11_SDK_VERSION, __uuidof(ID3D11Device1), &out, &g_state));
    drop(d1);
    static const char src[] =
        "Texture2D t:register(t0);SamplerState s:register(s0);cbuffer C:register(b0){float4 m;}"
        "struct V{float4 p:SV_Position;float2 u:TEXCOORD;};"
        "V vs(uint i:SV_VertexID){V o;o.u=float2(i&1,i>>1);o.p=float4((o.u.x+m.x)*2-1,1-(o.u.y+m.y)*2,0,1);return o;}"
        "float4 ps(V v):SV_Target{return t.Sample(s,v.u)*m.z;}";
    ID3D11VertexShader *vs = nullptr; ID3D11PixelShader *ps = nullptr;
    ID3D11BlendState *bl = nullptr; ID3D11RasterizerState *rs = nullptr; ID3D11DepthStencilState *ds = nullptr;
    ok = ok && shaders(dev, src, &vs, &ps);
    D3D11_BLEND_DESC bd = {};
    bd.RenderTarget[0].BlendEnable = TRUE;
    bd.RenderTarget[0].SrcBlend = bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    bd.RenderTarget[0].DestBlend = bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOp = bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].RenderTargetWriteMask = 15;
    D3D11_RASTERIZER_DESC rd = {}; rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE;
    D3D11_DEPTH_STENCIL_DESC dd = {};
    D3D11_BUFFER_DESC cd = {}; cd.ByteWidth = 16; cd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    ok = ok && SUCCEEDED(dev->CreateBlendState(&bd, &bl)) && SUCCEEDED(dev->CreateRasterizerState(&rd, &rs)) && SUCCEEDED(dev->CreateDepthStencilState(&dd, &ds)) &&
         SUCCEEDED(dev->CreateBuffer(&cd, nullptr, &g_cb));
    if (ok) {
        ID3DDeviceContextState *old = nullptr;
        g_cx->SwapDeviceContextState(g_state, &old);
        g_cx->VSSetShader(vs, nullptr, 0); g_cx->PSSetShader(ps, nullptr, 0);
        g_cx->VSSetConstantBuffers(0, 1, &g_cb); g_cx->PSSetConstantBuffers(0, 1, &g_cb);
        g_cx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        g_cx->OMSetBlendState(bl, nullptr, ~0u); g_cx->RSSetState(rs); g_cx->OMSetDepthStencilState(ds, 0);
        g_cx->SwapDeviceContextState(old, nullptr);
        drop(old);
    }
    drop(vs); drop(ps); drop(bl); drop(rs); drop(ds);
    if (ok) { g_dev = dev; dev->AddRef(); logf("overlay ready"); } else { gpu_drop(); logf("overlay: Direct3D set-up failed"); }
    return ok;
}

static bool picture(ID3D11Device *dev, UINT w, UINT h) { // the texture shows the current screen
    bool redraw = menu_take_dirty();
    if (!g_tex || g_w != (int)w || g_h != (int)h) {
        drop(g_srv); drop(g_tex);
        D3D11_TEXTURE2D_DESC td = {};
        td.Width = w; td.Height = h; td.MipLevels = td.ArraySize = 1; td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        td.SampleDesc.Count = 1; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (!canvas_size(w, h) || FAILED(dev->CreateTexture2D(&td, nullptr, &g_tex)) || FAILED(dev->CreateShaderResourceView(g_tex, nullptr, &g_srv))) { drop(g_tex); return false; }
        redraw = true;
    }
    if (redraw) {
        canvas_draw(menu_draw, 1920, 1080);
        g_cx->UpdateSubresource(g_tex, 0, nullptr, g_px, g_w * 4, 0);
    }
    return true;
}
void overlay_present(IDXGISwapChain *sc) {
    static bool broken;
    if (broken || !menu_visible()) return;
    ID3D11Texture2D *bb = nullptr; ID3D11Device *dev = nullptr; ID3D11RenderTargetView *rtv = nullptr;
    if (FAILED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void **)&bb))) return;
    bb->GetDevice(&dev);
    D3D11_TEXTURE2D_DESC d; bb->GetDesc(&d);
    if ((dev != g_dev && !gpu_init(dev)) || !canvas_init()) { broken = true; logf("overlay disabled"); }
    else if (picture(dev, d.Width, d.Height) && SUCCEEDED(dev->CreateRenderTargetView(bb, nullptr, &rtv))) {
        float m[4] = {0, 0, 1, 0};
        menu_motion(&m[0], &m[1], &m[2]);
        m[0] /= 1920; m[1] /= 1080;
        g_cx->UpdateSubresource(g_cb, 0, nullptr, m, 0, 0);
        ID3DDeviceContextState *old = nullptr;
        g_cx->SwapDeviceContextState(g_state, &old);
        D3D11_VIEWPORT vp = {0, 0, (float)d.Width, (float)d.Height, 0, 1};
        g_cx->RSSetViewports(1, &vp);
        g_cx->OMSetRenderTargets(1, &rtv, nullptr);
        g_cx->PSSetShaderResources(0, 1, &g_srv);
        g_cx->Draw(4, 0);
        ID3D11RenderTargetView *none = nullptr;
        g_cx->OMSetRenderTargets(1, &none, nullptr); // the game may resize the swap chain
        g_cx->SwapDeviceContextState(old, nullptr);
        drop(old); drop(rtv);
    }
    drop(dev); drop(bb);
}
