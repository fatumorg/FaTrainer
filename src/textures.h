#pragma once
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wincodec.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "config.h"
#include "game.h"
#include "visuals.h"

namespace textures {

using game::rdv;
using game::wr;

const int MAX_SIDE = 4096;

struct Image {
    int w = 0, h = 0;
    std::vector<uint32_t> px;
    Image() = default;
    Image(int width, int height, uint32_t fill = 0) : w(width), h(height), px((size_t)width * height, fill) {}
    bool empty() const { return px.empty(); }
    bool holds(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h; }
    uint32_t& at(int x, int y) { return px[(size_t)y * w + x]; }
    uint32_t at(int x, int y) const { return px[(size_t)y * w + x]; }
};

inline uint32_t swap_red_blue(uint32_t c) { return (c & 0xff00ff00) | (c & 0xff) << 16 | (c >> 16 & 0xff); }

inline Image scaled(const Image& from, int w, int h) {
    if (from.empty() || w <= 0 || h <= 0) return {};
    if (from.w == w && from.h == h) return from;
    Image out(w, h);
    for (int y = 0; y < h; y++) {
        int y0 = (int)((int64_t)y * from.h / h), y1 = std::max(y0 + 1, (int)((int64_t)(y + 1) * from.h / h));
        for (int x = 0; x < w; x++) {
            int x0 = (int)((int64_t)x * from.w / w), x1 = std::max(x0 + 1, (int)((int64_t)(x + 1) * from.w / w));
            uint64_t sum[4] = {}, count = (uint64_t)(x1 - x0) * (y1 - y0);
            for (int sy = y0; sy < y1; sy++)
                for (int sx = x0; sx < x1; sx++) {
                    uint32_t c = from.at(sx, sy), a = c >> 24;
                    for (int i = 0; i < 3; i++) sum[i] += (c >> (8 * i) & 0xff) * a;
                    sum[3] += a;
                }
            uint32_t c = (uint32_t)(sum[3] / count) << 24;
            for (int i = 0; i < 3 && sum[3]; i++) c |= (uint32_t)(sum[i] / sum[3]) << (8 * i);
            out.at(x, y) = c;
        }
    }
    return out;
}

inline void stamp(Image& img, int cx, int cy, int size, uint32_t color) {
    int first = -(size - 1) / 2;
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++)
            if (img.holds(cx + first + x, cy + first + y)) img.at(cx + first + x, cy + first + y) = color;
}

inline void stroke(Image& img, int x0, int y0, int x1, int y1, int size, uint32_t color) {
    int steps = std::max({abs(x1 - x0), abs(y1 - y0), 1});
    for (int i = 0; i <= steps; i++) stamp(img, x0 + (x1 - x0) * i / steps, y0 + (y1 - y0) * i / steps, size, color);
}

inline void fill(Image& img, int x, int y, uint32_t color) {
    if (!img.holds(x, y) || img.at(x, y) == color) return;
    uint32_t old = img.at(x, y);
    std::vector<std::pair<int, int>> todo{{x, y}};
    img.at(x, y) = color;
    while (!todo.empty()) {
        auto [px, py] = todo.back();
        todo.pop_back();
        const int NEXT[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (auto& n : NEXT)
            if (img.holds(px + n[0], py + n[1]) && img.at(px + n[0], py + n[1]) == old) img.at(px + n[0], py + n[1]) = color, todo.push_back({px + n[0], py + n[1]});
    }
}

template <class T> struct Com {
    T* p = nullptr;
    Com() = default;
    Com(const Com&) = delete;
    Com& operator=(const Com&) = delete;
    ~Com() { if (p) p->Release(); }
    T* operator->() const { return p; }
    operator T*() const { return p; }
    T** out() { return &p; }
};

inline const GUID PIXELS_BGRA = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x0f}};
inline const GUID CONTAINER_PNG = {0x1b7cfaf4, 0x713f, 0x473c, {0xbb, 0xcd, 0x61, 0x37, 0x42, 0x5f, 0xae, 0xaf}};

inline IWICImagingFactory* png_factory() {
    static IWICImagingFactory* factory = [] {
        IWICImagingFactory* f = nullptr;
        using Create = HRESULT(WINAPI*)(UINT, IWICImagingFactory**);
        HMODULE dll = LoadLibraryA("windowscodecs.dll");
        auto create = dll ? (Create)GetProcAddress(dll, "WICCreateImagingFactory_Proxy") : nullptr;
        return create && SUCCEEDED(create(WINCODEC_SDK_VERSION, &f)) ? f : nullptr;
    }();
    return factory;
}

inline std::wstring wide_path(const std::string& path) {
    int n = MultiByteToWideChar(CP_ACP, 0, path.c_str(), -1, nullptr, 0);
    std::wstring out(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_ACP, 0, path.c_str(), -1, out.data(), n);
    return out;
}

