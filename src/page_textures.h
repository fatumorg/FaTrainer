#pragma once

enum PenTool { PEN, ERASER, BUCKET, PICKER, PEN_TOOLS };

struct TextureEditor {
    textures::Found picture;
    textures::Image image;
    textures::Shown shown;
    std::vector<textures::Image> undo;
    float color[3] = {1, 1, 1};
    float opacity = 1;
    int tool = PEN, size = 1, last_x = 0, last_y = 0;
    bool open = false, stroking = false, unsaved = false;
};
inline TextureEditor texture_editor;
inline bool g_picking = false, g_show_editor = false;

inline uint32_t pen_color(const TextureEditor& e) {
    if (e.tool == ERASER) return 0;
    return (uint32_t)color::to_byte(e.opacity) << 24 | (uint32_t)color::to_byte(e.color[2]) << 16 | (uint32_t)color::to_byte(e.color[1]) << 8 | (uint32_t)color::to_byte(e.color[0]);
}

inline void remember_picture(TextureEditor& e) {
    const size_t UNDO_STEPS = 40;
    e.undo.push_back(e.image);
    if (e.undo.size() > UNDO_STEPS) e.undo.erase(e.undo.begin());
    e.unsaved = true;
}

inline void open_picture(const textures::Found& f) {
    auto& e = texture_editor;
    const textures::Custom* mine = textures::custom_for(textures::file_key(f.name));
    e.picture = f, e.undo.clear(), e.stroking = e.unsaved = false;
    e.image = mine ? mine->image : textures::read_picture(f);
    e.open = !e.image.empty();
    textures::show(e.shown, e.image);
    if (!e.open) toast("The game has not loaded this picture yet");
}

inline void draw_checkers(ImDrawList* dl, ImVec2 p, float w, float h) {
    const float CELL = S(8);
    dl->AddRectFilled(p, {p.x + w, p.y + h}, IM_COL32(58, 58, 62, 255));
    for (int row = 0; row * CELL < h; row++)
        for (int col = row & 1; col * CELL < w; col += 2)
            dl->AddRectFilled({p.x + col * CELL, p.y + row * CELL}, {std::min(p.x + w, p.x + (col + 1) * CELL), std::min(p.y + h, p.y + (row + 1) * CELL)}, IM_COL32(78, 78, 84, 255));
}

inline void picture_canvas(TextureEditor& e) {
    const float CANVAS = S(380), THINNEST = S(24);
    float room = std::min(ImGui::GetContentRegionAvail().x, CANVAS), scale = room / std::max(e.image.w, e.image.h);
    float w = std::max(e.image.w * scale, THINNEST), h = std::max(e.image.h * scale, THINNEST);
    ImVec2 p = ImGui::GetCursorScreenPos();
    auto* dl = ImGui::GetWindowDrawList();
    draw_checkers(dl, p, w, h);
    if (e.shown.view) dl->AddImage((ImTextureID)e.shown.view, p, {p.x + w, p.y + h});
    ImGui::InvisibleButton("canvas", {w, h});
    ImVec2 mouse = ImGui::GetIO().MousePos;
    int x = (int)std::floor((mouse.x - p.x) * e.image.w / w), y = (int)std::floor((mouse.y - p.y) * e.image.h / h);
    if (ImGui::IsItemHovered() && e.image.holds(x, y)) {
        float cw = w / e.image.w, ch = h / e.image.h;
        int size = e.tool == PEN || e.tool == ERASER ? e.size : 1, first = -(size - 1) / 2;
        dl->PushClipRect(p, {p.x + w, p.y + h}, true);
        dl->AddRect({p.x + (x + first) * cw, p.y + (y + first) * ch}, {p.x + (x + first + size) * cw, p.y + (y + first + size) * ch}, C(T.accent));
        dl->PopClipRect();
    }
    if (!ImGui::IsItemActive()) return void(e.stroking = false);
    bool first = !e.stroking;
    if (!first && x == e.last_x && y == e.last_y) return;
    if (first) e.last_x = x, e.last_y = y;
    e.stroking = true;
    if (e.tool == PICKER) {
        if (!e.image.holds(x, y)) return;
        uint32_t c = e.image.at(x, y);
        for (int i = 0; i < 3; i++) e.color[i] = (c >> (8 * i) & 0xff) / 255.0f;
        e.opacity = (c >> 24) / 255.0f;
        return;
    }
    if (e.tool == BUCKET && !first) return;
    if (first) remember_picture(e);
    if (e.tool == BUCKET) textures::fill(e.image, x, y, pen_color(e));
    else textures::stroke(e.image, e.last_x, e.last_y, x, y, e.size, pen_color(e));
    e.last_x = x, e.last_y = y;
    textures::show(e.shown, e.image);
}

