#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <mutex>
#include <vector>

#include "cheats.h"
#include "config.h"
#include "game.h"

namespace aim {

using cheats::Vec3;

struct Target { Vec3 at, v; bool hunter; uintptr_t p; };
struct Seen { Vec3 at, v{}; double when; };

const char BULLET_STEP_CODE[] = "40 53 48 83 EC 50 0F 29 74 24 40 0F 28 F1 48 8B D9 45 84 C0 75 16 48 8B 09 FF 15";
const uint8_t BULLET_STEP_PROLOGUE[] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x50, 0x0F, 0x29, 0x74, 0x24, 0x40, 0x0F, 0x28, 0xF1};
const char THROW_SPEED_CODE[] = "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 30 F3 0F 10 81 00 01 00 00 48 8B D9 F3 0F 58 02";
const uint8_t THROW_SPEED_PROLOGUE[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x30};
const size_t BULLET_SHOOTER = 0x8, BULLET_AT = 0x60, BULLET_SPEED = 0x6c, BULLET_PULL = 0x84, BULLET_PULL_DIR = 0x88, BULLET_DONE = 0xa8;
const size_t THROWN_SPEED = 0x100, THROWN_BY = 0x378;
const float CHEST = 0.6f, TOP_RUN = 45, LEAST_SPEED = 1, SMOOTH = 0.5f, FARTHEST = 150, LONGEST_FLIGHT = 6;
const double LONGEST_GAP = 0.25;

using BulletStepFn = void (*)(uintptr_t, float, bool);
using ThrowSpeedFn = void (*)(uintptr_t, const Vec3*);
inline BulletStepFn bullet_step_original = nullptr;
inline ThrowSpeedFn throw_speed_original = nullptr;
inline std::mutex mx;
inline std::vector<Target> targets;
#if FATRAINER_DEV
inline Target dummy{};
#endif
inline std::map<uintptr_t, Seen> seen;

inline float length(Vec3 v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }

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

inline bool redirect(Vec3 from, Vec3& v, Vec3 pull, const std::vector<Target>& list, bool hunter, float cone) {
    float speed = length(v), best = cone;
    if (!(speed > LEAST_SPEED) || !std::isfinite(from.x + from.y + from.z)) return false;
    const Target* pick = nullptr;
    for (auto& t : list) {
        Vec3 to{t.at.x - from.x, t.at.y - from.y, t.at.z - from.z};
        float off = angle_between(v, to);
        if (t.hunter != hunter || length(to) > FARTHEST || off > best) continue;
        pick = &t, best = off;
    }
    if (pick) v = velocity_toward(from, speed, pull, *pick);
    return pick != nullptr;
}

inline void track() {
    std::vector<cheats::EspTarget> players;
    {
        std::lock_guard<std::mutex> l(cheats::esp_mx);
        players = cheats::seen_players;
    }
    std::map<uintptr_t, Seen> next;
    std::vector<Target> list;
    for (auto& p : players) {
        Seen s{p.feet, {}, p.seen};
        auto last = seen.find(p.p);
        if (last != seen.end() && p.seen - last->second.when < LONGEST_GAP) {
            const Seen& was = last->second;
            double gap = p.seen - was.when;
            s = was;
            if (gap > 1e-3) {
                float k = (float)(1 / gap);
                Vec3 raw{(p.feet.x - was.at.x) * k, (p.feet.y - was.at.y) * k, (p.feet.z - was.at.z) * k};
                s = {p.feet, {}, p.seen};
                if (length(raw) < TOP_RUN)
                    s.v = {was.v.x + (raw.x - was.v.x) * SMOOTH, was.v.y + (raw.y - was.v.y) * SMOOTH, was.v.z + (raw.z - was.v.z) * SMOOTH};
            }
        }
        next[p.p] = s;
        if (!p.ally && !(p.health <= 0)) list.push_back({{p.feet.x, p.feet.y + cheats::BODY_HEIGHT * CHEST, p.feet.z}, s.v, p.hunter, p.p});
    }
    seen.swap(next);
#if FATRAINER_DEV
    if (dummy.p) list.push_back(dummy);
#endif
    std::lock_guard<std::mutex> l(mx);
    targets.swap(list);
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
    std::lock_guard<std::mutex> l(mx);
    return redirect(at, v, {dir.x * pull, dir.y * pull, dir.z * pull}, targets, true, config::cfg.pvp.aim_angle) && game::wr<Vec3>(bullet + BULLET_SPEED, v);
}

inline bool aim_throw(uintptr_t thrown, Vec3& v) {
    uintptr_t me = cheats::local_player();
    if (!me || !cheats::playing_hunter() || game::rdv<uintptr_t>(thrown + THROWN_BY) != me || length(game::rdv<Vec3>(thrown + THROWN_SPEED)) > LEAST_SPEED) return false;
    int control = -1;
    for (int c = 0; c < cheats::THROWABLES; c++)
        if (cheats::vt_throwable[c] && game::rdv<uintptr_t>(thrown) == cheats::vt_throwable[c]) control = cheats::throwable_control[c];
    Vec3 at;
    if (control < 0 || !cheats::position_of(thrown + control, &at)) return false;
    std::lock_guard<std::mutex> l(mx);
    return redirect(at, v, {0, -cheats::GRAVITY, 0}, targets, false, config::cfg.pvp.aim_angle);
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
    if (v && cheats::is_on("spit_aim") && aim_throw(thrown, turned)) {
        cheats::logf_hook("aim: spit turned %.0f degrees onto a survivor", angle_between(*v, turned));
        v = &turned;
    }
    throw_speed_original(thrown, v);
}

inline bool install(uintptr_t base) {
    auto step = game::find_code(base, BULLET_STEP_CODE), speed = game::find_code(base, THROW_SPEED_CODE);
    if (!bullet_step_original && !step.empty())
        bullet_step_original = (BulletStepFn)game::detour(step[0], BULLET_STEP_PROLOGUE, sizeof BULLET_STEP_PROLOGUE, (const void*)&bullet_step_hook);
    if (!throw_speed_original && !speed.empty())
        throw_speed_original = (ThrowSpeedFn)game::detour(speed[0], THROW_SPEED_PROLOGUE, sizeof THROW_SPEED_PROLOGUE, (const void*)&throw_speed_hook);
    return bullet_step_original && throw_speed_original;
}

}
