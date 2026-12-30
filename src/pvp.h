#pragma once
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <map>
#include <cstdint>
#include <vector>
#include "cheats.h"
#include "config.h"
#include "detect.h"
#include "game.h"

namespace pvp {

enum Event { EV_DROPKICK, EV_DFA, EV_TACKLE, EV_POUNCE, EV_POUND, EV_SPIT, EV_CLAW, EV_KICK, EV_EVADE, EV_IMPALE, EV_NEST_DAMAGE, EV_NEST_DEATH,
             EV_DAMAGE, EV_DEATH, EV_HEALTH, EV_EXPLOSION, EV_BURN, EV_COUNT };

struct Shield { bool unspikeable, undropkickable, no_dfa, lock_tackle, lock_pounce, lock_pound, lock_spit; };

inline bool refuse(Event e, const Shield& s) {
    switch (e) {
    case EV_IMPALE: return s.unspikeable;
    case EV_DROPKICK: return s.undropkickable;
    case EV_DFA: return s.no_dfa;
    case EV_TACKLE: return s.lock_tackle;
    case EV_POUNCE: return s.lock_pounce;
    case EV_POUND: return s.lock_pound;
    case EV_SPIT: return s.lock_spit;
    default: return false;
    }
}

inline bool evade_with(const char* cheat, int attack, int method) { return cheats::is_on(cheat) && config::cfg.pvp.evade[attack] == method; }

inline Shield shield_now() {
    return {cheats::is_on("unspikeable"), cheats::is_on("undropkickable"), cheats::is_on("no_dfa"),
            evade_with("evade_tackle", config::EVADE_TACKLE, config::EVADE_LOCK), evade_with("evade_pounce", config::EVADE_POUNCE, config::EVADE_LOCK),
            evade_with("evade_pound", config::EVADE_POUND, config::EVADE_LOCK), evade_with("evade_spit", config::EVADE_SPIT, config::EVADE_LOCK)};
}

inline const char* event_name(Event e) {
    switch (e) {
    case EV_DROPKICK: return "dropkick";
    case EV_DFA: return "death from above";
    case EV_TACKLE: return "tackle";
    case EV_POUNCE: return "pounce";
    case EV_POUND: return "ground pound";
    case EV_SPIT: return "spit";
    case EV_IMPALE: return "spike impale";
    default: return "attack";
    }
}

const char* const GRAB_APPLY_CODE = "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 20 83 B9 88 02 00 00 00 48 8B F2 48 8B F9 7C 07";
const uint8_t GRAB_APPLY_PROLOGUE[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57};
const char* const KNOCK_APPLY_CODE =
    "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 30 8B 81 88 02 00 00 33 F6 49 8B F8 4C 8B F2";
const uint8_t KNOCK_APPLY_PROLOGUE[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18};
const int GRAB_ID = 0x288, MSG_ID = 0x40, MSG_KIND = 0x48, MSG_TARGET = 0x28;

const char* const GRAB_START_CODE = "48 8B C4 55 48 8D 68 A8 48 81 EC 50 01 00 00 48 89 58 08 41 8B D8 48 89 70 10 48 8B F1 48 89 78 18 48 8D 4C 24 40 48 8B FA";
const int KIND_TACKLE = 2, KIND_DROPKICK = 5;
using GrabStartFn = void(__fastcall*)(uintptr_t controller, uintptr_t target, int kind);

inline Event grab_event(int kind) {
    switch (kind) {
    case 1: return EV_POUNCE;
    case KIND_TACKLE: return EV_TACKLE;
    case 3: return EV_POUND;
    case 4: return EV_DFA;
    case KIND_DROPKICK: return EV_DROPKICK;
    default: return EV_COUNT;
    }
}

const char* const DODGE_BREAK_CALL = "8B 81 98 02 00 00 C1 E8 02 A8 01 75 05 E8 ? ? ? ?";
const char* const FLAG_BREAK_CALL = "48 8B 89 88 0C 00 00 E8 ? ? ? ? 40 F6 C5 08";
const int DODGE_BREAK_AT = 13, FLAG_BREAK_AT = 7;
const int GRAB_OWNER = 0x250, GRAB_TARGET = 0x270, GRAB_KIND = 0x290, GRAB_STATE = 0x294, DODGED = 0x4b4, DODGE_READY = 0x4b3, STATE_CAUGHT = 1, NET_OBJECT = 0x28;
using GrabBreakFn = void(__fastcall*)(uintptr_t controller);
using SendNowFn = void (*)(uintptr_t net_object);

const char* const SPIKE_START_CALL = "FF 50 20 44 8B C7 48 8B D3 48 8B 88 ? ? ? ? E8 ? ? ? ?";
const int SPIKE_CONTROLLER_AT = 12, SPIKE_CALL_AT = 16;
const uint8_t SPIKE_START_PROLOGUE[] = {0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x50};
const DWORD REFUSE_LOG_GAP = 5000, SEARCH_LOG_GAP = 1000;

const char* const SPIKE_SEARCH_CODE = "48 8B C4 48 89 50 10 55 53 56 57 41 55 41 56 41 57 48 8D A8 D8 FE FF FF 48 81 EC F0 01 00 00 33 F6 C7 01 FF FF FF FF";
const uint8_t SPIKE_SEARCH_PROLOGUE[] = {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x50, 0x10, 0x55, 0x53, 0x56, 0x57, 0x41, 0x55, 0x41, 0x56};

const char* const SLOWMO_PICK_CODE = "40 53 48 83 EC 20 48 8B 81 B8 13 00 00 48 8B D9 80 78 5C 00";
const uint8_t SLOWMO_PICK_PROLOGUE[] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x81, 0xB8, 0x13, 0x00, 0x00, 0x48, 0x8B, 0xD9};
const int GRAB_CONTROLLER = 0xc88, GRAB_TIME = 0x2a0, GRAB_PLANNED = 0x2a4, SLOWMO_GRAB_OVERRUN = 7, SLOWMO_NONE = 0;
const float SLOWMO_OVERRUN_MAX = 0.03f;

