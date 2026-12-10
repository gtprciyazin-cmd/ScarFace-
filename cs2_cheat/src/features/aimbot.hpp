#pragma once
#include "../sdk/entity.hpp"
#include "../math.hpp"
#include "../process.hpp"
#include <vector>

struct AimbotSettings {
    bool  enabled     = false;
    bool  silent      = false;   // write angle, restore next frame
    bool  rcs         = true;    // subtract aim punch
    bool  always_on   = false;   // bypass key check
    bool  fov_circle  = true;    // draw FOV ring on screen
    bool  humanize    = true;    // jitter + frame-skip anti-detection
    bool  sendinput   = true;    // use SendInput instead of view angle write (harder to detect)
    bool  angular_cap = true;    // cap max angular velocity per frame
    bool  backtrack   = true;    // lag-compensation backtrack (pick best historical position)
    float fov         = 5.0f;    // max crosshair distance (degrees)
    float smooth      = 8.0f;    // higher = slower/smoother (adaptive ease-out)
    float prediction  = 0.5f;    // velocity prediction strength (0=off, 2=aggressive)
    float rcs_scale   = 1.5f;    // recoil compensation scale (1.0=half, 2.0=full)
    float sensitivity = 1.0f;    // CS2 mouse sensitivity (for SendInput conversion)
    float angular_max = 400.f;   // max degrees/second (human fast flick ~600)
    int   bone        = 6;       // target bone index (default: head = 6)
    int   key         = VK_RBUTTON;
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
