#pragma once
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>
#include <mutex>
#include <string>
#include "game.h"

namespace announce {
struct Peer { std::string version, edition; };

const char* const PREFIX = "FTR1|";
const size_t WIRE_MAX = 48, VERSION_MAX = 16;

inline std::string encode(const char* version, const char* edition) { return std::string(PREFIX) + version + "|" + edition; }

inline bool decode(const std::string& wire, Peer& out) {
    size_t prefix = strlen(PREFIX);
    if (wire.size() > WIRE_MAX || wire.compare(0, prefix, PREFIX)) return false;
    size_t bar = wire.find('|', prefix);
    if (bar == std::string::npos) return false;
    std::string version = wire.substr(prefix, bar - prefix), edition = wire.substr(bar + 1);
    if (version.empty() || version.size() > VERSION_MAX) return false;
    for (char c : version)
        if (!(c >= '0' && c <= '9') && c != '.' && c != 'b' && c != ' ') return false;
    if (edition != "Fatum" && edition != "Visuals") return false;
    out = {version, edition};
    return true;
}

inline std::string badge(const Peer& p) { return "FaTrainer " + p.version + " \xC2\xB7 " + p.edition + " Version"; }
const char* const KEY = "fatrainer";
const char* const EOS_DLL = "EOSSDK-Win64-Shipping.dll";
const DWORD RESEND_MS = 30000, TICK_MS = 2000;
inline DWORD quiet_ms = 15000;
const int MAX_MEMBERS = 16;
struct Member { void* user; bool owner, you, fatrainer; Peer peer; std::string id; };

struct LobbyIdOptions { int32_t api; const char* lobby; void* user; };
struct ModificationOptions { int32_t api; void* user; const char* lobby; };
struct AttributeData { int32_t api; const char* key; union { int64_t i; double d; int32_t b; const char* text; } value; int32_t type; };
struct AddMemberAttributeOptions { int32_t api; const AttributeData* attribute; int32_t visibility; };
struct UpdateLobbyOptions { int32_t api; void* modification; };
struct MemberCountOptions { int32_t api; };
struct MemberByIndexOptions { int32_t api; uint32_t index; };
struct CopyMemberAttributeOptions { int32_t api; void* target; const char* key; };
struct Attribute { int32_t api; AttributeData* data; int32_t visibility; };
struct OwnerOptions { int32_t api; };
const int32_t TYPE_STRING = 3, VISIBILITY_PUBLIC = 0, EOS_SUCCESS = 0, USER_ID_SIZE = 33;

struct JoinResult { int32_t code; void* client; const char* lobby; };
using JoinDone = void (*)(const JoinResult*);
struct PeerNoticeOptions { int32_t api; void* user; const void* socket; };
struct PeerClosed { void* client; void* user; void* peer; const void* socket; int32_t reason; };
struct PeerConnected { void* client; void* user; void* peer; const void* socket; int32_t again, network; };

struct Eos {
    void (*join_lobby)(void*, const void*, void*, JoinDone) = nullptr;
    const char* (*result_text)(int32_t) = nullptr;
    void* (*peers_of)(void*) = nullptr;
    uint64_t (*on_closed)(void*, const PeerNoticeOptions*, void*, void (*)(const PeerClosed*)) = nullptr;
    uint64_t (*on_connected)(void*, const PeerNoticeOptions*, void*, void (*)(const PeerConnected*)) = nullptr;
    int (*copy_details)(void*, const LobbyIdOptions*, void**) = nullptr;
    int (*update_modification)(void*, const ModificationOptions*, void**) = nullptr;
    void (*platform_tick)(void*) = nullptr;
    int (*add_member_attribute)(void*, const AddMemberAttributeOptions*) = nullptr;
    void (*update_lobby)(void*, const UpdateLobbyOptions*, void*, void (*)(const void*)) = nullptr;
    void (*modification_release)(void*) = nullptr;
    uint32_t (*member_count)(void*, const MemberCountOptions*) = nullptr;
    void* (*member_by_index)(void*, const MemberByIndexOptions*) = nullptr;
    int (*copy_member_attribute)(void*, const CopyMemberAttributeOptions*, Attribute**) = nullptr;
    void (*attribute_release)(Attribute*) = nullptr;
    void (*details_release)(void*) = nullptr;
    void* (*owner)(void*, const OwnerOptions*) = nullptr;
    int (*user_id_text)(void*, char*, int32_t*) = nullptr;
};
inline Eos eos;

inline std::mutex lobby_mx;
inline void* lobby_interface = nullptr;
inline void* local_user = nullptr;
const size_t MAX_LOBBIES = 8;
inline std::vector<std::string> lobbies;
inline std::string wire_out;
inline std::vector<Member> lobby_members;
inline void (*log_line)(const char*, ...) = nullptr;

inline void remember(void* iface, const char* lobby, void* user) {
    if (!iface || !lobby || !user) return;
    std::lock_guard<std::mutex> l(lobby_mx);
    lobby_interface = iface, local_user = user;
    if (std::find(lobbies.begin(), lobbies.end(), lobby) != lobbies.end()) return;
    lobbies.push_back(lobby);
    if (lobbies.size() > MAX_LOBBIES) lobbies.erase(lobbies.begin());
    if (log_line) log_line("announce: in an EOS lobby, %zu known", lobbies.size());
}

inline std::string clock_text() {
    SYSTEMTIME t;
    GetLocalTime(&t);
    char b[16];
    snprintf(b, sizeof b, "%02d:%02d:%02d", t.wHour, t.wMinute, t.wSecond);
    return b;
}

inline const char* close_reason(int32_t reason) {
    static const char* const REASONS[] = {"unknown", "closed by this game", "closed by the other player", "timed out", "too many connections", "invalid message",
                                          "invalid data", "connection failed", "connection lost", "could not agree on a route", "unexpected error", "ignored"};
    return reason >= 0 && reason < (int32_t)std::size(REASONS) ? REASONS[reason] : "unknown";
}

inline const char* route_name(int32_t network) { return network == 1 ? "directly" : network == 2 ? "through a relay" : "with no route"; }

inline void peer_closed(const PeerClosed* c) {
    if (c && log_line) log_line("join: %s connection to a player ended, %s (%d)", clock_text().c_str(), close_reason(c->reason), c->reason);
}

inline void peer_connected(const PeerConnected* c) {
    if (c && log_line) log_line("join: %s connected to a player %s", clock_text().c_str(), route_name(c->network));
}

struct Joining { void* client; JoinDone done; };

inline void join_done(const JoinResult* r) {
    auto* j = (Joining*)r->client;
    if (log_line) log_line("join: %s lobby answered %s (%d)", clock_text().c_str(), eos.result_text ? eos.result_text(r->code) : "", r->code);
    JoinResult theirs = *r;
    theirs.client = j->client;
    if (j->done) j->done(&theirs);
}

inline void join_lobby_hook(void* iface, const void* options, void* client, JoinDone done) {
    if (log_line) log_line("join: %s asking a lobby", clock_text().c_str());
    eos.join_lobby(iface, options, new Joining{client, done}, &join_done);
}

inline void watch_peers(void* platform) {
    static bool watching = false;
    void* user;
    {
        std::lock_guard<std::mutex> l(lobby_mx);
        user = local_user;
    }
    if (watching || !user || !eos.peers_of || !eos.on_closed || !eos.on_connected) return;
    void* peers = eos.peers_of(platform);
    if (!peers) return;
    watching = true;
    PeerNoticeOptions o{1, user, nullptr};
    uint64_t closed = eos.on_closed(peers, &o, nullptr, &peer_closed), connected = eos.on_connected(peers, &o, nullptr, &peer_connected);
    if (log_line) log_line("join: watching connections: %s", closed && connected ? "ok" : "refused");
}

inline int copy_details_hook(void* iface, const LobbyIdOptions* o, void** out) {
    if (o) remember(iface, o->lobby, o->user);
    return eos.copy_details(iface, o, out);
}

inline int update_modification_hook(void* iface, const ModificationOptions* o, void** out) {
    if (o) remember(iface, o->lobby, o->user);
    return eos.update_modification(iface, o, out);
}

inline void update_done(const void*) {}

inline bool send_to(void* iface, void* user, const std::string& lobby, const std::string& wire) {
    ModificationOptions mo{1, user, lobby.c_str()};
    void* modification = nullptr;
    if (eos.update_modification(iface, &mo, &modification) != EOS_SUCCESS || !modification) return false;
    AttributeData data{1, KEY, {}, TYPE_STRING};
    data.value.text = wire.c_str();
    AddMemberAttributeOptions ao{1, &data, VISIBILITY_PUBLIC};
    if (eos.add_member_attribute(modification, &ao) == EOS_SUCCESS) {
        UpdateLobbyOptions uo{1, modification};
        eos.update_lobby(iface, &uo, nullptr, &update_done);
    }
    eos.modification_release(modification);
    return true;
}

inline bool read_members(void* iface, void* user, const std::string& lobby, std::vector<Member>& out) {
    LobbyIdOptions co{1, lobby.c_str(), user};
    void* details = nullptr;
    if (eos.copy_details(iface, &co, &details) != EOS_SUCCESS || !details) return false;
    MemberCountOptions mc{1};
    OwnerOptions oo{1};
    void* owner = eos.owner(details, &oo);
    uint32_t n = eos.member_count(details, &mc);
    for (uint32_t i = 0; i < n && i < MAX_MEMBERS; i++) {
        MemberByIndexOptions mi{1, i};
        Member m{};
        m.user = eos.member_by_index(details, &mi);
        m.owner = m.user && m.user == owner, m.you = m.user == user;
        char id[USER_ID_SIZE] = "";
        int32_t size = sizeof id;
        if (m.user && eos.user_id_text && eos.user_id_text(m.user, id, &size) == EOS_SUCCESS) m.id = id;
        CopyMemberAttributeOptions ca{1, m.user, KEY};
        Attribute* a = nullptr;
        if (m.user && eos.copy_member_attribute(details, &ca, &a) == EOS_SUCCESS && a) {
            if (a->data && a->data->type == TYPE_STRING && a->data->value.text) m.fatrainer = decode(a->data->value.text, m.peer);
            eos.attribute_release(a);
        }
        out.push_back(m);
    }
    eos.details_release(details);
    return true;
}

inline void merge_members(std::vector<Member>& all, const std::vector<Member>& more) {
    for (auto& m : more) {
        auto same = std::find_if(all.begin(), all.end(), [&](const Member& a) { return a.user == m.user; });
        if (same == all.end()) all.push_back(m);
        else if (m.fatrainer && !same->fatrainer) same->fatrainer = true, same->peer = m.peer;
    }
}

inline void send_and_read() {
    void* iface;
    void* user;
    std::vector<std::string> known;
    std::string wire;
    {
        std::lock_guard<std::mutex> l(lobby_mx);
        iface = lobby_interface, user = local_user, known = lobbies, wire = wire_out;
    }
    if (!iface || known.empty() || wire.empty()) return;
    static std::map<std::string, DWORD> sent;
    std::vector<Member> all;
    std::vector<std::string> left;
    for (auto lobby = known.rbegin(); lobby != known.rend(); ++lobby) {
        DWORD& last = sent.try_emplace(*lobby, GetTickCount() - RESEND_MS + quiet_ms).first->second;
        bool here = true;
        if ((int32_t)(GetTickCount() - last) >= (int32_t)RESEND_MS) here = send_to(iface, user, *lobby, wire), last = GetTickCount();
#if !FATRAINER_VISUALS
        std::vector<Member> members;
        here = read_members(iface, user, *lobby, members);
        merge_members(all, members);
#endif
        if (!here) left.push_back(*lobby), sent.erase(*lobby);
    }
    std::lock_guard<std::mutex> l(lobby_mx);
    for (auto& gone : left) lobbies.erase(std::remove(lobbies.begin(), lobbies.end(), gone), lobbies.end());
    lobby_members.swap(all);
}

inline void platform_tick_hook(void* platform) {
    eos.platform_tick(platform);
    static DWORD last = 0;
    if (GetTickCount() - last < TICK_MS) return;
    last = GetTickCount();
    watch_peers(platform);
    send_and_read();
}

inline bool install(const char* version, const char* edition, void (*log)(const char*, ...)) {
    HMODULE engine = GetModuleHandleA("engine_x64_rwdi.dll"), sdk = GetModuleHandleA(EOS_DLL);
    if (!engine || !sdk) return false;
    log_line = log;
    {
        std::lock_guard<std::mutex> l(lobby_mx);
        wire_out = encode(version, edition);
    }
    auto get = [&](const char* name) { return (void*)GetProcAddress(sdk, name); };
    eos.add_member_attribute = (decltype(eos.add_member_attribute))get("EOS_LobbyModification_AddMemberAttribute");
    eos.update_lobby = (decltype(eos.update_lobby))get("EOS_Lobby_UpdateLobby");
    eos.modification_release = (decltype(eos.modification_release))get("EOS_LobbyModification_Release");
    eos.member_count = (decltype(eos.member_count))get("EOS_LobbyDetails_GetMemberCount");
    eos.member_by_index = (decltype(eos.member_by_index))get("EOS_LobbyDetails_GetMemberByIndex");
    eos.copy_member_attribute = (decltype(eos.copy_member_attribute))get("EOS_LobbyDetails_CopyMemberAttributeByKey");
    eos.attribute_release = (decltype(eos.attribute_release))get("EOS_Lobby_Attribute_Release");
    eos.details_release = (decltype(eos.details_release))get("EOS_LobbyDetails_Release");
    eos.owner = (decltype(eos.owner))get("EOS_LobbyDetails_GetLobbyOwner");
    eos.user_id_text = (decltype(eos.user_id_text))get("EOS_ProductUserId_ToString");
    if (!eos.add_member_attribute || !eos.update_lobby || !eos.modification_release || !eos.member_count || !eos.member_by_index ||
        !eos.copy_member_attribute || !eos.attribute_release || !eos.details_release || !eos.owner)
        return false;
    eos.copy_details = (decltype(eos.copy_details))get("EOS_Lobby_CopyLobbyDetailsHandle");
    eos.update_modification = (decltype(eos.update_modification))get("EOS_Lobby_UpdateLobbyModification");
    eos.platform_tick = (decltype(eos.platform_tick))get("EOS_Platform_Tick");
    if (!eos.copy_details || !eos.update_modification || !eos.platform_tick) return false;
    eos.result_text = (decltype(eos.result_text))get("EOS_EResult_ToString");
    eos.peers_of = (decltype(eos.peers_of))get("EOS_Platform_GetP2PInterface");
    eos.on_closed = (decltype(eos.on_closed))get("EOS_P2P_AddNotifyPeerConnectionClosed");
    eos.on_connected = (decltype(eos.on_connected))get("EOS_P2P_AddNotifyPeerConnectionEstablished");
    eos.join_lobby = (decltype(eos.join_lobby))get("EOS_Lobby_JoinLobby");
    if (eos.join_lobby) game::hook_import(engine, EOS_DLL, "EOS_Lobby_JoinLobby", (void*)&join_lobby_hook);
    return game::hook_import(engine, EOS_DLL, "EOS_Lobby_CopyLobbyDetailsHandle", (void*)&copy_details_hook) &&
           game::hook_import(engine, EOS_DLL, "EOS_Lobby_UpdateLobbyModification", (void*)&update_modification_hook) &&
           game::hook_import(engine, EOS_DLL, "EOS_Platform_Tick", (void*)&platform_tick_hook);
}

inline std::vector<Member> members() {
    std::lock_guard<std::mutex> l(lobby_mx);
    return lobby_members;
}

}
