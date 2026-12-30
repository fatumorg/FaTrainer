#pragma once
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <array>
#include <map>
#include <set>
#include <mutex>
#include <string>
#include <tuple>
#include <vector>
#include "items.h"

namespace game {

extern "C" {
int fatrainer_copy(void* to, const void* from, size_t bytes);
void fatrainer_copy_fault();
}

asm(".text\n"
    ".globl fatrainer_copy\n"
    "fatrainer_copy:\n"
    "push %rsi\npush %rdi\nmov %rcx, %rdi\nmov %rdx, %rsi\nmov %r8, %rcx\nrep movsb\npop %rdi\npop %rsi\nmov $1, %eax\nret\n"
    ".globl fatrainer_copy_fault\n"
    "fatrainer_copy_fault:\n"
    "cld\npop %rdi\npop %rsi\nxor %eax, %eax\nret\n");

inline LONG CALLBACK skip_copy_fault(EXCEPTION_POINTERS* e) {
    DWORD code = e->ExceptionRecord->ExceptionCode;
    uintptr_t at = e->ContextRecord->Rip;
    if ((code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_IN_PAGE_ERROR && code != EXCEPTION_GUARD_PAGE) ||
        at < (uintptr_t)&fatrainer_copy || at >= (uintptr_t)&fatrainer_copy_fault)
        return EXCEPTION_CONTINUE_SEARCH;
    e->ContextRecord->Rip = (uintptr_t)&fatrainer_copy_fault;
    return EXCEPTION_CONTINUE_EXECUTION;
}

inline bool safe_copy(void* to, uintptr_t from, size_t bytes) {
    static PVOID handler = AddVectoredExceptionHandler(1, skip_copy_fault);
    return handler && fatrainer_copy(to, (const void*)from, bytes) == 1;
}

inline bool rd(uintptr_t a, void* out, size_t n) { return a >= 0x10000 && safe_copy(out, a, n); }
template <class T> inline T rdv(uintptr_t a, T def = T{}) {
    T v;
    return rd(a, &v, sizeof v) ? v : def;
}
inline bool wr_bytes(uintptr_t a, const void* v, size_t n) { return a >= 0x10000 && safe_copy((void*)a, (uintptr_t)v, n); }
template <class T> inline bool wr(uintptr_t a, T v) { return wr_bytes(a, &v, sizeof v); }

inline void* swap_pointer(uintptr_t at, void* value) {
    DWORD old;
    if (at < 0x10000 || !VirtualProtect((void*)at, sizeof(void*), PAGE_READWRITE, &old)) return nullptr;
    void* previous = *(void**)at;
    *(void**)at = value;
    VirtualProtect((void*)at, sizeof(void*), old, &old);
    return previous;
}

inline void* hook_import(HMODULE module, const char* dll, const char* name, void* replacement) {
    if (!module) return nullptr;
    auto base = (BYTE*)module;
    auto nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return nullptr;
    for (auto imp = (IMAGE_IMPORT_DESCRIPTOR*)(base + dir.VirtualAddress); imp->Name; imp++) {
        if (_stricmp((char*)(base + imp->Name), dll)) continue;
        auto names = (IMAGE_THUNK_DATA*)(base + imp->OriginalFirstThunk);
        auto slots = (IMAGE_THUNK_DATA*)(base + imp->FirstThunk);
        for (; names->u1.AddressOfData; names++, slots++) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            if (strcmp((char*)((IMAGE_IMPORT_BY_NAME*)(base + names->u1.AddressOfData))->Name, name)) continue;
            return swap_pointer((uintptr_t)&slots->u1.Function, replacement);
        }
    }
    return nullptr;
}

inline void write_jump(uint8_t* at, uintptr_t target) {
    const uint8_t jmp[6] = {0xFF, 0x25, 0, 0, 0, 0};
    memcpy(at, jmp, 6);
    memcpy(at + 6, &target, 8);
}

inline uintptr_t detour(uintptr_t fn, const uint8_t* expected, size_t prologue, const void* hook) {
    const size_t JUMP = 14;
    if (!fn || prologue < JUMP || prologue > 32 || memcmp((const void*)fn, expected, prologue)) return 0;
    auto* trampoline = (uint8_t*)VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!trampoline) return 0;
    memcpy(trampoline, (const void*)fn, prologue);
    write_jump(trampoline + prologue, fn + prologue);
    uint8_t patch[32];
    memset(patch, 0x90, prologue);
    write_jump(patch, (uintptr_t)hook);
    DWORD old;
    VirtualProtect((void*)fn, prologue, PAGE_EXECUTE_READWRITE, &old);
    memcpy((void*)fn, patch, prologue);
    VirtualProtect((void*)fn, prologue, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)fn, prologue);
    return (uintptr_t)trampoline;
}

inline uintptr_t redirect_call(uintptr_t call, const void* hook) {
    if (!call || *(const uint8_t*)call != 0xE8) return 0;
    uintptr_t target = call + 5 + *(const int32_t*)(call + 1);
    const uintptr_t STEP = 0x10000, REACH = 0x70000000;
    uint8_t* stub = nullptr;
    for (uintptr_t at = (call & ~(STEP - 1)) - STEP; !stub && at > STEP && call - at < REACH; at -= STEP)
        stub = (uint8_t*)VirtualAlloc((void*)at, STEP, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!stub) return 0;
    write_jump(stub, (uintptr_t)hook);
    int32_t rel = (int32_t)((uintptr_t)stub - (call + 5));
    DWORD old;
    if (!VirtualProtect((void*)call, 5, PAGE_EXECUTE_READWRITE, &old)) return 0;
    memcpy((void*)(call + 1), &rel, 4);
    VirtualProtect((void*)call, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)call, 5);
    return target;
}

inline uintptr_t tail_jump(uintptr_t fn, size_t within) {
    for (size_t i = 0; fn && i + 5 <= within; i++)
        if (rdv<uint8_t>(fn + i) == 0xE9) return fn + i + 5 + rdv<int32_t>(fn + i + 1);
    return 0;
}

struct Section { uintptr_t start, end; std::string name; };

inline std::vector<Section> sections(uintptr_t base) {
    auto dos = (IMAGE_DOS_HEADER*)base;
    auto nt = (IMAGE_NT_HEADERS64*)(base + dos->e_lfanew);
    auto s = IMAGE_FIRST_SECTION(nt);
    std::vector<Section> out;
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, s++)
        out.push_back({base + s->VirtualAddress, base + s->VirtualAddress + s->Misc.VirtualSize,
                       std::string((char*)s->Name, strnlen((char*)s->Name, 8))});
    return out;
}

inline uintptr_t find_vtable(uintptr_t base, const char* cls) {
    std::string needle = std::string(cls[0] == '.' ? "" : ".?AV") + cls + "@@";
    needle.push_back('\0');
    auto secs = sections(base);
    uintptr_t td = 0;
    for (auto& s : secs) {
        if (s.name != ".data" && s.name != ".rdata") continue;
        auto hit = std::search((const char*)s.start, (const char*)s.end, needle.begin(), needle.end());
        if (hit != (const char*)s.end) { td = (uintptr_t)hit - 0x10; break; }
    }
    if (!td) return 0;
    uint32_t td_rva = (uint32_t)(td - base);
    for (auto& s : secs) {
        if (s.name != ".rdata") continue;
        for (uintptr_t p = s.start; p + 24 <= s.end; p += 4) {
            auto col = (const uint32_t*)p;
            if (col[3] != td_rva || col[0] != 1 || col[1] != 0 || col[5] != (uint32_t)(p - base)) continue;
            for (uintptr_t q = s.start; q + 8 <= s.end; q += 8)
                if (*(const uint64_t*)q == p) return q + 8;
        }
    }
    return 0;
}

