#include "process.hpp"
#include "config.hpp"
#include "math.hpp"
#include "overlay.hpp"
#include "sdk/entity.hpp"
#include "features/esp.hpp"
#include "features/aimbot.hpp"
#include "features/skinchanger.hpp"
#include "config_manager.hpp"
#include "tex_cache.hpp"
#include "bypass/obfuscate.hpp"
#include "bypass/evasion.hpp"
#include "imgui.h"
#include <thread>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <array>

// ============================================================ STYLE ===
static void push_style() {
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowRounding    = 8.f;
    st.FrameRounding     = 4.f;
    st.ChildRounding     = 4.f;
    st.ScrollbarRounding = 4.f;
    st.GrabRounding      = 3.f;
    st.PopupRounding     = 4.f;
    st.WindowBorderSize  = 1.f;
    st.FrameBorderSize   = 0.f;
    st.ItemSpacing       = { 8.f, 5.f };
    st.FramePadding      = { 8.f, 4.f };
    st.WindowPadding     = { 10.f, 10.f };
    st.ScrollbarSize     = 8.f;
    st.GrabMinSize       = 8.f;

    ImVec4* c = st.Colors;
    c[ImGuiCol_WindowBg]           = { 0.051f, 0.051f, 0.075f, 0.98f };
    c[ImGuiCol_ChildBg]            = { 0.051f, 0.051f, 0.075f, 1.00f };
    c[ImGuiCol_PopupBg]            = { 0.055f, 0.055f, 0.080f, 0.98f };
    c[ImGuiCol_Border]             = { 0.16f,  0.16f,  0.22f,  0.55f };
    c[ImGuiCol_FrameBg]            = { 0.09f,  0.09f,  0.13f,  1.00f };
    c[ImGuiCol_FrameBgHovered]     = { 0.12f,  0.12f,  0.18f,  1.00f };
    c[ImGuiCol_FrameBgActive]      = { 0.16f,  0.16f,  0.23f,  1.00f };
    c[ImGuiCol_TitleBg]            = { 0.051f, 0.051f, 0.075f, 1.00f };
    c[ImGuiCol_TitleBgActive]      = { 0.051f, 0.051f, 0.075f, 1.00f };
    c[ImGuiCol_ScrollbarBg]        = { 0.04f,  0.04f,  0.06f,  1.00f };
    c[ImGuiCol_ScrollbarGrab]      = { 0.20f,  0.20f,  0.28f,  1.00f };
    c[ImGuiCol_SliderGrab]         = { 0.86f,  0.18f,  0.18f,  1.00f };
    c[ImGuiCol_SliderGrabActive]   = { 1.00f,  0.28f,  0.28f,  1.00f };
    c[ImGuiCol_Button]             = { 0.10f,  0.10f,  0.14f,  1.00f };
    c[ImGuiCol_ButtonHovered]      = { 0.14f,  0.14f,  0.20f,  1.00f };
    c[ImGuiCol_ButtonActive]       = { 0.86f,  0.18f,  0.18f,  1.00f };
    c[ImGuiCol_Header]             = { 0.11f,  0.11f,  0.17f,  1.00f };
    c[ImGuiCol_HeaderHovered]      = { 0.13f,  0.13f,  0.19f,  1.00f };
    c[ImGuiCol_HeaderActive]       = { 0.86f,  0.18f,  0.18f,  0.60f };
    c[ImGuiCol_Separator]          = { 0.16f,  0.16f,  0.22f,  0.70f };
    c[ImGuiCol_CheckMark]          = { 0.86f,  0.18f,  0.18f,  1.00f };
    c[ImGuiCol_Text]               = { 0.92f,  0.92f,  0.95f,  1.00f };
    c[ImGuiCol_TextDisabled]       = { 0.38f,  0.38f,  0.50f,  1.00f };
    c[ImGuiCol_ResizeGrip]         = { 0.86f,  0.18f,  0.18f,  0.25f };
    c[ImGuiCol_ResizeGripHovered]  = { 0.86f,  0.18f,  0.18f,  0.65f };
    c[ImGuiCol_ResizeGripActive]   = { 0.86f,  0.18f,  0.18f,  1.00f };
}

// ============================================================ WIDGETS ===

// iOS-style toggle switch. Returns current value.
static bool toggle_switch(const char* id, bool* v) {
    ImDrawList* dl  = ImGui::GetWindowDrawList();
    ImVec2 pos      = ImGui::GetCursorScreenPos();
    const float w   = 32.f, h = 16.f, r = h * 0.5f;

    ImU32 track = *v ? IM_COL32(220, 46, 46, 255) : IM_COL32(38, 38, 55, 255);
    dl->AddRectFilled(pos, { pos.x + w, pos.y + h }, track, r);
    dl->AddRect(pos, { pos.x + w, pos.y + h }, IM_COL32(0,0,0,55), r, 0, 0.9f);

    float tx = *v ? pos.x + w - r - 1.f : pos.x + r + 1.f;
    dl->AddCircleFilled({ tx, pos.y + r }, r - 2.f, IM_COL32(238, 238, 245, 255));

    ImGui::SetCursorScreenPos(pos);
    ImGui::InvisibleButton(id, { w, h });
    if (ImGui::IsItemClicked()) *v = !*v;
    ImGui::SetCursorScreenPos({ pos.x + w + 4.f, pos.y - 2.f }); // reset cursor
    return *v;
}

// Property row: label left, toggle right
static void prop_bool(const char* label, bool* v) {
    ImGui::PushID(label);
    ImGui::SetCursorPosX(18.f);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{ 0.82f, 0.82f, 0.90f, 1.f });
    ImGui::TextUnformatted(label);
    ImGui::PopStyleColor();
    ImGui::SameLine(452.f);
    toggle_switch("##v", v);
    ImGui::PopID();
    ImGui::Dummy({ 0.f, 1.f });
}

// Property row: label + slider
static void prop_slider_f(const char* label, float* v, float mn, float mx, const char* fmt) {
    ImGui::PushID(label);
    ImGui::SetCursorPosX(18.f);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{ 0.82f, 0.82f, 0.90f, 1.f });
    ImGui::TextUnformatted(label);
    ImGui::PopStyleColor();
    ImGui::SetCursorPosX(18.f);
    ImGui::SetNextItemWidth(462.f);
    ImGui::SliderFloat("##v", v, mn, mx, fmt);
    ImGui::PopID();
    ImGui::Dummy({ 0.f, 1.f });
}

// Content section header (gray uppercase label)
static void cs_header(const char* title) {
    ImGui::Dummy({ 0.f, 4.f });
    ImGui::SetCursorPosX(18.f);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{ 0.38f, 0.38f, 0.52f, 1.f });
    ImGui::TextUnformatted(title);
    ImGui::PopStyleColor();
    // Thin separator after header
    ImVec2 lp = ImGui::GetCursorScreenPos();
    ImGui::GetWindowDrawList()->AddLine({ lp.x + 18.f, lp.y }, { lp.x + 462.f, lp.y },
                                        IM_COL32(50, 50, 72, 170), 1.f);
    ImGui::Dummy({ 0.f, 5.f });
}

