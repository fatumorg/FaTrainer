#pragma once
#include <map>
#include "cheats.h"

namespace dlc {

enum Mode { MODE_NONE, MODE_PRISON, MODE_BOZAK };

const int BOZAK_LIMIT = 0x90, BOZAK_ELAPSED = 0x94;
const float BOZAK_LIMIT_MAX = 3600, WAVE_RADIUS = 100000;

inline bool live(uintptr_t object, uintptr_t vtable) { return vtable && game::rdv<uintptr_t>(object) == vtable; }

inline Mode mode() {
    for (uintptr_t d : game::g.prison_data)
        if (live(d, game::g.vt_prison_data)) return MODE_PRISON;
    for (uintptr_t t : game::g.bozak_timers)
        if (live(t, game::g.vt_bozak_timer)) return MODE_BOZAK;
    return MODE_NONE;
}

inline int pause_bozak(bool on) {
    static std::map<uintptr_t, float> seen;
    std::map<uintptr_t, float> running;
    for (uintptr_t t : game::g.bozak_timers) {
        if (!live(t, game::g.vt_bozak_timer)) continue;
        float limit = game::rdv<float>(t + BOZAK_LIMIT, NAN), elapsed = game::rdv<float>(t + BOZAK_ELAPSED, NAN);
        auto before = seen.find(t);
        float passed = before == seen.end() ? 0 : elapsed - before->second;
        if (on && passed > 0 && passed <= 1 && limit > 0 && limit < BOZAK_LIMIT_MAX) game::wr<float>(t + BOZAK_LIMIT, limit + passed);
        running[t] = elapsed;
    }
    seen = running;
    return (int)seen.size();
}

inline int pause_timers() { return pause_bozak(cheats::is_on("bozak_pause")); }

inline int kill_wave() {
    std::lock_guard<std::mutex> l(game::mx);
    return cheats::kill_enemies(WAVE_RADIUS);
}

}
