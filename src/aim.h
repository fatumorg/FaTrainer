#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <mutex>
#include <vector>

#include "cheats.h"
#include "config.h"
#include "game.h"
#include "input.h"
#include "pvp.h"

namespace aim {

using cheats::Vec3;

struct Bone { int part; uint8_t bone; float height; };
struct Target { Vec3 at, v; int kind; uintptr_t p; float health = NAN; const Bone* bone = nullptr; Vec3 beside{}; };
struct Seen { Vec3 at, v{}; double when; };
struct Flight { float speed = 0; Vec3 pull{}; };

const char BULLET_STEP_CODE[] = "40 53 48 83 EC 50 0F 29 74 24 40 0F 28 F1 48 8B D9 45 84 C0 75 16 48 8B 09 FF 15";
const uint8_t BULLET_STEP_PROLOGUE[] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x50, 0x0F, 0x29, 0x74, 0x24, 0x40, 0x0F, 0x28, 0xF1};
const char THROW_SPEED_CODE[] = "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 30 F3 0F 10 81 00 01 00 00 48 8B D9 F3 0F 58 02";
const uint8_t THROW_SPEED_PROLOGUE[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x30};
const size_t BULLET_SHOOTER = 0x8, BULLET_AT = 0x60, BULLET_SPEED = 0x6c, BULLET_PULL = 0x84, BULLET_PULL_DIR = 0x88, BULLET_DONE = 0xa8;
const size_t THROWN_SPEED = 0x100, THROWN_BY = 0x378;
const float TOP_RUN = 45, LEAST_SPEED = 1, SMOOTH = 0.5f, BULLET_SPEED_GUESS = 400, SPIT_SPEED_GUESS = 15, THROW_SPEED_GUESS = 20, LONGEST_FLIGHT = 6;
const double LONGEST_GAP = 0.25, SHORTEST_GAP = 0.02;
const float BULLET_CONE_SLACK = 10, BODY_RADIUS = 0.2f, SMOOTH_SECONDS = 0.02f;
const int MOST_RAYS = 24, SLOT_IS_ENEMY = 0x150 / 8;
const size_t AI_LOGIC = 0xd50, AI_HEALTH = 0xce8;
const DWORD SHOOT_MS = 50, SPIT_MS = 120;
const double SPIT_SELECT_SECONDS = 0.3;
const BYTE SPIT_DIK[config::SPIT_KEYS] = {DIK_1, DIK_2, DIK_3, DIK_4};

using BulletStepFn = void (*)(uintptr_t, float, bool);
const int SLOT_LAUNCH = 0x628 / 8;
const float STAR_SPEED = 20, MELEE_THROW_SPEED = 13;
using LaunchFn = void (*)(uintptr_t, uintptr_t, const Vec3*, bool, uintptr_t);
using ThrowSpeedFn = void (*)(uintptr_t, const Vec3*);
inline BulletStepFn bullet_step_original = nullptr;
inline ThrowSpeedFn throw_speed_original = nullptr;
inline LaunchFn launch_original = nullptr;
#if FATRAINER_DEV
inline uintptr_t flying = 0;
inline double flying_since = 0, flying_logged = 0;
#endif
inline std::mutex mx;
inline std::vector<Target> targets[config::AIM_WEAPONS];
inline std::map<uintptr_t, Flight> flights;
inline float reach_speed = 0;
inline double spit_at = -1;
#if FATRAINER_DEV
inline Target dummy{};
#endif
inline std::map<uintptr_t, Seen> seen;

inline float length(Vec3 v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }

inline bool lands_beside(const Target& t) { return t.beside.x != 0 || t.beside.z != 0; }

inline float angle_between(Vec3 a, Vec3 b) {
    float n = length(a) * length(b);
    return n > 1e-6f ? std::acos(std::clamp((a.x * b.x + a.y * b.y + a.z * b.z) / n, -1.0f, 1.0f)) * 57.29578f : 180.0f;
}

inline Vec3 velocity_toward(Vec3 from, float speed, Vec3 pull, const Target& t) {
    Vec3 to{};
    float when = 0;
    for (int i = 0; i < 6; i++) {
        float drop = 0.5f * when * when;
        to = {t.at.x + t.v.x * when - pull.x * drop - from.x, t.at.y + t.v.y * when - pull.y * drop - from.y, t.at.z + t.v.z * when - pull.z * drop - from.z};
        when = std::min(length(to) / speed, LONGEST_FLIGHT);
    }
    float k = speed / std::max(length(to), 1e-3f);
    return {to.x * k, to.y * k, to.z * k};
}

