#pragma once
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <string>

namespace pace {
enum Part { PLAYERS, EVADE, AIM, CHEATS, HUD, DRAWING, PARTS };
inline const char* const PART_NAMES[PARTS] = {"players", "evade", "aim", "cheats", "hud", "drawing"};
const double REPORT_SECONDS = 10;

inline double now_ms() {
    static const double per_ms = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f.QuadPart / 1000.0; }();
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return c.QuadPart / per_ms;
}

inline double thread_cpu_ms() {
    FILETIME made, ended, kernel, user;
    if (!GetThreadTimes(GetCurrentThread(), &made, &ended, &kernel, &user)) return 0;
    auto ms = [](FILETIME t) { return (((uint64_t)t.dwHighDateTime << 32) | t.dwLowDateTime) / 10000.0; };
    return ms(kernel) + ms(user);
}

struct Meter {
    double part[PARTS] = {}, frame_at = 0, lap_at = 0, trainer = 0, worst = 0, present = 0, since = 0;
    int frames = 0;

    void begin(double now) { frame_at = lap_at = now; if (!since) since = now; }
    void lap(Part p, double now) { part[p] += now - lap_at, lap_at = now; }
    void handed_over(double now) { trainer += now - frame_at, worst = std::max(worst, now - frame_at), lap_at = now; }
    void shown(double now) { present += now - lap_at, frames++; }
    bool due(double now) const { return frames && now - since >= REPORT_SECONDS * 1000; }

    std::string report(double now) const {
        char b[160];
        snprintf(b, sizeof b, "%.0f fps, trainer %.2f ms a frame (worst %.1f), present %.2f ms", frames * 1000 / (now - since), trainer / frames, worst, present / frames);
        std::string out = b;
        for (int i = 0; i < PARTS; i++) snprintf(b, sizeof b, ", %s %.2f", PART_NAMES[i], part[i] / frames), out += b;
        return out;
    }
};

inline Meter meter;
inline std::atomic<double> game_cpu{0}, tick_ms{0};

inline double busy_share(double cpu, double& before, double elapsed) {
    double share = elapsed > 0 ? (cpu - before) * 100 / elapsed : 0;
    before = cpu;
    return std::clamp(share, 0.0, 100.0);
}

inline void finish(size_t players, void (*log)(const char*, ...)) {
    static double game_before = 0, render_before = 0;
    double now = now_ms();
    meter.shown(now);
    if (!meter.due(now)) return;
    double elapsed = now - meter.since, game = busy_share(game_cpu, game_before, elapsed), render = busy_share(thread_cpu_ms(), render_before, elapsed);
    if (players) log("frames: %zu players, %s, tick worst %.1f ms, game thread %.0f%% busy, render thread %.0f%% busy", players, meter.report(now).c_str(), tick_ms.exchange(0), game, render);
    meter = {};
}
}
