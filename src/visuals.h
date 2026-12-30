#pragma once
#include <windows.h>
#include <dxgi.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include "color.h"
#include "config.h"
#include "game.h"
#include "pak.h"

namespace visuals {

using game::rdv;

using game::rd;

const int SLOT_VAR_FLOAT = 114, SLOT_VAR_VEC3 = 116, VAR_SLOTS = 1024;
using VarFloatFn = float (*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t);
using VarVec3Fn = float* (*)(uintptr_t, float*, uintptr_t, uintptr_t, uintptr_t);
inline VarFloatFn original_var_float = nullptr;
inline VarVec3Fn original_var_vec3 = nullptr;
inline uintptr_t var_vtable[VAR_SLOTS + 1];

inline void tint(float* c, const float color[3], float scale) {
    float peak = std::max({color[0], color[1], color[2], 0.001f}), bright = std::max({c[0], c[1], c[2]}) * scale;
    for (int k = 0; k < 3; k++) c[k] = color[k] / peak * bright;
}

const float TRACK_GREY_SATURATION = 0.15f, TRACK_GREY_DIM = 0.4f;

inline float saturation_of(const float c[3]) {
    float peak = std::max({c[0], c[1], c[2]}), low = std::min({c[0], c[1], c[2]});
    return peak > 0 ? (peak - low) / peak : 0;
}

inline float hue_of(const float c[3]) {
    float peak = std::max({c[0], c[1], c[2]}), span = peak - std::min({c[0], c[1], c[2]});
    if (span <= 0) return 0;
    float h = peak == c[0] ? std::fmod((c[1] - c[2]) / span, 6.0f) : peak == c[1] ? (c[2] - c[0]) / span + 2 : (c[0] - c[1]) / span + 4;
    return h < 0 ? h + 6 : h;
}

inline void tint_track(float* c, const float color[3]) {
    if (saturation_of(color) < TRACK_GREY_SATURATION) {
        for (int k = 0; k < 3; k++) c[k] *= TRACK_GREY_DIM;
        return;
    }
    float value = std::max({c[0], c[1], c[2]}), low = value * (1 - saturation_of(c)), h = hue_of(color);
    float rise = low + (value - low) * (1 - std::fabs(std::fmod(h, 2.0f) - 1));
    int sector = (int)h % 6;
    const float table[6][3] = {{value, rise, low}, {rise, value, low}, {low, value, rise}, {low, rise, value}, {rise, low, value}, {value, low, rise}};
    for (int k = 0; k < 3; k++) c[k] = table[sector][k];
}

inline bool hunter_glow_var(const char* s) { return !strncmp(s, "v3_btz_zombie_v", 15) && !strstr(s, "not_drained"); }

struct SurvivorGlow { const char* key; const char* label; std::vector<const char*> vars; };
inline const SurvivorGlow SURVIVOR_GLOWS[] = {
    {"normal", "Survivors", {"v3_btz_human_glow_color_default"}},
    {"uv", "Hit by UV Suppressor", {"v3_btz_human_glow_color_ld"}},
    {"horde", "Marked by Horde Summoner", {"v3_btz_human_glow_color_cth"}},
    {"sense", "Hit by Sense Suppressor", {"v3_btz_human_glow_color_camo", "v3_btz_human_glow_color_camo_spit"}},
};

struct BtzColor { const char* key; const char* label; std::vector<const char*> vars, fx; };
inline const BtzColor BTZ_COLORS[] = {
    {"uv_block", "Veins in UV light", {"v3_btz_zombie_uv_block_color", "v3_btz_zombie_uv_block_color_fpp"}, {}},
    {"fill_light", "Night Hunter fill light", {"f_btz_zombie_fill_light_color"}, {}},
    {"toxic", "Toxic spit",
     {},
     {"toxic_spit_trail_sequence", "toxic_spit_sequence", "toxic_spit_trace", "toxic_spit_splash_trace", "hunter_spit_toxic_motion_trail",
      "toxic_spit_floor", "toxic_spit_wall"}},
    {"uv_spit", "UV Suppressor spit",
     {},
     {"btz_spit_fly_black_sequence", "disable_flashlight_explosion_sequence", "disable_flash_light_trace", "disable_flash_light_splash_trace",
      "disable_flash_light_splash_hit_trace", "hunter_spit_ld_motion_trail"}},
    {"sense_spit", "Sense Suppressor spit",
     {},
     {"camo_spit_trail_sequence", "camo_spit_sequence", "camo_spit_trace", "camo_spit_splash_trace", "camo_spit_splash_hit_trace",
      "hunter_spit_camo_motion_trail"}},
    {"horde_spit", "Horde Summoner spit",
     {},
     {"horde_control_explosion_sequence", "control_the_horde_trace", "control_the_horde_splash_trace", "control_the_horde_splash_hit_trace",
      "hunter_spit_cth_motion_trail"}},
};

inline const config::HudColor* chosen(const std::map<std::string, config::HudColor>& colors, const char* key) {
    auto it = colors.find(key);
    return it != colors.end() && it->second.on ? &it->second : nullptr;
}

inline const config::HudColor* var_color_for(const char* var) {
    for (auto& g : SURVIVOR_GLOWS)
        for (const char* name : g.vars)
            if (!strcmp(var, name)) return chosen(config::cfg.survivor_glow, g.key);
    for (auto& b : BTZ_COLORS)
        for (const char* name : b.vars)
            if (!strcmp(var, name)) return chosen(config::cfg.btz_colors, b.key);
    return nullptr;
}

inline bool var_colors_on() {
    for (auto& [key, g] : config::cfg.survivor_glow)
        if (g.on) return true;
    for (auto& b : BTZ_COLORS)
        if (!b.vars.empty() && chosen(config::cfg.btz_colors, b.key)) return true;
    return false;
}

inline float* tinted_var_vec3(uintptr_t self, float* out, uintptr_t name, uintptr_t scope, uintptr_t extra) {
    float* v = original_var_vec3(self, out, name, scope, extra);
    auto& glow = config::cfg.hunter_glow;
    const char* s = name ? *(const char**)name : nullptr;
    if (!v || !s) return v;
    const config::HudColor* survivor = glow.on && hunter_glow_var(s) ? nullptr : var_color_for(s);
    if (!survivor && !(glow.on && hunter_glow_var(s))) return v;
    float c[3] = {v[0], v[1], v[2]};
    tint(c, survivor ? survivor->color : glow.color, survivor ? 1.0f : glow.glow);
    memcpy(out, c, sizeof c);
    return out;
}

inline void install_var_hook(uintptr_t root, bool floats_wanted, VarFloatFn scaled_float) {
    uintptr_t object = rdv<uintptr_t>(root), current = rdv<uintptr_t>(object);
    uintptr_t ours = (uintptr_t)&var_vtable[1];
    if (!current || current == ours || !(floats_wanted || config::cfg.hunter_glow.on || var_colors_on())) return;
    for (size_t n = VAR_SLOTS + 1; n > SLOT_VAR_VEC3 + 1; n /= 2)
        if (rd(current - 8, var_vtable, n * 8)) {
            original_var_float = (VarFloatFn)var_vtable[1 + SLOT_VAR_FLOAT];
            original_var_vec3 = (VarVec3Fn)var_vtable[1 + SLOT_VAR_VEC3];
            if (scaled_float) var_vtable[1 + SLOT_VAR_FLOAT] = (uintptr_t)scaled_float;
            var_vtable[1 + SLOT_VAR_VEC3] = (uintptr_t)&tinted_var_vec3;
            game::wr<uintptr_t>(object, ours);
            return;
        }
}

const int FLASH_COLORS[] = {0x180, 0x18c, 0x198, 0x1a4, 0x1b0}, FLASH_BEAMS[] = {0x198, 0x1b0};
const int FLASH_INTENSITIES[] = {0x1bc, 0x1c0};
const int FLASH_PART_BYTES = 0x1c4 - 0x180;
struct UvOriginal { const ItemInfo* item; uint8_t bytes[FLASH_PART_BYTES]; };
inline std::map<uintptr_t, UvOriginal> uv_originals;
inline bool uv_applied = false, uv_lost = false;

inline bool uv_desc(uintptr_t desc) {
    float c[3];
    return rd(desc + FLASH_COLORS[0], c, sizeof c) && c[2] >= 200 && c[2] <= 260 && c[1] < 50 && c[0] < 120;
}

inline void forget_stale_uv() {
    for (auto it = uv_originals.begin(); it != uv_originals.end();) {
        if (game::holds_item(it->first, it->second.item)) ++it;
        else it = uv_originals.erase(it), uv_lost = true;
    }
}

inline void apply_uv_light(bool on, const float color[3], float glow) {
    forget_stale_uv();
    if (!on) {
        if (uv_applied)
            for (auto& [desc, o] : uv_originals) game::wr_bytes(desc + FLASH_COLORS[0], o.bytes, sizeof o.bytes);
        uv_applied = false;
        return;
    }
    for (int i = 0; i < ITEM_COUNT; i++) {
        if (std::isnan(ITEMS[i].st[ST_DepletionTime])) continue;
        auto d = game::g.descs.find(ITEMS[i].id);
        if (d == game::g.descs.end() || uv_originals.count(d->second) || !game::holds_item(d->second, &ITEMS[i]) || !uv_desc(d->second)) continue;
        UvOriginal o{&ITEMS[i], {}};
        if (rd(d->second + FLASH_COLORS[0], o.bytes, sizeof o.bytes)) uv_originals[d->second] = o, uv_lost = false;
    }
    for (auto& [desc, o] : uv_originals) {
        uint8_t now[FLASH_PART_BYTES];
        memcpy(now, o.bytes, sizeof now);
        for (int at : FLASH_COLORS) tint((float*)(now + at - FLASH_COLORS[0]), color, 1.0f);
        for (int at : FLASH_BEAMS)
            for (int k = 0; k < 3; k++) ((float*)(now + at - FLASH_COLORS[0]))[k] *= glow;
        for (int at : FLASH_INTENSITIES) *(float*)(now + at - FLASH_COLORS[0]) *= glow;
        uint8_t current[FLASH_PART_BYTES];
        if (rd(desc + FLASH_COLORS[0], current, sizeof current) && memcmp(current, now, sizeof now))
            game::wr_bytes(desc + FLASH_COLORS[0], now, sizeof now);
    }
    uv_applied = true;
}

struct FxClass { const char* name; int map; std::vector<int> tracks; };
inline const FxClass FX_CLASSES[] = {
    {"CFXParticleDef", 0x48, {0xc0}},     {"CFXStandardDef", 0x60, {0xb0}}, {"CFXSequenceDef", 0x78, {}},
    {"CFXFlareDef", 0x90, {0x98, 0x120, 0x1d8}}, {"CFXTraceDef", 0xa8, {0x98}}, {"CFXBlurTrailDef", 0xc0, {0x68}},
    {"CFXLightDef", 0xf0, {0x68}},
};
const int FX_CLASS_COUNT = sizeof FX_CLASSES / sizeof FX_CLASSES[0];
const char FX_MANAGER_CODE[] = "4C 8B 3D ? ? ? ? B9 A0 00 00 00 48 8B EA";
const int FX_MAP_COUNT = 0x8, FX_NODE_DEF = 8, FX_DEF_NAME = 8, FX_TRACK_COUNT = 8, FX_KEY_SIZE = 0x3c, FX_KEY_MIN = 0x10, FX_KEY_MAX = 0x20;
const int FX_ELEMENTS = 0x70, FX_ELEMENT_NODE = 0xc8, FX_ELEMENT_DEFS[] = {0x10, 0x18};
const int FX_MAX_KEYS = 256, FX_MAX_NODES = 40000, FX_MAX_ELEMENTS = 64, FX_MAX_DEPTH = 4, FX_TREE_DEPTH = 64;
const DWORD FX_REBUILD_MS = 3000;

struct FxTrack { uintptr_t def, vtable; int at; size_t color; };
struct FxKeys { std::vector<uint8_t> original, written; };
struct FxState {
    bool resolved = false;
    uintptr_t global = 0, manager_vtable = 0, vtables[FX_CLASS_COUNT] = {}, manager = 0;
    uint32_t counts[FX_CLASS_COUNT] = {};
    DWORD built_at = 0;
    std::vector<FxTrack> tracks;
    std::map<uintptr_t, FxKeys> keys;
};
inline FxState fx;

inline std::string fx_base(std::string name) {
    for (char& ch : name) ch = (char)tolower((unsigned char)ch);
    size_t slash = name.find_last_of("/\\");
    if (slash != std::string::npos) name = name.substr(slash + 1);
    if (name.size() > 3 && !name.compare(name.size() - 3, 3, ".fx")) name.resize(name.size() - 3);
    return name;
}

inline int fx_class_of(uintptr_t def) {
    uintptr_t vt = rdv<uintptr_t>(def);
    for (int i = 0; vt && i < FX_CLASS_COUNT; i++)
        if (fx.vtables[i] == vt) return i;
    return -1;
}

inline void fx_collect(uintptr_t def, size_t color, int depth, std::set<uintptr_t>& seen) {
    int cls = fx_class_of(def);
    if (cls < 0 || depth > FX_MAX_DEPTH || !seen.insert(def).second) return;
    for (int at : FX_CLASSES[cls].tracks) fx.tracks.push_back({def, fx.vtables[cls], at, color});
    uintptr_t node = FX_CLASSES[cls].tracks.empty() ? rdv<uintptr_t>(def + FX_ELEMENTS) : 0;
    for (int n = 0; node && n < FX_MAX_ELEMENTS; n++, node = rdv<uintptr_t>(node))
        for (int at : FX_ELEMENT_DEFS) fx_collect(rdv<uintptr_t>(node - FX_ELEMENT_NODE + at), color, depth + 1, seen);
}

template <class F> inline void fx_each_def(uintptr_t node, int depth, int& budget, F&& f) {
    if (!node || depth >= FX_TREE_DEPTH || budget-- <= 0) return;
    fx_each_def(rdv<uintptr_t>(node + game::TREE_LESS), depth + 1, budget, f);
    f(rdv<uintptr_t>(node - FX_NODE_DEF));
    fx_each_def(rdv<uintptr_t>(node + game::TREE_MORE), depth + 1, budget, f);
}

inline void fx_rebuild() {
    std::map<std::string, size_t> wanted;
    for (size_t c = 0; c < std::size(BTZ_COLORS); c++)
        for (const char* name : BTZ_COLORS[c].fx) wanted[name] = c;
    fx.tracks.clear();
    std::set<uintptr_t> seen;
    int budget = FX_MAX_NODES;
    for (int i = 0; i < FX_CLASS_COUNT; i++)
        fx_each_def(rdv<uintptr_t>(fx.manager + FX_CLASSES[i].map), 0, budget, [&](uintptr_t def) {
            char name[96] = {};
            uintptr_t text = rdv<uintptr_t>(def + FX_DEF_NAME);
            if (!text || !rd(text, name, sizeof name - 1)) return;
            auto it = wanted.find(fx_base(name));
            if (it != wanted.end()) fx_collect(def, it->second, 0, seen);
        });
}

inline bool fx_find_manager(void (*log)(const char*, ...)) {
    if (fx.resolved) return fx.global && fx.manager_vtable;
    HMODULE engine = GetModuleHandleA("engine_x64_rwdi.dll");
    if (!engine) return false;
    fx.resolved = true;
    uintptr_t base = (uintptr_t)engine;
    for (int i = 0; i < FX_CLASS_COUNT; i++) fx.vtables[i] = game::find_vtable(base, FX_CLASSES[i].name);
    auto hit = game::find_code(base, FX_MANAGER_CODE);
    fx.global = hit.empty() ? 0 : game::rip_target(hit[0], 3, 7);
    fx.manager_vtable = game::find_vtable(base, "CFXDefinitionManager");
    log("fx: definition manager %s, %d of %d classes", fx.global && fx.manager_vtable ? "found" : "missing",
         (int)std::count_if(std::begin(fx.vtables), std::end(fx.vtables), [](uintptr_t v) { return v != 0; }), FX_CLASS_COUNT);
    return fx.global && fx.manager_vtable;
}

inline void tint_fx_keys(std::vector<uint8_t>& keys, const float color[3]) {
    for (size_t k = 0; k + FX_KEY_SIZE <= keys.size(); k += FX_KEY_SIZE)
        for (int at : {FX_KEY_MIN, FX_KEY_MAX}) tint((float*)(keys.data() + k + at), color, 1.0f);
}

inline void apply_spit_colors(void (*log)(const char*, ...)) {
    bool wanted = false;
    for (auto& b : BTZ_COLORS) wanted |= !b.fx.empty() && chosen(config::cfg.btz_colors, b.key);
    if ((!wanted && fx.keys.empty()) || !fx_find_manager(log)) return;
    uintptr_t manager = rdv<uintptr_t>(fx.global);
    if (!manager || rdv<uintptr_t>(manager) != fx.manager_vtable) return;
    uint32_t counts[FX_CLASS_COUNT];
    for (int i = 0; i < FX_CLASS_COUNT; i++) counts[i] = rdv<uint32_t>(manager + FX_CLASSES[i].map + FX_MAP_COUNT);
    if (manager != fx.manager || memcmp(counts, fx.counts, sizeof counts)) {
        fx.tracks.clear(), fx.manager = 0;
        if (GetTickCount() - fx.built_at < FX_REBUILD_MS) return;
        fx.manager = manager, fx.built_at = GetTickCount();
        memcpy(fx.counts, counts, sizeof counts);
        fx_rebuild();
        log("fx: %zu spit color tracks", fx.tracks.size());
    }
    for (auto& t : fx.tracks) {
        if (rdv<uintptr_t>(t.def) != t.vtable) continue;
        uintptr_t keys = rdv<uintptr_t>(t.def + t.at);
        uint32_t n = rdv<uint32_t>(t.def + t.at + FX_TRACK_COUNT);
        if (!keys || !n || n > FX_MAX_KEYS) continue;
        std::vector<uint8_t> now(n * FX_KEY_SIZE);
        if (!rd(keys, now.data(), now.size())) continue;
        auto& k = fx.keys[keys];
        if (k.original.size() != now.size() || (now != k.original && now != k.written)) k.original = now, k.written.clear();
        std::vector<uint8_t> want = k.original;
        if (const config::HudColor* c = chosen(config::cfg.btz_colors, BTZ_COLORS[t.color].key)) tint_fx_keys(want, c->color);
        if (now != want) game::wr_bytes(keys, want.data(), want.size());
        k.written = want;
    }
}

enum UiKind { UI_NONE, UI_VIEW, UI_TEXT };

struct Ui {
    int(__fastcall* children_count)(uintptr_t element) = nullptr;
    uintptr_t(__fastcall* child)(uintptr_t element, int index) = nullptr;
    float*(__fastcall* get_color)(uintptr_t view, float* out) = nullptr;
    void(__fastcall* set_color)(uintptr_t view, const float* rgb) = nullptr;
    float*(__fastcall* get_text_color)(uintptr_t text, float* out) = nullptr;
    void(__fastcall* set_text_color)(uintptr_t text, const float* rgba) = nullptr;
    std::string (*name_of)(uintptr_t element) = nullptr;
    int (*kind_of)(uintptr_t element, uintptr_t* at) = nullptr;
    uintptr_t (*vtable_of)(uintptr_t element) = nullptr;
    float (*text_alpha)(uintptr_t text) = nullptr;
    float(__fastcall* get_opacity)(uintptr_t element) = nullptr;
    void(__fastcall* set_opacity)(uintptr_t element, float opacity) = nullptr;
    bool(__fastcall* shown)(uintptr_t element) = nullptr;
    bool(__fastcall* visible)(uintptr_t element) = nullptr;
    void(__fastcall* set_visible)(uintptr_t element, bool visible) = nullptr;
};

inline Ui ui;

struct HudPart { const char* key; const char* label; const char* cluster; std::vector<const char*> groups; };

inline const HudPart HUD_PARTS[] = {
    {"health", "Health bar", "HEALTH AND STAMINA", {"HudHealthIndicator"}},
    {"level", "Legend level bar", "HEALTH AND STAMINA", {"HudLegendXp"}},
    {"boosters", "Boosters", "HEALTH AND STAMINA", {"HudBoosters"}},
    {"medkits", "Medkits", "HEALTH AND STAMINA", {"HudMedkit", "G_Medkits"}},
    {"stamina", "Stamina", "HEALTH AND STAMINA", {"HudStamina"}},
    {"crosshair", "Crosshair", "AIM AND WEAPONS", {"HudCrosshair"}},
    {"rope", "Grappling hook reticle", "AIM AND WEAPONS", {"HudRopeReticle"}},
    {"throw", "Throw targets", "AIM AND WEAPONS", {"HudThrowTargetIndicator"}},
    {"weapon", "Weapon", "AIM AND WEAPONS", {"HudPrimaryWeaponIndicator"}},
    {"equipment", "Throwable or tool", "AIM AND WEAPONS", {"HudSecondaryWeaponIndicator"}},
    {"grenade", "Grenade warning", "AIM AND WEAPONS", {"HudGrenadeIndicator"}},
    {"reload", "Reload hint", "AIM AND WEAPONS", {"HudReloadNotify"}},
    {"selection", "Weapon wheel", "AIM AND WEAPONS", {"HudWeaponSelection", "HudEquipmentSelection", "HudArrowsSelection", "HudBoltSelection"}},
    {"xp", "XP bars", "PROGRESS", {"HudXpBars"}},
    {"driver_xp", "Driver XP", "PROGRESS", {"HudDriverXp"}},
    {"xp_popups", "XP popups", "PROGRESS", {"HudFloatingConsole"}},
    {"night_reward", "Night bonus", "PROGRESS", {"HudNightReward"}},
    {"pickups", "Item pickups", "PROGRESS", {"HudItemPickup"}},
    {"radar", "Radar", "MAP AND OBJECTIVES", {"HudRadar"}},
    {"objectives", "Quest and objective list", "MAP AND OBJECTIVES", {"StackObjectives"}},
    {"marker", "Objective markers", "MAP AND OBJECTIVES", {"Hud3dObjective", "HudChallengeObjectiveIndicator"}},
    {"coop", "Co-op players", "MAP AND OBJECTIVES", {"HudCoopMarker", "HudPlayersList", "HudPlayerInfo"}},
    {"killfeed", "Killfeed", "MESSAGES", {"HudMpMessages"}},
    {"big_messages", "Big messages", "MESSAGES", {"HudBigMessages"}},
    {"prompts", "Button prompts", "MESSAGES", {"HudTrigger"}},
    {"tutorial", "Tutorial hints", "MESSAGES", {"HudTutorialDI", "HudInfoPanel"}},
    {"subtitles", "Subtitles", "MESSAGES", {"HudDialogue"}},
    {"enemy_hp", "Enemy health", "ENEMIES", {"HudEnemyHp"}},
    {"boss_hp", "Boss health", "ENEMIES", {"HudBossHpBar"}},
    {"aggro", "Danger and chase", "ENEMIES", {"HudAggroIndicator", "HudPursuitIndicator"}},
    {"hunter_info", "Night Hunter info", "BE THE ZOMBIE", {"HudHunterInfo"}},
    {"players", "Player markers", "BE THE ZOMBIE", {"HudPlayersIndicator"}},
    {"nests", "Nest counter", "BE THE ZOMBIE", {"HudZombieHiveCounter"}},
    {"invasion", "Invasion messages", "BE THE ZOMBIE", {"HudZombieInvasionMessaging"}},
    {"hit_direction", "Hit direction", "BE THE ZOMBIE", {"HudPvPDamageIndicator"}},
};
const int HUD_PART_COUNT = (int)(sizeof HUD_PARTS / sizeof HUD_PARTS[0]);
const int LEVEL_NUMBER = HUD_PART_COUNT;
const int HUD_MAX_DEPTH = 32, HUD_MAX_ELEMENTS = 20000;

struct HudNode {
    uintptr_t element, vtable, at, engine, engine_vtable;
    int kind, part;
    float original[3], written[3];
    bool wrote, dead, track;
};

struct HudRoot {
    uintptr_t element, vtable;
    int part;
    uintptr_t engine = 0;
    float forced = NAN;
};

const int UI_ENGINE_OBJECT = 0x18, ENGINE_NAME = 0x8, NAME_LIMIT = 64, TEXT_COLOR = 0x384, TEXT_FLAGS = 0x403;
const uint8_t TEXT_COLOR_CODES = 0x20;
inline const char COLOR_OPEN[] = "%COLOR(", COLOR_RESET[] = "%COLOR(reset)";
const DWORD HUD_REWALK_MS = 2000;
inline std::vector<HudNode> hud_nodes;
inline std::vector<HudRoot> hud_roots;
inline std::unordered_map<uintptr_t, size_t> hud_known, hud_engines;
inline std::unordered_map<uintptr_t, size_t> hud_known_roots;
inline uintptr_t hud_root = 0;
inline std::mutex hud_mx;
inline thread_local bool trainer_writing = false;

inline int part_named(const std::string& name) {
    for (int p = 0; p < HUD_PART_COUNT; p++)
        for (const char* g : HUD_PARTS[p].groups)
            if (name == g) return p;
    return -1;
}

inline bool is_part(int part, const char* key) { return part >= 0 && part < HUD_PART_COUNT && !strcmp(HUD_PARTS[part].key, key); }
inline bool level_number(const std::string& name, int part) { return name == "T_LegendLevel" || name == "T_Emblem" || (name == "T_Level" && is_part(part, "level")); }

inline bool node_alive(const HudNode& n) { return !n.dead && ui.vtable_of(n.element) == n.vtable && (!n.engine || rdv<uintptr_t>(n.engine) == n.engine_vtable); }

inline bool in_image_memory(uintptr_t p) {
    MEMORY_BASIC_INFORMATION m;
    return p && VirtualQuery((const void*)p, &m, sizeof m) && m.Type == MEM_IMAGE;
}

inline std::unordered_map<uintptr_t, bool> engine_ui_vtables;

inline bool engine_ui_vtable(uintptr_t vtable) {
    auto it = engine_ui_vtables.find(vtable);
    if (it != engine_ui_vtables.end()) return it->second;
    MEMORY_BASIC_INFORMATION m;
    bool ui = in_image_memory(vtable) && VirtualQuery((const void*)vtable, &m, sizeof m) &&
              game::base_offset((uintptr_t)m.AllocationBase, vtable, "CUIElement") >= 0;
    return engine_ui_vtables[vtable] = ui;
}

inline bool ui_alive(uintptr_t element) {
    uintptr_t engine = element ? rdv<uintptr_t>(element + UI_ENGINE_OBJECT) : 0;
    return element && in_image_memory(ui.vtable_of(element)) && (!engine || engine_ui_vtable(rdv<uintptr_t>(engine)));
}

inline bool track_element(int part, const std::string& id) { return part >= 0 && part == part_named("HudZombieHiveCounter") && id == "I_Hive"; }

inline void add_root(uintptr_t element, int part) {
    auto r = hud_known_roots.find(element);
    if (r != hud_known_roots.end() && hud_roots[r->second].vtable == ui.vtable_of(element) && hud_roots[r->second].part == part) return;
    hud_known_roots[element] = hud_roots.size();
    hud_roots.push_back({element, ui.vtable_of(element), part});
}

inline void find_level_numbers(uintptr_t element, int depth) {
    if (depth > HUD_MAX_DEPTH || !ui_alive(element)) return;
    for (int i = 0, n = ui.children_count(element); i < n; i++) {
        uintptr_t c = ui.child(element, i);
        if (!ui_alive(c)) continue;
        if (level_number(ui.name_of(c), -1)) add_root(c, LEVEL_NUMBER);
        else find_level_numbers(c, depth + 1);
    }
}

inline void walk_hud(uintptr_t element, int part, int depth) {
    if (depth > HUD_MAX_DEPTH || !ui.children_count || !ui_alive(element)) return;
    int n = ui.children_count(element);
    for (int i = 0; i < n && (int)hud_nodes.size() < HUD_MAX_ELEMENTS; i++) {
        uintptr_t c = ui.child(element, i);
        if (!ui_alive(c)) continue;
        std::string name = ui.name_of(c);
        int named = part_named(name), p = named >= 0 ? named : part;
        if (named >= 0) add_root(c, named);
        else if (level_number(name, part)) add_root(c, LEVEL_NUMBER);
        auto known = hud_known.find(c);
        if (known == hud_known.end() || !node_alive(hud_nodes[known->second])) {
            uintptr_t at = 0;
            int kind = ui.kind_of(c, &at);
            if (kind != UI_NONE) {
                uintptr_t engine = rdv<uintptr_t>(at + UI_ENGINE_OBJECT);
                HudNode node{c, ui.vtable_of(c), at, engine, engine ? rdv<uintptr_t>(engine) : 0, kind, p, {}, {}, false, false, track_element(p, ui.name_of(c))};
                (kind == UI_TEXT ? ui.get_text_color : ui.get_color)(at, node.original);
                if (kind == UI_TEXT && engine) {
                    uint8_t flags = rdv<uint8_t>(engine + TEXT_FLAGS);
                    if (!(flags & TEXT_COLOR_CODES)) game::wr<uint8_t>(engine + TEXT_FLAGS, flags | TEXT_COLOR_CODES);
                }
                if (known != hud_known.end()) hud_nodes[known->second].dead = true;
                hud_known[c] = hud_nodes.size();
                if (engine) hud_engines[engine] = hud_nodes.size();
                hud_nodes.push_back(node);
            }
        }
        walk_hud(c, p, depth + 1);
    }
}

inline void write_color(const HudNode& n, const float rgb[3]) {
    trainer_writing = true;
    if (n.kind != UI_TEXT) ui.set_color(n.at, rgb);
    else {
        float rgba[4] = {rgb[0], rgb[1], rgb[2], ui.text_alpha(n.at)};
        ui.set_text_color(n.at, rgba);
    }
    trainer_writing = false;
}

using OpacityFn = void(__fastcall*)(uintptr_t engine, float opacity);
inline OpacityFn opacity_original = nullptr;
inline std::mutex hidden_mx;
struct Forced { float game, shown; };
inline std::unordered_map<uintptr_t, Forced> forced_engines;

inline void __fastcall opacity_hook(uintptr_t engine, float opacity) {
    {
        std::lock_guard<std::mutex> l(hidden_mx);
        auto it = forced_engines.find(engine);
        if (it != forced_engines.end()) it->second.game = opacity, opacity = it->second.shown;
    }
    opacity_original(engine, opacity);
}

inline const uint8_t OPACITY_EXPORT[] = {0x48, 0x8B, 0x49, 0x18, 0x48, 0x85, 0xC9, 0x0F, 0x85};
inline const uint8_t OPACITY_PROLOGUE[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x8B, 0x81, 0x58, 0x01, 0x00, 0x00};

inline bool install_opacity_hook(HMODULE engine) {
    if (opacity_original) return true;
    auto fn = engine ? (const uint8_t*)GetProcAddress(engine, "?SetOpacity@IUIElement@@UEAAXM@Z") : nullptr;
    if (!fn || memcmp(fn, OPACITY_EXPORT, sizeof OPACITY_EXPORT)) return false;
    uintptr_t internal = (uintptr_t)fn + sizeof OPACITY_EXPORT + 4 + *(const int32_t*)(fn + sizeof OPACITY_EXPORT);
    if (uintptr_t t = game::detour(internal, OPACITY_PROLOGUE, sizeof OPACITY_PROLOGUE, (void*)opacity_hook)) opacity_original = (OpacityFn)t;
    return opacity_original != nullptr;
}

inline void release_opacity(HudRoot& r) {
    float game_opacity = 1.0f;
    {
        std::lock_guard<std::mutex> l(hidden_mx);
        auto it = forced_engines.find(r.engine);
        if (it != forced_engines.end()) game_opacity = it->second.game, forced_engines.erase(it);
    }
    r.forced = NAN;
    if (ui.set_opacity && ui.vtable_of(r.element) == r.vtable && rdv<uintptr_t>(r.element + UI_ENGINE_OBJECT) == r.engine && ui_alive(r.element)) ui.set_opacity(r.element, game_opacity);
}

inline void forget_hud() {
    std::lock_guard<std::mutex> l(hud_mx);
    for (auto& n : hud_nodes)
        if (n.wrote && node_alive(n)) write_color(n, n.original);
    for (auto& r : hud_roots)
        if (!std::isnan(r.forced)) release_opacity(r);
    hud_nodes.clear(), hud_roots.clear(), hud_known.clear(), hud_engines.clear(), hud_known_roots.clear(), hud_root = 0;
}

inline void find_hud(uintptr_t root) {
    forget_hud();
    if (!root) return;
    std::lock_guard<std::mutex> l(hud_mx);
    hud_root = root;
    walk_hud(root, -1, 0);
}

inline bool hud_found() { return !hud_nodes.empty(); }
inline size_t hud_elements() { return hud_nodes.size(); }

inline const config::HudColor* part_color(int part) {
    if (part < 0) return nullptr;
    auto it = config::cfg.hud_parts.find(HUD_PARTS[part].key);
    return it != config::cfg.hud_parts.end() && it->second.on ? &it->second : nullptr;
}

inline bool part_hidden(int part) {
    if (part == LEVEL_NUMBER) return config::cfg.hide_level_number;
    auto it = config::cfg.hud_parts.find(HUD_PARTS[part].key);
    return it != config::cfg.hud_parts.end() && it->second.hidden;
}

inline bool part_kept(int part) {
    static const char* const FADING[] = {"health", "level", "weapon", "equipment", "radar", "xp"};
    return config::cfg.hud_keep && std::any_of(std::begin(FADING), std::end(FADING), [&](const char* key) { return is_part(part, key); });
}

inline void force_opacity() {
    if (!opacity_original || !ui.get_opacity || !ui.set_opacity) return;
    for (auto& r : hud_roots) {
        bool alive = ui.vtable_of(r.element) == r.vtable && ui_alive(r.element);
        uintptr_t engine = alive ? rdv<uintptr_t>(r.element + UI_ENGINE_OBJECT) : 0;
        float want = !engine ? NAN : part_hidden(r.part) ? 0.0f : part_kept(r.part) ? 1.0f : NAN;
        if (engine == r.engine && (want == r.forced || (std::isnan(want) && std::isnan(r.forced)))) continue;
        if (!std::isnan(r.forced)) release_opacity(r);
        r.engine = engine;
        if (std::isnan(want)) continue;
        {
            std::lock_guard<std::mutex> l(hidden_mx);
            forced_engines[engine] = {ui.get_opacity(r.element), want};
        }
        r.forced = want;
        opacity_original(engine, want);
    }
}

using ShowPartFn = void(__fastcall*)(uintptr_t element, bool show, bool at_once);
inline ShowPartFn show_part_original = nullptr;
inline uintptr_t vt_stamina = 0;
const char* const SHOW_PART_CODE = "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 0F B6 41 30 41 0F B6 F8 24 01 0F B6 F2";
inline const uint8_t SHOW_PART_PROLOGUE[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20};

inline void __fastcall show_part_hook(uintptr_t element, bool show, bool at_once) {
    show_part_original(element, show || (config::cfg.hud_keep && *(uintptr_t*)element == vt_stamina), at_once);
}

inline bool install_keep_hook(uintptr_t gamedll) {
    if (show_part_original) return true;
    vt_stamina = game::find_vtable(gamedll, "HudStamina");
    auto hits = game::find_code(gamedll, SHOW_PART_CODE, 2);
    if (vt_stamina && hits.size() == 1)
        if (uintptr_t t = game::detour(hits[0], SHOW_PART_PROLOGUE, sizeof SHOW_PART_PROLOGUE, (void*)show_part_hook)) show_part_original = (ShowPartFn)t;
    return show_part_original != nullptr;
}

inline void wanted_color(const HudNode& n, const float from[3], float out[3]) {
    memcpy(out, from, 3 * sizeof(float));
    const config::HudColor* own = part_color(n.part);
    const auto& tint = config::cfg.hud_tint;
    if (!own && !tint.on) return;
    if (n.track) visuals::tint_track(out, own ? own->color : tint.color);
    else visuals::tint(out, own ? own->color : tint.color, 1.0f);
}

inline bool adopt_game_color(uintptr_t engine, float rgb[3]) {
    if (trainer_writing || !engine) return false;
    std::lock_guard<std::mutex> l(hud_mx);
    auto it = hud_engines.find(engine);
    if (it == hud_engines.end()) return false;
    HudNode& n = hud_nodes[it->second];
    if (n.engine != engine || !node_alive(n)) return false;
    memcpy(n.original, rgb, sizeof n.original);
    wanted_color(n, n.original, n.written);
    n.wrote = memcmp(n.written, n.original, sizeof n.written) != 0;
    memcpy(rgb, n.written, sizeof n.written);
    return n.wrote;
}

using ViewColorFn = void(__fastcall*)(uintptr_t engine, float r, float g, float b);
using ViewColor4Fn = void(__fastcall*)(uintptr_t view, const float* rgba);
using TextColorFn = void(__fastcall*)(uintptr_t engine, const float* rgba);
using TextColor3Fn = void(__fastcall*)(uintptr_t text, const float* rgb);
using TextColorPartsFn = void(__fastcall*)(uintptr_t text, float r, float g, float b, float a);
inline ViewColorFn view_color_original = nullptr;
inline ViewColor4Fn view_color4_original = nullptr;
inline TextColorFn text_color_original = nullptr;
inline TextColor3Fn text_color3_original = nullptr;
inline TextColorPartsFn text_color_parts_original = nullptr;

inline void __fastcall view_color_hook(uintptr_t engine, float r, float g, float b) {
    float c[3] = {r, g, b};
    adopt_game_color(engine, c);
    view_color_original(engine, c[0], c[1], c[2]);
}

inline void __fastcall view_color4_hook(uintptr_t view, const float* rgba) {
    float c[4] = {rgba[0], rgba[1], rgba[2], rgba[3]};
    view_color4_original(view, adopt_game_color(*(uintptr_t*)(view + UI_ENGINE_OBJECT), c) ? c : rgba);
}

inline void __fastcall text_color_hook(uintptr_t engine, const float* rgba) {
    float c[4] = {rgba[0], rgba[1], rgba[2], rgba[3]};
    if (!trainer_writing && !memcmp((const void*)(engine + TEXT_COLOR), c, sizeof c) && adopt_game_color(engine, c)) {
        memcpy((void*)(engine + TEXT_COLOR), c, 3 * sizeof(float));
        return text_color_original(engine, c);
    }
    text_color_original(engine, rgba);
}

inline void __fastcall text_color3_hook(uintptr_t text, const float* rgb) {
    float c[3] = {rgb[0], rgb[1], rgb[2]};
    text_color3_original(text, adopt_game_color(*(uintptr_t*)(text + UI_ENGINE_OBJECT), c) ? c : rgb);
}

inline void __fastcall text_color_parts_hook(uintptr_t text, float r, float g, float b, float a) {
    float c[3] = {r, g, b};
    adopt_game_color(*(uintptr_t*)(text + UI_ENGINE_OBJECT), c);
    text_color_parts_original(text, c[0], c[1], c[2], a);
}

inline const uint8_t VIEW_COLOR_PROLOGUE[] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x50, 0x0F, 0x29, 0x74, 0x24, 0x40, 0x48, 0x8D, 0x99, 0x50, 0x02, 0x00, 0x00};
inline const uint8_t TEXT_COLOR_PROLOGUE[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x99, 0x78, 0x03, 0x00, 0x00};
const size_t EXPORT_SPAN = 0x40;

