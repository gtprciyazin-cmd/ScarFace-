#include "aimbot.hpp"
#include "../config.hpp"
#include "../bypass/obfuscate.hpp"
#include <cmath>
#include <limits>

static QAngle read_view_angles(const Process& proc, uintptr_t client_base) {
    return proc.read<QAngle>(client_base + cfg::rva::dwViewAngles);
}

static void write_view_angles(const Process& proc, uintptr_t client_base, const QAngle& a) {
    proc.write<QAngle>(client_base + cfg::rva::dwViewAngles, a);
}

static QAngle read_aim_punch(const Process& proc, uintptr_t pawn_ptr) {
    uintptr_t punch_svc = proc.read<uintptr_t>(pawn_ptr + cfg::cs_pawn::m_pAimPunchServices);
    if (!punch_svc) return {};
    return proc.read<QAngle>(punch_svc + cfg::aim_punch::m_predictableBaseAngle);
}

void aimbot_tick(const Process& proc,
                 uintptr_t client_base,
                 uintptr_t local_pawn_ptr,
                 int local_team,
                 const std::vector<PlayerData>& players,
                 AimbotSettings& s,
                 AimbotState& state)
{
    // Restore silently-written angles on the frame after firing
    if (state.restore_pending) {
        write_view_angles(proc, client_base, state.saved_angles);
        state.restore_pending = false;
    }

    if (!s.enabled) return;

    bool key_held = (GetAsyncKeyState(s.key) & 0x8000) != 0;
    // Require the game window to be in focus to avoid shooting while alt-tabbed
    HWND fg = GetForegroundWindow();
    if (!fg) return;
    {
        static constexpr auto s_sdl  = XS("SDL_app");
        static constexpr auto s_cs2  = XS("Counter-Strike");
        char wname[64]{};
        GetClassNameA(fg, wname, sizeof(wname));
        if (strstr(wname, s_sdl.get()) == nullptr && strstr(wname, s_cs2.get()) == nullptr)
            key_held = false;
    }

    if (!key_held) {
        state.active = false;
        return;
    }

    if (!local_pawn_ptr) return;

    Vec3 local_head{};
    {
        Vec3 origin = proc.read<Vec3>(local_pawn_ptr + cfg::pawn::m_vOldOrigin);
        float eye_z = proc.read<float>(local_pawn_ptr + cfg::pawn::m_vecViewOffset + 8);
        if (!std::isfinite(eye_z) || eye_z < 1.f || eye_z > 100.f) eye_z = 64.f;
        local_head = origin + Vec3{0.f, 0.f, eye_z};
    }

    QAngle current = read_view_angles(proc, client_base);
    QAngle punch{};
    if (s.rcs && local_pawn_ptr) punch = read_aim_punch(proc, local_pawn_ptr);

    // Find best target: lowest angle distance within FOV
    const PlayerData* best   = nullptr;
    float             best_d = std::numeric_limits<float>::max();

    for (const PlayerData& p : players) {
        if (!p.valid())                   continue;
        if (p.team == local_team)         continue;

        Vec3 target_pos = p.head_pos;
        // If bones are valid, prefer the actual head bone position
        if (p.bones_valid && p.bones[s.bone].is_finite() && !p.bones[s.bone].is_zero())
            target_pos = p.bones[s.bone];

        QAngle angle_to = calc_angle(local_head, target_pos);
        float  dist     = angle_distance(current, angle_to);

        if (dist < s.fov && dist < best_d) {
            best_d = dist;
            best   = &p;
        }
    }

    if (!best) { state.active = false; return; }

    Vec3 target_pos = best->head_pos;
    if (best->bones_valid && best->bones[s.bone].is_finite() && !best->bones[s.bone].is_zero())
        target_pos = best->bones[s.bone];

    QAngle ideal = calc_angle(local_head, target_pos);

    // Apply recoil compensation: add punch*2 to counteract server-side offset
    if (s.rcs) {
        ideal.pitch += punch.pitch * 2.f;
        ideal.yaw   += punch.yaw   * 2.f;
        ideal = normalize_angles(ideal);
    }

    if (s.silent) {
        // Silent aim: write ideal angle this frame (server uses it for bullet trace),
        // then restore original angle next frame so the crosshair doesn't visually move.
        state.saved_angles   = current;
        state.restore_pending = true;
        write_view_angles(proc, client_base, ideal);
    } else {
        // Smooth aim: lerp toward ideal
        QAngle smoothed = smooth_angle(current, ideal, s.smooth);
        smoothed = normalize_angles(smoothed);
        write_view_angles(proc, client_base, smoothed);
    }

    state.active = true;
}
