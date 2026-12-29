#pragma once
#include <windows.h>
#include <cstdio>
#include <atomic>
#include <cstdlib>
#include <string>
#include <vector>
#include "aim.h"
#include "loadout.h"
#include "cheats.h"
#include "game.h"
#include "input.h"

namespace probe {

using SetLevelFn = void(__fastcall*)(uintptr_t, int16_t, int);
inline SetLevelFn set_level_original = nullptr;

inline void __fastcall traced_set_level(uintptr_t container, int16_t level, int tree) {
    uintptr_t from = (uintptr_t)__builtin_return_address(0) - game::g.base;
    uint16_t before = tree >= 0 && tree < 8 ? game::rdv<uint16_t>(game::rdv<uintptr_t>(container + 0x40) + tree * 0x20 + 0x14) : 0;
    cheats::logf_hook("trace: SetLevel tree %d %u -> %d from gamedll+%llx container %llx", tree, before, level, (unsigned long long)from, (unsigned long long)container);
    set_level_original(container, level, tree);
}

using RestoreFn = void(__fastcall*)(uintptr_t, uintptr_t);
inline RestoreFn restore_original = nullptr;

inline void __fastcall traced_restore(uintptr_t container, uintptr_t src) {
    char line[256];
    int n = snprintf(line, sizeof line, "trace: restore from gamedll+%llx src %llx levels", (unsigned long long)((uintptr_t)__builtin_return_address(0) - game::g.base), (unsigned long long)src);
    for (int t = 0; t < 8; t++) n += snprintf(line + n, sizeof line - n, " %u/%u", game::rdv<uint16_t>(src + 0x890 + t * 2), game::rdv<uint32_t>(src + 0xa0c + t * 4));
    cheats::logf_hook("%s", line);
    restore_original(container, src);
}

inline bool trace_restore() {
    const uint8_t prologue[14] = {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x50, 0x10, 0x48, 0x89, 0x48, 0x08, 0x56, 0x41, 0x54};
    uintptr_t fn = game::g.base + 0xc41950;
    if (restore_original) return true;
    if (memcmp((const void*)fn, prologue, sizeof prologue)) return false;
    auto* trampoline = (uint8_t*)VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    memcpy(trampoline, prologue, sizeof prologue);
    cheats::absolute_jump(trampoline + sizeof prologue, fn + sizeof prologue);
    restore_original = (RestoreFn)trampoline;
    uint8_t patch[sizeof prologue];
    cheats::absolute_jump(patch, (uintptr_t)&traced_restore);
    cheats::write_code(fn, patch, sizeof patch);
    return true;
}

inline bool trace_set_level() {
    const uint8_t prologue[15] = {0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57, 0x48, 0x83, 0xEC, 0x20};
    uintptr_t fn = cheats::set_level_fn;
    if (set_level_original) return true;
    if (!fn || memcmp((const void*)fn, prologue, sizeof prologue)) return false;
    auto* trampoline = (uint8_t*)VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    memcpy(trampoline, prologue, sizeof prologue);
    cheats::absolute_jump(trampoline + sizeof prologue, fn + sizeof prologue);
    set_level_original = (SetLevelFn)trampoline;
    cheats::set_level_fn = (uintptr_t)trampoline;
    uint8_t patch[sizeof prologue];
    cheats::absolute_jump(patch, (uintptr_t)&traced_set_level);
    patch[14] = 0x90;
    cheats::write_code(fn, patch, sizeof patch);
    return true;
}

using game::rd;
using game::rdv;

inline std::string folder() {
    char p[MAX_PATH];
    GetModuleFileNameA(nullptr, p, MAX_PATH);
    std::string s = p;
    return s.substr(0, s.find_last_of("\\/") + 1);
}

struct Parser {
    const char* s;
    bool ok = true;
    void skip() { while (*s == ' ') s++; }
    uintptr_t symbol(const std::string& name) {
        uintptr_t gamedll = (uintptr_t)GetModuleHandleA("gamedll_x64_rwdi.dll"), engine = (uintptr_t)GetModuleHandleA("engine_x64_rwdi.dll");
        if (name == "g") return gamedll;
        if (name == "eng") return engine;
        if (name == "player") return cheats::player;
        if (name == "local") return cheats::local_object();
        if (name == "game") return cheats::profile_root ? rdv<uintptr_t>(cheats::profile_root) : 0;
        if (name == "profile") return cheats::game_profile();
        if (name == "params") return cheats::params_root;
        if (name == "tools") return visuals::tools_global ? rdv<uintptr_t>(visuals::tools_global) : 0;
        if (name.rfind("vt:", 0) == 0) return game::find_vtable(gamedll, name.substr(3).c_str());
        ok = false;
        return 0;
    }
    uintptr_t term() {
        skip();
        if (*s == '[') {
            s++;
            uintptr_t v = expr();
            skip();
            if (*s == ']') s++;
            else ok = false;
            return rdv<uintptr_t>(v);
        }
        std::string name;
        while (isalnum((unsigned char)*s) || *s == '_' || *s == ':' || *s == '@' || *s == '?' || *s == '$') name += *s++;
        bool hex = !name.empty() && name.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos;
        if (hex && name != "g") return strtoull(name.c_str(), nullptr, 16);
        return symbol(name);
    }
    uintptr_t expr() {
        uintptr_t v = term();
        for (;;) {
            skip();
            if (*s == '+') s++, v += term();
            else if (*s == '-') s++, v -= term();
            else return v;
        }
    }
};

inline std::string hex_dump(uintptr_t a, size_t n) {
    std::vector<uint8_t> b(n);
    if (!rd(a, b.data(), n)) return "  unreadable\n";
    std::string out;
    for (size_t i = 0; i < n; i += 16) {
        char line[200];
        int k = snprintf(line, sizeof line, "  +%03zx:", i);
        for (size_t j = 0; j < 16 && i + j < n; j += 8) {
            uint64_t q;
            memcpy(&q, &b[i + j], 8);
            k += snprintf(line + k, sizeof line - k, " %016llx", (unsigned long long)q);
        }
        k += snprintf(line + k, sizeof line - k, "  |");
        for (size_t j = 0; j < 16 && i + j < n; j += 4) {
            float f;
            memcpy(&f, &b[i + j], 4);
            k += snprintf(line + k, sizeof line - k, " %.4g", f);
        }
        out += line;
        out += '\n';
    }
    return out;
}

struct Watch { uintptr_t at = 0; std::vector<int> offsets; DWORD until = 0; std::vector<uint32_t> last; FILE* out = nullptr; };
inline Watch watch;
inline std::mutex watch_mx;

inline void watch_frame() {
    std::lock_guard<std::mutex> l(watch_mx);
    if (!watch.out) return;
    if (GetTickCount() > watch.until) {
        fclose(watch.out), watch.out = nullptr;
        return;
    }
    std::vector<uint32_t> now;
    for (int off : watch.offsets) now.push_back(rdv<uint32_t>(watch.at + off, 0xdeadbeef));
    if (now == watch.last) return;
    watch.last = now;
    fprintf(watch.out, "%lu", (unsigned long)GetTickCount());
    for (size_t i = 0; i < now.size(); i++) {
        float f;
        memcpy(&f, &now[i], 4);
        fprintf(watch.out, " +%x=%d/%.4g", watch.offsets[i], (int)now[i], f);
    }
    fprintf(watch.out, "\n");
    fflush(watch.out);
}

struct Break { std::atomic<uintptr_t> at{0}; uint8_t original = 0; DWORD until = 0; std::atomic<int> hits{0}; };
const int HIT_FRAMES = 8;
const int HIT_XMM = 4, HIT_ARGS = 4, FIRST_STACK_ARG = 0x28;
struct Hit { uintptr_t at, ret, rcx, rdx, r8, r9; DWORD thread, tick; uintptr_t stack[HIT_FRAMES]; uintptr_t rax; float xmm[HIT_XMM]; uintptr_t args[HIT_ARGS]; };
const int BREAKS = 4, HITS = 256;
inline Break breaks[BREAKS];
inline Hit hits[HITS];
inline std::atomic<unsigned> hits_written{0}, hits_read{0};
inline thread_local Break* rearm = nullptr;

inline LONG CALLBACK on_break(EXCEPTION_POINTERS* e) {
    CONTEXT* c = e->ContextRecord;
    DWORD code = e->ExceptionRecord->ExceptionCode;
    if (code == EXCEPTION_SINGLE_STEP && rearm) {
        Break* b = rearm;
        rearm = nullptr;
        const uint8_t int3 = 0xCC;
        if (b->at && GetTickCount() < b->until) cheats::write_code(b->at, &int3, 1);
        c->EFlags &= ~0x100u;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (code != EXCEPTION_BREAKPOINT) return EXCEPTION_CONTINUE_SEARCH;
    uintptr_t at = (uintptr_t)e->ExceptionRecord->ExceptionAddress;
    for (Break& b : breaks) {
        if (b.at != at) continue;
        b.hits++;
        unsigned slot = hits_written.fetch_add(1);
        if (slot - hits_read < HITS) {
            Hit& h = hits[slot % HITS];
            h = {at, rdv<uintptr_t>(c->Rsp), c->Rcx, c->Rdx, c->R8, c->R9, GetCurrentThreadId(), GetTickCount(), {}, c->Rax, {}, {}};
            const M128A* x = &c->Xmm0;
            for (int i = 0; i < HIT_XMM; i++) memcpy(&h.xmm[i], &x[i], sizeof(float));
            for (int i = 0; i < HIT_ARGS; i++) h.args[i] = rdv<uintptr_t>(c->Rsp + FIRST_STACK_ARG + i * 8);
            CONTEXT u = *c;
            for (int i = 0; i < HIT_FRAMES && u.Rip; i++) {
                DWORD64 image = 0, frame = 0;
                void* data = nullptr;
                auto* fn = RtlLookupFunctionEntry(u.Rip, &image, nullptr);
                if (!fn) break;
                RtlVirtualUnwind(UNW_FLAG_NHANDLER, image, u.Rip, fn, &u, &data, &frame, nullptr);
                h.stack[i] = u.Rip;
            }
        }
        cheats::write_code(at, &b.original, 1);
        c->Rip = at;
        c->EFlags |= 0x100u;
        rearm = &b;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

inline void break_frame() {
    for (Break& b : breaks)
        if (b.at && GetTickCount() >= b.until) {
            uintptr_t at = b.at.exchange(0);
            if (at && *(uint8_t*)at == 0xCC) cheats::write_code(at, &b.original, 1);
            cheats::logf_hook("bp: %llx ended after %d hits", (unsigned long long)(at - game::g.base), b.hits.load());
        }
    for (unsigned end = hits_written; hits_read != end; hits_read++) {
        const Hit& h = hits[hits_read % HITS];
        std::string stack;
        for (uintptr_t f : h.stack) {
            if (!f) break;
            char frame[32];
            snprintf(frame, sizeof frame, " <%llx", (unsigned long long)(f - game::g.base));
            stack += frame;
        }
        std::string regs;
        char part[64];
        for (int i = 0; i < HIT_XMM; i++) snprintf(part, sizeof part, " xmm%d %g", i, h.xmm[i]), regs += part;
        for (int i = 0; i < HIT_ARGS; i++) {
            float f;
            memcpy(&f, &h.args[i], sizeof f);
            snprintf(part, sizeof part, " arg%d %llx/%g", 5 + i, (unsigned long long)h.args[i], f);
            regs += part;
        }
        cheats::logf_hook("bp: gamedll+%llx thread %lu from gamedll+%llx rcx %llx (%s) rdx %llx r8 %llx r9 %llx rax %llx%s stack%s",
                          (unsigned long long)(h.at - game::g.base), (unsigned long)h.thread, (unsigned long long)(h.ret - game::g.base), (unsigned long long)h.rcx,
                          game::class_name(h.rcx).c_str(), (unsigned long long)h.rdx, (unsigned long long)h.r8, (unsigned long long)h.r9, (unsigned long long)h.rax,
                          regs.c_str(), stack.c_str());
    }
}

inline std::string set_break(uintptr_t at, double seconds) {
    static PVOID handler = AddVectoredExceptionHandler(1, on_break);
    (void)handler;
    for (Break& b : breaks) {
        if (b.at) continue;
        b.original = *(uint8_t*)at, b.until = GetTickCount() + (DWORD)(seconds * 1000), b.hits = 0;
        b.at = at;
        const uint8_t int3 = 0xCC;
        cheats::write_code(at, &int3, 1);
        char line[96];
        snprintf(line, sizeof line, "  breaking at %llx for %.0f s\n", (unsigned long long)at, seconds);
        return line;
    }
    return "  all breakpoints in use\n";
}

inline std::string run(const std::string& line) {
    char cmd[16] = {};
    int used = 0;
    if (sscanf(line.c_str(), "%15s %n", cmd, &used) < 1) return "";
    Parser p{line.c_str() + used};
    std::string c = cmd, out = "> " + line + "\n";
    char b[512];
    if (c == "r") {
        uintptr_t a = p.expr();
        size_t n = strtoul(p.s, nullptr, 16);
        snprintf(b, sizeof b, "  %llx %s\n", (unsigned long long)a, game::class_name(a).c_str());
        return out + b + hex_dump(a, n ? n : 0x40);
    }
    if (c == "c") {
        uintptr_t a = p.expr();
        snprintf(b, sizeof b, "  %llx -> %llx %s\n", (unsigned long long)a, (unsigned long long)rdv<uintptr_t>(a), game::class_name(rdv<uintptr_t>(a)).c_str());
        return out + b;
    }
    if (c == "classes") {
        uintptr_t a = p.expr();
        size_t n = strtoul(p.s, nullptr, 16);
        for (size_t off = 0; off < (n ? n : 0x100); off += 8) {
            uintptr_t v = rdv<uintptr_t>(a + off);
            std::string name = v ? game::class_name(v) : "?";
            if (name != "?") snprintf(b, sizeof b, "  +%zx %llx %s\n", off, (unsigned long long)v, name.c_str()), out += b;
        }
        return out;
    }
    if (c == "f" || c == "i" || c == "q" || c == "b") {
        uintptr_t a = p.expr();
        bool done = c == "f" ? game::wr<float>(a, (float)atof(p.s)) : c == "i" ? game::wr<int>(a, atoi(p.s)) : c == "b" ? game::wr<uint8_t>(a, (uint8_t)strtoul(p.s, nullptr, 16)) : game::wr<uint64_t>(a, strtoull(p.s, nullptr, 16));
        return out + (done ? "  written\n" : "  failed\n");
    }
    if (c == "call") {
        uintptr_t fn = p.expr();
        uintptr_t args[6] = {};
        for (int i = 0; i < 6; i++) {
            p.skip();
            if (!*p.s) break;
            args[i] = p.expr();
        }
        uintptr_t gamedll = (uintptr_t)GetModuleHandleA("gamedll_x64_rwdi.dll");
        if (!p.ok || !fn || fn == gamedll) return out + "  bad address\n";
        auto f = (uintptr_t(__fastcall*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t))fn;
        uintptr_t r = f(args[0], args[1], args[2], args[3], args[4], args[5]);
        snprintf(b, sizeof b, "  returned %llx\n", (unsigned long long)r);
        return out + b;
    }
    if (c == "cheat") {
        char key[64] = {};
        int on = 0;
        sscanf(p.s, "%63s %d", key, &on);
        cheats::Cheat* ch = cheats::find(key);
        if (ch) ch->on = on != 0;
        return out + (ch ? "  set\n" : "  no such cheat\n");
    }
    if (c == "pvp") {
        auto& pv = config::cfg.pvp;
        int e[4], instant;
        if (sscanf(p.s, "%d %d %d %d %d", &e[0], &e[1], &e[2], &e[3], &instant) == 5)
            for (int i = 0; i < 4; i++) pv.evade[i] = e[i], pv.instant = instant != 0;
        char b[96];
        snprintf(b, sizeof b, "  evade %d %d %d %d, instant %d\n", pv.evade[0], pv.evade[1], pv.evade[2], pv.evade[3], (int)pv.instant);
        return out + b;
    }
    if (c == "tweak") {
        char key[64] = {};
        float f = 1;
        sscanf(p.s, "%63s %f", key, &f);
        cheats::Tweak* t = cheats::find_tweak(key);
        if (t) t->factor = f;
        return out + (t ? "  set\n" : "  no such tweak\n");
    }
    if (c == "key" || c == "mouse") {
        unsigned code = 0, ms = 100;
        if (sscanf(p.s, c == "key" ? "%x %u" : "%u %u", &code, &ms) < 1 || code > (c == "key" ? 0xffu : 7u)) return out + "  bad input\n";
        if (c == "key") input::press((BYTE)code, ms);
        else input::click((BYTE)code, ms);
        return out + "  pressed\n";
    }
    if (c == "findtext") {
        std::string want = p.s;
        for (auto& ch : want) ch = (char)tolower((unsigned char)ch);
        std::vector<uintptr_t> texts;
        for (auto& of_class : game::scan(visuals::engine_text_vtables)) texts.insert(texts.end(), of_class.begin(), of_class.end());
        int shown = 0;
        for (uintptr_t t : texts) {
            visuals::TtlText raw = rdv<visuals::TtlText>(t + visuals::TEXT_RAW), wide = rdv<visuals::TtlText>(t + visuals::TEXT_RAW + 0x10);
            std::string r(raw.text && raw.size < 400 ? raw.size : 0, '\0'), w;
            if (!r.empty()) game::rd((uintptr_t)raw.text, r.data(), r.size());
            for (uint32_t i = 0; wide.text && i < wide.size && i < 400; i++) w += (char)rdv<uint16_t>((uintptr_t)wide.text + i * 2);
            std::string lw = w;
            for (auto& ch : lw) ch = (char)tolower((unsigned char)ch);
            if (lw.find(want) == std::string::npos || shown++ > 30) continue;
            snprintf(b, sizeof b, "  %llx raw [%s] wide [%s]\n", (unsigned long long)t, r.c_str(), w.c_str());
            out += b;
        }
        snprintf(b, sizeof b, "  %zu texts\n", texts.size());
        return out + b;
    }
    if (c == "text") {
        char key[128] = {};
        sscanf(p.s, "%127s", key);
        auto w = visuals::text_written.find(key);
        snprintf(b, sizeof b, "  [%s] written %s, kind %d, code %s\n", visuals::narrow(visuals::shown_text(key)).c_str(),
                 w == visuals::text_written.end() ? "no" : w->second.from.c_str(), visuals::text_kind(key), visuals::kind_code(visuals::text_kind(key)).c_str());
        return out + b;
    }
    if (c == "findwide") {
        std::string want = p.s;
        std::vector<uint8_t> needle;
        for (char ch : want) needle.push_back((uint8_t)ch), needle.push_back(0);
        int n = 0;
        game::each_heap_chunk([&](const uint64_t* q, uintptr_t at, size_t len) {
            const uint8_t* bytes = (const uint8_t*)q;
            for (size_t i = 0; n < 20 && i + needle.size() <= len; i += 2)
                if (!memcmp(bytes + i, needle.data(), needle.size())) {
                    uintptr_t hit = at + i;
                    std::string owner = "?";
                    for (size_t back = 0; back < 0x1000 && owner == "?"; back += 8) {
                        uintptr_t v = rdv<uintptr_t>((hit & ~(uintptr_t)7) - back);
                        std::string name = v ? game::class_name(v) : "?";
                        if (name != "?") snprintf(b, sizeof b, "%s at -%zx (%llx)", name.c_str(), back, (unsigned long long)((hit & ~(uintptr_t)7) - back)), owner = b;
                    }
                    snprintf(b, sizeof b, "  %llx in %s\n", (unsigned long long)hit, owner.c_str());
                    out += b, n++;
                }
        });
        return out;
    }
    if (c == "enemies") {
        cheats::Vec3 me = cheats::player_position();
        std::lock_guard<std::mutex> l(cheats::modules_mx);
        int n = 0;
        for (uintptr_t m : cheats::enemy_modules) {
            uintptr_t owner = rdv<uintptr_t>(m + cheats::MODULE_OWNER);
            cheats::Vec3 at;
            float health = rdv<float>(m + cheats::MODULE_HEALTH, NAN);
            if (!(health > 0) || !cheats::position_of(owner + game::g.human_control, &at) || n++ > 30) continue;
            snprintf(b, sizeof b, "  %llx %s health %.0f at %.1f %.1f %.1f (%.1f m)\n", (unsigned long long)owner, game::class_name(owner).c_str(), health, at.x, at.y, at.z, cheats::distance(me, at));
            out += b;
        }
        return out;
    }
    if (c == "aim") {
        float m[16];
        cheats::Vec3 me = cheats::player_position();
        if (!cheats::view_matrix(m)) return out + "  no camera\n";
        std::lock_guard<std::mutex> l(cheats::modules_mx);
        float best = 1e9f, bx = 0, by = 0, bd = 0, bh = 0;
        for (uintptr_t mod : cheats::enemy_modules) {
            uintptr_t owner = rdv<uintptr_t>(mod + cheats::MODULE_OWNER);
            cheats::Vec3 at;
            float health = rdv<float>(mod + cheats::MODULE_HEALTH, NAN), sx, sy;
            if (!(health > 0) || !cheats::position_of(owner + game::g.human_control, &at) || fabsf(at.y - me.y) > 3) continue;
            at.y += 1.5f;
            float d = cheats::distance(me, at);
            if (d < 1.5f || d > 30 || !cheats::to_screen(m, at, 2560, 1440, sx, sy)) continue;
            float off = fabsf(sx - 1280);
            if (off < best) best = off, bx = sx, by = sy, bd = d, bh = health;
        }
        snprintf(b, sizeof b, "  %s %.0f %.0f %.1f %.0f\n", best < 1e9f ? "target" : "none", bx - 1280, by - 720, bd, bh);
        return out + b;
    }
    auto desc_id = [](uintptr_t d) -> std::string {
        auto* info = d ? game::str_at(rdv<uintptr_t>(d + game::g.desc_name)) : nullptr;
        return d ? info ? info->id : "?" : "-";
    };
    auto desc_named = [](const char* id) -> uintptr_t {
        auto d = game::g.descs.find(id);
        return d == game::g.descs.end() ? 0 : d->second;
    };
    if (c == "items") {
        for (auto& inv : game::g.invs) {
            if (inv.kind != game::K_BACKPACK && inv.kind != game::K_STASH) continue;
            for (auto& it : inv.items) {
                auto m = game::item_mods(it.addr);
                std::string parts;
                for (auto part : m.parts) parts += " " + desc_id(part);
                snprintf(b, sizeof b, "  %s %llx %s slots %d rarity %d mod %s parts%s cache %llx\n", game::KIND_NAMES[inv.kind], (unsigned long long)it.addr,
                         desc_id(game::item_desc(it)).c_str(), game::upgrade_slots(game::item_desc(it)), game::rarity(it.addr, game::item_desc(it)),
                         desc_id(m.mod).c_str(), parts.c_str(), (unsigned long long)rdv<uintptr_t>(it.addr + 0xa0));
                out += b;
            }
        }
        return out + "  " + game::mods_report() + "\n";
    }
    if (c == "upgrade" || c == "mod") {
        uintptr_t item = p.expr();
        int slot = 0;
        char id[96] = {};
        if (c == "upgrade") sscanf(p.s, "%d %95s", &slot, id);
        else sscanf(p.s, "%95s", id);
        auto m = game::item_mods(item);
        uintptr_t d = strcmp(id, "none") ? desc_named(id) : 0;
        if (c == "mod") m.mod = d;
        else if (slot >= 0 && slot < game::MAX_UPGRADES) {
            if ((int)m.parts.size() <= slot) m.parts.resize(slot + 1, 0);
            m.parts[slot] = d;
        }
        snprintf(b, sizeof b, "  rebuild %s\n", game::rebuild_item(item, m.mod, m.parts) ? "done" : "refused");
        return out + b;
    }
    if (c == "effect") {
        char id[96] = {};
        int type = 0, level = 0;
        sscanf(p.s, "%95s %d %d", id, &type, &level);
        uintptr_t d = desc_named(id);
        bool done = level >= 0 && game::set_mod_effect(d, type, level);
        std::string now;
        for (int t = 0; t < game::ELEMENTAL_TYPES; t++)
            if (int l = game::mod_effect_level(d, t)) now += " " + std::to_string(t) + ":" + std::to_string(l);
        snprintf(b, sizeof b, "  %s, effects%s masks %llx %llx\n", done ? "set" : "unchanged", now.c_str(), (unsigned long long)rdv<uint64_t>(d + game::BLUEPRINT_MASKS),
                 (unsigned long long)rdv<uint64_t>(d + game::BLUEPRINT_MASKS + 8));
        return out + b;
    }
    if (c == "uv") {
        snprintf(b, sizeof b, "  %zu lights, lost %d, scanning %d\n", visuals::uv_originals.size(), (int)visuals::uv_lost, (int)game::g.scanning);
        out += b;
        for (auto& [desc, o] : visuals::uv_originals) {
            float v[3] = {};
            game::rd(desc + visuals::FLASH_COLORS[0], v, sizeof v);
            snprintf(b, sizeof b, "  %s %.0f %.0f %.0f, held by the game %d\n", o.item->id, v[0], v[1], v[2], (int)game::holds_item(desc, o.item));
            out += b;
        }
        return out;
    }
    if (c == "rescan") {
        game::refresh();
        return out + "  " + game::g.status + "\n";
    }
    if (c == "swap") {
        int a = 0, b1 = 0, d = 0, e = 0;
        bool done = sscanf(p.s, "%d %d %d %d", &a, &b1, &d, &e) == 4 && loadout::swap_places && loadout::swap_places(cheats::player, a, b1, d, e);
        return out + (done ? "  swapped\n" : "  refused\n");
    }
    if (c == "switchset") {
        int mode = 0;
        sscanf(p.s, "%d %f", &mode, &config::cfg.crossbow_delay), config::cfg.switch_mode = mode;
        loadout::switch_weapon();
        return out + "  switched\n";
    }
    if (c == "weapons") {
        auto name = [](uintptr_t item) -> const char* {
            uintptr_t d = item ? rdv<uintptr_t>(item + cheats::ITEM_DESC) : 0;
            auto* info = d && game::g.desc_name >= 0 ? game::str_at(rdv<uintptr_t>(d + game::g.desc_name)) : nullptr;
            return info ? info->id : "-";
        };
        for (auto& w : loadout::weapons(cheats::player)) snprintf(b, sizeof b, "  place %d index %d sort %d loaded %d %s\n", w.place, w.index, w.sort, w.loaded, name(w.item)), out += b;
        snprintf(b, sizeof b, "  held %d last %d\n", loadout::held_slot(cheats::player), loadout::last_slot);
        return out + b;
    }
    if (c == "give") {
        char id[96] = {};
        int n = 1, kind = game::K_BACKPACK;
        sscanf(p.s, "%95s %d %d", id, &n, &kind);
        auto d = game::g.descs.find(id);
        int into = d == game::g.descs.end() ? -2 : game::give_anywhere((game::Kind)std::clamp(kind, 0, game::K_COUNT - 1), d->second, n);
        snprintf(b, sizeof b, "  gave into %d\n", into);
        return out + b;
    }
    if (c == "cheat") {
        char key[64] = {};
        int on = 1;
        sscanf(p.s, "%63s %d", key, &on);
        auto* ch = cheats::find(key);
        if (!ch) return out + "  no such cheat\n";
        ch->on = on != 0;
        return out + "  set\n";
    }
    if (c == "tweak") {
        char key[64] = {};
        float f = 1;
        sscanf(p.s, "%63s %f", key, &f);
        auto* t = cheats::find_tweak(key);
        if (!t) return out + "  no such tweak\n";
        t->factor = f;
        return out + "  set\n";
    }
    if (c == "level") {
        int tree = 0, level = -1;
        sscanf(p.s, "%d %d", &tree, &level);
        if (level >= 0) cheats::set_tree_level(tree, level);
        snprintf(b, sizeof b, "  tree %d level %d xp %u start %u span %u\n", tree, cheats::tree_level(tree), cheats::tree_xp(tree), cheats::tree_level_start(tree), cheats::tree_span(tree));
        return out + b;
    }
    if (c == "providers") {
        if (p.s[0] == 0) {
            cheats::probe_provider_id = -1;
            std::lock_guard<std::mutex> l(cheats::probe_provider_mx);
            for (auto& [provider, count] : cheats::probe_provider_counts) {
                snprintf(b, sizeof b, "  provider %llx reads %d\n", (unsigned long long)provider, count);
                out += b;
                uintptr_t holders[2] = {cheats::player, cheats::profile_player()};
                for (uintptr_t holder : holders)
                    for (size_t off = 0; holder && off < 0x2000; off += 8)
                        if (rdv<uintptr_t>(holder + off) == provider) {
                            snprintf(b, sizeof b, "    held by %llx +%zx\n", (unsigned long long)holder, off);
                            out += b;
                        }
            }
            return out;
        }
        char name[96] = {};
        sscanf(p.s, "%95s", name);
        auto it = cheats::param_ids.find(name);
        if (it == cheats::param_ids.end() && strcmp(name, "*")) return out + "  no such param\n";
        {
            std::lock_guard<std::mutex> l(cheats::probe_provider_mx);
            cheats::probe_provider_counts.clear();
        }
        cheats::probe_provider_id = it == cheats::param_ids.end() ? -2 : it->second + 1;
        return out + "  counting\n";
    }
    if (c == "tracelevel") return out + (trace_set_level() && trace_restore() ? "  tracing\n" : "  failed\n");
    if (c == "pos") {
        cheats::Vec3 at = cheats::player_position(), eye{};
        float m[16] = {}, f = 0;
        if (cheats::view_matrix(m, &eye)) f = std::sqrt(m[12] * m[12] + m[13] * m[13] + m[14] * m[14]);
        if (f > 0) snprintf(b, sizeof b, "  eye %.2f %.2f %.2f facing %.3f %.3f %.3f\n", eye.x, eye.y, eye.z, m[12] / f, m[13] / f, m[14] / f), out += b;
        snprintf(b, sizeof b, "  %.2f %.2f %.2f\n", at.x, at.y, at.z);
        return out + b;
    }
    if (c == "look") {
        long dx = 0, dy = 0;
        sscanf(p.s, "%ld %ld", &dx, &dy);
        input::look_x += dx, input::look_y += dy;
        return out + "  moved\n";
    }
    if (c == "tp") {
        cheats::Vec3 at = cheats::player_position(), d{};
        bool relative = p.s[0] == '+';
        sscanf(p.s + relative, "%f %f %f", &d.x, &d.y, &d.z);
        cheats::Vec3 to = relative ? cheats::Vec3{at.x + d.x, at.y + d.y, at.z + d.z} : d;
        cheats::teleport(to);
        snprintf(b, sizeof b, "  %.2f %.2f %.2f -> %.2f %.2f %.2f\n", at.x, at.y, at.z, to.x, to.y, to.z);
        return out + b;
    }
    if (c == "param") {
        char name[96] = {};
        float v = NAN;
        sscanf(p.s, "%95s %f", name, &v);
        for (uintptr_t container : cheats::param_containers()) {
            uintptr_t at = cheats::param_value(container, name);
            if (at && !std::isnan(v)) game::wr<float>(at, v);
            snprintf(b, sizeof b, "  container %llx: %llx = %g (byte %d)\n", (unsigned long long)container, (unsigned long long)at, at ? rdv<float>(at) : NAN, at ? rdv<uint8_t>(at) : -1);
            out += b;
        }
        return out;
    }
    if (c == "hud") {
        char key[64] = {};
        int on = 0, hidden = 0;
        float r = 1, g = 1, bl = 1;
        sscanf(p.s, "%63s %d %f %f %f %d", key, &on, &r, &g, &bl, &hidden);
        auto& h = config::cfg.hud_parts[key];
        h.on = on != 0, h.hidden = hidden != 0, h.color[0] = r, h.color[1] = g, h.color[2] = bl;
        return out + "  set\n";
    }
    if (c == "menu") {
        char page[32] = {};
        sscanf(p.s, "%31s", page);
        if (*page) menu::open_page(page);
        g_open = *page != 0;
        return out + (g_open ? "  open\n" : "  closed\n");
    }
#if !FATRAINER_VISUALS
    if (c == "action") {
        char key[64] = {};
        sscanf(p.s, "%63s", key);
        const menu::KeyAction* a = menu::find_action(key);
        if (!a) return out + "  unknown action\n";
        a->run();
        return out + "  ran\n";
    }
    if (c == "style" || c == "active" || c == "wheel") {
        int v = atoi(p.s);
        if (c == "style") config::cfg.look.style = std::clamp(v, 0, 3);
        else if (c == "active") config::cfg.active_list = v != 0;
        else menu::g_wheel_sample = v != 0;
        return out + "  set\n";
    }
#endif
    if (c == "quests") {
        char part[64] = {};
        int state = -1;
        sscanf(p.s, "%d %63s", &state, part);
        if (!progress::manager_fn) return out + "  no manager\n";
        for (auto& q : progress::read_quests(progress::manager_fn()))
            if ((state < 0 || q.state == state) && q.id.find(part) != std::string::npos)
                snprintf(b, sizeof b, "  %llx %s [%s] state %d story %d level %d phases %zu\n", (unsigned long long)q.at, q.id.c_str(), q.title.c_str(), q.state, q.story, progress::quest_level(q.at), progress::phases_of(q.at).size()), out += b;
        return out;
    }
    if (c == "phases") {
        char id[96] = {};
        sscanf(p.s, "%95s", id);
        for (auto& q : progress::all_quests(progress::manager_fn()))
            if (q.id == id)
                for (uintptr_t at : progress::phases_of(q.at)) snprintf(b, sizeof b, "  %llx %s [%s] state %d objective %d\n", (unsigned long long)at, game::class_name(at).c_str(), progress::quest_id(at).c_str(), rdv<int>(at + progress::QUEST_STATE), rdv<uintptr_t>(at + progress::PHASE_OBJECTIVE) != 0), out += b;
        return out;
    }
    if (c == "pics") {
        int shown = 0;
        for (auto& f : textures::list_pictures(true)) {
            textures::Place at;
            if (f.name.find(p.s) == std::string::npos || !textures::place_of(f, at) || shown++ > 60) continue;
            snprintf(b, sizeof b, "  %s [%s] at %d,%d size %dx%d\n", f.name.c_str(), textures::name_at(rdv<uintptr_t>(f.at + 0x20)).c_str(), at.x, at.y, at.w, at.h), out += b;
        }
        return out;
    }
    if (c == "picsave") {
        for (auto& f : textures::list_pictures(true))
            if (f.name == p.s) out += textures::save_png(std::string("fatrainer_pic_") + p.s + ".png", textures::read_picture(f)) ? "  saved\n" : "  not saved\n";
        return out;
    }
    if (c == "screens") {
        if (*p.s) config::cfg.custom_textures = atoi(p.s) != 0, textures::load_customs();
        LARGE_INTEGER hz, a0, a1;
        QueryPerformanceFrequency(&hz), QueryPerformanceCounter(&a0);
        std::vector<uintptr_t> all;
        if (!visuals::live_screens(all)) return out + "  the game is using its screens, try again\n";
        QueryPerformanceCounter(&a1);
        snprintf(b, sizeof b, "  %zu screens in %.2f ms, hud %llx, %zu trees, %zu pictures, %zu mine, %zu sheets\n", all.size(), (a1.QuadPart - a0.QuadPart) * 1000.0 / hz.QuadPart, (unsigned long long)visuals::hud_root,
                 textures::hud_trees().size(), textures::list_pictures(true).size(), textures::customs.size(), textures::sheets.size()), out += b;
        int placed = 0, legend = 0;
        for (auto& f : textures::list_pictures(true)) {
            textures::Place at;
            bool ok = textures::place_of(f, at);
            placed += ok;
            if (f.name.find("legend_") == std::string::npos || legend++ > 40) continue;
            snprintf(b, sizeof b, "  %s [%s] %s sheet %llx %dx%d at %d,%d size %dx%d\n", f.name.c_str(), textures::name_at(rdv<uintptr_t>(f.at + 0x20)).c_str(), ok ? "placed" : "not placed", (unsigned long long)at.texture, at.sheet_w, at.sheet_h, at.x, at.y, at.w, at.h), out += b;
        }
        snprintf(b, sizeof b, "  %d placed\n", placed), out += b;
        for (auto& f : textures::list_pictures(false))
            if (f.name.find("menu") != std::string::npos || f.name.find("hud") != std::string::npos) snprintf(b, sizeof b, "  texture %s %llx\n", f.name.c_str(), (unsigned long long)f.at), out += b;
        return out;
    }
    if (c == "dummy") {
        cheats::Vec3 at{};
        int hunter = 0;
        cheats::Vec3 v{};
        bool on = sscanf(p.s, "%f %f %f %d %f %f %f", &at.x, &at.y, &at.z, &hunter, &v.x, &v.y, &v.z) >= 3;
        aim::dummy = {at, v, hunter ? config::AIM_HUNTER : config::AIM_SURVIVORS, (uintptr_t)on};
        return out + (on ? "  set\n" : "  off\n");
    }
    if (c == "go") {
        char id[96] = {};
        sscanf(p.s, "%95s", id);
        return out + "  " + progress::go_to_mission(id) + "\n";
    }
    if (c == "collect") {
        auto have = progress::collected_ids();
        for (auto& f : progress::collected(have)) snprintf(b, sizeof b, "  %s %d/%d\n", f.name.c_str(), f.tally.done, f.tally.all), out += b;
        if (!p.s || !*p.s) return out;
        for (auto& id : have) out += "  " + id + "\n";
        return out;
    }
    if (c == "collectall") {
        auto have = progress::collected_ids();
        auto all = progress::collectables_here();
        int missing = 0;
        for (uintptr_t o : all) {
            const char* id = progress::item_of(rdv<uint32_t>(o + progress::COLLECTABLE_ITEM));
            if (id && !have.count(id)) missing++, out += std::string("  missing ") + id + "\n";
        }
        snprintf(b, sizeof b, "  %zu here, %d missing\n", all.size(), missing), out += b;
        if (atoi(p.s)) progress::collect_all();
        return out;
    }
    if (c == "aimset" || c == "throwset") {
        auto& a = config::cfg.aim[c == "throwset" ? config::AIM_THROW : cheats::playing_hunter() ? config::AIM_SPIT : config::AIM_FIREARM];
        int silent = a.silent, shoot = a.auto_shoot, enemies = a.enemies, parts = a.parts, show = a.show_fov;
        sscanf(p.s, "%f %d %f %d %d %d %d", &a.fov, &silent, &a.smooth, &shoot, &enemies, &parts, &show);
        a.silent = silent, a.auto_shoot = shoot, a.enemies = enemies, a.parts = parts, a.show_fov = show;
        return out + "  set\n";
    }
    if (c == "ai") {
        cheats::Vec3 me = cheats::player_position(), at;
        static cheats::EngineVector found{};
        found.size = 0;
        cheats::find_in_radius(cheats::current_level(), &found, &me, (float)atof(p.s), 0, false, nullptr);
        for (uint32_t i = 0; i < found.size && found.data; i++) {
            uintptr_t a = found.data[i] - game::g.human_control;
            if (rdv<uintptr_t>(a) != game::g.vt_human) continue;
            cheats::position_of(found.data[i], &at);
            cheats::Vec3 head = aim::part_at(a, aim::BONES[0], at), hip = aim::part_at(a, aim::BONES[2], at);
            uintptr_t module = rdv<uintptr_t>(a + aim::AI_HEALTH);
            snprintf(b, sizeof b, "  %llx kind %d hostile %d health %.0f/%.0f at %.1f %.1f %.1f, %.0f m, head +%.2f, stomach +%.2f, seen %d\n", (unsigned long long)a, aim::ai_kind(a), aim::hostile(a, cheats::player),
                     rdv<float>(module + cheats::MODULE_HEALTH, NAN), cheats::max_health_of(a), at.x, at.y, at.z, cheats::distance(me, at), head.y - at.y, hip.y - at.y,
                     aim::clear_line({me.x, me.y + 1.6f, me.z}, head)), out += b;
        }
        return out;
    }
    if (c == "fg") {
        if (atoi(p.s)) SetForegroundWindow(g_hwnd);
        char line[96];
        snprintf(line, sizeof line, "  game %p foreground %p active %p\n", (void*)g_hwnd, (void*)GetForegroundWindow(), (void*)GetActiveWindow());
        return out + line;
    }
    if (c == "ui") {
        char key[64] = {};
        sscanf(p.s, "%63s", key);
        std::vector<std::pair<uintptr_t, int>> stack{{visuals::hud_root, 0}};
        int shown = 0;
        while (!stack.empty() && shown < 20) {
            auto [e, depth] = stack.back();
            stack.pop_back();
            if (!e || depth > 40) continue;
            std::string name = visuals::ui.name_of(e);
            if (name == key) {
                snprintf(b, sizeof b, "  %llx visible %d shown %d opacity %.2f children %d\n", (unsigned long long)e, visuals::ui.visible(e), visuals::ui.shown(e),
                         visuals::ui.get_opacity(e), visuals::ui.children_count(e));
                out += b, shown++;
                for (int i = 0; i < visuals::ui.children_count(e) && i < 12; i++) {
                    uintptr_t ch = visuals::ui.child(e, i);
                    snprintf(b, sizeof b, "    %s visible %d opacity %.2f\n", visuals::ui.name_of(ch).c_str(), visuals::ui.visible(ch), visuals::ui.get_opacity(ch));
                    out += b;
                }
            }
            for (int i = 0, n = visuals::ui.children_count(e); i < n && i < 400; i++) stack.push_back({visuals::ui.child(e, i), depth + 1});
        }
        return out + (shown ? "" : "  not found\n");
    }
    if (c == "watch") {
        uintptr_t a = p.expr();
        char* end;
        double seconds = strtod(p.s, &end);
        std::vector<int> offsets;
        for (const char* q = end; *q;) {
            while (*q == ' ') q++;
            if (!*q) break;
            offsets.push_back((int)strtol(q, &end, 16));
            if (end == q) break;
            q = end;
        }
        std::lock_guard<std::mutex> l(watch_mx);
        if (watch.out) fclose(watch.out);
        watch = {a, offsets, GetTickCount() + (DWORD)(seconds * 1000), {}, fopen((folder() + "fatrainer_watch.txt").c_str(), "wb")};
        snprintf(b, sizeof b, "  watching %llx, %zu offsets for %.0f s\n", (unsigned long long)a, offsets.size(), seconds);
        return out + b;
    }
    if (c == "strs") {
        uintptr_t a = p.expr();
        size_t n = std::min<size_t>(strtoul(p.s, nullptr, 16), 0x4000);
        auto text_at = [](uintptr_t at) {
            char s[64] = {};
            if (!rd(at, s, sizeof s - 1)) return std::string();
            std::string ascii, wide;
            for (int i = 0; i < 63 && s[i] >= 0x20 && s[i] < 0x7f; i++) ascii += s[i];
            for (int i = 0; i + 1 < 63 && s[i] >= 0x20 && s[i] < 0x7f && !s[i + 1]; i += 2) wide += s[i];
            return ascii.size() >= 3 ? ascii : wide.size() >= 3 ? "u\"" + wide + "\"" : std::string();
        };
        for (size_t off = 0; off < n; off += 8) {
            std::string inline_text = text_at(a + off), pointed = text_at(rdv<uintptr_t>(a + off));
            if (inline_text.empty() && pointed.empty()) continue;
            snprintf(b, sizeof b, "  +%zx%s%s%s%s\n", off, inline_text.empty() ? "" : " inline ", inline_text.c_str(), pointed.empty() ? "" : " -> ", pointed.c_str());
            out += b;
        }
        return out;
    }
    if (c == "players") {
        std::vector<uintptr_t> list;
        {
            std::lock_guard<std::mutex> l(cheats::esp_mx);
            list = cheats::esp_players;
        }
        uintptr_t me = cheats::local_player();
        for (uintptr_t pl : list) {
            cheats::Vec3 at{};
            bool known = game::g.player_control >= 0 && cheats::position_of(pl + game::g.player_control, &at);
            snprintf(b, sizeof b, "  %llx%s %s %.2f %.2f %.2f\n", (unsigned long long)pl, pl == me ? " (me)" : "", known ? "at" : "no position", at.x, at.y, at.z);
            out += b;
        }
        return out + (list.empty() ? "  none\n" : "");
    }
    if (c == "bp") {
        uintptr_t a = p.expr();
        double seconds = atof(p.s);
        uint8_t code;
        return out + (p.ok && rd(a, &code, 1) ? set_break(a, seconds > 0 ? seconds : 60) : "  bad address\n");
    }
    if (c == "traps") {
        const uintptr_t MODEL_RTTI = 0x1c92be0;
        const int MODEL_FROM_CONTROL = 0x18;
        struct TtlString { char* text; uint32_t size, capacity; };
        using MeshNameFn = TtlString* (*)(uintptr_t, TtlString*);
        static auto mesh_name = (MeshNameFn)GetProcAddress(GetModuleHandleA("engine_x64_rwdi.dll"), "?GetMeshName@IModelObject@@QEBA?AV?$string_base@D@ttl@@XZ");
        float radius = (float)atof(p.s);
        uintptr_t level = cheats::current_level(), gamedll = (uintptr_t)GetModuleHandleA("gamedll_x64_rwdi.dll");
        cheats::Vec3 me = cheats::player_position();
        cheats::EngineVector found{};
        bool ok = level && mesh_name && cheats::find_in_radius &&
                  cheats::find_in_radius(level, &found, &me, radius > 0 ? radius : 30, gamedll + MODEL_RTTI, false, nullptr);
        int shown = 0;
        for (uint32_t i = 0; ok && i < found.size && found.data && shown < 30; i++) {
            TtlString name{};
            mesh_name(found.data[i] - MODEL_FROM_CONTROL, &name);
            if (!name.text || !strstr(name.text, "trap_spikes")) continue;
            cheats::Vec3 at;
            if (!cheats::position_of(found.data[i], &at)) continue;
            snprintf(b, sizeof b, "  %s %.1f m: %.2f %.2f %.2f\n", name.text, cheats::distance(me, at), at.x, at.y, at.z);
            out += b, shown++;
        }
        snprintf(b, sizeof b, "  %d traps of %u models\n", shown, ok ? found.size : 0);
        return out + b;
    }
    if (c == "near") {
        float radius = (float)atof(p.s);
        uintptr_t level = cheats::current_level();
        cheats::Vec3 me{};
        bool at = game::g.player_control >= 0 && cheats::position_of(cheats::player + game::g.player_control, &me);
        cheats::EngineVector found{};
        bool ok = level && at && cheats::find_in_radius && cheats::find_in_radius(level, &found, &me, radius > 0 ? radius : 8, 0, false, nullptr);
        snprintf(b, sizeof b, "  level %llx at %d (%.1f %.1f %.1f) returned %d, %u objects\n", (unsigned long long)level, at, me.x, me.y, me.z, ok, found.size);
        out += b;
        for (uint32_t i = 0; i < found.size && i < 30 && found.data; i++) {
            uintptr_t control = found.data[i], vt = rdv<uintptr_t>(control);
            uintptr_t whole = vt ? control - rdv<uint32_t>(rdv<uintptr_t>(vt - 8) + 4) : 0;
            snprintf(b, sizeof b, "    %llx %s\n", (unsigned long long)whole, game::class_name(whole).c_str());
            out += b;
        }
        return out;
    }
    if (c == "scan") {
        uintptr_t vt = p.expr();
        auto found = game::scan({vt});
        snprintf(b, sizeof b, "  %zu objects\n", found[0].size());
        out += b;
        for (size_t i = 0; i < found[0].size() && i < 40; i++) snprintf(b, sizeof b, "  %llx\n", (unsigned long long)found[0][i]), out += b;
        return out;
    }
    if (c == "find32") {
        uint32_t target = (uint32_t)strtoul(p.s, nullptr, 10);
        size_t n = 0;
        game::each_heap_chunk([&](const uint64_t* q, uintptr_t at, size_t len) {
            const uint32_t* d = (const uint32_t*)q;
            for (size_t i = 0; i < len / 4 && n < 60; i++)
                if (d[i] == target) {
                    char l[64];
                    snprintf(l, sizeof l, "  %llx\n", (unsigned long long)(at + i * 4));
                    out += l, n++;
                }
        });
        return out;
    }
    if (c == "refs") {
        uintptr_t target = p.expr();
        size_t n = 0;
        game::each_heap_chunk([&](const uint64_t* q, uintptr_t at, size_t len) {
            for (size_t i = 0; i < len / 8 && n < 40; i++)
                if (q[i] == target) {
                    char l[64];
                    snprintf(l, sizeof l, "  %llx\n", (unsigned long long)(at + i * 8));
                    out += l, n++;
                }
        });
        return out;
    }
    return out + "  unknown command\n";
}

inline void poll() {
    static std::string in = folder() + "fatrainer_probe.txt", result = folder() + "fatrainer_probe.out";
    FILE* f = fopen(in.c_str(), "rb");
    if (!f) return;
    std::string text;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) text.append(buf, n);
    fclose(f);
    DeleteFileA(in.c_str());
    std::string out;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (!line.empty()) out += run(line);
        at = end + 1;
    }
    if (FILE* o = fopen(result.c_str(), "wb")) fwrite(out.data(), 1, out.size(), o), fclose(o);
}

}