inline int install_color_hooks(HMODULE engine, HMODULE gamedll) {
    if (!engine || view_color_original) return 0;
    const char ENGINE_DLL[] = "engine_x64_rwdi.dll";
    const char VIEW3[] = "?SetColor@IUIElementView@@QEAAXAEBVvec3@@@Z", VIEW4[] = "?SetColor@IUIElementView@@QEAAXAEBVvec4@@@Z";
    const char TEXT4[] = "?SetTextColor@IUIText@@QEAAXAEBVvec4@@@Z", TEXT3[] = "?SetTextColor@IUIText@@QEAAXAEBVvec3@@@Z", TEXT_PARTS[] = "?SetTextColor@IUIText@@QEAAXMMMM@Z";
    int installed = 0;
    uintptr_t view_internal = game::tail_jump((uintptr_t)GetProcAddress(engine, VIEW3), EXPORT_SPAN);
    uintptr_t text_internal = game::tail_jump((uintptr_t)GetProcAddress(engine, TEXT4), EXPORT_SPAN);
    if (uintptr_t t = game::detour(view_internal, VIEW_COLOR_PROLOGUE, sizeof VIEW_COLOR_PROLOGUE, (void*)view_color_hook)) view_color_original = (ViewColorFn)t, installed++;
    if (uintptr_t t = game::detour(text_internal, TEXT_COLOR_PROLOGUE, sizeof TEXT_COLOR_PROLOGUE, (void*)text_color_hook)) text_color_original = (TextColorFn)t, installed++;
    if (auto f = game::hook_import(gamedll, ENGINE_DLL, VIEW4, (void*)view_color4_hook)) view_color4_original = (ViewColor4Fn)f, installed++;
    if (auto f = game::hook_import(gamedll, ENGINE_DLL, TEXT3, (void*)text_color3_hook)) text_color3_original = (TextColor3Fn)f, installed++;
    if (auto f = game::hook_import(gamedll, ENGINE_DLL, TEXT_PARTS, (void*)text_color_parts_hook)) text_color_parts_original = (TextColorPartsFn)f, installed++;
    return installed;
}

