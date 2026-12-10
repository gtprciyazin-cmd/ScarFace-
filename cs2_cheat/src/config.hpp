#pragma once
#include <cstdint>

// All offsets from a2x/cs2-dumper, dump date 2026-11-24.
// client.dll base + RVA. Re-dump after every game update.

namespace cfg {

// ---- Global RVAs in client.dll ----
namespace rva {
    constexpr uintptr_t dwEntityList            = 0x2719FB0;
    constexpr uintptr_t dwLocalPlayerController = 0x2534700;
    constexpr uintptr_t dwLocalPlayerPawn       = 0x255D2B8;
    constexpr uintptr_t dwViewMatrix            = 0x2562990;
    constexpr uintptr_t dwViewAngles            = 0x2572F28;
    constexpr uintptr_t dwCSGOInput             = 0x2572890;
} // namespace rva

// ---- C_BaseEntity ----
namespace entity {
    constexpr uintptr_t m_CBodyComponent  = 0x030;
    constexpr uintptr_t m_pGameSceneNode  = 0x330;
    constexpr uintptr_t m_iHealth         = 0x34C;
    constexpr uintptr_t m_lifeState       = 0x354; // uint8, 0 = alive
    constexpr uintptr_t m_iTeamNum        = 0x3E7; // uint8
    constexpr uintptr_t m_hOwnerEntity    = 0x520;
} // namespace entity

// ---- CGameSceneNode ----
namespace scene_node {
    constexpr uintptr_t m_vecAbsOrigin = 0xC8;
} // namespace scene_node

// ---- CSkeletonInstance (IS the scene node for player pawns) ----
namespace skeleton {
    constexpr uintptr_t m_modelState = 0x140; // CModelState (by value)
} // namespace skeleton

// ---- CModelState bone data ----
// bone_array_ptr: read<ptr>(scene_node + m_modelState + bone_array_ptr) -> CBoneData[]
// Each bone: position (Vec3) at byte 0, 32 bytes per record.
// CONFIRM: pattern scan or ReClass on CSkeletonInstance if bones mismatch.
namespace model_state {
    constexpr uintptr_t bone_array_ptr = 0x80;
    constexpr uintptr_t bone_stride    = 0x20;
} // namespace model_state

// Player bone indices (default T/CT rig)
namespace bone {
    constexpr int head        = 6;
    constexpr int neck        = 5;
    constexpr int spine2      = 4;
    constexpr int spine1      = 3;
    constexpr int pelvis      = 0;
    constexpr int arm_upper_l = 8;
    constexpr int arm_upper_r = 13;
    constexpr int arm_lower_l = 9;
    constexpr int arm_lower_r = 14;
    constexpr int hand_l      = 10;
    constexpr int hand_r      = 15;
    constexpr int leg_upper_l = 22;
    constexpr int leg_upper_r = 25;
    constexpr int leg_lower_l = 23;
    constexpr int leg_lower_r = 26;
    constexpr int foot_l      = 24;
    constexpr int foot_r      = 27;
} // namespace bone

// ---- C_BasePlayerPawn ----
namespace pawn {
    constexpr uintptr_t m_pWeaponServices   = 0x12F0;
    constexpr uintptr_t v_angle             = 0x13A8; // QAngle
    constexpr uintptr_t m_vOldOrigin        = 0x14A4;
    constexpr uintptr_t m_vecViewOffset     = 0x0F60; // z = eye height
} // namespace pawn

// ---- C_CSPlayerPawnBase ----
namespace pawn_base {
    constexpr uintptr_t m_flFlashMaxAlpha = 0x150C;
    constexpr uintptr_t m_flFlashDuration = 0x1510;
} // namespace pawn_base

// ---- C_CSPlayerPawn ----
namespace cs_pawn {
    constexpr uintptr_t m_pAimPunchServices = 0x1598;
    constexpr uintptr_t m_bIsScoped         = 0x1ED0;
    constexpr uintptr_t m_ArmorValue        = 0x1F00;
    constexpr uintptr_t m_angEyeAngles      = 0x3630;
    constexpr uintptr_t m_EconGloves        = 0x17A0; // C_EconItemView (inline)
} // namespace cs_pawn

// ---- CCSPlayer_AimPunchServices ----
namespace aim_punch {
    constexpr uintptr_t m_predictableBaseAngle = 0x50; // QAngle
} // namespace aim_punch

// ---- CPlayer_WeaponServices ----
namespace weapon_services {
    constexpr uintptr_t m_hMyWeapons    = 0x48; // C_NetworkUtlVectorBase<CHandle<>>
    constexpr uintptr_t m_hActiveWeapon = 0x60;
} // namespace weapon_services

// ---- CCSPlayerController ----
namespace controller {
    constexpr uintptr_t m_bIsLocalPlayerController = 0x790;
    constexpr uintptr_t m_hPawn                    = 0x6BC;
    constexpr uintptr_t m_hPlayerPawn              = 0x92C;
    constexpr uintptr_t m_sSanitizedPlayerName     = 0x878; // CUtlString (ptr to char*)
    constexpr uintptr_t m_iPawnHealth              = 0x938;
    constexpr uintptr_t m_iPawnArmor               = 0x93C;
} // namespace controller

// ---- C_EconItemView ----
namespace econ_item {
    constexpr uintptr_t m_iItemDefinitionIndex = 0x1BA; // uint16
    constexpr uintptr_t m_iEntityQuality       = 0x1BC; // int32
    constexpr uintptr_t m_iEntityLevel         = 0x1C0; // uint32
    constexpr uintptr_t m_iItemID              = 0x1C8; // uint64
    constexpr uintptr_t m_iItemIDHigh          = 0x1D0; // uint32 (0xFFFFFFFF = use fallback)
    constexpr uintptr_t m_iItemIDLow           = 0x1D4; // uint32
    constexpr uintptr_t m_bInitialized         = 0x1E8; // bool
} // namespace econ_item

// ---- C_AttributeContainer ----
namespace attr_container {
    constexpr uintptr_t m_Item = 0x50; // C_EconItemView (inline)
} // namespace attr_container

// ---- C_EconEntity (weapon entities) ----
namespace econ_entity {
    constexpr uintptr_t m_AttributeManager  = 0x1290; // C_AttributeContainer
    constexpr uintptr_t m_nFallbackPaintKit = 0x18A8;
    constexpr uintptr_t m_nFallbackSeed     = 0x18AC;
    constexpr uintptr_t m_flFallbackWear    = 0x18B0;
    constexpr uintptr_t m_nFallbackStatTrak = 0x18B4;
} // namespace econ_entity

} // namespace cfg
