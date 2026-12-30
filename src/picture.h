#pragma once
#include <d3d11.h>
#include <d3dcompiler.h>
#include <algorithm>
#include "config.h"
#include "textures.h"

namespace picture {

using textures::Com;

inline const char CODE[] = R"(
Texture2D t : register(t0);
cbuffer P : register(b0) { float saturation, contrast, brightness, gamma, warmth, tint, sharpness, vignette; };
float4 vs(uint i : SV_VertexID) : SV_Position { return float4(i == 1 ? 3 : -1, i == 2 ? -3 : 1, 0, 1); }
float3 at(int2 p, int2 size) { return t.Load(int3(clamp(p, int2(0, 0), size - 1), 0)).rgb; }
float4 ps(float4 pos : SV_Position) : SV_Target {
    uint w, h;
    t.GetDimensions(w, h);
    int2 size = int2(w, h), p = int2(pos.xy);
    float3 c = at(p, size);
    if (sharpness > 0) {
        float3 around = (at(p + int2(1, 0), size) + at(p - int2(1, 0), size) + at(p + int2(0, 1), size) + at(p - int2(0, 1), size)) / 4;
        c = saturate(c + (c - around) * sharpness);
    }
    c *= brightness * float3(1 + 0.25 * warmth, 1 - 0.2 * tint, 1 - 0.25 * warmth);
    c = (c - 0.5) * contrast + 0.5;
    c = lerp(dot(c, float3(0.2126, 0.7152, 0.0722)).xxx, c, saturation);
    c = pow(saturate(c), 1 / gamma);
    float2 off = (pos.xy / float2(size) - 0.5) * 1.41421356;
    c *= 1 - vignette * smoothstep(0.35, 1, length(off));
    return float4(c, 1);
})";

struct Pass {
    ID3D11Device* dev = nullptr;
    ID3D11VertexShader* vs = nullptr;
    ID3D11PixelShader* ps = nullptr;
    ID3D11Buffer* settings = nullptr;
    ID3D11DeviceContext* record = nullptr;
    ID3D11Texture2D* copy = nullptr;
    ID3D11ShaderResourceView* view = nullptr;
    D3D11_TEXTURE2D_DESC size{};
    bool broken = false;
};
inline Pass pass;

template <class T> void drop(T*& p) {
    if (p) p->Release();
    p = nullptr;
}

inline void forget() {
    drop(pass.vs), drop(pass.ps), drop(pass.settings), drop(pass.record), drop(pass.copy), drop(pass.view);
    pass = {};
}

inline bool prepare(ID3D11Device* dev, const D3D11_TEXTURE2D_DESC& screen) {
    if (pass.dev != dev) {
        forget();
        pass.dev = dev, pass.broken = true;
        Com<ID3DBlob> vs, ps;
        D3D11_BUFFER_DESC b{};
        b.ByteWidth = config::PICTURE_VALUES * sizeof(float), b.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        if (FAILED(D3DCompile(CODE, sizeof CODE - 1, nullptr, nullptr, nullptr, "vs", "vs_4_0", 0, 0, vs.out(), nullptr)) ||
            FAILED(D3DCompile(CODE, sizeof CODE - 1, nullptr, nullptr, nullptr, "ps", "ps_4_0", 0, 0, ps.out(), nullptr)) ||
            FAILED(dev->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &pass.vs)) ||
            FAILED(dev->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &pass.ps)) ||
            FAILED(dev->CreateBuffer(&b, nullptr, &pass.settings)) || FAILED(dev->CreateDeferredContext(0, &pass.record)))
            return false;
        pass.broken = false;
    }
    if (pass.broken) return false;
    if (pass.view && pass.size.Width == screen.Width && pass.size.Height == screen.Height && pass.size.Format == screen.Format) return true;
    drop(pass.copy), drop(pass.view);
    D3D11_TEXTURE2D_DESC d{};
    d.Width = screen.Width, d.Height = screen.Height, d.MipLevels = d.ArraySize = d.SampleDesc.Count = 1, d.Format = screen.Format, d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    pass.size = screen;
    return SUCCEEDED(dev->CreateTexture2D(&d, nullptr, &pass.copy)) && SUCCEEDED(dev->CreateShaderResourceView(pass.copy, nullptr, &pass.view));
}

inline bool apply(ID3D11Device* dev, ID3D11DeviceContext* ctx, ID3D11Texture2D* screen, const config::Picture& look) {
    D3D11_TEXTURE2D_DESC d;
    screen->GetDesc(&d);
    Com<ID3D11RenderTargetView> target;
    Com<ID3D11CommandList> commands;
    if (!prepare(dev, d) || FAILED(dev->CreateRenderTargetView(screen, nullptr, target.out()))) return false;
    if (d.SampleDesc.Count > 1) ctx->ResolveSubresource(pass.copy, 0, screen, 0, d.Format);
    else ctx->CopyResource(pass.copy, screen);
    D3D11_VIEWPORT port{0, 0, (float)d.Width, (float)d.Height, 0, 1};
    auto* r = pass.record;
    r->UpdateSubresource(pass.settings, 0, nullptr, look.values, 0, 0);
    r->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    r->VSSetShader(pass.vs, nullptr, 0);
    r->PSSetShader(pass.ps, nullptr, 0);
    r->PSSetConstantBuffers(0, 1, &pass.settings);
    r->PSSetShaderResources(0, 1, &pass.view);
    r->OMSetRenderTargets(1, &target.p, nullptr);
    r->RSSetViewports(1, &port);
    r->Draw(3, 0);
    if (FAILED(r->FinishCommandList(FALSE, commands.out()))) return false;
    ctx->ExecuteCommandList(commands, TRUE);
    return true;
}

inline void draw(IDXGISwapChain* sc, ID3D11Device* dev, ID3D11DeviceContext* ctx) {
    const auto& look = config::cfg.picture;
    if (!look.on || look.neutral() || !dev || !ctx) return;
    Com<ID3D11Texture2D> screen;
    if (SUCCEEDED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)screen.out()))) apply(dev, ctx, screen, look);
}

}