inline bool redirect(Vec3 from, Vec3& v, Vec3 pull, const std::vector<Target>& list, float cone) {
    float speed = length(v), best = cone;
    if (!(speed > LEAST_SPEED) || !std::isfinite(from.x + from.y + from.z)) return false;
    const Target* pick = nullptr;
    for (auto& t : list) {
        float off = angle_between(v, {t.at.x - from.x, t.at.y - from.y, t.at.z - from.z});
        if (off > best) continue;
        pick = &t, best = off;
    }
    if (pick) v = velocity_toward(from, speed, pull, *pick);
    return pick != nullptr;
}

inline int kind_of_logic(const std::string& name) {
    auto is = [&](const char* part) { return name.find(part) != std::string::npos; };
    if (is("HumanLogicModule")) return config::AIM_PEOPLE;
    if (is("Volatile")) return config::AIM_VOLATILES;
    if (is("InfectedLogicModule")) return config::AIM_VIRALS;
    if (is("ZombieLogicModule")) return config::AIM_ZOMBIES;
    return config::AIM_SPECIALS;
}

inline int ai_kind(uintptr_t ai) {
    static std::map<uintptr_t, int> known;
    uintptr_t logic = game::rdv<uintptr_t>(ai + AI_LOGIC), vt = logic ? game::rdv<uintptr_t>(logic) : 0;
    if (!cheats::in_game_module(vt)) return -1;
    auto it = known.find(vt);
    if (it == known.end()) it = known.emplace(vt, kind_of_logic(game::class_name(logic))).first;
    return it->second;
}

inline bool hostile(uintptr_t ai, uintptr_t me) {
    uintptr_t fn = cheats::slot(ai, SLOT_IS_ENEMY);
    return cheats::in_game_module(fn) && ((bool(__fastcall*)(uintptr_t, uintptr_t))fn)(ai, me);
}

const Bone BONES[] = {{config::AIM_HEAD, 0x8, 0.92f},     {config::AIM_CHEST, 0x4, 0.72f},    {config::AIM_STOMACH, 0x2, 0.58f}, {config::AIM_ARMS, 0xb, 0.72f},
                      {config::AIM_ARMS, 0x10, 0.62f}, {config::AIM_LEGS, 0x12, 0.45f}, {config::AIM_LEGS, 0x15, 0.25f}};

inline Vec3 part_at(uintptr_t model, const Bone& b, Vec3 feet) {
    Vec3 at{NAN, NAN, NAN};
    if (cheats::bone_position && model) cheats::bone_position(model, &at, b.bone);
    const float REACH = 3;
    if (std::isfinite(at.x + at.y + at.z) && cheats::distance(at, feet) < REACH && cheats::distance(at, feet) > 0.05f) return at;
    return {feet.x, feet.y + cheats::BODY_HEIGHT * b.height, feet.z};
}

using cheats::clear_line;

inline Vec3 speed_of(uintptr_t p, Vec3 at, double when) {
    Seen s{at, {}, when};
    auto last = seen.find(p);
    if (last != seen.end() && when - last->second.when < LONGEST_GAP) {
        const Seen& was = last->second;
        double gap = when - was.when;
        s = was;
        if (gap >= SHORTEST_GAP) {
            float k = (float)(1 / gap);
            Vec3 raw{(at.x - was.at.x) * k, (at.y - was.at.y) * k, (at.z - was.at.z) * k};
            s = {at, {}, when};
            if (length(raw) < TOP_RUN) s.v = {was.v.x + (raw.x - was.v.x) * SMOOTH, was.v.y + (raw.y - was.v.y) * SMOOTH, was.v.z + (raw.z - was.v.z) * SMOOTH};
        }
    }
    seen[p] = s;
    return s.v;
}

inline bool reachable(Vec3 from, Vec3 to, float speed, float gravity) {
    float x2 = (to.x - from.x) * (to.x - from.x) + (to.z - from.z) * (to.z - from.z), y = to.y - from.y, v2 = speed * speed;
    return v2 * v2 >= gravity * (gravity * x2 + 2 * y * v2);
}

struct Candidate { Target t; float score; };

inline void offer(std::vector<Candidate>& out, const config::Aim& a, Vec3 eye, Vec3 view, Target t, Vec3 feet, uintptr_t model, uintptr_t keep) {
    if (!(a.enemies >> t.kind & 1) || cheats::distance(eye, feet) > a.range + cheats::BODY_HEIGHT) return;
    for (auto& b : BONES) {
        if (!(a.parts >> b.part & 1)) continue;
        t.at = part_at(model, b, feet), t.bone = &b;
        float off = angle_between(view, {t.at.x - eye.x, t.at.y - eye.y, t.at.z - eye.z}), far_off = cheats::distance(eye, t.at);
        if (off > a.fov || far_off > a.range || (reach_speed > 0 && !reachable(eye, t.at, reach_speed, cheats::GRAVITY))) continue;
        float score = a.first == config::AIM_NEAREST ? far_off * 1000 + off : a.first == config::AIM_WEAKEST && !std::isnan(t.health) ? t.health * 1000 + off : off;
        out.push_back({t, a.keep && t.p == keep ? off - 1e9f : score});
    }
}