using SpikeStartFn = bool(__fastcall*)(uintptr_t controller, uintptr_t spike, int kind);
using SpikeSearchFn = bool(__fastcall*)(uintptr_t result, uintptr_t owner, const cheats::Vec3* from, const cheats::Vec3* velocity, float time,
                                        float gravity, uintptr_t player);
const float SPIKE_SPEED_MAX = 3, SPIKE_TURN_MAX_DEG = 180, SPIKE_TURN_STEP_DEG = 30, DEG = 3.14159265f / 180;
inline uintptr_t spike_start_fn = 0;
inline int spike_controller = -1;
inline SpikeStartFn spike_start_original = nullptr;
inline uintptr_t spike_search_fn = 0;
inline SpikeSearchFn spike_search_original = nullptr;
using SlowmoPickFn = int(__fastcall*)(uintptr_t player);
inline uintptr_t slowmo_pick_fn = 0;
inline SlowmoPickFn slowmo_pick_original = nullptr;
using GrabApplyFn = uintptr_t(__fastcall*)(uintptr_t controller, uintptr_t message);
using KnockApplyFn = uintptr_t(__fastcall*)(uintptr_t controller, uintptr_t attacker, uintptr_t message);
inline uintptr_t grab_apply_fn = 0, knock_apply_fn = 0, grab_start_fn = 0, dodge_break_call = 0, flag_break_call = 0;
inline GrabBreakFn grab_break = nullptr;
inline SendNowFn send_now = nullptr;
inline bool breaks_hooked = false;

const char* const HEAL_HIT_CODE = "48 8D 05 ? ? ? ? 48 89 44 24 48 0F 28 D6 C7 44 24 40 FF FF FF FF 48 8D 05 ? ? ? ? C7 44 24 38 FF FF FF FF "
                                  "48 8B D3 48 89 44 24 30 48 89 44 24 28 48 89 7C 24 20 E8 ? ? ? ?";
const int HEAL_HIT_CALL = 56, HIT_SOURCE = 0x28, HIT_PLAIN = -1, HIT_EXPLOSION = 3;
const float EXPLODE_DAMAGE = 100000, EXPLODE_FORCE = 10;
using HitFn = void(__fastcall*)(uintptr_t from, uintptr_t target, float damage, float force, uintptr_t source, const cheats::Vec3* at,
                                const cheats::Vec3* direction, int element, int type, const uint32_t* item, float, float, float, int flags);
inline HitFn hit = nullptr;
inline const uint32_t* no_item = nullptr;
inline GrabApplyFn grab_apply_original = nullptr;
inline KnockApplyFn knock_apply_original = nullptr;

const char* const REVIVE_BODY_CODE =
    "45 84 E4 74 31 48 8D 4B 18 FF 15 ? ? ? ? 48 85 C0 74 22 48 8D 4B 18 FF 15 ? ? ? ? 48 8B C8 48 8B 10 FF 92 A0 00 00 00 B2 01 48 8B C8 4C 8B 00 41 FF 50 68";
const int REVIVE_BODY_AT = 42;
const uint8_t SKIP_MISSING_BODY[] = {0x48, 0x91, 0xE3, 0x08, 0x48, 0x8B, 0x01, 0xB2, 0x01, 0xFF, 0x50, 0x68};
inline uintptr_t revive_body = 0;

inline bool guard_revive() {
    if (revive_body) cheats::write_code(revive_body, SKIP_MISSING_BODY, sizeof SKIP_MISSING_BODY);
    return revive_body != 0;
}

inline void locate(uintptr_t base) {
    auto hits = game::find_code(base, SPIKE_START_CALL, 2);
    if (hits.size() != 1) return;
    spike_controller = game::rdv<int32_t>(hits[0] + SPIKE_CONTROLLER_AT);
    spike_start_fn = hits[0] + SPIKE_CALL_AT + 5 + game::rdv<int32_t>(hits[0] + SPIKE_CALL_AT + 1);
    if (auto search = game::find_code(base, SPIKE_SEARCH_CODE, 2); search.size() == 1) spike_search_fn = search[0];
    if (auto pick = game::find_code(base, SLOWMO_PICK_CODE, 2); pick.size() == 1) slowmo_pick_fn = pick[0];
    if (auto grab = game::find_code(base, GRAB_APPLY_CODE, 2); grab.size() == 1) grab_apply_fn = grab[0];
    if (auto knock = game::find_code(base, KNOCK_APPLY_CODE, 2); knock.size() == 1) knock_apply_fn = knock[0];
    if (auto start = game::find_code(base, GRAB_START_CODE, 2); start.size() == 1) grab_start_fn = start[0];
    if (auto body = game::find_code(base, REVIVE_BODY_CODE, 2); body.size() == 1) revive_body = body[0] + REVIVE_BODY_AT;
    if (auto heal = game::find_code(base, HEAL_HIT_CODE, 2); heal.size() == 1)
        no_item = (const uint32_t*)game::rip_target(heal[0], 3, 7), hit = (HitFn)game::rip_target(heal[0] + HEAL_HIT_CALL, 1, 5);
    auto dodge = game::find_code(base, DODGE_BREAK_CALL, 2), flag = game::find_code(base, FLAG_BREAK_CALL, 2);
    if (dodge.size() != 1 || flag.size() != 1) return;
    dodge_break_call = dodge[0] + DODGE_BREAK_AT, flag_break_call = flag[0] + FLAG_BREAK_AT;
    grab_break = (GrabBreakFn)game::rip_target(dodge_break_call, 1, 5);
    if ((uintptr_t)grab_break != game::rip_target(flag_break_call, 1, 5)) grab_break = nullptr;
}

