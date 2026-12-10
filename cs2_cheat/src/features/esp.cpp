#include "esp.hpp"
#include "imgui.h"
#include <cstdio>

static ImU32 from_f4(const float c[4]) {
    return IM_COL32(
        static_cast<int>(c[0]*255), static_cast<int>(c[1]*255),
        static_cast<int>(c[2]*255), static_cast<int>(c[3]*255));
}

static ImU32 health_color(int hp) {
    float t = hp / 100.f;
    return IM_COL32(
        static_cast<int>((1.f-t)*255),
        static_cast<int>(t*220),
        0, 230);
}

static void draw_box(ImDrawList* dl, Vec2 tl, Vec2 br, ImU32 col) {
    float cw = (br.x - tl.x) * 0.22f;
    float ch = (br.y - tl.y) * 0.22f;

    // Faint fill
    dl->AddRectFilled({ tl.x, tl.y }, { br.x, br.y }, IM_COL32(0,0,0,35));
    // Outline
    dl->AddRect({ tl.x, tl.y }, { br.x, br.y },
                IM_COL32(0,0,0,120), 0.f, 0, 3.f);
    dl->AddRect({ tl.x, tl.y }, { br.x, br.y }, col, 0.f, 0, 1.4f);

    // Corners
    ImU32 cc = col;
    // TL
    dl->AddLine({ tl.x, tl.y }, { tl.x + cw, tl.y }, cc, 2.f);
    dl->AddLine({ tl.x, tl.y }, { tl.x, tl.y + ch }, cc, 2.f);
    // TR
    dl->AddLine({ br.x - cw, tl.y }, { br.x, tl.y }, cc, 2.f);
    dl->AddLine({ br.x, tl.y }, { br.x, tl.y + ch }, cc, 2.f);
    // BL
    dl->AddLine({ tl.x, br.y }, { tl.x + cw, br.y }, cc, 2.f);
    dl->AddLine({ tl.x, br.y - ch }, { tl.x, br.y }, cc, 2.f);
    // BR
    dl->AddLine({ br.x - cw, br.y }, { br.x, br.y }, cc, 2.f);
    dl->AddLine({ br.x, br.y - ch }, { br.x, br.y }, cc, 2.f);
}

static void draw_health_bar(ImDrawList* dl, Vec2 tl, Vec2 br, int hp) {
    float bw  = 4.f;
    float x0  = tl.x - bw - 3.f;
    float h   = br.y - tl.y;
    float fill = h * (hp / 100.f);

    dl->AddRectFilled({ x0, tl.y }, { x0 + bw, br.y }, IM_COL32(0,0,0,160), 2.f);
    dl->AddRectFilled({ x0, br.y - fill }, { x0 + bw, br.y }, health_color(hp), 2.f);
    dl->AddRect({ x0, tl.y }, { x0 + bw, br.y }, IM_COL32(0,0,0,100), 2.f, 0, 0.8f);
}

static constexpr int kSkelBones[][2] = {
    {6,5},{5,4},{4,3},{3,0},
    {4,8},{8,9},{9,10},
    {4,13},{13,14},{14,15},
    {0,22},{22,23},{23,24},
    {0,25},{25,26},{26,27},
};

void draw_esp(const std::vector<PlayerData>& players,
              const Matrix4x4& vp,
              float sw, float sh,
              int local_team,
              const EspSettings& s,
              Vec3 local_origin)
{
    if (!s.enabled) return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();

    ImU32 col_box  = from_f4(s.box_color);
    ImU32 col_skel = from_f4(s.skeleton_color);
    ImU32 col_text = from_f4(s.text_color);

    for (const PlayerData& p : players) {
        if (!p.valid()) continue;
        if (s.enemy_only && p.team == local_team) continue;

        Vec2 foot_s, head_s;
        if (!world_to_screen(p.origin,   vp, sw, sh, foot_s)) continue;
        if (!world_to_screen(p.head_pos, vp, sw, sh, head_s)) continue;

        float h = foot_s.y - head_s.y;
        if (h < 4.f) continue;
        float w = h * 0.5f;

        Vec2 tl{ head_s.x - w * 0.5f, head_s.y };
        Vec2 br{ head_s.x + w * 0.5f, foot_s.y };
        tl.x = std::clamp(tl.x, 0.f, sw); tl.y = std::clamp(tl.y, 0.f, sh);
        br.x = std::clamp(br.x, 0.f, sw); br.y = std::clamp(br.y, 0.f, sh);

        if (s.boxes)      draw_box(dl, tl, br, col_box);
        if (s.health_bar) draw_health_bar(dl, tl, br, p.health);

        float ty = tl.y - 14.f;

        if (s.names && !p.name.empty()) {
            float tw = ImGui::CalcTextSize(p.name.c_str()).x;
            // Shadow
            dl->AddText({ head_s.x - tw*0.5f + 1.f, ty + 1.f },
                        IM_COL32(0,0,0,180), p.name.c_str());
            dl->AddText({ head_s.x - tw*0.5f, ty }, col_text, p.name.c_str());
            ty -= 14.f;
        }

        if (s.distance) {
            // Real world distance: CS2 units * 0.0254 = meters (1 unit ≈ 1 inch)
            float dist_m = local_origin.is_finite()
                ? (p.origin - local_origin).length() * 0.0254f
                : (sw * 0.9f) / (h + 0.001f);
            char dbuf[32];
            std::snprintf(dbuf, sizeof(dbuf), "%.0fm", dist_m);
            float dw = ImGui::CalcTextSize(dbuf).x;
            dl->AddText({ head_s.x - dw*0.5f, ty }, IM_COL32(180,180,180,200), dbuf);
        }

        // HP text to the right of the box
        char hbuf[8];
        std::snprintf(hbuf, sizeof(hbuf), "%d", p.health);
        dl->AddText({ br.x + 4.f, tl.y + h * 0.5f - 6.f }, health_color(p.health), hbuf);

        // Skeleton
        if (s.skeleton && p.bones_valid) {
            for (auto& [a, b] : kSkelBones) {
                if (!p.bones[a].is_finite() || !p.bones[b].is_finite()) continue;
                Vec2 sa, sb;
                if (!world_to_screen(p.bones[a], vp, sw, sh, sa)) continue;
                if (!world_to_screen(p.bones[b], vp, sw, sh, sb)) continue;
                // Shadow line
                dl->AddLine({ sa.x+1,sa.y+1 }, { sb.x+1,sb.y+1 }, IM_COL32(0,0,0,120), 1.5f);
                dl->AddLine({ sa.x, sa.y }, { sb.x, sb.y }, col_skel, 1.f);
            }
        }
    }
}