inline const Target* first_clear(std::vector<Candidate>& list, Vec3 eye, bool check) {
    std::sort(list.begin(), list.end(), [](auto& a, auto& b) { return a.score < b.score; });
    for (size_t i = 0; i < list.size() && (!check || i < MOST_RAYS); i++)
        if (!check || clear_line(eye, list[i].t.at)) return &list[i].t;
    return nullptr;
}

inline float ai_health(uintptr_t ai) {
    uintptr_t module = game::rdv<uintptr_t>(ai + AI_HEALTH);
    return module && cheats::is_health_module(module) ? game::rdv<float>(module + cheats::MODULE_HEALTH, NAN) : NAN;
}

const float GROUND_LIFT = 0.15f, SHORT_OF_TARGET = 0.4f, BESIDE_MIN = 1.0f, BESIDE_MAX = 1.6f;

inline bool follow(Target& t, double now) {
    Vec3 feet;
    if (!t.bone) return false;
#if FATRAINER_DEV
    if (dummy.p && t.p == dummy.p) return t.at = dummy.at, t.v = dummy.v, true;
#endif
    if (t.kind == config::AIM_HUNTER || t.kind == config::AIM_SURVIVORS) {
        std::lock_guard<std::mutex> l(cheats::esp_mx);
        auto it = std::find_if(cheats::seen_players.begin(), cheats::seen_players.end(), [&](auto& p) { return p.p == t.p; });
        if (it == cheats::seen_players.end() || it->health <= 0 || !cheats::alive(t.p)) return false;
        feet = it->feet, now = it->seen, t.health = it->health;
    } else if (game::g.human_control < 0 || game::rdv<uintptr_t>(t.p) != game::g.vt_human || (t.health = ai_health(t.p)) <= 0 || !cheats::position_of(t.p + game::g.human_control, &feet)) return false;
    t.at = lands_beside(t) ? Vec3{feet.x + t.beside.x, feet.y + GROUND_LIFT, feet.z + t.beside.z} : part_at(t.p, *t.bone, feet);
    t.v = speed_of(t.p, feet, now);
    return true;
}

inline Vec3 beside(Vec3 from, const Target& t, float out, bool right) {
    Vec3 d{t.at.x - from.x, 0, t.at.z - from.z};
    if (!cheats::flat_unit(d)) return {};
    Vec3 side{d.z, 0, -d.x};
    float going = t.v.x * side.x + t.v.z * side.z;
    float k = std::fabs(going) > LEAST_SPEED ? (going > 0 ? out : -out) : right ? out : -out;
    return {side.x * k - d.x * SHORT_OF_TARGET, 0, side.z * k - d.z * SHORT_OF_TARGET};
}

inline void offer_ai(std::vector<Candidate>& out, const config::Aim& a, Vec3 eye, Vec3 view, double now, uintptr_t keep) {
    static cheats::EngineVector found{};
    uintptr_t level = cheats::current_level();
    found.size = 0;
    if (!level || !cheats::find_in_radius || !cheats::find_in_radius(level, &found, &eye, a.range, 0, false, nullptr)) return;
    for (uint32_t i = 0; i < found.size && found.data; i++) {
        uintptr_t ai = found.data[i] - game::g.human_control;
        if (game::g.human_control < 0 || game::rdv<uintptr_t>(ai) != game::g.vt_human) continue;
        int kind = ai_kind(ai);
        if (kind < 0 || !(a.enemies >> kind & 1)) continue;
        float health = ai_health(ai);
        Vec3 feet;
        if (health <= 0 || !cheats::position_of(found.data[i], &feet) || (kind == config::AIM_PEOPLE && !hostile(ai, cheats::player))) continue;
        offer(out, a, eye, view, {{}, speed_of(ai, feet, now), kind, ai, health}, feet, ai, keep);
    }
}

inline const char* AIM_CHEATS[config::AIM_WEAPONS] = {"silent_aim", "spit_aim", "throw_aim"};

inline bool wanted() { return std::any_of(std::begin(AIM_CHEATS), std::end(AIM_CHEATS), [](auto* key) { return cheats::is_on(key); }); }

inline bool in_use(int weapon) {
    return cheats::alive(cheats::player) && cheats::is_on(AIM_CHEATS[weapon]) && cheats::playing_hunter() == (weapon == config::AIM_SPIT);
}