const int32_t NO_TRAP = -1, STAND_IN_TRAP = 0, LAST_OBJECT_ID = 0x7ffff;
struct SpikeHit { int32_t trap; cheats::Vec3 at, axis; float gravity, time; };
static_assert(sizeof(SpikeHit) == 0x24, "spike search result");

inline SpikeHit safe_spike(SpikeHit hit) {
    if (hit.trap < NO_TRAP || hit.trap > LAST_OBJECT_ID) hit.trap = STAND_IN_TRAP;
    return hit;
}

inline bool own_spike_controller(uintptr_t controller) {
    uintptr_t me = cheats::local_object();
    return me && spike_controller > 0 && controller == game::rdv<uintptr_t>(me + spike_controller);
}

inline bool __fastcall spike_start_hook(uintptr_t controller, uintptr_t spike, int kind) {
    bool mine = own_spike_controller(controller), refuse = mine && pvp::refuse(EV_IMPALE, shield_now());
    static DWORD last = 0;
    if (GetTickCount() - last > REFUSE_LOG_GAP)
        last = GetTickCount(), cheats::logf_hook("pvp: spike impale on %s (kind %d)%s", mine ? "you" : "another player", kind, refuse ? ", refused" : "");
    SpikeHit hit;
    if (refuse || !game::rd(spike, &hit, sizeof hit)) return false;
    hit = safe_spike(hit);
    return spike_start_original(controller, (uintptr_t)&hit, kind);
}

inline std::vector<cheats::Vec3> spike_throws(cheats::Vec3 v, float range, float turn) {
    float speed = 1 + (SPIKE_SPEED_MAX - 1) * range;
    std::vector<cheats::Vec3> out{{v.x * speed, v.y, v.z * speed}};
    for (float a = SPIKE_TURN_STEP_DEG; a <= SPIKE_TURN_MAX_DEG * turn + 0.01f; a += SPIKE_TURN_STEP_DEG)
        for (float side : {a, -a}) {
            if (a >= SPIKE_TURN_MAX_DEG && side < 0) continue;
            float c = std::cos(side * DEG), sn = std::sin(side * DEG);
            out.push_back({(v.x * c - v.z * sn) * speed, v.y, (v.x * sn + v.z * c) * speed});
        }
    return out;
}

const double KILL_PENDING_SECONDS = 4;
const float KILL_FLIGHT = 0.1f;
inline std::mutex kill_mx;
inline std::map<uintptr_t, double> kill_pending;

inline bool kill_wanted(uintptr_t p) {
    std::lock_guard<std::mutex> l(kill_mx);
    auto it = kill_pending.find(p);
    return it != kill_pending.end() && cheats::now_seconds() < it->second;
}

inline bool spikes_here(uintptr_t result, uintptr_t owner, const cheats::Vec3* from, const cheats::Vec3* velocity, float gravity, uintptr_t player) {
    cheats::Vec3 axis{1, 0, 0};
    if (float h = velocity ? std::sqrt(velocity->x * velocity->x + velocity->z * velocity->z) : 0; h > 0.01f) axis = {velocity->x / h, 0, velocity->z / h};
    *(SpikeHit*)result = {STAND_IN_TRAP, *from, axis, gravity, KILL_FLIGHT};
    cheats::logf_hook("pvp: auto-kill puts spikes under a player");
    std::lock_guard<std::mutex> l(kill_mx);
    kill_pending.erase(owner), kill_pending.erase(player);
    return true;
}

inline bool __fastcall spike_search_hook(uintptr_t result, uintptr_t owner, const cheats::Vec3* from, const cheats::Vec3* velocity, float time,
                                         float gravity, uintptr_t player) {
    if (from && (kill_wanted(owner) || kill_wanted(player))) return spikes_here(result, owner, from, velocity, gravity, player);
    float range = cheats::tweak_strength("spike_range"), turn = cheats::tweak_strength("spike_angle");
    std::vector<cheats::Vec3> throws = velocity ? spike_throws(*velocity, range, turn) : std::vector<cheats::Vec3>{};
    size_t caught = 0;
    bool found = !velocity && spike_search_original(result, owner, from, velocity, time, gravity, player);
    for (; caught < throws.size() && !found; caught++) found = spike_search_original(result, owner, from, &throws[caught], time, gravity, player);
    static DWORD last = 0;
    if (GetTickCount() - last > SEARCH_LOG_GAP) {
        last = GetTickCount();
        float speed = velocity ? std::sqrt(velocity->x * velocity->x + velocity->z * velocity->z) : 0;
        cheats::logf_hook("pvp: spike search from gamedll+%llx, throw %.1f m/s for %.2f s, %s", (unsigned long long)((uintptr_t)__builtin_return_address(0) - game::g.base),
                          speed, time, found ? caught > 1 ? "a trap off the throw caught" : "a trap caught" : "no trap");
    }
    return found;
}

