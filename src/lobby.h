#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>
#include "announce.h"
#include "cheats.h"
#include "detect.h"
#include "pvp.h"

namespace lobby {

struct Player {
    uintptr_t p;
    std::string name;
    bool you, host, hunter;
};

inline std::string role(const Player& pl) {
    std::string side = pl.hunter ? "Night Hunter" : "Survivor";
    return pl.host ? "Host \xC2\xB7 " + side : side;
}

struct Row {
    Player who;
    float health, max_health, distance;
    int rank;
    bool fatrainer;
    announce::Peer peer;
    std::vector<detect::Finding> findings;
};

const int CLIENTS = 0x630, CLIENT_COUNT = 0x638, CLIENT_SIZE = 0x130, CLIENT_USER_ID = 4, CLIENT_NAME = 0x50, OWN_NAME = 0x3a0;
const uint32_t CLIENTS_MAX = 32, NAME_MAX = 64;
const int USER_ID_LENGTH = 32;

inline uintptr_t engine_lobby() {
    static const uintptr_t global = [] {
        auto fn = (uintptr_t)GetProcAddress(GetModuleHandleA("engine_x64_rwdi.dll"), "?LobbyIsNetworkIdValid@IGame@@QEAA_NI@Z");
        bool load = fn && game::rdv<uint8_t>(fn) == 0x48 && game::rdv<uint8_t>(fn + 1) == 0x8B && game::rdv<uint8_t>(fn + 2) == 0x05;
        return load ? game::rip_target(fn, 3, 7) : 0;
    }();
    return global ? game::rdv<uintptr_t>(global) : 0;
}

inline std::string wide_text_at(uintptr_t at) {
    uintptr_t text = game::rdv<uintptr_t>(at);
    uint32_t size = game::rdv<uint32_t>(at + 8);
    if (!text || !size || size > NAME_MAX) return "";
    std::wstring w(size, L'\0');
    return game::rd(text, w.data(), size * sizeof(wchar_t)) ? visuals::utf8(w.c_str()) : "";
}

inline bool same_id(const char* a, const std::string& b) { return b.size() == USER_ID_LENGTH && !_strnicmp(a, b.c_str(), USER_ID_LENGTH); }

inline std::string own_name() {
    uintptr_t l = engine_lobby();
    return l ? wide_text_at(l + OWN_NAME) : "";
}

inline std::string name_of_user(const std::string& id) {
    uintptr_t l = engine_lobby(), list = l ? game::rdv<uintptr_t>(l + CLIENTS) : 0;
    uint32_t n = l ? game::rdv<uint32_t>(l + CLIENT_COUNT) : 0;
    for (uint32_t i = 0; list && i < n && i < CLIENTS_MAX; i++) {
        char got[USER_ID_LENGTH + 1] = {};
        if (game::rd(list + i * CLIENT_SIZE + CLIENT_USER_ID, got, USER_ID_LENGTH) && same_id(got, id)) return wide_text_at(list + i * CLIENT_SIZE + CLIENT_NAME);
    }
    return "";
}

inline std::string member_name(const announce::Member& m) { return m.you ? own_name() : name_of_user(m.id); }

const int UNKNOWN_FIELD = -1, NO_FIELD = -2, PLAYER_FIELDS_SPAN = 0x1000;
inline std::atomic<int> name_field{UNKNOWN_FIELD}, id_field{UNKNOWN_FIELD};

inline void learn_name_fields(uintptr_t mine, const std::string& name, const std::string& id) {
    const DWORD RETRY_MS = 10000;
    static DWORD tried_at = 0;
    if (!mine || name_field >= 0 || id_field >= 0 || (name.empty() && id.size() != USER_ID_LENGTH)) return;
    if (name_field == NO_FIELD && GetTickCount() - tried_at < RETRY_MS) return;
    bool first = name_field == UNKNOWN_FIELD;
    tried_at = GetTickCount();
    std::vector<char> bytes(PLAYER_FIELDS_SPAN);
    if (!game::rd(mine, bytes.data(), bytes.size())) return;
    for (int off = 8; off + 16 <= PLAYER_FIELDS_SPAN && !name.empty(); off += 8)
        if (wide_text_at(mine + off) == name) {
            name_field = off;
            cheats::logf_hook("lobby: a LogicalPlayer names its player at +%x", off);
            return;
        }
    for (int off = 0; off + USER_ID_LENGTH <= PLAYER_FIELDS_SPAN && id.size() == USER_ID_LENGTH; off++)
        if (same_id(bytes.data() + off, id)) {
            id_field = off;
            cheats::logf_hook("lobby: a LogicalPlayer carries its EOS user id at +%x", off);
            return;
        }
    name_field = id_field = NO_FIELD;
    if (first) cheats::logf_hook("lobby: no name or EOS user id found in your LogicalPlayer yet");
}

inline std::string body_name(uintptr_t p) {
    uintptr_t lp = cheats::logical_player(p);
    if (!lp) return "";
    if (name_field >= 0) return wide_text_at(lp + name_field);
    char id[USER_ID_LENGTH + 1] = {};
    return id_field >= 0 && game::rd(lp + id_field, id, USER_ID_LENGTH) ? name_of_user(id) : "";
}

inline bool everyone_runs(const std::vector<announce::Member>& members, announce::Peer& shared) {
    bool any = false;
    for (auto& m : members) {
        if (m.you) continue;
        if (!m.fatrainer || (any && (m.peer.version != shared.version || m.peer.edition != shared.edition))) return false;
        any = true, shared = m.peer;
    }
    return any;
}

inline std::vector<Row> rows() {
    using namespace cheats;
    std::vector<EspTarget> seen;
    {
        std::lock_guard<std::mutex> l(esp_mx);
        seen = seen_players;
    }
    auto members = announce::members();
    std::string my_id;
    for (auto& m : members)
        if (m.you) my_id = m.id;
    learn_name_fields(logical_player(player), own_name(), my_id);
    std::vector<announce::Member> others;
    std::vector<std::string> other_names;
    for (auto& m : members)
        if (!m.you) others.push_back(m), other_names.push_back(member_name(m));
    announce::Peer shared;
    bool everyone = everyone_runs(members, shared);
    std::vector<Row> out;
    int survivors = 1;
    for (auto& t : seen) {
        Row r{};
        r.who.p = t.p, r.who.hunter = t.hunter, r.who.name = body_name(t.p);
        if (r.who.name.empty() && seen.size() == 1 && others.size() == 1) r.who.name = other_names[0];
        r.fatrainer = everyone, r.peer = shared;
        for (size_t i = 0; i < others.size(); i++)
            if (!r.who.name.empty() && other_names[i] == r.who.name) r.who.host = others[i].owner, r.fatrainer = others[i].fatrainer, r.peer = others[i].peer;
        if (r.who.name.empty()) r.who.name = t.hunter ? "Night Hunter" : "Survivor " + std::to_string(survivors++);
        r.health = t.health, r.max_health = t.max_health, r.distance = t.distance, r.rank = t.rank;
        std::lock_guard<std::mutex> l(detect::players_mx);
        if (auto d = detect::players.find(pvp::tracked(t.p)); d != detect::players.end()) r.findings = d->second.tracker.findings();
        out.push_back(r);
    }
    return out;
}

const int SETTINGS = 0x7d58, SAVED_STATE = 0x50, SAVED_SETTINGS = 0xe0, SAVED_FLAGS = 0xc, SAVED_CHANGED = 2;
const int VISIBILITY = 0x10, DIFFICULTY = 0x1c, PLAYERS = 0x20, INVASION = 0x28, FREQUENCY = 0x2c;
const int MARK_CHANGED_SLOT = 3, SETTING_CHANGED_SLOT = 0x7d0 / 8, UPDATE_LOBBY_SLOT = 0x9d0 / 8;
const int NO_COOPS = 2, COOPS = 3;
const char* const CAN_CHANGE_CODE = "48 83 EC 28 48 8B 0D ? ? ? ? 48 8B 81 40 05 00 00 48 85 C0 75 07 B0 01";
const char* const SET_PVP_CODE = "0F B6 86 95 00 00 00 48 8B 74 24 60 88 83 ? ? ? ? 48 8B 5C 24 58";
const int SET_PVP_FIELD_AT = 14, CREATOR_IN_ID = 6;
const DWORD PVP_STEP_MS = 500;
inline int pvp_field = -1;
using ObjectIdFn = void*(__fastcall*)(uintptr_t object, uint64_t* id);
using ChangeOwnerFn = void(__fastcall*)(uintptr_t object, int owner);
inline ObjectIdFn object_id = nullptr;
inline ChangeOwnerFn change_owner = nullptr;
inline std::atomic<bool> pvp_wanted{false};
inline uintptr_t vt_settings = 0;
inline bool(__fastcall* can_change_fn)() = nullptr;
inline std::atomic<bool> can_change{false};

struct Session { int visibility, difficulty, players, invasion, frequency; };

inline void locate(uintptr_t base) {
    vt_settings = game::find_vtable(base, "LobbySettings");
    if (auto hits = game::find_code(base, CAN_CHANGE_CODE, 2); hits.size() == 1) can_change_fn = (bool(__fastcall*)())hits[0];
    if (HMODULE engine = GetModuleHandleA("engine_x64_rwdi.dll")) {
        object_id = (ObjectIdFn)GetProcAddress(engine, "?ReplGetId@IGSObject@@QEBA?AUCObjectId@Repl@Net@@XZ");
        change_owner = (ChangeOwnerFn)GetProcAddress(engine, "?ChangeNetOwner@IGSObject@@QEAAXH@Z");
    }
    if (auto hits = game::find_code(base, SET_PVP_CODE, 2); hits.size() == 1) pvp_field = game::rdv<int32_t>(hits[0] + SET_PVP_FIELD_AT, -1);
}

inline bool valid_setting(int field, int value) {
    switch (field) {
    case VISIBILITY: return value >= 0 && value <= 4;
    case PLAYERS: return value == NO_COOPS || value == COOPS;
    case INVASION: return value >= 0 && value <= 2;
    case FREQUENCY: return value >= 0 && value <= 10;
    default: return false;
    }
}

inline bool are_settings(uintptr_t at) { return at && vt_settings && game::rdv<uintptr_t>(at) == vt_settings; }

inline bool read_session(Session& s) {
    uintptr_t session = cheats::game_profile(), at = session ? session + SETTINGS : 0;
    if (!are_settings(at)) return false;
    auto field = [at](int offset) { return game::rdv<int>(at + offset, -1); };
    s = {field(VISIBILITY), field(DIFFICULTY), field(PLAYERS), field(INVASION), field(FREQUENCY)};
    return true;
}

inline void refresh_can_change() {
    Session s;
    can_change = can_change_fn && read_session(s) && can_change_fn();
}

inline bool write_setting(int field, int value) {
    refresh_can_change();
    if (!can_change || !valid_setting(field, value)) return false;
    uintptr_t session = cheats::game_profile(), saved = game::rdv<uintptr_t>(game::rdv<uintptr_t>(cheats::profile_root) + SAVED_STATE);
    auto call = [](uintptr_t object, int slot) { ((void(__fastcall*)(uintptr_t))(*(uintptr_t**)object)[slot])(object); };
    if (saved && are_settings(saved + SAVED_SETTINGS)) *(uint8_t*)(saved + SAVED_FLAGS) |= SAVED_CHANGED;
    for (uintptr_t at : {session + SETTINGS, saved ? saved + SAVED_SETTINGS : 0}) {
        if (!are_settings(at) || *(int*)(at + field) == value) continue;
        ((void(__fastcall*)(uintptr_t, bool))(*(uintptr_t**)at)[MARK_CHANGED_SLOT])(at, true);
        *(int*)(at + field) = value;
        if (field != VISIBILITY) call(session, SETTING_CHANGED_SLOT);
    }
    call(session, UPDATE_LOBBY_SLOT);
    cheats::logf_hook("lobby: session setting +%x set to %d", field, value);
    return true;
}

inline uintptr_t own_pvp_player() {
    uintptr_t level = cheats::logical_level(), mine = level ? game::rdv<uintptr_t>(level + cheats::LOGICAL_PLAYER) : 0;
    return mine && pvp_field > 0 && game::g.vt_logical_player && game::rdv<uintptr_t>(mine) == game::g.vt_logical_player ? mine : 0;
}

inline bool pvp_on() {
    uintptr_t mine = own_pvp_player();
    return mine && game::rdv<uint8_t>(mine + pvp_field);
}

enum PvpStep { PVP_KEEP, PVP_WRITE, PVP_TAKE, PVP_GIVE_BACK };

inline PvpStep pvp_step(bool owned, bool taken, bool wanted, bool on) {
    if (on != wanted) return owned ? PVP_WRITE : PVP_TAKE;
    return owned && taken ? PVP_GIVE_BACK : PVP_KEEP;
}

inline void apply_pvp() {
    static bool active = false;
    static std::vector<uintptr_t> taken;
    static DWORD stepped_at = 0;
    bool wanted = pvp_wanted;
    if ((!wanted && !active) || GetTickCount() - stepped_at < PVP_STEP_MS) return;
    stepped_at = GetTickCount();
    uintptr_t mine = own_pvp_player();
    Session s;
    if (!mine || !can_change_fn || !read_session(s) || !can_change_fn()) return active = false, taken.clear();
    auto players = cheats::logical_players();
    if (std::find(players.begin(), players.end(), mine) == players.end()) players.push_back(mine);
    taken.erase(std::remove_if(taken.begin(), taken.end(), [&](uintptr_t p) { return std::find(players.begin(), players.end(), p) == players.end(); }), taken.end());
    bool settled = true;
    for (uintptr_t p : players) {
        auto held = std::find(taken.begin(), taken.end(), p);
        const char* who = p == mine ? "you" : "another player";
        PvpStep step = pvp_step(game::rdv<uint8_t>(p + cheats::REPL_OWNED), held != taken.end(), wanted, game::rdv<uint8_t>(p + pvp_field));
        settled &= step == PVP_KEEP;
        if (step == PVP_WRITE) {
            game::wr<uint8_t>(p + pvp_field, wanted);
            if (pvp::send_now) pvp::send_now(p);
            cheats::logf_hook("lobby: player pvp %s for %s", wanted ? "on" : "off", who);
        } else if (step == PVP_TAKE && object_id && change_owner && cheats::request_ownership) {
            if (held == taken.end()) taken.push_back(p), cheats::logf_hook("lobby: player pvp asks for the flag of %s", who);
            cheats::request_ownership(p);
        } else if (step == PVP_GIVE_BACK) {
            uint64_t id = 0;
            object_id(p, &id);
            change_owner(p, ((uint16_t*)&id)[CREATOR_IN_ID / 2]);
            taken.erase(held);
            cheats::logf_hook("lobby: player pvp gave the flag back to %s", who);
        }
    }
    active = wanted || !settled;
}

}