inline bool key_active(const config::Aim& a, bool down, int weapon = 0) {
    static bool pressed[config::AIM_WEAPONS] = {}, on[config::AIM_WEAPONS] = {};
    bool &was = pressed[weapon], &latched = on[weapon];
    if (!a.toggle || !a.key) return was = down, latched = false, !a.key || down;
    if (down && !was) latched = !latched;
    was = down;
    return latched;
}

inline uintptr_t held_firearm() {
    for (int h = 0; h < cheats::HANDS; h++)
        if (uintptr_t desc = cheats::hand_desc(cheats::player, h); game::firearm_desc(desc)) return desc;
    return 0;
}

const size_t EQUIPMENT = 0x2b28, EQUIPMENT_COUNT = 0x2b30, EQUIPMENT_SIZE = 0x18, EQUIPMENT_SELECTED = 0x2b54;

inline bool throwable(const ItemInfo* info) { return info && !strncmp(info->id, "Throwable_", 10) && !strstr(info->id, "Flare"); }
inline bool flies_straight(const ItemInfo* info) { return throwable(info) && (strstr(info->id, "huriken") || strstr(info->id, "Throwing")); }

inline const ItemInfo* equipped(uintptr_t p) {
    int at = game::rdv<int>(p + EQUIPMENT_SELECTED, -1);
    uintptr_t slots = game::rdv<uintptr_t>(p + EQUIPMENT), item = slots && at >= 0 && at < game::rdv<int>(p + EQUIPMENT_COUNT) ? game::rdv<uintptr_t>(slots + at * EQUIPMENT_SIZE) : 0;
    uintptr_t desc = item ? game::rdv<uintptr_t>(item + cheats::ITEM_DESC) : 0;
    return desc ? game::str_at(game::rdv<uintptr_t>(desc + game::g.desc_name)) : nullptr;
}

inline Flight flight_of(uintptr_t held) {
    std::lock_guard<std::mutex> l(mx);
    auto known = flights.find(held);
    if (known != flights.end()) return known->second;
    if (held == config::AIM_THROW && !held_firearm() && (GetAsyncKeyState(VK_RBUTTON) & 0x8000)) return {MELEE_THROW_SPEED, {}};
    if (held == config::AIM_THROW && flies_straight(equipped(cheats::player))) return {STAR_SPEED, {}};
    if (held < config::AIM_WEAPONS && held != config::AIM_FIREARM) return {held == config::AIM_SPIT ? SPIT_SPEED_GUESS : THROW_SPEED_GUESS, {0, -cheats::GRAVITY, 0}};
    return {};
}

inline float turn_gain(float smooth, float dt) { return smooth <= 0 ? pvp::AIM_GAIN : std::min(pvp::AIM_GAIN, dt / (smooth * SMOOTH_SECONDS)); }

inline int circle_weapon() {
    if (cheats::playing_hunter()) return in_use(config::AIM_SPIT) ? config::AIM_SPIT : -1;
    if (in_use(config::AIM_FIREARM) && (held_firearm() || !in_use(config::AIM_THROW))) return config::AIM_FIREARM;
    return in_use(config::AIM_THROW) ? config::AIM_THROW : -1;
}

inline int control_of(uintptr_t thrown) {
    static std::map<uintptr_t, int> known;
    uintptr_t vt = game::rdv<uintptr_t>(thrown);
    if (!cheats::in_game_module(vt)) return -1;
    auto it = known.find(vt);
    if (it == known.end()) it = known.emplace(vt, game::base_offset(game::g.base, vt, "IControlObject")).first;
    return it->second;
}

inline uintptr_t (*physics_of)(uintptr_t control) = nullptr;
inline void (*set_velocity)(uintptr_t body, const Vec3* v) = nullptr;
inline const Vec3* (*velocity_of)(uintptr_t body) = nullptr;
const int SLOT_PHYSICS = 0xa0 / 8, SLOT_BODY = 0x110 / 8;

inline uintptr_t body_of(uintptr_t thrown) {
    int control = control_of(thrown);
    uintptr_t bind = control >= 0 && physics_of && set_velocity && velocity_of ? physics_of(thrown + control) : 0, get = bind ? cheats::slot(bind, SLOT_PHYSICS) : 0;
    uintptr_t physics = get ? ((uintptr_t(*)(uintptr_t))get)(bind) : 0, part = physics ? cheats::slot(physics, SLOT_BODY) : 0;
    return part ? ((uintptr_t(*)(uintptr_t, int))part)(physics, 0) : 0;
}

