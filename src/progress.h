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
const int GO_CALL = 27, CALL_LENGTH = 5, TRACK_REASON = 57, TRACK_CALL = 67, LEA_LENGTH = 7;
const size_t TREES = 0x38, TREE_COUNT = 0x40, LEVEL = 0xb0, SYNC = 0xe0, SYNC_STATE = 0x4c;
const size_t TREE_QUESTS = 0x20, TREE_QUEST_COUNT = 0x28;
const size_t QUEST_NAME = 0x18, QUEST_STATE = 0x3c, QUEST_PARENT = 0xb0, QUEST_PHASES = 0xe8, QUEST_PHASE_COUNT = 0xf0, PHASE_QUEST = 0x50, PHASE_OBJECTIVE = 0x80;
const int SLOT_QUEST_LEVEL = 0x68 / 8, SLOT_PHASE_PLACE = 0x420 / 8, SYNC_IDLE = 1, KEEP_OTHER_QUESTS = 1;
const uint8_t PHASE_PLACE_PROLOGUE[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x83, 0x79, 0x50, 0x00};
const uint32_t MOST_TREES = 256, MOST_QUESTS = 10000, MOST_PHASES = 4096, LONGEST_NAME = 96;
const int DEEPEST = 200;
const size_t COLLECTED_LIST = 0x40, COLLECTABLE_ITEM = 0x330;
const int SLOT_TAKE = 0x460 / 8;
enum State { NOT_STARTED, ACTIVE, DONE };

inline const char* ENDINGS[] = {"Final_End_03_Rais_Tower", "WL_TheEnd"};
inline const char* STORY_NAMES[] = {"Harran story", "The Following story"};
const int STORIES = 2, SIDE = STORIES;

using ManagerFn = uintptr_t(__fastcall*)();
using GoFn = bool(__fastcall*)(uintptr_t manager, uintptr_t, uintptr_t phase, int mode, bool teleport, bool restore_health);
using TrackFn = void(__fastcall*)(uintptr_t goals, uintptr_t quest, const char* reason);
using PhasePlaceFn = bool(__fastcall*)(uintptr_t phase, uintptr_t spawn);
inline ManagerFn manager_fn = nullptr;
inline GoFn go_fn = nullptr;
inline TrackFn track_fn = nullptr;
inline const char* track_reason = nullptr;
inline PhasePlaceFn phase_place_original = nullptr;
inline uintptr_t vt_checkpoint = 0, vt_challenge = 0, starting_phase = 0, landing_phase = 0, vt_collectable = 0;
inline bool landed_elsewhere = false;

struct Quest { uintptr_t at = 0, parent = 0; std::string id, title; int state = 0, story = SIDE, depth = 0; };
struct Achievement { std::string name, about; bool done = false; };
struct Snapshot { bool read = false; std::vector<Quest> quests; std::vector<Achievement> achievements; std::set<std::string> collected; };
struct Tally { int done = 0, all = 0; };
enum Where { ANYWHERE, PLACED_IN_HARRAN, PLACED_IN_THE_FOLLOWING };
struct Family { const char* key; const char* name; const char* one; Where where; };
struct Missing { const char* id; std::string name; };
struct Collected { std::string name; Tally tally; std::vector<Missing> missing; };

inline std::mutex mx;
inline Snapshot latest;

inline bool phase_place_hook(uintptr_t phase, uintptr_t spawn) {
    if (phase_place_original(phase, spawn)) return true;
    if (!phase || phase != starting_phase || game::rdv<uintptr_t>(landing_phase) != vt_checkpoint) return false;
    if (!((PhasePlaceFn)cheats::slot(landing_phase, SLOT_PHASE_PLACE))(landing_phase, spawn)) return false;
    landed_elsewhere = game::rdv<uintptr_t>(landing_phase + PHASE_QUEST) != game::rdv<uintptr_t>(phase + PHASE_QUEST);
    return true;
}

