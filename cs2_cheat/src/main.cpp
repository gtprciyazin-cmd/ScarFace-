#include "process.hpp"
#include "config.hpp"
#include "math.hpp"
#include "overlay.hpp"
#include "sdk/entity.hpp"
#include "features/esp.hpp"
#include "features/aimbot.hpp"
#include "features/skinchanger.hpp"
#include "bypass/obfuscate.hpp"
#include "bypass/evasion.hpp"
#include "imgui.h"
#include <thread>
#include <chrono>
#include <cstdio>
#include <array>

// ------------------------------------------------------------------ style ---
static void push_style() {
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowRounding   = 8.f;
    st.FrameRounding    = 4.f;
    st.ScrollbarRounding = 4.f;
    st.GrabRounding     = 4.f;
    st.TabRounding      = 4.f;
    st.WindowBorderSize = 1.f;
    st.FrameBorderSize  = 0.f;
    st.ItemSpacing      = { 8.f, 6.f };
    st.FramePadding     = { 8.f, 4.f };
    st.WindowPadding    = { 12.f, 10.f };

    ImVec4* c = st.Colors;
    c[ImGuiCol_WindowBg]         = { 0.08f, 0.08f, 0.10f, 0.97f };
    c[ImGuiCol_ChildBg]          = { 0.10f, 0.10f, 0.13f, 1.00f };
    c[ImGuiCol_PopupBg]          = { 0.08f, 0.08f, 0.10f, 0.97f };
    c[ImGuiCol_Border]           = { 0.25f, 0.25f, 0.30f, 0.60f };
    c[ImGuiCol_FrameBg]          = { 0.14f, 0.14f, 0.18f, 1.00f };
    c[ImGuiCol_FrameBgHovered]   = { 0.20f, 0.20f, 0.26f, 1.00f };
    c[ImGuiCol_FrameBgActive]    = { 0.26f, 0.26f, 0.34f, 1.00f };
    c[ImGuiCol_TitleBg]          = { 0.06f, 0.06f, 0.08f, 1.00f };
    c[ImGuiCol_TitleBgActive]    = { 0.78f, 0.18f, 0.18f, 1.00f }; // red accent
    c[ImGuiCol_MenuBarBg]        = { 0.10f, 0.10f, 0.13f, 1.00f };
    c[ImGuiCol_ScrollbarBg]      = { 0.06f, 0.06f, 0.08f, 1.00f };
    c[ImGuiCol_ScrollbarGrab]    = { 0.30f, 0.30f, 0.38f, 1.00f };
    c[ImGuiCol_SliderGrab]       = { 0.86f, 0.20f, 0.20f, 1.00f };
    c[ImGuiCol_SliderGrabActive] = { 1.00f, 0.30f, 0.30f, 1.00f };
    c[ImGuiCol_Button]           = { 0.20f, 0.20f, 0.26f, 1.00f };
    c[ImGuiCol_ButtonHovered]    = { 0.78f, 0.18f, 0.18f, 1.00f };
    c[ImGuiCol_ButtonActive]     = { 0.60f, 0.12f, 0.12f, 1.00f };
    c[ImGuiCol_Header]           = { 0.78f, 0.18f, 0.18f, 0.40f };
    c[ImGuiCol_HeaderHovered]    = { 0.78f, 0.18f, 0.18f, 0.65f };
    c[ImGuiCol_HeaderActive]     = { 0.78f, 0.18f, 0.18f, 1.00f };
    c[ImGuiCol_Separator]        = { 0.25f, 0.25f, 0.30f, 0.80f };
    c[ImGuiCol_Tab]              = { 0.14f, 0.14f, 0.18f, 1.00f };
    c[ImGuiCol_TabHovered]       = { 0.78f, 0.18f, 0.18f, 0.80f };
    c[ImGuiCol_TabActive]        = { 0.78f, 0.18f, 0.18f, 1.00f };
    c[ImGuiCol_TabUnfocused]     = { 0.10f, 0.10f, 0.14f, 1.00f };
    c[ImGuiCol_TabUnfocusedActive] = { 0.50f, 0.12f, 0.12f, 1.00f };
    c[ImGuiCol_CheckMark]        = { 0.86f, 0.20f, 0.20f, 1.00f };
    c[ImGuiCol_Text]             = { 0.92f, 0.92f, 0.92f, 1.00f };
    c[ImGuiCol_TextDisabled]     = { 0.45f, 0.45f, 0.50f, 1.00f };
    c[ImGuiCol_ResizeGrip]       = { 0.78f, 0.18f, 0.18f, 0.40f };
    c[ImGuiCol_ResizeGripHovered]= { 0.78f, 0.18f, 0.18f, 0.80f };
    c[ImGuiCol_ResizeGripActive] = { 0.78f, 0.18f, 0.18f, 1.00f };
}

