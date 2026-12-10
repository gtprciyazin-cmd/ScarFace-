#pragma once
#include "../process.hpp"
#include "../math.hpp"
#include "../config.hpp"
#include <array>
#include <string>
#include <vector>

// Snapshot of one player's data, read once per frame.
struct PlayerData {
    uintptr_t controller_ptr{};
    uintptr_t pawn_ptr{};

    bool  alive{};
    int   team{};         // 2 = T, 3 = CT
    int   health{};
    int   armor{};
    bool  scoped{};
    float flash_alpha{};  // 0..255

    Vec3  origin{};       // feet (m_vOldOrigin)
    Vec3  head_pos{};     // origin + eye_height from m_vecViewOffset z

    // Bone data: positions in world space.
    // Populated only if read_bones() succeeded; fall back to head_pos if empty.
    std::array<Vec3, 32> bones{};
    bool bones_valid{};

    std::string name{};

    uintptr_t weapon_handle{};
    uintptr_t weapon_ptr{};   // resolved entity pointer

    bool valid() const { return pawn_ptr && alive && health > 0 && health <= 100; }
};

// Resolves a CHandle<T> value to an entity pointer.
// handle is the raw 32-bit value from memory.
// entity_list is read<ptr>(client + rva::dwEntityList).
inline uintptr_t resolve_handle(uint32_t handle, uintptr_t entity_list,
                                 const Process& proc) {
    if (!handle || handle == 0xFFFFFFFF) return 0;
    uint32_t index = handle & 0x7FFF;
    if (!index) return 0;

    // CS2 entity list: array of 512-entity chunk pointers.
    // Skip first 0x10 bytes (list header), then index into chunk array.
    uintptr_t chunk = proc.read<uintptr_t>(entity_list + 0x10 + 8ULL * (index >> 9));
    if (!chunk) return 0;
    return proc.read<uintptr_t>(chunk + 0x78ULL * (index & 0x1FF));
}

// Reads one player's bone positions via the skeleton instance chain.
// Returns false if any pointer in the chain is null/invalid.
inline bool read_bones(const Process& proc, uintptr_t scene_node,
                       std::array<Vec3, 32>& out) {
    if (!scene_node) return false;
    // scene_node IS the CSkeletonInstance for player pawns.
    // CSkeletonInstance::m_modelState at +0x140 (by value).
    // Bone matrix array pointer at model_state_base + 0x80.
    uintptr_t model_state_base = scene_node + cfg::skeleton::m_modelState;
    uintptr_t bone_array = proc.read<uintptr_t>(model_state_base + cfg::model_state::bone_array_ptr);
    if (!bone_array) return false;

    for (int i = 0; i < 32; ++i) {
        // Each bone: position Vec3 at byte 0 of the 32-byte record.
        uintptr_t record = bone_array + static_cast<uintptr_t>(i) * cfg::model_state::bone_stride;
        out[i] = proc.read<Vec3>(record);
        if (!out[i].is_finite()) {
            out[i] = {};
        }
    }
    return true;
}

// Reads all players from the entity list. Returns up to 64 entries (10 max in-game, but scan 64).
inline std::vector<PlayerData> read_players(
    const Process& proc, uintptr_t client_base,
    uintptr_t local_controller_ptr)
{
    uintptr_t entity_list = proc.read<uintptr_t>(client_base + cfg::rva::dwEntityList);
    if (!entity_list) return {};

    // Highest valid index (capped at 64 for speed; standard CS2 max is 64 players + bots)
    int max_index = 64;

    std::vector<PlayerData> players;
    players.reserve(16);

    for (int i = 1; i < max_index; ++i) {
        uintptr_t chunk = proc.read<uintptr_t>(entity_list + 0x10 + 8ULL * (i >> 9));
        if (!chunk) continue;
        uintptr_t ctrl = proc.read<uintptr_t>(chunk + 0x78ULL * (i & 0x1FF));
        if (!ctrl || ctrl == local_controller_ptr) continue;

        // Resolve pawn handle
        uint32_t pawn_handle = proc.read<uint32_t>(ctrl + cfg::controller::m_hPlayerPawn);
        uintptr_t pawn = resolve_handle(pawn_handle, entity_list, proc);
        if (!pawn) continue;

        PlayerData p;
        p.controller_ptr = ctrl;
        p.pawn_ptr       = pawn;

        p.health = proc.read<int>(pawn + cfg::entity::m_iHealth);
        if (p.health <= 0 || p.health > 100) continue;

        p.alive      = proc.read<uint8_t>(pawn + cfg::entity::m_lifeState) == 0;
        p.team       = proc.read<uint8_t>(pawn + cfg::entity::m_iTeamNum);
        p.armor      = proc.read<int>(pawn + cfg::cs_pawn::m_ArmorValue);
        p.scoped     = proc.read<bool>(pawn + cfg::cs_pawn::m_bIsScoped);
        p.flash_alpha = proc.read<float>(pawn + cfg::pawn_base::m_flFlashMaxAlpha);

        p.origin = proc.read<Vec3>(pawn + cfg::pawn::m_vOldOrigin);
        if (!p.origin.is_finite()) continue;

        // Eye height from m_vecViewOffset (z component of a Vector at +0xF60; skip x,y = 8 bytes)
        float eye_z = proc.read<float>(pawn + cfg::pawn::m_vecViewOffset + 8);
        if (!std::isfinite(eye_z) || eye_z < 1.f || eye_z > 100.f) eye_z = 64.f;
        p.head_pos = p.origin + Vec3{0.f, 0.f, eye_z};

        // Name via controller
        uintptr_t name_ptr = proc.read<uintptr_t>(ctrl + cfg::controller::m_sSanitizedPlayerName);
        if (name_ptr) p.name = proc.read_string(name_ptr, 32);

        // Active weapon
        uintptr_t wsvc = proc.read<uintptr_t>(pawn + cfg::pawn::m_pWeaponServices);
        if (wsvc) {
            p.weapon_handle = proc.read<uint32_t>(wsvc + cfg::weapon_services::m_hActiveWeapon);
            p.weapon_ptr    = resolve_handle(static_cast<uint32_t>(p.weapon_handle), entity_list, proc);
        }

        // Bones
        uintptr_t scene_node = proc.read<uintptr_t>(pawn + cfg::entity::m_pGameSceneNode);
        p.bones_valid = scene_node && read_bones(proc, scene_node, p.bones);

        players.push_back(p);
    }
    return players;
}