inline bool locate(uintptr_t base) {
    auto hits = game::find_code(base, GO_CODE, 2);
    if (hits.size() != 1) return false;
    manager_fn = (ManagerFn)game::rip_target(hits[0], 1, CALL_LENGTH);
    go_fn = (GoFn)game::rip_target(hits[0] + GO_CALL, 1, CALL_LENGTH);
    if (game::rdv<uint8_t>(hits[0] + TRACK_CALL) == 0xE8) {
        track_reason = (const char*)game::rip_target(hits[0] + TRACK_REASON, 3, LEA_LENGTH);
        track_fn = (TrackFn)game::rip_target(hits[0] + TRACK_CALL, 1, CALL_LENGTH);
    }
    vt_checkpoint = game::find_vtable(base, "CheckpointActionPhase@Quests");
    vt_challenge = game::find_vtable(base, "TakeChallengePhase@Quests");
    vt_collectable = game::find_vtable(base, "CollectableObject");
    uintptr_t plain = game::find_vtable(base, "GoToPhase@Quests");
    if (!phase_place_original && vt_checkpoint && plain)
        phase_place_original = (PhasePlaceFn)game::detour(game::rdv<uintptr_t>(plain + SLOT_PHASE_PLACE * 8), PHASE_PLACE_PROLOGUE, sizeof PHASE_PLACE_PROLOGUE, (const void*)&phase_place_hook);
    return phase_place_original && track_fn;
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

inline std::vector<Quest> all_quests(uintptr_t manager) {
    std::vector<Quest> all;
    std::set<uintptr_t> known;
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
            if (!q.at || game::rdv<uintptr_t>(q.at) != cheats::vt_quest || !known.insert(q.at).second) continue;
            q.id = quest_id(q.at);
            if (q.id.empty()) continue;
            q.parent = game::rdv<uintptr_t>(q.at + QUEST_PARENT), q.state = game::rdv<int>(q.at + QUEST_STATE);
            all.push_back(q);
        }
    }
    return all;
}