inline int __fastcall slowmo_pick_hook(uintptr_t player) {
    int mode = slowmo_pick_original(player);
    if (mode != SLOWMO_GRAB_OVERRUN) return mode;
    uintptr_t grab = game::rdv<uintptr_t>(player + GRAB_CONTROLLER);
    return game::rdv<float>(grab + GRAB_TIME) - game::rdv<float>(grab + GRAB_PLANNED) > SLOWMO_OVERRUN_MAX ? SLOWMO_NONE : mode;
}

inline bool refuse_grab(uintptr_t controller, uintptr_t message, bool at_me, const char* how) {
    int id = game::rdv<int>(message + MSG_ID, -1), kind = game::rdv<int>(message + MSG_KIND, -1);
    if (!at_me || id < 0 || id == game::rdv<int>(controller + GRAB_ID, -1)) return false;
    Event e = grab_event(kind);
    bool refused = pvp::refuse(e, shield_now());
    static DWORD last = 0;
    if (GetTickCount() - last > REFUSE_LOG_GAP)
        last = GetTickCount(), cheats::logf_hook("pvp: %s on you (%s, kind %d)%s", event_name(e), how, kind, refused ? ", refused" : "");
    return refused;
}

const int MSG_OWNER = 0x08;
inline std::atomic<uintptr_t> pouncer{0};
inline std::atomic<double> pounced_at{-1};

inline detect::Kind detect_kind(Event e) {
    switch (e) {
    case EV_DROPKICK: return detect::K_DROPKICK;
    case EV_DFA: return detect::K_DFA;
    case EV_POUNCE: return detect::K_POUNCE;
    case EV_TACKLE: return detect::K_TACKLE;
    case EV_POUND: return detect::K_POUND;
    default: return detect::K_COUNT;
    }
}

inline uintptr_t tracked(uintptr_t player) {
    uintptr_t lp = cheats::logical_player(player);
    return lp ? lp : player;
}

inline void measure_attack(uintptr_t owner, uintptr_t target, uintptr_t message, uintptr_t me) {
    detect::Kind k = detect_kind(grab_event(game::rdv<int>(message + MSG_KIND)));
    int id = game::rdv<int>(message + MSG_ID, -1);
    cheats::Vec3 a, b;
    if (k == detect::K_COUNT || !owner || !target || owner == me || owner == target || id < 0 || game::g.player_control < 0 ||
        !cheats::position_of(owner + game::g.player_control, &a) || !cheats::position_of(target + game::g.player_control, &b))
        return;
    float d = cheats::distance(a, b);
    double now = cheats::now_seconds();
    std::lock_guard<std::mutex> l(detect::players_mx);
    auto& attacker = detect::players[tracked(owner)];
    if (!attacker.grabs.add(attacker.tracker, k, target, id, now)) return;
    attacker.tracker.sample(k, d);
    if (target != me && (k == detect::K_POUND || k == detect::K_DFA)) detect::players[tracked(target)].watch.hurt(now);
}

inline uintptr_t owner_of_controller(uintptr_t controller, uintptr_t me) {
    if (me && game::rdv<uintptr_t>(me + GRAB_CONTROLLER) == controller) return me;
    std::lock_guard<std::mutex> l(cheats::esp_mx);
    for (auto& t : cheats::seen_players)
        if (cheats::alive(t.p) && game::rdv<uintptr_t>(t.p + GRAB_CONTROLLER) == controller) return t.p;
    return 0;
}

inline bool everyone_moves(double now) {
    const double SAME_TIME = 3;
    static double moved_at = -SAME_TIME, last_at = -1;
    static cheats::Vec3 last{};
    cheats::Vec3 me = cheats::player_position();
    if (last_at >= 0 && !(cheats::distance(me, last) < detect::TELEPORT_JUMP)) moved_at = now;
    last = me, last_at = now;
    return now - moved_at < SAME_TIME;
}

inline bool nothing_below(const cheats::EspTarget& t) {
    const float NEAR_ENOUGH = 60, ABOVE_FEET = 0.5f, DEPTH = 15;
    if (!cheats::raytrace || !cheats::local_player() || t.distance > NEAR_ENOUGH) return false;
    return cheats::clear_line({t.feet.x, t.feet.y + ABOVE_FEET, t.feet.z}, {t.feet.x, t.feet.y - DEPTH, t.feet.z});
}

inline void watch_players() {
    const DWORD EVERY_MS = 100;
    static DWORD at = 0;
    if (GetTickCount() - at < EVERY_MS) return;
    at = GetTickCount();
    std::vector<cheats::EspTarget> seen;
    {
        std::lock_guard<std::mutex> l(cheats::esp_mx);
        seen = cheats::seen_players;
    }
    auto here = cheats::logical_players();
    cheats::others_here = here.size() > 1;
    double now = cheats::now_seconds();
    bool together = everyone_moves(now), invasion = cheats::playing_hunter();
    for (auto& t : seen) invasion |= t.hunter;
    std::vector<bool> high;
    for (auto& t : seen) high.push_back(nothing_below(t));
    std::lock_guard<std::mutex> l(detect::players_mx);
    for (size_t i = 0; i < seen.size(); i++) {
        auto& t = seen[i];
        if (now - t.seen > detect::LONGEST_GAP || !cheats::logical_player(t.p)) continue;
        uintptr_t who = tracked(t.p);
        here.push_back(who);
        auto& s = detect::players[who];
        s.watch.see(s.tracker, {t.seen, t.feet.x, t.feet.y, t.feet.z, t.health, t.hunter, high[i]}, invasion, together);
        s.tracker.peak(detect::K_MAX_HEALTH, t.health);
        for (auto& f : s.tracker.news()) cheats::logf_hook("detect: a %s is probably cheating: %s", t.hunter ? "Night Hunter" : "survivor", detect::describe(f).c_str());
    }
    detect::keep_only(here, now);
}