// Color picker row
static void prop_color(const char* label, float* col4) {
    ImGui::PushID(label);
    ImGui::SetCursorPosX(18.f);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{ 0.82f, 0.82f, 0.90f, 1.f });
    ImGui::TextUnformatted(label);
    ImGui::PopStyleColor();
    ImGui::SameLine(380.f);
    ImGui::SetNextItemWidth(100.f);
    ImGui::ColorEdit4("##v", col4,
        ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_AlphaBar |
        ImGuiColorEditFlags_NoInputs);
    ImGui::PopID();
    ImGui::Dummy({ 0.f, 1.f });
}

// VK code to readable string
static const char* key_name(int vk) {
    switch (vk) {
        case VK_RBUTTON:  return "RMB";
        case VK_LBUTTON:  return "LMB";
        case VK_MBUTTON:  return "MMB";
        case VK_XBUTTON1: return "MB4";
        case VK_XBUTTON2: return "MB5";
        case VK_SHIFT:    return "Shift";
        case VK_CONTROL:  return "Ctrl";
        case VK_MENU:     return "Alt";
        case VK_CAPITAL:  return "CapsLk";
        case VK_TAB:      return "Tab";
        case VK_SPACE:    return "Space";
        case VK_BACK:     return "Bksp";
        default:
            if (vk >= VK_F1 && vk <= VK_F12) {
                static char fbuf[8]; snprintf(fbuf, sizeof(fbuf), "F%d", vk - VK_F1 + 1);
                return fbuf;
            }
            if (vk >= 'A' && vk <= 'Z') {
                static char cbuf[2]{ (char)vk, 0 }; return cbuf;
            }
            return "?";
    }
}

// ============================================================ FOV CIRCLE ===
static void draw_fov_circle(float sw, float sh, float fov_deg) {
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    float cx = sw * 0.5f, cy = sh * 0.5f;
    // 1 degree ~ sh/90 pixels at ~90° vertical FOV
    float radius = fov_deg * (sh / 90.f);
    // Outer shadow ring
    dl->AddCircle({ cx, cy }, radius, IM_COL32(0, 0, 0, 55), 64, 2.8f);
    // Main ring (subtle white)
    dl->AddCircle({ cx, cy }, radius, IM_COL32(255, 255, 255, 65), 64, 1.0f);
}