inline int base_offset(uintptr_t base, uintptr_t vtable, const char* base_class) {
    std::string wanted = std::string(".?AV") + base_class + "@@";
    uintptr_t col = rdv<uintptr_t>(vtable - 8);
    uint32_t hierarchy = rdv<uint32_t>(col + 0x10);
    uint32_t count = rdv<uint32_t>(base + hierarchy + 8), list = rdv<uint32_t>(base + hierarchy + 0xc);
    for (uint32_t i = 0; col && hierarchy && i < count && i < 64; i++) {
        uint32_t descriptor = rdv<uint32_t>(base + list + i * 4);
        uint32_t type = rdv<uint32_t>(base + descriptor);
        char name[96] = {};
        if (!rd(base + type + 0x10, name, sizeof name - 1)) continue;
        if (wanted == name) return rdv<int>(base + descriptor + 8, -1);
    }
    return -1;
}

inline const Section* section_named(const std::vector<Section>& secs, const char* name) {
    for (auto& s : secs)
        if (s.name == name) return &s;
    return nullptr;
}

inline std::vector<uintptr_t> find_code(uintptr_t base, const char* pattern, size_t limit = 1) {
    std::vector<int> bytes;
    for (const char* p = pattern; *p;) {
        if (*p == ' ') { p++; continue; }
        if (*p == '?') { bytes.push_back(-1); p++; continue; }
        bytes.push_back((int)strtol(p, (char**)&p, 16));
    }
    std::vector<uintptr_t> out;
    auto secs = sections(base);
    auto* text = section_named(secs, ".text");
    if (!text || bytes.empty()) return out;
    const uint8_t* b = (const uint8_t*)text->start;
    size_t n = text->end - text->start;
    for (size_t i = 0; i + bytes.size() <= n && out.size() < limit; i++) {
        size_t k = 0;
        while (k < bytes.size() && (bytes[k] < 0 || b[i + k] == bytes[k])) k++;
        if (k == bytes.size()) out.push_back(text->start + i);
    }
    return out;
}

inline uintptr_t rip_target(uintptr_t at, int disp_at, int length) { return at + length + rdv<int32_t>(at + disp_at); }

inline bool on_wine() {
    static const bool wine = GetProcAddress(GetModuleHandleA("ntdll.dll"), "wine_get_version") != nullptr;
    return wine;
}

const size_t SCAN_CHUNK = 1 << 20, SCAN_PAUSE_EVERY = 64;

template <class F> inline void each_heap_chunk(F visit) {
    MEMORY_BASIC_INFORMATION mbi;
    const uintptr_t STACK_AREA = 0x400000;
    uintptr_t stack_hi = (uintptr_t)((NT_TIB*)NtCurrentTeb())->StackBase, stack_lo = stack_hi - STACK_AREA;
    const uintptr_t SYSTEM_AREA = 0x7FFF00000000ULL;
    std::vector<uint64_t> copy(SCAN_CHUNK / 8);
    uintptr_t copy_lo = (uintptr_t)copy.data(), copy_hi = copy_lo + copy.size() * 8;
    size_t chunks = 0;
    for (uintptr_t a = 0x10000; a < SYSTEM_AREA && VirtualQuery((LPCVOID)a, &mbi, sizeof mbi); ) {
        uintptr_t s = (uintptr_t)mbi.BaseAddress, e = s + mbi.RegionSize;
        bool ok = mbi.State == MEM_COMMIT && mbi.Type == MEM_PRIVATE && mbi.Protect == PAGE_READWRITE &&
                  mbi.RegionSize <= (1ULL << 30) && !(s < stack_hi && e > stack_lo);
        for (uintptr_t c = s; ok && c < e; c += SCAN_CHUNK) {
            size_t n = std::min<uintptr_t>(SCAN_CHUNK, e - c);
            if (c < copy_hi && c + n > copy_lo) continue;
            if (safe_copy(copy.data(), c, n)) visit(copy.data(), c, n);
            if (++chunks % SCAN_PAUSE_EVERY == 0) Sleep(1);
        }
        a = e > a ? e : a + 0x1000;
    }
}

inline std::string class_name(uintptr_t obj) {
    uintptr_t col = rdv<uintptr_t>(rdv<uintptr_t>(obj) - 8);
    uint32_t parts[6];
    char name[96] = {};
    if (!rd(col, parts, sizeof parts) || parts[0] != 1 || !rd(col - parts[5] + parts[3] + 0x10, name, sizeof name - 1)) return "?";
    return name;
}

inline std::vector<std::vector<uintptr_t>> scan(const std::vector<uintptr_t>& vts) {
    std::vector<std::vector<uintptr_t>> out(vts.size());
    uintptr_t vts_at = (uintptr_t)vts.data();
    each_heap_chunk([&](const uint64_t* q, uintptr_t c, size_t n) {
        for (size_t i = 0; i < n / 8; i++)
            for (size_t j = 0; j < vts.size(); j++)
                if (q[i] == vts[j] && vts[j] && (c + i * 8 < vts_at || c + i * 8 >= vts_at + vts.size() * 8))
                    out[j].push_back(c + i * 8);
    });
    return out;
}

inline const ItemInfo* lookup(const char* s) {
    int lo = 0, hi = ITEM_COUNT - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2, c = strcmp(ITEMS[m].id, s);
        if (!c) return &ITEMS[m];
        if (c < 0) lo = m + 1; else hi = m - 1;
    }
    return nullptr;
}

inline const ItemInfo* str_at(uintptr_t p) {
    char b[72];
    if (!rd(p, b, sizeof b)) return nullptr;
    size_t n = strnlen(b, sizeof b);
    if (n < 3 || n > 64) return nullptr;
    for (size_t i = 0; i < n; i++)
        if (!(isalnum((unsigned char)b[i]) || b[i] == '_')) return nullptr;
    return lookup(b);
}

struct NameRule { int kind = -1, o1 = 0, o2 = 0; };

inline const ItemInfo* resolve(uintptr_t item, const NameRule& r) {
    switch (r.kind) {
        case 0: return str_at(item + r.o1);
        case 1: return str_at(rdv<uintptr_t>(item + r.o1));
        case 2: return str_at(rdv<uintptr_t>(rdv<uintptr_t>(item + r.o1) + r.o2));
        case 3: return str_at(rdv<uintptr_t>(item + r.o1) + r.o2);
    }
    return nullptr;
}

inline NameRule calibrate_names(const std::vector<uintptr_t>& items, int* score_out = nullptr) {
    std::map<std::tuple<int, int, int>, int> score;
    size_t n = std::min<size_t>(items.size(), 80);
    for (size_t i = 0; i < n; i++) {
        uintptr_t it = items[i];
        for (int o1 = 0; o1 < 0x200; o1 += 8) {
            if (str_at(it + o1)) score[{0, o1, 0}]++;
            uintptr_t q = rdv<uintptr_t>(it + o1);
            if (q < 0x10000) continue;
            if (str_at(q)) score[{1, o1, 0}]++;
            for (int o2 = 0; o2 < 0x100; o2 += 8) {
                if (str_at(rdv<uintptr_t>(q + o2))) score[{2, o1, o2}]++;
                if (str_at(q + o2)) score[{3, o1, o2}]++;
            }
        }
    }
    NameRule best;
    int bs = 0;
    for (auto& [k, v] : score)
        if (v > bs) { bs = v; best = {std::get<0>(k), std::get<1>(k), std::get<2>(k)}; }
    if (score_out) *score_out = bs;
    return best;
}

inline std::string readable(std::string id) {
    for (const char* p : {"zzz_", "ZZZZZ_", "ZZZZ3_", "ZZZZ_", "Craft_", "Melee_", "Firearm_", "Throwable_", "Special_", "Medkit_", "Craftplan_"})
        if (id.rfind(p, 0) == 0) id = id.substr(strlen(p));
    if (id.size() > 3 && id.compare(id.size() - 3, 3, "Gen") == 0) id.resize(id.size() - 3);
    std::string out;
    for (size_t i = 0; i < id.size(); i++) {
        char c = id[i], prev = i ? id[i - 1] : ' ';
        if (c == '_') { out += ' '; continue; }
        if (i && prev != '_' && ((isupper((unsigned char)c) && islower((unsigned char)prev)) ||
                                 (isdigit((unsigned char)c) && !isdigit((unsigned char)prev))))
            out += ' ';
        out += c;
    }
    return out;
}

