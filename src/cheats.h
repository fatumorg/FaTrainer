#pragma once
#include <array>
#include <atomic>
#include <deque>
#include <map>
#include <random>
#include <utility>
#include <cstdio>
#include <set>
#include "config.h"
#include "game.h"
#include "input.h"
#include "skills.h"
#include "visuals.h"

namespace cheats {

using visuals::VarFloatFn;
using visuals::VarVec3Fn;
using visuals::SLOT_VAR_FLOAT;
using visuals::SLOT_VAR_VEC3;
using visuals::var_vtable;
using visuals::original_var_float;
using visuals::apply_uv_light;
using visuals::uv_originals;

using game::g;
using game::rd;
using game::rdv;
using game::wr;
using game::wr_bytes;

const int LOCAL_PLAYER = 0x780, PARAM_CONTAINER = 0xe58, PARAM_TABLE = 0xd0, PARAM_VALUE = 8;
const int HEALTH_OBJECT = 0x8f8, STAMINA_OBJECTS[] = {0x1340, 0x1348};
const int STAMINA_CURRENT = 0x10, STAMINA_FULL = 0x14;
const int ROPE_ENERGY = 0x40, ROPE_DEPLETED = 0x44;
const int REPL_OWNED = 0x28;
const int PARAM_SLOTS = 1100, CACHED_VALUE = 8, CACHED_FLAGS = 0x18, CACHED_VERSION = -8, PARAM_PROVIDER = 0x9c0;
const uint8_t TREE_SURVIVOR = 3, TREE_LEGEND = 5;
const int OVERFLOW_TREE_IMM = 0x15, TREE_FLAG_IMM = 0x10;
const int SKILL_TREES = 0x40, TREE_RECORD = 0x20, TREE_XP = 8, TREE_LEVEL_START = 0xc, TREE_SPAN = 0x10, TREE_LEVEL = 0x14, TREE_MAX = 0x16;
const int MODULE_OWNER = 0x40, MODULE_HEALTH = 0x78;
const int SLOT_IS_IMMORTAL = 3, SLOT_SET_HEALTH = 4, HEALTH_VALUE = 0x964, SLOT_REFILL = 5, SLOT_HEALTH = 199, SLOT_MAX_HEALTH = 41, SLOT_MODULE_UPDATE = 245;
const int UV_CHARGE = 0x50, UV_EXHAUSTED = 0x55;
const int GAME_PROFILE = 0x540, PROFILE_PLAYER = 0x48, PROFILE_RANK_HUMAN = 0x2d98, PROFILE_RANK_ZOMBIE = 0x2dd0, PLAYER_RANK_HUMAN = 0x74c, PLAYER_RANK_ZOMBIE = 0x750;
const int PRISON_START_TIME = 0x44, PRISON_END_TIME = 0x48, PRISON_REWARD_TIER = 0x4c, PRISON_STATE = 0x54;
const int SLOT_FLOAT_FIELD_EDITOR = 34, SLOT_PHYSICS_POSITION = 52, SLOT_KILL = 295;
const float KILL_RADIUS = 80.0f;
const int COPIED_SLOTS = 64;
const float ONE_HIT_HEALTH = 1.0f;
inline const char GRAB_FILTER_CODE[] =
    "48 89 5C 24 08 57 48 83 EC 20 48 8B DA 48 85 D2 0F 84 ? ? ? ? 48 8B 02 48 8B CA FF 90 78 08 00 00 84 C0 75 10 48 8B 03 48 8B CB FF 90 20 01 00 00 84 C0 75 72";
inline const uint8_t SPOT_DISTANCE_CLAMP[4] = {0xF3, 0x0F, 0x5F, 0xD3}, SPOT_DISTANCE_ZERO[4] = {0x0F, 0x57, 0xD2, 0x90};

struct Cheat {
    const char* key;
    const char* label;
    const char* hint;
    std::vector<std::pair<const char*, float>> numbers;
    std::vector<const char*> switches;
    std::atomic<bool> on{false};
};

inline const char* SPIT_REGEN[] = {"ZombieSpitControlTheHordeAmmoRegenTime", "ZombieSpitLightDisableAmmoRegenTime",
                                   "ZombieSpitDefensiveSmokeAmmoRegenTime"};

inline Cheat CHEATS[] = {
    {"god", "God mode", "You take no damage from anything.", {}, {}},
    {"stamina", "Infinite stamina", "Sprint, climb and fight without getting tired.", {}, {"InfiniteStamina"}},
    {"hook", "Infinite grappling hook", "The hook recharges instantly, also in the air.",
     {{"RopeEnergyRegenTime", 0.01f}}, {"CanUseHook", "ThrowHookCanUseInAir"}},
    {"uv", "Infinite UV flashlight", "The UV light never drains.", {{"FlashlightDrainMul", 0}, {"FlashlightRechargeSpeed", 1000}}, {}},
    {"one_hit", "One hit kill", "Zombies and humans drop to 1 health. Works when you are the host.", {}, {}},
    {"ammo", "Infinite ammo", "Magazines never empty and reserve ammo stays full, arrows and crossbow bolts too.", {}, {}},
    {"supplies", "Infinite consumables", "Medkits, throwables and crafting materials never run out.", {}, {}},
    {"item_dupe", "Item Dupe", "Whatever you drop also stays in your backpack as an exact copy, part of a stack too. Only drops count, not selling, storing or using.", {}, {}},
    {"last_wish", "Always 1 bullet for Last Wish", "The Last Wish revolver always has exactly one round loaded, so every shot is its explosive last round.", {}, {}},
    {"lockpick", "Instant lockpicking", "Every pick position opens the lock and lockpicks never break.", {}, {}},
    {"durability", "Unbreakable weapons", "Melee weapons stop losing durability when you hit things.",
     {{"BluntWpnDurabilityLoss", 0}, {"CutWpnDurabilityLoss", 0}}, {}},
    {"no_fall", "No fall damage", "Land safely from any height.", {{"FallDamageReduction", 1}, {"FallHeightMedium", 9999}, {"FallHeightHigh", 9999}},
     {"FallDampingEnabled", "AutomaticFallDamping"}},
    {"no_reload", "No reload", "999 round magazines and instant reloads, crossbows too. Best together with infinite ammo.",
     {{"FirearmsPistolReloadTimeMul", 0.05f}, {"FirearmsRevolverReloadTimeMul", 0.05f}, {"FirearmsRifleReloadTimeMul", 0.05f},
      {"FirearmsShotgunReloadTimeMul", 0.05f}, {"FirearmsHeavyReloadTimeMul", 0.05f}},
     {"FastRevolverReload"}},
    {"z_energy", "Infinite hunter energy", "Fitness and stamina never drain, UV light cannot exhaust you.", {},
     {"InfiniteFitness", "InfiniteStamina"}},
    {"z_cooldowns", "No ability cooldowns", "Tendril, camouflage and ground pound are always ready.",
     {{"TDCooldown", 0}, {"CamouflageCooldown", 0}, {"ZombieGroundPoundCooldown", 0}, {"ChargeLightCooldown", 0}},
     {}},
    {"z_spits", "Infinite spits", "Every spit type recharges instantly.", {}, {}},
    {"z_pound_hits", "Sure-hit ground pound", "Hits every survivor in range, even when a step or uneven ground would make it miss.",
     {}, {}},
    {"bozak_pause", "Pause trial timers", "The trial timers stand still.", {}, {}},
    {"prison_pause", "Pause prison timers", "The run timer and the reward room countdown stand still. Works when you are the host.", {}, {}},
    {"z_camo", "Long camouflage", "Camouflage lasts ten minutes and you can run and attack while hidden.",
     {{"CamouflageDuration", 600}}, {"CamouflageEnabled", "CamouflageCanRun", "CamouflageCanAttack"}},
    {"evade_tackle", "Evade tackles", "Dodges the hunter's tackle, or with Lock it never lands.", {}, {}},
    {"evade_pounce", "Evade pounces", "Turns to the hunter and switches your UV light on as the hunter pounces (presses T, the flashlight key), or with Lock it never lands.", {}, {}},
    {"evade_pound", "Evade ground pounds", "Dodges the ground pound, or with Lock it never hits you.", {}, {}},
    {"evade_spit", "Evade spits", "Dodges spit that would hit you, or with Lock it never does.", {}, {}},
    {"auto_flare", "Auto UV flare", "Drops a UV flare at your feet when a UV Suppressor turns your UV light off. Presses the throw key set on the Aimbot page.",
     {}, {}},
    {"unspikeable", "Unspikeable", "Kicks, tackles and ground pounds cannot kill you on spikes. The other players still see you stuck on the spikes until you die.", {}, {}},
    {"auto_kill", "Auto-Kill loop", "Kills your target again every time it respawns.", {}, {}},
    {"undropkickable", "Undropkickable", "Survivors' dropkicks do not hit you.", {}, {}},
    {"no_dfa", "No death from above", "Survivors cannot kill you from above.", {}, {}},
    {"unevadeable", "Unevadeable tackles", "A survivor who dodges your tackle is tackled again at once.", {}, {}},
    {"silent_aim", "Firearm aimbot", "Aims your guns, bows and crossbows at the enemies picked on the Aimbot page.", {}, {}},
    {"spit_aim", "Spit aimbot", "Aims your Night Hunter spits at survivors.", {}, {}},
    {"throw_aim", "Throw aimbot", "Aims the weapons, grenades, stars and other items you throw at the enemies picked on the Aimbot page.", {}, {}},
    {"crossbow_swap", "Auto-switch crossbows", "After each shot it swaps your crossbow for another one from your slots or backpack, a loaded one first.", {}, {}},
    {"boomerang", "Boomerang weapons", "Weapons, stars and axes you throw fly back to you after the hit, and a weapon goes back into its slot.", {}, {}},
    {"anti_afk", "Anti-AFK", "Be The Zombie matches you host no longer end with Humans were inactive, however long the humans idle.", {}, {}},
    {"nests_loop", "Auto-Destroy Nests loop", "Keeps destroying the Night Hunter's nests, one every half second, until none is left.", {}, {}},
    {"one_hit_hunter", "One hit kill on the Night Hunter", "The Night Hunter drops to 1 health in your game, so your next hit kills him. Does not work in a real match.",
     {}, {}},
};

enum Group { G_GEAR, G_MOVEMENT, G_PROGRESS, G_ZOMBIE, G_HUMAN, G_SURVIVAL, G_HUNTER, G_WEAPONS, G_SPIKES };

struct ScriptVar { const char* name; float at_max; };

inline const char* THROWABLE_KINDS[] = {"flare", "grenade", "decoy", "molotov", "throwing_star", "magic_wand", "injector", "mine"};
const int BTZ_TEAM_SIZES = 4;
const float RECHARGE_AT_MAX = 0.1f;

inline std::vector<ScriptVar> throwable_recharge_vars() {
    static std::deque<std::string> names;
    std::vector<ScriptVar> out;
    auto add = [&](const std::string& name, float at_max) { names.push_back(name), out.push_back({names.back().c_str(), at_max}); };
    for (const char* kind : THROWABLE_KINDS) {
        std::string at = std::string("f_") + kind + "_throw_";
        add(at + "recharge_time", RECHARGE_AT_MAX), add(at + "recharge_time_drained", RECHARGE_AT_MAX);
        add(at + "recharge_delay", 0), add(at + "recharge_delay_drained", 0), add(at + "use_amount", 0);
        for (int team = 1; team <= BTZ_TEAM_SIZES; team++) {
            std::string humans = "_btz_" + std::to_string(team) + "_human";
            add(at + "use_amount" + humans, 0), add(at + "recharge_time_drained" + humans, RECHARGE_AT_MAX);
        }
    }
    return out;
}

struct Tweak {
    const char* key;
    const char* label;
    const char* hint;
    Group group;
    std::vector<const char*> params;
    std::vector<ScriptVar> vars = {};
    float max = 10.0f;
    std::atomic<float> factor{1.0f};
};

inline Tweak TWEAKS[] = {
    {"uv_slow", "Slow down UV flashlight", "The UV light uses its charge slower. x10 lasts ten times longer. Infinite UV flashlight overrides it.", G_GEAR, {}, {},
     20.0f},
    {"speed", "Movement speed", "Walk, sprint and wall run faster.", G_MOVEMENT,
     {"MoveSprintSpeed", "MoveForwardMaxSpeed", "MoveStrafeMaxSpeed", "MoveBackwardMaxSpeed", "WallrunSpeed"}, {}, 3.0f},
    {"jump", "Jump height", "Jump higher.", G_MOVEMENT, {"JumpMaxHeight", "JumpMinHeight"}, {}, 4.0f},
    {"xp", "XP gain", "Experience in every skill tree, Survivor and Night Hunter included. The game shows the boosted amount.", G_PROGRESS, {}},
    {"damage_taken", "Take less damage", "Damage you take is divided by this, as a survivor and as the Night Hunter. God mode overrides it.", G_SURVIVAL, {}},
    {"z_uv", "Less UV damage", "The UV flashlights and UV lamps hurt you slower. At Max they do not hurt you at all.", G_HUNTER, {},
     {{"f_btz_flashlight_health_damage_per_second_min", 0}, {"f_btz_flashlight_health_damage_per_second_max", 0},
      {"f_btz_zombie_world_light_damage_percent", 0}, {"f_btz_zombie_world_light_damage_percent_hub", 0}}},
    {"z_pounce", "Pounce", "At Max you pounce survivors 40 m away when you aim at them. Also grows the pounce slam blast.",
     G_ZOMBIE, {"ZombiePounceHighRageExplosionRange"},
     {{"f_btz_zombie_grab_range", 40}, {"f_btz_zombie_grab_range_velocity_factor", 1}}},
    {"z_pound", "Ground pound", "Reach of the ground pound and the aerial ground pound, and how far above or below you a survivor can stand and still get hit (normally 2 m).",
     G_ZOMBIE, {"ZombieGroundPoundRange", "GroundPoundRangeMul"}, {{"f_btz_zombie_groundpound_damage_height", 8}}},
    {"z_tackle", "Tackle", "How far away the charge tackle still connects. Normally 5 m.", G_ZOMBIE, {"ZombieChargeAttackRange"}},
    {"z_claws", "Claws", "Reach of your claw swipes. The game still aims at the survivor nearest to you.", G_ZOMBIE, {"RangeMeleeMul"}},
    {"z_spit", "Spit hit radius", "How far from a survivor your spit can land and still hit him (normally 5 m). Works when you are the host.",
     G_ZOMBIE, {}, {}, 6.0f},
    {"h_recharge", "Throwable recharge", "How fast UV flares, injectors, grenades, molotovs, throwing stars and mines come back in Be The Zombie. At Max they are back right away and a throw uses none of the charge.",
     G_HUMAN, {}, throwable_recharge_vars()},
    {"h_dfa", "Death from above range", "How far away the hunter can be when you start it. At Max, 12 m. Also grows the landing shockwave.",
     G_HUMAN, {"JumpAttackRange", "JumpAttackShockwaveRadius"}, {{"f_btz_jump_attack_range", 12}, {"f_btz_jump_attack_range_velocity_factor", 0.5f}}},
    {"h_dfa_pull", "Death from above pull", "How far off target you can start it; the attack pulls you onto the hunter. At Max he can be beside or behind you.",
     G_HUMAN, {}, {{"f_btz_jump_attack_angle_max", 180}, {"f_btz_pvp_grab_above_angle_threshold", 90}, {"f_btz_pvp_grab_below_angle_threshold", -90}}},
    {"h_dfa_height", "Death from above height", "How fast you must already be falling to start it. Normally only after a long drop; at Max a normal jump is enough.",
     G_HUMAN, {}},
    {"h_dropkick", "Dropkick range", "At Max you dropkick the hunter from 12 m away.", G_HUMAN,
     {"AirKickRangeMul"}, {{"f_btz_wrestling_kick_range", 12}, {"f_btz_wrestling_kick_range_velocity_factor", 0.5f}}},
    {"h_dropkick_angle", "Dropkick angle", "How far to your side the hunter can be. At Max he can be behind you.", G_HUMAN, {},
     {{"f_btz_wrestling_kick_angle_max", 180}}},
    {"h_dropkick_height", "Dropkick height", "How far below or above you the hunter can be. Death from above pull widens the same limit; the larger one wins.",
     G_HUMAN, {}, {{"f_btz_pvp_grab_above_angle_threshold", 90}, {"f_btz_pvp_grab_below_angle_threshold", -90}}},
    {"h_kicks", "Other kicks & ground pound", "Wrestling kick and ground pound reach.", G_HUMAN, {"WrestlingKickRangeMul", "GroundPoundRangeMul"}},
    {"h_melee", "Melee reach", "How far every melee weapon reaches (its damage range).", G_HUMAN, {}},
    {"spike_range", "Spike range", "Spike traps farther from where your kick, tackle or ground pound throws someone still impale him, and he flies onto them faster. At Max, three times as far and fast, and 6 m off the path.",
     G_SPIKES, {}},
    {"spike_angle", "Spike angle", "Spike traps beside the throw also catch: the throw turns onto the nearest one. At Max a trap in any direction, behind you too.",
     G_SPIKES, {}},
    {"flare_speed", "UV flare throw speed", "How fast you throw the UV flare. Other throwables stay the same.", G_WEAPONS, {}, {}, 5.0f},
    {"melee_speed", "Melee speed", "How fast your arms move while you hold a melee weapon, swings and two-handed weapons too.", G_WEAPONS, {}, {}, 5.0f},
};

inline Tweak* find_tweak(const std::string& key) {
    for (auto& t : TWEAKS)
        if (key == t.key) return &t;
    return nullptr;
}

inline std::map<std::string, float> before_max;

inline float toggle_max(Tweak& t) {
    float now = t.factor;
    if (now < t.max) before_max[t.key] = now, t.factor = t.max;
    else {
        auto it = before_max.find(t.key);
        t.factor = it == before_max.end() ? 1.0f : it->second;
    }
    return t.factor;
}

inline float next_level(float now, float on, float off) { return fabsf(now - on) < 1e-3f ? off : on; }

inline std::string tweak_text(const Tweak& t, float v) {
    char b[32];
    if (v == 1.0f) snprintf(b, sizeof b, "Normal");
    else if (v >= t.max) snprintf(b, sizeof b, "Max");
    else if (!t.vars.empty() || t.group == G_SPIKES) snprintf(b, sizeof b, "%.0f%%", (v - 1.0f) / (t.max - 1.0f) * 100);
    else snprintf(b, sizeof b, "x%.1f", v);
    return b;
}

struct Tree { int type; const char* name; };
inline const char* SKILL_POINT_PARAMS[8] = {"SkillPointsPrestigeLevel0", "SkillPointsRunner", "SkillPointsFighter", "SkillPointsStatus",
                                            "SkillPointsReputation", "SkillPointsLegend", "SkillPointsDriver", "SkillPointsHellraid"};
inline std::atomic<int> extra_skill_points[8] = {};
inline const Tree TREES[] = {{3, "Survivor"}, {1, "Agility"}, {2, "Power"}, {5, "Legend"}, {6, "Driver"}, {7, "Hellraid"}, {4, "Reputation"}, {0, "Night Hunter"}};

inline Cheat* find(const std::string& key) {
    for (auto& c : CHEATS)
        if (key == c.key) return &c;
    return nullptr;
}
inline bool is_on(const char* key) { return find(key) && find(key)->on; }

inline uintptr_t player = 0;
enum Side { SIDE_PENDING, SIDE_UNKNOWN, SIDE_SURVIVOR, SIDE_HUNTER };
inline std::atomic<int> side{SIDE_PENDING};
inline DWORD side_settle_ms = 5000;
inline const char* SIDE_NAMES[] = {"pending", "unknown", "survivor", "night hunter"};
inline uintptr_t dfa_fall_speed = 0;
inline float dfa_fall_original = NAN;
const float DFA_FALL_SPEED_AT_MAX = 0.5f;
inline uintptr_t local_player_root = 0, params_root = 0, unlimited_ammo_flag = 0, set_level_fn = 0, level_from_xp_fn = 0, cache_get_fn = 0, grab_filter_fn = 0, melee_reach_fn = 0, survivor_raise_check = 0, survivor_overflow_tree = 0, survivor_tree_flag = 0, lockpick_patch = 0, forced_damage_jump = 0, pound_exposure_check = 0, profile_root = 0;
inline uintptr_t vt_param_float = 0, vt_player_float = 0, vt_param_bool = 0, vt_player_bool = 0, var_root = 0, xp_award_site = 0;
inline uintptr_t skill_manager = 0, add_skill_fn = 0, remove_skill_fn = 0;
inline std::map<std::string, int> param_ids;
inline uintptr_t immortal_vtable[COPIED_SLOTS + 1];
inline uintptr_t original_vtable = 0;
inline float best_stamina[2] = {};
inline std::mutex modules_mx;
inline std::vector<uintptr_t> enemy_modules;
inline std::map<uintptr_t, bool> nest_modules;
inline uintptr_t vt_nest_logic = 0;
inline const char* THROWABLE_CLASSES[] = {"ThrowableObject", "ThrowableLiquid", "Grenade"};
const int THROWABLES = 3;
inline uintptr_t vt_throwable[THROWABLES] = {};
inline int throwable_control[THROWABLES] = {-1, -1, -1};
const int AI_FIELDS = 0x2000;
inline std::map<uintptr_t, int> stack_floor;
inline std::map<uintptr_t, float> condition_floor;
const int ITEM_CONDITION = 0x44;
struct Saved { std::vector<uint8_t> original, written; };
inline std::map<uintptr_t, Saved> saved_bytes;
using CacheGetFn = uintptr_t (*)(uintptr_t, int);
inline CacheGetFn cache_get_original = nullptr;
struct CachedParam { std::atomic<uint8_t> kind{0}; std::atomic<bool> stale{false}; std::atomic<float> value{0}; std::atomic<uint32_t> reads{0}; };
enum { CACHED_NONE, CACHED_FLOAT, CACHED_SWITCH };
inline CachedParam cached[PARAM_SLOTS];
inline std::mutex cached_mx;
inline std::map<int, std::set<uintptr_t>> overridden_providers;
inline std::atomic<uintptr_t> player_provider{0};
inline std::vector<uintptr_t> saved_containers;

inline bool in_game_module(uintptr_t p) {
    for (auto& s : game::sections(g.base))
        if (p >= s.start && p < s.end) return true;
    return false;
}

inline uintptr_t slot(uintptr_t object, int index) { return rdv<uintptr_t>(rdv<uintptr_t>(object) + index * 8); }

inline int float_getter_offset(uintptr_t fn) {
    uint8_t b[9];
    if (!rd(fn, b, sizeof b) || b[0] != 0xF3 || b[1] != 0x0F || b[2] != 0x10 || b[3] != 0x81 || b[8] != 0xC3) return -1;
    int32_t off;
    memcpy(&off, b + 4, 4);
    return off;
}

inline void read_param_names() {
    auto secs = game::sections(g.base);
    auto* text = game::section_named(secs, ".text");
    auto* rdata = game::section_named(secs, ".rdata");
    if (!text || !rdata) return;
    const char needle[] = "\0MaxStamina";
    auto hit = std::search((const char*)rdata->start, (const char*)rdata->end, needle, needle + sizeof needle);
    if (hit == (const char*)rdata->end) return;
    uintptr_t name = (uintptr_t)hit + 1;
    auto jump_target = [&](uintptr_t c) -> uintptr_t {
        const uint8_t* b = (const uint8_t*)c;
        if (b[7] == 0xE9) return game::rip_target(c + 7, 1, 5);
        if (b[7] == 0xEB) return c + 9 + (int8_t)b[8];
        return 0;
    };
    auto is_case = [&](uintptr_t c, uintptr_t common) {
        const uint8_t* b = (const uint8_t*)c;
        return c >= text->start && c + 12 <= text->end && b[0] == 0x48 && b[1] == 0x8D && b[2] == 0x15 && jump_target(c) &&
               (!common || jump_target(c) == common);
    };
    uintptr_t case_at = 0, common = 0;
    for (uintptr_t p = text->start; p + 12 <= text->end && !case_at; p++)
        if (is_case(p, 0) && game::rip_target(p, 3, 7) == name) case_at = p, common = jump_target(p);
    if (!case_at) return;
    uint32_t rva = (uint32_t)(case_at - g.base);
    uintptr_t at = 0;
    for (uintptr_t p = text->start & ~(uintptr_t)3; p + 4 <= text->end && !at; p += 4)
        if (*(const uint32_t*)p == rva) at = p;
    if (!at) return;
    auto entry = [&](uintptr_t p) { return g.base + *(const uint32_t*)p; };
    auto in_table = [&](uintptr_t p) { return p >= text->start && p + 4 <= text->end && entry(p) + 0x10000 > common && entry(p) < common + 0x10000; };
    uintptr_t start = at;
    while (in_table(start - 4)) start -= 4;
    for (uintptr_t p = start; in_table(p); p += 4)
        if (is_case(entry(p), common)) param_ids[(const char*)game::rip_target(entry(p), 3, 7)] = (int)((p - start) / 4);
}

inline uintptr_t vt_melee_desc = 0, vt_melee_controller = 0, vt_throw_controller = 0, vt_light_disable = 0;
inline uintptr_t locations_root = 0, vt_quest_goals = 0, vt_quest = 0;
const char LOCATIONS_CODE[] = "8B D7 48 8B CE E8 ? ? ? ? E8 ? ? ? ? 48 8B D8 8B 48 08 8B 40 0C FF C1 3B C8";
const int LOCATIONS_GETTER_CALL = 10;

struct CachedVar { const char* name; float at_max; uintptr_t value = 0, guard = 0; float original = NAN; };
inline CachedVar SPIKE_VARS[] = {{"f_btz_pvpgrab_spikes_distance_to_path_max_min", 6}, {"f_btz_pvpgrab_spikes_extra_raytrace_radius", 3},
                                 {"f_btz_pvpgrab_spikes_interrupt_search_distance_xz", 12}};
const int GUARD_UNSET = 0, GUARD_BUSY = -1, CACHE_STORE_WITHIN = 0x200, CACHE_GUARD_WITHIN = 0x40;

inline uintptr_t find_string(uintptr_t base, const char* text) {
    auto secs = game::sections(base);
    auto* rdata = game::section_named(secs, ".rdata");
    if (!rdata) return 0;
    const char* b = (const char*)rdata->start;
    size_t n = rdata->end - rdata->start, len = strlen(text) + 1;
    for (size_t i = 0; i + len <= n; i++)
        if (!memcmp(b + i, text, len) && (i == 0 || !b[i - 1])) return rdata->start + i;
    return 0;
}

inline uintptr_t lea_of(uintptr_t base, uintptr_t target) {
    auto secs = game::sections(base);
    auto* text = game::section_named(secs, ".text");
    if (!text || !target) return 0;
    const uint8_t* b = (const uint8_t*)text->start;
    for (size_t i = 0; i + 7 <= (size_t)(text->end - text->start); i++)
        if ((b[i] == 0x48 || b[i] == 0x4C) && b[i + 1] == 0x8D && (b[i + 2] & 0xC7) == 0x05 && game::rip_target(text->start + i, 3, 7) == target)
            return text->start + i;
    return 0;
}

inline bool locate_cached_var(uintptr_t base, CachedVar& v) {
    uintptr_t lea = lea_of(base, find_string(base, v.name));
    if (!lea) return false;
    for (uintptr_t p = lea; p > lea - CACHE_GUARD_WITHIN && !v.guard; p--)
        if (rdv<uint16_t>(p) == 0x3D83 && rdv<uint8_t>(p + 6) == 0xFF) v.guard = game::rip_target(p, 2, 7);
    for (uintptr_t p = lea - CACHE_STORE_WITHIN; v.guard && p < lea + CACHE_STORE_WITHIN && !v.value; p++)
        if (rdv<uint32_t>(p) == 0x05110FF3 && game::rip_target(p, 4, 8) == v.guard + 4) v.value = v.guard + 4;
    return v.value && v.guard;
}

inline void apply_cached_vars(CachedVar* vars, size_t n, float strength) {
    for (size_t i = 0; i < n; i++) {
        CachedVar& v = vars[i];
        int guard = rdv<int>(v.guard, GUARD_UNSET);
        if (!v.value || guard == GUARD_UNSET || guard == GUARD_BUSY) continue;
        if (strength > 0) {
            if (std::isnan(v.original)) v.original = rdv<float>(v.value, NAN);
            float want = v.original + (v.at_max - v.original) * strength;
            if (std::isfinite(want) && rdv<float>(v.value) != want) wr<float>(v.value, want);
        } else if (!std::isnan(v.original)) {
            wr<float>(v.value, v.original);
            v.original = NAN;
        }
    }
}

inline void locate(uintptr_t base) {
    vt_melee_desc = game::find_vtable(base, "ItemDescMelee");
    vt_melee_controller = game::find_vtable(base, "WeaponMeleeController");
    vt_throw_controller = game::find_vtable(base, "WeaponThrowController");
    vt_light_disable = game::find_vtable(base, "PlayerLightDisableModule");
    if (auto hits = game::find_code(base, "48 8B 05 ? ? ? ? 48 85 C0 74 ? 48 8B 88 80 07 00 00"); !hits.empty())
        local_player_root = game::rip_target(hits[0], 3, 7);
    if (auto hits = game::find_code(base, "48 8B 05 ? ? ? ? 74 07 48 8B ? 58 0E 00 00"); !hits.empty())
        params_root = game::rip_target(hits[0], 3, 7);
    if (auto hits = game::find_code(base, "E8 ? ? ? ? 40 38 B8 B1 15 00 00"); !hits.empty()) {
        uintptr_t getter = game::rip_target(hits[0], 1, 5);
        for (uintptr_t p = getter; p < getter + 0x60; p++)
            if (!memcmp((const void*)p, "\x48\x8D\x05", 3) && !memcmp((const void*)(p + 7), "\x48\x83\xC4\x28\xC3", 5)) {
                unlimited_ammo_flag = game::rip_target(p, 3, 7) + rdv<int32_t>(hits[0] + 8);
                break;
            }
    }
    if (auto hits = game::find_code(base, "48 89 5C 24 18 48 89 74 24 20 57 48 83 EC 20 49 63 F0 48 8B D9 48 8B 49 40 48 8B FE 48 C1 E7 05 44 0F BF C2");
        !hits.empty())
        set_level_fn = hits[0];
    if (auto hits = game::find_code(base, "40 55 56 41 57 48 83 EC 50 48 8B 41 40 48 8B F1 4C 63 FA 49 8B EF 48 C1 E5 05 66 83 7C 28 14 00");
        !hits.empty())
        level_from_xp_fn = hits[0];
    if (auto hits = game::find_code(base, "8B ? C0 09 00 00 BA ? ? ? ? E8"); !hits.empty()) cache_get_fn = game::rip_target(hits[0] + 11, 1, 5);
    if (auto hits = game::find_code(base, "45 85 FF 0F 8E ? ? ? ? 48 8B 9E E8 13 00 00 0F 29 7C 24 60"); hits.size() == 1) xp_award_site = hits[0];
    if (auto hits = game::find_code(base, GRAB_FILTER_CODE); hits.size() == 1) grab_filter_fn = hits[0];
    if (auto hits = game::find_code(base, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 50 48 8B 01 48 8B F2 0F 29 74 24 40 48 8B F9"); hits.size() == 1)
        melee_reach_fn = hits[0];
    if (auto hits = game::find_code(base, "48 8B 47 40 44 8B 40 68 41 3B D8 0F 86 ? ? ? ? 48 8B 05"); hits.size() == 1) survivor_raise_check = hits[0];
    if (auto hits = game::find_code(base, "44 88 7C 24 30 48 8D 44 24 40 44 88 7C 24 28 45 0F B6 CE 41 B8 05 00 00 00 48 89 44 24 20 8B D5 48 8B CE E8"); hits.size() == 1) survivor_overflow_tree = hits[0] + OVERFLOW_TREE_IMM;
    if (auto hits = game::find_code(base, "4C 8D 8C 24 90 00 00 00 44 0F B6 C6 C6 44 24 20 00 41 8B D7 E8"); hits.size() == 1) survivor_tree_flag = hits[0] + TREE_FLAG_IMM;
    if (auto hits = game::find_code(base, "40 57 41 57 48 83 EC 28 48 89 6C 24 50 45 33 FF 48 89 74 24 58 0F B7 FA 4C 89 74 24 20 48 8B E9");
        hits.size() == 1)
        remove_skill_fn = hits[0];
    if (auto hits = game::find_code(base, "40 53 55 56 41 55 41 57 48 83 EC 50 33 F6 45 8B E8 0F B7 EA 4C 8B F9 40 38 B4 24 A8 00 00 00");
        hits.size() == 1)
        add_skill_fn = hits[0];
    const int MANAGER_CALL = 8;
    if (auto hits = game::find_code(base, "4C 89 A4 24 88 00 00 00 E8 ? ? ? ? 66 83 FD FF 0F 8E"); hits.size() == 1) {
        uintptr_t getter = game::rip_target(hits[0] + MANAGER_CALL, 1, 5);
        for (uintptr_t p = getter; p < getter + 0x60; p++)
            if (!memcmp((const void*)p, "\x48\x8D\x05", 3) && !memcmp((const void*)(p + 7), "\x48\x83\xC4\x28\xC3", 5)) {
                skill_manager = game::rip_target(p, 3, 7);
                break;
            }
    }
    const int CLAMP_AT = 0x2e;
    auto spot = game::find_code(base, "F3 0F 10 56 50 B1 01 F3 0F 5C 90 18 01 00 00 F3 0F 10 4E 54 F3 0F 59 0D ? ? ? ? 0F 54 15 ? ? ? ? 0F 54 0D ? ? ? ? F3 0F 5C D1");
    if (!spot.empty() && !memcmp((const void*)(spot[0] + CLAMP_AT), SPOT_DISTANCE_CLAMP, 4)) lockpick_patch = spot[0] + CLAMP_AT;
    if (auto hits = game::find_code(base, "4C 8B 35 ? ? ? ? 4D 85 F6 0F 84 ? ? ? ? 4D 8B B6 40 05 00 00 4D 85 F6 0F 84 ? ? ? ? F3 41 0F 10 86 68 2D 00 00");
        !hits.empty())
        profile_root = game::rip_target(hits[0], 3, 7);
    const int POUND_EXPOSURE_AT = 12;
    if (auto hits = game::find_code(base, "E8 ? ? ? ? 48 8B 0B 41 0F 2F C3 40 0F 97 C7 48 85 C9 74"); hits.size() == 1)
        pound_exposure_check = hits[0] + POUND_EXPOSURE_AT;
    const int FORCED_DAMAGE_AT = 16;
    if (auto hits = game::find_code(base, "0F 2F B3 64 09 00 00 73 0D 80 BB 2E 07 00 00 00 0F 84"); !hits.empty())
        forced_damage_jump = hits[0] + FORCED_DAMAGE_AT;
    if (auto hits = game::find_code(base, "48 8B 05 ? ? ? ? 48 8B 0D ? ? ? ? 48 8B 18 48 8B 01 FF 90 90 01 00 00 48 8B 0D ? ? ? ? 48 8D 55 ? 4C 8B C0 FF 93 90 03 00 00");
        !hits.empty())
        var_root = game::rip_target(hits[0], 3, 7);
    for (auto& v : SPIKE_VARS) locate_cached_var(base, v);
    if (auto hits = game::find_code(base, "F3 0F 10 05 ? ? ? ? F3 44 0F 10 15 ? ? ? ? 41 0F 57 C2 0F 2F 40 04"); !hits.empty())
        dfa_fall_speed = game::rip_target(hits[0], 4, 8);
    if (auto hits = game::find_code(base, LOCATIONS_CODE, 2); hits.size() == 1) {
        uintptr_t getter = game::rip_target(hits[0] + LOCATIONS_GETTER_CALL, 1, 5);
        for (uintptr_t p = getter; p < getter + 0x60; p++)
            if (!memcmp((const void*)p, "\x48\x8D\x05", 3) && !memcmp((const void*)(p + 7), "\x48\x83\xC4\x28\xC3", 5)) {
                locations_root = game::rip_target(p, 3, 7);
                break;
            }
    }
    vt_quest_goals = game::find_vtable(base, "QuestGoals@Goals");
    vt_quest = game::find_vtable(base, "Quest@Quests");
    vt_nest_logic = game::find_vtable(base, "HiveBroodLogicModule");
    for (int i = 0; i < THROWABLES; i++) {
        vt_throwable[i] = game::find_vtable(base, THROWABLE_CLASSES[i]);
        throwable_control[i] = vt_throwable[i] ? game::base_offset(base, vt_throwable[i], "IControlObject") : -1;
    }
    vt_param_float = game::find_vtable(base, "?$Param@M");
    vt_player_float = game::find_vtable(base, "FloatPlayerVariable");
    vt_param_bool = game::find_vtable(base, "?$Param@_N");
    vt_player_bool = game::find_vtable(base, "BoolPlayerVariable");
    read_param_names();
}

inline bool alive(uintptr_t p) {
    uintptr_t vt = p && g.vt_player ? rdv<uintptr_t>(p) : 0;
    return vt && (vt == g.vt_player || vt == g.vt_tutorial_player);
}

inline void no_log(const char*, ...) {}
inline void (*logf_hook)(const char*, ...) = no_log;

inline uintptr_t game_profile() { return profile_root ? rdv<uintptr_t>(rdv<uintptr_t>(profile_root) + GAME_PROFILE) : 0; }

inline uintptr_t profile_player() {
    uintptr_t profile = game_profile();
    uintptr_t p = profile ? rdv<uintptr_t>(profile + PROFILE_PLAYER) : 0;
    return alive(p) ? p : 0;
}

inline uintptr_t local_object() { return local_player_root ? rdv<uintptr_t>(rdv<uintptr_t>(local_player_root) + LOCAL_PLAYER) : 0; }

inline uintptr_t find_player() {
    uintptr_t local = local_object();
    if (alive(local)) return local;
    if (alive(player)) return player;
    for (uintptr_t p : g.players)
        if (alive(p) && in_game_module(rdv<uintptr_t>(p + HEALTH_OBJECT))) return p;
    return 0;
}

inline float health() {
    int off = float_getter_offset(slot(player, SLOT_HEALTH));
    return alive(player) && off > 0 ? rdv<float>(player + off, NAN) : NAN;
}

inline uintptr_t stamina_object(int i) { return alive(player) ? rdv<uintptr_t>(player + STAMINA_OBJECTS[i]) : 0; }
inline float stamina() { return rdv<float>(stamina_object(0) + STAMINA_CURRENT, NAN); }
inline float stamina_full() { return rdv<float>(stamina_object(0) + STAMINA_FULL, NAN); }

inline std::atomic<bool> immortal{false};
inline std::atomic<float> damage_divisor{1.0f};

inline bool __fastcall immortal_check(uintptr_t self) {
    return immortal || ((bool(__fastcall*)(uintptr_t))rdv<uintptr_t>(original_vtable + SLOT_IS_IMMORTAL * 8))(self);
}

inline uintptr_t __fastcall scaled_set_health(uintptr_t self, float value, bool flag) {
    float cur = rdv<float>(self + HEALTH_VALUE, NAN), divisor = damage_divisor;
    if (!immortal && divisor > 1.0f && value < cur) value = cur - (cur - value) / divisor;
    return ((uintptr_t(__fastcall*)(uintptr_t, float, bool))rdv<uintptr_t>(original_vtable + SLOT_SET_HEALTH * 8))(self, value, flag);
}

inline void hook_health(bool god, float divisor) {
    immortal = god;
    damage_divisor = divisor;
    bool enable = god || divisor > 1.0f;
    uintptr_t health_object = player + HEALTH_OBJECT;
    uintptr_t current = rdv<uintptr_t>(health_object);
    uintptr_t ours = (uintptr_t)&immortal_vtable[1];
    if (enable && current != ours && in_game_module(current)) {
        if (!rd(current - 8, immortal_vtable, sizeof immortal_vtable)) return;
        original_vtable = current;
        immortal_vtable[1 + SLOT_IS_IMMORTAL] = (uintptr_t)&immortal_check;
        immortal_vtable[1 + SLOT_SET_HEALTH] = (uintptr_t)&scaled_set_health;
        wr<uintptr_t>(health_object, ours);
    } else if (!enable && current == ours && original_vtable) {
        wr<uintptr_t>(health_object, original_vtable);
    }
}

struct LevelData { uintptr_t shared = 0; int own = -1, params = -1; };
const uint8_t LEVEL_DATA_PICK[] = {0x84, 0xC0, 0x74, 0x07, 0x48, 0x8B, 0x8F};
const int LEVEL_DATA_CODE = 0xA0, SHARES_LEVEL_DATA = 0x50, SLOT_OWN_LEVEL_DATA = 313;

inline LevelData level_data_of(uintptr_t fn) {
    uint8_t b[LEVEL_DATA_CODE];
    if (!rd(fn, b, sizeof b)) return {};
    for (int i = 0; i + 25 <= LEVEL_DATA_CODE; i++) {
        const uint8_t* c = b + i;
        if (c[0] != 0x48 || c[1] != 0x8B || c[2] != 0x0D || memcmp(c + 7, LEVEL_DATA_PICK, sizeof LEVEL_DATA_PICK)) continue;
        if (c[18] != 0x48 || c[19] != 0x8B || c[20] != 0x89) continue;
        return {game::rip_target(fn + i, 3, 7), rdv<int32_t>(fn + i + 14, -1), rdv<int32_t>(fn + i + 21, -1)};
    }
    return {};
}

inline bool level_data_ready(uintptr_t p, const LevelData& d, bool own) {
    return d.shared && d.own > 0 && d.params > 0 && rdv<uintptr_t>(rdv<uintptr_t>(own ? p + d.own : d.shared) + d.params) != 0;
}

inline bool own_level_data(uintptr_t p) {
    if (!rdv<uint8_t>(p + SHARES_LEVEL_DATA)) return true;
    auto fn = (bool(__fastcall*)(uintptr_t))slot(p, SLOT_OWN_LEVEL_DATA);
    return in_game_module((uintptr_t)fn) && fn(p);
}

inline float max_health_of(uintptr_t p) {
    auto fn = (float(__fastcall*)(uintptr_t, int))slot(p, SLOT_MAX_HEALTH);
    return in_game_module((uintptr_t)fn) && level_data_ready(p, level_data_of((uintptr_t)fn), own_level_data(p)) ? fn(p, -1) : NAN;
}

inline float max_health() { return alive(player) ? max_health_of(player) : NAN; }

inline void refill() {
    if (!alive(player)) return;
    float before = health();
    uintptr_t health_object = player + HEALTH_OBJECT;
    auto fn = (void(__fastcall*)(uintptr_t))slot(health_object, SLOT_REFILL);
    if (in_game_module((uintptr_t)fn)) fn(health_object);
    int off = float_getter_offset(slot(player, SLOT_HEALTH));
    float full = max_health();
    if (off > 0 && full > 0 && full < 100000 && !(health() >= full)) wr<float>(player + off, full);
    for (int i = 0; i < 2; i++) {
        uintptr_t s = rdv<uintptr_t>(player + STAMINA_OBJECTS[i]);
        float top = rdv<float>(s + STAMINA_FULL, NAN);
        if (s && top > 0 && top < 100000) wr<float>(s + STAMINA_CURRENT, top);
    }
    logf_hook("refill: health %.0f -> %.0f (max %.0f), stamina %.0f", before, health(), full, stamina());
}

inline void set_health(float v) {
    int off = float_getter_offset(slot(player, SLOT_HEALTH));
    float full = max_health();
    if (alive(player) && off > 0 && full > 0 && full < 100000) wr<float>(player + off, std::clamp(v, 1.0f, full));
}

inline void set_stamina(float v) {
    for (int i = 0; i < 2; i++) {
        uintptr_t s = stamina_object(i);
        float top = rdv<float>(s + STAMINA_FULL, NAN);
        if (s && top > 0 && top < 100000) wr<float>(s + STAMINA_CURRENT, std::clamp(v / stamina_full() * top, 0.0f, top));
    }
    best_stamina[0] = best_stamina[1] = 0;
}

inline void keep_stamina() {
    for (int i = 0; i < 2; i++) {
        uintptr_t s = rdv<uintptr_t>(player + STAMINA_OBJECTS[i]);
        float cur = rdv<float>(s + STAMINA_CURRENT, NAN), full = rdv<float>(s + STAMINA_FULL, NAN);
        if (!s || !(cur >= 0 && cur < 100000) || !(full >= 0 && full < 100000)) continue;
        best_stamina[i] = std::max({best_stamina[i], cur, full});
        if (cur < best_stamina[i]) wr<float>(s + STAMINA_CURRENT, best_stamina[i]);
    }
}

inline std::vector<uintptr_t> param_containers() {
    std::vector<uintptr_t> out;
    for (uintptr_t c : {alive(player) ? rdv<uintptr_t>(player + PARAM_CONTAINER) : 0, rdv<uintptr_t>(params_root)})
        if (c && std::find(out.begin(), out.end(), c) == out.end()) out.push_back(c);
    return out;
}

inline uintptr_t param_value(uintptr_t container, const std::string& name) {
    auto it = param_ids.find(name);
    if (it == param_ids.end()) return 0;
    uintptr_t table = rdv<uintptr_t>(rdv<uintptr_t>(container + PARAM_TABLE));
    uintptr_t param = rdv<uintptr_t>(table + (it->second + 1) * 8);
    return param ? param + PARAM_VALUE : 0;
}

inline void put_bytes(uintptr_t at, const void* v, size_t n, std::set<uintptr_t>& touched) {
    if (!at) return;
    auto it = saved_bytes.find(at);
    if (it == saved_bytes.end()) {
        std::vector<uint8_t> b(n);
        if (!rd(at, b.data(), n)) return;
        it = saved_bytes.emplace(at, Saved{b, {}}).first;
    }
    it->second.written.assign((const uint8_t*)v, (const uint8_t*)v + n);
    touched.insert(at);
    wr_bytes(at, v, n);
}

inline float original_float(uintptr_t at) {
    auto it = saved_bytes.find(at);
    float f;
    if (it == saved_bytes.end() || it->second.original.size() < 4) return rdv<float>(at, NAN);
    memcpy(&f, it->second.original.data(), 4);
    return f;
}

inline bool param_kind_ok(uintptr_t at, bool is_switch) {
    uintptr_t vt = at ? rdv<uintptr_t>(at - PARAM_VALUE) : 0;
    if (!vt) return false;
    return is_switch ? vt == vt_param_bool || vt == vt_player_bool : vt == vt_param_float || vt == vt_player_float;
}

inline void set_param(const std::string& name, float value, bool is_switch, const std::vector<uintptr_t>& containers,
                      std::set<uintptr_t>& touched) {
    uint8_t yes = value != 0;
    for (uintptr_t c : containers) {
        uintptr_t at = param_value(c, name);
        if (!param_kind_ok(at, is_switch)) continue;
        if (is_switch) put_bytes(at, &yes, 1, touched);
        else put_bytes(at, &value, 4, touched);
    }
}

inline void set_desc_stat(uintptr_t desc, int stat, float v, std::set<uintptr_t>& touched) {
    auto& f = game::stat_field(desc, stat);
    if (f.off < 0 || !game::desc_alive(desc)) return;
    int n = (int)std::lround(v);
    put_bytes(desc + f.off, f.is_float ? (const void*)&v : (const void*)&n, 4, touched);
}

inline bool tweak_applies(const Tweak& t) {
    bool one_side = t.group == G_ZOMBIE || t.group == G_HUNTER || t.group == G_HUMAN;
    if (one_side && side == SIDE_PENDING) return false;
    bool hunter_side = t.group == G_ZOMBIE || t.group == G_HUNTER;
    if (hunter_side) return side != SIDE_SURVIVOR;
    return t.group != G_HUMAN || side != SIDE_HUNTER;
}

inline std::atomic<bool> hunter_in_match{false};


inline bool human_targeting_set() {
    for (auto& t : TWEAKS)
        if (t.group == G_HUMAN && (!t.vars.empty() || !strcmp(t.key, "h_dfa_height")) && t.factor != 1.0f) return true;
    return false;
}

inline std::atomic<bool> kill_tracking{false}, others_here{false};

inline bool players_wanted() {
    return config::cfg.esp.on || is_on("one_hit_hunter") || human_targeting_set() || is_on("evade_tackle") || is_on("evade_pounce") || is_on("evade_pound") ||
           is_on("auto_kill") || is_on("silent_aim") || is_on("spit_aim") || is_on("throw_aim") || kill_tracking || others_here;
}

inline bool human_targeting_widened() { return side != SIDE_HUNTER && human_targeting_set(); }

inline float tweak_factor(const char* key) {
    Tweak* t = find_tweak(key);
    return tweak_applies(*t) ? t->factor.load() : 1.0f;
}

inline void no_reload_desc(uintptr_t desc, std::set<uintptr_t>& touched) {
    set_desc_stat(desc, ST_AmmoCount, 999, touched);
    auto& field = game::stat_field(desc, ST_ReloadTime);
    float reload = field.off >= 0 && field.is_float ? original_float(desc + field.off) : NAN;
    if (reload > 0 && reload < 60) set_desc_stat(desc, ST_ReloadTime, 0.05f, touched);
}

inline void item_overrides(std::set<uintptr_t>& touched) {
    bool uv = is_on("uv"), no_reload = is_on("no_reload");
    if (!uv && !no_reload) return;
    for (int i = 0; i < ITEM_COUNT; i++) {
        const ItemInfo& info = ITEMS[i];
        auto d = g.descs.find(info.id);
        if (d == g.descs.end()) continue;
        if (uv && info.st[ST_DepletionTime] < 1e6f) set_desc_stat(d->second, ST_DepletionTime, 1e7f, touched);
        if (no_reload && info.st[ST_AmmoCount] > 0 && game::firearm_desc(d->second)) no_reload_desc(d->second, touched);
    }
}

const size_t PLAYER_HANDS = 0x1630, HAND_SIZE = 0x20, HAND_ITEM = 8, ITEM_DESC = 0x60, ANIMS_PLAYING = 0xe8, ANIM_SPEED = 0x2c;
const int HANDS = 3, ANIM_NODES = 256;
const float ANIM_SPEED_MAX = 10.0f;
struct AnimSpeed { float original, written; };
inline uintptr_t(__fastcall* anim_bind_of)(uintptr_t model) = nullptr;
inline std::unordered_map<uintptr_t, AnimSpeed> anim_speeds;

inline bool holding_melee(uintptr_t p) {
    for (int h = 0; vt_melee_desc && h < HANDS; h++) {
        uintptr_t at = p + PLAYER_HANDS + h * HAND_SIZE;
        uintptr_t item = rdv<uintptr_t>(at) ? rdv<uintptr_t>(at + HAND_ITEM) : 0;
        uintptr_t desc = item ? rdv<uintptr_t>(item + ITEM_DESC) : 0;
        if (desc && rdv<uintptr_t>(desc) == vt_melee_desc) return true;
    }
    return false;
}

const size_t ITEM_LOADED = 0x40;

inline uintptr_t hand_desc(uintptr_t p, int hand) {
    uintptr_t at = p + PLAYER_HANDS + hand * HAND_SIZE;
    uintptr_t item = rdv<uintptr_t>(at) ? rdv<uintptr_t>(at + HAND_ITEM) : 0;
    return item ? rdv<uintptr_t>(item + ITEM_DESC) : 0;
}

inline void held_firearm_overrides(std::set<uintptr_t>& touched) {
    if (!is_on("no_reload") || !player || rdv<uintptr_t>(player) != g.vt_player) return;
    for (int h = 0; h < HANDS; h++) {
        uintptr_t desc = hand_desc(player, h);
        if (game::firearm_desc(desc) && game::desc_alive(desc) && game::get_stat(desc, ST_AmmoCount) > 0) no_reload_desc(desc, touched);
    }
}

inline void log_reload_state(uintptr_t desc, int magazine, int loaded) {
    static DWORD logged_at = 0;
    static int lines = 0;
    if ((magazine == 999 && loaded > 0) || GetTickCount() - logged_at < 3000 || lines >= 100) return;
    bool known = std::any_of(g.descs.begin(), g.descs.end(), [&](auto& kv) { return kv.second == desc; });
    logged_at = GetTickCount(), lines++;
    const ItemInfo* info = game::str_at(rdv<uintptr_t>(desc + g.desc_name));
    logf_hook("reload: %s magazine %d loaded %d, desc %s, side %s, players %zu", info ? info->id : "unknown item", magazine, loaded, known ? "known" : "NOT in the item table", SIDE_NAMES[side.load()], g.players.size());
}

inline void fill_magazines(uintptr_t p) {
    for (int h = 0; h < HANDS; h++) {
        uintptr_t at = p + PLAYER_HANDS + h * HAND_SIZE;
        uintptr_t item = rdv<uintptr_t>(at) ? rdv<uintptr_t>(at + HAND_ITEM) : 0;
        uintptr_t desc = item ? rdv<uintptr_t>(item + ITEM_DESC) : 0;
        if (!game::firearm_desc(desc) || !game::desc_alive(desc)) continue;
        int magazine = (int)game::get_stat(desc, ST_AmmoCount), loaded = rdv<int>(item + ITEM_LOADED, -1);
        log_reload_state(desc, magazine, loaded);
        if (magazine > 0 && loaded >= 0 && loaded < magazine) wr<int>(item + ITEM_LOADED, magazine);
    }
}

inline const char LAST_WISH[] = "Firearm_Gaas_Revolver";
inline std::atomic<uintptr_t> last_wish_desc{0};

inline void hold_last_round(uintptr_t p) {
    uintptr_t want = last_wish_desc;
    for (int h = 0; want && h < HANDS; h++) {
        uintptr_t at = p + PLAYER_HANDS + h * HAND_SIZE;
        uintptr_t item = rdv<uintptr_t>(at) ? rdv<uintptr_t>(at + HAND_ITEM) : 0;
        if (!item || rdv<uintptr_t>(item + ITEM_DESC) != want) continue;
        int loaded = rdv<int>(item + ITEM_LOADED, -1);
        if (loaded >= 0 && loaded != 1) wr<int>(item + ITEM_LOADED, 1);
    }
}

inline std::vector<uintptr_t> playing_anims(uintptr_t bind) {
    std::vector<uintptr_t> out, stack;
    if (uintptr_t root = rdv<uintptr_t>(bind + ANIMS_PLAYING)) stack.push_back(root);
    for (int seen = 0; !stack.empty() && seen < ANIM_NODES; seen++) {
        uintptr_t n = stack.back();
        stack.pop_back();
        if (uintptr_t a = rdv<uintptr_t>(n - 8)) out.push_back(a);
        for (size_t side : {(size_t)0, (size_t)0x10})
            if (uintptr_t c = rdv<uintptr_t>(n + side)) stack.push_back(c);
    }
    return out;
}

const size_t MELEE_CONTROLLER = 0xc10, MELEE_PHASE = 0x110, MELEE_ATTACK = 0x11c, MELEE_DURATIONS = 0x388, MELEE_PHASE_SCALES = 0x2fc;
const int MELEE_PHASE_SCALE_COUNT = 2;
const size_t MELEE_PHASE_TIMES = 0x32c;
const int MELEE_TABLE_PHASE_FIRST = 10, MELEE_TABLE_PHASE_COUNT = 6;
const int NO_ATTACK = -1, MELEE_ATTACK_TYPES = 64;
struct MeleeDuration { uintptr_t controller; int type; float original, written; };
inline std::vector<MeleeDuration> melee_durations;

inline void restore_melee_durations() {
    for (auto& d : melee_durations)
        if (rdv<uintptr_t>(d.controller) == vt_melee_controller && rdv<float>(d.controller + MELEE_DURATIONS + d.type * 4) == d.written)
            wr<float>(d.controller + MELEE_DURATIONS + d.type * 4, d.original);
    melee_durations.clear();
}

inline void keep_melee_durations(uintptr_t p, float f) {
    uintptr_t controller = p ? rdv<uintptr_t>(p + MELEE_CONTROLLER) : 0;
    if (f == 1.0f || !controller || rdv<uintptr_t>(controller) != vt_melee_controller) return restore_melee_durations();
    int type = rdv<int>(controller + MELEE_ATTACK, NO_ATTACK);
    if (type < 0 || type >= MELEE_ATTACK_TYPES) return;
    uintptr_t at = controller + MELEE_DURATIONS + type * 4;
    float now = rdv<float>(at);
    auto it = std::find_if(melee_durations.begin(), melee_durations.end(), [&](auto& d) { return d.controller == controller && d.type == type; });
    if (it == melee_durations.end()) {
        if (!(now > 0 && now < 60)) return;
        it = melee_durations.insert(melee_durations.end(), {controller, type, now, now});
    } else if (now != it->written) {
        it->original = now;
    }
    float want = it->original / f;
    if (now != want && wr<float>(at, want)) it->written = want;
}

struct MeleePhaseTimes {
    uintptr_t controller = 0;
    float original[MELEE_TABLE_PHASE_COUNT] = {}, written[MELEE_TABLE_PHASE_COUNT] = {};
};
inline MeleePhaseTimes melee_phase_times;

inline uintptr_t melee_phase_time_at(uintptr_t controller, int i) {
    return controller + MELEE_PHASE_TIMES + (MELEE_TABLE_PHASE_FIRST + i) * 4;
}

inline void restore_melee_phase_times() {
    auto& t = melee_phase_times;
    for (int i = 0; t.controller && rdv<uintptr_t>(t.controller) == vt_melee_controller && i < MELEE_TABLE_PHASE_COUNT; i++)
        if (rdv<float>(melee_phase_time_at(t.controller, i)) == t.written[i]) wr<float>(melee_phase_time_at(t.controller, i), t.original[i]);
    t = {};
}

inline void keep_melee_phase_times(uintptr_t controller, float f) {
    if (f == 1.0f || !controller || rdv<uintptr_t>(controller) != vt_melee_controller) return restore_melee_phase_times();
    auto& t = melee_phase_times;
    if (t.controller != controller) {
        restore_melee_phase_times();
        t.controller = controller;
        std::fill(std::begin(t.written), std::end(t.written), NAN);
    }
    for (int i = 0; i < MELEE_TABLE_PHASE_COUNT; i++) {
        uintptr_t at = melee_phase_time_at(controller, i);
        float now = rdv<float>(at);
        if (now != t.written[i]) t.original[i] = now;
        if (!(t.original[i] > 0 && t.original[i] < 60)) continue;
        float want = t.original[i] / f;
        if (now != want && !wr<float>(at, want)) continue;
        t.written[i] = want;
    }
}

inline uintptr_t melee_scaled_controller = 0;

inline void keep_melee_phases(uintptr_t controller, float f) {
    if (melee_scaled_controller && melee_scaled_controller != controller && rdv<uintptr_t>(melee_scaled_controller) == vt_melee_controller)
        for (int i = 0; i < MELEE_PHASE_SCALE_COUNT; i++) wr<float>(melee_scaled_controller + MELEE_PHASE_SCALES + i * 4, 1.0f);
    melee_scaled_controller = 0;
    if (!controller || rdv<uintptr_t>(controller) != vt_melee_controller) return;
    for (int i = 0; i < MELEE_PHASE_SCALE_COUNT; i++)
        if (rdv<float>(controller + MELEE_PHASE_SCALES + i * 4) != 1.0f / f) wr<float>(controller + MELEE_PHASE_SCALES + i * 4, 1.0f / f);
    if (f != 1.0f) melee_scaled_controller = controller;
}

inline bool melee_busy(uintptr_t controller) {
    return controller && rdv<uintptr_t>(controller) == vt_melee_controller &&
           (rdv<int>(controller + MELEE_PHASE, NO_ATTACK) != NO_ATTACK || rdv<int>(controller + MELEE_ATTACK, NO_ATTACK) != NO_ATTACK);
}

using MeleeReachFn = float(__fastcall*)(uintptr_t controller, uintptr_t item);
inline MeleeReachFn melee_reach_original = nullptr;
inline std::atomic<uintptr_t> reach_controller{0}, reach_caller{0};
inline std::atomic<float> reach_factor{1.0f}, reach_seen{0.0f};

inline float __fastcall melee_reach_hook(uintptr_t controller, uintptr_t item) {
    float reach = melee_reach_original(controller, item);
    if (!controller || controller != reach_controller.load()) return reach;
    reach_seen = reach;
    reach_caller = (uintptr_t)__builtin_return_address(0);
    return reach * reach_factor.load();
}

inline void keep_melee_reach() {
    uintptr_t controller = player && rdv<uintptr_t>(player) == g.vt_player ? rdv<uintptr_t>(player + MELEE_CONTROLLER) : 0;
    reach_controller = controller && rdv<uintptr_t>(controller) == vt_melee_controller ? controller : 0;
    reach_factor = tweak_factor("h_melee");
    static DWORD logged_at = 0;
    static int lines = 0;
    float seen = reach_seen.exchange(0.0f);
    if (reach_factor == 1.0f || seen == 0.0f || GetTickCount() - logged_at < 3000 || lines >= 100) return;
    logged_at = GetTickCount(), lines++;
    logf_hook("reach: the game asked for %.2f m, made it %.2f m (gamedll+%llx), side %s, players %zu", seen, seen * reach_factor.load(),
              (unsigned long long)(reach_caller.load() - g.base), SIDE_NAMES[side.load()], g.players.size());
}

const size_t THROW_CONTROLLER = 0xc28, THROW_STATE = 0x38, THROW_PHASE_TIMES = 0x50;
const char ROPE_PRESS_CODE[] = "48 89 5C 24 10 57 48 83 EC 20 48 8B D9 E8 ? ? ? ? 48 8B F8 48 85 C0 74 ? 48 8D 48 58";
const int ROPE_PRESS_CALLS[] = {0x34, 0x8F, 0x9F, 0x14F};
const size_t ROPE_CONTROLLER = 0xc80, CONTROLLER_ACTIVE = 0x10, PLAYER_STATE = 0xcfc;
const int ROPE_LOG_LIMIT = 200, ITEM_ROPE = 0x2f, SLOT_ITEM_TYPE = 56;
using RopeCheckFn = bool(__fastcall*)(uintptr_t);
using RopeLaunchFn = void(__fastcall*)(uintptr_t);
using RopeThrowFn = bool(__fastcall*)(uintptr_t, uintptr_t);
inline RopeCheckFn rope_allowed_original = nullptr, rope_ready_original = nullptr;
inline RopeLaunchFn rope_launch_original = nullptr;
inline RopeThrowFn rope_throw_original = nullptr;

inline std::string rope_report(uintptr_t p) {
    auto at = [&](size_t controller) { return rdv<uintptr_t>(p + controller); };
    auto active = [&](size_t controller) { return rdv<uint8_t>(at(controller) + CONTROLLER_ACTIVE); };
    uintptr_t rope = at(ROPE_CONTROLLER), fitness = at(STAMINA_OBJECTS[1]);
    char b[320];
    snprintf(b, sizeof b,
             "state %d (before %d), rope %.2f%s hanging %d busy %d, fitness %.2f/%.2f locked %d, cooldown %.2f, "
             "active bc0 %d bc8 %d c48 %d c60 %d (%d, %d) c70 %d, c88 %d, cc8 %d",
             rdv<int>(p + PLAYER_STATE, -1), rdv<int>(p + PLAYER_STATE + 4, -1), rdv<float>(rope + ROPE_ENERGY, NAN), rdv<uint8_t>(rope + ROPE_DEPLETED) ? " depleted" : "",
             rdv<uint8_t>(rope + CONTROLLER_ACTIVE), rdv<uint8_t>(rope + 0xc3), rdv<float>(fitness + STAMINA_CURRENT, NAN), rdv<float>(fitness + STAMINA_FULL, NAN),
             rdv<uint8_t>(fitness + 0x20), rdv<float>(at(0x1380) + 0x74, NAN), active(0xbc0), active(0xbc8), active(0xc48), active(0xc60), rdv<uint8_t>(at(0xc60) + 0x504),
             rdv<int>(at(0xc60) + 0x1fc, -1), active(0xc70), rdv<int>(at(0xc88) + 0x288, -1), rdv<int>(at(0xcc8) + 0x68, -1));
    return b;
}

inline bool is_rope(uintptr_t item) {
    auto fn = item ? (int(__fastcall*)(uintptr_t))slot(item + 0x58, SLOT_ITEM_TYPE) : nullptr;
    return in_game_module((uintptr_t)fn) && fn(item + 0x58) == ITEM_ROPE;
}

inline void rope_refused(const char* step) {
    static int lines = 0;
    if (player && rdv<uintptr_t>(player) == g.vt_player && lines++ < ROPE_LOG_LIMIT) logf_hook("rope: refused at %s, %s", step, rope_report(player).c_str());
}

inline bool __fastcall rope_allowed_hook(uintptr_t p) {
    bool ok = rope_allowed_original(p);
    if (!ok && p == player) rope_refused("the first check");
    return ok;
}

inline bool __fastcall rope_ready_hook(uintptr_t rope) {
    bool ok = rope_ready_original(rope);
    if (!ok && rope == rdv<uintptr_t>(player + ROPE_CONTROLLER)) rope_refused("the ready check");
    return ok;
}

inline void __fastcall rope_launch_hook(uintptr_t rope) {
    rope_launch_original(rope);
    if (rope == rdv<uintptr_t>(player + ROPE_CONTROLLER) && !rdv<uint8_t>(rope + CONTROLLER_ACTIVE)) rope_refused("the start");
}

inline bool __fastcall rope_throw_hook(uintptr_t thrower, uintptr_t item) {
    bool ok = rope_throw_original(thrower, item);
    if (!ok && is_rope(item) && thrower == rdv<uintptr_t>(player + THROW_CONTROLLER)) rope_refused("the throw");
    return ok;
}

inline bool install_rope_log(uintptr_t module) {
    auto hits = game::find_code(module, ROPE_PRESS_CODE, 2);
    if (hits.size() != 1) return false;
    for (int at : ROPE_PRESS_CALLS)
        if (rdv<uint8_t>(hits[0] + at) != 0xE8) return false;
    rope_allowed_original = (RopeCheckFn)game::redirect_call(hits[0] + ROPE_PRESS_CALLS[0], (const void*)&rope_allowed_hook);
    rope_ready_original = (RopeCheckFn)game::redirect_call(hits[0] + ROPE_PRESS_CALLS[1], (const void*)&rope_ready_hook);
    rope_launch_original = (RopeLaunchFn)game::redirect_call(hits[0] + ROPE_PRESS_CALLS[2], (const void*)&rope_launch_hook);
    rope_throw_original = (RopeThrowFn)game::redirect_call(hits[0] + ROPE_PRESS_CALLS[3], (const void*)&rope_throw_hook);
    return rope_allowed_original && rope_ready_original && rope_launch_original && rope_throw_original;
}

const int THROW_PHASE_COUNT = 6, THROW_IDLE = 0;
inline const char* const UV_FLARES[] = {"Throwable_Btz_Flare", "Throwable_ZaidFlare"};

inline bool uv_flare_id(const char* id) {
    return id && std::any_of(std::begin(UV_FLARES), std::end(UV_FLARES), [&](const char* f) { return !strcmp(id, f); });
}

inline const char* hand_item_id(uintptr_t p, int hand) {
    uintptr_t desc = hand_desc(p, hand);
    const ItemInfo* info = desc && game::desc_alive(desc) ? game::str_at(rdv<uintptr_t>(desc + g.desc_name)) : nullptr;
    return info ? info->id : nullptr;
}

inline bool holding_uv_flare(uintptr_t p) {
    for (int h = 0; h < HANDS; h++)
        if (uv_flare_id(hand_item_id(p, h))) return true;
    return false;
}

inline bool throw_busy(uintptr_t controller) {
    return controller && rdv<uintptr_t>(controller) == vt_throw_controller && rdv<int>(controller + THROW_STATE, THROW_IDLE) != THROW_IDLE;
}

inline bool flare_throw_running(uintptr_t p, uintptr_t thrower) {
    return throw_busy(thrower) || uv_flare_id(hand_item_id(p, 0));
}

const size_t LIGHT_DISABLE_MODULE = 0x1388, LIGHT_DISABLE_LEFT = 0x14;
const DWORD FLARE_CLICK_MS = 150;
const double FLARE_FIRST_PRESS = 0.12, FLARE_RETRY = 0.6;
const int FLARE_TRIES = 3;

inline bool light_disabled(uintptr_t p) {
    uintptr_t m = p ? rdv<uintptr_t>(p + LIGHT_DISABLE_MODULE) : 0;
    return m && vt_light_disable && rdv<uintptr_t>(m) == vt_light_disable && rdv<float>(m + LIGHT_DISABLE_LEFT) > 0;
}

struct FlareReply { bool was_off = false; int tries = 0; double next = 0; };
inline FlareReply flare_reply;

inline bool flare_due(FlareReply& r, bool off, bool throwing, double now) {
    if (!off) return r = {}, false;
    if (!r.was_off) r = {true, 0, now + FLARE_FIRST_PRESS};
    if (throwing && r.tries) r.tries = FLARE_TRIES;
    if (r.tries >= FLARE_TRIES || now < r.next) return false;
    r.tries++, r.next = now + FLARE_RETRY;
    return true;
}

struct ThrowPhaseTimes {
    uintptr_t controller = 0;
    float original[THROW_PHASE_COUNT] = {}, written[THROW_PHASE_COUNT] = {};
};
inline ThrowPhaseTimes throw_phase_times;

inline uintptr_t throw_phase_time_at(uintptr_t controller, int i) { return controller + THROW_PHASE_TIMES + i * 4; }

inline void restore_throw_phase_times() {
    auto& t = throw_phase_times;
    for (int i = 0; t.controller && rdv<uintptr_t>(t.controller) == vt_throw_controller && i < THROW_PHASE_COUNT; i++)
        if (rdv<float>(throw_phase_time_at(t.controller, i)) == t.written[i]) wr<float>(throw_phase_time_at(t.controller, i), t.original[i]);
    t = {};
}

inline void keep_throw_phase_times(uintptr_t controller, float f) {
    if (f == 1.0f || !controller || rdv<uintptr_t>(controller) != vt_throw_controller) return restore_throw_phase_times();
    auto& t = throw_phase_times;
    if (t.controller != controller) {
        restore_throw_phase_times();
        t.controller = controller;
        std::fill(std::begin(t.written), std::end(t.written), NAN);
    }
    for (int i = 0; i < THROW_PHASE_COUNT; i++) {
        uintptr_t at = throw_phase_time_at(controller, i);
        float now = rdv<float>(at);
        if (now != t.written[i]) t.original[i] = now;
        if (!(t.original[i] > 0 && t.original[i] < 60)) continue;
        float want = t.original[i] / f;
        if (now != want && !wr<float>(at, want)) continue;
        t.written[i] = want;
    }
}

const size_t THROW_START = 0x4c;
const DWORD FLARE_LOG_MS = 250;
const int FLARE_LOG_LINES = 200;

inline void log_flare_throw(uintptr_t p, uintptr_t thrower, bool flare_on) {
    static DWORD logged_at = 0;
    static int lines = 0;
    if (!p || lines >= FLARE_LOG_LINES || GetTickCount() - logged_at < FLARE_LOG_MS) return;
    const char* ids[HANDS];
    bool throwable = false;
    for (int h = 0; h < HANDS; h++) ids[h] = hand_item_id(p, h), throwable |= ids[h] && strstr(ids[h], "Throwable") != nullptr;
    bool busy = throw_busy(thrower);
    if (!busy && !throwable) return;
    float t[THROW_PHASE_COUNT];
    for (int i = 0; i < THROW_PHASE_COUNT; i++) t[i] = rdv<float>(throw_phase_time_at(thrower, i));
    logged_at = GetTickCount(), lines++;
    logf_hook("flare: hands %s/%s/%s, state %d, start %.2f, phases %.2f %.2f %.2f %.2f %.2f %.2f, flare_on %d", ids[0] ? ids[0] : "-", ids[1] ? ids[1] : "-",
              ids[2] ? ids[2] : "-", thrower ? rdv<int>(thrower + THROW_STATE, -1) : -1, thrower ? rdv<float>(thrower + THROW_START) : NAN, t[0], t[1], t[2], t[3], t[4],
              t[5], (int)flare_on);
}

inline void speed_melee_anims() {
    float f = tweak_factor("melee_speed");
    uintptr_t p = player && rdv<uintptr_t>(player) == g.vt_player ? player : 0;
    if (p) hold_last_round(p);
    uintptr_t bind = p && anim_bind_of ? anim_bind_of(p) : 0;
    bool on = f != 1.0f && bind && holding_melee(p);
    uintptr_t controller = p ? rdv<uintptr_t>(p + MELEE_CONTROLLER) : 0;
    float flare_f = tweak_factor("flare_speed");
    bool flare_on = !on && flare_f != 1.0f && bind && holding_uv_flare(p);
    uintptr_t thrower = p ? rdv<uintptr_t>(p + THROW_CONTROLLER) : 0;
    keep_throw_phase_times(thrower, flare_on ? flare_f : 1.0f);
    if (flare_f != 1.0f) log_flare_throw(p, thrower, flare_on);
    bool animate = (on && melee_busy(controller)) || (flare_on && flare_throw_running(p, thrower));
    float scale = on ? f : flare_f;
    keep_melee_durations(p, on ? f : 1.0f);
    keep_melee_phases(controller, on ? f : 1.0f);
    keep_melee_phase_times(controller, on ? f : 1.0f);
    if (!animate && anim_speeds.empty()) return;
    std::unordered_map<uintptr_t, AnimSpeed> next;
    for (uintptr_t a : bind ? playing_anims(bind) : std::vector<uintptr_t>{}) {
        float now = rdv<float>(a + ANIM_SPEED);
        auto it = anim_speeds.find(a);
        bool ours = it != anim_speeds.end() && now == it->second.written;
        if (!animate) {
            if (ours) game::wr<float>(a + ANIM_SPEED, it->second.original);
            continue;
        }
        AnimSpeed s = ours ? it->second : AnimSpeed{now, now};
        if (!(s.original > 0 && s.original < ANIM_SPEED_MAX)) continue;
        s.written = s.original * scale;
        if (now != s.written) game::wr<float>(a + ANIM_SPEED, s.written);
        next[a] = s;
    }
    static size_t logged = ~(size_t)0;
    static DWORD logged_at = 0;
    static int lines = 0;
    if (next.size() != logged && GetTickCount() - logged_at > 2000 && lines < 200)
        logged = next.size(), logged_at = GetTickCount(), lines++, logf_hook("%s speed: %zu animations at x%.2f", on ? "melee" : "flare", next.size(), scale);
    anim_speeds.swap(next);
}

inline void apply_cached(const std::map<std::string, std::pair<float, bool>>& want) {
    uint8_t kinds[PARAM_SLOTS] = {};
    for (auto& [name, w] : want) {
        auto it = param_ids.find(name);
        int id = it == param_ids.end() ? -1 : it->second + 1;
        if (id < 0 || id >= PARAM_SLOTS) continue;
        cached[id].value = w.first;
        kinds[id] = w.second ? CACHED_SWITCH : CACHED_FLOAT;
    }
    std::lock_guard<std::mutex> l(cached_mx);
    for (int id = 0; id < PARAM_SLOTS; id++) {
        if (cached[id].kind == kinds[id]) continue;
        cached[id].kind = kinds[id];
        if (!kinds[id]) cached[id].stale = !overridden_providers[id].empty();
    }
}

inline uintptr_t local_provider() {
    uintptr_t local = local_object();
    return alive(local) ? rdv<uintptr_t>(local + PARAM_PROVIDER) : 0;
}

inline bool own_provider(uintptr_t provider) {
    uintptr_t from_profile = profile_player();
    return provider && (provider == local_provider() || (from_profile && provider == rdv<uintptr_t>(from_profile + PARAM_PROVIDER)));
}

inline std::atomic<int> probe_provider_id{-1};
inline std::mutex probe_provider_mx;
inline std::map<uintptr_t, int> probe_provider_counts;

inline uintptr_t cache_get_hook(uintptr_t provider, int id) {
    uintptr_t param = cache_get_original(provider, id);
    if (id < 0 || id >= PARAM_SLOTS || !param) return param;
    if (probe_provider_id.load() == -2 || id == probe_provider_id.load()) {
        std::lock_guard<std::mutex> l(probe_provider_mx);
        probe_provider_counts[provider]++;
    }
    auto& c = cached[id];
    uint8_t kind = c.kind;
    bool mine = provider == player_provider.load();
    if (mine) c.reads++;
    if (!kind && !c.stale) return param;
    if (kind && !mine) mine = own_provider(provider);
    if (kind && !mine) {
        *(uint64_t*)(param + CACHED_VERSION) = ~0ull;
        param = cache_get_original(provider, id);
        std::lock_guard<std::mutex> l(cached_mx);
        overridden_providers[id].insert(provider);
        return param;
    }
    if (!kind) {
        {
            std::lock_guard<std::mutex> l(cached_mx);
            auto& providers = overridden_providers[id];
            if (!providers.erase(provider)) return param;
            if (providers.empty()) c.stale = false;
        }
        *(uint64_t*)(param + CACHED_VERSION) = ~0ull;
        return cache_get_original(provider, id);
    }
    uint8_t& flags = *(uint8_t*)(param + CACHED_FLAGS);
    if (!(flags & 1) || !*(uintptr_t*)param) {
        uintptr_t vt = kind == CACHED_SWITCH ? vt_param_bool : vt_param_float;
        if (!vt) return param;
        *(uintptr_t*)param = vt;
        flags |= 1;
    }
    if (kind == CACHED_SWITCH) *(uint8_t*)(param + CACHED_VALUE) = c.value != 0;
    else *(float*)(param + CACHED_VALUE) = c.value;
    std::lock_guard<std::mutex> l(cached_mx);
    overridden_providers[id].insert(provider);
    return param;
}

inline void absolute_jump(uint8_t* at, uintptr_t target) {
    const uint8_t jmp[6] = {0xFF, 0x25, 0, 0, 0, 0};
    memcpy(at, jmp, 6);
    memcpy(at + 6, &target, 8);
}

inline bool install_cache_hook() {
    const uint8_t prologue[15] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18};
    if (cache_get_original) return true;
    if (!cache_get_fn || memcmp((const void*)cache_get_fn, prologue, sizeof prologue)) return false;
    auto* trampoline = (uint8_t*)VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!trampoline) return false;
    memcpy(trampoline, prologue, sizeof prologue);
    absolute_jump(trampoline + sizeof prologue, cache_get_fn + sizeof prologue);
    cache_get_original = (CacheGetFn)trampoline;
    uint8_t patch[sizeof prologue];
    absolute_jump(patch, (uintptr_t)&cache_get_hook);
    patch[14] = 0x90;
    DWORD old;
    VirtualProtect((void*)cache_get_fn, sizeof patch, PAGE_EXECUTE_READWRITE, &old);
    memcpy((void*)cache_get_fn, patch, sizeof patch);
    VirtualProtect((void*)cache_get_fn, sizeof patch, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)cache_get_fn, sizeof patch);
    return true;
}