inline void picture_editor() {
    auto& e = texture_editor;
    std::string key = textures::file_key(e.picture.name);
    bool mine = textures::customs.count(key) != 0;
    ImGui::Dummy({0, S(10)});
    char title[192];
    snprintf(title, sizeof title, "%s  %d x %d", e.picture.name.c_str(), e.image.w, e.image.h);
    ImGui::TextUnformatted(title);
    if (std::exchange(g_show_editor, false)) ImGui::SetScrollHereY(0);
    picture_canvas(e);
    ImGui::Dummy({0, S(4)});
    static const char* TOOLS[PEN_TOOLS] = {"Pen", "Eraser", "Fill", "Pick color"};
    segmented("tool", TOOLS, PEN_TOOLS, e.tool, ImGui::GetContentRegionAvail().x);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Color");
    beside_label(S(150), S(262));
    color_field("texture_pen", e.color, false);
    float size = (float)e.size, opacity = e.opacity * 100;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Pen size");
    beside_label(S(150), S(262));
    ImGui::SetNextItemWidth(-1);
    if (ImGui::SliderFloat("##pen_size", &size, 1, 48, "%.0f px")) e.size = std::max(1, (int)std::round(size));
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Pen opacity");
    beside_label(S(150), S(262));
    ImGui::SetNextItemWidth(-1);
    if (ImGui::SliderFloat("##pen_opacity", &opacity, 5, 100, "%.0f%%")) e.opacity = opacity / 100;
    ImGui::Dummy({0, S(2)});
    bool moving = mine && !textures::customs[key].frames.empty();
    ImGui::BeginDisabled(!e.unsaved || moving);
    if (ImGui::Button("Save and use")) {
        bool saved = textures::keep_custom(e.picture.name, e.image);
        if (saved) e.unsaved = false, config::cfg.custom_textures = true, save_config();
        toast(saved ? "Saved " + e.picture.name : "fatrainer_textures could not be written");
    }
    ImGui::EndDisabled();
    auto button = [](const char* text) {
        same_line_if_room(ImGui::CalcTextSize(text).x + ImGui::GetStyle().FramePadding.x * 2, S(8));
        return ImGui::Button(text);
    };
    ImGui::BeginDisabled(e.undo.empty());
    if (button("Undo")) e.image = e.undo.back(), e.undo.pop_back(), e.unsaved = true, textures::show(e.shown, e.image);
    ImGui::EndDisabled();
    if (button("Clear")) remember_picture(e), std::fill(e.image.px.begin(), e.image.px.end(), 0), textures::show(e.shown, e.image);
    if (button("Load the game's picture")) {
        auto game = textures::read_picture(e.picture);
        if (!game.empty()) remember_picture(e), e.image = game, textures::show(e.shown, e.image);
    }
    ImGui::BeginDisabled(!mine);
    if (button("Remove mine") && textures::forget_custom(e.picture.name)) open_picture(e.picture);
    ImGui::EndDisabled();
    if (moving) note("Your GIF is in use, so a drawing cannot be saved over it. Remove mine deletes the GIF.");
}

inline std::string emblem_levels(const std::string& name) {
    static const char* LEVELS[] = {"levels 1 to 24", "levels 25 to 49", "levels 50 to 74", "levels 75 to 99", "levels 100 to 124", "levels 125 to 149",
                                   "levels 150 to 174", "levels 175 to 199", "levels 200 to 224", "levels 225 to 249", "level 250"};
    const std::string EMBLEM = "legend_emblem_", SMALL = "small_";
    std::string key = textures::file_key(name);
    if (key.compare(0, EMBLEM.size(), EMBLEM)) return "";
    key = key.substr(EMBLEM.size());
    if (!key.compare(0, SMALL.size(), SMALL)) key = key.substr(SMALL.size());
    if (key.empty() || key.size() > 2 || key.find_first_not_of("0123456789") != std::string::npos) return "";
    int tier = atoi(key.c_str());
    return tier < (int)std::size(LEVELS) ? LEVELS[tier] : "";
}