inline std::string display_name(const ItemInfo* info) {
    std::string n = info->name[0] ? info->name : readable(info->id);
    if (!strncmp(info->id, "Craftplan_", 10)) n = "Blueprint: " + n;
    return n;
}

enum Kind { K_BACKPACK, K_STASH, K_MATERIALS, K_TOOLS, K_AMMO, K_COLLECTABLES, K_COUNT };
inline const char* KIND_NAMES[K_COUNT] = {"Backpack", "Stash", "Materials", "Tools", "Ammo", "Collectables"};
inline const char* INV_CLASSES[] = {"InventoryMain", "InventoryLooseItems", "InventorySpecial", "InventoryAmmo", "InventoryCollectable"};
inline const Kind INV_KINDS[] = {K_BACKPACK, K_MATERIALS, K_TOOLS, K_AMMO, K_COLLECTABLES};
const int N_INV_CLASSES = 5;

struct Item { uintptr_t addr; const ItemInfo* info; std::string name; };
struct Inventory { uintptr_t obj; Kind kind; int capacity; std::vector<Item> items; };
struct StatField { int off = -1; bool is_float = true; int votes = 0, samples = 0, shift = -1; };
const uint32_t NIBBLE = 0xF;

struct State {
    uintptr_t base = 0, vt_money = 0, vt_manager = 0, vt_inv[N_INV_CLASSES] = {}, vt_inv_container = 0;
    uintptr_t vt_player = 0, vt_tutorial_player = 0, vt_human = 0, vt_health[3] = {};
    uintptr_t vt_firearm_desc = 0, vt_equipment = 0, vt_prison_data = 0, vt_prison_sensor = 0, vt_rope = 0, vt_logical_player = 0, vt_logical_level = 0, vt_hud = 0, vt_mission_def = 0;
    uintptr_t vt_upgrade_desc = 0, vt_blueprint_desc = 0, context_ctor = 0, elemental_root = 0;
    int player_control = -1, human_control = -1, sensor_control = -1, sensor_rtti = -1;
    std::vector<uintptr_t> wallets, players, equipment, prison_data, prison_sensors, ropes, logical_players, mission_defs;
#if !FATRAINER_VISUALS
    uintptr_t vt_chat_input = 0, vt_bozak_timer = 0;
    std::vector<uintptr_t> bozak_timers;
    std::vector<uintptr_t> chat_inputs;
#endif
    std::map<std::pair<uintptr_t, int>, float> stat_overrides;
    std::vector<Inventory> invs;
    std::map<std::string, uintptr_t> descs;
    std::vector<uintptr_t> managers;
    std::set<uintptr_t> desc_vts;
    StatField stats[ST_COUNT];
    std::map<uintptr_t, StatField> class_stats[ST_COUNT];
    int desc_name = 0x18;
    NameRule rule;
    std::string status = "starting";
    bool scanning = false;
};
inline State g;
inline std::mutex mx;

inline int money(uintptr_t w) { return rdv<int>(w + 0x40); }
inline bool set_money(uintptr_t w, int v) { return wr<int>(w + 0x40, v); }
inline int count(const Item& it) { return rdv<int>(it.addr + 0x40); }
inline bool set_count(const Item& it, int v) { return wr<int>(it.addr + 0x40, v); }
inline uintptr_t item_desc(const Item& it) { return rdv<uintptr_t>(it.addr + 0x60); }

inline bool in_image(uintptr_t p) {
    static uintptr_t base = 0, end = 0;
    if (base != g.base) {
        base = g.base;
        auto nt = base ? (const IMAGE_NT_HEADERS64*)(base + ((const IMAGE_DOS_HEADER*)base)->e_lfanew) : nullptr;
        end = nt ? base + nt->OptionalHeader.SizeOfImage : 0;
    }
    return p >= base && p < end;
}

inline bool desc_alive(uintptr_t desc) {
    return desc && g.desc_vts.count(rdv<uintptr_t>(desc)) && str_at(rdv<uintptr_t>(desc + g.desc_name));
}

inline bool holds_item(uintptr_t desc, const ItemInfo* item) { return item && desc_alive(desc) && str_at(rdv<uintptr_t>(desc + g.desc_name)) == item; }

inline bool firearm_desc(uintptr_t desc) { return desc && g.vt_firearm_desc && rdv<uintptr_t>(desc) == g.vt_firearm_desc; }

inline const StatField& stat_field(uintptr_t desc, int s) {
    auto it = g.class_stats[s].find(desc ? rdv<uintptr_t>(desc) : 0);
    return it != g.class_stats[s].end() ? it->second : g.stats[s];
}
inline bool has_stat(int s) { return g.stats[s].off >= 0 || !g.class_stats[s].empty(); }
inline float get_stat(uintptr_t desc, int s) {
    auto& f = stat_field(desc, s);
    if (f.off < 0) return NAN;
    if (f.shift >= 0) return (float)((rdv<uint32_t>(desc + f.off) >> f.shift) & NIBBLE);
    return f.is_float ? rdv<float>(desc + f.off, NAN) : (float)rdv<int>(desc + f.off);
}
inline bool write_stat(uintptr_t desc, int s, float v) {
    auto& f = stat_field(desc, s);
    if (f.off < 0 || !desc_alive(desc)) return false;
    if (f.shift >= 0) {
        uint32_t word = rdv<uint32_t>(desc + f.off), value = (uint32_t)std::lround(v) & NIBBLE;
        return wr<uint32_t>(desc + f.off, (word & ~(NIBBLE << f.shift)) | (value << f.shift));
    }
    return f.is_float ? wr<float>(desc + f.off, v) : wr<int>(desc + f.off, (int)std::lround(v));
}
inline bool set_stat(uintptr_t desc, int s, float v) {
    if (!write_stat(desc, s, v)) return false;
    g.stat_overrides[{desc, s}] = v;
    return true;
}
const int ITEM_CONTEXT = 0x68, CONTEXT_LEVEL_SHIFT = 3;
const uint32_t CONTEXT_COLOR = 7, CONTEXT_WHITE = 6, CONTEXT_LEVEL = 0x7f;
inline bool own_rarity(uint32_t context) { return (context >> CONTEXT_LEVEL_SHIFT) & CONTEXT_LEVEL; }
inline int rarity(uintptr_t item, uintptr_t desc) {
    uint32_t c = rdv<uint32_t>(item + ITEM_CONTEXT);
    if (own_rarity(c)) return (c & CONTEXT_COLOR) % CONTEXT_WHITE;
    return has_stat(ST_Color) ? (int)get_stat(desc, ST_Color) : -1;
}
inline bool set_rarity(uintptr_t item, uintptr_t desc, int r) {
    uint32_t c = rdv<uint32_t>(item + ITEM_CONTEXT);
    bool ok = true;
    if (c) ok = wr<uint32_t>(item + ITEM_CONTEXT, (c & ~CONTEXT_COLOR) | (r ? r : CONTEXT_WHITE));
    if (!own_rarity(c)) ok = has_stat(ST_Color) && set_stat(desc, ST_Color, (float)r) && ok;
    return ok;
}
const int ITEM_CONTEXT_OBJECT = 0x58, CONTEXT_SIZE = 0x78, CONTEXT_DESC = 0x08, CONTEXT_WORD = 0x10, CONTEXT_REBUILT_FROM = 0x14, CONTEXT_BASE = 0x18;
const int CONTEXT_MOD = 0x20, CONTEXT_BLUEPRINT = 0x28, CONTEXT_PARTS = 0x30, CONTEXT_PART_COUNT = 0x38, MAX_UPGRADES = 4;
struct TtlVector { uintptr_t* data; uint32_t size, capacity; };
using ContextCtorFn = uintptr_t(__fastcall*)(void* self, uintptr_t desc, uint32_t word, uintptr_t mod, uintptr_t blueprint, const TtlVector* parts);
struct ItemMods { uintptr_t mod = 0; std::vector<uintptr_t> parts; };