inline void write_code(uintptr_t at, const uint8_t* bytes, size_t n) {
    DWORD old;
    VirtualProtect((void*)at, n, PAGE_EXECUTE_READWRITE, &old);
    memcpy((void*)at, bytes, n);
    VirtualProtect((void*)at, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)at, n);
}

inline bool lockpick_patched() { return lockpick_patch && !memcmp((const void*)lockpick_patch, SPOT_DISTANCE_ZERO, 4); }

inline void patch_lockpick(bool on) {
    if (lockpick_patch && lockpick_patched() != on) write_code(lockpick_patch, on ? SPOT_DISTANCE_ZERO : SPOT_DISTANCE_CLAMP, 4);
}

inline const uint8_t POUND_EXPOSURE_TEST[4] = {0x40, 0x0F, 0x97, 0xC7}, POUND_ALWAYS_HITS[4] = {0x40, 0xB7, 0x01, 0x90};

inline bool pound_always_hits() { return pound_exposure_check && !memcmp((const void*)pound_exposure_check, POUND_ALWAYS_HITS, 4); }

inline void patch_pound(bool on) {
    if (pound_exposure_check && pound_always_hits() != on) write_code(pound_exposure_check, on ? POUND_ALWAYS_HITS : POUND_EXPOSURE_TEST, 4);
}

