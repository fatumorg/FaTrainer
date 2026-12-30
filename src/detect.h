#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace detect {
enum Kind { K_DROPKICK, K_DFA, K_POUNCE, K_TACKLE, K_POUND, K_SPEED, K_FLY, K_TELEPORT, K_NO_DAMAGE, K_MAX_HEALTH, K_HEAL, K_COOLDOWN, K_MULTI, K_COUNT };

struct Finding { Kind kind; float measured, normal; int count; };

struct Rule { float normal, slack; int needed; };
inline const Rule RULES[K_COUNT] = {
    {3.1f, 1.5f, 2}, {4, 1.5f, 2}, {15.5f, 1.5f, 2}, {5, 1.5f, 2}, {5, 1.5f, 2}, {40, 1.5f, 2}, {NAN, 0, 2},
    {NAN, 0, 3}, {NAN, 0, 5}, {450, 1.5f, 1}, {NAN, 0, 5}, {1, 0, 2}, {NAN, 0, 1},
};
const float ALLOW_FRACTION = 0.10f, FAR_TIMES = 3, FAR_EXTRA = 5;
const char* const ATTACKS[] = {"Dropkick", "Death from above", "Pounce", "Tackle", "Ground pound"};

inline bool attack(Kind k) { return k <= K_POUND; }

inline bool over(Kind k, float measured) {
    const Rule& r = RULES[k];
    if (!std::isfinite(r.normal) || !std::isfinite(measured)) return false;
    if (k == K_COOLDOWN) return measured < r.normal * (1 - ALLOW_FRACTION) - r.slack;
    return measured > r.normal * (1 + ALLOW_FRACTION) + r.slack;
}

inline bool convincing(const Finding& f) {
    return f.count >= RULES[f.kind].needed || (attack(f.kind) && f.measured > f.normal * FAR_TIMES + FAR_EXTRA);
}

class Tracker {
public:
    void sample(Kind k, float measured) {
        if (!over(k, measured)) return;
        Finding& f = found[k];
        bool better = k == K_COOLDOWN ? measured < f.measured : measured > f.measured;
        if (!f.count || better) f.measured = measured;
        f.kind = k, f.normal = RULES[k].normal, f.count++;
    }
    void peak(Kind k, float measured) {
        auto f = found.find(k);
        if (f == found.end() || measured > f->second.measured + 1) sample(k, measured);
    }
    void event(Kind k, float measured = 0) {
        Finding& f = found[k];
        f.kind = k, f.measured = std::max(f.measured, measured), f.count++;
    }
    void excuse(Kind k) {
        auto f = found.find(k);
        if (f != found.end() && !convincing(f->second)) found.erase(f);
    }
    std::vector<Finding> findings() const {
        std::vector<Finding> out;
        for (auto& [k, f] : found)
            if (convincing(f)) out.push_back(f);
        return out;
    }
    std::vector<Finding> news() {
        std::vector<Finding> out;
        for (auto& f : findings())
            if (!(told >> f.kind & 1)) told |= 1u << f.kind, out.push_back(f);
        return out;
    }
private:
    std::map<int, Finding> found;
    unsigned told = 0;
};

struct Sample { double at; float x, y, z, health; bool hunter, high; };

const float TELEPORT_JUMP = 60, HIT_DROP = 40, SAME_HEIGHT = 0.3f, FLOWN = 8;
const double LONGEST_GAP = 0.5, SETTLE_SECONDS = 10, RUN_SECONDS = 3, HEAL_BACK_SECONDS = 0.6, HURT_SECONDS = 2, AT_ONCE_SECONDS = 0.3;

