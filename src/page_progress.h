#pragma once

inline void progress_row(const char* name, progress::Tally t) {
    if (!t.all) return;
    std::string count = std::to_string(t.done) + " / " + std::to_string(t.all);
    float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
    ImGui::TextUnformatted(name);
    ImGui::SameLine();
    ImGui::SetCursorPosX(right - ImGui::CalcTextSize(count.c_str()).x);
    ImGui::TextUnformatted(count.c_str());
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x, h = S(6), share = (float)t.done / t.all;
    auto* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, {p.x + w, p.y + h}, C(T.frame), h / 2);
    if (t.done) dl->AddRectFilled(p, {p.x + std::max(h, w * share), p.y + h}, C(T.accent), h / 2);
    ImGui::Dummy({w, h + S(6)});
}

inline void missions_card(const std::vector<progress::Quest>& quests) {
    static int finished = 0;
    static char filter[64] = "";
    static std::string sure;
    const char* TABS[] = {"Still to do", "Finished"};
    begin_card("missions", "MISSIONS");
    segmented("which", TABS, 2, finished, ImGui::GetContentRegionAvail().x);
    search_box("##mission", "Search missions...", filter, sizeof filter);
    note("Go starts a mission at its first goal, on any map, without the talk before it. Challenges take you to their start. Every mission that follows from it has to be played again. Going to a mission you have not started marks the ones before it as finished. Your save is first copied to fatrainer_saves in the game folder. Works when you are the host.");
    std::string f = lower(filter);
    float button = text_fit(S(90), {"Go", "Sure?"});
    int shown = 0, story = -1;
    for (auto& q : quests) {
        if ((q.state == progress::DONE) != (finished == 1) || (!f.empty() && lower(q.title + " " + q.id).find(f) == std::string::npos)) continue;
        if (q.story != story) story = q.story, ImGui::Dummy({0, S(6)}), caps(story == progress::SIDE ? "SIDE MISSIONS" : story ? "THE FOLLOWING STORY" : "HARRAN STORY");
        shown++;
        ImGui::PushID(q.id.c_str());
        float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
        ImGui::BeginGroup();
        ImGui::PushTextWrapPos(right - button - S(12));
        ImGui::TextUnformatted(q.title.c_str());
        ImGui::PopTextWrapPos();
        label((q.state == progress::ACTIVE ? "In progress, " + q.id : q.id).c_str());
        ImGui::EndGroup();
        ImGui::SameLine();
        ImGui::SetCursorPosX(right - button);
        bool asked = sure == q.id;
        if (asked ? accent_button("Sure?", {button, 0}) : ImGui::Button("Go", {button, 0})) {
            if (asked) on_game_thread([id = q.id] { toast(progress::go_to_mission(id)); progress::refresh(); });
            sure = asked ? "" : q.id;
        }
        ImGui::PopID();
    }
    if (!shown) empty_state(quests.empty() ? "Load into your game to see its missions." : "Nothing here.");
    end_card();
}

inline void go_to_place(const ItemPlace* p) {
    on_game_thread([p] {
        std::lock_guard<std::mutex> l(game::mx);
        cheats::Vec3 at{p->x, p->y, p->z};
        teleport::land(at, true);
        cheats::teleport(at);
    });
}

inline void missing_row(const progress::Missing& m, const std::string& level, cheats::Vec3 me) {
    float button = S(90), right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
    const ItemPlace* here = progress::nearest_place(m.id, level, me);
    auto& places = progress::places_of(m.id);
    ImGui::PushID(m.id);
    ImGui::BeginGroup();
    ImGui::PushTextWrapPos(right - button - S(12));
    ImGui::TextUnformatted(m.name.c_str());
    ImGui::PopTextWrapPos();
    label((here ? teleport::distance_text(me, {here->x, here->y, here->z}) : places.empty() ? "No fixed place" : progress::level_title(places[0]->level)).c_str());
    ImGui::EndGroup();
    if (here) {
        ImGui::SameLine();
        ImGui::SetCursorPosX(right - button);
        if (accent_button("Go", {button, 0})) go_to_place(here);
    }
    ImGui::PopID();
}