inline Image load_png(const std::string& path) {
    Com<IWICBitmapDecoder> decoder;
    Com<IWICBitmapFrameDecode> frame;
    Com<IWICFormatConverter> pixels;
    UINT w = 0, h = 0;
    auto* f = png_factory();
    if (!f || FAILED(f->CreateDecoderFromFilename(wide_path(path).c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, decoder.out())) ||
        FAILED(decoder->GetFrame(0, frame.out())) || FAILED(frame->GetSize(&w, &h)) || !w || !h || w > (UINT)MAX_SIDE || h > (UINT)MAX_SIDE ||
        FAILED(f->CreateFormatConverter(pixels.out())) ||
        FAILED(pixels->Initialize(frame, PIXELS_BGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
        return {};
    Image img((int)w, (int)h);
    if (FAILED(pixels->CopyPixels(nullptr, w * 4, w * h * 4, (BYTE*)img.px.data()))) return {};
    for (auto& c : img.px) c = swap_red_blue(c);
    return img;
}

struct Frame { Image image; DWORD ms; };
const int MOST_FRAMES = 400, GIF_SIDE = 256;

struct GifReader {
    const std::string& bytes;
    size_t at = 0;
    bool ended() const { return at >= bytes.size(); }
    int byte() { return ended() ? 0 : (uint8_t)bytes[at++]; }
    int word() { int low = byte(); return low | byte() << 8; }
    std::string blocks() {
        std::string out;
        while (int n = byte()) out += bytes.substr(std::min(at, bytes.size()), n), at += n;
        return out;
    }
    std::vector<uint32_t> colors(int flags) {
        std::vector<uint32_t> out(flags & 0x80 ? 2 << (flags & 7) : 0);
        for (auto& c : out) {
            int r = byte(), g = byte(), b = byte();
            c = 0xff000000u | (uint32_t)b << 16 | (uint32_t)g << 8 | (uint32_t)r;
        }
        return out;
    }
};

inline std::vector<uint8_t> unpack_gif(const std::string& data, int least, size_t pixels) {
    const int CODES = 4096, NONE = -1;
    std::vector<uint8_t> out;
    if (least < 1 || least > 11) return out;
    std::vector<std::pair<int, uint8_t>> table(CODES, {NONE, 0});
    const int clear = 1 << least, end = clear + 1;
    for (int i = 0; i < clear; i++) table[i].second = (uint8_t)i;
    int bits = least + 1, next = end + 1, last = NONE, held = 0;
    uint32_t pool = 0;
    std::vector<uint8_t> run;
    for (size_t at = 0; out.size() < pixels;) {
        while (held < bits && at < data.size()) pool |= (uint32_t)(uint8_t)data[at++] << held, held += 8;
        if (held < bits) break;
        int code = pool & ((1 << bits) - 1);
        pool >>= bits, held -= bits;
        if (code == end) break;
        if (code == clear) {
            bits = least + 1, next = end + 1, last = NONE;
            continue;
        }
        if (code > next || (code == next && last == NONE)) break;
        run.clear();
        for (int c = code == next ? last : code; c != NONE; c = table[c].first) run.push_back(table[c].second);
        uint8_t first = run.back();
        out.insert(out.end(), run.rbegin(), run.rend());
        if (code == next) out.push_back(first);
        if (last != NONE && next < CODES) {
            table[next++] = {last, first};
            if (next == 1 << bits && bits < 12) bits++;
        }
        last = code;
    }
    out.resize(std::min(out.size(), pixels));
    return out;
}

inline std::vector<Frame> load_gif(const std::string& path) {
    const int CLEAR_AFTER = 2, RESTORE_AFTER = 3, SHORTEST_DELAY = 2, USUAL_DELAY = 10, PICTURE = 0x2c, EXTENSION = 0x21, TIMING = 0xf9;
    std::string bytes;
    if (!pak::read_file(path, bytes) || bytes.compare(0, 4, "GIF8")) return {};
    GifReader in{bytes, 6};
    int w = in.word(), h = in.word(), flags = in.byte();
    in.at += 2;
    if (w <= 0 || h <= 0 || w > MAX_SIDE || h > MAX_SIDE) return {};
    const auto shared = in.colors(flags);
    float fit = std::min(1.0f, (float)GIF_SIDE / std::max(w, h));
    int out_w = std::max(1, (int)(w * fit)), out_h = std::max(1, (int)(h * fit));
    Image canvas(w, h);
    std::vector<Frame> out;
    int after = 0, delay = USUAL_DELAY, clear_color = -1;
    while (!in.ended() && out.size() < (size_t)MOST_FRAMES) {
        int kind = in.byte();
        if (kind == EXTENSION) {
            bool timing = in.byte() == TIMING;
            std::string about = in.blocks();
            if (!timing || about.size() < 4) continue;
            after = about[0] >> 2 & 7, delay = (uint8_t)about[1] | (uint8_t)about[2] << 8, clear_color = about[0] & 1 ? (uint8_t)about[3] : -1;
            continue;
        }
        if (kind != PICTURE) break;
        int left = in.word(), top = in.word(), fw = in.word(), fh = in.word(), look = in.byte();
        auto own = in.colors(look);
        const auto& colors = own.empty() ? shared : own;
        int least = in.byte();
        std::string data = in.blocks();
        if (!fw || !fh || fw > MAX_SIDE || fh > MAX_SIDE) break;
        auto pixels = unpack_gif(data, least, (size_t)fw * fh);
        if (pixels.empty()) break;
        std::vector<int> rows;
        if (look & 0x40)
            for (auto [start, step] : {std::pair{0, 8}, {4, 8}, {2, 4}, {1, 2}})
                for (int y = start; y < fh; y += step) rows.push_back(y);
        Image before = after == RESTORE_AFTER ? canvas : Image();
        for (size_t i = 0; i < pixels.size(); i++) {
            int x = left + (int)(i % fw), row = (int)(i / fw), y = top + (rows.empty() ? row : rows[row]);
            if (pixels[i] != clear_color && pixels[i] < colors.size() && canvas.holds(x, y)) canvas.at(x, y) = colors[pixels[i]];
        }
        out.push_back({scaled(canvas, out_w, out_h), (DWORD)(delay < SHORTEST_DELAY ? USUAL_DELAY : delay) * 10});
        if (after == RESTORE_AFTER) canvas = std::move(before);
        if (after == CLEAR_AFTER)
            for (int y = 0; y < fh; y++)
                for (int x = 0; x < fw; x++)
                    if (canvas.holds(left + x, top + y)) canvas.at(left + x, top + y) = 0;
        after = 0, delay = USUAL_DELAY, clear_color = -1;
    }
    return out;
}

inline size_t frame_at(const std::vector<Frame>& frames, uint64_t ms) {
    uint64_t all = 0;
    for (auto& f : frames) all += f.ms;
    if (!all) return 0;
    ms %= all;
    size_t i = 0;
    while (ms >= frames[i].ms) ms -= frames[i++].ms;
    return i;
}

inline bool save_png(const std::string& path, const Image& img) {
    auto* f = png_factory();
    if (!f || img.empty()) return false;
    std::string tmp = path + ".tmp";
    {
        Com<IWICStream> file;
        Com<IWICBitmapEncoder> encoder;
        Com<IWICBitmapFrameEncode> frame;
        GUID format = PIXELS_BGRA;
        std::vector<uint32_t> bgra = img.px;
        for (auto& c : bgra) c = swap_red_blue(c);
        if (FAILED(f->CreateStream(file.out())) || FAILED(file->InitializeFromFilename(wide_path(tmp).c_str(), GENERIC_WRITE)) ||
            FAILED(f->CreateEncoder(CONTAINER_PNG, nullptr, encoder.out())) || FAILED(encoder->Initialize(file, WICBitmapEncoderNoCache)) ||
            FAILED(encoder->CreateNewFrame(frame.out(), nullptr)) || FAILED(frame->Initialize(nullptr)) || FAILED(frame->SetSize(img.w, img.h)) ||
            FAILED(frame->SetPixelFormat(&format)) || memcmp(&format, &PIXELS_BGRA, sizeof format) ||
            FAILED(frame->WritePixels(img.h, img.w * 4, img.w * img.h * 4, (BYTE*)bgra.data())) || FAILED(frame->Commit()) || FAILED(encoder->Commit()))
            return DeleteFileA(tmp.c_str()), false;
    }
    if (MoveFileExA(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) return true;
    return DeleteFileA(tmp.c_str()), false;
}

inline std::string file_key(std::string name) {
    size_t dot = name.rfind('.');
    if (dot != std::string::npos && dot > 0) name.resize(dot);
    for (char& c : name) c = strchr("\\/:*?\"<>|", c) || (unsigned char)c < 32 ? '_' : (char)tolower((unsigned char)c);
    return name;
}

inline std::string folder() {
    std::string ini = config::default_path();
    return ini.substr(0, ini.find_last_of("\\/") + 1) + "fatrainer_textures";
}

inline std::string png_path(const std::string& name) { return folder() + "\\" + file_key(name) + ".png"; }

inline std::string gif_path(const std::string& name) { return folder() + "\\" + file_key(name) + ".gif"; }

struct Custom { Image image; int version; std::vector<Frame> frames; };
inline std::map<std::string, Custom> customs;
inline int last_version = 0;
inline bool customs_loaded = false;
inline std::vector<std::string> unreadable;

inline void load_customs() {
    customs.clear(), unreadable.clear();
    customs_loaded = true;
    for (bool moving : {false, true}) {
        WIN32_FIND_DATAA found;
        HANDLE list = FindFirstFileA((folder() + (moving ? "\\*.gif" : "\\*.png")).c_str(), &found);
        if (list == INVALID_HANDLE_VALUE) continue;
        do {
            std::string path = folder() + "\\" + found.cFileName;
            std::vector<Frame> frames;
            if (moving) frames = load_gif(path);
            Image img = !moving ? load_png(path) : frames.empty() ? Image() : frames[0].image;
            if (frames.size() < 2) frames.clear();
            if (img.empty()) unreadable.push_back(found.cFileName);
            else customs[file_key(found.cFileName)] = {std::move(img), ++last_version, std::move(frames)};
        } while (FindNextFileA(list, &found));
        FindClose(list);
    }
}

inline bool has_gif(const std::string& name) { return GetFileAttributesA(gif_path(name).c_str()) != INVALID_FILE_ATTRIBUTES; }

inline bool keep_custom(const std::string& name, const Image& img) {
    CreateDirectoryA(folder().c_str(), nullptr);
    if (!save_png(png_path(name), img)) return false;
    customs[file_key(name)] = {img, ++last_version, {}};
    return true;
}

inline bool forget_custom(const std::string& name) {
    bool moving = has_gif(name);
    if (!DeleteFileA((moving ? gif_path(name) : png_path(name)).c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND) return false;
    customs.erase(file_key(name));
    if (Image img = moving ? load_png(png_path(name)) : Image(); !img.empty()) customs[file_key(name)] = {img, ++last_version, {}};
    return true;
}

inline bool has_level_picture() {
    const std::string EMBLEM = "legend_emblem_";
    auto it = customs.lower_bound(EMBLEM);
    return it != customs.end() && !it->first.compare(0, EMBLEM.size(), EMBLEM);
}

inline const Custom* custom_for(const std::string& key) {
    const std::string SMALL_EMBLEM = "legend_emblem_small_", BIG_EMBLEM = "legend_emblem_";
    auto it = customs.find(key);
    if (it == customs.end() && !key.compare(0, SMALL_EMBLEM.size(), SMALL_EMBLEM)) it = customs.find(BIG_EMBLEM + key.substr(SMALL_EMBLEM.size()));
    return it == customs.end() ? nullptr : &it->second;
}

const int UI_MANAGER = 0x28, UI_TREE = 0x3b8, NODE_LEFT = 0, NODE_RIGHT = 0x10, NODE_NAME = -0x18, NODE_VALUE = -8;
const int PIECE_TEXTURE = 0x18, PIECE_SHEET = 0x20, PIECE_SHEET_W = 0x30, PIECE_LEFT = 0x38;
const int TEXTURE_RENDER = 0x8, TEXTURE_NAME = 0x60, LIST_ITEMS = 0x8, LIST_COUNT = 0x10;
const int RENDER_ACTIVE = 0x0, RENDER_ACTIVE_COLOR = 0x8, RENDER_OWN = 0x18, RENDER_OWN_COLOR = 0x20;
const int MAX_NODES = 40000, MAX_TEXTURES = 100000, MAX_NAME = 128;
const char* const TEXTURE_LIST_CODE = "44 8D 47 05 48 8D 0D ? ? ? ? 48 0F 45 D0 48 8D 05 ? ? ? ? 45 33 C9";
inline uintptr_t vt_piece = 0, vt_texture = 0, texture_list = 0;

inline bool locate(uintptr_t engine) {
    if (!engine) return false;
    vt_piece = game::find_vtable(engine, "CUITextureDef");
    vt_texture = game::find_vtable(engine, "CTexture");
    if (auto hits = game::find_code(engine, TEXTURE_LIST_CODE, 2); hits.size() == 1) texture_list = game::rip_target(hits[0], 7, 11);
    return vt_piece && vt_texture && texture_list;
}

inline std::string name_at(uintptr_t text) {
    char name[MAX_NAME] = {};
    for (int n = 0; n < MAX_NAME - 1; n++)
        if (!game::rd(text + n, name + n, 1)) return "";
        else if (!name[n]) return name;
    return "";
}

struct Rect { float sheet_w, sheet_h, x0, x1, y0, y1; };
struct Place {
    uintptr_t texture = 0;
    int sheet_w = 0, sheet_h = 0, x = 0, y = 0, w = 0, h = 0;
    bool whole = false;
};
struct Found { std::string name; uintptr_t at; bool hud; };

inline bool texture_alive(uintptr_t t) { return t && t != ~(uintptr_t)0 && vt_texture && rdv<uintptr_t>(t) == vt_texture; }

template <class F> void each_texture(F f) {
    uintptr_t items = texture_list ? rdv<uintptr_t>(texture_list + LIST_ITEMS) : 0;
    uint32_t count = items ? rdv<uint32_t>(texture_list + LIST_COUNT) : 0;
    for (uint32_t i = 0; i < count && i < (uint32_t)MAX_TEXTURES; i++) {
        uintptr_t t = rdv<uintptr_t>(items + (uintptr_t)i * 8);
        if (texture_alive(t)) f(rdv<uintptr_t>(t + TEXTURE_NAME), t);
    }
}

inline uintptr_t sheet_named(const std::string& name) {
    const DWORD LIST_MS = 1000;
    static DWORD listed_at = 0;
    static std::map<std::string, uintptr_t> named;
    auto it = named.find(name);
    if (it != named.end() && texture_alive(it->second)) return it->second;
    if (listed_at && GetTickCount() - listed_at < LIST_MS) return 0;
    listed_at = std::max<DWORD>(GetTickCount(), 1), named.clear();
    each_texture([](uintptr_t text, uintptr_t at) { named[name_at(text)] = at; });
    it = named.find(name);
    return it != named.end() ? it->second : 0;
}

inline bool place_of(const Found& f, Place& out) {
    if (!f.hud) {
        out = {};
        out.texture = f.at, out.whole = true;
        return texture_alive(f.at);
    }
    Rect r{};
    if (rdv<uintptr_t>(f.at) != vt_piece || !game::rd(f.at + PIECE_SHEET_W, &r, sizeof r)) return false;
    float x0 = std::min(r.x0, r.x1), y0 = std::min(r.y0, r.y1), x1 = std::max(r.x0, r.x1), y1 = std::max(r.y0, r.y1);
    if (!(x0 >= 0 && y0 >= 0 && x1 > x0 && y1 > y0 && x1 <= r.sheet_w && y1 <= r.sheet_h && r.sheet_w <= 16384 && r.sheet_h <= 16384)) return false;
    out = {rdv<uintptr_t>(f.at + PIECE_TEXTURE), (int)r.sheet_w, (int)r.sheet_h, (int)x0, (int)y0, (int)(x1 - x0), (int)(y1 - y0), false};
    out.whole = !out.x && !out.y && out.w == out.sheet_w && out.h == out.sheet_h;
    if (!texture_alive(out.texture)) out.texture = sheet_named(name_at(rdv<uintptr_t>(f.at + PIECE_SHEET)));
    return texture_alive(out.texture);
}

inline const std::vector<uintptr_t>& hud_trees() {
    const DWORD LOOK_MS = 250;
    static DWORD looked_at = 0;
    static std::vector<uintptr_t> trees;
    if (looked_at && GetTickCount() - looked_at < LOOK_MS) return trees;
    std::vector<uintptr_t> screens;
    if (!visuals::live_screens(screens)) return trees;
    looked_at = std::max<DWORD>(GetTickCount(), 1), trees.clear();
    for (uintptr_t screen : screens) {
        uintptr_t engine = rdv<uintptr_t>(screen + visuals::UI_ENGINE_OBJECT), manager = engine ? rdv<uintptr_t>(engine + UI_MANAGER) : 0;
        if (uintptr_t tree = manager ? rdv<uintptr_t>(manager + UI_TREE) : 0) trees.push_back(tree);
    }
    std::sort(trees.begin(), trees.end());
    trees.erase(std::unique(trees.begin(), trees.end()), trees.end());
    return trees;
}

template <class F> void each_hud_picture(F f) {
    std::vector<uintptr_t> todo = hud_trees();
    for (int seen = 0; !todo.empty() && seen < MAX_NODES; seen++) {
        uintptr_t node = todo.back();
        todo.pop_back();
        if (!node) continue;
        uintptr_t piece = rdv<uintptr_t>(node + NODE_VALUE);
        if (piece && rdv<uintptr_t>(piece) == vt_piece) f(rdv<uintptr_t>(node + NODE_NAME), piece);
        todo.push_back(rdv<uintptr_t>(node + NODE_RIGHT));
        todo.push_back(rdv<uintptr_t>(node + NODE_LEFT));
    }
}

inline std::vector<Found> list_pictures(bool hud) {
    std::vector<Found> out;
    auto add = [&](uintptr_t name, uintptr_t at) {
        std::string s = name_at(name);
        if (!s.empty()) out.push_back({s, at, hud});
    };
    if (hud) each_hud_picture(add);
    else each_texture(add);
    std::sort(out.begin(), out.end(), [](const Found& a, const Found& b) { return a.name < b.name; });
    out.erase(std::unique(out.begin(), out.end(), [](const Found& a, const Found& b) { return a.name == b.name; }), out.end());
    return out;
}

inline ID3D11Device* dev = nullptr;
inline ID3D11DeviceContext* ctx = nullptr;

inline void use_device(ID3D11Device* device, ID3D11DeviceContext* context) { dev = device, ctx = context; }

inline std::vector<std::pair<DWORD, IUnknown*>> retired;
const DWORD RETIRE_MS = 2000;

inline void retire(IUnknown* p) {
    if (p) retired.push_back({GetTickCount(), p});
}

inline void release_retired() {
    while (!retired.empty() && GetTickCount() - retired.front().first > RETIRE_MS) retired.front().second->Release(), retired.erase(retired.begin());
}

struct Shaders { ID3D11VertexShader* vs = nullptr; ID3D11PixelShader* ps = nullptr; };

inline const Shaders& copy_shaders() {
    static const char CODE[] = "Texture2D t : register(t0); SamplerState s : register(s0);"
                               "struct V { float4 p : SV_Position; float2 uv : TEXCOORD0; };"
                               "V vs(uint i : SV_VertexID) { V o; o.uv = float2(i == 1 ? 2 : 0, i == 2 ? 2 : 0); o.p = float4(o.uv.x * 2 - 1, 1 - o.uv.y * 2, 0, 1); return o; }"
                               "float4 ps(V i) : SV_Target { return t.SampleLevel(s, i.uv, 0); }";
    static const Shaders shaders = [] {
        Shaders made;
        Com<ID3DBlob> vs, ps;
        if (dev && SUCCEEDED(D3DCompile(CODE, sizeof CODE - 1, nullptr, nullptr, nullptr, "vs", "vs_4_0", 0, 0, vs.out(), nullptr)) &&
            SUCCEEDED(D3DCompile(CODE, sizeof CODE - 1, nullptr, nullptr, nullptr, "ps", "ps_4_0", 0, 0, ps.out(), nullptr))) {
            dev->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &made.vs);
            dev->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &made.ps);
        }
        return made;
    }();
    return shaders;
}

inline bool color_format(ID3D11ShaderResourceView* view) {
    D3D11_SHADER_RESOURCE_VIEW_DESC d;
    view->GetDesc(&d);
    return d.Format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || d.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB || d.Format == DXGI_FORMAT_BC1_UNORM_SRGB ||
           d.Format == DXGI_FORMAT_BC2_UNORM_SRGB || d.Format == DXGI_FORMAT_BC3_UNORM_SRGB || d.Format == DXGI_FORMAT_BC7_UNORM_SRGB;
}

inline bool draw_copy(ID3D11ShaderResourceView* from, ID3D11Texture2D* to, int x, int y, int sheet_w, int sheet_h) {
    auto& sh = copy_shaders();
    D3D11_RENDER_TARGET_VIEW_DESC rd{};
    rd.Format = color_format(from) ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
    rd.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    Com<ID3D11RenderTargetView> target;
    Com<ID3D11DeviceContext> record;
    Com<ID3D11CommandList> commands;
    if (!sh.vs || !sh.ps || FAILED(dev->CreateRenderTargetView(to, &rd, target.out())) || FAILED(dev->CreateDeferredContext(0, record.out()))) return false;
    D3D11_VIEWPORT port{(float)-x, (float)-y, (float)sheet_w, (float)sheet_h, 0, 1};
    record->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    record->VSSetShader(sh.vs, nullptr, 0);
    record->PSSetShader(sh.ps, nullptr, 0);
    record->PSSetShaderResources(0, 1, &from);
    record->OMSetRenderTargets(1, &target.p, nullptr);
    record->RSSetViewports(1, &port);
    record->Draw(3, 0);
    if (FAILED(record->FinishCommandList(FALSE, commands.out()))) return false;
    ctx->ExecuteCommandList(commands, TRUE);
    return true;
}

inline ID3D11Texture2D* make_texture(int w, int h, bool mips, bool readable) {
    D3D11_TEXTURE2D_DESC d{};
    d.Width = w, d.Height = h, d.ArraySize = 1, d.SampleDesc.Count = 1, d.MipLevels = mips ? 0 : 1;
    d.Format = readable ? DXGI_FORMAT_R8G8B8A8_UNORM : DXGI_FORMAT_R8G8B8A8_TYPELESS;
    d.Usage = readable ? D3D11_USAGE_STAGING : D3D11_USAGE_DEFAULT;
    d.BindFlags = readable ? 0 : D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    d.CPUAccessFlags = readable ? D3D11_CPU_ACCESS_READ : 0;
    d.MiscFlags = mips ? D3D11_RESOURCE_MISC_GENERATE_MIPS : 0;
    ID3D11Texture2D* t = nullptr;
    return SUCCEEDED(dev->CreateTexture2D(&d, nullptr, &t)) ? t : nullptr;
}

inline ID3D11ShaderResourceView* view_of(ID3D11Texture2D* t, bool color) {
    D3D11_SHADER_RESOURCE_VIEW_DESC d{};
    d.Format = color ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
    d.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    d.Texture2D.MipLevels = (UINT)-1;
    ID3D11ShaderResourceView* v = nullptr;
    return SUCCEEDED(dev->CreateShaderResourceView(t, &d, &v)) ? v : nullptr;
}

inline void upload(ID3D11Texture2D* t, const Image& img, int x, int y) {
    D3D11_BOX box{(UINT)x, (UINT)y, 0, (UINT)(x + img.w), (UINT)(y + img.h), 1};
    ctx->UpdateSubresource(t, 0, &box, img.px.data(), img.w * 4, 0);
}

inline ID3D11ShaderResourceView* own_view(uintptr_t texture, uintptr_t* render = nullptr) {
    uintptr_t r = texture_alive(texture) ? rdv<uintptr_t>(texture + TEXTURE_RENDER) : 0, view = r ? rdv<uintptr_t>(r + RENDER_OWN) : 0;
    if (render) *render = r;
    return view && visuals::in_image_memory(rdv<uintptr_t>(view)) ? (ID3D11ShaderResourceView*)view : nullptr;
}

struct SourceSize { int w = 0, h = 0, mips = 0; };

inline SourceSize source_size(ID3D11ShaderResourceView* view) {
    D3D11_SHADER_RESOURCE_VIEW_DESC vd;
    view->GetDesc(&vd);
    Com<ID3D11Resource> resource;
    Com<ID3D11Texture2D> t;
    if (vd.ViewDimension != D3D11_SRV_DIMENSION_TEXTURE2D) return {};
    view->GetResource(resource.out());
    if (!resource.p || FAILED(resource->QueryInterface(__uuidof(ID3D11Texture2D), (void**)t.out()))) return {};
    D3D11_TEXTURE2D_DESC d;
    t->GetDesc(&d);
    return {(int)d.Width, (int)d.Height, (int)d.MipLevels};
}

inline Image read_picture(const Found& f) {
    Place p;
    auto* view = dev && place_of(f, p) ? own_view(p.texture) : nullptr;
    SourceSize source = view ? source_size(view) : SourceSize();
    if (!source.w) return {};
    if (!f.hud) p.w = p.sheet_w = source.w, p.h = p.sheet_h = source.h;
    if (p.w > MAX_SIDE || p.h > MAX_SIDE) return {};
    Com<ID3D11Texture2D> drawn, copy;
    drawn.p = make_texture(p.w, p.h, false, false), copy.p = make_texture(p.w, p.h, false, true);
    if (!drawn.p || !copy.p || !draw_copy(view, drawn, p.x, p.y, p.sheet_w, p.sheet_h)) return {};
    ctx->CopyResource(copy, drawn);
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(ctx->Map(copy, 0, D3D11_MAP_READ, 0, &m))) return {};
    Image img(p.w, p.h);
    for (int y = 0; y < p.h; y++) memcpy(&img.at(0, y), (const uint8_t*)m.pData + (size_t)y * m.RowPitch, (size_t)p.w * 4);
    ctx->Unmap(copy, 0);
    return img;
}

struct Patch { Place place; const Custom* custom; };
struct Moving { int x, y; std::vector<Frame> frames; size_t shown; };
struct Sheet {
    uintptr_t render = 0;
    ID3D11ShaderResourceView* views[2] = {};
    std::vector<int> versions;
    ID3D11Texture2D* texture = nullptr;
    std::vector<Moving> moving;
    bool mips = false;
};
inline std::map<uintptr_t, Sheet> sheets;

inline void put_back(uintptr_t texture, Sheet& s) {
    if (texture_alive(texture) && rdv<uintptr_t>(texture + TEXTURE_RENDER) == s.render) {
        uintptr_t own = rdv<uintptr_t>(s.render + RENDER_OWN), color = rdv<uintptr_t>(s.render + RENDER_OWN_COLOR);
        if (rdv<uintptr_t>(s.render + RENDER_ACTIVE) == (uintptr_t)s.views[0]) wr(s.render + RENDER_ACTIVE, own);
        if (rdv<uintptr_t>(s.render + RENDER_ACTIVE_COLOR) == (uintptr_t)s.views[1]) wr(s.render + RENDER_ACTIVE_COLOR, color ? color : own);
    }
    for (auto*& v : s.views) retire(v), v = nullptr;
    retire(s.texture), s.texture = nullptr;
}

inline void put_all_back() {
    for (auto& [texture, s] : sheets) put_back(texture, s);
    sheets.clear();
}

inline bool build_sheet(uintptr_t texture, const std::vector<Patch>& patches, Sheet& s) {
    auto* own = own_view(texture, &s.render);
    SourceSize source = own ? source_size(own) : SourceSize();
    if (!source.w) return false;
    uintptr_t color_at = rdv<uintptr_t>(s.render + RENDER_OWN_COLOR);
    bool color[2] = {color_format(own), color_at ? color_format((ID3D11ShaderResourceView*)color_at) : color_format(own)};
    bool whole = patches.size() == 1 && patches[0].place.whole;
    const Image& first = patches[0].custom->image;
    Com<ID3D11Texture2D> sheet;
    sheet.p = make_texture(whole ? first.w : source.w, whole ? first.h : source.h, source.mips > 1, false);
    if (!sheet.p) return false;
    auto keep_moving = [&](const Custom& c, int x, int y, int w, int h) {
        if (c.frames.empty()) return;
        Moving m{x, y, {}, 0};
        for (auto& f : c.frames) m.frames.push_back({scaled(f.image, w, h), f.ms});
        s.moving.push_back(std::move(m));
    };
    if (whole) upload(sheet, first, 0, 0), keep_moving(*patches[0].custom, 0, 0, first.w, first.h);
    else if (!draw_copy(own, sheet, 0, 0, source.w, source.h)) return false;
    for (auto& p : patches) {
        if (whole) break;
        float fx = (float)source.w / p.place.sheet_w, fy = (float)source.h / p.place.sheet_h;
        int x = (int)(p.place.x * fx), y = (int)(p.place.y * fy), w = (int)(p.place.w * fx), h = (int)(p.place.h * fy);
        if (w > 0 && h > 0 && x + w <= source.w && y + h <= source.h) upload(sheet, scaled(p.custom->image, w, h), x, y), keep_moving(*p.custom, x, y, w, h);
    }
    for (int i = 0; i < 2; i++) s.views[i] = view_of(sheet, color[i]);
    s.mips = source.mips > 1;
    if (s.mips && s.views[1]) ctx->GenerateMips(s.views[1]);
    if (!s.moving.empty()) sheet->AddRef(), s.texture = sheet;
    return s.views[0] && s.views[1];
}

inline void move_pictures(uint64_t ms) {
    for (auto& [at, s] : sheets) {
        bool changed = false;
        for (auto& m : s.moving) {
            size_t i = frame_at(m.frames, ms);
            if (i == m.shown) continue;
            m.shown = i, changed = true;
            upload(s.texture, m.frames[i].image, m.x, m.y);
        }
        if (changed && s.mips) ctx->GenerateMips(s.views[1]);
    }
}

inline void keep() {
    const DWORD KEEP_MS = 250, INDEX_MS = 2000;
    static DWORD kept_at = 0, indexed_at = 0;
    static int indexed_version = -1;
    static std::vector<uintptr_t> indexed_trees;
    static std::vector<Found> index;
    release_retired();
    visuals::own_level_pictures = config::cfg.custom_textures && has_level_picture();
    if (!dev || !vt_texture) return;
    if (!config::cfg.custom_textures) {
        if (!sheets.empty()) put_all_back();
        index.clear(), indexed_version = -1;
        return;
    }
    if (!customs_loaded) load_customs();
    move_pictures(GetTickCount64());
    DWORD now = GetTickCount();
    bool changed = indexed_version != last_version;
    if (!changed && now - kept_at < KEEP_MS) return;
    kept_at = now;
    const auto& trees = hud_trees();
    if (changed || trees != indexed_trees || now - indexed_at > INDEX_MS) {
        indexed_at = now, indexed_trees = trees, indexed_version = last_version;
        index.clear();
        std::map<std::string, bool> named;
        if (!customs.empty())
            for (bool hud : {true, false})
                for (auto& f : list_pictures(hud)) {
                    f.name = file_key(f.name);
                    if (custom_for(f.name) && named.insert({f.name, true}).second) index.push_back(f);
                }
    }
    std::map<uintptr_t, std::vector<Patch>> patches;
    for (auto& f : index) {
        Place p;
        const Custom* c = custom_for(f.name);
        if (c && place_of(f, p)) patches[p.texture].push_back({p, c});
    }
    for (auto it = sheets.begin(); it != sheets.end();) {
        if (patches.count(it->first)) ++it;
        else put_back(it->first, it->second), it = sheets.erase(it);
    }
    for (auto& [texture, list] : patches) {
        std::vector<int> versions;
        for (auto& p : list) versions.push_back(p.custom->version);
        auto it = sheets.find(texture);
        uintptr_t render = rdv<uintptr_t>(texture + TEXTURE_RENDER);
        if (it != sheets.end() && it->second.render == render && it->second.versions == versions && rdv<uintptr_t>(render + RENDER_ACTIVE) == (uintptr_t)it->second.views[0]) continue;
        if (it != sheets.end()) put_back(texture, it->second), sheets.erase(it);
        Sheet s;
        if (!build_sheet(texture, list, s)) {
            for (auto* v : s.views) retire(v);
            retire(s.texture);
            continue;
        }
        s.versions = versions;
        wr(s.render + RENDER_ACTIVE, (uintptr_t)s.views[0]);
        wr(s.render + RENDER_ACTIVE_COLOR, (uintptr_t)s.views[1]);
        sheets[texture] = std::move(s);
    }
}

struct Shown {
    ID3D11ShaderResourceView* view = nullptr;
    int w = 0, h = 0;
};

inline void show(Shown& s, const Image& img) {
    const int CRISP = 512;
    retire(s.view);
    s = {};
    if (img.empty() || !dev) return;
    int times = std::max(1, CRISP / std::max(img.w, img.h));
    Image big = scaled(img, img.w * times, img.h * times);
    Com<ID3D11Texture2D> t;
    t.p = make_texture(big.w, big.h, false, false);
    if (!t.p) return;
    upload(t, big, 0, 0);
    s = {view_of(t, false), img.w, img.h};
}

}