const int UPGRADE_EFFECT_COUNT = 0x238, MAX_UPGRADE_EFFECTS = 64;
inline bool upgrade_desc(uintptr_t d) {
    uint32_t effects = rdv<uint32_t>(d + UPGRADE_EFFECT_COUNT);
    return d && g.vt_upgrade_desc && rdv<uintptr_t>(d) == g.vt_upgrade_desc && effects > 0 && effects <= MAX_UPGRADE_EFFECTS;
}
const int BLUEPRINT_BASE_ITEMS = 0xc0;
inline bool weapon_blueprint(uintptr_t d) {
    return d && g.vt_blueprint_desc && rdv<uintptr_t>(d) == g.vt_blueprint_desc && rdv<uint32_t>(d + BLUEPRINT_BASE_ITEMS) > 0;
}

inline ItemMods item_mods(uintptr_t item) {
    uintptr_t ctx = item + ITEM_CONTEXT_OBJECT, data = rdv<uintptr_t>(ctx + CONTEXT_PARTS);
    ItemMods m{rdv<uintptr_t>(ctx + CONTEXT_MOD), {}};
    uint32_t n = std::min<uint32_t>(rdv<uint32_t>(ctx + CONTEXT_PART_COUNT), MAX_UPGRADES);
    for (uint32_t i = 0; data && i < n; i++) m.parts.push_back(rdv<uintptr_t>(data + i * 8));
    return m;
}

inline bool rebuild_item(uintptr_t item, uintptr_t mod, std::vector<uintptr_t> parts) {
    uintptr_t ctx = item + ITEM_CONTEXT_OBJECT, desc = rdv<uintptr_t>(ctx + CONTEXT_DESC);
    if (!g.context_ctor || !in_image(rdv<uintptr_t>(ctx)) || !desc_alive(desc) || parts.size() > MAX_UPGRADES) return false;
    if (mod && !weapon_blueprint(mod)) return false;
    for (uintptr_t p : parts)
        if (p && !desc_alive(p)) return false;
    alignas(16) uint8_t fresh[CONTEXT_SIZE] = {};
    TtlVector list{parts.data(), (uint32_t)parts.size(), (uint32_t)parts.size()};
    ((ContextCtorFn)g.context_ctor)(fresh, desc, rdv<uint32_t>(ctx + CONTEXT_WORD), mod, rdv<uintptr_t>(ctx + CONTEXT_BLUEPRINT), &list);
    uintptr_t got;
    memcpy(&got, fresh + CONTEXT_MOD, sizeof got);
    if (got != mod || !rd(ctx + CONTEXT_BASE, fresh + CONTEXT_BASE, sizeof(uintptr_t))) return false;
    return wr_bytes(ctx + CONTEXT_REBUILT_FROM, fresh + CONTEXT_REBUILT_FROM, CONTEXT_SIZE - CONTEXT_REBUILT_FROM);
}

const char BUILD_ITEM_CODE[] = "48 8B C4 55 48 81 EC B0 00 00 00 48 89 58 08 48 8B E9 48 89 70 10 48 8B CA 4C 89 70 20 41 8B F0";
inline const uint8_t BUILD_ITEM_PROLOGUE[] = {0x48, 0x8B, 0xC4, 0x55, 0x48, 0x81, 0xEC, 0xB0, 0x00, 0x00, 0x00, 0x48, 0x89, 0x58, 0x08};
const int BUILT_CONTEXT = 0x18, ITEM_TYPE_ID = 0x58, NO_ITEM_TYPE = -1;
using BuildItemFn = void(__fastcall*)(uintptr_t item, const int* type, uint32_t seed, uintptr_t mod, uintptr_t blueprint, const TtlVector* parts, int slots, int level);
inline BuildItemFn build_item_original = nullptr;
inline std::atomic<int> item_types_kept{0};

inline void __fastcall build_item_hook(uintptr_t item, const int* type, uint32_t seed, uintptr_t mod, uintptr_t blueprint, const TtlVector* parts, int slots, int level) {
    int kept = NO_ITEM_TYPE;
    if (*type == NO_ITEM_TYPE && mod) {
        uintptr_t desc = rdv<uintptr_t>(item + BUILT_CONTEXT + CONTEXT_DESC);
        kept = desc ? rdv<int>(desc + ITEM_TYPE_ID, NO_ITEM_TYPE) : NO_ITEM_TYPE;
        if (kept == NO_ITEM_TYPE) mod = 0;
        type = &kept, item_types_kept++;
    }
    build_item_original(item, type, seed, mod, blueprint, parts, slots, level);
}

const char DROP_ARRIVED_CODE[] = "48 8B C4 48 89 48 08 55 56 57 41 54 48 81 EC 58 01 00 00 48 89 58 18 48 8B F1";
inline const uint8_t DROP_ARRIVED_PROLOGUE[] = {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x48, 0x08, 0x55, 0x56, 0x57, 0x41, 0x54, 0x48, 0x81, 0xEC, 0x58, 0x01, 0x00, 0x00};
const int DROP_ITEM_TYPE = 0x330, DROP_FINDS_TYPE_AT = 0x16c;
const char SPARE_ITEM[] = "Craft_Gauze";
using DropArrivedFn = void(__fastcall*)(uintptr_t drop, uintptr_t a, uintptr_t b, uintptr_t c);
inline DropArrivedFn drop_arrived_original = nullptr;
inline uintptr_t(__fastcall* find_item_type)(const int* type) = nullptr;
inline std::atomic<int> spare_item_type{NO_ITEM_TYPE}, drops_repaired{0};

inline void note_spare_type() {
    auto d = g.descs.find(SPARE_ITEM);
    if (d != g.descs.end()) spare_item_type = rdv<int>(d->second + ITEM_TYPE_ID, NO_ITEM_TYPE);
}

inline void __fastcall drop_arrived_hook(uintptr_t drop, uintptr_t a, uintptr_t b, uintptr_t c) {
    auto* type = (int*)(drop + DROP_ITEM_TYPE);
    if (!find_item_type(type)) {
        drops_repaired++;
        int spare = spare_item_type;
        if (!find_item_type(&spare)) return;
        *type = spare;
    }
    drop_arrived_original(drop, a, b, c);
}

inline bool guard_drops(uintptr_t base) {
    if (drop_arrived_original) return true;
    auto hits = find_code(base, DROP_ARRIVED_CODE, 2);
    uintptr_t call = hits.size() == 1 ? hits[0] + DROP_FINDS_TYPE_AT : 0;
    if (!call || rdv<uint8_t>(call) != 0xE8) return false;
    find_item_type = (decltype(find_item_type))rip_target(call, 1, 5);
    drop_arrived_original = (DropArrivedFn)detour(hits[0], DROP_ARRIVED_PROLOGUE, sizeof DROP_ARRIVED_PROLOGUE, (const void*)&drop_arrived_hook);
    return drop_arrived_original != nullptr;
}

inline bool guard_item_types(uintptr_t base) {
    if (build_item_original) return true;
    auto hits = find_code(base, BUILD_ITEM_CODE, 2);
    if (hits.size() == 1) build_item_original = (BuildItemFn)detour(hits[0], BUILD_ITEM_PROLOGUE, sizeof BUILD_ITEM_PROLOGUE, (const void*)&build_item_hook);
    return build_item_original != nullptr;
}