const double DODGED_HOLD = 1.0, AGAIN_GAP = 0.6;
const float DODGE_WINDOW = 0.25f, DODGE_FACING = 0.65f;
inline double dodged_until = -1, tackled_again_at = -1;

inline void send_state(uintptr_t player) {
    if (send_now) send_now(player + NET_OBJECT);
}

inline void tell_dodged(uintptr_t me, double now) {
    uintptr_t own = game::rdv<uintptr_t>(me + GRAB_CONTROLLER);
    if (!own) return;
    bool told = game::rdv<uint8_t>(own + DODGED) != 0;
    *(uint8_t*)(own + DODGED) = 1;
    dodged_until = now + DODGED_HOLD;
    if (!told) send_state(me);
}

inline void forget_dodged(uintptr_t me, double now) {
    if (dodged_until < 0 || now < dodged_until) return;
    dodged_until = -1;
    if (uintptr_t own = me ? game::rdv<uintptr_t>(me + GRAB_CONTROLLER) : 0) *(uint8_t*)(own + DODGED) = 0;
}

inline uintptr_t tackled_by(uintptr_t me) {
    uintptr_t own = me ? game::rdv<uintptr_t>(me + GRAB_CONTROLLER) : 0, hunter = own ? game::rdv<uintptr_t>(own + GRAB_OWNER) : 0;
    if (!hunter || hunter == me || game::rdv<int>(own + GRAB_ID, -1) < 0 || game::rdv<int>(own + GRAB_KIND) != KIND_TACKLE ||
        game::rdv<int>(own + GRAB_STATE) != STATE_CAUGHT || game::rdv<uint8_t>(own + DODGED))
        return 0;
    return hunter;
}

inline bool game_lets_dodge(uintptr_t me, float facing) {
    uintptr_t own = game::rdv<uintptr_t>(me + GRAB_CONTROLLER);
    return game::rdv<uint8_t>(own + DODGE_READY) && game::rdv<float>(own + GRAB_TIME) < DODGE_WINDOW && facing > DODGE_FACING;
}

inline bool break_tackle(uintptr_t me, double now) {
    uintptr_t hunter = tackled_by(me), own = hunter ? game::rdv<uintptr_t>(me + GRAB_CONTROLLER) : 0;
    uintptr_t theirs = hunter ? game::rdv<uintptr_t>(hunter + GRAB_CONTROLLER) : 0;
    if (!grab_break || !theirs) return false;
    *(uint8_t*)(own + DODGED) = 1;
    dodged_until = now + DODGED_HOLD;
    grab_break(theirs);
    send_state(me);
    return true;
}

inline bool tackle_again(uintptr_t controller, uintptr_t me, double now) {
    if (!grab_start_fn || !me || controller != game::rdv<uintptr_t>(me + GRAB_CONTROLLER) || game::rdv<int>(controller + GRAB_KIND) != KIND_TACKLE) return false;
    uintptr_t target = game::rdv<uintptr_t>(controller + GRAB_TARGET);
    if (!target || target == me || !cheats::alive(target)) return false;
    if (now - tackled_again_at < AGAIN_GAP) return true;
    tackled_again_at = now;
    ((GrabStartFn)grab_start_fn)(controller, target, KIND_TACKLE);
    cheats::logf_hook("pvp: a survivor dodged your tackle, tackled again");
    return true;
}

inline void __fastcall grab_break_hook(uintptr_t controller) {
    if (cheats::is_on("unevadeable") && tackle_again(controller, cheats::local_object(), cheats::now_seconds())) return;
    grab_break(controller);
}

inline bool install_breaks() {
    if (breaks_hooked || !grab_break) return breaks_hooked;
    return breaks_hooked = game::redirect_call(dodge_break_call, (const void*)&grab_break_hook) && game::redirect_call(flag_break_call, (const void*)&grab_break_hook);
}

inline uintptr_t __fastcall grab_apply_hook(uintptr_t controller, uintptr_t message) {
    uintptr_t me = cheats::local_object();
    bool at_me = me && game::rdv<uintptr_t>(message + MSG_TARGET) == me;
    measure_attack(game::rdv<uintptr_t>(message + MSG_OWNER), game::rdv<uintptr_t>(message + MSG_TARGET), message, me);
    if (refuse_grab(controller, message, at_me, "grab")) return tell_dodged(me, cheats::now_seconds()), 0;
    if (at_me && grab_event(game::rdv<int>(message + MSG_KIND)) == EV_POUNCE && game::rdv<int>(message + MSG_ID, -1) != game::rdv<int>(controller + GRAB_ID, -1))
        pouncer = game::rdv<uintptr_t>(message + MSG_OWNER), pounced_at = cheats::now_seconds();
    return grab_apply_original(controller, message);
}

inline uintptr_t __fastcall knock_apply_hook(uintptr_t controller, uintptr_t attacker, uintptr_t message) {
    uintptr_t me = cheats::local_object();
    bool at_me = me && attacker != me && controller == game::rdv<uintptr_t>(me + GRAB_CONTROLLER);
    measure_attack(attacker, owner_of_controller(controller, me), message, me);
    return refuse_grab(controller, message, at_me, "knock-back") ? 0 : knock_apply_original(controller, attacker, message);
}