inline bool forced_damage_blocked() { return forced_damage_jump && rdv<uint8_t>(forced_damage_jump) == 0x90; }

inline void block_forced_damage(bool on) {
    if (!forced_damage_jump || forced_damage_blocked() == on) return;
    const uint8_t conditional[2] = {0x0F, 0x84}, always[2] = {0x90, 0xE9};
    write_code(forced_damage_jump, on ? always : conditional, 2);
}

inline const char* const BLAST_SPITS[] = {"Throwable_Control_The_Horde", "Throwable_Control_The_Horde_Upgraded", "Throwable_Control_The_Horde_Spit_Pound",
                                           "Throwable_LightDisable_Spit", "Throwable_LightDisableUpgraded_Spit", "Throwable_LightDisable_Spit_Pound",
                                           "ZZZZZ_Throwable_Camo_Spit", "ZZZZZ_Throwable_Camo_Spit_Pound"};
inline const char* const TOXIC_SPITS[] = {"ZZZZZ_Throwable_Toxic_Spit", "ZZZZZ_Throwable_Toxic_Spit_Pound_Inner", "ZZZZZ_Throwable_Toxic_Spit_Pound_Outer"};
const int TOXIC_SPLASH_MIN = 0x468, TOXIC_SPLASH_MAX = 0x46c;
const float TOXIC_SPLASH_LIMIT = 20.0f;
struct SpitRadius { uintptr_t desc; const ItemInfo* item; float original; };
inline std::map<uintptr_t, SpitRadius> spit_radius_originals;

