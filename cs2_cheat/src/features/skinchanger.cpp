#include "skinchanger.hpp"
#include "../config.hpp"
#include <algorithm>

static void apply_skin(const Process& proc, uintptr_t weapon_ptr, const SkinEntry& e) {
    if (!weapon_ptr) return;

    // m_AttributeManager is at weapon_ptr + 0x1290 (C_EconEntity layout)
    // Within it, m_Item is at +0x50 -> C_EconItemView
    // The fallback fields are directly on the entity, not inside the item view:
    proc.write<int>(weapon_ptr + cfg::skin::m_nFallbackPaintKit, e.paint_kit);
    proc.write<int>(weapon_ptr + cfg::skin::m_nFallbackSeed,     e.seed);
    proc.write<float>(weapon_ptr + cfg::skin::m_flFallbackWear,  e.wear);

    if (e.stat_trak >= 0) {
        proc.write<int>(weapon_ptr + cfg::skin::m_nFallbackStatTrak, e.stat_trak);
        // Set quality to strange (3) so the counter shows
        proc.write<int>(weapon_ptr + cfg::skin::m_AttributeManager
                        + cfg::skin::m_Item + cfg::skin::m_iEntityQuality,
                        3);
    } else {
        proc.write<int>(weapon_ptr + cfg::skin::m_nFallbackStatTrak, -1);
        proc.write<int>(weapon_ptr + cfg::skin::m_AttributeManager
                        + cfg::skin::m_Item + cfg::skin::m_iEntityQuality,
                        e.quality);
    }
}

static const SkinEntry* find_entry(const std::vector<SkinEntry>& skins, uint16_t def) {
    for (const SkinEntry& e : skins)
        if (e.def_index == def) return &e;
    return nullptr;
}

void skinchanger_tick(const Process& proc,
                      uintptr_t client_base,
                      uintptr_t local_pawn_ptr,
                      const SkinChangerSettings& s)
{
    if (!s.enabled || s.skins.empty() || !local_pawn_ptr) return;

    uintptr_t entity_list = proc.read<uintptr_t>(client_base + cfg::rva::dwEntityList);
    if (!entity_list) return;

    // Iterate all weapons the local player holds (m_hMyWeapons vector)
    uintptr_t wsvc = proc.read<uintptr_t>(local_pawn_ptr + cfg::pawn::m_pWeaponServices);
    if (!wsvc) return;

    // CCSPlayer_WeaponServices::m_hMyWeapons at +0x48
    // C_NetworkUtlVectorBase layout: data ptr at +0x0, count at +0x10 (uint32)
    uintptr_t weapons_data = proc.read<uintptr_t>(wsvc + cfg::weapon_services::m_hMyWeapons);
    int weapons_count      = proc.read<int>(wsvc + cfg::weapon_services::m_hMyWeapons + 0x10);

    weapons_count = std::clamp(weapons_count, 0, 64);
    for (int i = 0; i < weapons_count; ++i) {
        uint32_t handle = proc.read<uint32_t>(weapons_data + 4ULL * i);
        if (!handle || handle == 0xFFFFFFFF) continue;

        uint32_t idx   = handle & 0x7FFF;
        uintptr_t chunk = proc.read<uintptr_t>(entity_list + 0x10 + 8ULL * (idx >> 9));
        if (!chunk) continue;
        uintptr_t weapon_ptr = proc.read<uintptr_t>(chunk + 0x78ULL * (idx & 0x1FF));
        if (!weapon_ptr) continue;

        // Read definition index
        uintptr_t item_view = weapon_ptr + cfg::skin::m_AttributeManager + cfg::skin::m_Item;
        uint16_t def_idx = proc.read<uint16_t>(item_view + cfg::skin::m_iItemDefIndex);
        if (!def_idx) continue;

        const SkinEntry* e = find_entry(s.skins, def_idx);
        if (e) apply_skin(proc, weapon_ptr, *e);
    }

    // Gloves: C_CSPlayerPawn::m_EconGloves at 0x17A0 (C_EconItemView inline)
    // Fallback glove skin: write directly to glove item view fields
    // Glove def indices are in the 5000+ range (e.g. 5027 = Sport Gloves)
    // Check if any skin entry is a glove
    for (const SkinEntry& e : s.skins) {
        if (e.def_index < 4968) continue; // glove def indices start around 4968+
        // Write fallback fields relative to the m_EconGloves inline item view
        // These are written directly on the pawn's glove item, not a separate entity
        uintptr_t glove_base = local_pawn_ptr + cfg::skin::m_EconGloves;
        proc.write<uint16_t>(glove_base + cfg::skin::m_iItemDefIndex, e.def_index);
        proc.write<int>(glove_base + 0x108, e.paint_kit);  // fallback_paintkit within C_EconItemView (approx)
        proc.write<int>(glove_base + 0x10C, e.seed);
        proc.write<float>(glove_base + 0x110, e.wear);
        // Note: glove fallback offsets within C_EconItemView are unconfirmed.
        // If gloves don't update, use ce_dump to find m_nFallbackPaintKit relative to m_EconGloves.
        break;
    }
}
