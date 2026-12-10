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

    // RGBA 0..1 — edited via ImGui color picker
    float box_color[4]      { 0.86f, 0.20f, 0.20f, 1.00f };
    float skeleton_color[4] { 1.00f, 1.00f, 1.00f, 0.70f };
    float text_color[4]     { 1.00f, 1.00f, 1.00f, 0.90f };
};

void draw_esp(const std::vector<PlayerData>& players,
              const Matrix4x4& view_matrix,
              float screen_w, float screen_h,
              int local_team,
              const EspSettings& s,
              Vec3 local_origin = {});
