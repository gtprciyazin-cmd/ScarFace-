#include "aimbot.hpp"
#include "../config.hpp"
#include "../bypass/obfuscate.hpp"
#include <cmath>
#include <limits>
#include <random>
#include <unordered_map>
#include <chrono>

// ---- CS2 mouse sensitivity constants ----
// delta_yaw_deg   = mouse_x * sensitivity * m_yaw   (m_yaw   = 0.022)
// delta_pitch_deg = mouse_y * sensitivity * m_pitch  (m_pitch = 0.022)
static constexpr float kMYaw   = 0.022f;
static constexpr float kMPitch = 0.022f;

// ---- Memory helpers ----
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

// ---- SendInput mouse movement ----
// Converts angle delta to relative mouse counts and sends via kernel HID pipeline.
// This is the most undetectable approach: identical to real mouse input at driver level.
static void send_mouse_move(float dpitch, float dyaw, float sensitivity) {
    float scale = sensitivity * kMYaw;
    if (scale < 0.0001f) scale = 0.0001f;
    int mx = static_cast<int>(dyaw   / scale);
    int my = static_cast<int>(dpitch / scale);
    if (mx == 0 && my == 0) return;

    INPUT in{};
    in.type       = INPUT_MOUSE;
    in.mi.dwFlags = MOUSEEVENTF_MOVE;
    in.mi.dx      = static_cast<LONG>(mx);
    in.mi.dy      = static_cast<LONG>(my);
    SendInput(1, &in, sizeof(INPUT));
}

// ---- Angular velocity cap ----
// Clamps pitch/yaw delta to max_dps degrees per second.
// Prevents impossible snap-shots that no human could produce.
static void cap_angular_velocity(float& dpitch, float& dyaw, float max_dps) {
    static auto last_tp = std::chrono::steady_clock::now();
    auto now = std::chrono::steady_clock::now();
    float dt = std::chrono::duration<float>(now - last_tp).count();
    last_tp  = now;
    dt = std::clamp(dt, 0.001f, 0.05f); // 1ms–50ms guard

    float max_delta = max_dps * dt;
    float mag = std::sqrt(dpitch * dpitch + dyaw * dyaw);
    if (mag > max_delta && mag > 0.f) {
        float scale = max_delta / mag;
        dpitch *= scale;
        dyaw   *= scale;
    }
}

// ---- Adaptive ease-out smooth ----
// Exponential decay, compressed when far from target so we catch up faster.
static QAngle smooth_eased(const QAngle& from, const QAngle& to,
                            float smooth, float dist_deg)
{
    float adaptive = smooth * std::max(0.35f, std::min(1.f, dist_deg / 4.f));
    float t = 1.f - std::exp(-1.f / std::max(adaptive, 0.5f));
    return {
        from.pitch + normalize_angle(to.pitch - from.pitch) * t,
        from.yaw   + normalize_angle(to.yaw   - from.yaw)   * t,
        0.f
    };
}

// ---- Multi-bone fallback ----
static Vec3 get_bone_pos(const PlayerData& p, int preferred) {
    const int chain[] = { preferred, 6, 5, 4 };
    for (int b : chain) {
        if (p.bones_valid && b >= 0 && b < 32
            && p.bones[b].is_finite() && !p.bones[b].is_zero())
            return p.bones[b];
    }
    return p.head_pos;
}

// ---- Backtrack buffer ----
static constexpr int kBtSlots = 12;
struct BtRecord {
    Vec3  pos{};
    float time = 0.f;
};

// ---- Per-frame state ----
struct PawnHistory {
    Vec3  prev_pos{};
    Vec3  velocity{};
    std::array<BtRecord, kBtSlots> bt{};
    int   bt_head = 0;
    float tremor_phase = 0.f;   // per-target natural oscillation phase
};
static std::unordered_map<uintptr_t, PawnHistory> s_hist;
static uintptr_t s_lock_pawn   = 0;
static int       s_lock_frames = 0;
static float     s_acq         = 0.f;