struct Chase { uintptr_t thrown, vtable; Target target; float speed; double since; Vec3 set{}; float closest = INFINITY; };
inline std::vector<Chase> chases;
const double HOLD_AIM = 1, LONGEST_CHASE = 6, CHASE_FROM = 0.05;
const float FASTER = 10, CHASE_REACH = 0.4f, KNOCKED = 45;

inline Vec3 toward(Vec3 from, Vec3 to, float speed) {
    Vec3 d{to.x - from.x, to.y - from.y, to.z - from.z};
    float k = speed / std::max(length(d), 1e-3f);
    return {d.x * k, d.y * k, d.z * k};
}

inline void chase(uintptr_t thrown, int weapon, float speed, const Target& t) {
    if (!config::cfg.aim[weapon].homing || !t.bone) return;
    std::lock_guard<std::mutex> l(mx);
    chases.push_back({thrown, game::rdv<uintptr_t>(thrown), t, speed, cheats::now_seconds()});
}

inline bool clear_way(Vec3 from, Vec3& to) {
    const float HEIGHTS[] = {0, 0.6f, -0.6f, 2.5f};
    for (float h : HEIGHTS)
        if (Vec3 at{to.x, to.y + h, to.z}; clear_line(from, at)) return to = at, true;
    return false;
}

inline bool steer(Chase& c, double now) {
    if (now - c.since > LONGEST_CHASE || game::rdv<uintptr_t>(c.thrown) != c.vtable || !follow(c.target, now)) return false;
    if (now - c.since < CHASE_FROM) return true;
    Vec3 at;
    uintptr_t body = body_of(c.thrown);
    if (!cheats::position_of(c.thrown + control_of(c.thrown), &at)) return false;
    c.closest = std::min(c.closest, cheats::distance(at, c.target.at));
    if (!body) return length(c.set) == 0;
    Vec3 v = *velocity_of(body);
    if (length(c.set) > 0 && (angle_between(v, c.set) > KNOCKED || length(v) < length(c.set) / 2)) return false;
    Vec3 to = c.target.at;
    if (cheats::distance(at, to) < CHASE_REACH || !clear_way(at, to)) return true;
    float speed = std::max(c.speed, length(c.target.v) + FASTER), when = cheats::distance(at, to) / speed;
    c.set = toward(at, {to.x + c.target.v.x * when, to.y + c.target.v.y * when, to.z + c.target.v.z * when}, speed);
    set_velocity(body, &c.set);
    return true;
}

inline void steer_flights(double now) {
    chases.erase(std::remove_if(chases.begin(), chases.end(), [&](Chase& c) {
                     if (steer(c, now)) return false;
                     cheats::logf_hook("aim: steered throw came within %.1f m of the target after %.1f s", c.closest, now - c.since);
                     return true;
                 }), chases.end());
}

struct Tracking { uintptr_t keep = 0; double shot = 0, seen = -1; Target last{}; };