class Watch {
public:
    void see(Tracker& t, const Sample& s, bool invasion, bool everyone_moves) {
        bool fresh = last.at < 0 || s.hunter != last.hunter || !(s.health > 0) || !(last.health > 0);
        if (fresh || s.at - last.at > LONGEST_GAP) {
            if (fresh) settled_at = s.at + SETTLE_SECONDS;
            unhurt_since.clear(), dropped_at = -1;
            return start(s), void(last = s);
        }
        float step = std::sqrt((s.x - last.x) * (s.x - last.x) + (s.y - last.y) * (s.y - last.y) + (s.z - last.z) * (s.z - last.z));
        if (step > TELEPORT_JUMP) {
            if (invasion && !everyone_moves && s.at >= settled_at) t.event(K_TELEPORT, step);
            start(s);
        }
        health(t, s);
        low = std::min(low, s.y), top = std::max(top, s.y), high = high && s.high;
        if (s.at - from.at >= RUN_SECONDS) {
            float way = std::hypot(s.x - from.x, s.z - from.z);
            t.sample(K_SPEED, way / (float)(s.at - from.at));
            if (high && top - low < SAME_HEIGHT && way > FLOWN) t.event(K_FLY, way);
            start(s);
        }
        last = s;
    }
    void hurt(double at) { unhurt_since.push_back(at); }
private:
    void start(const Sample& s) { from = s, low = top = s.y, high = s.high; }
    void health(Tracker& t, const Sample& s) {
        if (s.health < last.health - 0.5f) {
            health_moves[s.hunter] = true;
            unhurt_since.clear();
            t.excuse(K_NO_DAMAGE);
        }
        if (s.health < last.health - HIT_DROP) dropped_at = s.at, dropped_from = last.health, dropped_to = s.health;
        else if (dropped_at >= 0 && s.at - dropped_at <= HEAL_BACK_SECONDS && s.health >= dropped_from - 1) t.event(K_HEAL, dropped_from - dropped_to), dropped_at = -1;
        for (auto it = unhurt_since.begin(); it != unhurt_since.end();) {
            if (s.at - *it < HURT_SECONDS) {
                ++it;
                continue;
            }
            if (health_moves[s.hunter]) t.event(K_NO_DAMAGE);
            it = unhurt_since.erase(it);
        }
    }
    Sample last{-1, 0, 0, 0, 0, false, false}, from{};
    float low = 0, top = 0, dropped_from = 0, dropped_to = 0;
    bool high = false;
    double settled_at = 0, dropped_at = -1;
    std::vector<double> unhurt_since;
public:
    static inline bool health_moves[2] = {};
};

class Grabs {
public:
    bool add(Tracker& t, Kind k, uintptr_t target, int id, double at) {
        auto old = seen.find(target);
        if (old != seen.end() && old->second.id == id) return false;
        if (old != seen.end() && old->second.kind == k) t.sample(K_COOLDOWN, (float)(at - old->second.at));
        seen[target] = {k, id, at};
        int together = 0;
        for (auto& [who, g] : seen) together += g.kind == k && at - g.at < AT_ONCE_SECONDS;
        if (together > 1 && (k == K_POUNCE || k == K_DROPKICK)) t.event(K_MULTI, (float)together);
        return true;
    }
private:
    struct Grab { Kind kind; int id; double at; };
    std::map<uintptr_t, Grab> seen;
};

inline std::string number(float v) {
    char b[32];
    snprintf(b, sizeof b, "%.1f", v);
    std::string s = b;
    if (s.size() > 2 && s.compare(s.size() - 2, 2, ".0") == 0) s.resize(s.size() - 2);
    return s;
}

inline std::string describe(const Finding& f) {
    std::string v = number(f.measured), n = number(f.normal);
    std::string times = f.count == 1 ? ", once" : ", " + std::to_string(f.count) + " times";
    if (attack(f.kind)) return std::string(ATTACKS[f.kind]) + " from " + v + " m (normal up to " + n + " m)" + times;
    switch (f.kind) {
    case K_SPEED: return "Moved at " + v + " m/s (normal up to " + n + " m/s)" + times;
    case K_FLY: return "Flew " + v + " m through the air at one height" + times;
    case K_TELEPORT: return "Jumped " + v + " m in an instant" + times;
    case K_NO_DAMAGE: return "Took " + std::to_string(f.count) + " hits without losing health";
    case K_MAX_HEALTH: return "Health " + v + " (normal up to " + n + ")" + times;
    case K_HEAL: return "Got " + v + " health back right after losing it" + times;
    case K_COOLDOWN: return "Same attack again after " + v + " s (normal " + n + " s)" + times;
    case K_MULTI: return "Grabbed " + v + " players at once" + times;
    default: return "";
    }
}

#if !FATRAINER_VISUALS
struct Suspect { Tracker tracker; Watch watch; Grabs grabs; };
inline std::mutex players_mx;
inline std::map<uintptr_t, Suspect> players;
inline std::map<uintptr_t, double> last_here;
const double FORGET_SECONDS = 20;

inline void keep_only(const std::vector<uintptr_t>& here, double now) {
    for (uintptr_t p : here) last_here[p] = now;
    for (auto it = players.begin(); it != players.end();) {
        double seen = last_here.emplace(it->first, now).first->second;
        it = now - seen > FORGET_SECONDS ? players.erase(it) : std::next(it);
    }
    for (auto it = last_here.begin(); it != last_here.end();) it = now - it->second > FORGET_SECONDS ? last_here.erase(it) : std::next(it);
}
#endif

}
