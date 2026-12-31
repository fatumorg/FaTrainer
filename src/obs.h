#pragma once
#include <windows.h>
#include <d3d11.h>
#include <atomic>
#include <cstring>
#include <mutex>
#include <string_view>
#include <thread>
#include "game.h"
#include "imgui.h"

namespace obs {
enum State { OFF, STARTING, HIDDEN, EXCLUSIVE, UNSUPPORTED };
inline std::atomic<int> state{OFF};

const DWORD NOT_IN_RECORDINGS = 0x11;
const DWORD REDRAW_EVERY_MS = 16;

enum Stage { FREE, DRAWING, MAPPED, TAKEN };
struct Copy {
    ID3D11Texture2D* texture = nullptr;
    RECT area{};
    bool empty = true;
    const uint8_t* bits = nullptr;
    UINT pitch = 0;
    std::atomic<int> stage{FREE};
};
inline ID3D11Texture2D* canvas = nullptr;
inline ID3D11RenderTargetView* canvas_view = nullptr;
inline Copy copy;
inline size_t drawn_look = 0;
inline DWORD drawn_at = 0;
inline RECT drawn{};
inline SIZE side{};

inline std::mutex mx;
inline HDC picture_dc = nullptr;
inline HBITMAP picture = nullptr;
inline uint32_t* pixels = nullptr;
inline SIZE picture_side{};
inline RECT stale{};
inline bool empty_picture = true, whole = true;

inline std::atomic<HWND> game_window{nullptr};
inline HANDLE changed = nullptr;

template <class T> void drop(T*& p) {
    if (p) p->Release();
    p = nullptr;
}

inline int empty_alpha() { return game::on_wine() ? 1 : 0; }

inline bool has_area(const RECT& r) { return r.right > r.left && r.bottom > r.top; }

inline RECT joined(const RECT& a, const RECT& b) {
    if (!has_area(a)) return b;
    if (!has_area(b)) return a;
    return {std::min(a.left, b.left), std::min(a.top, b.top), std::max(a.right, b.right), std::max(a.bottom, b.bottom)};
}

inline RECT fit_to(ImDrawData* data, SIZE to) {
    ImVec2 k{to.cx / data->DisplaySize.x, to.cy / data->DisplaySize.y}, low{1e9f, 1e9f}, high{-1e9f, -1e9f};
    for (ImDrawList* list : data->CmdLists)
        for (auto& v : list->VtxBuffer) {
            v.pos = {v.pos.x * k.x, v.pos.y * k.y};
            low = {std::min(low.x, v.pos.x), std::min(low.y, v.pos.y)}, high = {std::max(high.x, v.pos.x), std::max(high.y, v.pos.y)};
        }
    data->ScaleClipRects(k);
    data->DisplaySize = {(float)to.cx, (float)to.cy};
    RECT r{(LONG)std::max(0.0f, low.x - 1), (LONG)std::max(0.0f, low.y - 1), (LONG)std::min((float)to.cx, high.x + 2), (LONG)std::min((float)to.cy, high.y + 2)};
    return has_area(r) ? r : RECT{};
}

inline size_t look_of(const ImDrawData* data) {
    size_t h = 1;
    auto add = [&](const void* p, size_t n) { h = h * 31 + std::hash<std::string_view>{}({(const char*)p, n}); };
    if (!data) return 0;
    add(&data->DisplaySize, sizeof data->DisplaySize);
    for (const ImDrawList* list : data->CmdLists) {
        add(list->VtxBuffer.Data, list->VtxBuffer.size_in_bytes());
        add(list->IdxBuffer.Data, list->IdxBuffer.size_in_bytes());
        for (const ImDrawCmd& c : list->CmdBuffer) {
            ImTextureID texture = c.GetTexID();
            add(&c.ClipRect, sizeof c.ClipRect), add(&texture, sizeof texture), add(&c.ElemCount, sizeof c.ElemCount);
        }
    }
    return h ? h : 1;
}

inline void take_copy() {
    if (copy.stage != MAPPED) return;
    const RECT& a = copy.area;
    for (LONG y = a.top; y < a.bottom; y++)
        memcpy(pixels + (size_t)y * picture_side.cx + a.left, copy.bits + (size_t)y * copy.pitch + a.left * 4, (a.right - a.left) * 4);
    stale = joined(stale, a), empty_picture = copy.empty;
    copy.stage = TAKEN;
}

inline void window_thread() {
    WNDCLASSW wc{};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"layer";
    RegisterClassW(&wc);
    HWND w = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, wc.lpszClassName, L"layer", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, wc.hInstance, nullptr);
    bool usable = w && (game::on_wine() ? !getenv("GAMESCOPE_WAYLAND_DISPLAY") : SetWindowDisplayAffinity(w, NOT_IN_RECORDINGS) != 0);
    if (!usable) {
        if (w) DestroyWindow(w);
        state = UNSUPPORTED;
        return;
    }
    state = HIDDEN;
    bool shown = false;
    POINT at{LONG_MIN, LONG_MIN};
    const DWORD LOOK_EVERY_MS = 50;
    for (;;) {
        MsgWaitForMultipleObjects(1, &changed, FALSE, LOOK_EVERY_MS, QS_ALLINPUT);
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        HWND game = game_window;
        std::lock_guard<std::mutex> l(mx);
        take_copy();
        bool wanted = state == HIDDEN && !empty_picture && GetForegroundWindow() == game;
        POINT corner{0, 0};
        ClientToScreen(game, &corner);
        if (wanted && (has_area(stale) || corner.x != at.x || corner.y != at.y || !shown)) {
            POINT from{0, 0};
            const LONG WINE_TREATS_FULL_SCREEN_AS_NORMAL_WINDOW = game::on_wine() ? 1 : 0;
            SIZE size{picture_side.cx, picture_side.cy - WINE_TREATS_FULL_SCREEN_AS_NORMAL_WINDOW};
            BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
            UPDATELAYEREDWINDOWINFO info{sizeof info, nullptr, &corner, &size, picture_dc, &from, 0, &blend, ULW_ALPHA, whole || !has_area(stale) ? nullptr : &stale};
            if (UpdateLayeredWindowIndirect(w, &info)) stale = {}, whole = false, at = corner;
        }
        if (wanted == shown) continue;
        SetWindowPos(w, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | (wanted ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
        shown = wanted;
    }
}

inline bool apart(IDXGISwapChain* sc, HWND game, bool on) {
    if (!on) {
        if (state == HIDDEN || state == EXCLUSIVE) state = OFF;
        return false;
    }
    if (state == UNSUPPORTED) return false;
    game_window = game;
    if (!changed) {
        changed = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        state = STARTING;
        std::thread(window_thread).detach();
    }
    if (state == STARTING) return true;
    BOOL exclusive = FALSE;
    if (!game::on_wine()) sc->GetFullscreenState(&exclusive, nullptr);
    if (state != UNSUPPORTED) state = exclusive ? EXCLUSIVE : HIDDEN;
    return state == HIDDEN;
}

inline bool resize(ID3D11Device* dev, SIZE to) {
    if (canvas_view && to.cx == side.cx && to.cy == side.cy) return true;
    std::lock_guard<std::mutex> l(mx);
    drop(canvas_view), drop(canvas), drop(copy.texture);
    copy.stage = FREE, drawn = {}, drawn_look = 0, side = to;
    D3D11_TEXTURE2D_DESC d{};
    d.Width = to.cx, d.Height = to.cy, d.MipLevels = d.ArraySize = d.SampleDesc.Count = 1;
    d.Format = DXGI_FORMAT_B8G8R8A8_UNORM, d.BindFlags = D3D11_BIND_RENDER_TARGET;
    bool ok = SUCCEEDED(dev->CreateTexture2D(&d, nullptr, &canvas)) && SUCCEEDED(dev->CreateRenderTargetView(canvas, nullptr, &canvas_view));
    d.Usage = D3D11_USAGE_STAGING, d.BindFlags = 0, d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ok = ok && SUCCEEDED(dev->CreateTexture2D(&d, nullptr, &copy.texture));
    if (picture_dc) DeleteDC(picture_dc);
    if (picture) DeleteObject(picture);
    BITMAPINFO info{};
    info.bmiHeader = {sizeof info.bmiHeader, to.cx, -to.cy, 1, 32, BI_RGB};
    picture_dc = CreateCompatibleDC(nullptr), pixels = nullptr;
    picture = CreateDIBSection(picture_dc, &info, DIB_RGB_COLORS, (void**)&pixels, nullptr, 0);
    if (picture) SelectObject(picture_dc, picture);
    if (pixels) std::fill_n(pixels, (size_t)to.cx * to.cy, (uint32_t)empty_alpha() << 24);
    picture_side = to, stale = {}, empty_picture = whole = true;
    if (!ok || !pixels) drop(canvas_view);
    return canvas_view;
}

inline void collect(ID3D11DeviceContext* ctx) {
    if (copy.stage == TAKEN) ctx->Unmap(copy.texture, 0), copy.stage = FREE;
    if (copy.stage != DRAWING) return;
    D3D11_MAPPED_SUBRESOURCE m;
    HRESULT hr = ctx->Map(copy.texture, 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &m);
    if (hr == DXGI_ERROR_WAS_STILL_DRAWING) return;
    if (FAILED(hr)) return drawn_look = 0, void(copy.stage = FREE);
    copy.bits = (const uint8_t*)m.pData, copy.pitch = m.RowPitch, copy.stage = MAPPED;
    SetEvent(changed);
}

inline void draw(ID3D11Device* dev, ID3D11DeviceContext* ctx, ImDrawData* data, void (*render)(ImDrawData*)) {
    RECT client{};
    if (state != HIDDEN || !GetClientRect(game_window, &client) || !has_area(client) || !resize(dev, {client.right, client.bottom})) return;
    collect(ctx);
    size_t look = look_of(data);
    if (copy.stage != FREE || look == drawn_look || GetTickCount() - drawn_at < REDRAW_EVERY_MS) return;
    drawn_look = look, drawn_at = GetTickCount();
    ID3D11RenderTargetView* before = nullptr;
    ID3D11DepthStencilView* depth = nullptr;
    ctx->OMGetRenderTargets(1, &before, &depth);
    const float CLEAR[4] = {0, 0, 0, empty_alpha() / 255.0f};
    ctx->ClearRenderTargetView(canvas_view, CLEAR);
    RECT now{};
    if (data) {
        now = fit_to(data, side);
        ctx->OMSetRenderTargets(1, &canvas_view, nullptr);
        render(data);
    }
    copy.area = joined(drawn, now), copy.empty = !has_area(now), drawn = now;
    if (has_area(copy.area)) {
        D3D11_BOX box{(UINT)copy.area.left, (UINT)copy.area.top, 0, (UINT)copy.area.right, (UINT)copy.area.bottom, 1};
        ctx->CopySubresourceRegion(copy.texture, 0, box.left, box.top, 0, canvas, 0, &box);
        copy.stage = DRAWING;
    }
    ctx->OMSetRenderTargets(1, &before, depth);
    drop(before), drop(depth);
}
}