inline void track_weapon(int weapon, bool playing, double now, float dt) {
    static Tracking states[config::AIM_WEAPONS];
    auto& state = states[weapon];
    const auto& a = config::cfg.aim[weapon];
    std::vector<Target> chosen;
    float m[16];
    Vec3 eye;
    uintptr_t held = weapon == config::AIM_FIREARM ? held_firearm() : weapon;
    bool active = in_use(weapon) && key_active(a, a.key && playing && (GetAsyncKeyState(a.key) & 0x8000), weapon) && playing && (held || weapon != config::AIM_FIREARM);
    if (active && cheats::view_matrix(m, &eye)) {
        Vec3 view = pvp::forward_of(m);
        std::vector<Candidate> list;
        std::vector<cheats::EspTarget> players;
        {
            std::lock_guard<std::mutex> l(cheats::esp_mx);
            players = cheats::seen_players;
        }
        Flight f = flight_of(held);
        reach_speed = weapon == config::AIM_FIREARM || (a.silent && a.homing) ? 0 : f.speed;
        for (auto& p : players)
            if (!(p.health <= 0) && cheats::alive(p.p))
                offer(list, a, eye, view, {{}, speed_of(p.p, p.feet, p.seen), p.hunter ? config::AIM_HUNTER : config::AIM_SURVIVORS, p.p, p.health}, p.feet, p.p, state.keep);
        const int PLAYERS = 1 << config::AIM_HUNTER | 1 << config::AIM_SURVIVORS;
        if (weapon != config::AIM_SPIT && (a.enemies & ~PLAYERS)) offer_ai(list, a, eye, view, now, state.keep);
#if FATRAINER_DEV
        if (dummy.p) offer(list, a, eye, view, dummy, {dummy.at.x, dummy.at.y - cheats::BODY_HEIGHT * 0.72f, dummy.at.z}, 0, state.keep);
#endif
        if (auto* t = first_clear(list, eye, a.visible)) {
            chosen.push_back(*t);
            state.last = *t, state.seen = now;
            if (!a.lead) chosen[0].v = {};
            Vec3 want = velocity_toward(eye, f.speed > LEAST_SPEED ? f.speed : BULLET_SPEED_GUESS, f.pull, chosen[0]);
            if (!a.silent && !(weapon == config::AIM_THROW && in_use(config::AIM_FIREARM) && held_firearm())) pvp::steer(view, want, turn_gain(a.smooth, dt));
            bool on_target = a.silent || angle_between(view, want) < std::atan(BODY_RADIUS / std::max(cheats::distance(eye, t->at), 0.5f)) * 57.29578f;
            if (a.auto_shoot && on_target && (weapon != config::AIM_THROW || throwable(equipped(cheats::player))) && now - state.shot >= std::max(a.delay, SHOOT_MS * 2 / 1000.0f)) {
                state.shot = now;
                if (weapon == config::AIM_SPIT) input::press(SPIT_DIK[a.spit], SPIT_MS), spit_at = now + SPIT_SELECT_SECONDS;
                else if (weapon == config::AIM_THROW) input::press_vk(config::cfg.throw_key, SPIT_MS);
                else input::click(0, SHOOT_MS);
            }
        }
    }
#if FATRAINER_DEV
    if (chosen.empty() ? state.keep != 0 : state.keep != chosen[0].p)
        cheats::logf_hook("aim: weapon %d target %llx kind %d health %.0f at %.1f %.1f %.1f", weapon, chosen.empty() ? 0ull : (unsigned long long)chosen[0].p, chosen.empty() ? -1 : chosen[0].kind,
                          chosen.empty() ? 0 : chosen[0].health, chosen.empty() ? 0 : chosen[0].at.x, chosen.empty() ? 0 : chosen[0].at.y, chosen.empty() ? 0 : chosen[0].at.z);
#endif
    state.keep = chosen.empty() ? 0 : chosen[0].p;
    if (chosen.empty() && weapon != config::AIM_FIREARM && in_use(weapon) && state.seen >= 0 && now - state.seen < HOLD_AIM && follow(state.last, now)) {
        chosen.push_back(state.last);
        if (!a.lead) chosen[0].v = {};
    }
    std::lock_guard<std::mutex> l(mx);
    targets[weapon].swap(chosen);
}

inline void track(bool playing) {
#if FATRAINER_DEV
    double tick = (double)GetTickCount64();
    Vec3 there;
    if (flying && tick - flying_since > 2500) flying = 0;
    if (flying && tick - flying_logged >= 90 && game::class_name(flying).find("DroppedItem") != std::string::npos && cheats::position_of(flying + 24, &there))
        flying_logged = tick, cheats::logf_hook("aim: item %llx after %.0f ms at %.1f %.1f %.1f", (unsigned long long)flying, tick - flying_since, there.x, there.y, there.z);
#endif
    static double last = 0;
    double now = cheats::now_seconds();
    float dt = std::clamp((float)(now - last), 0.0f, 0.1f);
    last = now;
    if (spit_at >= 0 && now >= spit_at) {
        spit_at = -1;
        if (in_use(config::AIM_SPIT) && playing) input::press_vk(config::cfg.throw_key, SPIT_MS);
    }
#if FATRAINER_DEV
    if (dummy.p) dummy.at = {dummy.at.x + dummy.v.x * dt, dummy.at.y + dummy.v.y * dt, dummy.at.z + dummy.v.z * dt};
#endif
    for (int w = 0; w < config::AIM_WEAPONS; w++) track_weapon(w, playing, now, dt);
    steer_flights(now);
    for (auto it = seen.begin(); it != seen.end();) it = now - it->second.when > LONGEST_GAP ? seen.erase(it) : std::next(it);
}

inline float bullet_cone(const config::Aim& a) { return std::min(a.fov + BULLET_CONE_SLACK, config::AIM_FOV_MAX); }

inline float fov_radius(const float m[16], float degrees, float height) {
    float up = std::sqrt(m[4] * m[4] + m[5] * m[5] + m[6] * m[6]), ahead = std::sqrt(m[12] * m[12] + m[13] * m[13] + m[14] * m[14]);
    return degrees < 85 && ahead > 1e-6f ? std::tan(degrees / 57.29578f) * up / ahead * height / 2 : 0;
}

inline uintptr_t whole_object(uintptr_t part) {
    uintptr_t vt = part ? game::rdv<uintptr_t>(part) : 0, col = vt ? game::rdv<uintptr_t>(vt - 8) : 0;
    return col ? part - game::rdv<uint32_t>(col + 4) : 0;
}

