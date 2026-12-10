#include "process.hpp"
#include "config.hpp"
#include "math.hpp"
#include "overlay.hpp"
#include "sdk/entity.hpp"
#include "features/esp.hpp"
#include "features/aimbot.hpp"
#include "features/skinchanger.hpp"
#include "imgui.h"
#include <thread>
#include <chrono>
#include <cstdio>

// ---- Skin config (edit this for your desired skins) ----
static SkinChangerSettings build_skins() {
    SkinChangerSettings s;
    s.enabled = true;
    // Format: def_index, paint_kit, seed, wear, stat_trak (-1=off), quality
    // Examples (verify def_index + paint_kit in item_game.txt or CS2 skin DB):
    s.skins = {
        { 7,   490, 0, 0.001f, -1, 0 }, // AK-47  | Redline-ish example
        { 16,  38,  0, 0.001f, -1, 0 }, // M4A4   | example
        { 60,  280, 0, 0.001f, -1, 0 }, // AWP    | example
        { 1,   490, 0, 0.001f, -1, 0 }, // Desert Eagle | example
        // Add gloves: uncomment and set correct def_index
        // { 5027, 10006, 0, 0.001f, -1, 0 }, // Sport Gloves | Pandora's Box
    };
    return s;
}

// ---- Find CS2 window ----
static HWND find_cs2_window() {
    HWND hw = FindWindowA("SDL_app", "Counter-Strike 2");
    if (!hw) hw = FindWindowA(nullptr, "Counter-Strike 2");
    return hw;
}

// ---- Main loop ----
static void run(Process& proc, uintptr_t client_base, Overlay& overlay) {
    EspSettings      esp_s;
    AimbotSettings   aim_s;
    AimbotState      aim_state;
    SkinChangerSettings skin_s = build_skins();

    aim_s.fov    = cfg::settings::aimbot_fov;
    aim_s.smooth = cfg::settings::aimbot_smooth;
    aim_s.rcs    = cfg::settings::aimbot_rcs;
    aim_s.key    = cfg::settings::key_aimbot;

    bool show_menu = false;
    int  frame = 0;

    while (overlay.poll_events()) {
        overlay.sync_to_target();
        overlay.begin_frame();

        // ---- Read world state ----
        uintptr_t local_ctrl = proc.read<uintptr_t>(client_base + cfg::rva::dwLocalPlayerController);
        uint32_t  pawn_h     = proc.read<uint32_t>(local_ctrl + cfg::controller::m_hPlayerPawn);
        uintptr_t entity_list = proc.read<uintptr_t>(client_base + cfg::rva::dwEntityList);
        uintptr_t local_pawn = 0;
        if (pawn_h && entity_list) {
            uint32_t idx = pawn_h & 0x7FFF;
            uintptr_t chunk = proc.read<uintptr_t>(entity_list + 0x10 + 8ULL * (idx >> 9));
            if (chunk) local_pawn = proc.read<uintptr_t>(chunk + 0x78ULL * (idx & 0x1FF));
        }

        int local_team = local_pawn
            ? proc.read<uint8_t>(local_pawn + cfg::entity::m_iTeamNum) : 0;

        Matrix4x4 vp = proc.read<Matrix4x4>(client_base + cfg::rva::dwViewMatrix);

        std::vector<PlayerData> players = read_players(proc, client_base, local_ctrl);

        // ---- Features ----
        aimbot_tick(proc, client_base, local_pawn, local_team, players, aim_s, aim_state);

        if (esp_s.enabled)
            draw_esp(players, vp, overlay.width(), overlay.height(), local_team, esp_s);

        // Run skinchanger every 60 frames (doesn't need per-frame precision)
        if (skin_s.enabled && local_pawn && (frame % 60) == 0)
            skinchanger_tick(proc, client_base, local_pawn, skin_s);

        // ---- Menu (INSERT to toggle) ----
        if (GetAsyncKeyState(cfg::settings::key_menu) & 1)
            show_menu = !show_menu;

        if (show_menu) {
            ImGui::SetNextWindowSize({ 350, 400 }, ImGuiCond_Once);
            ImGui::Begin("cs2_cheat", nullptr,
                         ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);

            if (ImGui::CollapsingHeader("ESP", ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::Checkbox("Enabled##esp",   &esp_s.enabled);
                ImGui::Checkbox("Boxes",           &esp_s.boxes);
                ImGui::Checkbox("Health bar",      &esp_s.health_bar);
                ImGui::Checkbox("Names",           &esp_s.names);
                ImGui::Checkbox("Skeleton",        &esp_s.skeleton);
                ImGui::Checkbox("Enemy only",      &esp_s.enemy_only);
            }

            if (ImGui::CollapsingHeader("Aimbot", ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::Checkbox("Enabled##aim",    &aim_s.enabled);
                ImGui::Checkbox("Silent aim",      &aim_s.silent);
                ImGui::Checkbox("RCS",             &aim_s.rcs);
                ImGui::SliderFloat("FOV",          &aim_s.fov,    0.5f, 30.f, "%.1f deg");
                ImGui::SliderFloat("Smooth",       &aim_s.smooth, 1.f,  25.f, "%.1f");
            }

            if (ImGui::CollapsingHeader("Skinchanger")) {
                ImGui::Checkbox("Enabled##skin",   &skin_s.enabled);
                ImGui::Text("Edit build_skins() in main.cpp to configure.");
            }

            ImGui::Separator();
            ImGui::Text("Local team: %d  |  Entities: %d", local_team, (int)players.size());
            ImGui::Text("client.dll: 0x%llX", (unsigned long long)client_base);

            ImGui::End();
        }

        overlay.end_frame();
        ++frame;

        // ~240 iterations/sec cap
        std::this_thread::sleep_for(std::chrono::microseconds(4000));
    }
}

int WINAPI WinMain(HINSTANCE hinstance, HINSTANCE, LPSTR, int) {
    // Wait for cs2.exe to appear
    Process proc;
    printf("[cs2_cheat] Waiting for cs2.exe...\n");
    while (!proc.attach(L"cs2.exe")) {
        std::this_thread::sleep_for(std::chrono::seconds(2));
    }
    printf("[cs2_cheat] Attached PID %lu\n", proc.pid());

    uintptr_t client_base = proc.module_base(L"client.dll");
    if (!client_base) {
        MessageBoxA(nullptr, "client.dll not found. Wait for the game to fully load.", "cs2_cheat", MB_OK);
        return 1;
    }

    // Sanity check: validate client.dll looks like a real PE
    if (!proc.validate_module(client_base, 50 * 1024 * 1024)) {
        MessageBoxA(nullptr, "client.dll failed PE validation. Wrong process or build mismatch.", "cs2_cheat", MB_OK);
        return 1;
    }

    printf("[cs2_cheat] client.dll base: 0x%llX\n", (unsigned long long)client_base);

    HWND cs2_hwnd = find_cs2_window();
    if (!cs2_hwnd) {
        MessageBoxA(nullptr, "CS2 window not found (looking for 'Counter-Strike 2'). "
                              "Start the game to main menu first.", "cs2_cheat", MB_OK);
        return 1;
    }

    Overlay overlay;
    if (!overlay.create(cs2_hwnd, hinstance)) {
        MessageBoxA(nullptr, "Failed to create overlay (D3D11 / DXGI error).", "cs2_cheat", MB_OK);
        return 1;
    }

    run(proc, client_base, overlay);
    return 0;
}