// ============================================================ SKIN CONFIG ===
static SkinChangerSettings build_skins() {
    SkinChangerSettings s;
    s.enabled = true;
    // { def_index, paint_kit, seed, wear, stat_trak, name, rarity, category }
    s.skins = {
        // { def, kit, seed, wear, stattrak, name, rarity, category, icon_url }
        // ---- Rifles ----
        {  7,  490, 0, 0.001f, -1, "AK-47 | Redline",
           Rarity::Classified, WepCat::Rifle,
           "https://community.cloudflare.steamstatic.com/economy/image/-9a81dlWLwJ2UUGcVs_nsVtzdOEdtWwKGZZLQHTxDZ7I4D0xfgJmJ1Bn3fzpmj_sMXaEJxWGZHxuwbh10De5kqWJmJ2YmnVco6eLFXp5ndyxmqLNa9rdxDJobHnXkv_lVqPNnOFcX1dJXCg2sYi3-zJJBHlv8IFcK56cJMabNQ/360fx360f" },
        {  7,  344, 0, 0.001f, -1, "AK-47 | Fire Serpent",
           Rarity::Covert, WepCat::Rifle,
           "https://community.cloudflare.steamstatic.com/economy/image/-9a81dlWLwJ2UUGcVs_nsVtzdOEdtWwKGZZLQHTxDZ7I4D0xfgJmJ1Bn3fzpmj_sMXaEJxWGZHxuwbh10De5kqWJmJ2YmnVco6eLFXp5ndyxmqLNa9rdxDJobHnXkv_lVqPReVg8mZN7M-27DY78/360fx360f" },
        {  7,  906, 0, 0.001f, -1, "AK-47 | Wild Lotus",
           Rarity::Covert, WepCat::Rifle,
           "https://community.cloudflare.steamstatic.com/economy/image/-9a81dlWLwJ2UUGcVs_nsVtzdOEdtWwKGZZLQHTxDZ7I4D0xfgJmJ1Bn3fzpmj_sMXaEJxWGZHxuwbh10De5kqWJmJ2YmnVco6eLFXp5ndyxmqLNa9rdxDJobHnXkv_lVqPReVg8mZN7M-27DY78/360fx360f" },
        { 16,   38, 0, 0.001f, -1, "M4A4 | Howl",
           Rarity::Contraband, WepCat::Rifle,
           "https://community.cloudflare.steamstatic.com/economy/image/-9a81dlWLwJ2UUGcVs_nsVtzdOEdtWwKGZZLQHTxDZ7I4D0xfgJmJ1Bn3fzpmj_sMXaEJxWGZHxuwbh10De5kqWJmJ2YmnVco6eLFXp5ndyxmqLNa9rdxDJobHnXkv_lVqPReVg8mZN7M-27DY78/360fx360f" },
        { 16,  410, 0, 0.001f, -1, "M4A4 | Asiimov",           Rarity::Covert,     WepCat::Rifle,     "" },
        { 64,  418, 0, 0.001f, -1, "M4A1-S | Hyper Beast",     Rarity::Covert,     WepCat::Rifle,     "" },
        { 64,  677, 0, 0.001f, -1, "M4A1-S | Hot Rod",         Rarity::Classified, WepCat::Rifle,     "" },
        {  3,   38, 0, 0.001f, -1, "FAMAS | Afterimage",       Rarity::Restricted, WepCat::Rifle,     "" },
        { 27,  490, 0, 0.001f, -1, "Galil | Cerberus",         Rarity::Restricted, WepCat::Rifle,     "" },
        { 10,  490, 0, 0.001f, -1, "SCAR-20 | Bloodsport",     Rarity::Covert,     WepCat::Rifle,     "" },
        { 13,  380, 0, 0.001f, -1, "SG553 | Cyrex",            Rarity::Classified, WepCat::Rifle,     "" },
        // ---- Pistols ----
        {  1,  309, 0, 0.001f, -1, "Desert Eagle | Blaze",
           Rarity::Classified, WepCat::Pistol,
           "https://community.cloudflare.steamstatic.com/economy/image/-9a81dlWLwJ2UUGcVs_nsVtzdOEdtWwKGZZLQHTxDZ7I4D0xfgJmJ1Bn3fzpmj_sMXaEJxWGZHxuwbh10De5kqWJmJ2YmnVco6eLFXp5ndyxmqLNa9rdxDJobHnXkv_lVqPReVg8mZN7M-27DY78/360fx360f" },
        {  1,  490, 0, 0.001f, -1, "Desert Eagle | Printstream", Rarity::Covert,   WepCat::Pistol,    "" },
        {  4,  575, 0, 0.001f, -1, "Glock | Water Elemental",  Rarity::Restricted, WepCat::Pistol,    "" },
        {  4,   38, 0, 0.001f, -1, "Glock | Fade",             Rarity::Classified, WepCat::Pistol,    "" },
        { 32,  577, 0, 0.001f, -1, "USP-S | Kill Confirmed",   Rarity::Covert,     WepCat::Pistol,    "" },
        { 32,  490, 0, 0.001f, -1, "USP-S | Printstream",      Rarity::Covert,     WepCat::Pistol,    "" },
        { 61,  490, 0, 0.001f, -1, "P2000 | Corticera",        Rarity::Restricted, WepCat::Pistol,    "" },
        { 36,  490, 0, 0.001f, -1, "P250 | Asiimov",           Rarity::Classified, WepCat::Pistol,    "" },
        { 63,  490, 0, 0.001f, -1, "CZ75-Auto | Victoria",     Rarity::Classified, WepCat::Pistol,    "" },
        { 23,  490, 0, 0.001f, -1, "Five-SeveN | Angry Mob",   Rarity::Classified, WepCat::Pistol,    "" },
        // ---- Snipers ----
        { 60,  280, 0, 0.001f, -1, "AWP | Asiimov",
           Rarity::Covert, WepCat::Sniper,
           "https://community.cloudflare.steamstatic.com/economy/image/-9a81dlWLwJ2UUGcVs_nsVtzdOEdtWwKGZZLQHTxDZ7I4D0xfgJmJ1Bn3fzpmj_sMXaEJxWGZHxuwbh10De5kqWJmJ2YmnVco6eLFXp5ndyxmqLNa9rdxDJobHnXkv_lVqPReVg8mZN7M-27DY78/360fx360f" },
        { 60,   38, 0, 0.001f, -1, "AWP | Dragon Lore",        Rarity::Covert,     WepCat::Sniper,    "" },
        { 60,  410, 0, 0.001f, -1, "AWP | Neo-Noir",           Rarity::Covert,     WepCat::Sniper,    "" },
        { 40, 1012, 0, 0.001f, -1, "SSG 08 | Death Strike",    Rarity::Classified, WepCat::Sniper,    "" },
        { 11,  490, 0, 0.001f, -1, "SCAR-20 | Cyrex",          Rarity::Classified, WepCat::Sniper,    "" },
        // ---- SMGs ----
        { 24,  490, 0, 0.001f, -1, "MP9 | Hypnotic",           Rarity::Classified, WepCat::SMG,       "" },
        { 33,  490, 0, 0.001f, -1, "MP7 | Bloodsport",         Rarity::Covert,     WepCat::SMG,       "" },
        { 34,  490, 0, 0.001f, -1, "MAC-10 | Neon Rider",      Rarity::Covert,     WepCat::SMG,       "" },
        { 19,  490, 0, 0.001f, -1, "P90 | Asiimov",            Rarity::Covert,     WepCat::SMG,       "" },
        { 26,  490, 0, 0.001f, -1, "UMP-45 | Fade",            Rarity::Classified, WepCat::SMG,       "" },
        { 42,  490, 0, 0.001f, -1, "MP5-SD | Phosphor",        Rarity::Classified, WepCat::SMG,       "" },
        // ---- Knives ----
        { 500,  38, 0, 0.001f, -1, "Karambit | Fade",          Rarity::Knife,      WepCat::Knife,     "" },
        { 500, 410, 0, 0.001f, -1, "Karambit | Crimson Web",   Rarity::Knife,      WepCat::Knife,     "" },
        { 505,  38, 0, 0.001f, -1, "Butterfly | Fade",         Rarity::Knife,      WepCat::Knife,     "" },
        { 505, 268, 0, 0.001f, -1, "Butterfly | Marble Fade",  Rarity::Knife,      WepCat::Knife,     "" },
        { 507,  38, 0, 0.001f, -1, "Flip Knife | Fade",        Rarity::Knife,      WepCat::Knife,     "" },
        { 508,  38, 0, 0.001f, -1, "Gut Knife | Doppler",      Rarity::Knife,      WepCat::Knife,     "" },
        { 509,  38, 0, 0.001f, -1, "Huntsman | Fade",          Rarity::Knife,      WepCat::Knife,     "" },
        { 512,  38, 0, 0.001f, -1, "Falchion | Crimson Web",   Rarity::Knife,      WepCat::Knife,     "" },
        { 514,  38, 0, 0.001f, -1, "Bowie | Doppler",          Rarity::Knife,      WepCat::Knife,     "" },
        { 516,  38, 0, 0.001f, -1, "Shadow Daggers | Fade",    Rarity::Knife,      WepCat::Knife,     "" },
    };
    s.gloves = { 5027, 10006, 0, 0.001f, "Sport Gloves | Pandora's Box", true };
    s.apply_on_buy = true;
    return s;
}

// Rarity color lookup (memesense-style stripe)
static ImU32 rarity_color(Rarity r) {
    switch (r) {
        case Rarity::Consumer:   return IM_COL32(176, 195, 217, 255);
        case Rarity::Industrial: return IM_COL32( 94, 152, 217, 255);
        case Rarity::MilSpec:    return IM_COL32( 75, 105, 255, 255);
        case Rarity::Restricted: return IM_COL32(136,  71, 255, 255);
        case Rarity::Classified: return IM_COL32(211,  44, 230, 255);
        case Rarity::Covert:     return IM_COL32(235,  75,  75, 255);
        case Rarity::Contraband: return IM_COL32(228, 174,  57, 255);
        case Rarity::Knife:      return IM_COL32(228, 174,  57, 255);
        default:                 return IM_COL32(200, 200, 200, 255);
    }
}

// Float bar: 0=green → 0.4=orange → 1=red
static void draw_wear_bar(ImDrawList* dl, ImVec2 tl, float width, float wear) {
    float h = 4.f;
    // Background
    dl->AddRectFilled(tl, { tl.x + width, tl.y + h }, IM_COL32(30,30,40,200), 2.f);
    // Filled part
    float fw = width * std::min(wear, 1.f);
    uint8_t r = (uint8_t)(std::min(1.f, wear * 2.5f) * 220.f + 35.f);
    uint8_t g = (uint8_t)((1.f - std::min(1.f, wear * 2.f)) * 190.f + 40.f);
    dl->AddRectFilled(tl, { tl.x + fw, tl.y + h }, IM_COL32(r, g, 50, 255), 2.f);
}