inline void remember_radius(uintptr_t desc, int off, const ItemInfo* item, float expected) {
    uintptr_t at = desc + off;
    float v = rdv<float>(at, NAN);
    if (!spit_radius_originals.count(at) && game::holds_item(desc, item) && v > 0 && (std::isnan(expected) ? v <= TOXIC_SPLASH_LIMIT : v == expected))
        spit_radius_originals[at] = {desc, item, v};
}

inline void apply_spit_radius(float factor) {
    for (auto it = spit_radius_originals.begin(); it != spit_radius_originals.end();) it = game::holds_item(it->second.desc, it->second.item) ? std::next(it) : spit_radius_originals.erase(it);
    const auto& range = g.stats[ST_DamageRange];
    if (factor != 1.0f && range.off >= 0 && range.is_float)
        for (const char* id : BLAST_SPITS)
            if (auto d = g.descs.find(id); d != g.descs.end()) remember_radius(d->second, range.off, game::lookup(id), game::lookup(id) ? game::lookup(id)->st[ST_DamageRange] : NAN);
    if (factor != 1.0f)
        for (const char* id : TOXIC_SPITS)
            if (auto d = g.descs.find(id); d != g.descs.end()) {
                float lo = rdv<float>(d->second + TOXIC_SPLASH_MIN, NAN), hi = rdv<float>(d->second + TOXIC_SPLASH_MAX, NAN);
                if (!(lo > 0 && hi >= lo && hi <= TOXIC_SPLASH_LIMIT)) continue;
                remember_radius(d->second, TOXIC_SPLASH_MIN, game::lookup(id), NAN);
                remember_radius(d->second, TOXIC_SPLASH_MAX, game::lookup(id), NAN);
            }
    for (auto& [at, radius] : spit_radius_originals) {
        float want = radius.original * factor;
        if (rdv<float>(at, NAN) != want) wr<float>(at, want);
    }
}

inline bool float_value(uintptr_t at) {
    uintptr_t vt = at ? rdv<uintptr_t>(at - PARAM_VALUE) : 0;
    return vt && (vt == vt_param_float || vt == vt_player_float);
}

inline void apply_overrides() {
    if (!alive(player)) return;
    auto containers = param_containers();
    if (containers != saved_containers) saved_bytes.clear(), saved_containers = containers;
    std::map<std::string, std::pair<float, bool>> want;
    for (auto& c : CHEATS) {
        if (!c.on) continue;
        for (auto& [name, v] : c.numbers) want[name] = {v, false};
        for (const char* name : c.switches) want[name] = {1, true};
        if (!strcmp(c.key, "z_spits"))
            for (const char* base : SPIT_REGEN)
                for (int players = 1; players <= 4; players++) want[base + std::to_string(players) + "v1"] = {0.05f, false};
    }
    for (auto& t : TWEAKS) {
        float factor = t.factor;
        if (factor == 1.0f || containers.empty() || !tweak_applies(t)) continue;
        for (const char* name : t.params) {
            float base = original_float(param_value(containers[0], name));
            if (std::isnan(base)) continue;
            auto it = want.find(name);
            float v = base * factor;
            if (it == want.end() || v > it->second.first) want[name] = {v, false};
        }
    }
    for (int type = 0; type < 8 && !containers.empty(); type++) {
        int extra = extra_skill_points[type];
        uintptr_t at = param_value(containers[0], SKILL_POINT_PARAMS[type]);
        if (!extra || !float_value(at)) continue;
        float base = original_float(at);
        if (!std::isnan(base)) want[SKILL_POINT_PARAMS[type]] = {std::max(0.0f, base + extra), false};
    }
    std::set<uintptr_t> touched;
    for (auto& [name, w] : want) set_param(name, w.first, w.second, containers, touched);
    apply_cached(want);
    if (is_on("ammo") && unlimited_ammo_flag) {
        uint8_t yes = 1;
        put_bytes(unlimited_ammo_flag, &yes, 1, touched);
    }
    item_overrides(touched);
    held_firearm_overrides(touched);
    keep_melee_reach();
    for (auto it = saved_bytes.begin(); it != saved_bytes.end();) {
        if (touched.count(it->first)) { ++it; continue; }
        auto& saved = it->second;
        std::vector<uint8_t> now(saved.written.size());
        bool still_ours = rd(it->first, now.data(), now.size()) && now == saved.written;
        if (still_ours) wr_bytes(it->first, saved.original.data(), saved.original.size());
        it = saved_bytes.erase(it);
    }
}

inline float scaled_var_float(uintptr_t self, uintptr_t name, uintptr_t scope, uintptr_t extra) {
    float v = original_var_float(self, name, scope, extra);
    const char* s = name ? *(const char**)name : nullptr;
    if (!s || strncmp(s, "f_", 2)) return v;
    float best = v;
    for (auto& t : TWEAKS)
        for (auto& var : t.vars)
            if (!strcmp(s, var.name) && t.factor != 1.0f && tweak_applies(t)) {
                float strength = std::clamp((t.factor - 1.0f) / (t.max - 1.0f), 0.0f, 1.0f);
                float moved = v + (var.at_max - v) * strength;
                if (std::fabs(moved - v) > std::fabs(best - v)) best = moved;
            }
    return best;
}

inline bool tweak_vars_used() {
    for (auto& t : TWEAKS)
        if (!t.vars.empty() && t.factor != 1.0f) return true;
    return false;
}

inline void install_var_hook() { visuals::install_var_hook(var_root, tweak_vars_used(), &scaled_var_float); }

inline void all_off() {
    for (auto& c : CHEATS) c.on = false;
    for (auto& t : TWEAKS) t.factor = 1.0f;
}

inline config::Profile current_profile() {
    config::Profile p;
    for (auto& ch : CHEATS)
        if (ch.on) p.cheats.push_back(ch.key);
    for (auto& t : TWEAKS)
        if (t.factor != 1.0f) p.tweaks.push_back({t.key, t.factor});
    return p;
}

inline void apply_profile(const config::Profile& p) {
    all_off();
    for (auto& key : p.cheats)
        if (auto* c = find(key)) c->on = true;
    for (auto& [key, factor] : p.tweaks)
        if (auto* t = find_tweak(key)) t->factor = std::clamp(factor, 1.0f, t->max);
}

inline bool profile_active(const config::Profile& p) {
    for (auto& c : CHEATS)
        if (c.on != (std::find(p.cheats.begin(), p.cheats.end(), c.key) != p.cheats.end())) return false;
    for (auto& t : TWEAKS) {
        auto it = std::find_if(p.tweaks.begin(), p.tweaks.end(), [&](auto& kv) { return kv.first == t.key; });
        float want = it == p.tweaks.end() ? 1.0f : std::clamp(it->second, 1.0f, t.max);
        if (fabsf(t.factor - want) > 0.01f) return false;
    }
    return true;
}

enum PresetEsp { ESP_LEGIT, ESP_RAGE };

struct Preset {
    const char* key;
    const char* role;
    const char* style;
    const char* summary;
    std::vector<const char*> cheats;
    std::vector<std::pair<const char*, float>> tweaks;
    PresetEsp esp;
};

inline const Preset PRESETS[] = {
    {"survivor_legit", "Survivor", "Legit",
     "A third more reach on death from above and the dropkick, a little more melee reach, endless grappling hook, a human spit dodge, longer UV and a quiet ESP.",
     {"hook", "evade_spit"},
     {{"uv_slow", 2.5f}, {"h_dfa", 3.5f}, {"h_dfa_pull", 3.5f}, {"h_dfa_height", 4.0f}, {"h_dropkick", 3.5f}, {"h_dropkick_angle", 3.5f}, {"h_kicks", 1.5f}, {"h_melee", 1.3f}},
     ESP_LEGIT},
    {"survivor_rage", "Survivor", "Rage",
     "God mode, endless stamina, UV, ammo and supplies, one hit kills, spit dodge, double speed and jump, and every death from above, kick and melee range at Max.",
     {"god", "stamina", "hook", "uv", "no_fall", "ammo", "no_reload", "supplies", "durability", "one_hit", "evade_spit"},
     {{"speed", 2.0f}, {"jump", 2.0f}, {"h_dfa", 10}, {"h_dfa_pull", 10}, {"h_dfa_height", 10}, {"h_dropkick", 10}, {"h_dropkick_angle", 10}, {"h_dropkick_height", 10}, {"h_kicks", 10}, {"h_melee", 10}},
     ESP_RAGE},
    {"hunter_legit", "Night Hunter", "Legit",
     "Slightly longer pounce, tackle, claws and ground pound, a ground pound that does not miss, a wider spit hit and a quiet ESP. Energy and cooldowns stay normal.",
     {"z_pound_hits"},
     {{"z_pounce", 3.0f}, {"z_tackle", 2.0f}, {"z_claws", 1.4f}, {"z_pound", 1.5f}, {"z_spit", 1.8f}},
     ESP_LEGIT},
    {"hunter_rage", "Night Hunter", "Rage",
     "Hunter god mode, endless energy and spits, no cooldowns, long camouflage, and pounce, tackle, claws, ground pound and spit hits at Max.",
     {"god", "z_energy", "z_cooldowns", "z_spits", "z_pound_hits", "z_camo"},
     {{"z_pounce", 10}, {"z_pound", 10}, {"z_tackle", 10}, {"z_claws", 10}, {"z_spit", 6}},
     ESP_RAGE},
};

inline config::Profile preset_profile(const Preset& p) {
    config::Profile out;
    for (const char* c : p.cheats) out.cheats.push_back(c);
    for (auto& [k, v] : p.tweaks) out.tweaks.push_back({k, v});
    return out;
}

inline bool preset_active(const Preset& p) {
    for (auto& c : CHEATS)
        if (c.on != (std::find_if(p.cheats.begin(), p.cheats.end(), [&](const char* k) { return !strcmp(k, c.key); }) != p.cheats.end())) return false;
    for (auto& t : TWEAKS) {
        auto it = std::find_if(p.tweaks.begin(), p.tweaks.end(), [&](auto& kv) { return !strcmp(kv.first, t.key); });
        float want = it == p.tweaks.end() ? 1.0f : std::clamp(it->second, 1.0f, t.max);
        if (fabsf(t.factor - want) > 0.01f) return false;
    }
    return true;
}

inline std::string cheat_key_id;
inline config::Profile cheat_key_before;

inline bool press_config_key(const std::string& id) {
    if (!id.compare(0, 7, "visual:")) return config::press_visual_key(id);
    if (id.compare(0, 6, "cheat:")) return false;
    std::string name = id.substr(6);
    auto& hidden = config::cfg.hidden_configs;
    auto preset = std::find_if(std::begin(PRESETS), std::end(PRESETS), [&](const Preset& p) { return name == p.key; });
    config::Profile p;
    if (preset != std::end(PRESETS)) {
        if (std::find(hidden.begin(), hidden.end(), name) != hidden.end()) return false;
        p = preset_profile(*preset);
    } else if (!config::load_profile(name, p)) return false;
    if (cheat_key_id == id) return apply_profile(cheat_key_before), cheat_key_id.clear(), true;
    if (cheat_key_id.empty()) cheat_key_before = current_profile();
    apply_profile(p);
    cheat_key_id = id;
    return true;
}

inline int active_count() {
    int n = 0;
    for (auto& c : CHEATS) n += c.on;
    for (auto& t : TWEAKS) n += t.factor != 1.0f;
    return n;
}

inline std::vector<std::string> active_lines() {
    std::vector<std::string> out;
    for (auto& c : CHEATS)
        if (c.on) out.push_back(c.label);
    for (auto& t : TWEAKS)
        if (t.factor != 1.0f) out.push_back(std::string(t.label) + " " + tweak_text(t, t.factor));
    return out;
}

inline int wheel_pick(float dx, float dy, int count) {
    const float DEAD_ZONE = 40, TURN = 6.28318531f;
    if (count <= 0 || dx * dx + dy * dy < DEAD_ZONE * DEAD_ZONE) return -1;
    float step = TURN / count, angle = atan2f(dx, -dy);
    if (angle < 0) angle += TURN;
    return (int)((angle + step / 2) / step) % count;
}

inline uintptr_t skill_container() {
    if (!alive(player)) return 0;
    uintptr_t own = rdv<uintptr_t>(player + PARAM_CONTAINER);
    return own ? own : rdv<uintptr_t>(params_root);
}

inline uintptr_t tree_record(int type) {
    uintptr_t trees = rdv<uintptr_t>(skill_container() + SKILL_TREES);
    return trees ? trees + type * TREE_RECORD : 0;
}
inline int tree_level(int type) { return tree_record(type) ? rdv<uint16_t>(tree_record(type) + TREE_LEVEL) : -1; }
inline int tree_max(int type) {
    int m = tree_record(type) ? rdv<uint16_t>(tree_record(type) + TREE_MAX) : 0;
    return m > 0 && m < 1000 ? m : 0;
}

inline std::map<int, uint32_t> xp_seen;
inline uintptr_t xp_seen_player = 0;

inline float skill_points(int type) {
    std::vector<uintptr_t> containers = param_containers();
    uintptr_t at = containers.empty() || type < 0 || type > 7 ? 0 : param_value(containers[0], SKILL_POINT_PARAMS[type]);
    return float_value(at) ? rdv<float>(at, NAN) : NAN;
}

inline uint32_t tree_xp(int type) { return tree_record(type) ? rdv<uint32_t>(tree_record(type) + TREE_XP) : 0; }
inline uint32_t tree_level_start(int type) { return tree_record(type) ? rdv<uint32_t>(tree_record(type) + TREE_LEVEL_START) : 0; }
inline uint32_t tree_span(int type) { return tree_record(type) ? rdv<uint32_t>(tree_record(type) + TREE_SPAN) : 0; }

const int NODE_KEY = -0x10, NODE_LEVEL = -0xa, NODE_LEFT = 0, NODE_RIGHT = 0x10, MAX_GAME_SKILLS = 2048;

inline void set_tree_progress(int type, float frac) {
    uintptr_t r = tree_record(type);
    if (!r || tree_level(type) >= tree_max(type) || !tree_span(type)) return;
    uint32_t span = tree_span(type);
    uint32_t xp = tree_level_start(type) + std::min(span - 1, (uint32_t)(std::clamp(frac, 0.0f, 1.0f) * span));
    logf_hook("skills: tree %d xp %u -> %u", type, rdv<uint32_t>(r + TREE_XP), xp);
    wr<uint32_t>(r + TREE_XP, xp);
    xp_seen.clear();
}

inline float tree_progress(int type) {
    uintptr_t r = tree_record(type);
    if (!r || tree_level(type) >= tree_max(type)) return 1;
    uint32_t start = rdv<uint32_t>(r + TREE_LEVEL_START), span = rdv<uint32_t>(r + TREE_SPAN), xp = rdv<uint32_t>(r + TREE_XP);
    return span ? std::clamp((float)((double)xp - start) / span, 0.0f, 1.0f) : 0;
}

inline uint8_t* xp_stub = nullptr;
const int XP_STUB_FACTOR = 0x100, XP_STUB_SCALE = 0x108, XP_STUB_COUNTS = 0x110, XP_SITE_BYTES = 16;
const int64_t XP_SCALE = 1000;
inline uint32_t xp_counts_seen[8] = {};

