#pragma once
#include <algorithm>
#include <cstring>
#include <vector>

#include "app.h"
#include "cheats.h"
#include "config.h"
#include "game.h"

namespace loadout {

using game::rdv;

const char SWAP_CODE[] = "4C 8B DC 53 57 41 54 41 55 41 56 48 83 EC 50 48 8B F9 49 89 6B 08 45 33 ED 4D 89 7B 18 8B CA 45 8B F0 45 8B F9 44 8B E2 41 8B ED 83 E9 02";
const char SELECT_CODE[] = "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 54 41 56 41 57 48 83 EC 20 45 0F B6 F8 8B EA 48 8B D9 E8 ? ? ? ? 48 85 C0 74 3D 48 8D 48 58";
const size_t QUICK_SLOTS = 0x2998, QUICK_COUNT = 0x29a0, QUICK_SIZE = 0x18, SELECTED = 0x2a50, BACKPACK = 0x60, LIST_ITEMS = 0x40, LIST_COUNT = 0x48, GRID_PLACE = 0x110, SLOT_PLACE = 0x112;
const int IN_BACKPACK = 0, IN_SLOT = 2, MOST_SLOTS = 8, MOST_ITEMS = 1000;

using SwapFn = bool(__fastcall*)(uintptr_t, int, int, int, int);
using SelectFn = void(__fastcall*)(uintptr_t, int, bool);
inline SwapFn swap_places = nullptr;
inline SelectFn select_slot = nullptr;

enum Sort { NO_WEAPON, MELEE, RANGED, CROSSBOW };
struct Weapon { int place, index, sort, loaded; uintptr_t item = 0; };

inline bool install(uintptr_t base) {
    if (auto hits = game::find_code(base, SWAP_CODE, 2); hits.size() == 1) swap_places = (SwapFn)hits[0];
    if (auto hits = game::find_code(base, SELECT_CODE, 2); hits.size() == 1) select_slot = (SelectFn)hits[0];
    return swap_places && select_slot;
}

inline int sort_of(const ItemInfo* info, bool firearm) {
    if (!info) return NO_WEAPON;
    if (firearm) return strstr(info->id, "Crossbow") ? CROSSBOW : RANGED;
    return info->melee && !strstr(info->id, "Fists") ? MELEE : NO_WEAPON;
}

inline Weapon weapon_at(uintptr_t item, int place, int index) {
    uintptr_t desc = item ? rdv<uintptr_t>(item + cheats::ITEM_DESC) : 0;
    return {place, index, desc && rdv<int>(item + cheats::ITEM_LOADED) >= 0 ? sort_of(game::str_at(rdv<uintptr_t>(desc + game::g.desc_name)), game::firearm_desc(desc)) : NO_WEAPON, item ? rdv<int>(item + cheats::ITEM_LOADED) : 0, item};
}

inline std::vector<Weapon> weapons(uintptr_t p) {
    std::vector<Weapon> out;
    uintptr_t slots = rdv<uintptr_t>(p + QUICK_SLOTS), container = rdv<uintptr_t>(p + game::PLAYER_CONTAINERS);
    int count = std::clamp(rdv<int>(p + QUICK_COUNT), 0, MOST_SLOTS);
    for (int i = 0; slots && i < count; i++) out.push_back(weapon_at(rdv<uintptr_t>(slots + i * QUICK_SIZE), IN_SLOT, i));
    uintptr_t inventory = container ? rdv<uintptr_t>(container + BACKPACK) : 0, items = inventory ? rdv<uintptr_t>(inventory + LIST_ITEMS) : 0;
    int stored = inventory ? std::clamp(rdv<int>(inventory + LIST_COUNT), 0, MOST_ITEMS) : 0;
    for (int i = 0; items && i < stored; i++) {
        uintptr_t item = rdv<uintptr_t>(items + i * 8);
        if (item && rdv<int16_t>(item + SLOT_PLACE, 0) < 0) out.push_back(weapon_at(item, IN_BACKPACK, rdv<int16_t>(item + GRID_PLACE, -1)));
    }
    return out;
}

inline int held_slot(uintptr_t p) {
    int slot = rdv<int>(p + SELECTED, -1);
    return slot >= 0 && slot < std::clamp(rdv<int>(p + QUICK_COUNT), 0, MOST_SLOTS) ? slot : -1;
}

inline const Weapon* other_crossbow(const std::vector<Weapon>& all, int held) {
    const Weapon* pick = nullptr;
    for (auto& w : all)
        if (w.sort == CROSSBOW && !(w.place == IN_SLOT && w.index == held) && (!pick || (w.loaded > 0 && pick->loaded <= 0))) pick = &w;
    return pick;
}

inline const Weapon* next_weapon(const std::vector<Weapon>& all, int held, int last, int mode) {
    auto in_slot = [&](int i) -> const Weapon* {
        for (auto& w : all)
            if (w.place == IN_SLOT && w.index == i && w.sort != NO_WEAPON) return &w;
        return nullptr;
    };
    const Weapon* now = in_slot(held);
    if (mode == config::SWITCH_LAST && last != held)
        if (auto* w = in_slot(last)) return w;
    int count = 0;
    for (auto& w : all) count += w.place == IN_SLOT;
    for (int step = 1; step <= count; step++) {
        const Weapon* w = in_slot((std::max(held, -1) + step) % count);
        if (w && w->index != held && (mode != config::SWITCH_KIND || !now || (w->sort == MELEE) == (now->sort == MELEE))) return w;
    }
    if (mode == config::SWITCH_KIND && now)
        for (auto& w : all)
            if (w.place == IN_BACKPACK && w.sort != NO_WEAPON && (w.sort == MELEE) == (now->sort == MELEE)) return &w;
    return nullptr;
}

inline bool ready(uintptr_t p) { return swap_places && select_slot && cheats::alive(p) && rdv<uintptr_t>(p) == game::g.vt_player && !cheats::playing_hunter(); }

inline int free_place(const std::vector<Weapon>& all) {
    int place = 0;
    while (std::any_of(all.begin(), all.end(), [&](auto& w) { return w.place == IN_BACKPACK && w.index == place; })) place++;
    return place;
}

inline void into_hand(uintptr_t p, int held, const std::vector<Weapon>& all, Weapon w) {
    if (w.place == IN_BACKPACK && w.index < 0) {
        w.index = free_place(all);
        if (!game::wr<int16_t>(w.item + GRID_PLACE, (int16_t)w.index)) return;
    }
    swap_places(p, IN_SLOT, held, w.place, w.index);
    if (held_slot(p) != held) select_slot(p, held, false);
}

inline int last_slot = -1;

inline void switch_weapon() {
    uintptr_t p = cheats::player;
    if (!ready(p)) return;
    auto all = weapons(p);
    int held = held_slot(p);
    const Weapon* w = next_weapon(all, held, last_slot, config::cfg.switch_mode);
    if (!w) return toast(config::cfg.switch_mode == config::SWITCH_KIND ? "No other weapon of this kind" : "No other weapon in your slots");
    if (w->place == IN_SLOT) select_slot(p, w->index, false);
    else if (held >= 0) into_hand(p, held, all, *w);
}

inline void swap_crossbow(uintptr_t crossbow) {
    uintptr_t p = cheats::player;
    int held = ready(p) ? held_slot(p) : -1;
    if (held < 0 || rdv<uintptr_t>(rdv<uintptr_t>(p + QUICK_SLOTS) + held * QUICK_SIZE) != crossbow) return;
    auto all = weapons(p);
    if (const Weapon* w = other_crossbow(all, held)) into_hand(p, held, all, *w);
}

inline void track(bool playing) {
    static uintptr_t held_item = 0, shot_item = 0;
    static int loaded = 0, slot = -1;
    static double shot_at = 0;
    static bool was_down = false;
    bool down = config::cfg.switch_key && (GetAsyncKeyState(config::cfg.switch_key) & 0x8000);
    if (down && !was_down && playing) on_game_thread([] { switch_weapon(); });
    was_down = down;
    uintptr_t p = cheats::player;
    if (!ready(p)) return void(held_item = shot_item = 0);
    int now_slot = held_slot(p);
    if (now_slot >= 0 && now_slot != slot) last_slot = slot, slot = now_slot;
    uintptr_t slots = rdv<uintptr_t>(p + QUICK_SLOTS), item = now_slot >= 0 && slots ? rdv<uintptr_t>(slots + now_slot * QUICK_SIZE) : 0;
    Weapon w = weapon_at(item, IN_SLOT, now_slot);
    double now = cheats::now_seconds();
    if (item && item == held_item && w.sort == CROSSBOW && w.loaded < loaded) shot_item = item, shot_at = now;
    if (item != held_item) shot_item = 0;
    held_item = item, loaded = w.loaded;
    if (shot_item && now - shot_at >= config::cfg.crossbow_delay) {
        if (cheats::is_on("crossbow_swap")) on_game_thread([shot = shot_item] { swap_crossbow(shot); });
        shot_item = 0;
    }
}

}