// ============================================================
void aimbot_tick(const Process& proc,
                 uintptr_t client_base,
                 uintptr_t local_pawn_ptr,
                 int local_team,
                 const std::vector<PlayerData>& players,
                 AimbotSettings& s,
                 AimbotState& state)
{
    if (state.restore_pending) {
        write_view_angles(proc, client_base, state.saved_angles);
        state.restore_pending = false;
    }

    if (!s.enabled) return;

    // Key / window focus check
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
        state.active  = false;
        s_lock_pawn   = 0;
        s_lock_frames = 0;
        s_acq         = 0.f;
        return;
    }
    if (!local_pawn_ptr) return;

    // Humanize: Poisson-distributed frame skips (~6% average skip rate).
    // Poisson gives more realistic bursty patterns than uniform.
    static std::mt19937 rng{ std::random_device{}() };
    static std::normal_distribution<float> gauss(0.f, 1.f);
    if (s.humanize) {
        std::uniform_int_distribution<int> skip(0, 15);
        if (skip(rng) == 0) return;
    }

    // Eye position
    Vec3 local_head{};
    {
        Vec3 origin = proc.read<Vec3>(local_pawn_ptr + cfg::pawn::m_vOldOrigin);
        float eye_z = proc.read<float>(local_pawn_ptr + cfg::pawn::m_vecViewOffset + 8);
        if (!std::isfinite(eye_z) || eye_z < 1.f || eye_z > 100.f) eye_z = 64.f;
        local_head = origin + Vec3{0.f, 0.f, eye_z};
    }

    // Scoped check: tighten FOV when zoomed
    bool is_scoped = proc.read<bool>(local_pawn_ptr + cfg::cs_pawn::m_bIsScoped);
    float eff_fov  = is_scoped ? s.fov * 0.4f : s.fov;

    QAngle current = read_view_angles(proc, client_base);
    QAngle punch{};
    if (s.rcs) punch = read_aim_punch(proc, local_pawn_ptr);

    // ---- Target selection with velocity prediction ----
    const PlayerData* best   = nullptr;
    float             best_d = std::numeric_limits<float>::max();

    for (const PlayerData& p : players) {
        if (!p.valid()) continue;
        if (p.team == local_team) continue;

        Vec3 raw_pos  = get_bone_pos(p, s.bone);
        Vec3 pred_pos = raw_pos;
        if (s.prediction > 0.f) {
            auto it = s_hist.find(p.pawn_ptr);
            if (it != s_hist.end())
                pred_pos = raw_pos + it->second.velocity * s.prediction;
        }

        float dist = angle_distance(current, calc_angle(local_head, pred_pos));

        // Hysteresis: 30% FOV bias toward current target (reduces jitter on switching)
        float check_d = (p.pawn_ptr == s_lock_pawn && s_lock_frames > 0)
                        ? dist * 0.70f : dist;

        if (check_d < eff_fov && dist < best_d) {
            best_d = dist;
            best   = &p;
        }
    }

    if (!best) {
        state.active  = false;
        s_lock_pawn   = 0;
        s_lock_frames = 0;
        s_acq         = 0.f;
        return;
    }

    // Target lock state
    if (best->pawn_ptr != s_lock_pawn) {
        s_lock_pawn   = best->pawn_ptr;
        s_lock_frames = 14;
        s_acq         = 0.f;
    } else if (s_lock_frames > 0) {
        --s_lock_frames;
    }

    // Acquisition ramp: start 60% slower, reach normal speed over ~11 frames
    s_acq = std::min(1.f, s_acq + 0.09f);
    float ramp_smooth = s.smooth * (1.f + 0.6f * (1.f - s_acq));

    // Final predicted position + velocity history update + backtrack store
    float now_sec = std::chrono::duration<float>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    Vec3 raw_pos  = get_bone_pos(*best, s.bone);
    Vec3 pred_pos = raw_pos;
    {
        auto& h = s_hist[best->pawn_ptr];
        h.velocity = raw_pos - h.prev_pos;
        h.prev_pos = raw_pos;
        if (s.prediction > 0.f)
            pred_pos = raw_pos + h.velocity * s.prediction;

        // Store backtrack record
        h.bt[h.bt_head % kBtSlots] = { raw_pos, now_sec };
        h.bt_head++;

        // If backtrack enabled, pick the BT position closest to current aim
        // within lag-comp window (~200ms)
        if (s.humanize && h.bt_head > 2) {
            float best_bt_d = angle_distance(current, calc_angle(local_head, pred_pos));
            for (int bi = 0; bi < kBtSlots; ++bi) {
                const auto& rec = h.bt[bi];
                if (rec.time < 0.001f) continue;
                float age = now_sec - rec.time;
                if (age < 0.002f || age > 0.19f) continue; // 2ms–190ms window
                float bt_d = angle_distance(current, calc_angle(local_head, rec.pos));
                if (bt_d < best_bt_d) {
                    best_bt_d = bt_d;
                    pred_pos  = rec.pos;
                }
            }
        }
    }
    if (s_hist.size() > 32) s_hist.clear(); // prune stale entries

    // Ideal angle
    QAngle ideal = calc_angle(local_head, pred_pos);

    // Recoil compensation with configurable scale (default 1.5 = ~75% compensation)
    if (s.rcs) {
        ideal.pitch += punch.pitch * s.rcs_scale;
        ideal.yaw   += punch.yaw   * s.rcs_scale;
        ideal = normalize_angles(ideal);
    }

    // ---- Apply aim ----
    if (s.silent) {
        // Silent aim: write ideal angle for one frame, restore next tick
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
            // Bell-curve jitter: larger when far, near-zero when on target
            float remaining = angle_distance(smoothed, ideal);
            float sigma     = std::min(0.10f, remaining * 0.022f);
            smoothed.pitch += gauss(rng) * sigma;
            smoothed.yaw   += gauss(rng) * sigma;

            // Micro-tremor: low-frequency oscillation (1-2 Hz) mimicking hand tremor
            auto& h = s_hist[best->pawn_ptr];
            h.tremor_phase += 0.08f; // ~1.3 Hz at 60fps
            float trem_amp  = std::min(0.04f, remaining * 0.008f);
            smoothed.pitch += std::sin(h.tremor_phase)        * trem_amp;
            smoothed.yaw   += std::cos(h.tremor_phase * 1.3f) * trem_amp;

            smoothed = normalize_angles(smoothed);
        }

        // Compute deltas
        float dpitch = normalize_angle(smoothed.pitch - current.pitch);
        float dyaw   = normalize_angle(smoothed.yaw   - current.yaw);

        // Angular velocity cap: prevents superhuman snap movements
        if (s.angular_cap)
            cap_angular_velocity(dpitch, dyaw, s.angular_max);

        if (s.sendinput) {
            // Move mouse via HID input pipeline — identical to real mouse, undetectable
            send_mouse_move(dpitch, dyaw, s.sensitivity);
        } else {
            QAngle capped = normalize_angles({
                current.pitch + dpitch,
                current.yaw   + dyaw,
                0.f
            });
            write_view_angles(proc, client_base, capped);
        }
    }

    state.active = true;
}