inline uint8_t* build_xp_stub(uintptr_t site) {
    auto* stub = (uint8_t*)VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!stub) return nullptr;
    std::vector<uint8_t> c;
    auto bytes = [&](std::initializer_list<uint8_t> b) { c.insert(c.end(), b); };
    auto rip_to = [&](int target) {
        int32_t d = target - (int)(c.size() + 4);
        for (int i = 0; i < 4; i++) c.push_back((uint8_t)(d >> (i * 8)));
    };
    auto absolute_jump = [&](uintptr_t to) {
        bytes({0xFF, 0x25, 0, 0, 0, 0});
        for (int i = 0; i < 8; i++) c.push_back((uint8_t)(to >> (i * 8)));
    };
    bytes({0x50, 0x52, 0x49, 0x63, 0xC7, 0x48, 0x0F, 0xAF, 0x05});
    rip_to(XP_STUB_FACTOR);
    bytes({0x48, 0x99, 0x48, 0xF7, 0x3D});
    rip_to(XP_STUB_SCALE);
    bytes({0x41, 0x89, 0xC7, 0x4C, 0x89, 0xF0, 0x83, 0xE0, 0x07, 0x48, 0x8D, 0x15});
    rip_to(XP_STUB_COUNTS);
    bytes({0xF0, 0xFF, 0x04, 0x82, 0x5A, 0x58, 0x45, 0x85, 0xFF, 0x7F, 0x0E});
    absolute_jump(site + 9 + rdv<int32_t>(site + 5));
    for (int i = 9; i < XP_SITE_BYTES; i++) c.push_back(rdv<uint8_t>(site + i));
    absolute_jump(site + XP_SITE_BYTES);
    memcpy(stub, c.data(), c.size());
    *(int64_t*)(stub + XP_STUB_FACTOR) = XP_SCALE;
    *(int64_t*)(stub + XP_STUB_SCALE) = XP_SCALE;
    return stub;
}

inline bool install_xp_hook() {
    if (xp_stub) return true;
    if (!xp_award_site || rdv<uint32_t>(xp_award_site) != 0x0FFF8545) return false;
    uint8_t* stub = build_xp_stub(xp_award_site);
    if (!stub) return false;
    uint8_t jump[XP_SITE_BYTES] = {0xFF, 0x25, 0, 0, 0, 0};
    memcpy(jump + 6, &stub, 8);
    jump[14] = jump[15] = 0x90;
    DWORD old;
    if (!VirtualProtect((void*)xp_award_site, XP_SITE_BYTES, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy((void*)xp_award_site, jump, XP_SITE_BYTES);
    VirtualProtect((void*)xp_award_site, XP_SITE_BYTES, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)xp_award_site, XP_SITE_BYTES);
    xp_stub = stub;
    return true;
}

inline void set_xp_factor(float factor) {
    if (factor != 1.0f) install_xp_hook();
    if (xp_stub) *(volatile int64_t*)(xp_stub + XP_STUB_FACTOR) = (int64_t)llroundf(factor * XP_SCALE);
}

inline bool xp_awarded_by_hook(int type) {
    if (!xp_stub || type < 0 || type > 7) return false;
    uint32_t now = ((volatile uint32_t*)(xp_stub + XP_STUB_COUNTS))[type];
    bool changed = now != xp_counts_seen[type];
    xp_counts_seen[type] = now;
    return changed;
}

inline void level_up_with_xp(int type) {
    uintptr_t container = skill_container(), r = tree_record(type);
    if (!container || !r || !level_from_xp_fn || tree_level(type) >= tree_max(type)) return;
    uint32_t next = rdv<uint32_t>(r + TREE_LEVEL_START) + rdv<uint32_t>(r + TREE_SPAN);
    if (rdv<uint32_t>(r + TREE_XP) < next) wr<uint32_t>(r + TREE_XP, next);
    ((void(__fastcall*)(uintptr_t, int))level_from_xp_fn)(container, type);
    xp_seen.clear();
}

const int TREES_CHANGED_ON_LOAD = 3;

inline void boost_xp(float factor) {
    uintptr_t container = skill_container();
    if (factor <= 1.0f || !container || !level_from_xp_fn || player != xp_seen_player) xp_seen.clear();
    xp_seen_player = player;
    if (factor <= 1.0f || !container || !level_from_xp_fn) return;
    std::map<int, uint32_t> now;
    for (auto& t : TREES)
        if (tree_max(t.type)) now[t.type] = rdv<uint32_t>(tree_record(t.type) + TREE_XP);
    int gained = 0;
    std::set<int> hooked;
    for (auto& [type, xp] : now) {
        gained += xp_seen.count(type) && xp > xp_seen[type];
        if (xp_awarded_by_hook(type)) hooked.insert(type);
    }
    if (gained < TREES_CHANGED_ON_LOAD)
        for (auto& [type, xp] : now) {
            if (!xp_seen.count(type) || xp <= xp_seen[type] || hooked.count(type) || tree_level(type) >= tree_max(type)) continue;
            double boosted = xp_seen[type] + (double)(xp - xp_seen[type]) * factor;
            xp = (uint32_t)std::min(boosted, (double)INT32_MAX);
            wr<uint32_t>(tree_record(type) + TREE_XP, xp);
            ((void(__fastcall*)(uintptr_t, int))level_from_xp_fn)(container, type);
            xp = rdv<uint32_t>(tree_record(type) + TREE_XP);
        }
    xp_seen.swap(now);
}

inline void set_tree_level(int type, int level) {
    uintptr_t container = skill_container();
    if (!container || !set_level_fn || !tree_max(type)) return;
    level = std::clamp(level, 0, tree_max(type));
    logf_hook("skills: tree %d level %d -> %d", type, tree_level(type), level);
    ((void(__fastcall*)(uintptr_t, int16_t, int))set_level_fn)(container, (int16_t)level, type);
    wr<uint32_t>(tree_record(type) + TREE_XP, tree_level_start(type));
    xp_seen.clear();
}

const int SKILL_NAME = 0x08, SKILL_MAX_LEVEL = 0x1c, SKILL_LIST = 0x30, SKILL_COUNT = 0x38, LEARNED_SKILLS = 0xd8;
inline std::vector<int> skill_slots;
inline std::mutex skills_mx;
inline std::vector<int> skill_levels;

inline int game_skill_count() {
    int n = skill_manager ? rdv<int>(skill_manager + SKILL_COUNT) : 0;
    return n > 0 && n < MAX_GAME_SKILLS ? n : 0;
}

inline uintptr_t game_skill(int index) { return rdv<uintptr_t>(rdv<uintptr_t>(skill_manager + SKILL_LIST) + index * 8); }

inline void map_skills() {
    int n = game_skill_count();
    if (!n || skill_slots.size() == std::size(SKILLS)) return;
    std::map<std::string, int> by_name;
    for (int i = 0; i < n; i++) {
        char name[64] = {};
        if (rd(rdv<uintptr_t>(game_skill(i) + SKILL_NAME), name, sizeof name - 1)) by_name[name] = i;
    }
    std::vector<int> slots;
    for (auto& s : SKILLS) {
        auto it = by_name.find(s.id);
        slots.push_back(it == by_name.end() ? -1 : it->second);
    }
    skill_slots = slots;
}

inline std::map<int, int> learned_skills(uintptr_t container) {
    std::map<int, int> out;
    std::vector<uintptr_t> todo{rdv<uintptr_t>(container + LEARNED_SKILLS)};
    while (!todo.empty() && out.size() < MAX_GAME_SKILLS) {
        uintptr_t node = todo.back();
        todo.pop_back();
        if (node < 0x10000) continue;
        int key = rdv<int16_t>(node + NODE_KEY, -1), level = rdv<int16_t>(node + NODE_LEVEL);
        if (key < 0 || out.count(key)) continue;
        out[key] = level;
        todo.push_back(rdv<uintptr_t>(node + NODE_LEFT));
        todo.push_back(rdv<uintptr_t>(node + NODE_RIGHT));
    }
    return out;
}

inline void read_skill_levels() {
    map_skills();
    uintptr_t container = skill_container();
    std::vector<int> levels(std::size(SKILLS), -1);
    if (container && skill_slots.size() == std::size(SKILLS)) {
        auto learned = learned_skills(container);
        for (size_t i = 0; i < levels.size(); i++)
            if (skill_slots[i] >= 0) levels[i] = learned.count(skill_slots[i]) ? learned[skill_slots[i]] : 0;
    }
    std::lock_guard<std::mutex> l(skills_mx);
    skill_levels.swap(levels);
}

inline std::vector<int> skill_levels_now() {
    std::lock_guard<std::mutex> l(skills_mx);
    return skill_levels;
}

inline int skill_index(const char* id) {
    for (size_t i = 0; i < std::size(SKILLS); i++)
        if (!strcmp(SKILLS[i].id, id)) return (int)i;
    return -1;
}

inline int skill_level(int i) {
    uintptr_t container = skill_container();
    if (!container || i < 0 || (size_t)i >= skill_slots.size() || skill_slots[i] < 0) return -1;
    auto learned = learned_skills(container);
    auto it = learned.find(skill_slots[i]);
    return it == learned.end() ? 0 : it->second;
}

inline void set_skill_level(int i, int level) {
    uintptr_t container = skill_container();
    int now = skill_level(i);
    if (now < 0 || !add_skill_fn || !remove_skill_fn) return;
    uint16_t slot = (uint16_t)skill_slots[i];
    int max = rdv<uint16_t>(game_skill(slot) + SKILL_MAX_LEVEL);
    level = std::clamp(level, 0, std::max(1, max));
    if (level == now) return;
    logf_hook("skills: %s level %d -> %d", SKILLS[i].id, now, level);
    if (level < now) ((void(__fastcall*)(uintptr_t, uint16_t))remove_skill_fn)(container, slot), now = 0;
    using AddSkill = int(__fastcall*)(uintptr_t, uint16_t, int, bool, bool);
    for (; now < level; now++) ((AddSkill)add_skill_fn)(container, slot, 0, false, true);
}

inline void learn_skill(int i, int depth = 0) {
    if (i < 0 || depth > 16) return;
    for (const char* need : SKILLS[i].needs)
        if (need && skill_level(skill_index(need)) == 0) learn_skill(skill_index(need), depth + 1);
    if (skill_level(i) == 0) set_skill_level(i, 1);
}

inline void forget_skill(int i, int depth = 0) {
    if (i < 0 || depth > 16) return;
    for (size_t k = 0; k < std::size(SKILLS); k++)
        for (const char* need : SKILLS[k].needs)
            if (need && !strcmp(need, SKILLS[i].id) && skill_level((int)k) > 0) forget_skill((int)k, depth + 1);
    set_skill_level(i, 0);
}

inline int spent_points(int tree, const std::vector<int>& levels) {
    int spent = 0;
    for (size_t i = 0; i < std::size(SKILLS) && i < levels.size(); i++)
        if (SKILLS[i].tree == tree && levels[i] > 0) spent += SKILLS[i].cost * levels[i];
    return spent;
}

inline void set_whole_tree(int tree, bool learned) {
    for (size_t i = 0; i < std::size(SKILLS) && skill_slots.size() == std::size(SKILLS); i++)
        if (SKILLS[i].tree == tree && skill_slots[i] >= 0) {
            if (!learned) set_skill_level((int)i, 0);
            else set_skill_level((int)i, std::max(1, (int)rdv<uint16_t>(game_skill(skill_slots[i]) + SKILL_MAX_LEVEL)));
        }
}

inline bool is_health_module(uintptr_t m) {
    uintptr_t vt = rdv<uintptr_t>(m);
    return vt && (vt == g.vt_health[0] || vt == g.vt_health[1] || vt == g.vt_health[2]);
}

inline bool is_enemy_module(uintptr_t m) {
    uintptr_t owner = rdv<uintptr_t>(m + MODULE_OWNER);
    return is_health_module(m) && owner && owner != player && g.vt_human &&
           slot(owner, SLOT_HEALTH) == rdv<uintptr_t>(g.vt_human + SLOT_HEALTH * 8);
}

inline bool owned_by_nest(uintptr_t owner) {
    if (!vt_nest_logic) return false;
    for (int off = 0; off < AI_FIELDS; off += 8) {
        uintptr_t field = rdv<uintptr_t>(owner + off);
        if (field > 0x10000 && rdv<uintptr_t>(field) == vt_nest_logic) return true;
    }
    return false;
}

inline bool is_nest_module(uintptr_t m) {
    {
        std::lock_guard<std::mutex> l(modules_mx);
        auto it = nest_modules.find(m);
        if (it != nest_modules.end()) return it->second;
    }
    bool nest = owned_by_nest(rdv<uintptr_t>(m + MODULE_OWNER));
    std::lock_guard<std::mutex> l(modules_mx);
    nest_modules[m] = nest;
    return nest;
}

inline void keep_enemy_modules(const std::vector<std::vector<uintptr_t>>& lists) {
    std::vector<uintptr_t> found;
    std::map<uintptr_t, bool> nests;
    for (auto& list : lists)
        for (uintptr_t m : list)
            if (is_enemy_module(m)) {
                found.push_back(m);
                nests[m] = owned_by_nest(rdv<uintptr_t>(m + MODULE_OWNER));
            }
    std::lock_guard<std::mutex> l(modules_mx);
    enemy_modules.swap(found);
    nest_modules.swap(nests);
}

inline std::atomic<DWORD> module_hook_at{0};
const DWORD MODULE_HOOK_STALE = 5000;

inline bool module_hook_live() { DWORD at = module_hook_at.load(std::memory_order_relaxed); return at && GetTickCount() - at < MODULE_HOOK_STALE; }

inline void scan_enemies() { keep_enemy_modules(game::scan({std::begin(g.vt_health), std::end(g.vt_health)})); }

inline void weaken_enemies() {
    std::lock_guard<std::mutex> l(modules_mx);
    for (uintptr_t m : enemy_modules) {
        float cur = rdv<float>(m + MODULE_HEALTH, NAN);
        if (is_enemy_module(m) && !nest_modules[m] && cur > ONE_HIT_HEALTH && cur < 1e7f) wr<float>(m + MODULE_HEALTH, ONE_HIT_HEALTH);
    }
}

inline bool is_ammo(const game::Item& it) { return it.info && strstr(it.info->id, "Ammo"); }

inline std::set<uintptr_t> items_present(uintptr_t inv) {
    uintptr_t arr = rdv<uintptr_t>(inv + 0x40);
    uint32_t n = rdv<uint32_t>(inv + 0x48);
    std::set<uintptr_t> present;
    for (uint32_t i = 0; i < n && i < 4000; i++) present.insert(rdv<uintptr_t>(arr + i * 8));
    return present;
}

inline void keep_stacks(bool ammo, bool supplies) {
    if (!ammo && !supplies) return stack_floor.clear();
    for (auto& inv : g.invs) {
        if (inv.kind == game::K_STASH) continue;
        auto present = items_present(inv.obj);
        for (auto& it : inv.items) {
            bool wanted = is_ammo(it) ? ammo : supplies;
            if (!wanted || !it.info || !(is_ammo(it) || it.info->st[ST_MaxStackCount] > 1) || !present.count(it.addr)) continue;
            int cur = game::count(it);
            auto f = stack_floor.find(it.addr);
            if (f == stack_floor.end()) f = stack_floor.emplace(it.addr, std::max(cur, 2)).first;
            else if (cur > f->second) f->second = cur;
            if (cur < f->second) game::set_count(it, f->second);
        }
    }
}

inline std::mutex edits_mx;
inline std::map<std::string, std::map<std::string, float>> weapon_edits;

inline void set_weapon_edits(const std::map<std::string, std::map<std::string, float>>& edits) {
    std::lock_guard<std::mutex> l(edits_mx);
    weapon_edits = edits;
}

inline int stat_index(const std::string& key) {
    for (int s = 0; s < ST_COUNT; s++)
        if (key == STAT_KEYS[s]) return s;
    return -1;
}

inline const char SLOTS_KEY[] = "CraftingSlots", EFFECT_KEY[] = "Effect";
inline std::string effect_key(int type) { return EFFECT_KEY + std::to_string(type); }
inline int effect_type(const std::string& key) {
    size_t n = strlen(EFFECT_KEY);
    return key.size() > n && !key.compare(0, n, EFFECT_KEY) ? atoi(key.c_str() + n) : -1;
}

inline void apply_weapon_edits() {
    std::lock_guard<std::mutex> l(edits_mx);
    for (auto& [id, stats] : weapon_edits) {
        auto d = g.descs.find(id);
        if (d == g.descs.end() || !game::holds_item(d->second, game::lookup(id.c_str()))) continue;
        for (auto& [key, v] : stats) {
            int type = effect_type(key);
            if (key == SLOTS_KEY && game::upgrade_slots(d->second) != (int)v) game::set_upgrade_slots(d->second, (int)v);
            if (type >= 0 && game::mod_effect_level(d->second, type) != (int)v && game::set_mod_effect(d->second, type, (int)v)) game::rebuild_items_with_mod(d->second);
            int s = stat_index(key);
            auto done = g.stat_overrides.find({d->second, s});
            if (s >= 0 && (done == g.stat_overrides.end() || done->second != v)) game::set_stat(d->second, s, v);
        }
    }
}

const int DATA_CONTEXT = 0x18, DATA_CURRENT_CONDITION = 0x04, DATA_BASE = DATA_CONTEXT + game::CONTEXT_BASE, DATA_BASE_ID = 0x90;
const int DESC_ID = 0x58, DESC_FLAGS = 0x2ee, DESC_LEVEL_DAMAGE = 0x10;
const char* const DROP_ITEM_CODE = "48 8B C4 48 89 58 10 48 89 70 18 48 89 78 20 55 41 54 41 56 48 8D A8 18 FF FF FF 48 81 EC D0 01 00 00 0F 29 70 D8 48 8B DA";
const uint8_t DROP_ITEM_PROLOGUE[] = {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48, 0x89, 0x70, 0x18, 0x48, 0x89, 0x78, 0x20};
using DropItemFn = uintptr_t(__fastcall*)(uintptr_t data, uintptr_t owner, int reason);
inline uintptr_t drop_item_fn = 0;
inline DropItemFn drop_item_original = nullptr;

struct CarriedEdit { uintptr_t base; float damage, base_damage, condition, base_condition; };
inline std::mutex carried_mx;
inline std::map<uintptr_t, CarriedEdit> carried_edits;

inline float ratio_gap(float a, float b) { return std::fabs(std::log(std::max(a, 0.01f) / std::max(b, 0.01f))); }

inline CarriedEdit pick_carrier(uintptr_t desc) {
    const ItemInfo* own = game::str_at(rdv<uintptr_t>(desc + g.desc_name));
    if (!own || !own->melee || rdv<uint8_t>(desc + DESC_FLAGS) & DESC_LEVEL_DAMAGE) return {};
    auto stock = [](const ItemInfo* info, int stat) { return std::isfinite(info->st[stat]) ? info->st[stat] : 0.0f; };
    auto wanted = [&](int stat) {
        auto it = g.stat_overrides.find({desc, stat});
        return it != g.stat_overrides.end() ? it->second : stock(own, stat);
    };
    float damage = wanted(ST_Damage), force = wanted(ST_Force), condition = wanted(ST_Condition);
    const float DAMAGE_WEIGHT = 16;
    auto gap = [&](const ItemInfo* base) {
        return DAMAGE_WEIGHT * ratio_gap(std::max(stock(own, ST_Damage), stock(base, ST_Damage)), damage) +
               ratio_gap(std::max(stock(own, ST_Force), stock(base, ST_Force)), force) + ratio_gap(stock(base, ST_Condition), condition);
    };
    CarriedEdit best{};
    float least = gap(own);
    for (auto& [id, d] : g.descs) {
        const ItemInfo* info = game::lookup(id.c_str());
        if (d == desc || !info || !info->melee || !(stock(info, ST_Damage) > 0) || !(stock(info, ST_Condition) > 0)) continue;
        if (rdv<uintptr_t>(d) != rdv<uintptr_t>(desc) || !game::holds_item(d, info)) continue;
        float off = gap(info);
        if (off < least) least = off, best = {d, damage, stock(info, ST_Damage), condition, stock(info, ST_Condition)};
    }
    return best;
}

inline void plan_carried_edits() {
    static std::map<std::pair<uintptr_t, int>, float> planned;
    if (planned == g.stat_overrides) return;
    planned = g.stat_overrides;
    std::map<uintptr_t, CarriedEdit> plan;
    for (auto& [key, value] : planned) {
        auto [desc, stat] = key;
        if ((stat != ST_Damage && stat != ST_Force && stat != ST_Condition) || plan.count(desc) || !game::desc_alive(desc)) continue;
        if (CarriedEdit c = pick_carrier(desc); c.base) plan[desc] = c;
    }
    std::lock_guard<std::mutex> l(carried_mx);
    carried_edits.swap(plan);
}

inline CarriedEdit carrier_for(uintptr_t data) {
    std::lock_guard<std::mutex> l(carried_mx);
    auto it = carried_edits.find(rdv<uintptr_t>(data + DATA_CONTEXT + game::CONTEXT_DESC));
    if (it == carried_edits.end() || !game::desc_alive(it->second.base)) return {};
    uintptr_t had = rdv<uintptr_t>(data + DATA_BASE);
    const ItemInfo* info = had ? game::str_at(rdv<uintptr_t>(had + g.desc_name)) : nullptr;
    return info && info->st[ST_Damage] >= it->second.base_damage ? CarriedEdit{} : it->second;
}

inline uintptr_t __fastcall drop_item_hook(uintptr_t data, uintptr_t owner, int reason) {
    CarriedEdit c = carrier_for(data);
    if (!c.base) return drop_item_original(data, owner, reason);
    uintptr_t base = rdv<uintptr_t>(data + DATA_BASE);
    uint32_t base_id = rdv<uint32_t>(data + DATA_BASE_ID);
    float condition = rdv<float>(data + DATA_CURRENT_CONDITION);
    wr<uintptr_t>(data + DATA_BASE, c.base);
    wr<uint32_t>(data + DATA_BASE_ID, rdv<uint32_t>(c.base + DESC_ID));
    if (c.condition > 0) wr<float>(data + DATA_CURRENT_CONDITION, std::max(condition, condition / c.condition * c.base_condition));
    uintptr_t dropped = drop_item_original(data, owner, reason);
    wr<uintptr_t>(data + DATA_BASE, base);
    wr<uint32_t>(data + DATA_BASE_ID, base_id);
    wr<float>(data + DATA_CURRENT_CONDITION, condition);
    const ItemInfo* info = game::str_at(rdv<uintptr_t>(c.base + g.desc_name));
    logf_hook("drop: edited weapon carries the stats of %s for other players, damage %g of %g", info ? info->id : "?", c.base_damage, c.damage);
    return dropped;
}

inline bool install_drop_item_hook() {
    if (!drop_item_original && drop_item_fn)
        drop_item_original = (DropItemFn)game::detour(drop_item_fn, DROP_ITEM_PROLOGUE, sizeof DROP_ITEM_PROLOGUE, (const void*)&drop_item_hook);
    return drop_item_original;
}

inline void keep_durability(bool on) {
    if (!on) return condition_floor.clear();
    std::map<uintptr_t, float> kept;
    for (auto& inv : g.invs) {
        if (inv.kind != game::K_BACKPACK) continue;
        for (uintptr_t addr : items_present(inv.obj)) {
            const ItemInfo* info = game::resolve(addr, g.rule);
            if (!info || !(info->st[ST_Condition] > 0)) continue;
            float cur = rdv<float>(addr + ITEM_CONDITION, NAN);
            if (!(cur > 0)) continue;
            auto f = condition_floor.find(addr);
            float floor = f == condition_floor.end() ? cur : std::max(cur, f->second);
            if (cur < floor) wr<float>(addr + ITEM_CONDITION, floor);
            kept[addr] = floor;
        }
    }
    condition_floor.swap(kept);
}

extern "C" {
uintptr_t fatrainer_update_original[3] = {};
void fatrainer_update_hook0();
void fatrainer_update_hook1();
void fatrainer_update_hook2();
}

inline void install_update_hooks() {
    void (*hooks[3])() = {fatrainer_update_hook0, fatrainer_update_hook1, fatrainer_update_hook2};
    for (int i = 0; i < 3; i++) {
        if (!g.vt_health[i]) continue;
        auto at = (uintptr_t*)(g.vt_health[i] + SLOT_MODULE_UPDATE * 8);
        if (*at == (uintptr_t)hooks[i] || !in_game_module(*at)) continue;
        fatrainer_update_original[i] = *at;
        DWORD old;
        VirtualProtect(at, 8, PAGE_READWRITE, &old);
        *at = (uintptr_t)hooks[i];
        VirtualProtect(at, 8, old, &old);
    }
}

struct Vec3 { float x, y, z; };
using GetPositionFn = Vec3* (*)(uintptr_t, Vec3*);
using SetPositionFn = void (*)(uintptr_t, const Vec3*);
using FieldIntFn = uintptr_t (*)(uintptr_t, const char*, int*);
using FieldBoolFn = uintptr_t (*)(uintptr_t, const char*, bool*);
using RequestOwnershipFn = void (*)(uintptr_t);
inline RequestOwnershipFn request_ownership = nullptr;
inline GetPositionFn get_position = nullptr;
inline SetPositionFn set_position = nullptr;
inline FieldIntFn field_int = nullptr, field_enum = nullptr;
inline FieldBoolFn field_bool = nullptr;
inline uintptr_t float_field_editor = 0;
using FieldVec3Fn = uintptr_t (*)(uintptr_t, const char*, Vec3*);
using RaytraceFn = uint8_t (*)(uintptr_t, uint8_t, void*, const Vec3*, Vec3*, uint16_t, uintptr_t, uint32_t, uint32_t, int32_t);
using TerrainHeightFn = float (*)(uintptr_t, float, float);
inline FieldVec3Fn field_vec3 = nullptr;
inline RaytraceFn raytrace = nullptr;
inline Vec3*(__fastcall* bone_position)(uintptr_t model, Vec3* out, uint8_t bone) = nullptr;
inline TerrainHeightFn terrain_height = nullptr;
const char FIELD_VEC3_EXPORT[] = "?GetFieldVec3@CRTTIObject@@QEBAPEBVCRTTIFieldVec3@@PEBDAEAVvec3@@@Z";
const char RAYTRACE_EXPORT[] = "?Raytrace@IGSObject@@QEAAEEPEAUSCollision@@AEBVvec3@@AEAV3@GPEAVIControlObject@@IIH@Z";
const char TERRAIN_HEIGHT_EXPORT[] = "?TerrainHeight@ILevel@@QEAAMMM@Z";

using EngineGetterFn = uintptr_t (*)(uintptr_t);
inline EngineGetterFn active_level = nullptr, view_camera = nullptr, object_level = nullptr;
const size_t GS_LEVEL = 0x20;

const int SCENE_NODE = 0x48, SCENE_LEVEL = 0xa8;

inline bool placed_in_level(uintptr_t object) {
    uintptr_t scene = rdv<uintptr_t>(object + GS_LEVEL), node, level;
    return scene && rd(scene + SCENE_NODE, &node, sizeof node) && (!node || rd(node + SCENE_LEVEL, &level, sizeof level));
}

inline uintptr_t current_level() {
    if (object_level && player && rdv<uintptr_t>(player) == g.vt_player && placed_in_level(player)) return object_level(player);
    uintptr_t game_object = profile_root ? rdv<uintptr_t>(profile_root) : 0;
    return game_object && active_level ? active_level(game_object) : 0;
}
struct EngineVector { uintptr_t* data; uint32_t size, capacity; };
using FindInRadiusFn = bool (*)(uintptr_t, EngineVector*, const Vec3*, float, uintptr_t, bool, int*);
inline FindInRadiusFn find_in_radius = nullptr;

inline void locate_engine(HMODULE engine) {
    if (!engine) return;
    active_level = (EngineGetterFn)GetProcAddress(engine, "?GetActiveLevel@IGame@@QEAAPEAVILevel@@XZ");
    object_level = (EngineGetterFn)GetProcAddress(engine, "?GetLevel@IGSObject@@QEBAPEAVILevel@@XZ");
    view_camera = (EngineGetterFn)GetProcAddress(engine, "?GetFirstActiveViewCamera@ILevel@@QEAAPEAVIBaseCamera@@XZ");
    find_in_radius = (FindInRadiusFn)GetProcAddress(
        engine, "?FindObjectsInRadius@ILevel@@QEAA_NPEAV?$vector@PEAVIControlObject@@@ttl@@AEBVvec3@@MPEBVCRTTI@@_NPEAH@Z");
    get_position = (GetPositionFn)GetProcAddress(engine, "?GetWorldPosition@IControlObject@@QEBA?AVvec3@@XZ");
    anim_bind_of = (decltype(anim_bind_of))GetProcAddress(engine, "?GetAnimBind@IModelObject@@QEAAPEAVIAnimBind@@XZ");
    set_position = (SetPositionFn)GetProcAddress(engine, "?SetWorldPosition@IControlObject@@QEAAXAEBVvec3@@@Z");
    field_int = (FieldIntFn)GetProcAddress(engine, "?GetFieldInt@CRTTIObject@@QEBAPEBVCRTTIFieldInt@@PEBDAEAH@Z");
    field_enum = (FieldIntFn)GetProcAddress(engine, "?GetFieldEnum@CRTTIObject@@QEBAPEBVCRTTIFieldEnum@@PEBDAEAH@Z");
    field_bool = (FieldBoolFn)GetProcAddress(engine, "?GetFieldBool@CRTTIObject@@QEBAPEBVCRTTIFieldBool@@PEBDAEA_N@Z");
    request_ownership = (RequestOwnershipFn)GetProcAddress(engine, "?RequestOwnership@IGSObject@@QEAAXXZ");
    float_field_editor = (uintptr_t)GetProcAddress(engine, "?GetFieldFloatEditor@CRTTIObject@@UEBAPEBVCRTTIFieldFloat@@PEBDAEAM@Z");
    field_vec3 = (FieldVec3Fn)GetProcAddress(engine, FIELD_VEC3_EXPORT);
    raytrace = (RaytraceFn)GetProcAddress(engine, RAYTRACE_EXPORT);
    bone_position = (decltype(bone_position))GetProcAddress(engine, "?GetBoneJointPos@IModelObject@@QEBA?AVvec3@@E@Z");
    terrain_height = (TerrainHeightFn)GetProcAddress(engine, TERRAIN_HEIGHT_EXPORT);
}

const int CONTROL_ENTITY = 0x8, ENTITY_NODE = 0xe8, NODE_FLAGS = 0x28;
inline bool position_of(uintptr_t control, Vec3* out) {
    *out = {NAN, NAN, NAN};
    uintptr_t entity = rdv<uintptr_t>(control + CONTROL_ENTITY), node = rdv<uintptr_t>(entity + ENTITY_NODE);
    uint32_t flags;
    if (!get_position || !node || !rd(node + NODE_FLAGS, &flags, sizeof flags)) return false;
    get_position(control, out);
    return std::isfinite(out->x);
}

inline DWORD last_prison_tick = 0;

inline uintptr_t follow_jump(uintptr_t fn) {
    uint8_t op[2];
    if (!rd(fn, op, 2) || op[0] != 0xFF || op[1] != 0x25) return fn;
    return rdv<uintptr_t>(fn + 6 + rdv<int32_t>(fn + 2));
}

inline bool reflected(uintptr_t object) { return float_field_editor && follow_jump(slot(object, SLOT_FLOAT_FIELD_EDITOR)) == float_field_editor; }

inline Vec3 player_position() {
    Vec3 p{NAN, NAN, NAN};
    if (alive(player) && g.player_control >= 0) position_of(player + g.player_control, &p);
    return p;
}

inline const uint8_t PHYSICS_POSITION_START[12] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x56, 0x48, 0x83, 0xEC, 0x40, 0x8B, 0x02};