inline bool aim_bullet(uintptr_t bullet) {
    uintptr_t me = cheats::local_player();
    if (!me || game::rdv<uint8_t>(bullet + BULLET_DONE, 1) || whole_object(game::rdv<uintptr_t>(bullet + BULLET_SHOOTER)) != me) return false;
    Vec3 at = game::rdv<Vec3>(bullet + BULLET_AT), v = game::rdv<Vec3>(bullet + BULLET_SPEED), dir = game::rdv<Vec3>(bullet + BULLET_PULL_DIR);
    float pull = game::rdv<float>(bullet + BULLET_PULL);
    Vec3 down{dir.x * pull, dir.y * pull, dir.z * pull};
    const auto& a = config::cfg.aim[config::AIM_FIREARM];
    std::lock_guard<std::mutex> l(mx);
#if FATRAINER_DEV
    static uintptr_t logged = 0;
    if (logged != bullet) cheats::logf_hook("aim: bullet %llx of mine %.0f m/s, held %llx", (unsigned long long)(logged = bullet), length(v), (unsigned long long)held_firearm());
#endif
    if (uintptr_t held = held_firearm()) flights[held] = {length(v), down};
    return a.silent && redirect(at, v, down, targets[config::AIM_FIREARM], bullet_cone(a)) && game::wr<Vec3>(bullet + BULLET_SPEED, v);
}

inline bool aim_throw(uintptr_t thrown, Vec3& v, Target& used) {
    uintptr_t me = cheats::local_player();
    int weapon = cheats::playing_hunter() ? config::AIM_SPIT : config::AIM_THROW;
    if (!me || !cheats::is_on(AIM_CHEATS[weapon]) || game::rdv<uintptr_t>(thrown + THROWN_BY) != me || length(game::rdv<Vec3>(thrown + THROWN_SPEED)) > LEAST_SPEED || length(v) <= LEAST_SPEED) return false;
    int control = control_of(thrown);
    Vec3 at, down{0, -cheats::GRAVITY, 0};
    if (control < 0 || !cheats::position_of(thrown + control, &at)) return false;
    const auto& a = config::cfg.aim[weapon];
    std::lock_guard<std::mutex> l(mx);
    flights[weapon] = {length(v), down};
    if (!a.silent || targets[weapon].empty()) return false;
    used = targets[weapon][0];
    if (weapon == config::AIM_SPIT && used.bone && cheats::roll() < a.beside) {
        used.beside = beside(at, used, BESIDE_MIN + cheats::roll() * (BESIDE_MAX - BESIDE_MIN), cheats::roll() < 0.5f);
        used.at = {used.at.x + used.beside.x, used.at.y - cheats::BODY_HEIGHT * used.bone->height + GROUND_LIFT, used.at.z + used.beside.z};
    }
    v = velocity_toward(at, length(v), down, used);
    return true;
}

inline void bullet_step_hook(uintptr_t bullet, float dt, bool force) {
#if FATRAINER_DEV
    Vec3 before = game::rdv<Vec3>(bullet + BULLET_SPEED);
#endif
    if (cheats::is_on("silent_aim")) aim_bullet(bullet);
#if FATRAINER_DEV
    if (float turned = angle_between(before, game::rdv<Vec3>(bullet + BULLET_SPEED)); turned > 0.5f)
        cheats::logf_hook("aim: bullet %.0f m/s turned %.1f degrees", length(before), turned);
#endif
    bullet_step_original(bullet, dt, force);
}

inline void throw_speed_hook(uintptr_t thrown, const Vec3* v) {
    Vec3 turned = v ? *v : Vec3{};
#if FATRAINER_DEV
    if (v) cheats::logf_hook("aim: %s speed %.1f onto %.1f, mine %d, hunter %d", game::class_name(thrown).c_str(), length(*v), length(game::rdv<Vec3>(thrown + THROWN_SPEED)),
        game::rdv<uintptr_t>(thrown + THROWN_BY) == cheats::local_player(), cheats::playing_hunter());
#endif
    Target used{};
    if (v && aim_throw(thrown, turned, used)) {
        cheats::logf_hook("aim: throw turned %.0f degrees%s", angle_between(*v, turned), lands_beside(used) ? ", next to the target" : "");
        v = &turned;
        chase(thrown, cheats::playing_hunter() ? config::AIM_SPIT : config::AIM_THROW, length(turned), used);
    }
    throw_speed_original(thrown, v);
}