const int SLOT_CRAFTING_SLOTS = 422, DESC_CRAFTING_SLOTS = 0x2c4;
inline const uint8_t CRAFTING_SLOTS_GETTER[] = {0x0F, 0xB6, 0x81, 0xC4, 0x02, 0x00, 0x00, 0xC3};
inline bool has_upgrade_slots(uintptr_t desc) {
    uint8_t code[sizeof CRAFTING_SLOTS_GETTER];
    uintptr_t getter = rdv<uintptr_t>(rdv<uintptr_t>(desc) + SLOT_CRAFTING_SLOTS * 8);
    return desc && rd(getter, code, sizeof code) && !memcmp(code, CRAFTING_SLOTS_GETTER, sizeof code);
}
inline int upgrade_slots(uintptr_t desc) { return has_upgrade_slots(desc) ? rdv<uint8_t>(desc + DESC_CRAFTING_SLOTS) : -1; }
inline std::map<uintptr_t, uint8_t> slot_originals;
inline bool set_upgrade_slots(uintptr_t desc, int n) {
    if (!has_upgrade_slots(desc) || !desc_alive(desc)) return false;
    slot_originals.emplace(desc, rdv<uint8_t>(desc + DESC_CRAFTING_SLOTS));
    return wr<uint8_t>(desc + DESC_CRAFTING_SLOTS, (uint8_t)std::clamp(n, 0, MAX_UPGRADES));
}
inline void restore_upgrade_slots(uintptr_t desc) {
    auto it = slot_originals.find(desc);
    if (it == slot_originals.end()) return;
    if (desc_alive(desc)) wr<uint8_t>(desc + DESC_CRAFTING_SLOTS, it->second);
    slot_originals.erase(it);
}

const int ELEMENTAL_MANAGER = 0xbb0, ELEMENTAL_TREE = 0x18, ELEMENTAL_NODE_KEY = 0x128, ELEMENTAL_NODE_ENTRY = 0x120;
const int LEVEL_TREE = 0x68, LEVEL_NODE_KEY = 0xa8, LEVEL_NODE_OBJECT = 0xa0, TREE_LESS = 0, TREE_MORE = 0x10, TREE_DEPTH = 64;
const int ELEMENTAL_MASKS = 0x58, BLUEPRINT_ELEMENTALS = 0x1b0, BLUEPRINT_MASKS = 0x238, ELEMENTAL_TYPES = 17;

inline uintptr_t tree_find(uintptr_t node, int key_back, uint32_t key) {
    uintptr_t best = 0;
    for (int depth = 0; node && depth < TREE_DEPTH; depth++) {
        if (rdv<uint32_t>(node - key_back) >= key) best = node, node = rdv<uintptr_t>(node + TREE_LESS);
        else node = rdv<uintptr_t>(node + TREE_MORE);
    }
    return best && rdv<uint32_t>(best - key_back) == key ? best : 0;
}
inline void tree_keys(uintptr_t node, int key_back, int depth, std::vector<int>& out) {
    if (!node || depth >= TREE_DEPTH || out.size() >= TREE_DEPTH) return;
    tree_keys(rdv<uintptr_t>(node + TREE_LESS), key_back, depth + 1, out);
    out.push_back((int)rdv<uint32_t>(node - key_back));
    tree_keys(rdv<uintptr_t>(node + TREE_MORE), key_back, depth + 1, out);
}
inline uintptr_t elemental_entry(int type) {
    uintptr_t manager = rdv<uintptr_t>(rdv<uintptr_t>(g.elemental_root) + ELEMENTAL_MANAGER);
    uintptr_t node = manager ? tree_find(rdv<uintptr_t>(manager + ELEMENTAL_TREE), ELEMENTAL_NODE_KEY, (uint32_t)type) : 0;
    return node ? node - ELEMENTAL_NODE_ENTRY : 0;
}
inline uintptr_t elemental_level(int type, int level) {
    uintptr_t entry = elemental_entry(type);
    uintptr_t node = entry && level > 0 ? tree_find(rdv<uintptr_t>(entry + LEVEL_TREE), LEVEL_NODE_KEY, (uint32_t)level) : 0;
    return node ? node - LEVEL_NODE_OBJECT : 0;
}
inline std::vector<int> elemental_levels(int type) {
    std::vector<int> out;
    if (uintptr_t entry = elemental_entry(type)) tree_keys(rdv<uintptr_t>(entry + LEVEL_TREE), LEVEL_NODE_KEY, 0, out);
    return out;
}
inline int level_number(uintptr_t level) { return level ? (int)rdv<uint32_t>(level - (LEVEL_NODE_KEY - LEVEL_NODE_OBJECT)) : 0; }
inline int mod_effect_level(uintptr_t blueprint, int type) {
    return type >= 0 && type < ELEMENTAL_TYPES ? level_number(rdv<uintptr_t>(blueprint + BLUEPRINT_ELEMENTALS + type * 8)) : 0;
}

struct ModOriginal { uintptr_t levels[ELEMENTAL_TYPES]; uint64_t masks[2]; };
inline std::map<uintptr_t, ModOriginal> mod_originals;
inline void recompute_mod_masks(uintptr_t blueprint, const ModOriginal& original) {
    uint64_t every[2] = {}, present[2] = {};
    for (int t = 0; t < ELEMENTAL_TYPES; t++) {
        uintptr_t entry = elemental_entry(t);
        if (!entry) continue;
        bool on = rdv<uintptr_t>(blueprint + BLUEPRINT_ELEMENTALS + t * 8) != 0;
        for (int m = 0; m < 2; m++) {
            uint64_t bits = rdv<uint64_t>(entry + ELEMENTAL_MASKS + m * 8);
            every[m] |= bits;
            if (on) present[m] |= bits;
        }
    }
    for (int m = 0; m < 2; m++) wr<uint64_t>(blueprint + BLUEPRINT_MASKS + m * 8, (original.masks[m] & ~every[m]) | present[m]);
}
inline bool set_mod_effect(uintptr_t blueprint, int type, int level) {
    if (!weapon_blueprint(blueprint) || !desc_alive(blueprint) || type < 0 || type >= ELEMENTAL_TYPES) return false;
    uintptr_t object = level > 0 ? elemental_level(type, level) : 0;
    if (level > 0 && !object) return false;
    auto [it, fresh] = mod_originals.try_emplace(blueprint);
    if (fresh && (!rd(blueprint + BLUEPRINT_ELEMENTALS, it->second.levels, sizeof it->second.levels) || !rd(blueprint + BLUEPRINT_MASKS, it->second.masks, sizeof it->second.masks))) {
        mod_originals.erase(it);
        return false;
    }
    if (!wr<uintptr_t>(blueprint + BLUEPRINT_ELEMENTALS + type * 8, object)) return false;
    recompute_mod_masks(blueprint, it->second);
    return true;
}
inline void restore_mod(uintptr_t blueprint) {
    auto it = mod_originals.find(blueprint);
    if (it == mod_originals.end()) return;
    if (desc_alive(blueprint)) {
        wr_bytes(blueprint + BLUEPRINT_ELEMENTALS, it->second.levels, sizeof it->second.levels);
        wr_bytes(blueprint + BLUEPRINT_MASKS, it->second.masks, sizeof it->second.masks);
    }
    mod_originals.erase(it);
}

inline void reapply_stats() {
    for (auto& [key, v] : g.stat_overrides)
        if (get_stat(key.first, key.second) != v) write_stat(key.first, key.second, v);
}

inline void forget_moved_descs(const std::map<std::string, uintptr_t>& fresh) {
    std::map<uintptr_t, std::string> was, now;
    for (auto& [id, d] : g.descs) was[d] = id;
    for (auto& [id, d] : fresh) now[d] = id;
    auto kept = [&](uintptr_t d) {
        auto n = now.find(d), w = was.find(d);
        return n != now.end() && (w == was.end() || w->second == n->second);
    };
    for (auto it = g.stat_overrides.begin(); it != g.stat_overrides.end();) it = kept(it->first.first) ? std::next(it) : g.stat_overrides.erase(it);
    for (auto it = slot_originals.begin(); it != slot_originals.end();) it = kept(it->first) ? std::next(it) : slot_originals.erase(it);
    for (auto it = mod_originals.begin(); it != mod_originals.end();) it = kept(it->first) ? std::next(it) : mod_originals.erase(it);
}