inline bool move_body(Vec3 to) {
    uintptr_t fn = slot(player, SLOT_PHYSICS_POSITION);
    uint8_t start[sizeof PHYSICS_POSITION_START];
    if (!in_game_module(fn) || !rd(fn, start, sizeof start) || memcmp(start, PHYSICS_POSITION_START, sizeof start)) return false;
    ((void (*)(uintptr_t, const Vec3*))fn)(player, &to);
    return true;
}

inline bool teleport(Vec3 to, bool quiet = false) {
    if (!alive(player) || !set_position || g.player_control < 0 || !std::isfinite(to.x)) return false;
    Vec3 from = player_position();
    bool body = move_body(to);
    set_position(player + g.player_control, &to);
    Vec3 now = player_position();
    if (!quiet) logf_hook("teleport: from %.1f %.1f %.1f to %.1f %.1f %.1f, now %.1f %.1f %.1f, body %s", from.x, from.y, from.z, to.x, to.y, to.z, now.x, now.y,
              now.z, body ? "moved" : "missing");
    return true;
}

const uint8_t RAY_SOLID = 0x37;
const float RAY_SLACK = 0.5f;

inline bool ground_below(Vec3 from, float depth, float* y) {
    uintptr_t world = alive(player) ? rdv<uintptr_t>(player + GS_LEVEL) : 0;
    if (!raytrace || !world || !std::isfinite(from.x) || !std::isfinite(from.y) || !std::isfinite(from.z)) return false;
    Vec3 to{from.x, from.y - depth, from.z};
    if (!raytrace(player, RAY_SOLID, nullptr, &from, &to, 0, g.player_control >= 0 ? player + g.player_control : 0, 0, 0, 0)) return false;
    if (!(to.y <= from.y && to.y > from.y - depth + 0.01f) || std::fabs(to.x - from.x) > RAY_SLACK || std::fabs(to.z - from.z) > RAY_SLACK) return false;
    *y = to.y;
    return true;
}

inline bool terrain_below(Vec3 at, float* y) {
    uintptr_t level = terrain_height && std::isfinite(at.x) && std::isfinite(at.z) ? current_level() : 0;
    float h = level ? terrain_height(level, at.x, at.z) : 0;
    if (!std::isfinite(h) || h == 0) return false;
    *y = h;
    return true;
}

inline float distance(Vec3 a, Vec3 b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }

const float LINE_SLACK = 0.7f, SIGHT_COS = 0.5f;

inline bool clear_line(Vec3 from, Vec3 at) {
    if (!raytrace || !alive(player)) return true;
    Vec3 to = at;
    if (!raytrace(player, RAY_SOLID, nullptr, &from, &to, 0, g.player_control >= 0 ? player + g.player_control : 0, 0, 0, 0)) return true;
    return distance(to, at) < LINE_SLACK;
}

inline float facing(const float m[16], Vec3 eye, Vec3 at) {
    Vec3 f{m[12], m[13], m[14]}, d{at.x - eye.x, at.y - eye.y, at.z - eye.z};
    float size = distance(f, {}) * distance(d, {});
    return size > 1e-6f ? (f.x * d.x + f.y * d.y + f.z * d.z) / size : 1;
}

inline bool in_sight(const float m[16], Vec3 eye, Vec3 at) { return facing(m, eye, at) > SIGHT_COS && clear_line(eye, at); }


const int RANK_TITLES = 11, RANK_WINS_PER_TITLE = 3;
const float RANK_TITLE_GROWTH = 1.3f;

inline int rank_start(int title) {
    int edge = 0;
    for (int i = 0; i < title && i < RANK_TITLES; i++) edge = (int)(powf(RANK_TITLE_GROWTH, (float)i) * (RANK_WINS_PER_TITLE * 100) + (float)edge);
    return edge;
}

inline int rank_title(int points) {
    for (int i = 0; i < RANK_TITLES; i++)
        if (points < rank_start(i + 1)) return i;
    return RANK_TITLES;
}

inline int pvp_rank(bool zombie) {
    uintptr_t p = game_profile();
    return p ? rdv<int>(p + (zombie ? PROFILE_RANK_ZOMBIE : PROFILE_RANK_HUMAN), -1) : -1;
}

inline void set_pvp_rank(bool zombie, int rank) {
    uintptr_t p = game_profile();
    if (!p) return;
    rank = std::max(rank, 0);
    int old = pvp_rank(zombie), mirrored = 0;
    wr<int>(p + (zombie ? PROFILE_RANK_ZOMBIE : PROFILE_RANK_HUMAN), rank);
    int field = zombie ? PLAYER_RANK_ZOMBIE : PLAYER_RANK_HUMAN;
    for (uintptr_t lp : g.logical_players) {
        if (rdv<uintptr_t>(lp) != g.vt_logical_player || rdv<int>(lp + field, INT32_MIN) != old) continue;
        if (!rdv<uint8_t>(lp + REPL_OWNED) && request_ownership) request_ownership(lp);
        wr<int>(lp + field, rank);
        mirrored++;
    }
    logf_hook("pvp rank %s: %d -> %d (%d player copies)", zombie ? "night hunter" : "survivor", old, rank, mirrored);
}

inline void set_pvp_title(bool zombie, int title) { set_pvp_rank(zombie, rank_start(std::clamp(title, 0, RANK_TITLES))); }

inline int kill_enemies(float radius) {
    Vec3 me = player_position();
    if (!std::isfinite(me.x) || !get_position || g.human_control < 0) return 0;
    int killed = 0;
    std::lock_guard<std::mutex> l(modules_mx);
    for (uintptr_t m : enemy_modules) {
        if (!is_enemy_module(m) || !(rdv<float>(m + MODULE_HEALTH, NAN) > 0)) continue;
        uintptr_t owner = rdv<uintptr_t>(m + MODULE_OWNER), kill = slot(owner, SLOT_KILL);
        Vec3 at;
        if (!in_game_module(kill) || !position_of(owner + g.human_control, &at) || !(distance(me, at) <= radius)) continue;
        ((void (*)(uintptr_t))kill)(owner);
        killed++;
    }
    return killed;
}

inline std::map<uintptr_t, DWORD> nest_seen;
const DWORD NEST_FORGET = 5000;
const DWORD NEST_GAP_MS = 500;
inline std::atomic<bool> nests_once{false};

inline void saw_nest(uintptr_t m) {
    std::lock_guard<std::mutex> l(modules_mx);
    nest_seen[m] = GetTickCount();
}

struct Nest { uintptr_t module; Vec3 at; float distance; };

inline std::vector<Nest> living_nests() {
    Vec3 me = player_position();
    std::vector<Nest> out;
    DWORD now = GetTickCount();
    std::lock_guard<std::mutex> l(modules_mx);
    for (auto it = nest_seen.begin(); it != nest_seen.end();) {
        if (now - it->second > NEST_FORGET) {
            it = nest_seen.erase(it);
            continue;
        }
        uintptr_t m = (it++)->first;
        Nest n{m, {}, 0};
        if (!(rdv<float>(m + MODULE_HEALTH, NAN) > 0) || g.human_control < 0 || !position_of(rdv<uintptr_t>(m + MODULE_OWNER) + g.human_control, &n.at)) continue;
        n.distance = std::isfinite(me.x) ? distance(me, n.at) : 0;
        out.push_back(n);
    }
    std::sort(out.begin(), out.end(), [](const Nest& a, const Nest& b) { return a.distance < b.distance; });
    return out;
}

inline bool destroy_nest(uintptr_t m) {
    uintptr_t owner = rdv<uintptr_t>(m + MODULE_OWNER), kill = slot(owner, SLOT_KILL);
    if (!in_game_module(kill)) return false;
    ((void (*)(uintptr_t))kill)(owner);
    return true;
}

inline void destroy_nests_step() {
    static DWORD next = 0;
    if (!nests_once && !is_on("nests_loop")) return;
    DWORD now = GetTickCount();
    if ((LONG)(now - next) < 0) return;
    auto nests = living_nests();
    if (nests.empty()) return void(nests_once = false);
    if (destroy_nest(nests[0].module)) logf_hook("nests: destroyed one %.0f m away, %zu left", nests[0].distance, nests.size() - 1);
    next = now + NEST_GAP_MS;
}

inline float tweak_strength(const char* key) {
    Tweak* t = find_tweak(key);
    return t && t->max > 1 ? std::clamp((t->factor - 1.0f) / (t->max - 1.0f), 0.0f, 1.0f) : 0.0f;
}

const int MISSION_KIND = 0x8, MISSION_AFK_FORFEIT = 0x48, MISSION_IDLE_FORFEIT = 0x4c;
const uint64_t MISSION_KIND_MAX = 0x100;
const float FORFEIT_MIN = 1.0f, FORFEIT_NEVER = 3.0e7f;

inline bool mission_def(uintptr_t d) {
    return rdv<uintptr_t>(d) == g.vt_mission_def && rdv<uint64_t>(d + MISSION_KIND, UINT64_MAX) < MISSION_KIND_MAX;
}
inline std::map<std::pair<uintptr_t, int>, float> forfeit_originals;

inline int apply_anti_afk(bool on) {
    int live = 0;
    if (on)
        for (uintptr_t d : g.mission_defs) {
            if (!mission_def(d)) continue;
            live++;
            for (int off : {MISSION_AFK_FORFEIT, MISSION_IDLE_FORFEIT}) {
                float v = rdv<float>(d + off, NAN);
                if (v >= FORFEIT_MIN && v < FORFEIT_NEVER) forfeit_originals.emplace(std::make_pair(d, off), v);
            }
        }
    for (auto& [at, original] : forfeit_originals) {
        float want = on ? FORFEIT_NEVER : original;
        if (mission_def(at.first) && rdv<float>(at.first + at.second, NAN) != want) wr<float>(at.first + at.second, want);
    }
    if (!on) forfeit_originals.clear();
    return live;
}

inline int pause_prison() {
    DWORD now = GetTickCount();
    float dt = last_prison_tick ? (now - last_prison_tick) / 1000.0f : 0;
    last_prison_tick = is_on("prison_pause") ? now : 0;
    int live = 0;
    for (uintptr_t d : g.prison_data) {
        if (rdv<uintptr_t>(d) != g.vt_prison_data) continue;
        live++;
        if (!last_prison_tick || dt <= 0 || dt > 1) continue;
        if (!rdv<uint8_t>(d + REPL_OWNED) && request_ownership) request_ownership(d);
        float start = rdv<float>(d + PRISON_START_TIME, NAN), end = rdv<float>(d + PRISON_END_TIME, NAN);
        if (start > 0) wr<float>(d + PRISON_START_TIME, start + dt);
        if (end > 0) wr<float>(d + PRISON_END_TIME, end + dt);
    }
    return live;
}

inline std::map<uintptr_t, float> uv_last_charge;

inline int slow_uv_drain(float factor) {
    int live = 0;
    for (uintptr_t e : g.equipment) {
        if (rdv<uintptr_t>(e) != g.vt_equipment) continue;
        live++;
        float charge = rdv<float>(e + UV_CHARGE, NAN);
        if (!(charge >= 0 && charge <= 1)) continue;
        auto last = uv_last_charge.find(e);
        if (last != uv_last_charge.end() && charge < last->second) {
            charge = last->second - (last->second - charge) / factor;
            wr<float>(e + UV_CHARGE, charge);
        }
        uv_last_charge[e] = charge;
    }
    return live;
}

const int LOGICAL_PLAYER = 0x9d8, PLAYER_TEAM = 0x6dc, PLAYER_ROLE = 0x6e0, ROLE_HUNTER = 2, PLAYER_RAGE = 0x738;
const int GRAB_CHECK_SLOTS[] = {0x878, 0x120, 0x6e0};
const int TARGET_BLOCK = 0x600, TARGET_GRAB = 0xc88, TARGET_STATE = 0xbf8, GRAB_ACTIVE = 0x288, GRAB_PHASE = 0x290, GRAB_FLAGS = 0x298, GRAB_BUSY = 0x10, STATE_BUSY = 0x10;
const int GRAB_FILTER_PROLOGUE = 16, KICK_LOG_LIMIT = 300;
const DWORD KICK_LOG_GAP = 500;
using GrabFilterFn = bool(__fastcall*)(uintptr_t self, uintptr_t target);
inline GrabFilterFn grab_filter_original = nullptr;
const int RANK_SURVIVOR = 0x74c, RANK_HUNTER = 0x750, CAMERA_ENGINE = 8, CAMERA_COMBINED = 0xb0;
const float PLAYER_HEIGHT = 1.8f;

struct EspTarget { Vec3 feet; float health, max_health, distance, rage; bool hunter, ally; int rank; uintptr_t p; double seen; };
inline std::mutex esp_mx;
inline std::vector<uintptr_t> esp_players;

inline void keep_players(const std::vector<uintptr_t>& list) {
    std::vector<uintptr_t> found;
    for (uintptr_t p : list)
        if (alive(p) && in_game_module(rdv<uintptr_t>(p + HEALTH_OBJECT))) found.push_back(p);
    std::lock_guard<std::mutex> l(esp_mx);
    esp_players.swap(found);
}

const float PLAYER_QUERY_RADIUS = 2000.0f;
inline EngineVector player_query{};
inline std::atomic<bool> players_by_query{false}, player_query_broken{false};
inline std::mutex queried_mx;
inline std::vector<uintptr_t> queried_players;

inline bool is_player_object(uintptr_t p) {
    uintptr_t vt = rdv<uintptr_t>(p);
    return vt && (vt == g.vt_player || vt == g.vt_tutorial_player);
}

inline bool query_players() {
    uintptr_t level = current_level();
    Vec3 me;
    if (player_query_broken || !level || !find_in_radius || g.player_control < 0 || !alive(player) || !position_of(player + g.player_control, &me)) return false;
    player_query.size = 0;
    find_in_radius(level, &player_query, &me, PLAYER_QUERY_RADIUS, 0, false, nullptr);
    std::vector<uintptr_t> found;
    for (uint32_t i = 0; i < player_query.size && player_query.data; i++)
        if (uintptr_t p = player_query.data[i] - g.player_control; is_player_object(p) && std::find(found.begin(), found.end(), p) == found.end()) found.push_back(p);
    if (std::find(found.begin(), found.end(), player) == found.end()) return false;
    keep_players(found);
    std::lock_guard<std::mutex> l(queried_mx);
    queried_players = found;
    return true;
}

inline bool query_missed(const std::vector<uintptr_t>& scanned, const std::vector<uintptr_t>& queried) {
    for (uintptr_t p : scanned)
        if (alive(p) && in_game_module(rdv<uintptr_t>(p + HEALTH_OBJECT)) && std::find(queried.begin(), queried.end(), p) == queried.end()) return true;
    return false;
}

inline void scan_targets(bool enemies, bool players) {
    if (!enemies && !players) return;
    std::vector<uintptr_t> vts(std::begin(g.vt_health), std::end(g.vt_health));
    if (!enemies) std::fill(vts.begin(), vts.end(), 0);
    vts.push_back(players ? g.vt_player : 0);
    vts.push_back(players ? g.vt_tutorial_player : 0);
    auto found = game::scan(vts);
    if (enemies) keep_enemy_modules({found[0], found[1], found[2]});
    if (players) {
        found[3].insert(found[3].end(), found[4].begin(), found[4].end());
        if (players_by_query) {
            std::vector<uintptr_t> queried;
            {
                std::lock_guard<std::mutex> l(queried_mx);
                queried = queried_players;
            }
            if (!query_missed(found[3], queried)) return;
            player_query_broken = true, players_by_query = false;
            logf_hook("players: the radius query missed players the heap scan found, scanning the heap again");
        }
        keep_players(found[3]);
    }
}

inline uintptr_t remote_logical_player(uintptr_t p);

inline uintptr_t logical_player(uintptr_t p) {
    uintptr_t lp = rdv<uintptr_t>(p + LOGICAL_PLAYER);
    if (lp && g.vt_logical_player && rdv<uintptr_t>(lp) == g.vt_logical_player) return lp;
    return p ? remote_logical_player(p) : 0;
}

inline std::string grab_report(uintptr_t target) {
    std::string out;
    for (int off : GRAB_CHECK_SLOTS) {
        auto check = (bool(__fastcall*)(uintptr_t))rdv<uintptr_t>(rdv<uintptr_t>(target) + off);
        char part[32];
        snprintf(part, sizeof part, "0x%x %s, ", off, check && check(target) ? "yes" : "no");
        out += part;
    }
    uintptr_t grab = rdv<uintptr_t>(target + TARGET_GRAB);
    char rest[160];
    snprintf(rest, sizeof rest, "+600 %d, grab +288 %d +290 %d +298 %x +10 %u, +bf8 %u", rdv<int>(target + TARGET_BLOCK), rdv<int>(grab + GRAB_ACTIVE, -1),
             rdv<int>(grab + GRAB_PHASE), rdv<uint32_t>(grab + GRAB_FLAGS), rdv<uint8_t>(grab + GRAB_BUSY),
             rdv<uint8_t>(rdv<uintptr_t>(target + TARGET_STATE) + STATE_BUSY));
    return out + rest;
}

