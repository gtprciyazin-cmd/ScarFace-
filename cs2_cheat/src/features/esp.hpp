#pragma once
#include "../sdk/entity.hpp"
#include "../math.hpp"
#include <vector>

struct EspSettings {
    bool enabled      = true;
    bool boxes        = true;
    bool health_bar   = true;
    bool names        = true;
    bool distance     = true;
    bool skeleton     = true;
    bool enemy_only   = true;
    bool armor_text   = true;    // show armor value next to health
    bool head_dot     = true;    // small dot at head bone position
    bool snap_lines   = false;   // lines from screen bottom to player feet

    // RGBA 0..1 — edited via ImGui color picker
    float box_color[4]      { 0.86f, 0.20f, 0.20f, 1.00f };
    float skeleton_color[4] { 1.00f, 1.00f, 1.00f, 0.70f };
    float text_color[4]     { 1.00f, 1.00f, 1.00f, 0.90f };
    float snap_color[4]     { 1.00f, 0.85f, 0.00f, 0.65f };
};

void draw_esp(const std::vector<PlayerData>& players,
              const Matrix4x4& view_matrix,
              float screen_w, float screen_h,
              int local_team,
              const EspSettings& s,
              Vec3 local_origin = {});