inline void pick_picture(const std::string& name) {
    std::string key = textures::file_key(name);
    g_picking = false;
    for (bool hud : {true, false})
        for (auto& f : textures::list_pictures(hud))
            if (textures::file_key(f.name) == key) {
                open_picture(f);
                g_show_editor = texture_editor.open;
                return;
            }
    toast("The game draws " + name + " in a way that cannot be replaced");
}

inline bool textures_card() {
    using textures::Found;
    static std::vector<Found> list;
    static std::vector<uintptr_t> trees;
    static int source = 0, listed = -1;
    static char filter[64] = "legend_";
    auto& on = config::cfg.custom_textures;
    begin_card("custom_textures", "CUSTOM TEXTURES");
    ImGui::PushID("custom_textures");
    bool changed = switch_row("Custom textures", "Replaces the game's pictures with your own. Only you see them.", on);
    changed |= switch_row("Hide the legend level number", "Removes the number next to the legend level picture in the HUD, the player list and the skills menu.", config::cfg.hide_level_number);
    static const char* SOURCES[] = {"HUD and menus", "Game world"};
    if (accent_button("Click a picture on the screen")) g_picking = true;
    segmented("source", SOURCES, 2, source, ImGui::GetContentRegionAvail().x);
    if (source == 0) {
        struct Quick { const char* label; const char* text; };
        static const Quick QUICK[] = {{"Legend level", "emblem"}, {"Health", "health"}, {"Bars", "bar"}, {"Reticles", "crosshair"}, {"All", ""}};
        for (auto& q : QUICK)
            if (flowing_chip(q.label, !strcmp(filter, q.text), &q == QUICK)) snprintf(filter, sizeof filter, "%s", q.text);
    }
    search_box("##find", "Search pictures...", filter, sizeof filter);
    std::vector<uintptr_t> now = textures::hud_trees();
    bool refresh = source != listed || (source == 0 && now != trees);
    if (refresh) list = textures::list_pictures(source == 0), listed = source, trees = now;
    std::string find = filter;
    for (char& c : find) c = (char)tolower((unsigned char)c);
    std::vector<const Found*> hits;
    for (auto& f : list)
        if (textures::file_key(f.name).find(find) != std::string::npos) hits.push_back(&f);
    ImGui::BeginChild("pictures", {0, S(180)}, ImGuiChildFlags_Borders);
    ImGuiListClipper clip;
    clip.Begin((int)hits.size());
    while (clip.Step())
        for (int i = clip.DisplayStart; i < clip.DisplayEnd; i++) {
            const Found& f = *hits[i];
            bool mine = textures::custom_for(textures::file_key(f.name));
            if (mine) ImGui::PushStyleColor(ImGuiCol_Text, V(T.accent));
            ImGui::PushID(i);
            std::string levels = emblem_levels(f.name);
            if (ImGui::Selectable((f.name + (levels.empty() ? "" : "  (" + levels + ")")).c_str(), texture_editor.open && texture_editor.picture.name == f.name)) open_picture(f);
            ImGui::PopID();
            if (mine) ImGui::PopStyleColor();
        }
    ImGui::EndChild();
    if (list.empty()) note("The game has not loaded its pictures yet.");
    if (ImGui::Button("Refresh")) listed = -1;
    ImGui::SameLine(0, S(8));
    if (ImGui::Button("Reload my files")) {
        textures::load_customs(), listed = -1;
        toast(std::to_string(textures::customs.size()) + (textures::customs.size() == 1 ? " picture" : " pictures") + " loaded" + (textures::unreadable.empty() ? "" : ". Could not read " + textures::unreadable[0]));
    }
    static bool sample = getenv("DLT_TEXTURE") != nullptr;
    if (sample) {
        auto& e = texture_editor;
        e.image = textures::Image(28, 28), e.picture = {"legend_emblem_small_5", 0, true}, e.open = true, sample = false;
        for (int i = 0; i < 3; i++) textures::stroke(e.image, 4 + i * 4, 24 - i * 6, 14, 4 + i * 6, 3, 0xff20c0ff - (uint32_t)i * 0x4000), textures::stroke(e.image, 24 - i * 4, 24 - i * 6, 14, 4 + i * 6, 3, 0xff20c0ff);
        textures::show(e.shown, e.image);
    }
    if (texture_editor.open) picture_editor();
    note("Your pictures are PNG or GIF files in fatrainer_textures next to the game, named like the game's picture, for example legend_emblem_5.png or legend_emblem_5.gif. Any size works. "
         "A GIF moves and wins over a PNG of the same name. "
         "legend_emblem pictures also replace their small versions.");
    ImGui::PopID();
    end_card();
    return changed;
}
