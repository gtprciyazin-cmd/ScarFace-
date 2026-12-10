#include "aimbot.hpp"
#include "../config.hpp"
#include "../bypass/obfuscate.hpp"
#include <cmath>
#include <limits>
#include <random>
#include <unordered_map>

// ---- memory helpers ----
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

// ---- adaptive ease-out smooth ----
// Faster initial acquisition, slower fine-tuning (more natural than linear lerp).
// Adaptive: reduces smooth factor when far from target so crosshair catches up faster.
static QAngle smooth_eased(const QAngle& from, const QAngle& to,
                            float smooth, float dist_deg) {
    // Compress smooth by distance: when dist > 5°, use 40% of smooth value
    float adaptive = smooth * std::max(0.35f, std::min(1.f, dist_deg / 4.f));
    // Exponential decay: more natural than 1/N linear
    float t = 1.f - std::exp(-1.f / std::max(adaptive, 0.5f));
    return {
        from.pitch + normalize_angle(to.pitch - from.pitch) * t,
        from.yaw   + normalize_angle(to.yaw   - from.yaw)   * t,
        0.f
    };
}

// ---- multi-bone fallback ----
// Tries preferred bone, then falls back through a priority chain.
// Returns world position of the best available bone.
static Vec3 get_bone_pos(const PlayerData& p, int preferred) {
    // Priority: preferred → head(6) → neck(5) → spine upper(4) → head_pos
    const int chain[] = { preferred, 6, 5, 4 };
    for (int b : chain) {
        if (p.bones_valid && b >= 0 && b < 32
            && p.bones[b].is_finite() && !p.bones[b].is_zero())
            return p.bones[b];
    }
    return p.head_pos;
}

// ---- per-frame state (velocity map + target lock) ----
static std::unordered_map<uintptr_t, Vec3> s_vel_map;  // pawn_ptr -> prev position
static uintptr_t s_lock_pawn   = 0;
static int       s_lock_frames = 0;