using SetFovFn = void(__fastcall*)(uintptr_t camera, float fov);
using GetFovFn = float(__fastcall*)(uintptr_t camera);
struct CameraFov { float game, written; };
inline SetFovFn set_fov_original = nullptr;
inline GetFovFn get_fov_original = nullptr;
inline std::mutex fov_mx;
inline std::unordered_map<uintptr_t, CameraFov> camera_fovs;
inline std::atomic<float> game_fov{NAN}, shown_fov{NAN};
const float FOV_LIMIT = 170.0f;

inline void __fastcall set_fov_hook(uintptr_t camera, float fov) {
    float factor = config::cfg.fov;
    float written = factor == 1.0f ? fov : std::clamp(fov * factor, 1.0f, FOV_LIMIT);
    {
        std::lock_guard<std::mutex> l(fov_mx);
        if (factor == 1.0f) camera_fovs.erase(camera);
        else camera_fovs[camera] = {fov, written};
    }
    game_fov = fov, shown_fov = written;
    set_fov_original(camera, written);
}

inline float __fastcall get_fov_hook(uintptr_t camera) {
    float now = get_fov_original(camera);
    std::lock_guard<std::mutex> l(fov_mx);
    auto it = camera_fovs.find(camera);
    return it != camera_fovs.end() && it->second.written == now ? it->second.game : now;
}

inline const std::pair<int, int> EXTRA_RESOLUTIONS[] = {
    {640, 480}, {800, 600}, {1024, 768}, {1280, 960}, {1600, 1200}, {2048, 1536}, {1280, 1024},
    {1280, 800}, {1440, 900}, {1680, 1050}, {1920, 1200}, {2560, 1600}, {3840, 2400},
    {1280, 720}, {1366, 768}, {1600, 900}, {1920, 1080}, {2560, 1440}, {3200, 1800}, {3840, 2160}, {5120, 2880}, {7680, 4320},
    {2560, 1080}, {3440, 1440}, {3840, 1600}, {5120, 2160}, {3840, 1080}, {5120, 1440},
};

inline double refresh_hz(const DXGI_RATIONAL& r) { return r.Denominator ? (double)r.Numerator / r.Denominator : r.Numerator; }

inline std::vector<DXGI_MODE_DESC> merged_modes(const std::vector<DXGI_MODE_DESC>& native) {
    if (native.empty()) return native;
    const DXGI_MODE_DESC* base = &native[0];
    for (auto& m : native)
        if ((uint64_t)m.Width * m.Height > (uint64_t)base->Width * base->Height) base = &m;
    std::vector<DXGI_RATIONAL> rates;
    for (auto& m : native)
        if (m.Width == base->Width && m.Height == base->Height && m.Format == base->Format &&
            std::none_of(rates.begin(), rates.end(), [&](const DXGI_RATIONAL& r) { return refresh_hz(r) == refresh_hz(m.RefreshRate); }))
            rates.push_back(m.RefreshRate);
    std::vector<DXGI_MODE_DESC> out = native;
    for (auto [w, h] : EXTRA_RESOLUTIONS) {
        if (std::any_of(native.begin(), native.end(), [&](const DXGI_MODE_DESC& m) { return m.Width == (UINT)w && m.Height == (UINT)h; })) continue;
        for (auto& r : rates) {
            DXGI_MODE_DESC m = *base;
            m.Width = w, m.Height = h, m.RefreshRate = r;
            out.push_back(m);
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const DXGI_MODE_DESC& a, const DXGI_MODE_DESC& b) {
        if (a.Width != b.Width) return a.Width < b.Width;
        if (a.Height != b.Height) return a.Height < b.Height;
        return refresh_hz(a.RefreshRate) < refresh_hz(b.RefreshRate);
    });
    return out;
}

inline HRESULT copy_modes(const std::vector<DXGI_MODE_DESC>& merged, UINT* count, DXGI_MODE_DESC* out) {
    if (!out) {
        *count = (UINT)merged.size();
        return S_OK;
    }
    UINT n = std::min(*count, (UINT)merged.size());
    std::copy(merged.begin(), merged.begin() + n, out);
    *count = n;
    return n < merged.size() ? DXGI_ERROR_MORE_DATA : S_OK;
}