inline bool is_hunter(uintptr_t p) {
    uintptr_t lp = rdv<uintptr_t>(p) == g.vt_player ? logical_player(p) : 0;
    return lp && rdv<int>(lp + PLAYER_ROLE) == ROLE_HUNTER;
}

inline bool view_matrix(float m[16], Vec3* eye);

const float AI_KICK_RANGE = 3.5f, AI_KICK_ANGLE = 30.0f, DEGREES = 57.29578f;
const int OBJECT_CONTROL = 0x18;

inline bool kick_reaches_ai(uintptr_t target) {
    float m[16];
    Vec3 eye, me, at;
    if (!alive(player) || g.player_control < 0 || !position_of(player + g.player_control, &me) || !position_of(target + OBJECT_CONTROL, &at) || !view_matrix(m, &eye))
        return false;
    float dx = at.x - me.x, dy = at.y - me.y, dz = at.z - me.z;
    if (dx * dx + dy * dy + dz * dz > AI_KICK_RANGE * AI_KICK_RANGE) return false;
    float fx = m[12], fz = m[14], flat = std::sqrt(fx * fx + fz * fz), reach = std::sqrt(dx * dx + dz * dz);
    if (flat < 1e-4f || reach < 0.3f) return true;
    float cosine = std::clamp((fx * dx + fz * dz) / (flat * reach), -1.0f, 1.0f);
    return std::acos(cosine) * DEGREES <= AI_KICK_ANGLE;
}

inline bool __fastcall grab_filter_hook(uintptr_t self, uintptr_t target) {
    bool passed = grab_filter_original(self, target);
    if (passed && rdv<uintptr_t>(target) != g.vt_player && human_targeting_widened() && !kick_reaches_ai(target)) return false;
    static std::string last;
    static DWORD last_at = 0;
    static int lines = 0;
    if (passed || side != SIDE_SURVIVOR || lines >= KICK_LOG_LIMIT || rdv<uintptr_t>(target) != g.vt_player) return passed;
    if (!is_hunter(target) || GetTickCount() - last_at < KICK_LOG_GAP) return passed;
    std::string now = grab_report(target);
    if (now == last) return passed;
    last = now, last_at = GetTickCount(), lines++;
    logf_hook("kick: the game skips the hunter as a target: %s", now.c_str());
    return passed;
}

inline uintptr_t detour(uintptr_t fn, size_t prologue, uintptr_t hook) {
    auto* trampoline = (uint8_t*)VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!trampoline) return 0;
    memcpy(trampoline, (const void*)fn, prologue);
    absolute_jump(trampoline + prologue, fn + prologue);
    uint8_t patch[32];
    memset(patch, 0x90, prologue);
    absolute_jump(patch, hook);
    write_code(fn, patch, prologue);
    return (uintptr_t)trampoline;
}

inline bool install_grab_filter_hook() {
    if (!grab_filter_original && grab_filter_fn) grab_filter_original = (GrabFilterFn)detour(grab_filter_fn, GRAB_FILTER_PROLOGUE, (uintptr_t)&grab_filter_hook);
    return grab_filter_original;
}

const size_t MELEE_REACH_PROLOGUE = 15;

inline bool install_melee_reach_hook() {
    if (!melee_reach_original && melee_reach_fn) melee_reach_original = (MeleeReachFn)detour(melee_reach_fn, MELEE_REACH_PROLOGUE, (uintptr_t)&melee_reach_hook);
    return melee_reach_original;
}

const uint8_t SHORT_JAE = 0x73, NEAR_JMP = 0xE9, NOP = 0x90;
const int RAISE_JBE = 0xb, RAISE_SITE = 0x11, RAISE_SITE_SIZE = 7;

inline bool send_survivor_overflow_to_survivor() {
    if (!survivor_overflow_tree || !survivor_tree_flag) return false;
    const uint8_t FROM_STAT = 1;
    if (rdv<uint8_t>(survivor_overflow_tree) == TREE_LEGEND) write_code(survivor_overflow_tree, &TREE_SURVIVOR, 1);
    if (rdv<uint8_t>(survivor_tree_flag) == 0) write_code(survivor_tree_flag, &FROM_STAT, 1);
    return rdv<uint8_t>(survivor_overflow_tree) == TREE_SURVIVOR && rdv<uint8_t>(survivor_tree_flag) == FROM_STAT;
}

inline bool keep_lowered_survivor() {
    if (!send_survivor_overflow_to_survivor() || !survivor_raise_check) return false;
    uintptr_t site = survivor_raise_check + RAISE_SITE;
    if (rdv<uint8_t>(site) == NEAR_JMP) return true;
    uintptr_t even = game::rip_target(survivor_raise_check + RAISE_JBE, 2, 6);
    if (rdv<uint8_t>(even) != SHORT_JAE) return false;
    uintptr_t done = even + 2 + rdv<int8_t>(even + 1);
    uint8_t patch[RAISE_SITE_SIZE] = {NEAR_JMP, 0, 0, 0, 0, NOP, NOP};
    int32_t rel = (int32_t)(done - (site + 5));
    memcpy(patch + 1, &rel, 4);
    write_code(site, patch, sizeof patch);
    return true;
}

const int CAMERA_EYE[3] = {0x4c, 0x5c, 0x6c};

inline bool view_matrix(float m[16], Vec3* eye = nullptr) {
    if (!view_camera) return false;
    uintptr_t level = current_level();
    uintptr_t camera = level ? view_camera(level) : 0;
    uintptr_t engine_camera = camera ? rdv<uintptr_t>(camera + CAMERA_ENGINE) : 0;
    if (!engine_camera || !rd(engine_camera + CAMERA_COMBINED, m, 16 * sizeof(float))) return false;
    if (eye) *eye = {rdv<float>(engine_camera + CAMERA_EYE[0], NAN), rdv<float>(engine_camera + CAMERA_EYE[1], NAN),
                     rdv<float>(engine_camera + CAMERA_EYE[2], NAN)};
    return true;
}

inline bool to_screen(const float m[16], Vec3 p, float width, float height, float& sx, float& sy) {
    float w = p.x * m[12] + p.y * m[13] + p.z * m[14] + m[15];
    if (!(w > 0.01f)) return false;
    float x = (p.x * m[0] + p.y * m[1] + p.z * m[2] + m[3]) / w;
    float y = (p.x * m[4] + p.y * m[5] + p.z * m[6] + m[7]) / w;
    sx = (x + 1.0f) * width * 0.5f;
    sy = (y - 1.0f) * height * -0.5f;
    return std::isfinite(sx) && std::isfinite(sy);
}

inline float health_of(uintptr_t p) {
    int off = float_getter_offset(slot(p, SLOT_HEALTH));
    return off > 0 ? rdv<float>(p + off, NAN) : NAN;
}

inline bool playing_hunter() {
    uintptr_t lp = alive(player) ? logical_player(player) : 0;
    return lp && rdv<int>(lp + PLAYER_ROLE) == ROLE_HUNTER;
}

inline bool hunter_is_someone_else() {
    std::vector<uintptr_t> players = g.players;
    {
        std::lock_guard<std::mutex> l(esp_mx);
        players.insert(players.end(), esp_players.begin(), esp_players.end());
    }
    for (uintptr_t p : players) {
        uintptr_t lp = p != player && alive(p) ? logical_player(p) : 0;
        if (lp && rdv<int>(lp + PLAYER_ROLE) == ROLE_HUNTER) return true;
    }
    return false;
}

inline void weaken_hunter() {
    std::lock_guard<std::mutex> l(esp_mx);
    for (uintptr_t p : esp_players) {
        uintptr_t lp = p != player && alive(p) ? logical_player(p) : 0;
        int off = float_getter_offset(slot(p, SLOT_HEALTH));
        float cur = off > 0 ? rdv<float>(p + off, NAN) : NAN;
        if (lp && rdv<int>(lp + PLAYER_ROLE) == ROLE_HUNTER && cur > ONE_HIT_HEALTH && cur < 1e7f) wr<float>(p + off, ONE_HIT_HEALTH);
    }
}

inline double now_seconds() {
    static LARGE_INTEGER frequency = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f; }();
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart / (double)frequency.QuadPart;
}

inline uintptr_t local_player() {
    uintptr_t local = local_object();
    return alive(local) ? local : 0;
}

const double HOLD_SECONDS = 0.5;
const float OWN_BODY_RADIUS = 1.2f, OWN_BODY_BELOW = 2.6f, OWN_BODY_ABOVE = 0.5f;

inline bool own_body(Vec3 eye, Vec3 feet) {
    float dx = feet.x - eye.x, dz = feet.z - eye.z, dy = feet.y - eye.y;
    return dx * dx + dz * dz < OWN_BODY_RADIUS * OWN_BODY_RADIUS && dy > -OWN_BODY_BELOW && dy < OWN_BODY_ABOVE;
}

struct View { float m[16]; Vec3 eye; double at = -1; };
inline View view;
inline std::vector<EspTarget> seen_players;
inline std::string esp_state;

inline void note_esp_state(const char* state) {
    const DWORD QUIET_MS = 10000;
    static DWORD logged_at = 0;
    if (esp_state == state || GetTickCount() - logged_at < QUIET_MS) return;
    esp_state = state;
    logged_at = GetTickCount();
    logf_hook("esp: %s", state);
}

inline void track_players() {
    double now = now_seconds();
    View v;
    if (!view_matrix(v.m, &v.eye) || !std::isfinite(v.eye.x)) return note_esp_state("no camera");
    v.at = now;
    uintptr_t me = local_player();
    uintptr_t my_lp = logical_player(me);
    int my_team = my_lp ? rdv<int>(my_lp + PLAYER_TEAM, -1) : -1;
    std::vector<uintptr_t> players;
    std::vector<EspTarget> before;
    {
        std::lock_guard<std::mutex> l(esp_mx);
        players = esp_players;
        before = seen_players;
    }
    std::vector<EspTarget> now_seen;
    for (uintptr_t p : players) {
        if (p == me || !alive(p) || g.player_control < 0) continue;
        auto last = std::find_if(before.begin(), before.end(), [&](const EspTarget& t) { return t.p == p; });
        EspTarget t{};
        if (!position_of(p + g.player_control, &t.feet)) {
            if (last != before.end() && now - last->seen < HOLD_SECONDS) now_seen.push_back(*last);
            continue;
        }
        if (!me && own_body(v.eye, t.feet)) continue;
        t.p = p;
        t.seen = now;
        t.distance = distance(v.eye, t.feet);
        t.health = health_of(p);
        t.max_health = max_health_of(p);
        uintptr_t lp = logical_player(p);
        t.hunter = lp && rdv<int>(lp + PLAYER_ROLE) == ROLE_HUNTER;
        t.ally = lp && my_team >= 0 && rdv<int>(lp + PLAYER_TEAM, -2) == my_team;
        t.rank = lp ? rdv<int>(lp + (t.hunter ? RANK_HUNTER : RANK_SURVIVOR), -1) : -1;
        t.rage = lp ? rdv<float>(lp + PLAYER_RAGE, NAN) : NAN;
        now_seen.push_back(t);
    }
    note_esp_state(players.empty() ? "no players found yet" : now_seen.empty() ? "players found, none positioned" : me ? "tracking" : "tracking without local player");
    std::lock_guard<std::mutex> l(esp_mx);
    view = v;
    seen_players.swap(now_seen);
}

const float DODGE_SCAN_RADIUS = 40, DODGE_MIN_SPEED = 8, DODGE_HIT_RADIUS = 1.2f, DODGE_HORIZON = 1.2f, DODGE_STEP = 0.01f;
const float GRAVITY = 9.81f, BODY_HEIGHT = 1.7f, MAX_OWN_SPEED = 30, MIN_DODGE_SCORE = 0.3f;
const double VELOCITY_WINDOW = 0.12, MIN_VELOCITY_SPAN = 0.03, DODGE_GAP = 0.25, STALE_DODGE = 0.3, SPIT_SEARCH_EVERY = 0.015;
const double REACTION_MIN = 0.20, REACTION_SPREAD = 0.15, LEAST_MOVE_TIME = 0.08;
const DWORD HOLD_MIN_MS = 220, HOLD_SPREAD_MS = 160;
const BYTE KEY_FORWARD = DIK_W, KEY_BACK = DIK_S, KEY_LEFT = DIK_A, KEY_RIGHT = DIK_D;

struct Flying { std::deque<std::pair<double, Vec3>> samples; bool handled = false; float luck = -1; };
struct Approach { float miss = INFINITY, when = 0; Vec3 away{}; };
struct PendingDodge { BYTE key = 0; double at = 0; DWORD hold = 0; };
inline std::map<uintptr_t, Flying> flying;
inline PendingDodge pending_dodge;
inline double dodge_free_at = 0;
inline Vec3 my_last{NAN, NAN, NAN}, my_velocity{};
inline double my_last_at = 0;
inline EngineVector nearby{};
inline std::mt19937 dodge_rng{GetTickCount()};

inline Approach closest_approach(Vec3 p, Vec3 v, Vec3 eye, Vec3 mine) {
    Approach a;
    for (float t = 0; t <= DODGE_HORIZON; t += DODGE_STEP) {
        Vec3 s{p.x + v.x * t, p.y + v.y * t - 0.5f * GRAVITY * t * t, p.z + v.z * t};
        Vec3 me{eye.x + mine.x * t, eye.y + mine.y * t, eye.z + mine.z * t};
        float gap = s.y > me.y ? s.y - me.y : s.y < me.y - BODY_HEIGHT ? me.y - BODY_HEIGHT - s.y : 0;
        float dx = me.x - s.x, dz = me.z - s.z, d = std::sqrt(dx * dx + dz * dz + gap * gap);
        if (d < a.miss) a = {d, t, {dx, 0, dz}};
    }
    return a;
}

inline bool flat_unit(Vec3& v) {
    float n = std::sqrt(v.x * v.x + v.z * v.z);
    if (n < 1e-4f) return false;
    v = {v.x / n, 0, v.z / n};
    return true;
}

inline BYTE dodge_key(const float m[16], Vec3 away, Vec3 flight) {
    Vec3 forward{m[12], 0, m[14]}, right{m[0], 0, m[2]};
    if (!flat_unit(forward) || !flat_unit(right)) return 0;
    if (!flat_unit(away)) {
        away = {-flight.z, 0, flight.x};
        if (!flat_unit(away)) return 0;
        if (dodge_rng() & 1) away = {-away.x, 0, -away.z};
    }
    struct Option { BYTE key, opposite; Vec3 dir; };
    const Option options[] = {{KEY_RIGHT, KEY_LEFT, right}, {KEY_LEFT, KEY_RIGHT, {-right.x, 0, -right.z}},
                              {KEY_FORWARD, KEY_BACK, forward}, {KEY_BACK, KEY_FORWARD, {-forward.x, 0, -forward.z}}};
    BYTE best = 0;
    float best_score = MIN_DODGE_SCORE;
    for (auto& o : options) {
        float score = o.dir.x * away.x + o.dir.z * away.z;
        if (score <= best_score || input::held(o.opposite)) continue;
        best = o.key, best_score = score;
    }
    return best && !input::held(best) ? best : 0;
}

const size_t ITEM_DATA = 0x40, ITEM_DATA_SIZE = 0xC0, DATA_COUNT = 0x00, DATA_CONDITION = 0x04, DATA_DESC = 0x20, DATA_PARTS = 0x48, DATA_PARTS_SIZE = 0x08, DATA_MERGED_PARTS = 0x60;
const size_t DROPPED_SPAN = 0x800;
const float DROP_RADIUS = 8.0f;
const DWORD DROP_WAIT_MS = 2000;
struct HeldItem { std::array<uint8_t, ITEM_DATA_SIZE> data; game::ItemMods mods; };
struct PendingDrop { uintptr_t item, desc; HeldItem held; std::set<uintptr_t> before; DWORD at; bool whole; };
inline std::unordered_map<uintptr_t, HeldItem> held_items;
inline std::map<uintptr_t, int> held_elsewhere;
inline std::vector<PendingDrop> pending_drops;
inline std::set<uintptr_t> dropped_seen;
inline std::unordered_map<uintptr_t, bool> dropped_classes;
inline EngineVector dropped_scan{};
inline long long held_money = -1;
inline int dupes = 0;
inline std::vector<uintptr_t> (*dropped_near)() = nullptr;

inline uintptr_t live_backpack() {
    for (auto& inv : g.invs)
        if (inv.kind == game::K_BACKPACK && game::live_inventory(inv.obj)) return inv.obj;
    return 0;
}

inline std::map<uintptr_t, int> descs_elsewhere(uintptr_t backpack) {
    std::map<uintptr_t, int> out;
    for (auto& inv : g.invs)
        if (inv.obj != backpack && game::live_inventory(inv.obj))
            for (uintptr_t item : items_present(inv.obj)) out[rdv<uintptr_t>(item + ITEM_DATA + DATA_DESC)]++;
    return out;
}

inline long long money_held() {
    long long most = 0;
    for (uintptr_t w : g.wallets) most = std::max<long long>(most, game::money(w));
    return most;
}

inline const char* desc_id(uintptr_t desc) {
    const ItemInfo* info = game::str_at(rdv<uintptr_t>(desc + g.desc_name));
    return info ? info->id : "an item";
}

inline bool duplicate_into(uintptr_t inv, const HeldItem& held) {
    std::array<uint8_t, ITEM_DATA_SIZE> data = held.data;
    memset(data.data() + DATA_PARTS, 0, sizeof(uintptr_t) + DATA_PARTS_SIZE);
    memset(data.data() + DATA_MERGED_PARTS, 0, sizeof(uintptr_t));
    auto add = (game::AddItemFn)rdv<uintptr_t>(rdv<uintptr_t>(inv) + 6 * 8);
    if (!add) return false;
    auto before = items_present(inv);
    add(inv, data.data(), 0, false);
    if (items_present(inv).size() == before.size()) add(inv, data.data(), 0, true);
    auto after = items_present(inv);
    for (uintptr_t item : after)
        if (!before.count(item) && std::any_of(held.mods.parts.begin(), held.mods.parts.end(), [](uintptr_t p) { return p != 0; }) &&
            !game::rebuild_item(item, held.mods.mod, held.mods.parts))
            logf_hook("dupe: the copy lost its upgrades");
    return after.size() != before.size();
}

inline bool holds_pointer(uintptr_t object, uintptr_t a, uintptr_t b) {
    uint64_t q[DROPPED_SPAN / 8];
    if (!rd(object, q, sizeof q)) return false;
    for (uint64_t v : q)
        if (v == a || v == b) return true;
    return false;
}

inline std::string near_classes;

inline std::vector<uintptr_t> scan_dropped_near() {
    std::vector<uintptr_t> out;
    near_classes.clear();
    uintptr_t level = current_level();
    Vec3 me;
    if (!level || !find_in_radius || g.player_control < 0 || !position_of(player + g.player_control, &me)) return out;
    dropped_scan.size = 0;
    find_in_radius(level, &dropped_scan, &me, DROP_RADIUS, 0, false, nullptr);
    for (uint32_t i = 0; i < dropped_scan.size && dropped_scan.data; i++) {
        uintptr_t control = dropped_scan.data[i], vt = rdv<uintptr_t>(control);
        if (!vt) continue;
        uintptr_t whole = control - rdv<uint32_t>(rdv<uintptr_t>(vt - 8) + 4);
        if (near_classes.size() < 600) near_classes += " " + game::class_name(whole);
        auto known = dropped_classes.find(vt);
        if (known == dropped_classes.end()) known = dropped_classes.emplace(vt, game::base_offset(g.base, vt, "DroppedItem") >= 0).first;
        if (!known->second) continue;
        uintptr_t col = rdv<uintptr_t>(vt - 8);
        out.push_back(control - rdv<uint32_t>(col + 4));
    }
    return out;
}

inline void dupe_drops(bool on) {
    uintptr_t backpack = on ? live_backpack() : 0;
    if (!backpack) {
        held_items.clear(), held_elsewhere.clear(), pending_drops.clear(), dropped_seen.clear(), held_money = -1;
        return;
    }
    auto present = items_present(backpack);
    auto elsewhere = descs_elsewhere(backpack);
    long long money = money_held();
    bool sold = held_money >= 0 && money > held_money;
    DWORD now = GetTickCount();
    for (auto& [addr, held] : held_items) {
        if (sold) break;
        uintptr_t desc;
        int had;
        memcpy(&desc, held.data.data() + DATA_DESC, sizeof desc);
        memcpy(&had, held.data.data() + DATA_COUNT, sizeof had);
        bool whole = !present.count(addr);
        if (!whole && rdv<int>(addr + ITEM_DATA + DATA_COUNT) >= had) continue;
        if (whole && elsewhere[desc] > held_elsewhere[desc]) continue;
        pending_drops.push_back({addr, desc, held, dropped_seen, now, whole});
        logf_hook("dupe: %s left the backpack (%s), waiting for a dropped item", desc_id(desc), whole ? "whole" : "part of a stack");
    }
    auto close_by = dropped_near ? dropped_near() : scan_dropped_near();
    std::set<uintptr_t> close_set(close_by.begin(), close_by.end());
    for (auto it = pending_drops.begin(); it != pending_drops.end();) {
        bool found = false;
        for (uintptr_t obj : close_by)
            if (!it->before.count(obj) && holds_pointer(obj, it->desc, it->item)) found = true;
        int had;
        memcpy(&had, it->held.data.data() + DATA_COUNT, sizeof had);
        bool kept = found && (it->whole ? duplicate_into(backpack, it->held) : present.count(it->item) && wr<int>(it->item + ITEM_DATA + DATA_COUNT, had));
        if (kept) dupes++, logf_hook("dupe: %s dropped, a copy stays in the backpack", desc_id(it->desc));
        if (!found && now - it->at > DROP_WAIT_MS)
            logf_hook("dupe: no dropped item with %s within %.0f m:%s", desc_id(it->desc), DROP_RADIUS, near_classes.empty() ? " nothing" : near_classes.c_str());
        else if (found && !kept) logf_hook("dupe: %s dropped, but the copy failed", desc_id(it->desc));
        if (found || now - it->at > DROP_WAIT_MS) it = pending_drops.erase(it);
        else ++it;
    }
    dropped_seen = std::move(close_set);
    held_items.clear();
    for (uintptr_t addr : items_present(backpack)) {
        HeldItem h;
        if (rd(addr + ITEM_DATA, h.data.data(), ITEM_DATA_SIZE)) h.mods = game::item_mods(addr), held_items.emplace(addr, h);
    }
    held_elsewhere = std::move(elsewhere), held_money = money;
}

inline const char* key_name(BYTE key) { return key == KEY_LEFT ? "left" : key == KEY_RIGHT ? "right" : key == KEY_FORWARD ? "forward" : "back"; }

inline void run_pending_dodge(double now) {
    if (!pending_dodge.key || now < pending_dodge.at) return;
    BYTE key = pending_dodge.key;
    pending_dodge.key = 0;
    if (now - pending_dodge.at < STALE_DODGE && !input::held(key)) {
        input::press(key, pending_dodge.hold);
        dodge_free_at = now + pending_dodge.hold / 1000.0 + DODGE_GAP;
        logf_hook("dodge: stepping %s for %lu ms", key_name(key), (unsigned long)pending_dodge.hold);
    }
}

inline double reaction_time(bool instant) { return instant ? 0 : REACTION_MIN + std::uniform_real_distribution<double>(0, REACTION_SPREAD)(dodge_rng); }

const float EVADE_SEEN = 0.85f, EVADE_UNSEEN = 0.12f;
inline float roll() {
    thread_local std::mt19937 rng{std::random_device{}()};
    return std::uniform_real_distribution<float>(0, 1)(rng);
}
inline bool evades(float luck, bool seen) { return luck < (seen ? EVADE_SEEN : EVADE_UNSEEN); }

const float SPIT_LOCK_LIFT = 300;