// ------------------------------------------------------------------ helper: toggle button ---
static bool toggle_button(const char* label, bool* value, ImVec2 size = {0,0}) {
    bool on = *value;
    if (on) {
        ImGui::PushStyleColor(ImGuiCol_Button,        {0.78f,0.18f,0.18f,1.f});
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, {0.90f,0.25f,0.25f,1.f});
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,  {0.65f,0.14f,0.14f,1.f});
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button,        {0.18f,0.18f,0.22f,1.f});
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, {0.25f,0.25f,0.30f,1.f});
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,  {0.30f,0.30f,0.38f,1.f});
    }
    bool clicked = ImGui::Button(label, size);
    if (clicked) *value = !*value;
    ImGui::PopStyleColor(3);
    return clicked;
}

// ------------------------------------------------------------------ helper: section header ---
static void section(const char* title) {
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{0.86f,0.20f,0.20f,1.f});
    ImGui::TextUnformatted(title);
    ImGui::PopStyleColor();
    ImGui::PushStyleColor(ImGuiCol_Separator, ImVec4{0.78f,0.18f,0.18f,0.70f});
    ImGui::Separator();
    ImGui::PopStyleColor();
    ImGui::Spacing();
}

// ------------------------------------------------------------------ skin config ---
static SkinChangerSettings build_skins() {
    SkinChangerSettings s;
    s.enabled = true;
    // def_index, paint_kit, seed, wear, stat_trak, name
    // Find paint kit IDs at csgostash.com or items_game.txt
    s.skins = {
        { 7,   490, 0, 0.001f, -1, "AK-47 | Redline"        },
        { 16,   38, 0, 0.001f, -1, "M4A4 | Howl"            },
        { 60,  280, 0, 0.001f, -1, "AWP | Asiimov"          },
        { 1,   490, 0, 0.001f, -1, "Desert Eagle | Blaze"   },
        { 4,   575, 0, 0.001f, -1, "Glock | Water Elemental"},
        { 64,  418, 0, 0.001f, -1, "M4A1-S | Hyper Beast"   },
    };
    // Gloves: def_index 5027 = Sport Gloves, paint_kit 10006 = Pandora's Box
    s.gloves = { 5027, 10006, 0, 0.001f, "Sport Gloves | Pandora's Box" };
    return s;
}