using DisplayModesFn = HRESULT(STDMETHODCALLTYPE*)(IDXGIOutput*, DXGI_FORMAT, UINT, UINT*, DXGI_MODE_DESC*);
const int DISPLAY_MODES_SLOT = 8, RESOLUTION_LOG_LIMIT = 20;
inline DisplayModesFn display_modes_original = nullptr;
inline uintptr_t display_modes_slot = 0;
inline void resolution_log_off(const char*, ...) {}
inline void (*resolution_log)(const char*, ...) = resolution_log_off;

inline HRESULT STDMETHODCALLTYPE display_modes_hook(IDXGIOutput* self, DXGI_FORMAT format, UINT flags, UINT* count, DXGI_MODE_DESC* out) {
    if (!count) return display_modes_original(self, format, flags, count, out);
    UINT native_count = 0;
    HRESULT hr = display_modes_original(self, format, flags, &native_count, nullptr);
    if (FAILED(hr)) return hr;
    std::vector<DXGI_MODE_DESC> native(native_count);
    if (native_count && FAILED(hr = display_modes_original(self, format, flags, &native_count, native.data()))) return hr;
    native.resize(native_count);
    auto merged = merged_modes(native);
    static std::set<std::pair<size_t, size_t>> logged;
    if (logged.size() < RESOLUTION_LOG_LIMIT && logged.insert({native.size(), merged.size()}).second)
        resolution_log("resolutions: %zu modes from the monitor, %zu added", native.size(), merged.size() - native.size());
    return copy_modes(merged, count, out);
}

inline bool install_resolution_unlock() {
    if (display_modes_original) return true;
    HMODULE dxgi = LoadLibraryA("dxgi.dll");
    auto create = dxgi ? (HRESULT(WINAPI*)(REFIID, void**))GetProcAddress(dxgi, "CreateDXGIFactory1") : nullptr;
    IDXGIFactory1* factory = nullptr;
    IDXGIAdapter1* adapter = nullptr;
    IDXGIOutput* output = nullptr;
    const char* failed = !create ? "CreateDXGIFactory1 missing"
                         : FAILED(create(__uuidof(IDXGIFactory1), (void**)&factory)) ? "no factory"
                         : FAILED(factory->EnumAdapters1(0, &adapter))               ? "no adapter"
                         : FAILED(adapter->EnumOutputs(0, &output))                  ? "no output"
                                                                                     : nullptr;
    if (!failed) {
        uintptr_t slot = *(uintptr_t*)output + DISPLAY_MODES_SLOT * sizeof(void*);
        if (void* previous = game::swap_pointer(slot, (void*)display_modes_hook)) display_modes_original = (DisplayModesFn)previous, display_modes_slot = slot;
        else failed = "vtable not writable";
    }
    if (output) output->Release();
    if (adapter) adapter->Release();
    if (factory) factory->Release();
    resolution_log(failed ? "resolutions: hook failed, %s" : "resolutions: hook ok%s", failed ? failed : "");
    return !failed;
}

inline void remove_resolution_unlock() {
    if (!display_modes_original) return;
    game::swap_pointer(display_modes_slot, (void*)display_modes_original);
    display_modes_original = nullptr, display_modes_slot = 0;
    resolution_log("resolutions: hook removed");
}

#if FATRAINER_DEV
using LightColorFn = void(__fastcall*)(uintptr_t light, const float* rgb);
const int LIGHT_LOG_LIMIT = 300;
inline LightColorFn light_color_original = nullptr;
inline uintptr_t light_log_base = 0;
inline void light_log_off(const char*, ...) {}
inline void (*light_log)(const char*, ...) = light_log_off;

inline void __fastcall light_color_logger(uintptr_t light, const float* rgb) {
    static std::mutex mx;
    static std::set<std::pair<uintptr_t, uintptr_t>> seen;
    uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    {
        std::lock_guard<std::mutex> l(mx);
        if (seen.size() < LIGHT_LOG_LIMIT && seen.insert({light, caller}).second)
            light_log("light: %llx color %.1f %.1f %.1f caller gamedll+%llx", (unsigned long long)light, rgb[0], rgb[1], rgb[2], (unsigned long long)(caller - light_log_base));
    }
    light_color_original(light, rgb);
}

inline bool install_light_logger(HMODULE gamedll) {
    light_log_base = (uintptr_t)gamedll;
    auto original = game::hook_import(gamedll, "engine_x64_rwdi.dll", "?SetColor@ILightObject@@QEAAXAEBVvec3@@@Z", (void*)light_color_logger);
    if (original) light_color_original = (LightColorFn)original;
    return original != nullptr;
}
#endif

inline bool install_fov_hooks(HMODULE gamedll) {
    if (set_fov_original) return true;
    const char ENGINE_DLL[] = "engine_x64_rwdi.dll";
    auto get = game::hook_import(gamedll, ENGINE_DLL, "?GetFOV@IBaseCamera@@QEAAMXZ", (void*)get_fov_hook);
    if (get) get_fov_original = (GetFovFn)get;
    auto set = get ? game::hook_import(gamedll, ENGINE_DLL, "?SetFOV@IBaseCamera@@QEAAXM@Z", (void*)set_fov_hook) : nullptr;
    if (set) set_fov_original = (SetFovFn)set;
    return set != nullptr;
}

inline void apply_hud() {
    for (auto& n : hud_nodes) {
        if (n.dead) continue;
        if (!node_alive(n)) {
            n.dead = true;
            continue;
        }
        float now[3];
        (n.kind == UI_TEXT ? ui.get_text_color : ui.get_color)(n.at, now);
        if (memcmp(now, n.wrote ? n.written : n.original, sizeof now)) memcpy(n.original, now, sizeof now), n.wrote = false;
        float want[3];
        wanted_color(n, n.original, want);
        if (!memcmp(want, now, sizeof want)) continue;
        write_color(n, want);
        memcpy(n.written, want, sizeof want);
        n.wrote = memcmp(want, n.original, sizeof want) != 0;
    }
    force_opacity();
}

inline int hud_element_offset = -1;
inline uintptr_t hud_root_vtable = 0;
inline std::map<uintptr_t, std::pair<int, int>> kind_cache;

inline uintptr_t module_of(uintptr_t p) {
    MEMORY_BASIC_INFORMATION m{};
    return VirtualQuery((const void*)p, &m, sizeof m) ? (uintptr_t)m.AllocationBase : 0;
}

inline std::string engine_name_of(uintptr_t element) {
    uintptr_t text = rdv<uintptr_t>(rdv<uintptr_t>(rdv<uintptr_t>(element + UI_ENGINE_OBJECT) + ENGINE_NAME));
    char b[NAME_LIMIT + 1] = {};
    for (int i = 0; i < NAME_LIMIT && game::rd(text + i, b + i, 1) && b[i]; i++) {}
    return b;
}

inline int engine_kind_of(uintptr_t element, uintptr_t* at) {
    uintptr_t vt = rdv<uintptr_t>(element);
    auto it = kind_cache.find(vt);
    if (it == kind_cache.end()) {
        uintptr_t base = module_of(vt);
        int text = base ? game::base_offset(base, vt, "IUIText") : -1;
        int view = base && text < 0 ? game::base_offset(base, vt, "IUIElementView") : -1;
        it = kind_cache.emplace(vt, text >= 0 ? std::pair{(int)UI_TEXT, text} : view >= 0 ? std::pair{(int)UI_VIEW, view} : std::pair{(int)UI_NONE, 0}).first;
    }
    *at = element + it->second.second;
    return it->second.first;
}

inline uintptr_t engine_vtable_of(uintptr_t element) { return rdv<uintptr_t>(element); }

const int TEXT_ALPHA = 0x390;
inline float engine_text_alpha(uintptr_t text) { return rdv<float>(rdv<uintptr_t>(text + UI_ENGINE_OBJECT) + TEXT_ALPHA, 1.0f); }

struct TtlText { char* text; uint32_t size, capacity; };
inline void texts_log_off(const char*, ...) {}
inline void (*texts_log)(const char*, ...) = texts_log_off;
inline void(__fastcall* set_raw_text)(uintptr_t wrapper, const TtlText* text) = nullptr;
inline std::vector<uintptr_t> engine_text_vtables;
const int TEXT_RAW = 0x3d8;

struct ObjectList { uintptr_t* data; uint32_t size, capacity; };
inline bool(__fastcall* list_objects)(ObjectList* out, const void* cls) = nullptr;
inline const void*(__fastcall* screen_class)() = nullptr;

const uint8_t LIST_OBJECTS_CODE[] = {0x40, 0x53, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x20, 0xC7, 0x41, 0x08, 0, 0, 0, 0, 0x4C, 0x8B, 0xFA, 0x48, 0x8B, 0x1D};
const int OBJECT_SET_LOCK = 0x28, MAX_OBJECT_SETS = 256;
inline uintptr_t* object_sets = nullptr;

inline uintptr_t* object_sets_of(uintptr_t list_fn) {
    uintptr_t at = list_fn + sizeof LIST_OBJECTS_CODE;
    return list_fn && !memcmp((const void*)list_fn, LIST_OBJECTS_CODE, sizeof LIST_OBJECTS_CODE) ? (uintptr_t*)(at + 4 + *(const int32_t*)at) : nullptr;
}

struct ObjectSetLocks {
    std::vector<CRITICAL_SECTION*> held;
    bool all = true;
    ObjectSetLocks() {
        for (uintptr_t node = object_sets ? *object_sets : 0; node && all; node = *(uintptr_t*)node) {
            auto* lock = (CRITICAL_SECTION*)(*(uintptr_t*)(node - 8) + OBJECT_SET_LOCK);
            all = held.size() < MAX_OBJECT_SETS && TryEnterCriticalSection(lock);
            if (all) held.push_back(lock);
        }
    }
    ~ObjectSetLocks() { for (auto* lock : held) LeaveCriticalSection(lock); }
};

inline bool live_screens(std::vector<uintptr_t>& out) {
    static ObjectList found{};
    out.clear();
    if (!list_objects || !screen_class) return true;
    const void* cls = screen_class();
    ObjectSetLocks locks;
    if (!locks.all) return false;
    list_objects(&found, cls);
    out.assign(found.data, found.data + found.size);
    return true;
}

inline bool relocalize_text(uintptr_t engine_text) {
    uintptr_t vt = rdv<uintptr_t>(engine_text);
    if (!set_raw_text || !vt || std::find(engine_text_vtables.begin(), engine_text_vtables.end(), vt) == engine_text_vtables.end()) return false;
    TtlText raw = rdv<TtlText>(engine_text + TEXT_RAW);
    if (!raw.text || !raw.size || raw.size > 4096) return false;
    std::string copy(raw.size, '\0');
    if (!game::rd((uintptr_t)raw.text, copy.data(), raw.size) || copy.find('&') == std::string::npos) return false;
    uintptr_t wrapper[UI_ENGINE_OBJECT / 8 + 1] = {};
    wrapper[UI_ENGINE_OBJECT / 8] = engine_text;
    TtlText again{copy.data(), raw.size, raw.size};
    set_raw_text((uintptr_t)wrapper, &again);
    return true;
}

inline bool locate_engine(HMODULE engine) {
    if (!engine) return false;
    auto get = [&](const char* name) { return (void*)GetProcAddress(engine, name); };
    ui.children_count = (decltype(ui.children_count))get("?GetChildrenCount@IUIElement@@QEAAHXZ");
    ui.child = (decltype(ui.child))get("?GetChildren@IUIElement@@QEAAPEAV1@H@Z");
    ui.get_color = (decltype(ui.get_color))get("?GetColor@IUIElementView@@QEBA?AVvec3@@XZ");
    ui.set_color = (decltype(ui.set_color))get("?SetColor@IUIElementView@@QEAAXAEBVvec3@@@Z");
    ui.get_text_color = (decltype(ui.get_text_color))get("?GetTextColor@IUIText@@QEAA?AVvec3@@XZ");
    ui.set_text_color = (decltype(ui.set_text_color))get("?SetTextColor@IUIText@@QEAAXAEBVvec4@@@Z");
    ui.get_opacity = (decltype(ui.get_opacity))get("?GetOpacity@IUIElement@@UEBAMXZ");
    ui.set_opacity = (decltype(ui.set_opacity))get("?SetOpacity@IUIElement@@UEAAXM@Z");
    ui.shown = (decltype(ui.shown))get("?IsActuallyVisible@IUIElement@@QEBA_NXZ");
    ui.visible = (decltype(ui.visible))get("?IsVisible@IUIElement@@QEBA_NXZ");
    ui.set_visible = (decltype(ui.set_visible))get("?SetVisible@IUIElement@@QEAAX_N@Z");
    ui.name_of = engine_name_of, ui.kind_of = engine_kind_of, ui.vtable_of = engine_vtable_of, ui.text_alpha = engine_text_alpha;
    set_raw_text = (decltype(set_raw_text))get("?SetText@IUIText@@UEAAXAEBV?$string_base@D@ttl@@@Z");
    list_objects = (decltype(list_objects))get("?FindAllGuiObjects@IUIManager@@SA_NAEAV?$vectorm@$0EN@PEAVIObject@gui@@@ttl@@PEBVCRTTI@@@Z");
    object_sets = object_sets_of((uintptr_t)list_objects);
    if (!object_sets) list_objects = nullptr;
    screen_class = (decltype(screen_class))get("?GetNativeClass@IUIScreen@@SAPEBVCRTTI@@XZ");
    engine_text_vtables.clear();
    for (const char* cls : {"CUIText", "CUITextPresenter", "CUIProgressText"})
        if (uintptr_t vt = game::find_vtable((uintptr_t)engine, cls)) engine_text_vtables.push_back(vt);
    return list_objects && screen_class && ui.children_count && ui.child && ui.get_color && ui.set_color && ui.get_text_color && ui.set_text_color;
}

inline void locate(uintptr_t gamedll) {
    hud_element_offset = game::g.vt_hud ? game::base_offset(gamedll, game::g.vt_hud, "IUIElement") : -1;
}

inline bool hud_colors_on() {
    if (config::cfg.hud_tint.on || config::cfg.hud_keep || config::cfg.hide_level_number) return true;
    for (auto& [key, h] : config::cfg.hud_parts)
        if (h.on || h.hidden) return true;
    return false;
}

enum RopeState { ROPE_HIDDEN = -1, ROPE_IDLE, ROPE_READY, ROPE_BLOCKED };

inline RopeState rope_state_in(uintptr_t element, int depth) {
    static const char* const GROUPS[] = {"G_Default", "G_Valid", "G_Invalid"};
    const int ROPE_DEPTH = 3;
    if (depth > ROPE_DEPTH || !ui_alive(element) || !ui.shown(element)) return ROPE_HIDDEN;
    for (int i = 0, n = ui.children_count(element); i < n; i++) {
        uintptr_t c = ui.child(element, i);
        if (!ui_alive(c)) continue;
        std::string name = ui.name_of(c);
        for (int g = 0; g < 3; g++)
            if (name == GROUPS[g] && ui.shown(c)) return (RopeState)g;
        if (RopeState inner = rope_state_in(c, depth + 1); inner != ROPE_HIDDEN) return inner;
    }
    return ROPE_HIDDEN;
}

inline RopeState rope_state() {
    if (!ui.shown || !ui.children_count) return ROPE_HIDDEN;
    for (auto& r : hud_roots)
        if (is_part(r.part, "rope") && ui.vtable_of(r.element) == r.vtable)
            if (RopeState s = rope_state_in(r.element, 0); s != ROPE_HIDDEN) return s;
    return ROPE_HIDDEN;
}