inline void calibrate_stats(const std::vector<std::pair<uintptr_t, const ItemInfo*>>& descs, StatField out[ST_COUNT]) {
    const int SPAN = 0x800;
    std::vector<std::vector<uint8_t>> bufs;
    std::vector<const ItemInfo*> infos;
    for (auto& [d, info] : descs) {
        std::vector<uint8_t> b(SPAN);
        if (!rd(d, b.data(), SPAN)) continue;
        bufs.push_back(std::move(b));
        infos.push_back(info);
    }
    for (int s = 0; s < ST_COUNT; s++) {
        std::map<std::tuple<int, bool, int>, std::pair<int, int>> votes;
        int samples = 0;
        for (size_t k = 0; k < bufs.size(); k++) {
            float v = infos[k]->st[s];
            if (std::isnan(v)) continue;
            samples++;
            bool integral = v == std::floor(v) && std::fabs(v) < 1e9f;
            for (int off = 0; off + 4 <= SPAN; off += 4) {
                float f;
                int n;
                memcpy(&f, &bufs[k][off], 4);
                memcpy(&n, &bufs[k][off], 4);
                if (std::fabs(f - v) <= 1e-4f * std::max(1.0f, std::fabs(v))) {
                    auto& e = votes[{off, true, -1}];
                    e.first++;
                    if (v != 0) e.second++;
                }
                if (integral && n == (int)v) {
                    auto& e = votes[{off, false, -1}];
                    e.first++;
                    if (v != 0) e.second++;
                }
                for (int shift = 0; integral && v >= 0 && v <= NIBBLE && shift < 32; shift += 4)
                    if ((((uint32_t)n >> shift) & NIBBLE) == (uint32_t)v) {
                        auto& e = votes[{off, false, shift}];
                        e.first++;
                        if (v != 0) e.second++;
                    }
            }
        }
        StatField best;
        best.samples = samples;
        for (auto& [k, e] : votes)
            if (e.first > best.votes + (std::get<2>(k) >= 0 ? samples / 50 : 0) && e.second >= std::min(5, std::max(2, samples)))
                best = {std::get<0>(k), std::get<1>(k), e.first, samples, std::get<2>(k)};
        bool few = samples > 0 && samples < 8;
        if (few ? best.votes < samples || best.votes < 2 : best.votes < std::max(8, (int)(samples * 0.7))) best.off = -1;
        out[s] = best;
    }
}

using ClassStats = std::array<std::map<uintptr_t, StatField>, ST_COUNT>;
const int CLASS_SAMPLES = 8, CLASS_VALUES = 3;

inline ClassStats calibrate_classes(const std::vector<std::pair<uintptr_t, const ItemInfo*>>& descs, const StatField global[ST_COUNT]) {
    std::map<uintptr_t, std::vector<std::pair<uintptr_t, const ItemInfo*>>> by_class;
    for (auto& d : descs) by_class[rdv<uintptr_t>(d.first)].push_back(d);
    ClassStats out;
    for (auto& [vt, list] : by_class) {
        if (!vt) continue;
        StatField fields[ST_COUNT];
        calibrate_stats(list, fields);
        for (int s = 0; s < ST_COUNT; s++) {
            std::set<float> values;
            for (auto& [d, info] : list)
                if (!std::isnan(info->st[s])) values.insert(info->st[s]);
            if ((int)values.size() < CLASS_VALUES) continue;
            if (fields[s].off >= 0 && fields[s].samples >= CLASS_SAMPLES && (fields[s].off != global[s].off || fields[s].is_float != global[s].is_float || fields[s].shift != global[s].shift))
                out[s][vt] = fields[s];
        }
    }
    return out;
}

inline const char CONTEXT_CTOR_CODE[] = "E8 ? ? ? ? 48 8B D0 48 8D 4D 18 E8 ? ? ? ? 48 8B 4C 24 78";
inline const char ELEMENTAL_ROOT_CODE[] = "48 8B 0D ? ? ? ? 48 8B 91 B0 0B 00 00 48 85 D2";

inline bool resolve_classes(uintptr_t base) {
    std::lock_guard<std::mutex> l(mx);
    g.base = base;
    g.vt_money = find_vtable(base, "InventoryMoney");
    g.vt_manager = find_vtable(base, "ItemManager");
    for (int i = 0; i < N_INV_CLASSES; i++) g.vt_inv[i] = find_vtable(base, INV_CLASSES[i]);
    g.vt_player = find_vtable(base, "PlayerDI");
    g.vt_inv_container = find_vtable(base, "InventoryContainerDI");
    g.vt_tutorial_player = find_vtable(base, "TutorialPlayerDI");
    g.vt_human = find_vtable(base, "HumanAI");
    const char* health_classes[] = {"HealthModule", "ArmorHealthModule", "BodyPartsHealthModule"};
    for (int i = 0; i < 3; i++) g.vt_health[i] = find_vtable(base, health_classes[i]);
    g.vt_equipment = find_vtable(base, "EquipmentController");
    g.vt_firearm_desc = find_vtable(base, "ItemDescFirearm");
    g.vt_prison_data = find_vtable(base, "ReplData@Prison");
    g.vt_prison_sensor = find_vtable(base, "SensorPrisonRush");
    g.vt_rope = find_vtable(base, "RopeLocomotionController");
    g.vt_logical_player = find_vtable(base, "LogicalPlayer");
    g.vt_logical_level = find_vtable(base, "LogicalLevel");
    g.vt_hud = find_vtable(base, "HUDScreenBase");
    g.vt_mission_def = find_vtable(base, ".?AUZombieMissionActionDef");
#if !FATRAINER_VISUALS
    g.vt_chat_input = find_vtable(base, "HudChatInput");
    g.vt_bozak_timer = find_vtable(base, "BozakTimerPhase@Quests");
#endif
    g.vt_upgrade_desc = find_vtable(base, "ItemDescCraftPart");
    g.vt_blueprint_desc = find_vtable(base, "ItemDescCraftPlan");
    if (auto hits = find_code(base, CONTEXT_CTOR_CODE, 2); hits.size() == 1) g.context_ctor = rip_target(hits[0], 1, 5);
    if (auto hits = find_code(base, ELEMENTAL_ROOT_CODE, 2); hits.size() == 1) g.elemental_root = rip_target(hits[0], 3, 7);
    g.player_control = g.vt_player ? base_offset(base, g.vt_player, "IControlObject") : -1;
    g.human_control = g.vt_human ? base_offset(base, g.vt_human, "IControlObject") : -1;
    g.sensor_control = g.vt_prison_sensor ? base_offset(base, g.vt_prison_sensor, "IControlObject") : -1;
    g.sensor_rtti = g.vt_prison_sensor ? base_offset(base, g.vt_prison_sensor, "CRTTIObject") : -1;
    bool ok = g.vt_money && g.vt_inv[0];
    g.status = ok ? "ready" : "game classes not found (game updated?)";
    return ok;
}

const int PLAYER_CONTAINERS = 0x938, CONTAINER_COUNT = 5, CONTAINER_INVENTORIES = 0x40, CONTAINER_SLOTS = 10;

inline std::map<std::string, uintptr_t> read_descs(const std::vector<uintptr_t>& managers, int name_off, std::vector<std::pair<uintptr_t, const ItemInfo*>>* list = nullptr) {
    std::map<std::string, uintptr_t> descs;
    for (auto m : managers) {
        uintptr_t arr = rdv<uintptr_t>(m) == g.vt_manager ? rdv<uintptr_t>(m + 0x50) : 0;
        uint32_t n = rdv<uint32_t>(m + 0x58);
        if (!arr || n < 100 || n > 20000) continue;
        for (uint32_t i = 0; i < n; i++) {
            uintptr_t d = rdv<uintptr_t>(arr + i * 8);
            if (auto info = str_at(rdv<uintptr_t>(d + name_off)))
                if (descs.emplace(info->id, d).second && list) list->push_back({d, info});
        }
    }
    return descs;
}