inline void collectables_card(const std::vector<progress::Collected>& finds, const std::string& level, cheats::Vec3 me) {
    const ItemPlace* nearest = nullptr;
    float closest = INFINITY;
    for (auto& c : finds)
        for (auto& m : c.missing)
            if (auto* p = progress::nearest_place(m.id, level, me))
                if (float d = cheats::distance(me, {p->x, p->y, p->z}); d < closest) nearest = p, closest = d;
    begin_card("collectables", "COLLECTABLES");
    ImGui::BeginDisabled(!nearest);
    if (accent_button("Nearest missing", {ImGui::GetContentRegionAvail().x, S(38)})) go_to_place(nearest);
    ImGui::EndDisabled();
    ImGui::BeginDisabled(!nearest || progress::collecting);
    if (accent_button(progress::collecting ? "Collecting..." : "Collect all on this map", {ImGui::GetContentRegionAvail().x, S(38)})) progress::collect_all();
    ImGui::EndDisabled();
    note("Collect all takes every missing collectable on the map you are on, from where you stand. Go teleports you to one. For the others you see the map they are on.");
    for (auto& c : finds) {
        progress_row(c.name.c_str(), c.tally);
        if (c.missing.empty() || !ImGui::TreeNode(c.name.c_str(), "Missing %d", (int)c.missing.size())) continue;
        std::vector<std::pair<float, const progress::Missing*>> rows;
        for (auto& m : c.missing) {
            auto* p = progress::nearest_place(m.id, level, me);
            rows.push_back({p ? cheats::distance(me, {p->x, p->y, p->z}) : INFINITY, &m});
        }
        std::stable_sort(rows.begin(), rows.end(), [](auto& a, auto& b) { return a.first < b.first; });
        for (auto& row : rows) missing_row(*row.second, level, me);
        ImGui::TreePop();
    }
    end_card();
}

inline void progress_page() {
    const float ASK_EVERY = 3;
    static float asked = -ASK_EVERY;
    static const bool sample = getenv("DLT_PROGRESS") != nullptr;
    progress::Snapshot s;
    if (sample) {
        s.read = true;
        s.quests = {{1, 0, "Q_Start01", "Awakening", 2, 0, 1}, {2, 1, "AirDrop01", "Airdrop", 2, 0, 2}, {3, 2, "PactWithRais00", "Pact with Rais", 1, 0, 3},
                    {4, 3, "Museum01", "The Museum", 0, 0, 4}, {5, 0, "MothersDay", "Mother's Day", 1, progress::SIDE, 0}, {6, 0, "Voltage", "Voltage", 0, progress::SIDE, 0}};
        s.achievements = {{"First Leap", "Complete the first run", true}, {"Harran Marathon", "Cover a distance of over 42 km", false}};
    } else {
        if (now() - asked >= ASK_EVERY) asked = now(), on_game_thread(progress::refresh);
        std::lock_guard<std::mutex> l(progress::mx);
        s = progress::latest;
    }
    auto finds = progress::collected(s.collected);
    progress::Tally found, unlocked;
    for (auto& c : finds) found.done += c.tally.done, found.all += c.tally.all;
    for (auto& a : s.achievements) unlocked.all++, unlocked.done += a.done;
    begin_card("overview", "OVERVIEW");
    for (int i = 0; i < progress::STORIES; i++) progress_row(progress::STORY_NAMES[i], progress::quest_tally(s.quests, i));
    progress_row("Side missions", progress::quest_tally(s.quests, progress::SIDE));
    progress_row("Collectables", found);
    progress_row("Achievements", unlocked);
    end_card();
    missions_card(s.quests);
    collectables_card(finds, sample ? "old_town" : teleport::level_name(), sample ? cheats::Vec3{0, 0, 0} : cheats::player_position());
    begin_card("achievements", "ACHIEVEMENTS LEFT");
    for (auto& a : s.achievements) {
        if (a.done) continue;
        ImGui::TextUnformatted(a.name.c_str());
        note(a.about.empty() ? "Hidden achievement" : a.about.c_str());
    }
    if (s.achievements.empty()) note("Steam has not sent your achievements yet.");
    else if (unlocked.done == unlocked.all) note("All of them are unlocked.");
    end_card();
}