struct HealthShown { float now, max; };
using ShowHealthFn = void(__fastcall*)(uintptr_t indicator, const uint8_t* state);
inline ShowHealthFn show_health_original = nullptr;
const size_t HEALTH_STATE_SIZE = 16;
const char* const SHOW_HEALTH_CODE = "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 55 48 8B EC 48 83 EC 70 F3 0F 10 81 E0 00 00 00 48 8B FA 0F 2E 02";
inline const uint8_t SHOW_HEALTH_PROLOGUE[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18};

inline HealthShown health_as_100(HealthShown h) {
    const float SHOWN_MAX = 100;
    return h.max > 0 ? HealthShown{h.now * SHOWN_MAX / h.max, SHOWN_MAX} : h;
}

inline void __fastcall show_health_hook(uintptr_t indicator, const uint8_t* state) {
    if (!config::cfg.health_100) return show_health_original(indicator, state);
    alignas(8) uint8_t copy[HEALTH_STATE_SIZE];
    memcpy(copy, state, sizeof copy);
    HealthShown h;
    memcpy(&h, copy, sizeof h);
    h = health_as_100(h);
    memcpy(copy, &h, sizeof h);
    show_health_original(indicator, copy);
}

inline bool install_health_hook(uintptr_t gamedll) {
    if (show_health_original) return true;
    auto hits = game::find_code(gamedll, SHOW_HEALTH_CODE, 2);
    if (hits.size() == 1)
        if (uintptr_t t = game::detour(hits[0], SHOW_HEALTH_PROLOGUE, sizeof SHOW_HEALTH_PROLOGUE, (void*)show_health_hook)) show_health_original = (ShowHealthFn)t;
    return show_health_original != nullptr;
}

inline bool game_crosshair_shown() {
    for (auto& r : hud_roots)
        if (is_part(r.part, "crosshair") && ui.vtable_of(r.element) == r.vtable) return !ui.shown || ui.shown(r.element);
    return false;
}

inline void spin_rainbows(double seconds) {
    for (auto& [key, cycle] : config::cfg.rainbow)
        if (float* c = config::color_of(key)) color::rainbow(c, seconds / cycle);
}

inline bool looks_missing() {
    bool descs_missing;
    {
        std::lock_guard<std::mutex> l(game::mx);
        descs_missing = game::g.descs.empty() || uv_lost;
    }
    return config::cfg.uv.on && descs_missing;
}

inline void find_uv_again(void (*logf)(const char*, ...)) {
    const DWORD LOOK_MS = 250;
    static DWORD looked_at = 0, lost_at = 0;
    if (!looks_missing()) return void(lost_at = 0);
    DWORD now = GetTickCount();
    if (!lost_at) lost_at = now;
    if (now - looked_at < LOOK_MS) return;
    looked_at = now;
    if (game::reload_descs()) logf("uv light: items read again %lu ms after they moved", (unsigned long)(now - lost_at));
}

inline bool live_hud_root(uintptr_t& best) {
    std::vector<uintptr_t> screens;
    if (!live_screens(screens)) return false;
    best = 0;
    int most = 0;
    for (uintptr_t s : screens) {
        if (hud_element_offset < 0 || rdv<uintptr_t>(s) != game::g.vt_hud || !rdv<uintptr_t>(s + hud_element_offset + UI_ENGINE_OBJECT) || !ui_alive(s + hud_element_offset)) continue;
        int n = ui.children_count(s + hud_element_offset);
        if (n > most) most = n, best = s + hud_element_offset;
    }
    return true;
}

inline bool colored_texts() {
    for (auto& [key, text] : config::cfg.texts)
        if (text.find(COLOR_OPEN) != std::string::npos) return true;
    return false;
}

inline void find_menu_numbers() {
    const DWORD EVERY_MS = 250;
    static DWORD at = 0;
    if (!config::cfg.hide_level_number || GetTickCount() - at < EVERY_MS) return;
    std::vector<uintptr_t> screens;
    if (!live_screens(screens)) return;
    at = GetTickCount();
    for (uintptr_t s : screens) {
        if (game::class_name(s).find("MenuSkills") == std::string::npos) continue;
        int offset = game::base_offset(game::g.base, rdv<uintptr_t>(s), "IUIElement");
        if (offset >= 0) find_level_numbers(s + offset, 0);
    }
}

inline void keep_hud(void (*log)(const char*, ...)) {
    const DWORD LOOK_MS = 250, RECHECK_MS = 1000;
    static bool was_on = false;
    static DWORD walked_at = 0, looked_at = 0;
    bool colors = hud_colors_on(), on = colors || colored_texts() || config::cfg.crosshair.on || config::cfg.rope.on;
    if ((!on && !was_on) || !ui.children_count) return;
    if (GetTickCount() - looked_at > (hud_root ? RECHECK_MS : LOOK_MS) || (hud_root && rdv<uintptr_t>(hud_root) != hud_root_vtable)) {
        uintptr_t root = 0;
        if (!live_hud_root(root)) return;
        looked_at = GetTickCount();
        if (root != hud_root || !hud_found()) {
            find_hud(root);
            walked_at = GetTickCount();
            hud_root_vtable = root ? rdv<uintptr_t>(root) : 0;
            if (root) log("hud: found %zu elements", hud_elements());
        }
    }
    std::lock_guard<std::mutex> l(hud_mx);
    if (hud_root && GetTickCount() - walked_at > HUD_REWALK_MS) walked_at = GetTickCount(), walk_hud(hud_root, -1, 0);
    find_menu_numbers();
    if (colors || was_on) apply_hud();
    was_on = colors;
}

struct TextEntry { const char* key; const wchar_t* text; };
template <class T> struct TtlString { const T* text; uint32_t size; uint32_t capacity; };

struct TextApi {
    TextEntry*(__fastcall* find)(uintptr_t unused, const char* const* key) = nullptr;
    bool(__fastcall* add)(uintptr_t tools, const TtlString<char>* key, const TtlString<wchar_t>* text, bool overwrite) = nullptr;
    uintptr_t tools = 0, table = 0;
};

inline TextApi texts_api;
const int TEXT_BUCKETS = 256, TEXT_BUCKET_SIZE = 0x18, FIND_TABLE_AT = 0x51;
const DWORD TEXTS_SETTLE_MS = 3000;
inline uintptr_t tools_global = 0;
const int SLOT_ADD_TEXT = 69;
inline const char TEXT_FIND_CODE[] = "48 89 5C 24 08 57 48 83 EC 20 4C 8B 12 48 8B FA BA 01 00 10 00";
inline const char TOOLS_CODE[] = "48 8B 05 ? ? ? ? 48 8B 0D ? ? ? ? 48 8B 18 48 8B 01 FF 90 90 01 00 00 48 8B 0D ? ? ? ? 48 8D 55 ? 4C 8B C0 FF 93 90 03 00 00";

inline std::wstring wide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring out(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), n);
    return out;
}

inline std::string utf8(const wchar_t* text) {
    if (!text || !*text) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    std::string out(n > 0 ? n - 1 : 0, '\0');
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, text, -1, out.data(), n, nullptr, nullptr);
    return out;
}

enum TextKind { TEXT_SPOKEN, TEXT_ITEMS, TEXT_SKILLS, TEXT_QUESTS, TEXT_TUTORIALS, TEXT_HUD, TEXT_MENUS, TEXT_KINDS };
struct TextKindInfo { const char* key; const char* label; const char* hint; };
inline const TextKindInfo TEXT_KIND_INFO[TEXT_KINDS] = {
    {"spoken", "Spoken lines", "Subtitles, radio calls and what people shout. The voices themselves never change."},
    {"items", "Weapons and items", "Names and descriptions of everything you can carry, blueprints too."},
    {"skills", "Skills", "Skill names and descriptions."},
    {"quests", "Quests and objectives", "Quest names, objectives, bounties and challenges."},
    {"tutorials", "Tutorials and hints", "Tutorial pop-ups, loading tips and hints."},
    {"hud", "HUD and messages", "Killfeed, big messages, prompts and notifications."},
    {"menus", "Menus and the rest", "Menus, settings, achievements and everything else."},
};

inline bool starts_with(const std::string& s, std::initializer_list<const char*> prefixes) {
    for (const char* p : prefixes)
        if (!s.compare(0, strlen(p), p)) return true;
    return false;
}

inline bool conversation_key(const std::string& key) {
    for (size_t at = key.find("DLG"); at != std::string::npos; at = key.find("DLG", at + 1))
        if (at + 3 < key.size() && isdigit((unsigned char)key[at + 3])) return true;
    size_t end = key.size();
    while (end && isdigit((unsigned char)key[end - 1])) end--;
    if (end == key.size() || end < 4) return false;
    size_t before = end - 3;
    while (before && isdigit((unsigned char)key[before - 1])) before--;
    if (!before || key[before - 1] != '_') return false;
    std::string code = key.substr(end - 3, 3);
    for (const char* line : {"USA", "USB", "USE", "END", "NEA", "ONC", "INP", "PSP", "IGN"})
        if (code == line) return true;
    return false;
}

inline int text_kind(const std::string& key) {
    std::string k = key;
    for (auto& c : k) c = (char)tolower((unsigned char)c);
    auto has = [&](const char* part) { return k.find(part) != std::string::npos; };
    size_t cht = k.find("cht");
    while (cht != std::string::npos && !(cht + 3 < k.size() && isdigit((unsigned char)k[cht + 3]))) cht = k.find("cht", cht + 1);
    bool numbered_player = starts_with(k, {"playerm"}) && k.size() > 7 && isdigit((unsigned char)k[7]);
    if (conversation_key(key) || has("tlk") || cht != std::string::npos || numbered_player || starts_with(k, {"chatter", "random_", "player_", "cin_", "dltb_"}))
        return TEXT_SPOKEN;
    size_t cut = key.rfind('_');
    if ((cut != std::string::npos && game::lookup(key.substr(0, cut).c_str())) || starts_with(k, {"craftplan", "craft_", "outfit", "collectable", "blueprint"}))
        return TEXT_ITEMS;
    if (starts_with(k, {"skill"})) return TEXT_SKILLS;
    if (has("_obj_") || starts_with(k, {"q_", "sq_", "rd_", "bounty", "challenge", "mission", "quest", "chapter", "ssa_", "ugc_"})) return TEXT_QUESTS;
    if (starts_with(k, {"tut", "btz_tut", "hint", "loading", "tip"})) return TEXT_TUTORIALS;
    if (starts_with(k, {"hud", "hvote", "msg", "btz", "trigger", "action", "notif"})) return TEXT_HUD;
    return TEXT_MENUS;
}

struct GameLanguage { const char* code; const char* name; bool voice; };
inline const GameLanguage GAME_LANGUAGES[] = {
    {"En", "English", true}, {"Pl", "Polish", true}, {"De", "German", true}, {"Fr", "French", true}, {"Es", "Spanish", true},
    {"It", "Italian", true}, {"Br", "Portuguese (Brazil)", true}, {"El", "Greek", true}, {"Nl", "Dutch", false}, {"Cs", "Czech", false},
    {"Tr", "Turkish", false}, {"Ru", "Russian", false}, {"Jp", "Japanese", false}, {"Ko", "Korean", false}, {"Cn", "Chinese (Simplified)", false},
    {"Tw", "Chinese (Traditional)", false}, {"Th", "Thai", false}};
inline const char FOLLOW_GAME[] = "game";

inline std::string language_code(std::string code) {
    if (code.size() == 2) code[0] = (char)toupper((unsigned char)code[0]), code[1] = (char)tolower((unsigned char)code[1]);
    return code;
}

inline const char* game_language_name(const std::string& code) {
    for (auto& l : GAME_LANGUAGES)
        if (language_code(code) == l.code) return l.name;
    return nullptr;
}

inline std::string forced_language, forced_voice, steam_language, started_language, started_voice, startup_game_setting, startup_voice_setting, text_language;
inline std::string command_line;
using ForceLangFn = TtlText*(__fastcall*)(TtlText* out, TtlText* fallback);
using SpeechFn = bool(__fastcall*)(uintptr_t inner_game, const char* id, bool force);
using CommandLineFn = LPSTR(WINAPI*)();
inline ForceLangFn force_lang_original = nullptr;
inline SpeechFn speech_original = nullptr;
inline CommandLineFn command_line_original = nullptr;

inline std::string styled_like(const std::string& code, const std::string& example) {
    std::string out = language_code(code);
    for (size_t i = 0; i < out.size() && i < example.size(); i++)
        out[i] = isupper((unsigned char)example[i]) ? (char)toupper((unsigned char)out[i]) : (char)tolower((unsigned char)out[i]);
    return out;
}

inline LPSTR WINAPI command_line_hook() {
    if (forced_language.empty()) return command_line_original();
    command_line = std::string(command_line_original()) + " forcelang=" + forced_language;
    return (LPSTR)command_line.c_str();
}

inline bool has_voices(const std::string& code) {
    for (auto& l : GAME_LANGUAGES)
        if (language_code(code) == l.code) return l.voice;
    return false;
}

inline std::string wanted_voice(const std::string& setting);

inline std::string game_wanted() { return startup_game_setting.size() == 2 ? language_code(startup_game_setting) : steam_language; }

inline std::string engine_language() {
    std::string game = game_wanted(), voice = wanted_voice(forced_voice);
    voice = voice.empty() ? game : language_code(voice);
    return voice.size() == 2 && has_voices(voice) && voice != game ? voice : startup_game_setting.size() == 2 ? game : "";
}

inline TtlText* __fastcall force_lang_hook(TtlText* out, TtlText* fallback) {
    std::string given = fallback && fallback->text ? std::string(fallback->text, fallback->size) : "";
    if (steam_language.empty()) steam_language = language_code(given);
    std::string engine = engine_language();
    forced_language = engine.empty() ? "" : styled_like(engine, given);
    text_language = !engine.empty() && engine != game_wanted() ? game_wanted() : "";
    TtlText* r = force_lang_original(out, fallback);
    started_language = r && r->text ? language_code(std::string(r->text, r->size)) : steam_language;
    return r;
}

struct SteamLanguage { const char* steam; const char* code; };
inline const SteamLanguage STEAM_LANGUAGES[] = {{"english", "En"}, {"polish", "Pl"}, {"german", "De"}, {"french", "Fr"}, {"spanish", "Es"}, {"latam", "Es"},
                                                {"italian", "It"}, {"brazilian", "Br"}, {"portuguese", "Br"}, {"greek", "El"}, {"dutch", "Nl"}, {"czech", "Cs"},
                                                {"turkish", "Tr"}, {"russian", "Ru"}, {"japanese", "Jp"}, {"koreana", "Ko"}, {"schinese", "Cn"}, {"tchinese", "Tw"},
                                                {"thai", "Th"}};

inline std::string language_from_steam() {
    HMODULE steam = GetModuleHandleA("steam_api64.dll");
    auto apps = steam ? (uintptr_t(__cdecl*)())GetProcAddress(steam, "SteamAPI_SteamApps_v008") : nullptr;
    auto current = steam ? (const char*(__cdecl*)(uintptr_t))GetProcAddress(steam, "SteamAPI_ISteamApps_GetCurrentGameLanguage") : nullptr;
    uintptr_t self = apps && current ? apps() : 0;
    const char* name = self ? current(self) : nullptr;
    for (auto& l : STEAM_LANGUAGES)
        if (name && !_stricmp(name, l.steam)) return l.code;
    return "";
}