inline bool reload_descs() {
    std::lock_guard<std::mutex> l(mx);
    auto fresh = g.scanning ? std::map<std::string, uintptr_t>{} : read_descs(g.managers, g.desc_name);
    if (fresh.empty() || fresh == g.descs) return false;
    forget_moved_descs(fresh);
    g.descs = std::move(fresh);
    note_spare_type();
    return true;
}

inline std::set<uintptr_t> owned_inventories(const std::vector<uintptr_t>& players) {
    std::set<uintptr_t> owned;
    for (uintptr_t p : players)
        for (int c = 0; c < CONTAINER_COUNT && g.vt_inv_container; c++) {
            uintptr_t container = rdv<uintptr_t>(p + PLAYER_CONTAINERS + c * 8);
            if (!container || rdv<uintptr_t>(container) != g.vt_inv_container) continue;
            for (int i = 0; i < CONTAINER_SLOTS; i++)
                if (uintptr_t inv = rdv<uintptr_t>(container + CONTAINER_INVENTORIES + i * 8)) owned.insert(inv);
        }
    return owned;
}

inline void refresh() {
    std::vector<uintptr_t> vts;
    {
        std::lock_guard<std::mutex> l(mx);
        if (g.scanning || !g.vt_money) return;
        g.scanning = true;
        vts = {g.vt_money, g.vt_manager};
        for (auto v : g.vt_inv) vts.push_back(v);
        vts.push_back(g.vt_player);
        vts.push_back(g.vt_equipment);
        vts.push_back(g.vt_prison_data);
        vts.push_back(g.vt_prison_sensor);
        vts.push_back(g.vt_rope);
        vts.push_back(g.vt_logical_player);
        vts.push_back(g.vt_mission_def);
#if !FATRAINER_VISUALS
        vts.push_back(g.vt_chat_input);
        vts.push_back(g.vt_bozak_timer);
#endif
    }
    DWORD t0 = GetTickCount();
    auto found = scan(vts);
    for (auto& s : sections(g.base))
        if (s.name == ".data" && g.vt_manager && !IsBadReadPtr((const void*)s.start, s.end - s.start))
            for (uintptr_t p = s.start; p + 8 <= s.end; p += 8)
                if (*(const uintptr_t*)p == g.vt_manager) found[1].push_back(p);
    DWORD t_scan = GetTickCount() - t0;

    auto owned = owned_inventories(found[2 + N_INV_CLASSES]);
    auto stale = [&](uintptr_t o) { return !owned.empty() && !owned.count(o); };
    std::vector<uintptr_t> wallets;
    for (auto w : found[0]) {
        if (stale(w)) continue;
        int m = rdv<int>(w + 0x40, -1);
        if (m >= 0 && m < 1000000000) wallets.push_back(w);
    }

    std::vector<Inventory> invs;
    std::vector<uintptr_t> all;
    for (int c = 0; c < N_INV_CLASSES; c++)
        for (auto o : found[2 + c]) {
            if (stale(o)) continue;
            uintptr_t arr = rdv<uintptr_t>(o + 0x40);
            uint32_t n = rdv<uint32_t>(o + 0x48);
            int cap = rdv<int>(o + 0x58);
            Kind k = INV_KINDS[c];
            const int UNLIMITED = 100000;
            if (k == K_BACKPACK && (cap < 0 || cap == INT32_MAX)) k = K_STASH;
            if (k == K_BACKPACK && cap >= UNLIMITED) continue;
            if (n > 4000 || ((!arr || n == 0) && k != K_STASH)) continue;
            Inventory inv{o, k, cap, {}};
            for (uint32_t i = 0; i < n && k != K_COLLECTABLES; i++) {
                uintptr_t it = rdv<uintptr_t>(arr + i * 8);
                if (it < 0x10000 || rdv<int>(it + 0x40, INT32_MIN) == INT32_MIN) continue;
                inv.items.push_back({it, nullptr, ""});
                all.push_back(it);
            }
            if (!inv.items.empty() || k == K_STASH || k == K_COLLECTABLES) invs.push_back(std::move(inv));
        }
    int sc = 0;
    NameRule rule = calibrate_names(all, &sc);
    for (auto& inv : invs)
        for (auto& it : inv.items) {
            it.info = resolve(it.addr, rule);
            if (it.info) it.name = display_name(it.info);
            else { char b[40]; snprintf(b, sizeof b, "Unknown item %llx", (unsigned long long)it.addr); it.name = b; }
        }
    std::stable_sort(invs.begin(), invs.end(), [](auto& a, auto& b) {
        return a.kind != b.kind ? a.kind < b.kind : a.items.size() > b.items.size();
    });

    int name_off = rule.kind == 2 ? rule.o2 : 0x18;
    std::vector<std::pair<uintptr_t, const ItemInfo*>> desc_list;
    auto descs = read_descs(found[1], name_off, &desc_list);
    std::set<uintptr_t> desc_vts;
    for (auto& [d, info] : desc_list)
        if (uintptr_t vt = rdv<uintptr_t>(d); in_image(vt)) desc_vts.insert(vt);
    StatField stats[ST_COUNT];
    calibrate_stats(desc_list, stats);
    auto class_stats = calibrate_classes(desc_list, stats);

    std::lock_guard<std::mutex> l(mx);
    int calibrated = 0;
    for (int s = 0; s < ST_COUNT; s++) {
        if (g.stats[s].off >= 0) stats[s] = g.stats[s];
        for (auto& [vt, f] : g.class_stats[s]) class_stats[s][vt] = f;
        calibrated += stats[s].off >= 0 || !class_stats[s].empty();
    }
    g.players = found[2 + N_INV_CLASSES];
    g.equipment = found[3 + N_INV_CLASSES];
    g.prison_data = found[4 + N_INV_CLASSES];
    g.prison_sensors = found[5 + N_INV_CLASSES];
    g.ropes = found[6 + N_INV_CLASSES];
    g.logical_players = found[7 + N_INV_CLASSES];
    g.mission_defs = found[8 + N_INV_CLASSES];
#if !FATRAINER_VISUALS
    g.chat_inputs = found[9 + N_INV_CLASSES];
    g.bozak_timers = found[10 + N_INV_CLASSES];
#endif
    g.wallets = wallets;
    g.invs = std::move(invs);
    g.managers = found[1];
    forget_moved_descs(descs);
    g.descs = std::move(descs);
    note_spare_type();
    g.desc_vts = std::move(desc_vts);
    for (int s = 0; s < ST_COUNT; s++) g.stats[s] = stats[s], g.class_stats[s] = std::move(class_stats[s]);
    g.desc_name = name_off;
    g.rule = rule;
    char s[260];
    snprintf(s, sizeof s,
             "%zu/%zu wallets, %zu inventories, %zu items, names %d/%zu (rule %d +%x +%x), %zu item types, %d/%d stats, scan %lu ms, total %lu ms",
             wallets.size(), found[0].size(), g.invs.size(), all.size(), sc, std::min<size_t>(all.size(), 80), rule.kind,
             rule.o1, rule.o2, g.descs.size(), calibrated, (int)ST_COUNT, (unsigned long)t_scan,
             (unsigned long)(GetTickCount() - t0));
    g.status = s;
    g.scanning = false;
}

#if !FATRAINER_VISUALS
const int CHAT_INPUT_OPEN = 0x6c;

inline bool chat_open() {
    std::lock_guard<std::mutex> l(mx);
    for (uintptr_t c : g.chat_inputs)
        if (rdv<uintptr_t>(c) == g.vt_chat_input && rdv<uint8_t>(c + CHAT_INPUT_OPEN)) return true;
    return false;
}
#endif

inline std::string inventory_report() {
    std::string out;
    for (auto& inv : g.invs) out += std::string(" ") + KIND_NAMES[inv.kind] + "(" + std::to_string(inv.items.size()) + "/" + std::to_string(inv.capacity) + ")";
    return out;
}

