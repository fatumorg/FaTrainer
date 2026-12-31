#pragma once

inline const char* AIM_WEAPON_NAMES[] = {"Firearms", "Spit", "Throwing"};
inline const char* AIM_KEY_MODES[] = {"Hold", "Toggle"};
inline const char* AIM_METHODS[] = {"Classic aim", "Silent aim"};
inline const char* AIM_FIRST_NAMES[] = {"Crosshair", "Nearest", "Weakest"};
inline const char* AIM_PART_NAMES[config::AIM_PARTS] = {"Head", "Chest", "Stomach", "Arms", "Legs"};
inline const char* AIM_ENEMY_NAMES[config::AIM_ENEMIES] = {"Night Hunter", "Survivors", "Zombies", "Virals", "Volatiles", "Special infected", "Hostile people"};
inline const char* AIM_SPIT_NAMES[config::SPIT_KEYS] = {"Horde", "UV", "Sense", "Toxic"};

inline void aim_label(const char* text) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(text);
    beside_label(S(220), S(248));
}

inline void aim_slider(const char* text, float& value, float low, float high, const char* format) {
    aim_label(text);
    ImGui::PushID(text);
    ImGui::SetNextItemWidth(std::min(S(300), ImGui::GetContentRegionAvail().x));
    if (ImGui::SliderFloat("##value", &value, low, high, format)) value = std::clamp(value, low, high);
    if (ImGui::IsItemDeactivatedAfterEdit()) save_config();
    ImGui::PopID();
}

inline void aim_choice(const char* text, const char* const* names, int count, int& value, float width) {
    aim_label(text);
    if (segmented(text, names, count, value, std::min(S(width), ImGui::GetContentRegionAvail().x))) save_config();
}

inline void aim_chips(const char* const* names, int from, int to, int& bits) {
    for (int i = from; i < to; i++) {
        if (i > from) same_line_if_room(ImGui::CalcTextSize(names[i]).x + ImGui::GetStyle().FramePadding.x * 2, S(6));
        if (chip(names[i], bits >> i & 1)) bits ^= 1 << i, save_config();
    }
}

inline void aim_switch(const char* text, const char* hint, bool& value) {
    if (switch_row(text, hint, value)) save_config();
}

inline const char* SWITCH_NAMES[] = {"Last weapon", "Next slot", "Same kind"};
inline const char* SWITCH_NOTES[] = {"Goes back to the weapon you held before.", "Goes to the next slot with a weapon in it.",
                                     "Goes to your next ranged weapon when you hold one, or to your next melee weapon. Without one in your slots it takes one from the backpack."};

inline void switching_card() {
    begin_card("switching", "WEAPON SWITCHING");
    aim_label("Switch weapon key");
    if (key_button("switchkey", config::cfg.switch_key, true)) save_config();
    capture_note();
    aim_choice("Switch to", SWITCH_NAMES, config::SWITCH_MODES, config::cfg.switch_mode, 340);
    note(SWITCH_NOTES[config::cfg.switch_mode]);
    cheat_switch("crossbow_swap");
    aim_slider("Time after the shot", config::cfg.crossbow_delay, config::CROSSBOW_DELAY_MIN, config::CROSSBOW_DELAY_MAX, "%.1f s");
    end_card();
}