inline void learn_steam_language() {
    std::string from_steam = language_from_steam();
    if (!from_steam.empty()) steam_language = from_steam;
}

inline std::string wanted_voice(const std::string& setting) {
    if (setting == FOLLOW_GAME) return "";
    if (setting.empty() || setting == config::STEAM_LANGUAGE) return steam_language;
    return setting;
}

inline std::string speech_asked;

inline bool __fastcall speech_hook(uintptr_t game, const char* id, bool force) {
    learn_steam_language();
    std::string voice = wanted_voice(forced_voice);
    std::string use = voice.size() == 2 && id ? styled_like(voice, id) : id ? id : "";
    speech_asked = id ? language_code(id) : "";
    started_voice = language_code(use);
    return speech_original(rdv<uintptr_t>(game + 8), use.c_str(), force);
}

const uint8_t SPEECH_EXPORT[] = {0x48, 0x8B, 0x49, 0x08, 0xE9};
const size_t SPEECH_EXPORT_SPAN = 9, SPEECH_PATCH = 14;

inline SpeechFn hook_speech_export(uint8_t* fn) {
    if (!fn || memcmp(fn, SPEECH_EXPORT, sizeof SPEECH_EXPORT)) return nullptr;
    for (size_t i = SPEECH_EXPORT_SPAN; i < SPEECH_PATCH; i++)
        if (fn[i] != 0xCC) return nullptr;
    auto inner = (SpeechFn)(fn + SPEECH_EXPORT_SPAN + *(int32_t*)(fn + sizeof SPEECH_EXPORT));
    DWORD old;
    if (!VirtualProtect(fn, SPEECH_PATCH, PAGE_EXECUTE_READWRITE, &old)) return nullptr;
    game::write_jump(fn, (uintptr_t)speech_hook);
    VirtualProtect(fn, SPEECH_PATCH, old, &old);
    FlushInstructionCache(GetCurrentProcess(), fn, SPEECH_PATCH);
    return inner;
}

const uint8_t VOICE_LOCALE_EXPORT[] = {0x48, 0x8B, 0x49, 0x08, 0x48, 0x8D, 0x81, 0x50, 0x04, 0x00, 0x00, 0x80, 0x38, 0x00, 0x0F, 0x84};
const size_t VOICE_LOCALE_RET = 20, VOICE_LOCALE_JE = 14, ENGINE_LOCALE = 0x450;
using LocaleFallbackFn = const char*(__fastcall*)(uintptr_t inner_game);
inline LocaleFallbackFn locale_fallback = nullptr;
inline char voice_locale[8] = "";

inline const char* __fastcall voice_locale_hook(uintptr_t game) {
    uintptr_t inner = rdv<uintptr_t>(game + 8);
    const char* locale = (const char*)(inner + ENGINE_LOCALE);
    if (!*locale) locale = locale_fallback(inner);
    std::string voice = wanted_voice(forced_voice);
    if (voice.size() != 2 || !locale || strlen(locale) != 2) return locale;
    snprintf(voice_locale, sizeof voice_locale, "%s", styled_like(voice, locale).c_str());
    return voice_locale;
}

inline bool hook_voice_locale(uint8_t* fn) {
    if (!fn || memcmp(fn, VOICE_LOCALE_EXPORT, sizeof VOICE_LOCALE_EXPORT) || fn[VOICE_LOCALE_RET] != 0xC3) return false;
    locale_fallback = (LocaleFallbackFn)(fn + VOICE_LOCALE_RET + *(int32_t*)(fn + VOICE_LOCALE_JE + 2));
    DWORD old;
    if (!VirtualProtect(fn, SPEECH_PATCH, PAGE_EXECUTE_READWRITE, &old)) return false;
    game::write_jump(fn, (uintptr_t)voice_locale_hook);
    VirtualProtect(fn, SPEECH_PATCH, old, &old);
    FlushInstructionCache(GetCurrentProcess(), fn, SPEECH_PATCH);
    return true;
}

inline void install_language_hooks(const std::string& game_language, const std::string& voice_language) {
    startup_game_setting = game_language, startup_voice_setting = voice_language;
    HMODULE exe = GetModuleHandleA(nullptr), engine = GetModuleHandleA("engine_x64_rwdi.dll");
    if (!engine || force_lang_original) return;
    const char ENGINE_DLL[] = "engine_x64_rwdi.dll";
    forced_language = game_language.size() == 2 ? language_code(game_language) : "";
    forced_voice = voice_language;
    force_lang_original = (ForceLangFn)game::hook_import(exe, ENGINE_DLL, "?CheckForceLangParameter@IGame@@SA?AV?$string_base@D@ttl@@AEAV23@@Z", (void*)force_lang_hook);
    if (!force_lang_original) return;
    if (!forced_language.empty() || (!voice_language.empty() && voice_language != config::STEAM_LANGUAGE)) {
        command_line_original = (CommandLineFn)game::hook_import(engine, "KERNEL32.dll", "GetCommandLineA", (void*)command_line_hook);
        speech_original = hook_speech_export((uint8_t*)GetProcAddress(engine, "?SetSpeechID@IGame@@QEBA_NPEBD_N@Z"));
        hook_voice_locale((uint8_t*)GetProcAddress(engine, "?GetVoiceLocaleID@IGame@@UEAAPEBDXZ"));
    }
}

inline std::string language_report() {
    return "steam " + (steam_language.empty() ? std::string("unknown") : steam_language) + ", game " + (started_language.empty() ? "unknown" : started_language) +
           (forced_language.empty() ? "" : " (forced " + forced_language + (command_line_original ? "" : ", command line not hooked") + ")") + ", voices " +
           (started_voice.empty() ? (speech_original ? "not set yet" : "game default") : started_voice) +
           (speech_asked.empty() || speech_asked == started_voice ? "" : " (the game asked for " + speech_asked + ")") +
           (text_language.empty() ? "" : ", texts shown in " + text_language);
}

struct GameText { std::string key; std::wstring text; int kind; };
struct TextFile { std::string name; std::vector<GameText> texts; };
using TextLibrary = std::vector<TextFile>;

inline std::vector<GameText> parse_texts(const std::string& bin) {
    std::vector<GameText> out;
    size_t p = 8;
    for (uint32_t i = 0, n = pak::u32(bin, 4); i < n && p + 2 <= bin.size(); i++) {
        uint16_t key_size = pak::u16(bin, p);
        if (p + 4 + key_size > bin.size()) break;
        std::string key = bin.substr(p + 2, key_size);
        p += 2 + key_size;
        uint16_t text_size = pak::u16(bin, p);
        if (p + 2 + 2 * (size_t)text_size > bin.size()) break;
        std::wstring text(text_size, L'\0');
        memcpy(text.data(), bin.data() + p + 2, 2 * (size_t)text_size);
        p += 2 + 2 * (size_t)text_size;
        out.push_back({key, text, text_kind(key)});
    }
    return out;
}

struct Language { const char* code; const char* name; };
inline const Language LANGUAGES[] = {{"En", "English"}, {"Pl", "Polish"}, {"De", "German"}, {"Fr", "French"}, {"Es", "Spanish"},
                                     {"It", "Italian"}, {"Br", "Portuguese (Brazil)"}, {"Cs", "Czech"}, {"Nl", "Dutch"}, {"Tr", "Turkish"}};

inline bool console_text_file(const std::string& name) {
    size_t slash = name.find_last_of("/\\");
    std::string base = slash == std::string::npos ? name : name.substr(slash + 1);
    for (auto& c : base) c = (char)tolower((unsigned char)c);
    return base.size() < 4 || base.compare(base.size() - 4, 4, ".bin") || base.find("texts") == std::string::npos || !base.compare(0, 8, "testmap_") ||
           base.find("_xbo") != std::string::npos || base.find("_ps4") != std::string::npos;
}

inline std::string game_folder() {
    char p[MAX_PATH] = "";
    HMODULE gamedll = GetModuleHandleA("gamedll_x64_rwdi.dll");
    if (!gamedll || !GetModuleFileNameA(gamedll, p, MAX_PATH)) return "";
    std::string s = p;
    return s.substr(0, s.find_last_of("\\/") + 1);
}

inline TextLibrary load_language(const std::string& folder, const std::string& code) {
    TextLibrary files;
    std::string zip, bin;
    if (pak::read_file(folder + "DW\\Data" + code + ".pak", zip))
        for (auto& e : pak::entries(zip))
            if (!console_text_file(e.name) && pak::extract(zip, e, bin)) files.push_back({e.name, parse_texts(bin)});
    WIN32_FIND_DATAA dlc, file;
    HANDLE dlcs = FindFirstFileA((folder + "DW_DLC*").c_str(), &dlc);
    for (bool more = dlcs != INVALID_HANDLE_VALUE; more; more = FindNextFileA(dlcs, &dlc)) {
        std::string maps = folder + dlc.cFileName + "\\Data" + code + "\\Data\\Maps\\";
        HANDLE found = FindFirstFileA((maps + "*.bin").c_str(), &file);
        for (bool next = found != INVALID_HANDLE_VALUE; next; next = FindNextFileA(found, &file))
            if (!console_text_file(file.cFileName) && pak::read_file(maps + file.cFileName, bin)) files.push_back({file.cFileName, parse_texts(bin)});
        if (found != INVALID_HANDLE_VALUE) FindClose(found);
    }
    if (dlcs != INVALID_HANDLE_VALUE) FindClose(dlcs);
    return files;
}

inline std::mutex libraries_mx;
inline std::map<std::string, std::shared_ptr<const TextLibrary>> libraries;
inline std::set<std::string> libraries_loading;

inline std::shared_ptr<const TextLibrary> library(const std::string& code) {
    std::lock_guard<std::mutex> l(libraries_mx);
    if (auto it = libraries.find(code); it != libraries.end()) return it->second;
    if (libraries_loading.insert(code).second)
        std::thread([code] {
            auto loaded = std::make_shared<const TextLibrary>(load_language(game_folder(), code));
            std::lock_guard<std::mutex> l(libraries_mx);
            libraries[code] = loaded, libraries_loading.erase(code);
        }).detach();
    return nullptr;
}

inline std::shared_ptr<const TextLibrary> library_now(const std::string& folder, const std::string& code) {
    {
        std::lock_guard<std::mutex> l(libraries_mx);
        if (auto it = libraries.find(code); it != libraries.end()) return it->second;
    }
    auto loaded = std::make_shared<const TextLibrary>(load_language(folder, code));
    std::lock_guard<std::mutex> l(libraries_mx);
    return libraries.emplace(code, loaded).first->second;
}

struct WrittenText { const wchar_t* at; std::string from; };
inline std::map<std::string, std::wstring> text_originals;
inline std::unordered_map<std::string, WrittenText> text_written;
inline std::set<std::string> user_written;
inline std::array<std::shared_ptr<const TextLibrary>, TEXT_KINDS> applied_libraries;
inline std::array<std::string, TEXT_KINDS> applied_codes;
inline std::vector<const wchar_t*> sentinels;
inline std::atomic<unsigned> texts_generation{0};

inline TextEntry* find_text(const std::string& key) {
    const char* k = key.c_str();
    TextEntry* e = texts_api.find(0, &k);
    return e && e->text ? e : nullptr;
}

inline void put_text(const std::string& key, const std::wstring& text) {
    TtlString<char> k{key.c_str(), (uint32_t)key.size(), (uint32_t)key.size()};
    TtlString<wchar_t> t{text.c_str(), (uint32_t)text.size(), (uint32_t)text.size()};
    texts_api.add(texts_api.tools, &k, &t, true);
}

inline void locate_messages(uintptr_t gamedll);

inline void locate_texts(uintptr_t gamedll, HMODULE engine) {
    if (auto hits = game::find_code(gamedll, TOOLS_CODE); !hits.empty()) tools_global = game::rip_target(hits[0], 3, 7);
    if (auto hits = engine ? game::find_code((uintptr_t)engine, TEXT_FIND_CODE, 2) : std::vector<uintptr_t>{}; hits.size() == 1) {
        texts_api.find = (decltype(texts_api.find))hits[0];
        uintptr_t lea = hits[0] + FIND_TABLE_AT;
        if (rdv<uint8_t>(lea) == 0x48 && rdv<uint8_t>(lea + 1) == 0x8D && rdv<uint8_t>(lea + 2) == 0x05) texts_api.table = game::rip_target(lea, 3, 7);
    }
    locate_messages(gamedll);
}

const char GAME_GLOBAL_CODE[] = "48 8B 05 ? ? ? ? 48 85 C0 74 09 48 8B 98 70 02 00 00";
const char POST_MESSAGE_CODE[] = "4C 8B F9 4C 8B C2 48 8B 0D ? ? ? ? 48 8D 54 24 20 41 B1 01 48 8B 01 FF 90 08 02 00 00";
const uint8_t POST_MESSAGE_PROLOGUE[] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89, 0x74,
                                         0x24, 0x20, 0x41, 0x54, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x60};
const size_t GAME_MESSAGES = 0x270;
struct MessagesApi { uintptr_t game_global = 0; void(__fastcall* post)(uintptr_t messages, const TtlString<char>* text) = nullptr; };
inline MessagesApi messages_api;

inline void locate_messages(uintptr_t gamedll) {
    if (auto hits = game::find_code(gamedll, GAME_GLOBAL_CODE, 2); hits.size() == 1) messages_api.game_global = game::rip_target(hits[0], 3, 7);
    if (auto hits = game::find_code(gamedll, POST_MESSAGE_CODE, 2); hits.size() == 1) {
        uintptr_t fn = hits[0] - sizeof POST_MESSAGE_PROLOGUE;
        if (!memcmp((const void*)fn, POST_MESSAGE_PROLOGUE, sizeof POST_MESSAGE_PROLOGUE)) messages_api.post = (decltype(messages_api.post))fn;
    }
}

const char INPUT_SETTINGS_CODE[] = "48 8B 05 ? ? ? ? C6 86 28 01 00 00 01 48 8B 48 50 48 8B 99 C0 00 00 00";
const size_t GAME_OPTIONS = 0x50, OPTIONS_INPUT = 0xc0, INPUT_DEVICE = 0x10;
const int DEVICE_UNKNOWN = -1, DEVICE_KEYBOARD = 0;
struct ButtonText { const char* key; const wchar_t *keyboard, *controller; };
const ButtonText BUTTON_TEXTS[] = {{"[Button_Select]", L"&[PC_ENTER]&", L"&[A]&"}, {"[Button_Cancel]", L"&[PC_ESC]&", L"&[B]&"}};
const wchar_t PAD_ICON[] = L"&[X]&";
const ButtonText ICON_TEXTS[] = {{"Hud_RespawnOptionQuestion", L"[Space]", PAD_ICON}, {"MLobby_RecvInvites_$", L"", PAD_ICON}};
inline std::map<std::string, std::wstring> icon_originals;
inline uintptr_t input_settings_global = 0;

inline bool locate_input_device(uintptr_t gamedll) {
    if (auto hits = game::find_code(gamedll, INPUT_SETTINGS_CODE, 2); hits.size() == 1) input_settings_global = game::rip_target(hits[0], 3, 7);
    return input_settings_global;
}

inline int input_device() {
    uintptr_t at = input_settings_global ? rdv<uintptr_t>(input_settings_global) : 0;
    if (at) at = rdv<uintptr_t>(at + GAME_OPTIONS);
    if (at) at = rdv<uintptr_t>(at + OPTIONS_INPUT);
    return at ? rdv<int>(at + INPUT_DEVICE, DEVICE_UNKNOWN) : DEVICE_UNKNOWN;
}