// ============================================================ DRAW MENU ===
static void draw_menu(EspSettings& esp, AimbotSettings& aim,
                      SkinChangerSettings& skin,
                      int entity_count, uintptr_t client_base,
                      bool aimbot_active)
{
    static int page = 0; // 0=Players, 1=Aimbot, 2=Configs, 3=Info
    static bool s_binding = false;

    ImGui::SetNextWindowSize({ 660.f, 480.f }, ImGuiCond_Once);
    ImGui::SetNextWindowPos({ 80.f, 80.f },   ImGuiCond_Once);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, { 0.f, 0.f });
    ImGui::Begin("##scarface_wnd", nullptr,
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoResize   | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleVar();

    ImVec2 wpos = ImGui::GetWindowPos();
    ImDrawList* wdl = ImGui::GetWindowDrawList();

    // Top accent bar
    wdl->AddRectFilled(wpos, { wpos.x + 660.f, wpos.y + 2.f }, IM_COL32(220, 46, 46, 255));

    // ============================= SIDEBAR =============================
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4{ 0.057f, 0.057f, 0.082f, 1.f });
    ImGui::BeginChild("##sb", { 160.f, 0.f }, false,
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

    // Logo row
    ImGui::SetCursorPos({ 14.f, 14.f });
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{ 0.95f, 0.95f, 1.f, 1.f });
    ImGui::Text("SF");
    ImGui::PopStyleColor();
    ImGui::SameLine(0.f, 6.f);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 1.f);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{ 0.38f, 0.38f, 0.52f, 1.f });
    ImGui::TextUnformatted("[EXT]");
    ImGui::PopStyleColor();

    // Top separator
    ImGui::SetCursorPosY(40.f);
    {
        ImVec2 sp = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddLine(
            { sp.x + 10.f, sp.y }, { sp.x + 146.f, sp.y }, IM_COL32(50,50,70,200), 1.f);
    }
    ImGui::Dummy({ 0.f, 8.f });

    // --- nav item helper ---
    auto nav_item = [&](const char* label, int idx) {
        bool sel = (page == idx);
        ImVec2 ipos = ImGui::GetCursorScreenPos();
        if (sel)
            ImGui::GetWindowDrawList()->AddRectFilled(
                ipos, { ipos.x + 2.f, ipos.y + 26.f }, IM_COL32(220, 46, 46, 255));

        ImGui::PushStyleColor(ImGuiCol_Header,        sel
            ? ImVec4{ 0.11f, 0.11f, 0.17f, 1.f } : ImVec4{ 0.f, 0.f, 0.f, 0.f });
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4{ 0.09f, 0.09f, 0.14f, 1.f });
        ImGui::PushStyleColor(ImGuiCol_Text,          sel
            ? ImVec4{ 0.95f, 0.95f, 1.f, 1.f } : ImVec4{ 0.55f, 0.55f, 0.68f, 1.f });
        ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, { 0.f, 0.5f });
        ImGui::SetCursorPosX(10.f);
        if (ImGui::Selectable(label, sel, 0, { 148.f, 26.f })) page = idx;
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(3);
    };

    auto cat_lbl = [](const char* t) {
        ImGui::SetCursorPosX(12.f);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{ 0.35f, 0.35f, 0.50f, 1.f });
        ImGui::TextUnformatted(t);
        ImGui::PopStyleColor();
        ImGui::Dummy({ 0.f, 2.f });
    };

    auto nav_disabled = [](const char* label) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{ 0.28f, 0.28f, 0.38f, 1.f });
        ImGui::SetCursorPosX(10.f);
        ImGui::Selectable(label, false, ImGuiSelectableFlags_Disabled, { 148.f, 26.f });
        ImGui::PopStyleColor();
    };

    cat_lbl("VISUALS");
    nav_item("  Players", 0);
    nav_disabled("  World");

    ImGui::Dummy({ 0.f, 6.f });
    cat_lbl("COMBAT");
    nav_item("  Aimbot", 1);
    nav_disabled("  Triggerbot");

    ImGui::Dummy({ 0.f, 6.f });
    cat_lbl("SYSTEM");
    nav_item("  Configs", 2);
    nav_item("  Info", 3);

    // Status at bottom of sidebar
    {
        ImVec2 sz = ImGui::GetWindowSize();
        ImGui::SetCursorPos({ 10.f, sz.y - 32.f });
        bool active = aimbot_active && aim.enabled;
        ImGui::PushStyleColor(ImGuiCol_Text, active
            ? ImVec4{ 0.20f, 0.95f, 0.35f, 1.f } : ImVec4{ 0.35f, 0.35f, 0.48f, 1.f });
        ImGui::Text("  %s", active ? "LOCKED ON" : "standby");
        ImGui::PopStyleColor();
    }

    ImGui::EndChild();
    ImGui::PopStyleColor(); // sidebar ChildBg

    // Vertical divider
    wdl->AddLine({ wpos.x + 160.f, wpos.y + 2.f }, { wpos.x + 160.f, wpos.y + 480.f },
                 IM_COL32(50, 50, 72, 180), 1.f);

    ImGui::SameLine(0.f, 0.f);

    // ============================= CONTENT =============================
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4{ 0.f, 0.f, 0.f, 0.f });
    ImGui::BeginChild("##content", { 0.f, 0.f }, false,
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

    // Page title
    static const char* kTitles[] = { "Players", "Aimbot", "Configs", "Info" };
    ImGui::SetCursorPos({ 18.f, 14.f });
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{ 0.90f, 0.90f, 0.95f, 1.f });
    ImGui::Text("%s", kTitles[page < 4 ? page : 0]);
    ImGui::PopStyleColor();

    ImGui::SetCursorPosY(40.f);
    {
        ImVec2 lp = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddLine(
            lp, { lp.x + 480.f, lp.y }, IM_COL32(50,50,72,160), 1.f);
    }
    ImGui::Dummy({ 0.f, 8.f });

    // ==================== PAGE 0: PLAYERS / ESP ====================
    if (page == 0) {
        cs_header("VISIBILITY");
        prop_bool("ESP Enabled",   &esp.enabled);
        prop_bool("Enemy Only",    &esp.enemy_only);

        cs_header("ELEMENTS");
        prop_bool("Box ESP",       &esp.boxes);
        prop_bool("Skeleton",      &esp.skeleton);
        prop_bool("Names",         &esp.names);
        prop_bool("Health Bar",    &esp.health_bar);
        prop_bool("Armor Bar",     &esp.armor_text);
        prop_bool("Head Dot",      &esp.head_dot);
        prop_bool("Distance",      &esp.distance);
        prop_bool("Snap Lines",    &esp.snap_lines);

        cs_header("COLORS");
        prop_color("Box Color",      esp.box_color);
        prop_color("Skeleton Color", esp.skeleton_color);
        prop_color("Text Color",     esp.text_color);
        prop_color("Snap Color",     esp.snap_color);
    }

    // ==================== PAGE 1: AIMBOT ====================
    else if (page == 1) {
        cs_header("SWITCHES");
        prop_bool("Aimbot Enabled",  &aim.enabled);
        prop_bool("Silent Aim",      &aim.silent);
        prop_bool("Recoil Control",  &aim.rcs);
        prop_bool("Humanize",        &aim.humanize);
        prop_bool("FOV Circle",      &aim.fov_circle);

        cs_header("ACTIVATION");
        // Always-on vs hold key
        {
            ImGui::SetCursorPosX(18.f);
            int mode = aim.always_on ? 1 : 0;
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{ 0.82f,0.82f,0.90f,1.f });
            if (ImGui::RadioButton("Hold Key",  &mode, 0)) aim.always_on = false;
            ImGui::SameLine(0.f, 20.f);
            if (ImGui::RadioButton("Always On", &mode, 1)) aim.always_on = true;
            ImGui::PopStyleColor();
            ImGui::Dummy({ 0.f, 2.f });
        }

        // Key bind
        {
            ImGui::SetCursorPosX(18.f);
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{ 0.82f,0.82f,0.90f,1.f });
            ImGui::TextUnformatted("Activation Key");
            ImGui::PopStyleColor();
            ImGui::SameLine(360.f);
            char kbuf[32];
            snprintf(kbuf, sizeof(kbuf), s_binding ? " Press key... " : "[ %s ]", key_name(aim.key));
            if (ImGui::Button(kbuf, { 120.f, 22.f }))
                s_binding = true;
            if (s_binding) {
                for (int k = 1; k < 256; ++k) {
                    if (GetAsyncKeyState(k) & 1) {
                        if (k != VK_ESCAPE) aim.key = k;
                        s_binding = false;
                        break;
                    }
                }
            }
            ImGui::Dummy({ 0.f, 2.f });
        }

        cs_header("TARGET BONE");
        {
            struct BoneOpt { int idx; const char* name; };
            static constexpr BoneOpt kBones[] = {
                { 6, "Head"         },
                { 5, "Neck"         },
                { 4, "Spine Upper"  },
                { 3, "Spine Lower"  },
                { 0, "Pelvis"       },
                { 8, "Shoulder L"   },
                {13, "Shoulder R"   },
            };
            static constexpr int kBoneCount = static_cast<int>(std::size(kBones));

            static int sel = 0;
            for (int i = 0; i < kBoneCount; ++i)
                if (kBones[i].idx == aim.bone) { sel = i; break; }

            ImGui::SetCursorPosX(18.f);
            ImGui::SetNextItemWidth(462.f);
            if (ImGui::BeginCombo("##bone", kBones[sel].name)) {
                for (int i = 0; i < kBoneCount; ++i) {
                    bool is_sel = (sel == i);
                    if (ImGui::Selectable(kBones[i].name, is_sel))
                        sel = i;
                    if (is_sel) ImGui::SetItemDefaultFocus();
                }
                aim.bone = kBones[sel].idx;
                ImGui::EndCombo();
            }
            ImGui::Dummy({ 0.f, 2.f });
        }

        cs_header("BYPASS");
        prop_bool("SendInput Mode",  &aim.sendinput);
        prop_bool("Angular Cap",     &aim.angular_cap);
        prop_bool("Humanize",        &aim.humanize);

        cs_header("SETTINGS");
        prop_slider_f("FOV (degrees)", &aim.fov,         0.5f, 30.f,  "%.1f");
        prop_slider_f("Smooth",        &aim.smooth,      1.0f, 25.f,  "%.1f");
        prop_slider_f("Prediction",    &aim.prediction,  0.0f,  3.f,  "%.2f");
        prop_slider_f("RCS Scale",     &aim.rcs_scale,   0.0f,  2.f,  "%.2f");
        prop_slider_f("Sensitivity",   &aim.sensitivity, 0.1f,  5.f,  "%.2f");
        prop_slider_f("Angular Max °/s", &aim.angular_max, 60.f, 900.f, "%.0f");
    }

    // ==================== PAGE 2: CONFIGS ====================
    else if (page == 2) {
        // ---- Config file buttons ----
        cs_header("CONFIG FILE");
        {
            ImGui::SetCursorPosX(18.f);
            if (ImGui::Button("  Save Config  ", { 150.f, 26.f }))
                cfg_mgr::save(esp, aim);
            ImGui::SameLine(0.f, 8.f);
            if (ImGui::Button("  Load Config  ", { 150.f, 26.f }))
                cfg_mgr::load(esp, aim);
            ImGui::SameLine(0.f, 8.f);
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.08f,0.08f,0.11f,1.f });
            if (ImGui::Button("  Reset  ", { 80.f, 26.f })) {
                esp = EspSettings{}; aim = AimbotSettings{};
            }
            ImGui::PopStyleColor();
        }

        // ---- Skinchanger header + toggle ----
        cs_header("SKINCHANGER");
        prop_bool("Enabled##sk", &skin.enabled);

        // ---- Category tab bar ----
        static int sk_cat = 0; // 0=Rifles 1=Pistols 2=Snipers 3=SMGs 4=Knives 5=Gloves
        static const char* kCats[]    = { "Rifles","Pistols","Snipers","SMGs","Knives","Gloves" };
        static const WepCat kCatEnum[]= { WepCat::Rifle, WepCat::Pistol, WepCat::Sniper,
                                          WepCat::SMG,   WepCat::Knife,  WepCat::Glove };
        {
            ImGui::SetCursorPosX(18.f);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.f);
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, { 4.f, 0.f });
            for (int i = 0; i < 6; ++i) {
                bool sel = (sk_cat == i);
                if (sel) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.86f,0.18f,0.18f,1.f });
                else     ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.09f,0.09f,0.13f,1.f });
                if (ImGui::Button(kCats[i], { 72.f, 22.f })) sk_cat = i;
                ImGui::PopStyleColor();
                if (i < 5) ImGui::SameLine();
            }
            ImGui::PopStyleVar(2);
            ImGui::Dummy({ 0.f, 6.f });
        }

        // ---- Skin cards ----
        // Each card: 140×110px with rarity stripe, image, name, wear bar, stattrak badge
        static constexpr float kCardW = 140.f, kCardH = 110.f, kCardGap = 8.f;
        static constexpr float kImgSz  = 72.f;

        ImDrawList* cdl = ImGui::GetWindowDrawList();
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, { kCardGap, kCardGap });

        float avail_x  = 462.f;
        float cursor_x = 18.f;
        float cursor_y = ImGui::GetCursorPosY();
        int   col      = 0;
        int   cols     = static_cast<int>((avail_x + kCardGap) / (kCardW + kCardGap));
        if (cols < 1) cols = 1;

        // --- GLOVES TAB ---
        if (sk_cat == 5) {
            // Single glove card
            ImVec2 wpos2 = ImGui::GetWindowPos();
            ImVec2 card_tl = { wpos2.x + cursor_x, wpos2.y + cursor_y };
            ImVec2 card_br = { card_tl.x + kCardW,  card_tl.y + kCardH };

            // Card background
            cdl->AddRectFilled(card_tl, card_br, IM_COL32(14,14,20,255), 6.f);
            // Rarity stripe (gold for gloves)
            cdl->AddRectFilled(card_tl, { card_br.x, card_tl.y + 4.f },
                               IM_COL32(228,174,57,255), 6.f);
            cdl->AddRect(card_tl, card_br, IM_COL32(50,50,72,180), 6.f);

            // Image or placeholder
            ImTextureID tid = (ImTextureID)(void*)TexCache::get(skin.gloves.name, "");
            float img_x = card_tl.x + (kCardW - kImgSz) * 0.5f;
            float img_y = card_tl.y + 10.f;
            if (tid) {
                ImGui::SetCursorPos({ cursor_x + (kCardW - kImgSz) * 0.5f, cursor_y + 10.f });
                ImGui::Image(tid, { kImgSz, kImgSz });
            } else {
                cdl->AddRectFilled({ img_x, img_y }, { img_x + kImgSz, img_y + kImgSz },
                                   IM_COL32(228,174,57,25), 4.f);
                // Glove icon placeholder text
                ImGui::SetCursorPos({ cursor_x + 12.f, cursor_y + 32.f });
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{ 0.9f,0.68f,0.22f,0.9f });
                ImGui::TextUnformatted("GLOVES");
                ImGui::PopStyleColor();
            }

            // Name
            float name_y = cursor_y + 10.f + kImgSz + 4.f;
            ImGui::SetCursorPos({ cursor_x + 6.f, name_y });
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{ 0.95f,0.95f,1.f,1.f });
            const char* gn = skin.gloves.name.empty() ? "No Gloves" : skin.gloves.name.c_str();
            ImGui::TextUnformatted(gn);
            ImGui::PopStyleColor();

            // Wear bar
            float bar_y = cursor_y + 10.f + kImgSz + 20.f;
            draw_wear_bar(cdl, { card_tl.x + 8.f, card_tl.y + 10.f + kImgSz + 20.f },
                          kCardW - 16.f, skin.gloves.wear);

            // Enable toggle
            ImGui::SetCursorPos({ cursor_x + 6.f, cursor_y + 10.f + kImgSz + 28.f });
            toggle_switch("##glove_en", &skin.gloves.enabled);

            ImGui::Dummy({ kCardW, kCardH });
        }
        else {
            // Filter skins by category
            for (auto& e : skin.skins) {
                if (e.category != kCatEnum[sk_cat]) continue;

                ImVec2 wpos2    = ImGui::GetWindowPos();
                ImVec2 card_tl  = { wpos2.x + cursor_x, wpos2.y + cursor_y };
                ImVec2 card_br  = { card_tl.x + kCardW,  card_tl.y + kCardH };

                // Card bg
                cdl->AddRectFilled(card_tl, card_br, IM_COL32(14,14,20,255), 6.f);
                // Rarity stripe (top 4px)
                cdl->AddRectFilled(card_tl, { card_br.x, card_tl.y + 4.f },
                                   rarity_color(e.rarity), 6.f);
                // Border
                cdl->AddRect(card_tl, card_br, IM_COL32(50,50,72,160), 6.f);

                // Skin image or colored placeholder
                ImTextureID tid = (ImTextureID)(void*)TexCache::get(e.name, e.icon_url);
                float img_x = cursor_x + (kCardW - kImgSz) * 0.5f;
                float img_y = cursor_y + 8.f;
                if (tid) {
                    ImGui::SetCursorPos({ img_x, img_y });
                    ImGui::Image(tid, { kImgSz, kImgSz });
                } else {
                    // Colored placeholder with rarity gradient bg
                    ImU32 rc = rarity_color(e.rarity);
                    cdl->AddRectFilled({ card_tl.x + 8.f, card_tl.y + 8.f },
                                       { card_tl.x + kCardW - 8.f, card_tl.y + 8.f + kImgSz },
                                       (rc & 0x00FFFFFFu) | 0x28000000u, 4.f);
                    // Category silhouette placeholder text
                    ImGui::SetCursorPos({ img_x + 8.f, img_y + 22.f });
                    ImGui::PushStyleColor(ImGuiCol_Text,
                        ImVec4{ ((rc>>0)&0xFF)/255.f, ((rc>>8)&0xFF)/255.f,
                                ((rc>>16)&0xFF)/255.f, 0.9f });
                    ImGui::TextUnformatted(kCats[sk_cat]);
                    ImGui::PopStyleColor();
                }

                // Name (truncated)
                ImGui::SetCursorPos({ cursor_x + 5.f, cursor_y + 8.f + kImgSz + 2.f });
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{ 0.90f,0.90f,0.95f,1.f });
                // Show only the skin name part after " | "
                const char* disp = e.name.c_str();
                const char* pipe = strstr(disp, " | ");
                ImGui::PushItemWidth(kCardW - 10.f);
                ImGui::TextUnformatted(pipe ? pipe + 3 : disp);
                ImGui::PopItemWidth();
                ImGui::PopStyleColor();

                // Weapon name (dim)
                if (pipe) {
                    char wepname[32]{};
                    int len = static_cast<int>(pipe - disp);
                    snprintf(wepname, sizeof(wepname), "%.*s", len, disp);
                    ImGui::SetCursorPos({ cursor_x + 5.f, cursor_y + 8.f + kImgSz + 15.f });
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{ 0.4f,0.4f,0.55f,1.f });
                    ImGui::TextUnformatted(wepname);
                    ImGui::PopStyleColor();
                }

                // Wear bar
                float bar_y = card_tl.y + kCardH - 22.f;
                draw_wear_bar(cdl, { card_tl.x + 8.f, bar_y }, kCardW - 16.f, e.wear);

                // StatTrak badge
                if (e.stat_trak >= 0) {
                    cdl->AddRectFilled({ card_tl.x + 6.f, card_tl.y + kCardH - 18.f },
                                       { card_tl.x + 68.f, card_tl.y + kCardH - 6.f },
                                       IM_COL32(228,100,15,200), 3.f);
                    ImGui::SetCursorPos({ cursor_x + 8.f, cursor_y + kCardH - 17.f });
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{ 1.f,0.75f,0.3f,1.f });
                    ImGui::Text("ST  %d", e.stat_trak);
                    ImGui::PopStyleColor();
                } else {
                    // Wear text
                    ImGui::SetCursorPos({ cursor_x + 8.f, cursor_y + kCardH - 17.f });
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{ 0.5f,0.5f,0.65f,1.f });
                    ImGui::Text("%.4f", e.wear);
                    ImGui::PopStyleColor();
                }

                // Invisible button for the whole card area (for hover effect)
                ImGui::SetCursorPos({ cursor_x, cursor_y });
                ImGui::InvisibleButton(e.name.c_str(), { kCardW, kCardH });
                if (ImGui::IsItemHovered())
                    cdl->AddRect(card_tl, card_br, IM_COL32(220,46,46,160), 6.f, 0, 1.5f);

                // Advance grid position
                ++col;
                if (col >= cols) {
                    col       = 0;
                    cursor_x  = 18.f;
                    cursor_y += kCardH + kCardGap;
                } else {
                    cursor_x += kCardW + kCardGap;
                }
            }
            // Reserve space for the grid
            ImGui::SetCursorPos({ 18.f, cursor_y + (col > 0 ? kCardH + kCardGap : 0.f) });
        }
        ImGui::PopStyleVar();
    }

    // ==================== PAGE 3: INFO ====================
    else if (page == 3) {
        cs_header("RUNTIME");
        {
            ImGui::SetCursorPosX(18.f);
            ImGui::Text("client.dll  :  0x%llX", static_cast<unsigned long long>(client_base));
            ImGui::SetCursorPosX(18.f);
            ImGui::Text("Players     :  %d", entity_count);
            ImGui::SetCursorPosX(18.f);
            ImGui::Text("Aimbot      :  %s", aim.enabled ? "ON" : "off");
        }

        cs_header("HOTKEYS");
        {
            ImGui::SetCursorPosX(18.f); ImGui::BulletText("INSERT         toggle menu");
            ImGui::SetCursorPosX(18.f); ImGui::BulletText("RMB (default)  aimbot");
            ImGui::SetCursorPosX(18.f); ImGui::BulletText("SHIFT+F1       inject (loader)");
        }

        cs_header("BYPASS ACTIVE");
        {
            ImGui::SetCursorPosX(18.f);
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{ 0.20f,0.90f,0.35f,1.f });
            ImGui::BulletText("Direct syscalls  (NtRVM / NtWVM / NtOP)");
            ImGui::SetCursorPosX(18.f);
            ImGui::BulletText("Streamproof      (WDA_EXCLUDEFROMCAPTURE + WDA_MONITOR + DWM)");
            ImGui::SetCursorPosX(18.f);
            ImGui::BulletText("Thread hidden    (ThreadHideFromDebugger)");
            ImGui::SetCursorPosX(18.f);
            ImGui::BulletText("PE header wiped");
            ImGui::SetCursorPosX(18.f);
            ImGui::BulletText("XOR string obfuscation");
            ImGui::SetCursorPosX(18.f);
            ImGui::BulletText("SendInput aimbot (kernel HID pipeline, no angle write)");
            ImGui::SetCursorPosX(18.f);
            ImGui::BulletText("Angular velocity cap (no superhuman snaps)");
            ImGui::SetCursorPosX(18.f);
            ImGui::BulletText("Aimbot humanize  (Gaussian jitter + Poisson frame-skip)");
            ImGui::PopStyleColor();
        }

        cs_header("OFFSETS");
        {
            ImGui::SetCursorPosX(18.f);
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{ 0.38f,0.38f,0.52f,1.f });
            ImGui::TextUnformatted("Dump: a2x/cs2-dumper  2026-11-24");
            ImGui::SetCursorPosX(18.f);
            ImGui::TextUnformatted("Re-dump after every game update.");
            ImGui::PopStyleColor();
        }
    }

    ImGui::EndChild();
    ImGui::PopStyleColor(); // content ChildBg

    ImGui::End();
}