// ------------------------------------------------------------------ draw menu ---
static void draw_menu(EspSettings& esp, AimbotSettings& aim,
                      SkinChangerSettings& skin,
                      int entity_count, uintptr_t client_base,
                      bool aimbot_active)
{
    ImGui::SetNextWindowSize({ 440.f, 480.f }, ImGuiCond_Once);
    ImGui::SetNextWindowPos({ 60.f, 60.f }, ImGuiCond_Once);

    ImGui::Begin("  cs2_cheat  v1.0", nullptr,
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoBringToFrontOnFocus);

    // Title bar status strip
    {
        ImVec2 wpos  = ImGui::GetWindowPos();
        ImVec2 wsize = ImGui::GetWindowSize();
        float bar_h  = 3.f;
        ImGui::GetWindowDrawList()->AddRectFilled(
            wpos,
            { wpos.x + wsize.x, wpos.y + bar_h },
            IM_COL32(220, 50, 50, 255));
    }

    if (ImGui::BeginTabBar("##tabs")) {

        // ======================================================= ESP tab
        if (ImGui::BeginTabItem("  ESP  ")) {
            section("Visibility");
            toggle_button("ESP On/Off", &esp.enabled, {120.f, 28.f});
            ImGui::SameLine();
            toggle_button("Enemy Only", &esp.enemy_only, {120.f, 28.f});

            section("Elements");
            ImGui::Columns(2, nullptr, false);
            ImGui::Checkbox("Boxes",      &esp.boxes);
            ImGui::Checkbox("Skeleton",   &esp.skeleton);
            ImGui::Checkbox("Names",      &esp.names);
            ImGui::NextColumn();
            ImGui::Checkbox("Health Bar", &esp.health_bar);
            ImGui::Checkbox("Distance",   &esp.distance);
            ImGui::Columns(1);

            section("Colors");
            ImGui::ColorEdit4("Box color",      esp.box_color,      ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar);
            ImGui::SameLine();
            ImGui::ColorEdit4("Skeleton color", esp.skeleton_color, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar);
            ImGui::SameLine();
            ImGui::ColorEdit4("Text color",     esp.text_color,     ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar);

            ImGui::EndTabItem();
        }

        // ======================================================= Aimbot tab
        if (ImGui::BeginTabItem("  Aimbot  ")) {
            section("Control");
            toggle_button("Aimbot On/Off", &aim.enabled, {120.f, 28.f});
            ImGui::SameLine();
            toggle_button("Silent Aim",    &aim.silent,  {120.f, 28.f});
            ImGui::SameLine();
            toggle_button("RCS",           &aim.rcs,     {80.f,  28.f});

            section("Settings");
            ImGui::SliderFloat("FOV",    &aim.fov,    0.5f, 30.f, "%.1f deg");
            ImGui::SliderFloat("Smooth", &aim.smooth, 1.0f, 25.f, "%.1f");

            static const char* bone_names[] = {
                "Head (6)", "Neck (5)", "Spine2 (4)", "Chest (3)"
            };
            static const int bone_vals[] = { 6, 5, 4, 3 };
            static int bone_sel = 0;
            ImGui::Combo("Target bone", &bone_sel, bone_names, 4);
            aim.bone = bone_vals[bone_sel];

            section("Status");
            ImGui::TextColored(
                aimbot_active ? ImVec4{0.2f,1.f,0.2f,1.f} : ImVec4{0.6f,0.6f,0.6f,1.f},
                aimbot_active ? "[ LOCKED ]" : "[ idle ]");
            ImGui::TextDisabled("Hold RMB to aim");

            ImGui::EndTabItem();
        }

        // ======================================================= Skinchanger tab
        if (ImGui::BeginTabItem("  Skins  ")) {
            section("Skinchanger");
            toggle_button("Enabled##sk", &skin.enabled, {120.f, 28.f});

            section("Weapons");
            if (ImGui::BeginTable("skins_tbl", 3,
                ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                ImGuiTableFlags_SizingStretchProp))
            {
                ImGui::TableSetupColumn("Weapon",    ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("Paint Kit", ImGuiTableColumnFlags_WidthFixed, 80.f);
                ImGui::TableSetupColumn("Wear",      ImGuiTableColumnFlags_WidthFixed, 60.f);
                ImGui::TableHeadersRow();

                for (SkinEntry& e : skin.skins) {
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::TextUnformatted(e.name.empty() ? "?" : e.name.c_str());
                    ImGui::TableSetColumnIndex(1);
                    ImGui::Text("%d", e.paint_kit);
                    ImGui::TableSetColumnIndex(2);
                    ImGui::Text("%.3f", e.wear);
                }
                ImGui::EndTable();
            }

            section("Gloves");
            if (skin.gloves.def_index) {
                ImGui::Text("Model: %s", skin.gloves.name.empty() ? "?" : skin.gloves.name.c_str());
                ImGui::SameLine();
                ImGui::TextDisabled("[def %u]", skin.gloves.def_index);
            } else {
                ImGui::TextDisabled("No glove configured");
            }
            ImGui::TextDisabled("Edit build_skins() in main.cpp to change skins.");

            ImGui::EndTabItem();
        }

        // ======================================================= Info tab
        if (ImGui::BeginTabItem("  Info  ")) {
            section("Runtime");
            ImGui::Text("client.dll : 0x%llX", (unsigned long long)client_base);
            ImGui::Text("Entities   : %d", entity_count);

            section("Hotkeys");
            ImGui::BulletText("INSERT       - Toggle menu");
            ImGui::BulletText("Right Mouse  - Aimbot");

            section("Offsets");
            ImGui::TextDisabled("Dump: a2x/cs2-dumper  2026-11-24");
            ImGui::TextDisabled("Re-dump after every game update.");

            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }
    ImGui::End();
}

// ------------------------------------------------------------------ resolve local pawn ---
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

// ------------------------------------------------------------------ main loop ---
static void run(Process& proc, uintptr_t client_base, Overlay& overlay) {
    EspSettings      esp_s;
    AimbotSettings   aim_s;
    AimbotState      aim_state;
    SkinChangerSettings skin_s = build_skins();

    aim_s.fov    = 5.f;
    aim_s.smooth = 8.f;
    aim_s.rcs    = true;
    aim_s.key    = VK_RBUTTON;

    // Default ESP colors (RGBA 0..1)
    esp_s.box_color[0]      = 0.86f; esp_s.box_color[1]      = 0.20f;
    esp_s.box_color[2]      = 0.20f; esp_s.box_color[3]      = 1.00f;
    esp_s.skeleton_color[0] = 1.00f; esp_s.skeleton_color[1] = 1.00f;
    esp_s.skeleton_color[2] = 1.00f; esp_s.skeleton_color[3] = 0.70f;
    esp_s.text_color[0]     = 1.00f; esp_s.text_color[1]     = 1.00f;
    esp_s.text_color[2]     = 1.00f; esp_s.text_color[3]     = 0.90f;

    push_style();

    bool show_menu = false;
    int  frame     = 0;

    while (overlay.poll_events()) {
        overlay.sync_to_target();
        overlay.begin_frame();

        // Toggle menu
        if (GetAsyncKeyState(VK_INSERT) & 1)
            show_menu = !show_menu;

        // Allow mouse input through the overlay only while the menu is open
        LONG ex = GetWindowLongW(overlay.hwnd(), GWL_EXSTYLE);
        if (show_menu)
            SetWindowLongW(overlay.hwnd(), GWL_EXSTYLE, ex & ~WS_EX_TRANSPARENT);
        else
            SetWindowLongW(overlay.hwnd(), GWL_EXSTYLE, ex | WS_EX_TRANSPARENT);

        // ---- World state ----
        uintptr_t local_ctrl = proc.read<uintptr_t>(client_base + cfg::rva::dwLocalPlayerController);
        uintptr_t local_pawn = resolve_local_pawn(proc, client_base, local_ctrl);
        int local_team = local_pawn
            ? proc.read<uint8_t>(local_pawn + cfg::entity::m_iTeamNum) : 0;
        Matrix4x4 vp = proc.read<Matrix4x4>(client_base + cfg::rva::dwViewMatrix);
        std::vector<PlayerData> players = read_players(proc, client_base, local_ctrl);

        // ---- Features ----
        aimbot_tick(proc, client_base, local_pawn, local_team, players, aim_s, aim_state);

        Vec3 local_origin = local_pawn
            ? proc.read<Vec3>(local_pawn + cfg::pawn::m_vOldOrigin) : Vec3{};

        if (esp_s.enabled)
            draw_esp(players, vp, overlay.width(), overlay.height(), local_team, esp_s, local_origin);

        if (skin_s.enabled && local_pawn && (frame % 60) == 0)
            skinchanger_tick(proc, client_base, local_pawn, skin_s);

        // ---- Menu ----
        if (show_menu)
            draw_menu(esp_s, aim_s, skin_s,
                      static_cast<int>(players.size()),
                      client_base, aim_state.active);

        overlay.end_frame();
        ++frame;
        std::this_thread::sleep_for(std::chrono::microseconds(4000));
    }
}

// ------------------------------------------------------------------ loader splash ---
static void show_loader() {
    HANDLE hcon = GetStdHandle(STD_OUTPUT_HANDLE);

    // Enable ANSI escape codes on Windows 10+
    DWORD con_mode{};
    GetConsoleMode(hcon, &con_mode);
    SetConsoleMode(hcon, con_mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);

    // Resize console: 130 cols × 45 rows
    COORD buf_size{ 130, 45 };
    SetConsoleScreenBufferSize(hcon, buf_size);
    SMALL_RECT win_rect{ 0, 0, 129, 44 };
    SetConsoleWindowInfo(hcon, TRUE, &win_rect);

    // Clear screen
    printf("\033[2J\033[H");

    // ASCII art for O G U Z B A B A 0 6  — each letter: 7 rows × 6 chars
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
    printf("  \033[90m%s\033[0m\n",
           "======================================================================");
    printf("\n");
    printf("  \033[93m                   >> SHIFT+F1 TO INJECT <<\033[0m\n");
    printf("\n");
    printf("  \033[90m%s\033[0m\n",
           "======================================================================");
    printf("\n\n");
    printf("  \033[90mWaiting...\033[0m\n");

    // Block until SHIFT+F1
    while (true) {
        if ((GetAsyncKeyState(VK_SHIFT) & 0x8000) && (GetAsyncKeyState(VK_F1) & 0x8000)) {
            printf("\n  \033[92m[+] Injecting...\033[0m\n\n");
            Sleep(800);
            break;
        }
        Sleep(50);
    }
}

// ------------------------------------------------------------------ WinMain ---
int WINAPI WinMain(HINSTANCE hinstance, HINSTANCE, LPSTR, int) {
    // Anti-analysis: bail if a debugger is attached
    if (bypass::is_debugged()) return 0;

    // Hide main thread from debugger / VAC thread scanner
    bypass::hide_thread_from_debugger();

    AllocConsole();
    FILE* dummy{};
    freopen_s(&dummy, "CONOUT$", "w", stdout);
    SetConsoleTitleA("Program Manager");

    // Show splash screen and wait for SHIFT+F1 to inject
    show_loader();

    // Wipe own PE header after all init (makes signature scans harder)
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
        MessageBoxA(nullptr,
            "Module PE validation failed.\nRe-dump offsets for your build.",
            "Error", MB_ICONERROR);
        return 1;
    }
    printf("  \033[92m[+] base = 0x%llX\033[0m\n", (unsigned long long)client_base);

    HWND cs2_hwnd = nullptr;
    while (!cs2_hwnd) {
        // Use obfuscated strings — not plain literals in .rdata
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

    // Hide overlay from OBS/capture and taskbar/Alt+Tab
    bypass::cloak_window(overlay.hwnd());

    printf("  \033[92m[+] Active  |  INSERT = menu  |  RMB = aimbot\033[0m\n\n");

    run(proc, client_base, overlay);
    return 0;
}