inline uintptr_t game_messages() {
    uintptr_t game_object = messages_api.game_global ? rdv<uintptr_t>(messages_api.game_global) : 0;
    return game_object && messages_api.post ? rdv<uintptr_t>(game_object + GAME_MESSAGES) : 0;
}

inline bool post_message(const std::string& text) {
    uintptr_t messages = game_messages();
    if (!messages) return false;
    TtlString<char> t{text.c_str(), (uint32_t)text.size(), (uint32_t)text.size()};
    messages_api.post(messages, &t);
    return true;
}

inline bool texts_ready() {
    if (tools_global) {
        texts_api.tools = rdv<uintptr_t>(tools_global);
        texts_api.add = texts_api.tools ? (decltype(texts_api.add))rdv<uintptr_t>(rdv<uintptr_t>(texts_api.tools) + SLOT_ADD_TEXT * 8) : nullptr;
    }
    return texts_api.find && texts_api.add && texts_api.tools;
}

inline size_t color_sequence(const std::string& text, size_t at);

inline std::map<char, int> format_specifiers(const std::string& text, bool* broken) {
    std::map<char, int> out;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] != '%') continue;
        if (size_t n = color_sequence(text, i)) {
            i += n - 1;
            continue;
        }
        if (i + 1 == text.size()) {
            *broken = true;
            break;
        }
        if (text[++i] != '%') out[text[i]]++;
    }
    return out;
}

inline bool safe_format(const std::string& replacement, const std::string& original) {
    bool broken = false, ignored = false;
    auto wanted = format_specifiers(replacement, &broken), allowed = format_specifiers(original, &ignored);
    if (broken) return false;
    for (auto& [spec, count] : wanted)
        if (!allowed.count(spec) || count > allowed[spec]) return false;
    return true;
}

inline std::string narrow(const wchar_t* text) {
    std::string out;
    for (; text && *text; text++) out += *text < 128 ? (char)*text : '?';
    return out;
}

inline std::wstring loaded_original(const std::string& key, const wchar_t* shown);

inline bool ensure_text(const std::string& key, const std::wstring& text, const std::string& from) {
    TextEntry* e = find_text(key);
    if (!e) return false;
    auto w = text_written.find(key);
    bool ours = w != text_written.end() && w->second.at == e->text;
    if (ours && w->second.from == from) return false;
    if (!ours) text_originals[key] = loaded_original(key, e->text);
    put_text(key, text);
    e = find_text(key);
    text_written[key] = {e ? e->text : nullptr, from};
    texts_generation++;
    return true;
}

inline std::string subtitle_code(const std::string& setting) {
    std::string code = setting == config::STEAM_LANGUAGE ? steam_language : setting.empty() ? text_language : setting;
    return code.size() == 2 && language_code(code) != started_language ? language_code(code) : "";
}

inline std::string subtitle_code() { return subtitle_code(config::cfg.subtitle_language); }

inline std::string written_code() { return text_language.size() == 2 && language_code(text_language) != started_language ? language_code(text_language) : ""; }

inline std::string kind_code(int kind, const std::map<std::string, std::string>& kinds, const std::string& subtitles) {
    if (kind == TEXT_SPOKEN) return subtitle_code(subtitles);
    auto it = kinds.find(TEXT_KIND_INFO[kind].key);
    if (it == kinds.end() || it->second.empty()) return written_code();
    return it->second.size() == 2 && language_code(it->second) != started_language ? language_code(it->second) : "";
}

inline std::string kind_code(int kind) { return kind_code(kind, config::cfg.kind_languages, config::cfg.subtitle_language); }

const char TEXT_INSERT_CALL[] = "44 0F B6 C5 49 8B D5 49 8B CC 66 45 89 7C 45 00 E8";
const int TEXT_INSERT_CALL_AT = 16;
using TextInsertFn = void(__fastcall*)(const char* key, const wchar_t* text, bool overwrite);
inline TextInsertFn text_insert_original = nullptr;
inline std::map<std::string, std::string> startup_kinds;
inline std::string startup_subtitles;
inline std::mutex load_texts_mx;
inline bool load_texts_built = false;
inline std::unordered_map<std::string, std::wstring> load_texts, load_originals;

inline std::shared_ptr<const TextLibrary> library_now(const std::string& folder, const std::string& code);

inline void build_load_texts() {
    std::array<std::string, TEXT_KINDS> codes;
    std::map<std::string, std::shared_ptr<const TextLibrary>> libs;
    char exe[MAX_PATH] = "";
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    std::string folder = exe;
    folder = folder.substr(0, folder.find_last_of("\\/") + 1);
    for (int k = 0; k < TEXT_KINDS; k++)
        if (!(codes[k] = kind_code(k, startup_kinds, startup_subtitles)).empty() && !libs.count(codes[k])) libs[codes[k]] = library_now(folder, codes[k]);
    for (auto& [code, lib] : libs)
        for (auto& file : *lib)
            for (auto& t : file.texts)
                if (codes[t.kind] == code) load_texts.emplace(t.key, t.text);
    load_texts_built = true;
}

inline void __fastcall text_insert_hook(const char* key, const wchar_t* text, bool overwrite) {
    if (key && text && !started_language.empty()) {
        std::lock_guard<std::mutex> l(load_texts_mx);
        if (!load_texts_built) build_load_texts();
        if (auto it = load_texts.find(key); it != load_texts.end()) {
            load_originals[key] = text;
            text = it->second.c_str();
        }
    }
    text_insert_original(key, text, overwrite);
}

inline std::wstring loaded_original(const std::string& key, const wchar_t* shown) {
    std::lock_guard<std::mutex> l(load_texts_mx);
    auto it = load_originals.find(key);
    return it != load_originals.end() ? it->second : shown ? shown : L"";
}

inline bool hook_text_loading(HMODULE engine) {
    if (text_insert_original || !engine) return text_insert_original;
    startup_kinds = config::cfg.kind_languages, startup_subtitles = config::cfg.subtitle_language;
    auto hits = game::find_code((uintptr_t)engine, TEXT_INSERT_CALL, 2);
    if (hits.size() == 1) text_insert_original = (TextInsertFn)game::redirect_call(hits[0] + TEXT_INSERT_CALL_AT, (const void*)&text_insert_hook);
    return text_insert_original;
}

inline uint64_t texts_fingerprint() {
    uint64_t h = 0;
    for (int i = 0; texts_api.table && i < TEXT_BUCKETS; i++)
        for (int part = 0; part < 3; part++) h = h * 1000003 + rdv<uint64_t>(texts_api.table + i * TEXT_BUCKET_SIZE + part * 8);
    return h;
}

inline uint64_t texts_seen = 0;
inline DWORD texts_since = 0;

inline bool texts_settled(DWORD now_ms = GetTickCount()) {
    uint64_t now = texts_fingerprint();
    if (now != texts_seen) texts_seen = now, texts_since = now_ms;
    return now_ms - texts_since >= TEXTS_SETTLE_MS;
}

inline void texts_written() { texts_seen = texts_fingerprint(); }

inline const wchar_t* shown_text(const std::string& key) {
    TextEntry* e = find_text(key);
    return e ? e->text : nullptr;
}

inline std::wstring with_key(std::wstring text, const std::wstring& key) {
    size_t at = text.find(PAD_ICON), length = wcslen(PAD_ICON);
    if (at == std::wstring::npos) return text;
    if (key.empty() && text[at + length] == L' ') length++;
    return text.replace(at, length, key);
}

inline bool keep_button_texts() {
    int device = input_device();
    if (device < DEVICE_KEYBOARD) return false;
    bool wrote = false;
    for (auto& b : BUTTON_TEXTS) {
        const wchar_t *shown = shown_text(b.key), *wanted = device == DEVICE_KEYBOARD ? b.keyboard : b.controller;
        if (shown && wcscmp(shown, wanted) && !config::cfg.texts.count(b.key)) put_text(b.key, wanted), wrote = true;
    }
    for (auto& b : ICON_TEXTS) {
        const wchar_t* shown = shown_text(b.key);
        if (!shown || config::cfg.texts.count(b.key)) continue;
        if (wcsstr(shown, PAD_ICON)) icon_originals[b.key] = shown;
        auto original = icon_originals.find(b.key);
        if (original == icon_originals.end()) continue;
        std::wstring keyboard = with_key(original->second, b.keyboard);
        const std::wstring &wanted = device == DEVICE_KEYBOARD ? keyboard : original->second, &other = device == DEVICE_KEYBOARD ? original->second : keyboard;
        if (shown == other && wanted != other) put_text(b.key, wanted), wrote = true;
    }
    return wrote;
}

inline std::mutex shown_texts_mx;
inline std::vector<uintptr_t> shown_texts;
inline std::atomic<bool> shown_texts_scanning{false}, shown_texts_found{false};

inline void find_shown_texts() {
    if (engine_text_vtables.empty() || shown_texts_scanning.exchange(true)) return;
    std::thread([] {
        auto found = game::scan(engine_text_vtables);
        std::lock_guard<std::mutex> l(shown_texts_mx);
        shown_texts.clear();
        for (auto& of_class : found) shown_texts.insert(shown_texts.end(), of_class.begin(), of_class.end());
        shown_texts_found = true, shown_texts_scanning = false;
    }).detach();
}

inline int relocalize_shown_texts() {
    if (!shown_texts_found.exchange(false)) return -1;
    std::lock_guard<std::mutex> l(shown_texts_mx);
    int n = 0;
    for (uintptr_t t : shown_texts) n += relocalize_text(t);
    shown_texts.clear();
    return n;
}

inline void keep_texts() {
    if (!texts_ready() || !texts_settled()) return;
    const auto& c = config::cfg;
    std::array<std::string, TEXT_KINDS> codes;
    std::array<std::shared_ptr<const TextLibrary>, TEXT_KINDS> libs;
    std::map<std::string, std::shared_ptr<const TextLibrary>> in_use;
    for (int k = 0; k < TEXT_KINDS; k++) {
        codes[k] = kind_code(k);
        if (codes[k].empty()) continue;
        libs[k] = library(codes[k]);
        if (libs[k]) in_use[codes[k]] = libs[k];
    }
    bool full = codes != applied_codes || libs != applied_libraries;
    for (auto& [code, lib] : in_use)
        for (size_t i = 0; !full && i < lib->size() && i < sentinels.size(); i++)
            if (!(*lib)[i].texts.empty() && shown_text((*lib)[i].texts[0].key) != sentinels[i]) full = true;
    static bool buttons_logged = false;
    bool buttons = keep_button_texts(), wrote = buttons;
    if (buttons && !buttons_logged) buttons_logged = true, texts_log("texts: button prompts follow the input device");
    for (auto it = user_written.begin(); it != user_written.end();)
        if (c.texts.count(*it)) ++it;
        else it = user_written.erase(it), full = true;
    for (auto& [key, replacement] : c.texts) {
        if (!find_text(key)) continue;
        auto kept = text_originals.find(key);
        if (!safe_format(replacement, kept != text_originals.end() ? narrow(kept->second.c_str()) : narrow(shown_text(key)))) continue;
        wrote |= ensure_text(key, wide(replacement), "user " + replacement);
        user_written.insert(key);
    }
    if (full) {
        std::set<std::string> wanted;
        for (auto& [code, lib] : in_use)
            for (auto& file : *lib)
                for (auto& t : file.texts)
                    if (!c.texts.count(t.key) && codes[t.kind] == code && wanted.insert(t.key).second) wrote |= ensure_text(t.key, t.text, "language " + code);
        for (auto it = text_originals.begin(); it != text_originals.end();) {
            if (c.texts.count(it->first) || wanted.count(it->first)) {
                ++it;
                continue;
            }
            if (find_text(it->first)) put_text(it->first, it->second), wrote = true;
            text_written.erase(it->first);
            it = text_originals.erase(it);
            texts_generation++;
        }
        sentinels.clear();
        for (auto& [code, lib] : in_use)
            for (size_t i = 0; i < lib->size(); i++) sentinels.push_back((*lib)[i].texts.empty() ? nullptr : shown_text((*lib)[i].texts[0].key));
        applied_codes = codes, applied_libraries = libs;
        if (wrote) find_shown_texts();
    } else if (buttons) find_shown_texts();
    if (wrote) texts_written();
    int relocalized = relocalize_shown_texts();
    if (relocalized >= 0) texts_written(), texts_log("texts: %d shown texts localized again", relocalized);
}