// ============================================================ LOCAL PAWN ===
static uintptr_t resolve_local_pawn(const Process& proc, uintptr_t client_base,
                                     uintptr_t local_ctrl)
{
    if (!local_ctrl) return 0;
    uintptr_t entity_list = proc.read<uintptr_t>(client_base + cfg::rva::dwEntityList);
    if (!entity_list) return 0;
    uint32_t pawn_h = proc.read<uint32_t>(local_ctrl + cfg::controller::m_hPlayerPawn);
    if (!pawn_h || pawn_h == 0xFFFFFFFF) return 0;
    uint32_t idx    = pawn_h & 0x7FFF;
    uintptr_t chunk = proc.read<uintptr_t>(entity_list + 0x10 + 8ULL * (idx >> 9));
    if (!chunk) return 0;
    return proc.read<uintptr_t>(chunk + 0x78ULL * (idx & 0x1FF));
}

// ============================================================ GAME LOOP ===
static void run(Process& proc, uintptr_t client_base, Overlay& overlay) {
    EspSettings          esp_s;
    AimbotSettings       aim_s;
    AimbotState          aim_state;
    SkinChangerSettings  skin_s = build_skins();

    // Texture cache (skin preview images)
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    TexCache::init(overlay.device(), overlay.ctx());

    // Try to load saved config
    cfg_mgr::load(esp_s, aim_s);

    push_style();

    // Global hotkey: INSERT toggles menu regardless of which window has focus.
    // RegisterHotKey is more reliable than GetAsyncKeyState when CS2 is fullscreen.
    static constexpr UINT kHotId = 0xF1;
    bool hotkey_ok = (RegisterHotKey(overlay.hwnd(), kHotId, 0, VK_INSERT) != 0);
    if (!hotkey_ok)
        printf("  [!] RegisterHotKey failed — using GetAsyncKeyState fallback\n");

    // Warn user if CS2 is likely fullscreen exclusive (overlay won't be visible)
    {
        DEVMODEW dm{}; dm.dmSize = sizeof(dm);
        EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &dm);
        RECT cr{}; GetClientRect(overlay.target(), &cr);
        bool maybe_fullscreen_exclusive =
            (cr.right != 0 && cr.right == (LONG)dm.dmPelsWidth &&
             cr.bottom == (LONG)dm.dmPelsHeight);
        // A simple heuristic — not 100% accurate but catches common case
        (void)maybe_fullscreen_exclusive;
        printf("  \033[93m[!] If menu is invisible: set CS2 to Borderless Windowed mode\033[0m\n");
        printf("  \033[93m[!] Menu toggle: INSERT key\033[0m\n\n");
    }

    bool show_menu = false;
    int  frame     = 0;

    while (overlay.poll_events()) {
        overlay.sync_to_target();
        overlay.begin_frame();

        // Check registered hotkey message first (most reliable)
        {
            MSG hk{};
            while (PeekMessageW(&hk, overlay.hwnd(), WM_HOTKEY, WM_HOTKEY, PM_REMOVE))
                if (LOWORD(hk.wParam) == kHotId) show_menu = !show_menu;
        }
        // Fallback: direct async key state (works without registered hotkey)
        if (!hotkey_ok && (GetAsyncKeyState(VK_INSERT) & 1))
            show_menu = !show_menu;

        // Allow mouse input through overlay only when menu is open
        LONG ex = GetWindowLongW(overlay.hwnd(), GWL_EXSTYLE);
        SetWindowLongW(overlay.hwnd(), GWL_EXSTYLE,
            show_menu ? (ex & ~WS_EX_TRANSPARENT) : (ex | WS_EX_TRANSPARENT));

        // === World state ===
        uintptr_t local_ctrl = proc.read<uintptr_t>(client_base + cfg::rva::dwLocalPlayerController);
        uintptr_t local_pawn = resolve_local_pawn(proc, client_base, local_ctrl);
        int local_team = local_pawn
            ? proc.read<uint8_t>(local_pawn + cfg::entity::m_iTeamNum) : 0;
        Matrix4x4 vp           = proc.read<Matrix4x4>(client_base + cfg::rva::dwViewMatrix);
        std::vector<PlayerData> players = read_players(proc, client_base, local_ctrl);

        Vec3 local_origin = local_pawn
            ? proc.read<Vec3>(local_pawn + cfg::pawn::m_vOldOrigin) : Vec3{};

        // === Features ===
        aimbot_tick(proc, client_base, local_pawn, local_team, players, aim_s, aim_state);

        if (esp_s.enabled)
            draw_esp(players, vp,
                     overlay.width(), overlay.height(),
                     local_team, esp_s, local_origin);

        // FOV circle
        if (aim_s.enabled && aim_s.fov_circle)
            draw_fov_circle(overlay.width(), overlay.height(), aim_s.fov);

        if (skin_s.enabled && local_pawn && (frame % 60) == 0)
            skinchanger_tick(proc, client_base, local_pawn, skin_s);

        // === Menu ===
        if (show_menu)
            draw_menu(esp_s, aim_s, skin_s,
                      static_cast<int>(players.size()),
                      client_base, aim_state.active);

        overlay.end_frame();
        ++frame;
        std::this_thread::sleep_for(std::chrono::microseconds(4000));
    }

    TexCache::shutdown();
    CoUninitialize();
}