// ============================================================
void aimbot_tick(const Process& proc,
                 uintptr_t client_base,
                 uintptr_t local_pawn_ptr,
                 int local_team,
                 const std::vector<PlayerData>& players,
                 AimbotSettings& s,
                 AimbotState& state)
{
    // Restore silently-written angles one frame later
    if (state.restore_pending) {
        write_view_angles(proc, client_base, state.saved_angles);
        state.restore_pending = false;
    }

    if (!s.enabled) return;

    // Key / window check
    bool key_held;
    if (s.always_on) {
        key_held = true;
    } else {
        key_held = (GetAsyncKeyState(s.key) & 0x8000) != 0;
        if (key_held) {
            HWND fg = GetForegroundWindow();
            if (fg) {
                static constexpr auto s_sdl = XS("SDL_app");
                static constexpr auto s_cs2 = XS("Counter-Strike");
                char wname[64]{};
                GetClassNameA(fg, wname, sizeof(wname));
                if (!strstr(wname, s_sdl.get()) && !strstr(wname, s_cs2.get()))
                    key_held = false;
            }
        }
    }

    if (!key_held) {
        state.active = false;
        s_lock_pawn   = 0;
        s_lock_frames = 0;
        return;
    }
    if (!local_pawn_ptr) return;

    // Humanize: skip ~6% of frames at random to avoid constant-rate detection
    static std::mt19937 rng{ std::random_device{}() };
    if (s.humanize) {
        std::uniform_int_distribution<int> skip(0, 15);
        if (skip(rng) == 0) return;
    }

    // Local eye position
    Vec3 local_head{};
    {
        Vec3 origin = proc.read<Vec3>(local_pawn_ptr + cfg::pawn::m_vOldOrigin);
        float eye_z = proc.read<float>(local_pawn_ptr + cfg::pawn::m_vecViewOffset + 8);
        if (!std::isfinite(eye_z) || eye_z < 1.f || eye_z > 100.f) eye_z = 64.f;
        local_head = origin + Vec3{0.f, 0.f, eye_z};
    }

    QAngle current = read_view_angles(proc, client_base);
    QAngle punch{};
    if (s.rcs) punch = read_aim_punch(proc, local_pawn_ptr);

    // ---- Target selection ----
    const PlayerData* best   = nullptr;
    float             best_d = std::numeric_limits<float>::max();

    for (const PlayerData& p : players) {
        if (!p.valid()) continue;
        if (p.team == local_team) continue;

        // Get predicted position
        Vec3 raw_pos  = get_bone_pos(p, s.bone);
        Vec3 pred_pos = raw_pos;
        if (s.prediction > 0.f) {
            auto it = s_vel_map.find(p.pawn_ptr);
            if (it != s_vel_map.end())
                pred_pos = raw_pos + (raw_pos - it->second) * s.prediction;
        }

        float dist = angle_distance(current, calc_angle(local_head, pred_pos));

        // Hysteresis: bias FOV check toward currently locked target
        float check_d = (p.pawn_ptr == s_lock_pawn && s_lock_frames > 0)
                        ? dist * 0.7f : dist;

        if (check_d < s.fov && dist < best_d) {
            best_d = dist;
            best   = &p;
        }
    }

    if (!best) {
        state.active  = false;
        s_lock_pawn   = 0;
        s_lock_frames = 0;
        return;
    }

    // Update lock
    if (best->pawn_ptr != s_lock_pawn) {
        s_lock_pawn   = best->pawn_ptr;
        s_lock_frames = 14; // ~230ms at 60fps
    } else if (s_lock_frames > 0) {
        --s_lock_frames;
    }

    // Final target position with prediction
    Vec3 raw_pos  = get_bone_pos(*best, s.bone);
    Vec3 pred_pos = raw_pos;
    if (s.prediction > 0.f) {
        auto it = s_vel_map.find(best->pawn_ptr);
        if (it != s_vel_map.end())
            pred_pos = raw_pos + (raw_pos - it->second) * s.prediction;
    }

    // Store raw position for next frame's velocity calculation
    s_vel_map[best->pawn_ptr] = raw_pos;
    if (s_vel_map.size() > 32) s_vel_map.clear(); // prune stale entries

    // Compute ideal angle
    QAngle ideal = calc_angle(local_head, pred_pos);

    // Recoil compensation (aim-punch * 2 counteracts server-side offset)
    if (s.rcs) {
        ideal.pitch += punch.pitch * 2.f;
        ideal.yaw   += punch.yaw   * 2.f;
        ideal = normalize_angles(ideal);
    }

    // ---- Apply aim ----
    // Acquisition ramp: start slow, reach full speed after ~10 frames.
    // Looks like natural cursor drift toward target rather than a snap.
    static float s_acq = 0.f;
    if (best->pawn_ptr != s_lock_pawn) s_acq = 0.f; // reset on new target
    s_acq = std::min(1.f, s_acq + 0.09f);
    // smooth multiplier: 1.6x slower at start, normal at full engagement
    float ramp_smooth = s.smooth * (1.f + 0.6f * (1.f - s_acq));

    // Gaussian noise distribution (bell-curve: mostly small noise, rare large deviations)
    // More realistic than uniform noise — matches natural hand tremor.
    static std::normal_distribution<float> gauss(0.f, 1.f);

    if (s.silent) {
        if (s.humanize) {
            ideal.pitch += gauss(rng) * 0.025f;
            ideal.yaw   += gauss(rng) * 0.025f;
            ideal = normalize_angles(ideal);
        }
        state.saved_angles    = current;
        state.restore_pending = true;
        write_view_angles(proc, client_base, ideal);
    } else {
        float dist_to_ideal = angle_distance(current, ideal);
        QAngle smoothed = smooth_eased(current, ideal, ramp_smooth, dist_to_ideal);
        smoothed = normalize_angles(smoothed);

        if (s.humanize) {
            // Gaussian jitter: larger when far (high σ), near-zero when on target
            float remaining = angle_distance(smoothed, ideal);
            float sigma     = std::min(0.10f, remaining * 0.022f);
            smoothed.pitch += gauss(rng) * sigma;
            smoothed.yaw   += gauss(rng) * sigma;
            smoothed = normalize_angles(smoothed);
        }

        write_view_angles(proc, client_base, smoothed);
    }

    state.active = true;
}