inline std::vector<Quest> read_quests(uintptr_t manager) {
    std::vector<Quest> all = all_quests(manager);
    std::map<uintptr_t, size_t> at;
    for (size_t i = 0; i < all.size(); i++) at[all[i].at] = i;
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

inline Tally quest_tally(const std::vector<Quest>& quests, int story) {
    Tally t;
    for (auto& q : quests)
        if (q.story == story) t.all++, t.done += q.state == DONE;
    return t;
}

inline const Family FAMILIES[] = {
    {"Craftplan_", "Blueprints", "Blueprint", PLACED_IN_HARRAN}, {"Craftplan_", "The Following blueprints", "Blueprint", PLACED_IN_THE_FOLLOWING},
    {"Collectable_Zombiestatue_", "Zombie statuettes", "Statuette", ANYWHERE}, {"Collectable_Flag_", "Flags (agility points)", "Flag", ANYWHERE},
    {"Collectable_BattleJournal_", "Battle journals", "Journal", ANYWHERE}, {"Collectable_VoiceMail_", "Voice mails", "Voice mail", ANYWHERE},
    {"Collectable_Note_Hellraid_", "Hellraid notes", "Note", ANYWHERE}, {"Collectable_Note_", "Notes", "Note", ANYWHERE},
    {"ZZZZ_Collectable_Following_Flag_", "The Following flags (agility points)", "Flag", ANYWHERE},
    {"_CollectableOutfit_", "The Following outfits", "Outfit", PLACED_IN_THE_FOLLOWING}, {"_Collectable_Livery_", "The Following paint jobs", "Paint job", PLACED_IN_THE_FOLLOWING},
    {"_Collectable_Decoration_", "The Following buggy decorations", "Decoration", PLACED_IN_THE_FOLLOWING},
    {"ZZZZ_Collectable_Wasteland_Cartrophy_", "The Following car trophies", "Car trophy", ANYWHERE}, {"ZZZZ_Collectable_Mask_", "The Following masks", "Mask", ANYWHERE},
    {"ZZZZ_Collectable_CommunityLetter_", "The Following letters", "Letter", ANYWHERE}, {"ZZZZ_Collectable_Note_", "The Following notes", "Note", ANYWHERE}};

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

inline bool in_family(const char* id, const Family& f) {
    if (f.where == ANYWHERE) return !strncmp(id, f.key, strlen(f.key));
    if (!strstr(id, f.key)) return false;
    auto& places = places_of(id);
    return !places.empty() && !strcmp(places[0]->level, "wasteland") == (f.where == PLACED_IN_THE_FOLLOWING);
}

inline std::vector<Collected> collected(const std::set<std::string>& have) {
    static const auto members = [] {
        std::vector<std::vector<const ItemInfo*>> all(std::size(FAMILIES));
        for (auto& item : ITEMS)
            for (size_t f = 0; f < all.size(); f++)
                if (in_family(item.id, FAMILIES[f])) {
                    all[f].push_back(&item);
                    break;
                }
        return all;
    }();
    std::vector<Collected> out;
    for (size_t f = 0; f < members.size(); f++) {
        Collected c{FAMILIES[f].name, {}, {}};
        for (auto* item : members[f]) {
            c.tally.all++;
            if (have.count(item->id)) c.tally.done++;
            else c.missing.push_back({item->id, *item->name ? item->name : FAMILIES[f].one + (" " + readable(strstr(item->id, FAMILIES[f].key) + strlen(FAMILIES[f].key)))});
        }
        out.push_back(c);
    }
    return out;
}

const uint32_t MOST_COLLECTED = 4096;

inline const char* item_of(uint32_t number) {
    static const auto by_number = [] {
        std::map<uint32_t, const char*> all;
        for (auto& item : ITEMS) all[item.number] = item.id;
        return all;
    }();
    auto found = by_number.find(number);
    return found == by_number.end() ? nullptr : found->second;
}

inline std::set<std::string> collected_ids() {
    std::set<std::string> have;
    if (!cheats::alive(cheats::player)) return have;
    for (uintptr_t inv : game::owned_inventories({cheats::player})) {
        if (game::rdv<uintptr_t>(inv) != game::g.vt_inv[game::N_INV_CLASSES - 1]) continue;
        auto list = game::rdv<cheats::EngineVector>(inv + COLLECTED_LIST);
        if (!list.data || !list.size || list.size > MOST_COLLECTED) continue;
        std::vector<uint64_t> all(list.size);
        if (!game::rd((uintptr_t)list.data, all.data(), all.size() * sizeof(uint64_t))) continue;
        for (uint64_t entry : all)
            if (auto* id = item_of((uint32_t)entry)) have.insert(id);
    }
    return have;
}

inline void refresh() {
    Snapshot s;
    if (manager_fn && cheats::alive(cheats::player)) s.quests = read_quests(manager_fn());
    s.collected = collected_ids(), s.achievements = read_achievements(), s.read = true;
    std::lock_guard<std::mutex> l(mx);
    latest = std::move(s);
}

inline std::vector<uintptr_t> collectables_here() {
    static cheats::EngineVector found{};
    const float WHOLE_MAP = 20000;
    std::vector<uintptr_t> out;
    cheats::Vec3 me = cheats::player_position();
    uintptr_t level = cheats::current_level();
    found.size = 0;
    if (!vt_collectable || !level || !std::isfinite(me.x) || !cheats::find_in_radius || !cheats::find_in_radius(level, &found, &me, WHOLE_MAP, 0, false, nullptr)) return out;
    for (uint32_t i = 0; i < found.size && found.data; i++) {
        uintptr_t vt = game::rdv<uintptr_t>(found.data[i]), locator = vt ? game::rdv<uintptr_t>(vt - 8) : 0;
        uintptr_t whole = locator ? found.data[i] - game::rdv<uint32_t>(locator + 4) : 0;
        if (whole && game::rdv<uintptr_t>(whole) == vt_collectable) out.push_back(whole);
    }
    return out;
}

inline bool take(uintptr_t object) {
    auto fn = (bool(__fastcall*)(uintptr_t, uintptr_t, uintptr_t*))cheats::slot(object, SLOT_TAKE);
    uintptr_t by[4] = {cheats::player};
    return cheats::in_game_module((uintptr_t)fn) && fn(object, 0, by);
}

inline std::atomic<bool> collecting{false};
inline int collected_now = 0;

inline void collect_next() {
    std::lock_guard<std::mutex> l(game::mx);
    if (!collecting || !cheats::alive(cheats::player)) return void(collecting = false);
    auto have = collected_ids();
    static std::set<uintptr_t> tried;
    if (!collected_now) tried.clear();
    for (uintptr_t object : collectables_here()) {
        const char* id = item_of(game::rdv<uint32_t>(object + COLLECTABLE_ITEM));
        if (!id || have.count(id) || !tried.insert(object).second) continue;
        bool took = take(object);
        cheats::logf_hook("collect: %s %s", id, took ? "taken" : "refused");
        if (took) return void(collected_now++);
    }
    collecting = false;
    toast(collected_now ? "Collected " + std::to_string(collected_now) : "Nothing left to collect on this map");
    refresh();
}

inline void auto_collect() {
    const DWORD EVERY_MS = 100;
    static DWORD last = 0;
    if (!collecting || GetTickCount() - last < EVERY_MS) return;
    last = GetTickCount();
    on_game_thread(collect_next);
}

inline void collect_all() { collected_now = 0, collecting = true; }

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

inline uintptr_t opening_phase(uintptr_t quest, const std::vector<Quest>& quests) {
    auto listed = [](uintptr_t q) {
        for (uintptr_t phase : phases_of(q))
            if (game::rdv<uintptr_t>(phase + PHASE_OBJECTIVE)) return phase;
        return (uintptr_t)0;
    };
    if (uintptr_t own = listed(quest)) return own;
    auto phases = phases_of(quest);
    for (uintptr_t phase : phases)
        if (vt_challenge && game::rdv<uintptr_t>(phase) == vt_challenge) return phase;
    for (auto& q : quests)
        if (q.parent == quest)
            if (uintptr_t next = listed(q.at)) return next;
    return phases.empty() ? 0 : phases[0];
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

inline const ItemPlace* challenge_start(const std::string& id) {
    for (auto& p : CHALLENGE_STARTS)
        if (id == p.id) return &p;
    return nullptr;
}

struct Arrival { std::string id; int level = 0; DWORD since = 0, checked = 0; bool left = false, tracked = false; };
inline Arrival arrival;
const DWORD ARRIVAL_CHECK_MS = 1000, ARRIVAL_SETTLE_MS = 5000, ARRIVAL_GIVE_UP_MS = 180000, MARKER_WAIT_MS = 60000;
const float CLOSE_ENOUGH = 40;

inline void follow_arrival(DWORD now) {
    if (arrival.id.empty() || now - arrival.checked < ARRIVAL_CHECK_MS) return;
    arrival.checked = now;
    if (now - arrival.since > ARRIVAL_GIVE_UP_MS) return void(arrival = {});
    uintptr_t manager = manager_fn();
    bool idle = game::rdv<int>(game::rdv<uintptr_t>(manager + SYNC) + SYNC_STATE) == SYNC_IDLE;
    bool there = idle && cheats::alive(cheats::player) && game::rdv<int>(manager + LEVEL) == arrival.level;
    if (!there) return void(arrival.left = true);
    if (!arrival.left && now - arrival.since < ARRIVAL_SETTLE_MS) return;
    if (!arrival.tracked) {
        auto quests = all_quests(manager);
        auto q = std::find_if(quests.begin(), quests.end(), [](const Quest& o) { return o.id == arrival.id; });
        if (auto* start = challenge_start(arrival.id); start && q != quests.end() && q->state == ACTIVE) {
            cheats::Vec3 at{start->x, start->y, start->z};
            teleport::land(at, true), cheats::teleport(at);
            cheats::logf_hook("missions: at the start of %s", arrival.id.c_str());
            return void(arrival = {});
        }
        uintptr_t game_di = game::rdv<uintptr_t>(cheats::profile_root), goals = game_di ? game::rdv<uintptr_t>(game_di + teleport::GOAL_MANAGER) : 0;
        if (q == quests.end() || q->state != ACTIVE || !goals) return;
        track_fn(goals, q->at, track_reason);
        cheats::logf_hook("missions: tracking %s, landed elsewhere %d", arrival.id.c_str(), landed_elsewhere);
        arrival.tracked = true, arrival.since = now - ARRIVAL_GIVE_UP_MS + MARKER_WAIT_MS;
        return;
    }
    cheats::Vec3 at, me = cheats::player_position();
    if (landed_elsewhere && !teleport::tracked_location(me, at)) return;
    if (landed_elsewhere && cheats::distance(me, at) > CLOSE_ENOUGH) teleport::land(at, true), cheats::teleport(at);
    arrival = {};
}

inline std::string go_to_mission(const std::string& id) {
    if (!manager_fn || !go_fn || !phase_place_original || !cheats::alive(cheats::player)) return "Load into your game first";
    lobby::refresh_can_change();
    if (!lobby::can_change) return "Only the host can go to a mission";
    uintptr_t manager = manager_fn(), sync = game::rdv<uintptr_t>(manager + SYNC);
    auto quests = read_quests(manager);
    auto q = std::find_if(quests.begin(), quests.end(), [&](const Quest& o) { return o.id == id; });
    uintptr_t opening = q == quests.end() ? 0 : opening_phase(q->at, all_quests(manager)), started = opening ? game::rdv<uintptr_t>(opening + PHASE_QUEST) : 0;
    if (!started || !sync) return "This mission cannot be started";
    if (game::rdv<int>(sync + SYNC_STATE) != SYNC_IDLE) return "The game is busy with another mission, try again";
    uintptr_t landing = landing_for(started, quests, quest_level);
    int level = quest_level(started);
    if (!landing && level != game::rdv<int>(manager + LEVEL)) return "Travel to the map of this mission first";
    if (!back_up_saves()) return "Your save could not be backed up, nothing was changed";
    starting_phase = opening, landing_phase = landing, landed_elsewhere = false;
    if (!go_fn(manager, 0, opening, KEEP_OTHER_QUESTS, true, true)) return "The game refused to start this mission";
    arrival = {quest_id(started), level, GetTickCount()};
    cheats::logf_hook("missions: going to %s through %s of %s, state %d, map %d from %d, landing %s", id.c_str(), game::class_name(opening).c_str(), arrival.id.c_str(), q->state, level, game::rdv<int>(manager + LEVEL),
        landing ? quest_id(game::rdv<uintptr_t>(landing + PHASE_QUEST)).c_str() : "none");
    return "Going to " + q->title;
}

}
