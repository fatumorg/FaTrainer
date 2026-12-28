#pragma once
#include <algorithm>
#include <ctime>
#include <filesystem>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>
#include "cheats.h"
#include "items.h"
#include "lobby.h"
#include "teleport.h"
#include "visuals.h"

namespace progress {

inline const char* GO_CODE = "E8 ? ? ? ? 41 B9 01 00 00 00 C6 44 24 28 01 4C 8B C7 C6 44 24 20 00 48 8B C8 E8";
const int GO_CALL = 27, CALL_LENGTH = 5;
const size_t TREES = 0x38, TREE_COUNT = 0x40, LEVEL = 0xb0, SYNC = 0xe0, SYNC_STATE = 0x4c;
const size_t TREE_QUESTS = 0x20, TREE_QUEST_COUNT = 0x28;
const size_t QUEST_NAME = 0x18, QUEST_STATE = 0x3c, QUEST_PARENT = 0xb0, QUEST_PHASES = 0xe8, QUEST_PHASE_COUNT = 0xf0, PHASE_QUEST = 0x50;
const int SLOT_QUEST_LEVEL = 0x68 / 8, SLOT_PHASE_PLACE = 0x420 / 8, SYNC_IDLE = 1, KEEP_OTHER_QUESTS = 1;
const uint8_t PHASE_PLACE_PROLOGUE[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x83, 0x79, 0x50, 0x00};
const uint32_t MOST_TREES = 256, MOST_QUESTS = 10000, MOST_PHASES = 4096, LONGEST_NAME = 96;
const int DEEPEST = 200;
enum State { NOT_STARTED, ACTIVE, DONE };

inline const char* ENDINGS[] = {"Final_End_03_Rais_Tower", "WL_TheEnd"};
inline const char* STORY_NAMES[] = {"Harran story", "The Following story"};
const int STORIES = 2, SIDE = STORIES;

using ManagerFn = uintptr_t(__fastcall*)();
using GoFn = bool(__fastcall*)(uintptr_t manager, uintptr_t, uintptr_t phase, int mode, bool teleport, bool restore_health);
using PhasePlaceFn = bool(__fastcall*)(uintptr_t phase, uintptr_t spawn);
inline ManagerFn manager_fn = nullptr;
inline GoFn go_fn = nullptr;
inline PhasePlaceFn phase_place_original = nullptr;
inline uintptr_t vt_checkpoint = 0, starting_phase = 0, landing_phase = 0;

struct Quest { uintptr_t at = 0, parent = 0; std::string id, title; int state = 0, story = SIDE, depth = 0; };
struct Achievement { std::string name, about; bool done = false; };
struct Snapshot { bool read = false; std::vector<Quest> quests; std::vector<Achievement> achievements; };
struct Tally { int done = 0, all = 0; };
struct Family { const char* key; const char* name; };
struct Missing { const char* id; std::string name; };
struct Collected { std::string name; Tally tally; std::vector<Missing> missing; };

inline std::mutex mx;
inline Snapshot latest;

inline bool phase_place_hook(uintptr_t phase, uintptr_t spawn) {
    if (phase_place_original(phase, spawn)) return true;
    if (!phase || phase != starting_phase || game::rdv<uintptr_t>(landing_phase) != vt_checkpoint) return false;
    return ((PhasePlaceFn)cheats::slot(landing_phase, SLOT_PHASE_PLACE))(landing_phase, spawn);
}

inline bool locate(uintptr_t base) {
    auto hits = game::find_code(base, GO_CODE, 2);
    if (hits.size() != 1) return false;
    manager_fn = (ManagerFn)game::rip_target(hits[0], 1, CALL_LENGTH);
    go_fn = (GoFn)game::rip_target(hits[0] + GO_CALL, 1, CALL_LENGTH);
    vt_checkpoint = game::find_vtable(base, "CheckpointActionPhase@Quests");
    uintptr_t plain = game::find_vtable(base, "GoToPhase@Quests");
    if (!phase_place_original && vt_checkpoint && plain)
        phase_place_original = (PhasePlaceFn)game::detour(game::rdv<uintptr_t>(plain + SLOT_PHASE_PLACE * 8), PHASE_PLACE_PROLOGUE, sizeof PHASE_PLACE_PROLOGUE, (const void*)&phase_place_hook);
    return phase_place_original != nullptr;
}

inline std::string quest_id(uintptr_t quest) {
    auto name = game::rdv<visuals::TtlString<char>>(quest + QUEST_NAME);
    char id[LONGEST_NAME + 1] = {};
    if (!name.text || !name.size || name.size > LONGEST_NAME || !game::rd((uintptr_t)name.text, id, name.size)) return "";
    return id;
}

inline std::string readable(std::string id) {
    for (const char* lead : {"WL_", "Wl_", "Q_"})
        if (!id.compare(0, strlen(lead), lead)) id.erase(0, strlen(lead));
    std::string out;
    for (size_t i = 0; i < id.size(); i++) {
        unsigned char ch = id[i], was = i ? id[i - 1] : '_';
        bool word = (isupper(ch) && islower(was)) || (isdigit(ch) && isalpha(was));
        if (ch == '_') ch = ' ';
        if (word) out += ' ';
        if (ch != ' ' || (!out.empty() && out.back() != ' ')) out += (char)ch;
    }
    return out;
}

inline std::string quest_title(const std::string& id) {
    if (!visuals::texts_api.find) return "";
    std::string text = visuals::utf8(teleport::expanded_text(id + "_Name").c_str());
    for (char& ch : text)
        if ((unsigned char)ch < 32) ch = ' ';
    return text;
}

inline std::vector<Quest> read_quests(uintptr_t manager) {
    std::vector<Quest> all;
    std::map<uintptr_t, size_t> at;
    uintptr_t trees = game::rdv<uintptr_t>(manager + TREES);
    uint32_t tree_count = game::rdv<uint32_t>(manager + TREE_COUNT);
    if (!cheats::vt_quest || !trees || tree_count > MOST_TREES) return all;
    for (uint32_t t = 0; t < tree_count; t++) {
        uintptr_t tree = game::rdv<uintptr_t>(trees + t * 8), quests = tree ? game::rdv<uintptr_t>(tree + TREE_QUESTS) : 0;
        uint32_t count = tree ? game::rdv<uint32_t>(tree + TREE_QUEST_COUNT) : 0;
        if (!quests || count > MOST_QUESTS) continue;
        for (uint32_t i = 0; i < count; i++) {
            Quest q;
            q.at = game::rdv<uintptr_t>(quests + i * 8);
            if (!q.at || game::rdv<uintptr_t>(q.at) != cheats::vt_quest || at.count(q.at)) continue;
            q.id = quest_id(q.at);
            if (q.id.empty()) continue;
            q.parent = game::rdv<uintptr_t>(q.at + QUEST_PARENT), q.state = game::rdv<int>(q.at + QUEST_STATE);
            at[q.at] = all.size(), all.push_back(q);
        }
    }
    for (int story = 0; story < STORIES; story++) {
        auto end = std::find_if(all.begin(), all.end(), [&](const Quest& q) { return q.id == ENDINGS[story]; });
        std::vector<size_t> chain;
        for (uintptr_t q = end == all.end() ? 0 : end->at; q && at.count(q) && chain.size() < DEEPEST; q = all[at[q]].parent) chain.push_back(at[q]);
        for (size_t i = 0; i < chain.size(); i++) all[chain[i]].story = story, all[chain[i]].depth = (int)(chain.size() - i);
    }
    std::vector<Quest> shown;
    for (auto& q : all) {
        bool helper = !q.id.compare(0, 2, "__") || q.id == "game_root" || (q.id.size() > 5 && !q.id.compare(q.id.size() - 5, 5, "_Root"));
        if (helper) continue;
        q.title = quest_title(q.id);
        bool following = q.id.size() > 3 && !_strnicmp(q.id.c_str(), "WL_", 3);
        if (q.title.empty() && (q.story != SIDE || following)) q.title = readable(q.id);
        if (!q.title.empty()) shown.push_back(q);
    }
    std::stable_sort(shown.begin(), shown.end(), [](const Quest& a, const Quest& b) { return a.story != b.story ? a.story < b.story : a.depth < b.depth; });
    return shown;
}

inline std::vector<Achievement> read_achievements() {
    std::vector<Achievement> out;
    HMODULE steam = GetModuleHandleA("steam_api64.dll");
    if (!steam) return out;
    auto stats = (uintptr_t(__cdecl*)())GetProcAddress(steam, "SteamAPI_SteamUserStats_v012");
    auto count = (uint32_t(__cdecl*)(uintptr_t))GetProcAddress(steam, "SteamAPI_ISteamUserStats_GetNumAchievements");
    auto name_of = (const char*(__cdecl*)(uintptr_t, uint32_t))GetProcAddress(steam, "SteamAPI_ISteamUserStats_GetAchievementName");
    auto get = (bool(__cdecl*)(uintptr_t, const char*, bool*))GetProcAddress(steam, "SteamAPI_ISteamUserStats_GetAchievement");
    auto shown = (const char*(__cdecl*)(uintptr_t, const char*, const char*))GetProcAddress(steam, "SteamAPI_ISteamUserStats_GetAchievementDisplayAttribute");
    uintptr_t self = stats && count && name_of && get && shown ? stats() : 0;
    for (uint32_t i = 0, n = self ? count(self) : 0; i < n; i++) {
        const char* raw = name_of(self, i);
        std::string id = raw ? raw : "";
        Achievement a;
        if (id.empty() || !get(self, id.c_str(), &a.done)) continue;
        auto text = [&](const char* key) { const char* s = shown(self, id.c_str(), key); return std::string(s ? s : ""); };
        a.name = text("name"), a.about = text("desc");
        if (a.name.empty()) a.name = id;
        out.push_back(a);
    }
    return out;
}

inline void refresh() {
    Snapshot s;
    if (manager_fn && cheats::alive(cheats::player)) s.quests = read_quests(manager_fn());
    s.achievements = read_achievements(), s.read = true;
    std::lock_guard<std::mutex> l(mx);
    latest = std::move(s);
}

inline Tally quest_tally(const std::vector<Quest>& quests, int story) {
    Tally t;
    for (auto& q : quests)
        if (q.story == story) t.all++, t.done += q.state == DONE;
    return t;
}

inline const Family FAMILIES[] = {
    {"Collectable_Zombiestatue_", "Zombie statuettes"}, {"Collectable_Flag_", "Flags"}, {"Collectable_BattleJournal_", "Battle journals"},
    {"Collectable_VoiceMail_", "Voice mails"}, {"Collectable_Note_", "Notes"}, {"ZZZZ_Collectable_Following_Flag_", "The Following flags"},
    {"ZZZZ_Collectable_Wasteland_Cartrophy_", "The Following car trophies"}, {"ZZZZ_Collectable_Mask_", "The Following masks"},
    {"ZZZZ_Collectable_CommunityLetter_", "The Following letters"}, {"ZZZZ_Collectable_Note_", "The Following notes"}};

inline std::vector<Collected> collected(const std::set<std::string>& have) {
    std::vector<Collected> out;
    for (auto& f : FAMILIES) {
        Collected c{f.name, {}, {}};
        for (auto& item : ITEMS) {
            if (strncmp(item.id, f.key, strlen(f.key))) continue;
            c.tally.all++;
            if (have.count(item.id)) c.tally.done++;
            else c.missing.push_back({item.id, *item.name ? item.name : readable(item.id + strlen(f.key))});
        }
        out.push_back(c);
    }
    return out;
}

inline const std::vector<const ItemPlace*>& places_of(const std::string& id) {
    static const auto all = [] {
        std::map<std::string, std::vector<const ItemPlace*>> by_id;
        for (auto& p : PLACES) by_id[p.id].push_back(&p);
        return by_id;
    }();
    static const std::vector<const ItemPlace*> none;
    auto found = all.find(id);
    return found == all.end() ? none : found->second;
}

inline const ItemPlace* nearest_place(const std::string& id, const std::string& level, cheats::Vec3 me) {
    const ItemPlace* best = nullptr;
    float closest = INFINITY;
    for (auto* p : places_of(id)) {
        float d = cheats::distance(me, {p->x, p->y, p->z});
        if (p->level == level && d < closest) best = p, closest = d;
    }
    return best;
}

inline std::string level_title(const std::string& level) {
    std::string out = level == "wasteland" ? "countryside" : level;
    for (size_t i = 0; i < out.size(); i++) {
        if (out[i] == '_') out[i] = ' ';
        if (!i || out[i - 1] == ' ') out[i] = (char)toupper((unsigned char)out[i]);
    }
    return out;
}

inline int copy_saves(const std::filesystem::path& from, const std::filesystem::path& to) {
    std::error_code failed;
    int copied = 0;
    std::filesystem::directory_iterator files(from, failed);
    if (failed) return 0;
    std::filesystem::create_directories(to, failed);
    for (auto& f : files) {
        if (f.path().extension() != L".sav") continue;
        std::filesystem::copy_file(f.path(), to / f.path().filename(), std::filesystem::copy_options::overwrite_existing, failed);
        if (failed) return 0;
        copied++;
    }
    return copied;
}

inline std::filesystem::path save_folder() {
    HMODULE steam = GetModuleHandleA("steam_api64.dll");
    auto user = steam ? (uintptr_t(__cdecl*)())GetProcAddress(steam, "SteamAPI_SteamUser_v023") : nullptr;
    auto folder = steam ? (bool(__cdecl*)(uintptr_t, char*, int))GetProcAddress(steam, "SteamAPI_ISteamUser_GetUserDataFolder") : nullptr;
    uintptr_t self = user && folder ? user() : 0;
    char path[1024] = "";
    if (!self || !folder(self, path, sizeof path)) return {};
    return std::filesystem::path(visuals::wide(path)).parent_path() / L"remote" / L"out" / L"save";
}

inline bool back_up_saves() {
    wchar_t exe[MAX_PATH] = L"";
    char stamp[32] = "";
    time_t t = time(nullptr);
    if (!GetModuleFileNameW(nullptr, exe, MAX_PATH) || !strftime(stamp, sizeof stamp, "%Y-%m-%d %H-%M-%S", localtime(&t))) return false;
    auto from = save_folder();
    return !from.empty() && copy_saves(from, std::filesystem::path(exe).parent_path() / L"fatrainer_saves" / stamp) > 0;
}

inline std::vector<uintptr_t> phases_of(uintptr_t quest) {
    std::vector<uintptr_t> all;
    uintptr_t phases = quest ? game::rdv<uintptr_t>(quest + QUEST_PHASES) : 0;
    uint32_t count = phases ? game::rdv<uint32_t>(quest + QUEST_PHASE_COUNT) : 0;
    if (count > MOST_PHASES) return all;
    for (uint32_t i = 0; i < count; i++) {
        uintptr_t phase = game::rdv<uintptr_t>(phases + i * 8);
        if (phase && game::rdv<uintptr_t>(phase + PHASE_QUEST) == quest) all.push_back(phase);
    }
    return all;
}

inline int quest_level(uintptr_t quest) {
    auto level = (int(__fastcall*)(uintptr_t))cheats::slot(quest, SLOT_QUEST_LEVEL);
    return cheats::in_game_module((uintptr_t)level) ? level(quest) : -1;
}

inline uintptr_t checkpoint_of(uintptr_t quest, bool last) {
    uintptr_t found = 0;
    for (uintptr_t phase : phases_of(quest))
        if (game::rdv<uintptr_t>(phase) == vt_checkpoint && (last || !found)) found = phase;
    return found;
}

template <class LevelOf> uintptr_t landing_for(uintptr_t quest, const std::vector<Quest>& quests, LevelOf level_of) {
    int level = level_of(quest);
    uintptr_t before = game::rdv<uintptr_t>(quest + QUEST_PARENT), own = checkpoint_of(quest, false);
    for (int depth = 0; before && game::rdv<uintptr_t>(before) == cheats::vt_quest && depth < DEEPEST; depth++) {
        uintptr_t end = level_of(before) == level ? checkpoint_of(before, true) : 0;
        if (end) return end;
        if (own) return own;
        before = game::rdv<uintptr_t>(before + QUEST_PARENT);
    }
    if (own) return own;
    for (auto& q : quests)
        if (level_of(q.at) == level)
            if (uintptr_t any = checkpoint_of(q.at, false)) return any;
    return 0;
}

inline std::string go_to_mission(const std::string& id) {
    if (!manager_fn || !go_fn || !phase_place_original || !cheats::alive(cheats::player)) return "Load into your game first";
    lobby::refresh_can_change();
    if (!lobby::can_change) return "Only the host can go to a mission";
    uintptr_t manager = manager_fn(), sync = game::rdv<uintptr_t>(manager + SYNC);
    auto quests = read_quests(manager);
    auto q = std::find_if(quests.begin(), quests.end(), [&](const Quest& o) { return o.id == id; });
    auto phases = q == quests.end() ? std::vector<uintptr_t>() : phases_of(q->at);
    if (phases.empty() || !sync) return "This mission cannot be started";
    if (game::rdv<int>(sync + SYNC_STATE) != SYNC_IDLE) return "The game is busy with another mission, try again";
    uintptr_t landing = landing_for(q->at, quests, quest_level);
    int level = quest_level(q->at);
    if (!landing && level != game::rdv<int>(manager + LEVEL)) return "Travel to the map of this mission first";
    if (!back_up_saves()) return "Your save could not be backed up, nothing was changed";
    starting_phase = phases[0], landing_phase = landing;
    if (!go_fn(manager, 0, phases[0], KEEP_OTHER_QUESTS, true, true)) return "The game refused to start this mission";
    cheats::logf_hook("missions: going to %s, state %d, map %d from %d, landing %s", id.c_str(), q->state, level, game::rdv<int>(manager + LEVEL),
        landing ? quest_id(game::rdv<uintptr_t>(landing + PHASE_QUEST)).c_str() : "none");
    return "Going to " + q->title;
}

}
