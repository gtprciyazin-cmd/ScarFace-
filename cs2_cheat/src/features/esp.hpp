#pragma once
#include "../sdk/entity.hpp"
#include "../math.hpp"
#include "../process.hpp"
#include <vector>

struct EspSettings {
    bool enabled      = true;
    bool boxes        = true;
    bool health_bar   = true;
    bool names        = true;
    bool distance     = true;
    bool skeleton     = true;
    bool enemy_only   = true; // skip teammates
};

void draw_esp(const std::vector<PlayerData>& players,
              const Matrix4x4& view_matrix,
              float screen_w, float screen_h,
              int local_team,
              const EspSettings& s);
