#include "skinchanger.hpp"
#include "../config.hpp"
#include <algorithm>

// item_view_base: address of the C_EconItemView struct (inline, not a pointer).
// Forces the game client to use fallback (local) values instead of Steam inventory.
static void force_fallback(const Process& proc, uintptr_t item_view_base) {
    // Setting m_iItemIDHigh to 0xFFFFFFFF makes the game treat this as
    // a "no Steam item" and fall back to the m_nFallback* fields.
    proc.write<uint32_t>(item_view_base + cfg::econ_item::m_iItemIDHigh, 0xFFFFFFFF);
    proc.write<uint32_t>(item_view_base + cfg::econ_item::m_iItemIDLow,  0xFFFFFFFF);
    proc.write<bool>    (item_view_base + cfg::econ_item::m_bInitialized, true);
}

static void apply_weapon_skin(const Process& proc, uintptr_t weapon_ptr,
                               const SkinEntry& e) {
    if (!weapon_ptr) return;

    // Write fallback fields directly on the C_EconEntity
    proc.write<int>  (weapon_ptr + cfg::econ_entity::m_nFallbackPaintKit, e.paint_kit);
    proc.write<int>  (weapon_ptr + cfg::econ_entity::m_nFallbackSeed,     e.seed);
    proc.write<float>(weapon_ptr + cfg::econ_entity::m_flFallbackWear,    e.wear);
    proc.write<int>  (weapon_ptr + cfg::econ_entity::m_nFallbackStatTrak,
                      e.stat_trak >= 0 ? e.stat_trak : -1);

    // Force item view to use fallback
    uintptr_t item_view = weapon_ptr
        + cfg::econ_entity::m_AttributeManager
        + cfg::attr_container::m_Item;

    force_fallback(proc, item_view);

    // Quality: 3 = strange (shows StatTrak counter), 0 = normal
    int quality = (e.stat_trak >= 0) ? 3 : 0;
    proc.write<int>(item_view + cfg::econ_item::m_iEntityQuality, quality);
}

static void apply_glove_skin(const Process& proc, uintptr_t pawn_ptr,
                              const GloveEntry& g) {
    if (!pawn_ptr || !g.def_index) return;

    // m_EconGloves is an inline C_EconItemView on the pawn at 0x17A0.
    uintptr_t glove_view = pawn_ptr + cfg::cs_pawn::m_EconGloves;

    proc.write<uint16_t>(glove_view + cfg::econ_item::m_iItemDefinitionIndex, g.def_index);
    proc.write<int>     (glove_view + cfg::econ_item::m_iEntityQuality, 3);
    force_fallback(proc, glove_view);

    // Glove paint/wear: stored differently from weapons (no m_nFallback* on glove entity).
    // The simplest reliable approach is writing to the NetworkedDynamicAttributes
    // attribute list, which requires parsing CAttributeList -- complex.
    // For now: def_index + fallback override is enough to swap the glove model.
    // Paint kit on gloves requires a separate write; mark as TODO until confirmed offset.
    // TODO: find m_nFallbackPaintKit relative to the glove entity if gloves are
    //       separate entities (inspect with ReClass: search C_CSPlayerPawn for
    //       C_EconWearable child entities and read their C_EconEntity layout).
    (void)g.paint_kit;
    (void)g.seed;
    (void)g.wear;
}

static const SkinEntry* find_entry(const std::vector<SkinEntry>& skins,
                                    uint16_t def) {
    for (const SkinEntry& e : skins)
        if (e.def_index == def) return &e;
    return nullptr;
}

void skinchanger_tick(const Process& proc,
                      uintptr_t client_base,
                      uintptr_t local_pawn_ptr,
                      const SkinChangerSettings& s)
{
    if (!s.enabled || !local_pawn_ptr) return;

    uintptr_t entity_list = proc.read<uintptr_t>(client_base + cfg::rva::dwEntityList);
    if (!entity_list) return;

    // ---- Weapons ----
    if (!s.skins.empty()) {
        uintptr_t wsvc = proc.read<uintptr_t>(local_pawn_ptr + cfg::pawn::m_pWeaponServices);
        if (wsvc) {
            // C_NetworkUtlVectorBase<CHandle<>>:
            //   +0x00: ptr to handle array
            //   +0x10: int32 element count
            uintptr_t handles_ptr = proc.read<uintptr_t>(wsvc + cfg::weapon_services::m_hMyWeapons);
            int count             = proc.read<int>(wsvc + cfg::weapon_services::m_hMyWeapons + 0x10);
            count = std::clamp(count, 0, 64);

            for (int i = 0; i < count; ++i) {
                uint32_t handle = proc.read<uint32_t>(handles_ptr + 4ULL * i);
                if (!handle || handle == 0xFFFFFFFF) continue;

                uint32_t idx    = handle & 0x7FFF;
                uintptr_t chunk = proc.read<uintptr_t>(entity_list + 0x10 + 8ULL * (idx >> 9));
                if (!chunk) continue;
                uintptr_t wp = proc.read<uintptr_t>(chunk + 0x78ULL * (idx & 0x1FF));
                if (!wp) continue;

                // Read def index from item view
                uintptr_t item_view = wp + cfg::econ_entity::m_AttributeManager
                                        + cfg::attr_container::m_Item;
                uint16_t def = proc.read<uint16_t>(item_view + cfg::econ_item::m_iItemDefinitionIndex);
                if (!def) continue;

                const SkinEntry* e = find_entry(s.skins, def);
                if (e) apply_weapon_skin(proc, wp, *e);
            }
        }
    }

    // ---- Gloves ----
    if (s.gloves.def_index)
        apply_glove_skin(proc, local_pawn_ptr, s.gloves);
}
