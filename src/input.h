#pragma once
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>
#include <algorithm>
#include <atomic>
#include <map>
#include <mutex>
#include <vector>
#include "game.h"

namespace input {

using game::hook_import;

inline std::atomic<bool> blocked{false};
inline std::atomic<long> wheel{0};
#if !FATRAINER_VISUALS
inline std::atomic<bool> pointing{false};
inline std::atomic<long> point_x{0}, point_y{0};
#endif

#if FATRAINER_DEV
inline HWND focused = nullptr;
#endif
using GetStateFn = HRESULT(WINAPI*)(void*, DWORD, void*);
using GetDataFn = HRESULT(WINAPI*)(void*, DWORD, DIDEVICEOBJECTDATA*, DWORD*, DWORD);
using AsyncKeyFn = SHORT(WINAPI*)(int);
using KeyboardFn = BOOL(WINAPI*)(BYTE*);

struct Patched { void** vtable; GetStateFn get_state; GetDataFn get_data; };
inline Patched patched[8];
inline int patched_count = 0;
inline std::mutex kinds_mx;
inline std::map<void*, bool> is_mouse;
inline AsyncKeyFn real_async_key, real_key_state;
inline KeyboardFn real_keyboard_state;

struct Injected { BYTE at; bool mouse; DWORD until; bool down_sent, up_sent; };
inline std::mutex inject_mx;
inline std::vector<Injected> injected;
inline DWORD injected_sequence = 0x40000000;
const DWORD INJECT_FORGET = 1000;
#if !FATRAINER_VISUALS
inline std::atomic<long> look_x{0}, look_y{0};
#endif

inline bool held(BYTE dik) { return GetAsyncKeyState(MapVirtualKeyW(dik, MAPVK_VSC_TO_VK)) & 0x8000; }

inline void inject(BYTE at, bool mouse, DWORD ms) {
    std::lock_guard<std::mutex> l(inject_mx);
    injected.push_back({at, mouse, GetTickCount() + ms, false, false});
}

inline void press(BYTE dik, DWORD ms) { inject(dik, false, ms); }
inline void click(BYTE button, DWORD ms) {
    if (button < 8) inject(DIMOFS_BUTTON0 + button, true, ms);
}

inline void press_vk(int vk, DWORD ms) {
    const std::pair<int, BYTE> BUTTONS[] = {{VK_LBUTTON, 0}, {VK_RBUTTON, 1}, {VK_MBUTTON, 2}, {VK_XBUTTON1, 3}, {VK_XBUTTON2, 4}};
    for (auto [button, index] : BUTTONS)
        if (vk == button) return click(index, ms);
    UINT code = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    bool extended = (vk >= VK_PRIOR && vk <= VK_DOWN) || vk == VK_INSERT || vk == VK_DELETE || vk == VK_RCONTROL || vk == VK_RMENU;
    if (code) press((BYTE)(code | (extended ? 0x80 : 0)), ms);
}

inline void add_injected_state(BYTE* state, DWORD size = 256, bool mouse = false) {
    std::lock_guard<std::mutex> l(inject_mx);
    DWORD now = GetTickCount();
    for (auto& k : injected)
        if (k.mouse == mouse && k.at < size && (LONG)(k.until - now) > 0) state[k.at] = 0x80;
}

inline void add_injected_events(BYTE* data, DWORD size, DWORD* count, DWORD capacity, bool mouse = false) {
    std::lock_guard<std::mutex> l(inject_mx);
    DWORD now = GetTickCount();
    auto emit = [&](BYTE dik, bool down) {
        if (*count >= capacity || size < 16) return false;
        BYTE* e = data + *count * size;
        memset(e, 0, size);
        DWORD fields[4] = {dik, down ? 0x80u : 0u, now, injected_sequence++};
        memcpy(e, fields, sizeof fields);
        ++*count;
        return true;
    };
    for (auto& k : injected) {
        if (k.mouse != mouse) continue;
        if (!k.down_sent) k.down_sent = emit(k.at, true);
        if (k.down_sent && !k.up_sent && (LONG)(k.until - now) <= 0) k.up_sent = (!mouse && held(k.at)) || emit(k.at, false);
    }
    injected.erase(std::remove_if(injected.begin(), injected.end(),
                                  [&](const Injected& k) { return k.up_sent || (LONG)(now - k.until) > (LONG)INJECT_FORGET; }),
                   injected.end());
}

inline Patched* patch_for(void* device) {
    void** vt = *(void***)device;
    for (int i = 0; i < patched_count; i++)
        if (patched[i].vtable == vt) return &patched[i];
    return nullptr;
}

inline bool mouse_device(void* device) {
    std::lock_guard<std::mutex> l(kinds_mx);
    auto it = is_mouse.find(device);
    if (it != is_mouse.end()) return it->second;
    DIDEVCAPS caps{sizeof caps};
    bool mouse = SUCCEEDED(((IDirectInputDevice8W*)device)->GetCapabilities(&caps)) && GET_DIDEVICE_TYPE(caps.dwDevType) == DI8DEVTYPE_MOUSE;
    return is_mouse[device] = mouse;
}

inline HRESULT WINAPI blocked_state(void* device, DWORD size, void* data) {
    HRESULT r = patch_for(device)->get_state(device, size, data);
#if FATRAINER_DEV
    if (r == DIERR_NOTACQUIRED || r == DIERR_INPUTLOST) {
        if (data) memset(data, 0, size);
        r = DI_OK;
    }
#endif
    if (FAILED(r) || !data) return r;
    if (!blocked) {
        bool mouse = mouse_device(device);
#if !FATRAINER_VISUALS
        if (mouse && pointing && size >= sizeof(DIMOUSESTATE)) {
            auto* s = (DIMOUSESTATE*)data;
            point_x += s->lX, point_y += s->lY, s->lX = s->lY = 0;
        }
#endif
        if (mouse ? size >= sizeof(DIMOUSESTATE) : size == 256) add_injected_state((BYTE*)data, size, mouse);
#if !FATRAINER_VISUALS
        if (mouse && size >= sizeof(DIMOUSESTATE)) ((DIMOUSESTATE*)data)->lX += look_x.exchange(0), ((DIMOUSESTATE*)data)->lY += look_y.exchange(0);
#endif
        return r;
    }
    if (size >= sizeof(DIMOUSESTATE) && mouse_device(device)) wheel += ((DIMOUSESTATE*)data)->lZ;
    memset(data, 0, size);
    return r;
}

inline HRESULT WINAPI blocked_data(void* device, DWORD size, DIDEVICEOBJECTDATA* data, DWORD* count, DWORD flags) {
    DWORD capacity = count ? *count : 0;
    HRESULT r = patch_for(device)->get_data(device, size, data, count, flags);
#if FATRAINER_DEV
    if ((r == DIERR_NOTACQUIRED || r == DIERR_INPUTLOST) && count) *count = 0, r = DI_OK;
#endif
    if (FAILED(r) || !data || !count || (flags & DIGDD_PEEK)) return r;
    bool mouse = mouse_device(device);
    if (!blocked) {
#if !FATRAINER_VISUALS
        DWORD left = 0;
        bool point = mouse && pointing;
        for (DWORD i = 0; point && i < *count; i++) {
            auto* e = (DIDEVICEOBJECTDATA*)((BYTE*)data + i * size);
            if (e->dwOfs == DIMOFS_X) point_x += (LONG)e->dwData;
            else if (e->dwOfs == DIMOFS_Y) point_y += (LONG)e->dwData;
            else memmove((BYTE*)data + left++ * size, e, size);
        }
        if (point) *count = left;
#endif
#if !FATRAINER_VISUALS
        for (auto [axis, ofs] : {std::pair<std::atomic<long>*, DWORD>{&look_x, DIMOFS_X}, {&look_y, DIMOFS_Y}})
            if (mouse && *axis && *count < capacity && size >= sizeof(DIDEVICEOBJECTDATA)) {
                auto* e = (DIDEVICEOBJECTDATA*)((BYTE*)data + (*count)++ * size);
                *e = {ofs, (DWORD)axis->exchange(0), GetTickCount(), injected_sequence++, 0};
            }
#endif
        add_injected_events((BYTE*)data, size, count, capacity, mouse);
        return r;
    }
    DWORD kept = 0;
    for (DWORD i = 0; i < *count; i++) {
        auto* e = (DIDEVICEOBJECTDATA*)((BYTE*)data + i * size);
        if (mouse && e->dwOfs == DIMOFS_Z) wheel += (LONG)e->dwData;
        bool release = !(e->dwData & 0x80) && (!mouse || e->dwOfs >= DIMOFS_BUTTON0);
        if (release) memmove((BYTE*)data + kept++ * size, e, size);
    }
    *count = kept;
    return r;
}

#if FATRAINER_DEV
inline bool injected_vk(int vk) {
    const int MOUSE_VK[] = {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2};
    std::lock_guard<std::mutex> l(inject_mx);
    DWORD now = GetTickCount();
    for (auto& k : injected) {
        if ((LONG)(k.until - now) <= 0) continue;
        int at = k.mouse ? (k.at - DIMOFS_BUTTON0 < 5 ? MOUSE_VK[k.at - DIMOFS_BUTTON0] : 0) : (int)MapVirtualKeyW(k.at, MAPVK_VSC_TO_VK);
        if (at == vk) return true;
    }
    return false;
}
#else
inline bool injected_vk(int) { return false; }
#endif

inline SHORT WINAPI blocked_async_key(int vk) { return blocked ? 0 : injected_vk(vk) ? (SHORT)0x8001 : real_async_key(vk); }
inline SHORT WINAPI blocked_key_state(int vk) { return blocked ? 0 : injected_vk(vk) ? (SHORT)0xFF80 : real_key_state(vk); }
inline BOOL WINAPI blocked_keyboard_state(BYTE* keys) {
    BOOL r = real_keyboard_state(keys);
    if (blocked && r && keys) memset(keys, 0, 256);
    else if (r && keys)
        for (int vk = 1; vk < 256; vk++)
            if (injected_vk(vk)) keys[vk] |= 0x80;
    return r;
}

inline void patch_vtable(void* device) {
    void** vt = *(void***)device;
    if (patch_for(device) || patched_count >= 8) return;
    patched[patched_count++] = {vt, (GetStateFn)vt[9], (GetDataFn)vt[10]};
    DWORD old;
    VirtualProtect(&vt[9], 2 * sizeof(void*), PAGE_EXECUTE_READWRITE, &old);
    vt[9] = (void*)blocked_state;
    vt[10] = (void*)blocked_data;
    VirtualProtect(&vt[9], 2 * sizeof(void*), old, &old);
}

inline int install(HMODULE engine) {
    for (REFIID iid : {IID_IDirectInput8W, IID_IDirectInput8A}) {
        IDirectInput8W* di = nullptr;
        if (FAILED(DirectInput8Create(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION, iid, (void**)&di, nullptr))) continue;
        for (REFGUID dev : {GUID_SysMouse, GUID_SysKeyboard}) {
            IDirectInputDevice8W* d = nullptr;
            if (SUCCEEDED(di->CreateDevice(dev, &d, nullptr))) {
                patch_vtable(d);
                d->Release();
            }
        }
        di->Release();
    }
    if (auto p = hook_import(engine, "user32.dll", "GetAsyncKeyState", (void*)blocked_async_key)) real_async_key = (AsyncKeyFn)p;
    if (auto p = hook_import(engine, "user32.dll", "GetKeyState", (void*)blocked_key_state)) real_key_state = (AsyncKeyFn)p;
    if (auto p = hook_import(engine, "user32.dll", "GetKeyboardState", (void*)blocked_keyboard_state)) real_keyboard_state = (KeyboardFn)p;
#if FATRAINER_DEV
    hook_import(engine, "user32.dll", "GetFocus", (void*)+[]() -> HWND { return focused; });
#endif
    return patched_count;
}

}