// ============================================================ LOADER ===
static void show_loader() {
    HANDLE hcon = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD con_mode{};
    GetConsoleMode(hcon, &con_mode);
    SetConsoleMode(hcon, con_mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);

    COORD buf_size{ 130, 45 };
    SetConsoleScreenBufferSize(hcon, buf_size);
    SMALL_RECT win_rect{ 0, 0, 129, 44 };
    SetConsoleWindowInfo(hcon, TRUE, &win_rect);

    printf("\033[2J\033[H");

    // O G U Z B A B A 0 6  ASCII art — 7 rows, 10 characters
    static const char* art[10][7] = {
        // O
        {" $$$$ ","$$  $$","$$  $$","$$  $$","$$  $$","$$  $$"," $$$$ "},
        // G
        {" $$$$ ","$$    ","$$    ","$$ $$$","$$  $$","$$  $$"," $$$$$"},
        // U
        {"$$  $$","$$  $$","$$  $$","$$  $$","$$  $$","$$  $$"," $$$$ "},
        // Z
        {"$$$$$$","    $$","   $$ ","  $$  "," $$   ","$$    ","$$$$$$"},
        // B
        {"$$$$$ ","$$  $$","$$  $$","$$$$$ ","$$  $$","$$  $$","$$$$$ "},
        // A
        {" $$$  ","$$  $$","$$  $$","$$$$$$","$$  $$","$$  $$","$$  $$"},
        // B
        {"$$$$$ ","$$  $$","$$  $$","$$$$$ ","$$  $$","$$  $$","$$$$$ "},
        // A
        {" $$$  ","$$  $$","$$  $$","$$$$$$","$$  $$","$$  $$","$$  $$"},
        // 0
        {" $$$$ ","$$  $$","$$  $$","$$  $$","$$  $$","$$  $$"," $$$$ "},
        // 6
        {" $$$$ ","$$    ","$$    ","$$$$$ ","$$  $$","$$  $$"," $$$$ "},
    };

    printf("\n\n");
    for (int row = 0; row < 7; ++row) {
        printf("  ");
        for (int ch = 0; ch < 10; ++ch)
            printf("\033[92m%s\033[0m ", art[ch][row]);
        printf("\n");
    }

    printf("\n");
    printf("  \033[90m============================================================\033[0m\n\n");
    printf("  \033[93m               >>  SHIFT + F1  TO  INJECT  <<\033[0m\n\n");
    printf("  \033[90m============================================================\033[0m\n\n");
    printf("  \033[90mWaiting...\033[0m\n");

    while (true) {
        if ((GetAsyncKeyState(VK_SHIFT) & 0x8000) && (GetAsyncKeyState(VK_F1) & 0x8000)) {
            printf("\n  \033[92m[+] Injecting...\033[0m\n\n");
            Sleep(800);
            break;
        }
        Sleep(50);
    }
}

