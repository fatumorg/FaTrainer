#pragma once
#include <algorithm>
#include <cmath>
#include <set>
#include <vector>

#include "aim.h"
#include "cheats.h"
#include "game.h"
#include "loadout.h"
#include "progress.h"

namespace boomerang {

using cheats::Vec3;
using game::rdv;

struct Thrown {
    uintptr_t object, vtable, by;
    int slot;
    double since, back = -1;
    Vec3 set{};
};
inline std::vector<Thrown> thrown;

const double LONGEST_OUT = 1.6, LONGEST_BACK = 2.5, LEAST_OUT = 0.1, RETURN_WAIT = 2;
const float BACK_SPEED = 24, CATCH = 1.7f, CHEST = 1.2f, FARTHEST = 35, STOPPED = 4, TURNED = 40;

inline uintptr_t item_in_slot(uintptr_t p, int slot) {
    uintptr_t slots = rdv<uintptr_t>(p + loadout::QUICK_SLOTS);
    return slots && slot >= 0 && slot < std::clamp(rdv<int>(p + loadout::QUICK_COUNT), 0, loadout::MOST_SLOTS) ? rdv<uintptr_t>(slots + slot * loadout::QUICK_SIZE) : 0;
}

inline void launched(uintptr_t object) {
    uintptr_t p = cheats::player;
    if (!cheats::is_on("boomerang") || !loadout::ready(p)) return;
    int slot = loadout::held_slot(p);
    thrown.push_back({object, rdv<uintptr_t>(object), p, slot, cheats::now_seconds()});
    cheats::logf_hook("boomerang: thrown from slot %d", slot + 1);
}

inline std::set<uintptr_t> carried(uintptr_t p) {
    std::set<uintptr_t> out;
    for (auto& w : loadout::weapons(p))
        if (w.item) out.insert(w.item);
    return out;
}

struct Return { uintptr_t by; int slot; std::set<uintptr_t> before; double until; };
inline std::vector<Return> returns;

inline void caught(const Thrown& t, double now) {
    auto before = carried(t.by);
    bool took = progress::take(t.object);
    cheats::logf_hook("boomerang: %s after %.1f s", took ? "caught" : "not taken", now - t.since);
    if (took && t.slot >= 0) returns.push_back({t.by, t.slot, before, now + RETURN_WAIT});
}

inline bool put_back(const Return& r, double now) {
    if (now > r.until || r.by != cheats::player || !loadout::ready(r.by)) return true;
    uintptr_t item = item_in_slot(r.by, r.slot);
    if (loadout::weapon_at(item, loadout::IN_SLOT, r.slot).sort != loadout::NO_WEAPON) {
        if (r.before.count(item)) return false;
        if (loadout::held_slot(r.by) != r.slot) loadout::select_slot(r.by, r.slot, false);
        return true;
    }
    auto all = loadout::weapons(r.by);
    for (auto& w : all)
        if (w.item && !r.before.count(w.item) && w.sort == loadout::MELEE && w.place == loadout::IN_BACKPACK) {
            loadout::into_hand(r.by, r.slot, all, w);
            cheats::logf_hook("boomerang: back in slot %d", r.slot + 1);
            return true;
        }
    return false;
}

inline bool fly(Thrown& t, double now) {
    if (rdv<uintptr_t>(t.object) != t.vtable || !cheats::alive(t.by) || t.by != cheats::player) return false;
    if (now - t.since < LEAST_OUT) return true;
    Vec3 at, me = cheats::player_position();
    if (!std::isfinite(me.x) || !cheats::position_of(t.object + aim::control_of(t.object), &at)) return false;
    me.y += CHEST;
    uintptr_t body = aim::body_of(t.object);
    Vec3 v = body ? *aim::velocity_of(body) : Vec3{};
    float speed = aim::length(v);
    if (t.back < 0) {
        bool hit = !body || speed < STOPPED || (aim::length(t.set) > 0 && aim::angle_between(v, t.set) > TURNED);
        t.set = v;
        bool homing = std::any_of(aim::chases.begin(), aim::chases.end(), [&](auto& c) { return c.thrown == t.object; });
        if (!hit && (homing || now - t.since < LONGEST_OUT) && cheats::distance(at, me) < FARTHEST) return true;
        cheats::logf_hook("boomerang: turns back %.0f m away after %.1f s, %s", cheats::distance(at, me), now - t.since, hit ? "it hit something" : "far enough");
        t.back = now;
        aim::chases.erase(std::remove_if(aim::chases.begin(), aim::chases.end(), [&](auto& c) { return c.thrown == t.object; }), aim::chases.end());
    }
    if (cheats::distance(at, me) < CATCH || now - t.back > LONGEST_BACK) return caught(t, now), false;
    if (body) t.set = aim::toward(at, me, BACK_SPEED), aim::set_velocity(body, &t.set);
    return true;
}

inline void track() {
    double now = cheats::now_seconds();
    thrown.erase(std::remove_if(thrown.begin(), thrown.end(), [&](Thrown& t) { return !fly(t, now); }), thrown.end());
    returns.erase(std::remove_if(returns.begin(), returns.end(), [&](const Return& r) { return put_back(r, now); }), returns.end());
}

inline void install() { aim::on_launch = launched; }

}