inline void aim_page() {
    static int weapon = config::AIM_FIREARM;
    segmented("aimweapon", AIM_WEAPON_NAMES, config::AIM_WEAPONS, weapon, std::min(S(460), ImGui::GetContentRegionAvail().x));
    ImGui::Dummy({0, S(8)});
    bool spit = weapon == config::AIM_SPIT, thrown = weapon == config::AIM_THROW;
    auto& a = config::cfg.aim[weapon];
    ImGui::PushID(weapon);
    begin_card("aimbot", spit ? "SPIT AIMBOT" : thrown ? "THROW AIMBOT" : "FIREARM AIMBOT");
    cheat_switch(aim::AIM_CHEATS[weapon]);
    aim_label("Aim key");
    if (key_button("aimkey", a.key, true)) save_config();
    capture_note();
    if (a.key) {
        int toggle = a.toggle;
        aim_choice("Key mode", AIM_KEY_MODES, 2, toggle, 240);
        a.toggle = toggle;
    } else note("Without a key it aims all the time.");
    int silent = a.silent;
    aim_choice("Method", AIM_METHODS, 2, silent, 300);
    a.silent = silent;
    note(a.silent ? (thrown || spit ? "What you throw flies to the target and your view stays where it is." : "Your shots fly to the target and your view stays where it is.") : "Your view turns to the target.");
    end_card();
    begin_card("aiming", "AIMING");
    aim_slider("Aim FOV", a.fov, 1, config::AIM_FOV_MAX, "%.0f degrees");
    aim_switch("Show FOV", "Draws the aim FOV as a circle. Hidden from 85 degrees up.", a.show_fov);
    ImGui::BeginDisabled(a.silent);
    aim_slider("Smooth", a.smooth, 0, config::AIM_SMOOTH_MAX, a.smooth <= 0 ? "Off" : "%.1f");
    ImGui::EndDisabled();
    if (a.silent) note("Smooth works with Classic aim only.");
    aim_slider("Max distance", a.range, config::AIM_RANGE_MIN, config::AIM_RANGE_MAX, "%.0f m");
    aim_switch("Visible only", "Skips targets behind walls.", a.visible);
    aim_switch("Lead moving targets", "Aims ahead of targets that move.", a.lead);
    if (spit || thrown) {
        ImGui::BeginDisabled(!a.silent);
        aim_switch("Follow the target", spit ? "Your spit turns in the air and keeps following the target, also outside the aim FOV." : "What you throw turns in the air and keeps following the target, also outside the aim FOV.", a.homing);
        ImGui::EndDisabled();
        if (spit) {
            float share = a.beside * 100;
            ImGui::BeginDisabled(!a.silent);
            aim_slider("Land next to the target", share, 0, 100, share <= 0 ? "Never" : "%.0f%% of spits");
            ImGui::EndDisabled();
            a.beside = share / 100;
            note("These spits land on the ground 1 to 1.6 m beside the target, on the side it runs to. The others hit the target.");
        }
        if (!a.silent) note(spit ? "Follow the target and Land next to the target work with Silent aim only." : "Follow the target works with Silent aim only.");
    }
    end_card();
    begin_card("aimtargets", "TARGETS");
    label("Hitboxes");
    aim_chips(AIM_PART_NAMES, 0, config::AIM_PARTS, a.parts);
    if (!a.parts) note("Pick at least one hitbox.");
    if (!spit) {
        label("PvP enemies");
        aim_chips(AIM_ENEMY_NAMES, 0, config::AIM_ZOMBIES, a.enemies);
        label("PvE enemies");
        ImGui::PushID("pve");
        aim_chips(AIM_ENEMY_NAMES, config::AIM_ZOMBIES, config::AIM_ENEMIES, a.enemies);
        ImGui::PopID();
        if (!a.enemies) note("Pick at least one enemy.");
        else if (a.enemies >> config::AIM_PEOPLE & 1) note("Hostile people are bandits, Rais's men and anyone else who attacks you.");
    }
    ImGui::Dummy({0, S(4)});
    aim_choice("Aim first at", AIM_FIRST_NAMES, config::AIM_FIRSTS, a.first, 320);
    aim_switch("Keep target", "Stays on one target until it dies, hides or leaves the aim FOV.", a.keep);
    end_card();
    begin_card("autoshoot", "AUTO SHOOT");
    aim_switch("Auto shoot", spit ? "Spits by itself when a target is in aim." : thrown ? "Throws by itself when a target is in aim and a throwable other than a flare is selected." : "Shoots by itself when a target is in aim.", a.auto_shoot);
    aim_slider("Time between shots", a.delay, config::AIM_DELAY_MIN, config::AIM_DELAY_MAX, "%.2f s");
    if (spit) {
        aim_choice("Spit type", AIM_SPIT_NAMES, config::SPIT_KEYS, a.spit, 320);
    }
    if (spit || thrown) {
        aim_label("Throw key in the game");
        int vk = config::cfg.throw_key;
        if (key_button("throwkey", vk, true) && vk) config::cfg.throw_key = vk, save_config();
        note("Pick the key or mouse button that throws in the game's settings. Auto UV flare presses it too.");
    }
    end_card();
    ImGui::PopID();
}

inline void draw_aim_circle(int weapon) {
    float m[16];
    if (weapon < 0 || !cheats::view_matrix(m)) return;
    ImVec2 screen = ImGui::GetIO().DisplaySize;
    float r = std::round(aim::fov_radius(m, config::cfg.aim[weapon].fov, screen.y));
    if (r > 0) ImGui::GetBackgroundDrawList()->AddCircle({screen.x / 2, screen.y / 2}, r, C(T.accent, 0.7f), 96, 1.5f);
}