// ============================================================ WINMAIN ===
int WINAPI WinMain(HINSTANCE hinstance, HINSTANCE, LPSTR, int) {
    if (bypass::is_debugged()) return 0;
    bypass::hide_thread_from_debugger();

    AllocConsole();
    FILE* dummy{};
    freopen_s(&dummy, "CONOUT$", "w", stdout);
    SetConsoleTitleA("Program Manager");

    show_loader();
    bypass::wipe_pe_header();

    static constexpr auto s_sdl_class = XS("SDL_app");
    static constexpr auto s_cs2_title = XS("Counter-Strike 2");

    printf("  \033[90m[*] Waiting for target...\033[0m\n");
    Process proc;
    while (!proc.attach(reinterpret_cast<const wchar_t*>(L"cs2.exe")))
        std::this_thread::sleep_for(std::chrono::seconds(2));
    printf("  \033[92m[+] PID %lu attached\033[0m\n", proc.pid());

    uintptr_t client_base = 0;
    while (!client_base) {
        client_base = proc.module_base(reinterpret_cast<const wchar_t*>(L"client.dll"));
        if (!client_base) {
            printf("  \033[90m[~] module not loaded yet...\033[0m\n");
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }

    if (!proc.validate_module(client_base, 50 * 1024 * 1024)) {
        printf("  \033[91m[!] PE validation failed.\033[0m\n");
        MessageBoxA(nullptr, "Module PE validation failed.\nRe-dump offsets for your build.",
                    "Error", MB_ICONERROR);
        return 1;
    }
    printf("  \033[92m[+] base = 0x%llX\033[0m\n",
           static_cast<unsigned long long>(client_base));

    HWND cs2_hwnd = nullptr;
    while (!cs2_hwnd) {
        cs2_hwnd = FindWindowA(s_sdl_class.get(), s_cs2_title.get());
        if (!cs2_hwnd) cs2_hwnd = FindWindowA(nullptr, s_cs2_title.get());
        if (!cs2_hwnd)
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    printf("  \033[92m[+] window found\033[0m\n");

    Overlay overlay;
    if (!overlay.create(cs2_hwnd, hinstance)) {
        MessageBoxA(nullptr, "Overlay creation failed.", "Error", MB_ICONERROR);
        return 1;
    }

    bypass::cloak_window(overlay.hwnd());

    printf("  \033[92m[+] Active  |  INSERT = menu  |  RMB = aimbot  |  config loaded\033[0m\n\n");

    run(proc, client_base, overlay);
    return 0;
}