inline bool install() {
    if (!grab_apply_original && grab_apply_fn)
        grab_apply_original = (GrabApplyFn)game::detour(grab_apply_fn, GRAB_APPLY_PROLOGUE, sizeof GRAB_APPLY_PROLOGUE, (const void*)&grab_apply_hook);
    if (!knock_apply_original && knock_apply_fn)
        knock_apply_original = (KnockApplyFn)game::detour(knock_apply_fn, KNOCK_APPLY_PROLOGUE, sizeof KNOCK_APPLY_PROLOGUE, (const void*)&knock_apply_hook);
    if (!spike_start_original && spike_start_fn)
        spike_start_original = (SpikeStartFn)game::detour(spike_start_fn, SPIKE_START_PROLOGUE, sizeof SPIKE_START_PROLOGUE, (const void*)&spike_start_hook);
    if (!spike_search_original && spike_search_fn)
        spike_search_original =
            (SpikeSearchFn)game::detour(spike_search_fn, SPIKE_SEARCH_PROLOGUE, sizeof SPIKE_SEARCH_PROLOGUE, (const void*)&spike_search_hook);
    if (!slowmo_pick_original && slowmo_pick_fn)
        slowmo_pick_original = (SlowmoPickFn)game::detour(slowmo_pick_fn, SLOWMO_PICK_PROLOGUE, sizeof SLOWMO_PICK_PROLOGUE, (const void*)&slowmo_pick_hook);
    return spike_start_original && spike_search_original && slowmo_pick_original && grab_apply_original && knock_apply_original;
}

inline void aim_angles(cheats::Vec3 eye, cheats::Vec3 target, float& yaw, float& pitch) {
    float dx = target.x - eye.x, dy = target.y - eye.y, dz = target.z - eye.z;
    yaw = std::atan2(dx, dz), pitch = std::atan2(dy, std::sqrt(dx * dx + dz * dz));
}

inline double reaction(bool instant) { return cheats::reaction_time(instant); }

const double FORGET_ATTACK = 0.5;
struct Notice { double react_at = -1, last = -1; float luck = 0; };
inline std::map<std::pair<uintptr_t, int>, Notice> notices;

inline bool noticed(uintptr_t who, int attack, bool seen, double now, bool instant) {
    if (instant) return true;
    Notice& n = notices[{who, attack}];
    if (n.last < 0 || now - n.last > FORGET_ATTACK) n = {-1, now, cheats::roll()};
    n.last = now;
    if (n.react_at < 0 && cheats::evades(n.luck, seen)) n.react_at = now + reaction(false);
    return n.react_at >= 0 && now >= n.react_at;
}

inline bool lucky(uintptr_t who, int attack) {
    auto n = notices.find({who, attack});
    return n != notices.end() && cheats::evades(n->second.luck, false);
}

const float TACKLE_REACH = 9, TACKLE_SPEED = 11, TACKLE_HEIGHT = 2.5f, POUND_REACH = 9, POUND_FALL = 8, POUND_ABOVE = 1.5f;
const double AIM_SECONDS = 1.0, TRACK_GAP = 0.25, TURN_BEFORE_UV = 0.12;
const DWORD STEP_MS = 280, FLASHLIGHT_PRESS_MS = 80;
const float POUNCE_REACH = 30, POUNCE_SPEED = 14, POUNCE_RISE = 0.5f;
const BYTE FLASHLIGHT_KEY = 0x14;
inline bool uv_on = false, flashlight_held = false;

inline void track_flashlight() {
    bool held = input::held(FLASHLIGHT_KEY);
    if (held && !flashlight_held) uv_on = !uv_on;
    flashlight_held = held;
    uintptr_t me = cheats::local_player();
    if (!me || cheats::light_disabled(me)) uv_on = false;
}

inline void flash_uv() {
    if (uv_on) return;
    input::press(FLASHLIGHT_KEY, FLASHLIGHT_PRESS_MS);
    uv_on = true;
}
const float AIM_GAIN = 0.5f, AIM_COUNTS_PER_RADIAN = 440, AIM_MAX_COUNTS = 120;
struct Track { cheats::Vec3 at{NAN, NAN, NAN}, v{}; double when = -1; };
inline std::map<uintptr_t, Track> tracks;
const float HUMAN_TURN = 10, LONGEST_FRAME = 0.05f;
inline double aim_until = -1, uv_at = -1, felt_at = -1;
inline uintptr_t aim_at = 0;

inline cheats::Vec3 forward_of(const float m[16]) {
    float f = std::sqrt(m[12] * m[12] + m[13] * m[13] + m[14] * m[14]);
    return f > 1e-6f ? cheats::Vec3{m[12] / f, m[13] / f, m[14] / f} : cheats::Vec3{0, 0, 1};
}

inline void schedule_step(const float m[16], cheats::Vec3 away, cheats::Vec3 flight, double now, const char* what, float distance) {
    using namespace cheats;
    if (pending_dodge.key || now < dodge_free_at) return;
    BYTE key = dodge_key(m, away, flight);
    logf_hook("dodge: %s from %.1f m, %s", what, distance, key ? key_name(key) : "no free direction");
    if (key) pending_dodge = {key, now, STEP_MS};
}

struct Turn { float x, y; };

inline Turn turn_counts(cheats::Vec3 view, cheats::Vec3 want, float gain, float most = AIM_MAX_COUNTS) {
    float yaw, pitch, want_yaw, want_pitch, k = AIM_COUNTS_PER_RADIAN * gain;
    aim_angles({0, 0, 0}, view, yaw, pitch), aim_angles({0, 0, 0}, want, want_yaw, want_pitch);
    return {std::clamp(std::remainder(yaw - want_yaw, 2 * 3.14159265f) * k, -most, most), std::clamp((pitch - want_pitch) * k, -most, most)};
}