inline void dodge_spits(bool lock, bool instant) {
    double now = now_seconds();
    float m[16];
    Vec3 eye;
    uintptr_t level = current_level();
    if (!level || !find_in_radius || !view_matrix(m, &eye) || !std::isfinite(eye.x)) return;
    if (std::isfinite(my_last.x) && now - my_last_at > 0.001) {
        float k = (float)(1.0 / (now - my_last_at));
        my_velocity = {(eye.x - my_last.x) * k, (eye.y - my_last.y) * k, (eye.z - my_last.z) * k};
        if (distance(my_velocity, {}) > MAX_OWN_SPEED) my_velocity = {};
    }
    my_last = eye, my_last_at = now;

    run_pending_dodge(now);

    static double searched_at = 0;
    if (now - searched_at < SPIT_SEARCH_EVERY) return;
    searched_at = now;
    nearby.size = 0;
    find_in_radius(level, &nearby, &eye, DODGE_SCAN_RADIUS, 0, false, nullptr);
    std::set<uintptr_t> present;
    for (uint32_t i = 0; i < nearby.size && nearby.data; i++) {
        uintptr_t control = nearby.data[i];
        bool spit = false;
        for (int c = 0; c < THROWABLES; c++) spit |= vt_throwable[c] && throwable_control[c] >= 0 && rdv<uintptr_t>(control - throwable_control[c]) == vt_throwable[c];
        Vec3 p;
        if (!spit || !position_of(control, &p)) continue;
        present.insert(control);
        auto& f = flying[control];
        if (f.samples.empty() || distance(f.samples.back().second, p) > 0) f.samples.push_back({now, p});
        while (f.samples.size() > 2 && now - f.samples[1].first > VELOCITY_WINDOW) f.samples.pop_front();
        double span = f.samples.back().first - f.samples.front().first;
        if (f.handled || span < MIN_VELOCITY_SPAN) continue;
        Vec3 a = f.samples.front().second, b = f.samples.back().second;
        Vec3 v{(float)((b.x - a.x) / span), (float)((b.y - a.y) / span - GRAVITY * span / 2), (float)((b.z - a.z) / span)};
        Vec3 rel{v.x - my_velocity.x, v.y - my_velocity.y, v.z - my_velocity.z};
        Vec3 to_me{eye.x - p.x, eye.y - BODY_HEIGHT / 2 - p.y, eye.z - p.z};
        if (distance(v, {}) < DODGE_MIN_SPEED || rel.x * to_me.x + rel.y * to_me.y + rel.z * to_me.z <= 0) continue;
        Approach hit = closest_approach(p, v, eye, my_velocity);
        if (hit.miss > DODGE_HIT_RADIUS) continue;
        if (lock && set_position) {
            Vec3 away{p.x, p.y + SPIT_LOCK_LIFT, p.z};
            set_position(control, &away);
            f.samples.clear();
            logf_hook("dodge: spit %.1f m away would pass %.2f m from you in %.2f s, lifted off its path", distance(eye, p), hit.miss, hit.when);
            continue;
        }
        if (f.luck < 0) f.luck = roll();
        if (!instant && !evades(f.luck, in_sight(m, eye, p))) continue;
        f.handled = true;
        double reaction = reaction_time(instant);
        const char* skipped = hit.when < reaction + LEAST_MOVE_TIME ? "too close to react"
                              : pending_dodge.key || now < dodge_free_at ? "already dodging" : nullptr;
        BYTE key = skipped ? 0 : dodge_key(m, hit.away, v);
        if (!skipped && !key) skipped = "no free direction";
        logf_hook("dodge: throwable %.1f m away at %.1f m/s passes %.2f m from you in %.2f s, %s", distance(eye, p), distance(v, {}), hit.miss,
                  hit.when, skipped ? skipped : key_name(key));
        if (key) pending_dodge = {key, now + reaction, HOLD_MIN_MS + (DWORD)(dodge_rng() % HOLD_SPREAD_MS)};
    }
    for (auto it = flying.begin(); it != flying.end();) it = present.count(it->first) ? std::next(it) : flying.erase(it);
}

const float FLARE_DROP_PITCH = -1.4f, PITCH_COUNTS_PER_RADIAN = 440, PITCH_GAIN = 0.5f, PITCH_MAX_COUNTS = 120;
const double FLARE_LOOK_SECONDS = 0.8, FLARE_RESTORE_SECONDS = 0.4;
inline double flare_look_until = -1;
inline float flare_pitch_before = NAN;

inline float view_pitch() {
    float m[16];
    if (!view_matrix(m)) return NAN;
    return std::atan2(m[13], std::sqrt(m[12] * m[12] + m[14] * m[14]));
}

inline void pitch_toward(float want) {
    float pitch = view_pitch();
    if (std::isfinite(pitch)) input::look_y += std::lround(std::clamp(-(want - pitch) * PITCH_COUNTS_PER_RADIAN * PITCH_GAIN, -PITCH_MAX_COUNTS, PITCH_MAX_COUNTS));
}

inline void auto_flare() {
    double now = now_seconds();
    if (now < flare_look_until) pitch_toward(FLARE_DROP_PITCH);
    else if (std::isfinite(flare_pitch_before) && now < flare_look_until + FLARE_RESTORE_SECONDS) pitch_toward(flare_pitch_before);
    else flare_pitch_before = NAN;
    uintptr_t p = player && rdv<uintptr_t>(player) == g.vt_player ? player : 0;
    uintptr_t thrower = p ? rdv<uintptr_t>(p + THROW_CONTROLLER) : 0;
    if (!flare_due(flare_reply, light_disabled(p), throw_busy(thrower), now)) return;
    if (!std::isfinite(flare_pitch_before)) flare_pitch_before = view_pitch();
    flare_look_until = now + FLARE_LOOK_SECONDS;
    input::press_vk(config::cfg.throw_key, FLARE_CLICK_MS);
    logf_hook("flare: UV light off, dropping a flare (try %d)", flare_reply.tries);
}

inline bool esp_snapshot(float m[16], std::vector<EspTarget>& out, float max_distance) {
    std::lock_guard<std::mutex> l(esp_mx);
    if (view.at < 0 || now_seconds() - view.at > HOLD_SECONDS) return false;
    memcpy(m, view.m, sizeof view.m);
    out.clear();
    for (auto& t : seen_players)
        if (t.distance <= max_distance) out.push_back(t);
    return true;
}

inline void apply_dfa_fall_speed() {
    float cur = rdv<float>(dfa_fall_speed, NAN);
    if (std::isnan(dfa_fall_original)) {
        if (!(cur > 0)) return;
        dfa_fall_original = cur;
    }
    Tweak* t = find_tweak("h_dfa_height");
    float strength = tweak_applies(*t) ? std::clamp((t->factor - 1.0f) / (t->max - 1.0f), 0.0f, 1.0f) : 0.0f;
    float want = dfa_fall_original + (DFA_FALL_SPEED_AT_MAX - dfa_fall_original) * strength;
    if (cur != want) wr<float>(dfa_fall_speed, want);
}

inline int keep_uv_charge() {
    int kept = 0;
    for (uintptr_t e : g.equipment) {
        if (rdv<uintptr_t>(e) != g.vt_equipment) continue;
        kept++;
        float charge = rdv<float>(e + UV_CHARGE, NAN);
        if (!(charge >= 0 && charge <= 1)) continue;
        if (charge < 1) wr<float>(e + UV_CHARGE, 1.0f);
        if (rdv<uint8_t>(e + UV_EXHAUSTED)) wr<uint8_t>(e + UV_EXHAUSTED, 0);
    }
    return kept;
}

inline std::atomic<bool> objects_missing{false}, respawned{false};

inline int keep_rope_energy() {
    int live = 0;
    auto containers = param_containers();
    float full = containers.empty() ? NAN : rdv<float>(param_value(containers[0], "RopeMaxEnergy"), NAN);
    for (uintptr_t r : g.ropes) {
        if (rdv<uintptr_t>(r) != g.vt_rope) continue;
        live++;
        float energy = rdv<float>(r + ROPE_ENERGY, NAN);
        if (!(full > 0 && full < 1000) || !(energy >= 0 && energy <= full)) continue;
        if (energy < full) wr<float>(r + ROPE_ENERGY, full);
        if (rdv<uint8_t>(r + ROPE_DEPLETED)) wr<uint8_t>(r + ROPE_DEPLETED, 0);
    }
    return live;
}

inline std::string gear_report() {
    auto containers = param_containers();
    char b[96];
    snprintf(b, sizeof b, "rope max %.2f", containers.empty() ? NAN : rdv<float>(param_value(containers[0], "RopeMaxEnergy"), NAN));
    std::string out = b;
    for (uintptr_t r : g.ropes) {
        snprintf(b, sizeof b, ", rope %s %.2f%s", rdv<uintptr_t>(r) == g.vt_rope ? "live" : "dead", rdv<float>(r + ROPE_ENERGY, NAN), rdv<uint8_t>(r + ROPE_DEPLETED) ? " depleted" : "");
        out += b;
    }
    for (uintptr_t e : g.equipment) {
        snprintf(b, sizeof b, ", uv %s %.3f%s", rdv<uintptr_t>(e) == g.vt_equipment ? "live" : "dead", rdv<float>(e + UV_CHARGE, NAN), rdv<uint8_t>(e + UV_EXHAUSTED) ? " exhausted" : "");
        out += b;
    }
    return out;
}

inline void note_gear(bool watched) {
    static std::string last;
    static DWORD last_at = 0;
    const DWORD GEAR_LOG_GAP = 3000;
    if (!watched || GetTickCount() - last_at < GEAR_LOG_GAP) return;
    std::string now = gear_report();
    if (now == last) return;
    last = now, last_at = GetTickCount();
    logf_hook("gear: %s", now.c_str());
}

inline uintptr_t logical_level() {
    uintptr_t profile = game_profile(), level = profile ? rdv<uintptr_t>(profile + PROFILE_PLAYER) : 0;
    return level && g.vt_logical_level && rdv<uintptr_t>(level) == g.vt_logical_level ? level : 0;
}

inline uintptr_t own_logical_player(uintptr_t who) {
    uintptr_t level = logical_level(), from_level = level ? rdv<uintptr_t>(level + LOGICAL_PLAYER) : 0;
    if (from_level && rdv<uintptr_t>(from_level) == g.vt_logical_player) return from_level;
    uintptr_t from_profile = logical_player(profile_player());
    return from_profile ? from_profile : logical_player(who);
}

const int LOGICAL_PLAYERS = 0x9c0, LOGICAL_PLAYER_COUNT = 0x9c8, LOGICAL_PLAYER_SPAN = 0x1000;
const uint32_t LOGICAL_PLAYERS_MAX = 64;
inline std::atomic<int> body_link{-1};

inline std::vector<uintptr_t> logical_players() {
    std::vector<uintptr_t> out;
    uintptr_t level = logical_level();
    uintptr_t list = level ? rdv<uintptr_t>(level + LOGICAL_PLAYERS) : 0;
    uint32_t n = level ? rdv<uint32_t>(level + LOGICAL_PLAYER_COUNT) : 0;
    for (uint32_t i = 0; list && i < n && i < LOGICAL_PLAYERS_MAX; i++)
        if (uintptr_t lp = rdv<uintptr_t>(list + i * 8); lp && rdv<uintptr_t>(lp) == g.vt_logical_player) out.push_back(lp);
    return out;
}

inline int learn_body_link(uintptr_t mine, uintptr_t body) {
    for (int off = 8; mine && body && off < LOGICAL_PLAYER_SPAN; off += 8)
        if (rdv<uintptr_t>(mine + off) == body) {
            logf_hook("players: a LogicalPlayer points at its player at +%x", off);
            return off;
        }
    return -1;
}

inline uintptr_t remote_logical_player(uintptr_t p) {
    uintptr_t level = logical_level(), mine = level ? rdv<uintptr_t>(level + LOGICAL_PLAYER) : 0;
    if (!mine || rdv<uintptr_t>(mine) != g.vt_logical_player) return 0;
    if (p == player) return mine;
    if (body_link < 0 && alive(player)) body_link = learn_body_link(mine, player);
    auto all = logical_players();
    std::vector<uintptr_t> others;
    for (uintptr_t lp : all) {
        if (lp == mine) continue;
        if (body_link >= 0 && rdv<uintptr_t>(lp + body_link) == p) return lp;
        others.push_back(lp);
    }
    if (body_link >= 0 || others.empty()) return 0;
    for (uintptr_t lp : others)
        if (rdv<int>(lp + PLAYER_ROLE) != rdv<int>(others[0] + PLAYER_ROLE) || rdv<int>(lp + PLAYER_TEAM) != rdv<int>(others[0] + PLAYER_TEAM)) return 0;
    return others[0];
}

inline std::string layout(uintptr_t obj, size_t span) {
    std::string out;
    for (size_t off = 0; off < span; off += 8) {
        uintptr_t v = rdv<uintptr_t>(obj + off);
        if (v < 0x10000) continue;
        std::string name = game::class_name(v);
        if (name == "?") continue;
        char part[128];
        snprintf(part, sizeof part, " +%zx %s", off, name.c_str());
        out += part;
    }
    return out;
}

inline void log_layouts(uintptr_t who) {
    const size_t PLAYER_SPAN = 0x1600, PROFILE_SPAN = 0x200;
    if (who) logf_hook("layout: player%s", layout(who, PLAYER_SPAN).c_str());
    if (uintptr_t profile = game_profile()) logf_hook("layout: profile%s", layout(profile, PROFILE_SPAN).c_str());
    const size_t LEVEL_SPAN = 0x1000;
    if (uintptr_t level = logical_level()) {
        uintptr_t lp = rdv<uintptr_t>(level + LOGICAL_PLAYER);
        logf_hook("layout: logical level +9d8 %s role %d,%s", lp ? game::class_name(lp).c_str() : "none", lp ? rdv<int>(lp + PLAYER_ROLE, -1) : -1, layout(level, LEVEL_SPAN).c_str());
    }
}

inline void log_players(uintptr_t who) {
    std::vector<uintptr_t> players;
    {
        std::lock_guard<std::mutex> l(esp_mx);
        players = esp_players;
    }
    static size_t logged = ~(size_t)0;
    if (players.size() == std::exchange(logged, players.size())) return;
    std::string out;
    for (uintptr_t p : players) {
        uintptr_t lp = logical_player(p);
        char part[160];
        snprintf(part, sizeof part, " [%s %s, logical player %s, role %d]", p == who ? "you" : "other", game::class_name(p).c_str(), lp ? "found" : "none", lp ? rdv<int>(lp + PLAYER_ROLE, -1) : -1);
        out += part;
    }
    logf_hook("players: %zu%s", players.size(), out.c_str());
}

inline void update_side(uintptr_t who, bool new_player) {
    static DWORD player_since = 0;
    if (!who || new_player) player_since = who ? GetTickCount() : 0;
    uintptr_t lp = who ? own_logical_player(who) : 0;
    int now = lp ? (rdv<int>(lp + PLAYER_ROLE) == ROLE_HUNTER ? SIDE_HUNTER : SIDE_SURVIVOR)
              : who && hunter_in_match ? SIDE_SURVIVOR
              : player_since && GetTickCount() - player_since >= side_settle_ms ? SIDE_UNKNOWN : SIDE_PENDING;
    if (side.exchange(now) != now) logf_hook("side: %s", SIDE_NAMES[now]);
}

inline void tick() {
    std::lock_guard<std::mutex> l(game::mx);
    bool prison_missing = !pause_prison() && is_on("prison_pause");
    bool afk_missing = !apply_anti_afk(is_on("anti_afk")) && is_on("anti_afk");
    bool uv_missing = is_on("uv") && !keep_uv_charge();
    float uv_slow = find_tweak("uv_slow")->factor;
    bool uv_slow_missing = false;
    if (!is_on("uv") && uv_slow > 1.0f) uv_slow_missing = !slow_uv_drain(uv_slow);
    else uv_last_charge.clear();
    bool rope_missing = is_on("hook") && !keep_rope_energy();
    note_gear(is_on("hook") || is_on("uv") || uv_slow > 1.0f);
    patch_lockpick(is_on("lockpick"));
    patch_pound(is_on("z_pound_hits"));
    block_forced_damage(is_on("god"));
    if (Tweak* t = find_tweak("spike_range"))
        apply_cached_vars(SPIKE_VARS, std::size(SPIKE_VARS), std::clamp((t->factor - 1.0f) / (t->max - 1.0f), 0.0f, 1.0f));
    apply_spit_radius(playing_hunter() ? std::clamp(find_tweak("z_spit")->factor.load(), 1.0f, find_tweak("z_spit")->max) : 1.0f);
    bool bozak_missing = is_on("bozak_pause") && std::none_of(g.bozak_timers.begin(), g.bozak_timers.end(),
                                                              [](uintptr_t t) { return g.vt_bozak_timer && rdv<uintptr_t>(t) == g.vt_bozak_timer; });
    objects_missing = prison_missing || uv_missing || uv_slow_missing || rope_missing || afk_missing || bozak_missing;
    player = find_player();
    if (alive(player)) {
        apply_weapon_edits();
        game::reapply_stats();
        plan_carried_edits();
        keep_stacks(is_on("ammo"), is_on("supplies"));
        keep_durability(is_on("durability"));
        if (is_on("no_reload") && rdv<uintptr_t>(player) == g.vt_player) fill_magazines(player);
        auto wish = g.descs.find(LAST_WISH);
        last_wish_desc = is_on("last_wish") && wish != g.descs.end() && game::desc_alive(wish->second) ? wish->second : 0;
        if (last_wish_desc && rdv<uintptr_t>(player) == g.vt_player) hold_last_round(player);
        dupe_drops(is_on("item_dupe"));
        if (is_on("one_hit")) weaken_enemies();
        if (is_on("one_hit_hunter")) weaken_hunter();
        destroy_nests_step();
    }
    uintptr_t provider = alive(player) ? rdv<uintptr_t>(player + PARAM_PROVIDER) : 0;
    uintptr_t before = player_provider.exchange(provider);
    if (provider && before && provider != before) {
        logf_hook("player changed (respawn or level load), finding game objects again");
        respawned = true;
    }
    static uintptr_t last_player = 0;
    uintptr_t who = alive(player) ? player : 0;
    bool new_player = who != std::exchange(last_player, who) || (provider && before && provider != before);
    bool hunter_now = who && hunter_is_someone_else();
    if (hunter_in_match.exchange(hunter_now) != hunter_now) logf_hook("pvp: %s", hunter_now ? "a Night Hunter is in the match" : "no Night Hunter in the match");
    update_side(who, new_player);
    static DWORD layout_at = 0;
    const DWORD LAYOUT_DELAY = 8000;
    if (new_player) layout_at = who ? GetTickCount() : 0;
    if (layout_at && GetTickCount() - layout_at > LAYOUT_DELAY) layout_at = 0, log_layouts(who);
    log_players(who);
    install_var_hook();
    apply_dfa_fall_speed();
    apply_uv_light(config::cfg.uv.on, config::cfg.uv.color, config::cfg.uv.glow);
    apply_overrides();
    if (!player) return;
    read_skill_levels();
    set_xp_factor(find_tweak("xp")->factor);
    boost_xp(find_tweak("xp")->factor);
    hook_health(is_on("god"), std::clamp(find_tweak("damage_taken")->factor.load(), 1.0f, find_tweak("damage_taken")->max));
    if (is_on("stamina") || is_on("z_energy")) keep_stamina();
    else best_stamina[0] = best_stamina[1] = 0;
}

inline uint32_t reads_of(const char* name) {
    auto it = param_ids.find(name);
    return it == param_ids.end() || it->second + 1 >= PARAM_SLOTS ? 0 : cached[it->second + 1].reads.load();
}

inline std::string tree_report() {
    uintptr_t container = skill_container();
    char head[64];
    snprintf(head, sizeof head, "container %llx trees %llx ", (unsigned long long)container, (unsigned long long)rdv<uintptr_t>(container + SKILL_TREES));
    std::string out = head;
    for (auto& t : TREES) out += std::to_string(t.type) + ":" + std::to_string(tree_level(t.type)) + "/" + std::to_string(tree_max(t.type)) + " ";
    return out;
}

inline std::string local_class() {
    uintptr_t local = local_object();
    return local ? game::class_name(local) : "none";
}

inline std::string describe() {
    char b[2048];
    snprintf(b, sizeof b,
             "player %s (%zu scanned, local root %s, local %s), side %s (logical player %s, role %d, provider %s, profile player %s), health %.0f, stamina %.0f, params %zu, cache hook %s (hook reads %u, uv reads %u), "
             "ammo flag %s, set level %s, xp level %s, script vars %s, lockpick %s, god patch %s, pound patch %s, spit radii %zu, pvp rank survivor %d hunter %d, trees %s, enemies %zu, overrides %zu, equipment %zu, ropes %zu, "
             "prison data %zu (start %.1f end %.1f), prison sensors %zu, positions %s (player +%x, sensor +%x/+%x)",
             player ? "ok" : "missing", g.players.size(), local_player_root ? "ok" : "missing", local_class().c_str(), SIDE_NAMES[side.load()],
             !alive(player) ? "no player" : own_logical_player(player) ? "ok" : rdv<uintptr_t>(player + LOGICAL_PLAYER) ? "other class" : "none",
             own_logical_player(player) ? rdv<int>(own_logical_player(player) + PLAYER_ROLE) : -1,
             !alive(player) ? "no player" : own_provider(rdv<uintptr_t>(player + PARAM_PROVIDER)) ? "ok" : profile_player() && rdv<uintptr_t>(profile_player() + PARAM_PROVIDER) ? "profile" : "none",
             !profile_player() ? (game_profile() ? "none" : "no profile") : profile_player() == player ? "same" : game::class_name(profile_player()).c_str(),
             health(), stamina(),
             param_ids.size(), cache_get_original ? "ok" : cache_get_fn ? "not installed" : "missing", reads_of("GrapplingHookCooldown"),
             reads_of("FlashlightDrainMul"), unlimited_ammo_flag ? "ok" : "missing", set_level_fn ? "ok" : "missing",
             level_from_xp_fn ? "ok" : "missing", var_root ? "ok" : "missing", !lockpick_patch ? "missing" : lockpick_patched() ? "on" : "ready",
             !forced_damage_jump ? "missing" : forced_damage_blocked() ? "on" : "ready", !pound_exposure_check ? "missing" : pound_always_hits() ? "on" : "ready", spit_radius_originals.size(), pvp_rank(false), pvp_rank(true), tree_report().c_str(),
             enemy_modules.size(), saved_bytes.size(),
             g.equipment.size(), g.ropes.size(), g.prison_data.size(), g.prison_data.empty() ? NAN : rdv<float>(g.prison_data[0] + PRISON_START_TIME, NAN),
             g.prison_data.empty() ? NAN : rdv<float>(g.prison_data[0] + PRISON_END_TIME, NAN), g.prison_sensors.size(),
             get_position && set_position ? "ok" : "missing", game::g.player_control, game::g.sensor_control, game::g.sensor_rtti);
    return b;
}

}

#define FATRAINER_UPDATE_HOOK(n)                                                                                    \
    ".globl fatrainer_update_hook" #n "\n"                                                                          \
    "fatrainer_update_hook" #n ":\n"                                                                                \
    "push %rcx\npush %rdx\npush %r8\npush %r9\nsub $0x68, %rsp\n"                                                  \
    "movdqu %xmm0, 0x20(%rsp)\nmovdqu %xmm1, 0x30(%rsp)\nmovdqu %xmm2, 0x40(%rsp)\nmovdqu %xmm3, 0x50(%rsp)\n"     \
    "call fatrainer_module_update\n"                                                                                \
    "movdqu 0x20(%rsp), %xmm0\nmovdqu 0x30(%rsp), %xmm1\nmovdqu 0x40(%rsp), %xmm2\nmovdqu 0x50(%rsp), %xmm3\n"     \
    "add $0x68, %rsp\npop %r9\npop %r8\npop %rdx\npop %rcx\n"                                                       \
    "jmp *fatrainer_update_original+" #n "*8(%rip)\n"

asm(".text\n" FATRAINER_UPDATE_HOOK(0) FATRAINER_UPDATE_HOOK(1) FATRAINER_UPDATE_HOOK(2));

extern "C" void fatrainer_module_update(uintptr_t module) {
    static cheats::Cheat* one_hit = cheats::find("one_hit");
    cheats::module_hook_at.store(GetTickCount(), std::memory_order_relaxed);
    bool nests = cheats::side.load(std::memory_order_relaxed) == cheats::SIDE_SURVIVOR;
    if ((!one_hit->on && !nests) || !cheats::is_enemy_module(module)) return;
    if (cheats::is_nest_module(module)) {
        if (nests) cheats::saw_nest(module);
        return;
    }
    if (!one_hit->on) return;
    float cur = cheats::rdv<float>(module + cheats::MODULE_HEALTH, NAN);
    if (cur > cheats::ONE_HIT_HEALTH && cur < 1e7f) cheats::wr<float>(module + cheats::MODULE_HEALTH, cheats::ONE_HIT_HEALTH);
}