struct Callout { const char* key; const char* before; const char* label; const char* after; const char* tone; };
inline const char POUNCE_TONE[] = "FF4D6D", TACKLE_TONE[] = "FFB000", SPIT_TONE[] = "B98CFF", SAVE_TONE[] = "38E1A0", KICK_TONE[] = "5AC8FA", KILL_TONE[] = "F2EDE4";
inline const Callout CALLOUTS[] = {
    {"HUDMessage_BTZDeath_Killer_Hunter_Highrage", "", "Pounced:", " %s", POUNCE_TONE},
    {"HUDMessage_BTZDeath_Observer_Hunter_Highrage", "%s ", "Pounced:", " %s", POUNCE_TONE},
    {"HUDMessage_BTZDeath_Victim_Hunter_Highrage", "%s ", "Pounced:", " You", POUNCE_TONE},
    {"BtzZombie_PounceHighRageKill_AwardReason", "", "Pounced", "", POUNCE_TONE},
    {"HUDMessage_BTZDeath_Killer_Hunter_Highrage_Explosion", "", "Pounce Blast:", " %s", POUNCE_TONE},
    {"HUDMessage_BTZDeath_Observer_Hunter_Highrage_Explosion", "%s ", "Pounce Blast:", " %s", POUNCE_TONE},
    {"HUDMessage_BTZDeath_Victim_Hunter_Highrage_Explosion", "%s ", "Pounce Blast:", " You", POUNCE_TONE},
    {"BtzZombie_PounceHighRageExplosionKill_AwardReason", "", "Pounce Blast", "", POUNCE_TONE},
    {"HUDMessage_BTZZombiePounceInterrupt_Attacker_SelfInterrupt", "", "Failed Pounce:", " %s", SAVE_TONE},
    {"HUDMessage_BTZZombiePounceInterrupt_Attacker_AdditionalInterrupt", "%s ", "Failed Pounce:", " %s", SAVE_TONE},
    {"HUDMessage_BTZZombiePounceInterrupt_Interrupter_AdditionalInterrupt", "%s ", "Failed Pounce:", " %s", SAVE_TONE},
    {"HUDMessage_BTZZombiePounceInterrupt_Observer_AdditionalInterrupt", "%s | %s ", "Failed Pounce:", " %s", SAVE_TONE},
    {"HUDMessage_BTZZombiePounceInterrupt_Observer_SelfInterrupt", "", "Failed Pounce:", " %s by %s", SAVE_TONE},
    {"HUDMessage_BTZZombiePounceInterrupt_Vicitm_AdditionalInterrupt", "%s | %s ", "Failed Pounce:", " You", SAVE_TONE},
    {"HUDMessage_BTZZombiePounceInterrupt_Victim_SelfInterrupt", "%s ", "Failed Pounce:", " You", SAVE_TONE},
    {"btz_pounce_interrupted", "", "Failed Pounce", "", SAVE_TONE},
    {"BtzHuman_PounceInterrupted_AwardReason", "", "Failed Pounce", "", SAVE_TONE},
    {"BtzZombie_PounceHighRageInterrupt_AwardReason", "", "Failed Pounce", "", SAVE_TONE},
    {"HUDMessage_BTZDeath_Killer_Hunter_Charge", "", "Tackled:", " %s", TACKLE_TONE},
    {"HUDMessage_BTZDeath_Observer_Hunter_Charge", "%s ", "Tackled:", " %s", TACKLE_TONE},
    {"HUDMessage_BTZDeath_Victim_Hunter_Charge", "%s ", "Tackled:", " You", TACKLE_TONE},
    {"BtzZombie_Charge_AwardReason", "", "Tackled", "", TACKLE_TONE},
    {"BtzZombie_ChargeSuccess_AwardReason", "", "Tackled", "", TACKLE_TONE},
    {"HUDMessage_BTZZombieChargeEvade_Attacker", "", "Failed Tackle:", " %s", SAVE_TONE},
    {"HUDMessage_BTZZombieChargeEvade_Observer", "", "Failed Tackle:", " %s by %s", SAVE_TONE},
    {"HUDMessage_BTZZombieChargeEvade_Victim", "%s ", "Failed Tackle:", " You", SAVE_TONE},
    {"BtzZombie_ChargeEvade_AwardReason", "", "Failed Tackle", "", SAVE_TONE},
    {"BtzHuman_ChargeEvade_AwardReason", "", "Failed Tackle", "", SAVE_TONE},
    {"HUDMessage_BTZDeath_Killer_Hunter_Groundpound", "", "Ground Pound:", " %s", TACKLE_TONE},
    {"HUDMessage_BTZDeath_Observer_Hunter_Groundpound", "%s ", "Ground Pound:", " %s", TACKLE_TONE},
    {"HUDMessage_BTZDeath_Victim_Hunter_Groundpound", "%s ", "Ground Pound:", " You", TACKLE_TONE},
    {"BtzZombie_GroundPoundHit_AwardReason", "", "Ground Pound", "", TACKLE_TONE},
    {"HUDMessage_BTZDeath_Killer_Hunter_Punch1", "", "Clawed:", " %s", TACKLE_TONE},
    {"HUDMessage_BTZDeath_Observer_Hunter_Punch1", "%s ", "Clawed:", " %s", TACKLE_TONE},
    {"HUDMessage_BTZDeath_Victim_Hunter_Punch1", "%s ", "Clawed:", " You", TACKLE_TONE},
    {"HUDMessage_BTZHordeDeath_Killer", "", "Horde Kill:", " %s", SPIT_TONE},
    {"HUDMessage_BTZHordeDeath_Observer", "%s ", "Horde Kill:", " %s", SPIT_TONE},
    {"HUDMessage_BTZHordeDeath_Victim", "%s ", "Horde Kill:", " You", SPIT_TONE},
    {"BtzZombie_HumanPlayerKilled_Horde_AwardReason", "", "Horde Kill", "", SPIT_TONE},
    {"HUDMessage_BTZZombieSpitHit_ControlTheHorde_Attacker", "", "Horde Hit:", " %s", SPIT_TONE},
    {"HUDMessage_BTZZombieSpitHit_ControlTheHorde_Observer", "", "Horde Hit:", " %s by %s", SPIT_TONE},
    {"HUDMessage_BTZZombieSpitHit_ControlTheHorde_Victim", "%s ", "Horde Hit:", " You", SPIT_TONE},
    {"BtzZombie_SpitHitControlTheHorde_AwardReason", "", "Horde Hit", "", SPIT_TONE},
    {"HUDMessage_BTZZombieSpitHit_LightDisable_Attacker", "", "UV Off:", " %s", SPIT_TONE},
    {"HUDMessage_BTZZombieSpitHit_LightDisable_Observer", "", "UV Off:", " %s by %s", SPIT_TONE},
    {"HUDMessage_BTZZombieSpitHit_LightDisable_Victim", "", "UV Off:", " You", SPIT_TONE},
    {"BtzZombie_SpitHitLightDisable_AwardReason", "", "UV Off", "", SPIT_TONE},
    {"BtzZombie_SpitHitCamo_AwardReason", "", "Sense Off", "", SPIT_TONE},
    {"HUDMessage_BTZDeath_Killer_toxic_spit", "", "Toxic:", " %s", SPIT_TONE},
    {"HUDMessage_BTZDeath_Observer_toxic_spit", "%s ", "Toxic:", " %s", SPIT_TONE},
    {"HUDMessage_BTZDeath_Victim_toxic_spit", "%s ", "Toxic:", " You", SPIT_TONE},
    {"BtzZombie_SpitHitToxic_AwardReason", "", "Toxic Hit", "", SPIT_TONE},
    {"HUDMessage_BTZDeath_Killer_Kick", "", "Kicked:", " %s", KICK_TONE},
    {"HUDMessage_BTZDeath_Observer_Kick", "%s ", "Kicked:", " %s", KICK_TONE},
    {"HUDMessage_BTZDeath_Victim_Kick", "%s ", "Kicked:", " You", KICK_TONE},
    {"HUDMessage_BTZDeath_Killer_Pvp_Human_Wrestling_Kick", "", "Dropkicked:", " %s", KICK_TONE},
    {"HUDMessage_BTZDeath_Observer_Pvp_Human_Wrestling_Kick", "%s ", "Dropkicked:", " %s", KICK_TONE},
    {"HUDMessage_BTZDeath_Victim_Pvp_Human_Wrestling_Kick", "%s ", "Dropkicked:", " You", KICK_TONE},
    {"BtzHuman_WrestlingKick_AwardReason", "", "Dropkick", "", KICK_TONE},
    {"BtzHuman_WrestlingKickKill_AwardReason", "", "Dropkick", "", KICK_TONE},
    {"HUDMessage_BTZDeath_Killer_Pvp_Human_Jump_Attack", "", "From Above:", " %s", KICK_TONE},
    {"HUDMessage_BTZDeath_Observer_Pvp_Human_Jump_Attack", "%s ", "From Above:", " %s", KICK_TONE},
    {"HUDMessage_BTZDeath_Victim_Pvp_Human_Jump_Attack", "%s ", "From Above:", " You", KICK_TONE},
    {"BtzHuman_JumpAttackKill_AwardReason", "", "From Above", "", KICK_TONE},
    {"HUDMessage_BTZJumpAttackDeath_Killer", "", "Drop Attack:", " %s", KICK_TONE},
    {"HUDMessage_BTZJumpAttackDeath_Observer", "%s ", "Drop Attack:", " %s", KICK_TONE},
    {"HUDMessage_BTZJumpAttackDeath_Victim", "%s ", "Drop Attack:", " You", KICK_TONE},
    {"BtzHuman_JumpAttack_AwardReason", "", "Drop Attack", "", KICK_TONE},
    {"HUDMessage_BTZDeath_Killer_Slide", "", "Tripped:", " %s", KICK_TONE},
    {"HUDMessage_BTZDeath_Observer_Slide", "%s ", "Tripped:", " %s", KICK_TONE},
    {"HUDMessage_BTZDeath_Victim_Slide", "%s ", "Tripped:", " You", KICK_TONE},
    {"HUDMessage_BTZDeath_Killer", "", "Killed:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer", "%s ", "Killed:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim", "%s ", "Killed:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_FinishedOff", "", "Finished:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_FinishedOff", "%s ", "Finished:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_FinishedOff", "%s ", "Finished:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_Headshot", "", "Headshot:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_Headshot", "%s ", "Headshot:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_Headshot", "%s ", "Headshot:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_Downed", "", "Downed:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_Downed", "%s ", "Downed:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_Downed", "%s ", "Downed:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_Spike", "", "Spiked:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_Spike", "%s ", "Spiked:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_Spike", "%s ", "Spiked:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_Cut", "", "Sliced:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_Cut", "%s ", "Sliced:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_Cut", "%s ", "Sliced:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_Blunt", "", "Bludgeoned:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_Blunt", "%s ", "Bludgeoned:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_Blunt", "%s ", "Bludgeoned:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_Bullet", "", "Shot:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_Bullet", "%s ", "Shot:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_Bullet", "%s ", "Shot:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_Arrow", "", "Bolt:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_Arrow", "%s ", "Bolt:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_Arrow", "%s ", "Bolt:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_Blast", "", "Blown Up:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_Blast", "%s ", "Blown Up:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_Blast", "%s ", "Blown Up:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_Fire", "", "Burned:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_Fire", "%s ", "Burned:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_Fire", "%s ", "Burned:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_Electric", "", "Shocked:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_Electric", "%s ", "Shocked:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_Electric", "%s ", "Shocked:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_Poison", "", "Poisoned:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_Poison", "%s ", "Poisoned:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_Poison", "%s ", "Poisoned:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_Toxic", "", "Poisoned:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_Toxic", "%s ", "Poisoned:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_Toxic", "%s ", "Poisoned:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_Cold", "", "Frozen:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_Cold", "%s ", "Frozen:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_Cold", "%s ", "Frozen:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_Punch1", "", "Punched:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_Punch1", "%s ", "Punched:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_Punch1", "%s ", "Punched:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_Ram", "", "Rammed:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_Ram", "%s ", "Rammed:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_Ram", "%s ", "Rammed:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_ThrownWeapon", "", "Thrown Weapon:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_ThrownWeapon", "%s ", "Thrown Weapon:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_ThrownWeapon", "%s ", "Thrown Weapon:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_Bleeding", "", "Bled:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_Bleeding", "%s ", "Bled:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_Bleeding", "%s ", "Bled:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_buggy_attack", "", "Smashed:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_buggy_attack", "%s ", "Smashed:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_buggy_attack", "%s ", "Smashed:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_Buggy_Ram", "", "Run Over:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_Buggy_Ram", "%s ", "Run Over:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_Buggy_Ram", "%s ", "Run Over:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_Buggy_Knock_Off", "", "Knocked Off:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_Buggy_Knock_Off", "%s ", "Knocked Off:", " %s", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_Buggy_Knock_Off", "%s ", "Knocked Off:", " You", KILL_TONE},
    {"HUDMessage_BTZDeath_Killer_Hunter_Self_Destruct", "", "Self Destruct:", " %s", POUNCE_TONE},
    {"HUDMessage_BTZDeath_Observer_Hunter_Self_Destruct", "%s ", "Self Destruct:", " %s", POUNCE_TONE},
    {"HUDMessage_BTZDeath_Victim_Hunter_Self_Destruct", "%s ", "Self Destruct:", " You", POUNCE_TONE},
    {"HUDMessage_BTZDeath_Killer_Bled_Out", "%s ", "Bled Out", "", KILL_TONE},
    {"HUDMessage_BTZDeath_Observer_Bled_Out", "%s ", "Bled Out", "", KILL_TONE},
    {"HUDMessage_BTZDeath_Victim_Bled_Out", "", "Bled Out", "", KILL_TONE},
    {"BtzHuman_ZombiePlayerKilled_AwardReason", "", "Hunter Down", "", SAVE_TONE},
    {"HUDMessage_BTZHiveDestroyed_Attacker", "", "Nest Down", "", SAVE_TONE},
    {"HUDMessage_BTZHiveDestroyed_Observer", "%s ", "Nest Down", "", SAVE_TONE},
    {"BtzHuman_HiveDestroyed_AwardReason", "", "Nest Down", "", SAVE_TONE},
};


inline std::string colored(const std::string& text, const std::string& tone) {
    return COLOR_OPEN + (!tone.empty() && tone[0] == '#' ? tone.substr(1) : tone) + ")" + text + COLOR_RESET;
}

inline std::string callout_text(const Callout& c, bool tinted) { return std::string(c.before) + (tinted ? colored(c.label, c.tone) : std::string(c.label)) + c.after; }

inline size_t color_sequence(const std::string& text, size_t at) {
    if (text.compare(at, strlen(COLOR_OPEN), COLOR_OPEN)) return 0;
    size_t end = text.find(')', at);
    return end == std::string::npos ? 0 : end - at + 1;
}

inline std::string without_colors(const std::string& text) {
    std::string out;
    for (size_t i = 0; i < text.size();) {
        size_t n = color_sequence(text, i);
        if (n) i += n;
        else out += text[i++];
    }
    return out;
}


inline const char* BUILTIN_CALLOUT_SETS[] = {"Callouts", "Colored callouts"};

inline int builtin_callout_set(const std::string& name) {
    for (int i = 0; i < (int)(sizeof BUILTIN_CALLOUT_SETS / sizeof BUILTIN_CALLOUT_SETS[0]); i++)
        if (name == BUILTIN_CALLOUT_SETS[i]) return i;
    return -1;
}

inline config::CalloutTexts stock_callouts(int builtin) {
    config::CalloutTexts out;
    for (auto& c : CALLOUTS) out[c.key] = callout_text(c, builtin == 1);
    return out;
}

inline config::CalloutTexts callout_set(const std::string& name) {
    config::CalloutTexts out;
    if (config::load_callout_set(name, out)) return out;
    int builtin = builtin_callout_set(name);
    return builtin < 0 ? out : stock_callouts(builtin);
}

inline std::vector<std::string> callout_set_names() {
    std::vector<std::string> out(std::begin(BUILTIN_CALLOUT_SETS), std::end(BUILTIN_CALLOUT_SETS));
    for (auto& name : config::list_callout_sets())
        if (builtin_callout_set(name) < 0) out.push_back(name);
    return out;
}

inline int callouts_used(const std::map<std::string, std::string>& texts, const config::CalloutTexts& set) {
    int n = 0;
    for (auto& [key, text] : set) {
        auto it = texts.find(key);
        n += it != texts.end() && it->second == text;
    }
    return n;
}

struct TextRow { std::string key, shown, english, haystack; int kind; };
struct TextRows { std::vector<TextRow> rows; std::unordered_map<std::string, size_t> index; };
inline std::mutex rows_mx;
inline std::shared_ptr<const TextRows> text_rows;
inline unsigned rows_generation = ~0u;
inline DWORD rows_at = 0;
inline std::atomic<DWORD> rows_wanted_at{0};
const DWORD ROWS_REFRESH_MS = 10000, ROWS_WANTED_MS = 2000;

inline std::string lowered(std::string s) {
    for (auto& ch : s) ch = (char)tolower((unsigned char)ch);
    return s;
}

inline std::shared_ptr<const TextRows> rows() {
    rows_wanted_at = GetTickCount();
    std::lock_guard<std::mutex> l(rows_mx);
    return text_rows;
}

inline void keep_text_rows() {
    if (GetTickCount() - rows_wanted_at > ROWS_WANTED_MS) return;
    auto english = library("En");
    bool live = texts_ready();
    if (!english || (rows_generation == texts_generation && GetTickCount() - rows_at < ROWS_REFRESH_MS)) return;
    auto built = std::make_shared<TextRows>();
    for (auto& file : *english)
        for (auto& t : file.texts) {
            if (!built->index.emplace(t.key, built->rows.size()).second) continue;
            const wchar_t* shown = live ? shown_text(t.key) : nullptr;
            std::string english_text = utf8(t.text.c_str()), shown_now = shown ? utf8(shown) : english_text;
            built->rows.push_back({t.key, shown_now, english_text, lowered(t.key + "\n" + shown_now + "\n" + english_text), t.kind});
        }
    std::lock_guard<std::mutex> l(rows_mx);
    text_rows = built;
    rows_generation = texts_generation, rows_at = GetTickCount();
}

}
