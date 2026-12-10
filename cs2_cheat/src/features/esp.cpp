#include "esp.hpp"
#include "imgui.h"
#include <cstdio>

static constexpr ImU32 kColorEnemy    = IM_COL32(220, 50,  50,  255);
static constexpr ImU32 kColorSkeleton = IM_COL32(255, 255, 255, 180);
static constexpr ImU32 kColorText     = IM_COL32(255, 255, 255, 230);
static constexpr ImU32 kColorBox      = IM_COL32(220, 50,  50,  200);
static constexpr ImU32 kColorBoxFill  = IM_COL32(0,   0,   0,   40);

static ImU32 health_color(int hp) {
    // Green -> Yellow -> Red as hp drops
    float t = hp / 100.f;
    uint8_t r = static_cast<uint8_t>((1.f - t) * 255);
    uint8_t g = static_cast<uint8_t>(t * 255);
    return IM_COL32(r, g, 0, 230);
}

static void draw_box(ImDrawList* dl, Vec2 top_left, Vec2 bot_right) {
    ImVec2 tl{ top_left.x,  top_left.y  };
    ImVec2 br{ bot_right.x, bot_right.y };
    // Semi-transparent fill
    dl->AddRectFilled(tl, br, kColorBoxFill);
    // Outline
    dl->AddRect(tl, br, kColorBox, 0.f, 0, 1.5f);
    // Corner accents (top-left, top-right, bot-left, bot-right)
    float cw = (br.x - tl.x) * 0.25f;
    float ch = (br.y - tl.y) * 0.25f;
    dl->AddLine(tl, { tl.x + cw, tl.y }, kColorEnemy, 2.f);
    dl->AddLine(tl, { tl.x, tl.y + ch }, kColorEnemy, 2.f);
    dl->AddLine({ br.x - cw, tl.y }, { br.x, tl.y }, kColorEnemy, 2.f);
    dl->AddLine({ br.x, tl.y }, { br.x, tl.y + ch }, kColorEnemy, 2.f);
    dl->AddLine({ tl.x, br.y - ch }, { tl.x, br.y }, kColorEnemy, 2.f);
    dl->AddLine({ tl.x, br.y }, { tl.x + cw, br.y }, kColorEnemy, 2.f);
    dl->AddLine({ br.x - cw, br.y }, { br.x, br.y }, kColorEnemy, 2.f);
    dl->AddLine({ br.x, br.y - ch }, { br.x, br.y }, kColorEnemy, 2.f);
}

static void draw_health_bar(ImDrawList* dl, Vec2 tl, Vec2 br, int hp) {
    float bar_w = 4.f;
    float x0 = tl.x - bar_w - 2.f;
    float y0 = tl.y;
    float y1 = br.y;
    float height = y1 - y0;
    float fill   = height * (hp / 100.f);

    dl->AddRectFilled({ x0, y0 }, { x0 + bar_w, y1 }, IM_COL32(0, 0, 0, 160));
    dl->AddRectFilled({ x0, y1 - fill }, { x0 + bar_w, y1 }, health_color(hp));
}

static constexpr int kSkeletonConnections[][2] = {
    {6, 5}, {5, 4}, {4, 3}, {3, 0},      // spine
    {4, 8}, {8, 9}, {9, 10},              // left arm
    {4, 13}, {13, 14}, {14, 15},          // right arm
    {0, 22}, {22, 23}, {23, 24},          // left leg
    {0, 25}, {25, 26}, {26, 27},          // right leg
};

void draw_esp(const std::vector<PlayerData>& players,
              const Matrix4x4& vp,
              float sw, float sh,
              int local_team,
              const EspSettings& s)
{
    if (!s.enabled) return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();

    for (const PlayerData& p : players) {
        if (!p.valid()) continue;
        if (s.enemy_only && p.team == local_team) continue;

        Vec2 foot_screen, head_screen;
        bool foot_ok = world_to_screen(p.origin,   vp, sw, sh, foot_screen);
        bool head_ok = world_to_screen(p.head_pos, vp, sw, sh, head_screen);
        if (!foot_ok || !head_ok) continue;

        float box_h = foot_screen.y - head_screen.y;
        if (box_h < 2.f) continue;
        float box_w = box_h * 0.5f;

        Vec2 tl{ head_screen.x - box_w * 0.5f, head_screen.y };
        Vec2 br{ head_screen.x + box_w * 0.5f, foot_screen.y };

        // Clamp to screen
        tl.x = std::clamp(tl.x, 0.f, sw); tl.y = std::clamp(tl.y, 0.f, sh);
        br.x = std::clamp(br.x, 0.f, sw); br.y = std::clamp(br.y, 0.f, sh);

        if (s.boxes) draw_box(dl, tl, br);
        if (s.health_bar) draw_health_bar(dl, tl, br, p.health);

        char buf[128];
        float text_y = tl.y - 14.f;

        if (s.names && !p.name.empty()) {
            dl->AddText({ head_screen.x - ImGui::CalcTextSize(p.name.c_str()).x * 0.5f, text_y },
                        kColorText, p.name.c_str());
            text_y -= 14.f;
        }

        if (s.distance) {
            float dist_m = box_h > 0.f ? (sw / (box_h * 10.f)) : 0.f;
            (void)dist_m; // unused placeholder
        }

        // Skeleton
        if (s.skeleton && p.bones_valid) {
            for (auto& [a, b] : kSkeletonConnections) {
                if (!p.bones[a].is_finite() || !p.bones[b].is_finite()) continue;
                Vec2 sa, sb;
                if (!world_to_screen(p.bones[a], vp, sw, sh, sa)) continue;
                if (!world_to_screen(p.bones[b], vp, sw, sh, sb)) continue;
                dl->AddLine({ sa.x, sa.y }, { sb.x, sb.y }, kColorSkeleton, 1.f);
            }
        }

        // HP text inside / below box
        std::snprintf(buf, sizeof(buf), "%d", p.health);
        dl->AddText({ br.x + 3.f, tl.y + (box_h * 0.5f) - 6.f }, health_color(p.health), buf);
    }
}