inline std::string stat_report() {
    std::string out;
    for (int s = 0; s < ST_COUNT; s++) {
        char b[96];
        auto& f = g.stats[s];
        if (!g.class_stats[s].empty()) out += std::string(STAT_KEYS[s]) + " in " + std::to_string(g.class_stats[s].size()) + " classes, ";
        if (f.off >= 0 && f.shift >= 0) snprintf(b, sizeof b, "%s=bits+%x>>%d(%d/%d) ", STAT_KEYS[s], f.off, f.shift, f.votes, f.samples);
        else snprintf(b, sizeof b, "%s=%s+%x(%d/%d) ", STAT_KEYS[s], f.off < 0 ? "none" : f.is_float ? "f" : "i", f.off < 0 ? 0 : f.off, f.votes, f.samples);
        out += b;
    }
    return out;
}

inline std::string mods_report() {
    int upgrades = 0, blueprints = 0, weapons = 0;
    for (auto& [id, d] : g.descs) upgrades += upgrade_desc(d), blueprints += weapon_blueprint(d), weapons += has_upgrade_slots(d);
    std::string levels;
    for (int t : {0, 1, 2, 3, 4, 5, 6, 8, 11}) levels += " " + std::to_string(t) + ":" + std::to_string(elemental_levels(t).size());
    char b[200];
    snprintf(b, sizeof b, "context %s, %d upgrades, %d mods, %d weapon types, levels%s", g.context_ctor ? "ok" : "missing", upgrades, blueprints, weapons, levels.c_str());
    return b;
}

inline Kind default_target(const char* id) {
    if (!strncmp(id, "Ammo_", 5)) return K_AMMO;
    for (const char* p : {"Craft_", "Medkit_", "LockpickItem", "misc_"})
        if (!strncmp(id, p, strlen(p))) return K_MATERIALS;
    return K_BACKPACK;
}

inline const Inventory* find_inventory(Kind k) {
    for (auto& inv : g.invs)
        if (inv.kind == k) return &inv;
    return nullptr;
}

inline uintptr_t pick_template(const Inventory* target) {
    auto plain = [](const Inventory& inv) -> uintptr_t {
        for (auto& it : inv.items)
            if (it.info && !rdv<uintptr_t>(it.addr + 0xA0)) return it.addr;
        return 0;
    };
    if (target)
        if (uintptr_t t = plain(*target)) return t;
    for (auto& inv : g.invs)
        if (uintptr_t t = plain(inv)) return t;
    return 0;
}

using AddItemFn =void(__fastcall*)(uintptr_t inv, void* data, int reason, bool flag);

inline int count_of(uintptr_t inv, uintptr_t desc) {
    uintptr_t arr = rdv<uintptr_t>(inv + 0x40);
    uint32_t n = rdv<uint32_t>(inv + 0x48);
    int total = 0;
    for (uint32_t i = 0; i < n && i < 4000; i++) {
        uintptr_t it = rdv<uintptr_t>(arr + i * 8);
        if (rdv<uintptr_t>(it + 0x60) == desc) total += std::max(1, rdv<int>(it + 0x40));
    }
    return total + (int)n * 1000000;
}

inline bool give(uintptr_t inv, uintptr_t tmpl_item, uintptr_t desc, int amount) {
    uint8_t data[0xC0];
    if (!rd(tmpl_item + 0x40, data, sizeof data) || !desc) return false;
    memcpy(data + 0x00, &amount, 4);
    memcpy(data + 0x20, &desc, 8);
    uintptr_t none = 0;
    memcpy(data + 0x60, &none, 8);
    auto fn = (AddItemFn)rdv<uintptr_t>(rdv<uintptr_t>(inv) + 6 * 8);
    if (!fn) return false;
    int before = count_of(inv, desc);
    fn(inv, data, 0, false);
    if (count_of(inv, desc) != before) return true;
    fn(inv, data, 0, true);
    return count_of(inv, desc) != before;
}

using RemoveOneFn = bool(__fastcall*)(uintptr_t inv, uintptr_t item, int reason);
using RemoveStackFn = int(__fastcall*)(uintptr_t inv, uintptr_t item, int count, int reason);
const int SLOT_REMOVE_ONE = 9, SLOT_REMOVE_STACK = 10, WHOLE_STACK = -1;

inline bool holds(uintptr_t inv, uintptr_t item) {
    uintptr_t arr = rdv<uintptr_t>(inv + 0x40);
    uint32_t n = rdv<uint32_t>(inv + 0x48);
    for (uint32_t i = 0; i < n && i < 4000; i++)
        if (rdv<uintptr_t>(arr + i * 8) == item) return true;
    return false;
}

inline bool remove_item(uintptr_t inv, uintptr_t item, Kind kind) {
    uintptr_t vt = rdv<uintptr_t>(inv);
    if (!vt || !holds(inv, item)) return false;
    if (kind != K_AMMO)
        if (auto stack = (RemoveStackFn)rdv<uintptr_t>(vt + SLOT_REMOVE_STACK * 8)) stack(inv, item, WHOLE_STACK, 0);
    if (!holds(inv, item)) return true;
    if (auto one = (RemoveOneFn)rdv<uintptr_t>(vt + SLOT_REMOVE_ONE * 8)) one(inv, item, 0);
    return !holds(inv, item);
}

inline std::vector<Kind> give_order(Kind first) {
    std::vector<Kind> order = {first};
    for (Kind k : {K_MATERIALS, K_BACKPACK, K_TOOLS, K_COLLECTABLES, K_STASH})
        if (k != first) order.push_back(k);
    return order;
}

inline bool in_module(uintptr_t p) {
    for (auto& s : sections(g.base))
        if (p >= s.start && p < s.end) return true;
    return false;
}

inline uintptr_t live_template(uintptr_t inv) {
    uintptr_t arr = rdv<uintptr_t>(inv + 0x40);
    uint32_t n = rdv<uint32_t>(inv + 0x48);
    for (uint32_t i = 0; i < n && i < 4000; i++) {
        uintptr_t it = rdv<uintptr_t>(arr + i * 8);
        uintptr_t context_vt = rdv<uintptr_t>(it + 0x40 + 0x18), desc = rdv<uintptr_t>(it + 0x60);
        if (in_module(context_vt) && desc && g.descs.size() && !rdv<uintptr_t>(it + 0xA0) && rdv<int>(it + 0x40) > 0) return it;
    }
    return 0;
}

inline bool live_inventory(uintptr_t inv) {
    uintptr_t vt = rdv<uintptr_t>(inv);
    for (uintptr_t v : g.vt_inv)
        if (v && vt == v) return true;
    return false;
}

inline int rebuild_items_with_mod(uintptr_t mod) {
    int rebuilt = 0;
    for (auto& inv : g.invs) {
        if (!live_inventory(inv.obj)) continue;
        uintptr_t arr = rdv<uintptr_t>(inv.obj + 0x40);
        uint32_t n = rdv<uint32_t>(inv.obj + 0x48);
        for (uint32_t i = 0; i < n && i < 4000; i++) {
            uintptr_t item = rdv<uintptr_t>(arr + i * 8);
            ItemMods m = item_mods(item);
            if (mod && m.mod == mod && rebuild_item(item, mod, m.parts)) rebuilt++;
        }
    }
    return rebuilt;
}

inline int give_anywhere(Kind first, uintptr_t desc, int amount) {
    uintptr_t fallback_template = 0;
    std::vector<std::pair<Kind, uintptr_t>> targets;
    {
        std::lock_guard<std::mutex> l(mx);
        for (Kind k : give_order(first))
            if (auto* i = find_inventory(k)) targets.push_back({k, i->obj});
        for (auto& inv : g.invs)
            if (!fallback_template && live_inventory(inv.obj)) fallback_template = live_template(inv.obj);
    }
    for (auto [k, inv] : targets) {
        if (!live_inventory(inv)) continue;
        uintptr_t tmpl = live_template(inv);
        if (!tmpl) tmpl = fallback_template;
        if (tmpl && give(inv, tmpl, desc, amount)) return k;
    }
    return -1;
}

}
