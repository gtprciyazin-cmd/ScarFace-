#pragma once
#include "../sdk/entity.hpp"
#include "../math.hpp"
#include "../process.hpp"
#include <vector>

struct AimbotSettings {
    bool  enabled    = false;
    bool  silent     = false;    // write angle, restore next frame
    bool  rcs        = true;     // subtract aim punch * 2
    bool  always_on  = false;    // bypass key: aim without holding key
    bool  fov_circle = true;     // draw FOV ring on screen
    bool  humanize   = true;     // jitter + frame-skip anti-detection
    float fov        = 5.0f;     // max crosshair distance (degrees)
    float smooth     = 8.0f;     // higher = slower / smoother (adaptive ease-out)
    float prediction = 0.5f;     // velocity prediction strength (0=off, 2=aggressive)
    int   bone       = 6;        // target bone index (default: head = 6)
    int   key        = VK_RBUTTON;
};

struct AimbotState {
    bool    active{};
    bool    restore_pending{};
    QAngle  saved_angles{};
};

void aimbot_tick(const Process& proc,
                 uintptr_t client_base,
                 uintptr_t local_pawn_ptr,
                 int local_team,
                 const std::vector<PlayerData>& players,
                 AimbotSettings& s,
                 AimbotState& state);
