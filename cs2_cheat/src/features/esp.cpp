#include "esp.hpp"
#include "imgui.h"
#include <cstdio>
#include <algorithm>

static ImU32 from_f4(const float c[4]) {
    return IM_COL32(
        static_cast<int>(c[0]*255), static_cast<int>(c[1]*255),
        static_cast<int>(c[2]*255), static_cast<int>(c[3]*255));
}

static ImU32 health_color(int hp) {
    float t = std::clamp(hp / 100.f, 0.f, 1.f);
    return IM_COL32(
        static_cast<int>((1.f - t) * 255),
        static_cast<int>(t * 215),
        0, 230);
}

static void draw_box(ImDrawList* dl, Vec2 tl, Vec2 br, ImU32 col) {
    float cw = (br.x - tl.x) * 0.22f;
    float ch = (br.y - tl.y) * 0.22f;

    dl->AddRectFilled({ tl.x, tl.y }, { br.x, br.y }, IM_COL32(0,0,0,32));
    dl->AddRect({ tl.x, tl.y }, { br.x, br.y }, IM_COL32(0,0,0,110), 0.f, 0, 3.f);
    dl->AddRect({ tl.x, tl.y }, { br.x, br.y }, col, 0.f, 0, 1.4f);

    // Corner accents
    dl->AddLine({ tl.x,       tl.y }, { tl.x + cw, tl.y },      col, 2.f);
    dl->AddLine({ tl.x,       tl.y }, { tl.x,      tl.y + ch }, col, 2.f);
    dl->AddLine({ br.x - cw,  tl.y }, { br.x,      tl.y },      col, 2.f);
    dl->AddLine({ br.x,       tl.y }, { br.x,      tl.y + ch }, col, 2.f);
    dl->AddLine({ tl.x,       br.y }, { tl.x + cw, br.y },      col, 2.f);
    dl->AddLine({ tl.x, br.y - ch }, { tl.x,       br.y },      col, 2.f);
    dl->AddLine({ br.x - cw,  br.y }, { br.x,       br.y },     col, 2.f);
    dl->AddLine({ br.x, br.y - ch }, { br.x,        br.y },     col, 2.f);
}

static void draw_health_bar(ImDrawList* dl, Vec2 tl, Vec2 br, int hp, int armor,
                             bool show_armor) {
    const float bw = 4.f;
    float x0  = tl.x - bw - 3.f;
    float h   = br.y - tl.y;
    float fill = h * std::clamp(hp / 100.f, 0.f, 1.f);

    // HP bar
    dl->AddRectFilled({ x0, tl.y }, { x0 + bw, br.y }, IM_COL32(0,0,0,160), 2.f);
    dl->AddRectFilled({ x0, br.y - fill }, { x0 + bw, br.y }, health_color(hp), 2.f);
    dl->AddRect({ x0, tl.y }, { x0 + bw, br.y }, IM_COL32(0,0,0,100), 2.f, 0, 0.8f);

    // Armor bar (blue, to the left of HP)
    if (show_armor && armor > 0) {
        float x1 = x0 - bw - 2.f;
        float af  = h * std::clamp(armor / 100.f, 0.f, 1.f);
        dl->AddRectFilled({ x1, tl.y }, { x1 + bw, br.y }, IM_COL32(0,0,0,160), 2.f);
        dl->AddRectFilled({ x1, br.y - af }, { x1 + bw, br.y }, IM_COL32(70,150,255,220), 2.f);
        dl->AddRect({ x1, tl.y }, { x1 + bw, br.y }, IM_COL32(0,0,0,100), 2.f, 0, 0.8f);
    }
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
    ImU32 col_snap = from_f4(s.snap_color);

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

        // Snap lines from screen bottom-center to player feet
        if (s.snap_lines)
            dl->AddLine({ sw * 0.5f, sh }, { (tl.x + br.x) * 0.5f, br.y }, col_snap, 1.f);

        if (s.boxes)
            draw_box(dl, tl, br, col_box);
        if (s.health_bar)
            draw_health_bar(dl, tl, br, p.health, p.armor, s.armor_text);

        // Head dot
        if (s.head_dot) {
            Vec2 hs = head_s;
            if (p.bones_valid && p.bones[6].is_finite())
                world_to_screen(p.bones[6], vp, sw, sh, hs);
            dl->AddCircleFilled({ hs.x, hs.y }, 3.5f, col_box);
            dl->AddCircle({ hs.x, hs.y }, 3.5f, IM_COL32(0,0,0,160), 12, 1.1f);
        }

        float ty = tl.y - 14.f;

        // Name tag
        if (s.names && !p.name.empty()) {
            float tw = ImGui::CalcTextSize(p.name.c_str()).x;
            dl->AddText({ head_s.x - tw * 0.5f + 1.f, ty + 1.f }, IM_COL32(0,0,0,180), p.name.c_str());
            dl->AddText({ head_s.x - tw * 0.5f, ty }, col_text, p.name.c_str());
            ty -= 14.f;
        }

        // Distance
        if (s.distance) {
            float dist_m = local_origin.is_finite()
                ? (p.origin - local_origin).length() * 0.0254f
                : (sw * 0.9f) / (h + 0.001f);
            char dbuf[32];
            std::snprintf(dbuf, sizeof(dbuf), "%.0fm", dist_m);
            float dw = ImGui::CalcTextSize(dbuf).x;
            dl->AddText({ head_s.x - dw * 0.5f, ty }, IM_COL32(170,170,170,200), dbuf);
        }

        // HP text to the right of box
        char hbuf[8];
        std::snprintf(hbuf, sizeof(hbuf), "%d", p.health);
        dl->AddText({ br.x + 5.f, tl.y + h * 0.5f - 6.f }, health_color(p.health), hbuf);

        // Armor text below HP text
        if (s.armor_text && p.armor > 0) {
            char abuf[8];
            std::snprintf(abuf, sizeof(abuf), "%d", p.armor);
            dl->AddText({ br.x + 5.f, tl.y + h * 0.5f + 4.f }, IM_COL32(70,150,255,220), abuf);
        }

        // Skeleton
        if (s.skeleton && p.bones_valid) {
            for (auto& [a, b] : kSkelBones) {
                if (!p.bones[a].is_finite() || !p.bones[b].is_finite()) continue;
                Vec2 sa, sb;
                if (!world_to_screen(p.bones[a], vp, sw, sh, sa)) continue;
                if (!world_to_screen(p.bones[b], vp, sw, sh, sb)) continue;
                dl->AddLine({ sa.x+1.f, sa.y+1.f }, { sb.x+1.f, sb.y+1.f }, IM_COL32(0,0,0,110), 1.5f);
                dl->AddLine({ sa.x, sa.y }, { sb.x, sb.y }, col_skel, 1.f);
            }
        }
    }
}