inline void steer(cheats::Vec3 view, cheats::Vec3 want, float gain = AIM_GAIN, float most = AIM_MAX_COUNTS) {
    static Turn left{};
    Turn t = turn_counts(view, want, gain, most);
    left.x += t.x, left.y += t.y;
    long dx = std::lround(left.x), dy = std::lround(left.y);
    left.x -= dx, left.y -= dy;
    input::look_x += dx, input::look_y += dy;
}

inline void auto_evade() {
    using namespace cheats;
    bool tackle = evade_with("evade_tackle", config::EVADE_TACKLE, config::EVADE_DODGE), pound = evade_with("evade_pound", config::EVADE_POUND, config::EVADE_DODGE);
    bool uv = evade_with("evade_pounce", config::EVADE_POUNCE, config::EVADE_AIM_UV);
    if (uv) track_flashlight();
    if (!tackle && !pound && !uv) return;
    double now = now_seconds();
    bool instant = config::cfg.pvp.instant;
    float m[16];
    Vec3 eye;
    bool view = side == SIDE_SURVIVOR && view_matrix(m, &eye) && std::isfinite(eye.x);
    uintptr_t me = local_object();
    if (uintptr_t by = tackle && side == SIDE_SURVIVOR ? tackled_by(me) : 0) {
        Vec3 at;
        bool found = view && game::g.player_control >= 0 && position_of(by + game::g.player_control, &at);
        if (found) at.y += BODY_HEIGHT * 0.6f;
        bool reacted = noticed(by, config::EVADE_TACKLE, found && in_sight(m, eye, at), now, instant);
        if ((instant || (reacted && game_lets_dodge(me, lucky(by, config::EVADE_TACKLE) ? 1 : found ? facing(m, eye, at) : 0))) && break_tackle(me, now)) logf_hook("dodge: broke the hunter's tackle off");
    }
    if (!view) return;
    run_pending_dodge(now);
    std::vector<EspTarget> players;
    {
        std::lock_guard<std::mutex> l(esp_mx);
        players = seen_players;
    }
    Vec3 feet{eye.x, eye.y - BODY_HEIGHT, eye.z};
    std::map<uintptr_t, Track> next;
    for (auto& t : players) {
        if (!t.hunter) continue;
        Track tr = tracks.count(t.p) ? tracks[t.p] : Track{};
        if (tr.when >= 0 && now - tr.when > 1e-3 && now - tr.when < TRACK_GAP) {
            float k = (float)(1 / (now - tr.when));
            tr.v = {(t.feet.x - tr.at.x) * k, (t.feet.y - tr.at.y) * k, (t.feet.z - tr.at.z) * k};
        } else if (now - tr.when >= TRACK_GAP) tr.v = {};
        tr.at = t.feet, tr.when = now;
        next[t.p] = tr;
        float dx = feet.x - t.feet.x, dz = feet.z - t.feet.z, flat = std::sqrt(dx * dx + dz * dz), dy = t.feet.y - feet.y;
        if (flat < 1e-3f) continue;
        auto react = [&](int attack) { return noticed(t.p, attack, in_sight(m, eye, {t.feet.x, t.feet.y + BODY_HEIGHT * 0.6f, t.feet.z}), now, instant); };
        float closing = (tr.v.x * dx + tr.v.z * dz) / flat;
        if (tackle && flat < TACKLE_REACH && std::fabs(dy) < TACKLE_HEIGHT && closing > TACKLE_SPEED && react(config::EVADE_TACKLE)) {
            float along = (dx * tr.v.x + dz * tr.v.z) / std::max(1e-3f, tr.v.x * tr.v.x + tr.v.z * tr.v.z);
            schedule_step(m, {dx - tr.v.x * along, 0, dz - tr.v.z * along}, tr.v, now, "tackle", flat);
        }
        if (pound && flat < POUND_REACH && dy > POUND_ABOVE && tr.v.y < -POUND_FALL && react(config::EVADE_POUND)) schedule_step(m, {dx, 0, dz}, tr.v, now, "ground pound", flat);
        if (uv && now >= aim_until && flat < POUNCE_REACH && closing > POUNCE_SPEED && tr.v.y > -POUND_FALL && dy > -POUNCE_RISE && react(config::EVADE_POUNCE)) {
            aim_at = t.p, aim_until = now + AIM_SECONDS, uv_at = now + (instant ? 0 : TURN_BEFORE_UV);
            logf_hook("dodge: hunter %.1f m away flies at you at %.1f m/s, turning to the hunter and turning UV on", flat, closing);
        }
    }
    tracks.swap(next);
    double at = pounced_at.exchange(-1);
    if (uv && at >= 0) {
        Vec3 from;
        bool seen = game::g.player_control >= 0 && position_of(pouncer + game::g.player_control, &from) && in_sight(m, eye, {from.x, from.y + BODY_HEIGHT * 0.6f, from.z});
        uintptr_t by = pouncer;
        noticed(by, config::EVADE_POUNCE, seen, now, instant);
        if (instant || notices[{by, config::EVADE_POUNCE}].react_at >= 0) felt_at = now + reaction(instant);
    }
    if (felt_at >= 0 && now >= felt_at && now >= aim_until) {
        aim_at = pouncer, aim_until = now + AIM_SECONDS, uv_at = now + (instant ? 0 : TURN_BEFORE_UV);
        logf_hook("dodge: pounce on you, turning to the hunter and turning UV on");
    }
    if (now >= felt_at) felt_at = -1;
    static double turned_at = -1;
    float frame = std::min((float)(now - std::exchange(turned_at, now)), LONGEST_FRAME);
    if (now < aim_until) {
        auto t = std::find_if(players.begin(), players.end(), [&](const EspTarget& e) { return e.p == aim_at; });
        if (t == players.end()) t = std::min_element(players.begin(), players.end(), [](const EspTarget& a, const EspTarget& b) { return a.hunter > b.hunter || (a.hunter == b.hunter && a.distance < b.distance); });
        if (t != players.end() && (t->hunter || t->p == aim_at)) steer(forward_of(m), {t->feet.x - eye.x, t->feet.y + BODY_HEIGHT * 0.6f - eye.y, t->feet.z - eye.z}, AIM_GAIN, instant ? AIM_MAX_COUNTS : HUMAN_TURN * AIM_COUNTS_PER_RADIAN * frame);
    }
    if (uv_at >= 0 && now >= uv_at) uv_at = -1, flash_uv();
}