inline bool aim_item(uintptr_t item, uintptr_t thrower, float speed, Vec3& at, Target& used) {
    if (!thrower || thrower != cheats::local_player() || !cheats::is_on(AIM_CHEATS[config::AIM_THROW]) || !config::cfg.aim[config::AIM_THROW].silent) return false;
    int control = control_of(item);
    Vec3 from;
    float m[16];
    if (control < 0 || (!cheats::position_of(item + control, &from) && !cheats::view_matrix(m, &from)) || !std::isfinite(from.x)) return false;
    std::lock_guard<std::mutex> l(mx);
    if (targets[config::AIM_THROW].empty()) return false;
    const Target& t = used = targets[config::AIM_THROW][0];
    float when = cheats::distance(from, t.at) / speed;
    at = {t.at.x + t.v.x * when, t.at.y, t.at.z + t.v.z * when};
    return true;
}

inline void (*on_launch)(uintptr_t item) = nullptr;
const size_t LAUNCHED_DESC = 0x470;

inline const char* launched_id(uintptr_t item) {
    uintptr_t desc = game::rdv<uintptr_t>(item + LAUNCHED_DESC);
    const ItemInfo* info = desc ? game::str_at(game::rdv<uintptr_t>(desc + game::g.desc_name)) : nullptr;
    return info ? info->id : "";
}

inline bool grappling_hook(const char* id) { return !strncmp(id, "Special_Hook", 12); }

inline void launch_hook(uintptr_t item, uintptr_t thrower, const Vec3* at, bool marked, uintptr_t target) {
    Vec3 turned;
    Target used{};
    const char* id = launched_id(item);
    if (thrower && thrower == cheats::local_player()) cheats::logf_hook("aim: you threw %s", *id ? id : "an unknown item");
    if (grappling_hook(id)) return launch_original(item, thrower, at, marked, target);
    if (on_launch && thrower && thrower == cheats::local_player()) on_launch(item);
#if FATRAINER_DEV
    flying = item, flying_since = flying_logged = (double)GetTickCount64();
    Vec3 where;
    bool placed = cheats::position_of(item + control_of(item), &where);
    cheats::logf_hook("aim: item placed %d at %.1f %.1f %.1f, silent %d", placed, where.x, where.y, where.z, config::cfg.aim[config::AIM_THROW].silent);
    cheats::logf_hook("aim: launch %llx by %llx, me %llx, on %d, control %d, marked %d, targets %zu, at %.1f %.1f %.1f", (unsigned long long)item, (unsigned long long)thrower, (unsigned long long)cheats::local_player(),
                      cheats::is_on("throw_aim"), control_of(item), marked, targets[config::AIM_THROW].size(), at ? at->x : NAN, at ? at->y : NAN, at ? at->z : NAN);
#endif
    if (aim_item(item, thrower, marked ? STAR_SPEED : MELEE_THROW_SPEED, turned, used)) {
        cheats::logf_hook("aim: thrown item flies to %.1f %.1f %.1f", turned.x, turned.y, turned.z);
        chase(item, config::AIM_THROW, marked ? STAR_SPEED : MELEE_THROW_SPEED, used);
        return launch_original(item, thrower, &turned, marked, 0);
    }
    launch_original(item, thrower, at, marked, target);
}

inline bool install(uintptr_t base) {
    if (uintptr_t vt = game::find_vtable(base, "DroppedItem"); vt && !launch_original) launch_original = (LaunchFn)game::swap_pointer(vt + SLOT_LAUNCH * 8, (void*)&launch_hook);
    auto step = game::find_code(base, BULLET_STEP_CODE), speed = game::find_code(base, THROW_SPEED_CODE);
    if (!bullet_step_original && !step.empty())
        bullet_step_original = (BulletStepFn)game::detour(step[0], BULLET_STEP_PROLOGUE, sizeof BULLET_STEP_PROLOGUE, (const void*)&bullet_step_hook);
    if (!throw_speed_original && !speed.empty())
        throw_speed_original = (ThrowSpeedFn)game::detour(speed[0], THROW_SPEED_PROLOGUE, sizeof THROW_SPEED_PROLOGUE, (const void*)&throw_speed_hook);
    if (HMODULE engine = GetModuleHandleA("engine_x64_rwdi.dll")) {
        physics_of = (decltype(physics_of))GetProcAddress(engine, "?PhysicsBind@IControlObject@@QEAAPEAVIPhysicsBind@@XZ");
        set_velocity = (decltype(set_velocity))GetProcAddress(engine, "?SetLinearVel@IPhBody@@QEAAXAEBVvec3@@@Z");
        velocity_of = (decltype(velocity_of))GetProcAddress(engine, "?GetLinearVel@IPhBody@@QEBAAEBVvec3@@XZ");
    }
    return bullet_step_original && throw_speed_original && launch_original;
}

}
