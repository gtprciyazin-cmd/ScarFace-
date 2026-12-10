#pragma once
#include "../sdk/entity.hpp"
#include "../math.hpp"
#include "../process.hpp"
#include <vector>
#include <optional>

struct AimbotSettings {
    bool  enabled     = true;
    bool  silent      = false;  // write angle, restore next frame
    bool  rcs         = true;   // subtract aim punch * 2
    float fov         = 5.0f;   // max crosshair distance (degrees) to acquire target
    float smooth      = 8.0f;   // higher = smoother / slower
    int   bone        = 6;      // target bone index (default: head)
    int   key         = VK_RBUTTON;
};

struct AimbotState {
    bool       active{};
    QAngle     saved_angles{};  // restored next frame after silent shot
    bool       restore_pending{};
};

// One call per frame, before end_frame().
// local_pawn_ptr: the local player's pawn address (for aim punch read).
void aimbot_tick(const Process& proc,
                 uintptr_t client_base,
                 uintptr_t local_pawn_ptr,
                 int local_team,
                 const std::vector<PlayerData>& players,
                 AimbotSettings& s,
                 AimbotState& state);