struct Loop { double due = -1; bool was_alive = false; };

inline bool loop_fire(Loop& l, bool alive, double now, float delay) {
    if (!alive) return l = Loop{}, false;
    if (!l.was_alive) l.was_alive = true, l.due = now + delay;
    if (l.due < 0 || now < l.due) return false;
    l.due = -1;
    return true;
}

inline std::atomic<uintptr_t> picked{0};
inline std::atomic<bool> kill_requested{false};
inline std::map<uintptr_t, Loop> loops;

inline std::vector<uintptr_t> kill_targets(int mode) {
    using namespace cheats;
    std::vector<EspTarget> players;
    {
        std::lock_guard<std::mutex> l(esp_mx);
        players = seen_players;
    }
    bool hunter = side == SIDE_HUNTER;
    std::vector<EspTarget> foes;
    for (auto& t : players)
        if (t.hunter != hunter && t.health > 0) foes.push_back(t);
    std::sort(foes.begin(), foes.end(), [](const EspTarget& a, const EspTarget& b) { return a.distance < b.distance; });
    std::vector<uintptr_t> out;
    for (auto& t : foes)
        if (!hunter || mode == config::TARGET_ALL || (mode == config::TARGET_NEAREST && out.empty()) || (mode == config::TARGET_PICKED && t.p == picked)) out.push_back(t.p);
    return out;
}

inline bool impale(uintptr_t target) {
    uintptr_t me = cheats::local_player();
    uintptr_t controller = me ? game::rdv<uintptr_t>(me + GRAB_CONTROLLER) : 0;
    if (!grab_start_fn || !controller || !target || target == me || !cheats::alive(target)) return false;
    {
        std::lock_guard<std::mutex> l(kill_mx);
        kill_pending[target] = cheats::now_seconds() + KILL_PENDING_SECONDS;
    }
    ((GrabStartFn)grab_start_fn)(controller, target, cheats::side == cheats::SIDE_HUNTER ? KIND_TACKLE : KIND_DROPKICK);
    cheats::logf_hook("pvp: auto-kill started a %s on a player %.0f m away", cheats::side == cheats::SIDE_HUNTER ? "tackle" : "dropkick",
                      cheats::distance(cheats::player_position(), [&] { cheats::Vec3 p{}; cheats::position_of(target + game::g.player_control, &p); return p; }()));
    return true;
}

inline bool strike(uintptr_t target, float damage, float force, int type) {
    uintptr_t me = cheats::local_player();
    if (!hit || !me || !target || target == me || !cheats::alive(target) || !std::isfinite(damage) || !(cheats::health_of(target) > 0)) return false;
    cheats::Vec3 at{}, up{0, type == HIT_EXPLOSION ? 1.0f : 0.0f, 0};
    if (type == HIT_EXPLOSION) cheats::position_of(target + game::g.player_control, &at);
    hit(me, target, damage, force, me + HIT_SOURCE, &at, &up, -1, type, no_item, 0, 0, 0, 0);
    cheats::logf_hook("lobby: hit of type %d with %.0f damage sent to another player", type, damage);
    return true;
}

inline bool refill(uintptr_t target) { return strike(target, -cheats::max_health_of(target), 0, HIT_PLAIN); }
inline bool explode(uintptr_t target) { return strike(target, EXPLODE_DAMAGE, EXPLODE_FORCE, HIT_EXPLOSION); }

inline int kill_once() {
    int started = 0;
    for (uintptr_t t : kill_targets(cheats::side == cheats::SIDE_HUNTER ? config::cfg.pvp.kill_target : config::TARGET_NEAREST)) started += impale(t);
    return started;
}

inline void auto_kill() {
    using namespace cheats;
    if (side != SIDE_SURVIVOR && side != SIDE_HUNTER) return;
    if (kill_requested.exchange(false)) logf_hook("pvp: kill once, %d grabs started", kill_once());
    if (!is_on("auto_kill")) return loops.clear();
    double now = now_seconds();
    auto targets = kill_targets(side == SIDE_HUNTER ? config::cfg.pvp.kill_target : config::TARGET_NEAREST);
    std::map<uintptr_t, Loop> next;
    for (uintptr_t t : targets) {
        Loop l = loops.count(t) ? loops[t] : Loop{};
        if (loop_fire(l, health_of(t) > 0, now, config::cfg.pvp.kill_delay)) impale(t);
        next[t] = l;
    }
    loops.swap(next);
}

}
