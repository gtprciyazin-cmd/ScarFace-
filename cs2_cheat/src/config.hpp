#pragma once
#include <cstdint>

// All offsets from a2x/cs2-dumper, dump date 2026-11-24.
// client.dll base + RVA. Re-dump after every game update.
// Build verified on: (set this when you confirm offsets on your build)

namespace cfg {

// ---- global RVAs in client.dll ----
namespace rva {
    constexpr uintptr_t dwEntityList            = 0x2719FB0;
    constexpr uintptr_t dwLocalPlayerController = 0x2534700;
    constexpr uintptr_t dwLocalPlayerPawn       = 0x255D2B8;
    constexpr uintptr_t dwViewMatrix            = 0x2562990;
    constexpr uintptr_t dwViewAngles            = 0x2572F28;
    constexpr uintptr_t dwCSGOInput             = 0x2572890;
    constexpr uintptr_t dwGlowManager           = 0x255D390; // 0x2565BD0 raw from json = 0x25622D0? use dump value
    // dwGameEntitySystem_highestEntityIndex is an offset INTO the entity system struct
    constexpr uintptr_t dwHighestEntityIndex    = 8480;      // offset within entity system, not an RVA
} // namespace rva

// ---- C_BaseEntity (src/client_dll.cs) ----
namespace entity {
    constexpr uintptr_t m_CBodyComponent  = 0x030; // CBodyComponent*
    constexpr uintptr_t m_pGameSceneNode  = 0x330; // CGameSceneNode*
    constexpr uintptr_t m_iHealth         = 0x34C; // int32
    constexpr uintptr_t m_lifeState       = 0x354; // uint8  (0 = alive)
    constexpr uintptr_t m_iTeamNum        = 0x3E7; // uint8
    constexpr uintptr_t m_hOwnerEntity    = 0x520; // CHandle<C_BaseEntity>
} // namespace entity

// ---- CGameSceneNode ----
namespace scene_node {
    constexpr uintptr_t m_vecAbsOrigin = 0xC8; // VectorWS (world-space feet)
} // namespace scene_node

// ---- CSkeletonInstance (inherits CGameSceneNode; m_pGameSceneNode IS this for player pawns) ----
namespace skeleton {
    constexpr uintptr_t m_modelState = 0x140; // CModelState (by value)
} // namespace skeleton

// ---- CModelState bone data ----
// Pointer to bone matrix array: read<ptr>(scene_node + skeleton::m_modelState + 0x80)
// Each bone: 32 bytes, position (Vec3) at byte 0.
// CONFIRM on your build: scan for the bone data pointer at this offset; the character
// model bones should produce plausible world-space positions.
namespace model_state {
    constexpr uintptr_t bone_array_ptr = 0x80; // ptr to CBoneData[] within CModelState
    constexpr uintptr_t bone_stride    = 0x20; // 32 bytes per bone
} // namespace model_state

// CS2 player model bone indices (default rig; verify on T/CT model you care about)
namespace bone {
    constexpr int head      = 6;
    constexpr int neck      = 5;
    constexpr int spine2    = 4;
    constexpr int spine1    = 3;
    constexpr int pelvis    = 0;
    constexpr int arm_upper_l = 8;
    constexpr int arm_upper_r = 13;
    constexpr int arm_lower_l = 9;
    constexpr int arm_lower_r = 14;
    constexpr int hand_l    = 10;
    constexpr int hand_r    = 15;
    constexpr int leg_upper_l = 22;
    constexpr int leg_upper_r = 25;
    constexpr int leg_lower_l = 23;
    constexpr int leg_lower_r = 26;
    constexpr int foot_l    = 24;
    constexpr int foot_r    = 27;
} // namespace bone

// ---- C_BasePlayerPawn ----
namespace pawn {
    constexpr uintptr_t m_pWeaponServices   = 0x12F0; // CPlayer_WeaponServices*
    constexpr uintptr_t v_angle             = 0x13A8; // QAngle (client-predicted view angles)
    constexpr uintptr_t m_vOldOrigin        = 0x14A4; // Vector (feet, interpolated)
    constexpr uintptr_t m_vecViewOffset     = 0x0F60; // CNetworkViewOffsetVector (+z = eye height ~64)
} // namespace pawn

// ---- C_CSPlayerPawnBase ----
namespace pawn_base {
    constexpr uintptr_t m_flFlashMaxAlpha   = 0x150C;
    constexpr uintptr_t m_flFlashDuration   = 0x1510;
} // namespace pawn_base

// ---- C_CSPlayerPawn ----
namespace cs_pawn {
    constexpr uintptr_t m_pAimPunchServices = 0x1598; // CCSPlayer_AimPunchServices*
    constexpr uintptr_t m_bIsScoped         = 0x1ED0; // bool
    constexpr uintptr_t m_ArmorValue        = 0x1F00; // int32
    constexpr uintptr_t m_angEyeAngles      = 0x3630; // QAngle (server-confirmed eye angles)
} // namespace cs_pawn

// ---- CCSPlayer_AimPunchServices ----
namespace aim_punch {
    // Accumulated aim punch (recoil) angle. Multiply by 2 when compensating.
    constexpr uintptr_t m_predictableBaseAngle = 0x50; // QAngle
} // namespace aim_punch

// ---- CPlayer_WeaponServices (CCSPlayer_WeaponServices) ----
namespace weapon_services {
    constexpr uintptr_t m_hActiveWeapon = 0x60; // CHandle<C_BasePlayerWeapon>
    constexpr uintptr_t m_hMyWeapons    = 0x48; // C_NetworkUtlVectorBase<CHandle<>>
} // namespace weapon_services

// ---- CCSPlayerController ----
namespace controller {
    constexpr uintptr_t m_bIsLocalPlayerController = 0x790;
    constexpr uintptr_t m_hPawn                    = 0x6BC; // CHandle<C_BasePlayerPawn>
    constexpr uintptr_t m_hPlayerPawn              = 0x92C; // CHandle<C_CSPlayerPawn>
    constexpr uintptr_t m_sSanitizedPlayerName     = 0x878; // CUtlString (ptr to char*)
    constexpr uintptr_t m_iPawnHealth              = 0x938; // uint32 (cached)
    constexpr uintptr_t m_iPawnArmor               = 0x93C; // int32
} // namespace controller

// ---- Weapon skin (C_EconEntity hierarchy) ----
// Fallback fields are written to override the equipped skin client-side.
namespace skin {
    constexpr uintptr_t m_AttributeManager  = 0x1290; // C_AttributeContainer (in C_EconEntity)
    constexpr uintptr_t m_Item              = 0x050;  // C_EconItemView (within C_AttributeContainer)
    constexpr uintptr_t m_iItemDefIndex     = 0x1BA;  // uint16 (within C_EconItemView)
    constexpr uintptr_t m_iEntityQuality    = 0x1BC;  // int32
    constexpr uintptr_t m_nFallbackPaintKit = 0x18A8; // int32
    constexpr uintptr_t m_nFallbackSeed     = 0x18AC; // int32
    constexpr uintptr_t m_flFallbackWear    = 0x18B0; // float32
    constexpr uintptr_t m_nFallbackStatTrak = 0x18B4; // int32
    // For gloves: same layout but on the C_CSPlayerPawn::m_EconGloves at 0x17A0
    constexpr uintptr_t m_EconGloves        = 0x17A0; // C_EconItemView (in C_CSPlayerPawn)
} // namespace skin

// ---- EntitySpottedState_t (for glow/spotted) ----
namespace spotted {
    constexpr uintptr_t m_bSpottedByMask   = 0x1EB8 + 0x0C; // uint32[2] bitmask within pawn
} // namespace spotted

// ---- Runtime tunables (not offsets) ----
namespace settings {
    // Aimbot
    constexpr float aimbot_fov        = 5.0f;   // degrees, crosshair FOV limit
    constexpr float aimbot_smooth     = 8.0f;   // higher = slower snap
    constexpr bool  aimbot_rcs        = true;   // compensate aim punch
    // ESP
    constexpr float esp_max_distance  = 1000.f; // units, skip farther players
    // Keys
    constexpr int   key_aimbot        = VK_RBUTTON; // right mouse
    constexpr int   key_menu          = VK_INSERT;
} // namespace settings

} // namespace cfg
