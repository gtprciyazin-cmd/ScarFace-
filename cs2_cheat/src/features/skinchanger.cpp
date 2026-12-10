#include "skinchanger.hpp"
#include "../config.hpp"
#include <algorithm>

// ----- Force CEconItemView to use fallback (local) values -----
static void force_fallback(const Process& proc, uintptr_t item_view) {
    proc.write<uint32_t>(item_view + cfg::econ_item::m_iItemIDHigh, 0xFFFFFFFFu);
    proc.write<uint32_t>(item_view + cfg::econ_item::m_iItemIDLow,  0xFFFFFFFFu);
    proc.write<bool>    (item_view + cfg::econ_item::m_bInitialized, true);
}

// ----- Apply skin to a weapon/wearable entity -----
static void apply_entity_skin(const Process& proc, uintptr_t wp,
                               int paint_kit, int seed, float wear,
                               int stat_trak, uint16_t def_override = 0)
{
    if (!wp) return;

    proc.write<int>  (wp + cfg::econ_entity::m_nFallbackPaintKit, paint_kit);
    proc.write<int>  (wp + cfg::econ_entity::m_nFallbackSeed,     seed);
    proc.write<float>(wp + cfg::econ_entity::m_flFallbackWear,    wear);
    proc.write<int>  (wp + cfg::econ_entity::m_nFallbackStatTrak, stat_trak);

    uintptr_t item_view = wp + cfg::econ_entity::m_AttributeManager
                             + cfg::attr_container::m_Item;
    force_fallback(proc, item_view);

    if (def_override)
        proc.write<uint16_t>(item_view + cfg::econ_item::m_iItemDefinitionIndex, def_override);

    proc.write<int>(item_view + cfg::econ_item::m_iEntityQuality,
                    stat_trak >= 0 ? 3 : 0);
}

static const SkinEntry* find_entry(const std::vector<SkinEntry>& skins, uint16_t def) {
    for (const SkinEntry& e : skins)
        if (e.def_index == def) return &e;
    return nullptr;
}

static bool is_glove_def(uint16_t def) {
    return (def >= 5027 && def <= 5035) || def == 4725 || def == 4768;
}

void skinchanger_tick(const Process& proc,
                      uintptr_t client_base,
                      uintptr_t local_pawn_ptr,
                      const SkinChangerSettings& s)
{
    if (!s.enabled || !local_pawn_ptr) return;

    uintptr_t entity_list = proc.read<uintptr_t>(client_base + cfg::rva::dwEntityList);
    if (!entity_list) return;

    uintptr_t wsvc = proc.read<uintptr_t>(local_pawn_ptr + cfg::pawn::m_pWeaponServices);
    if (!wsvc) return;

    uintptr_t handles_ptr = proc.read<uintptr_t>(wsvc + cfg::weapon_services::m_hMyWeapons);
    int count             = proc.read<int>(wsvc + cfg::weapon_services::m_hMyWeapons + 0x10);
    count = std::clamp(count, 0, 64);

    for (int i = 0; i < count; ++i) {
        uint32_t handle = proc.read<uint32_t>(handles_ptr + 4ULL * i);
        if (!handle || handle == 0xFFFFFFFFu) continue;

        uint32_t idx    = handle & 0x7FFF;
        uintptr_t chunk = proc.read<uintptr_t>(entity_list + 0x10 + 8ULL * (idx >> 9));
        if (!chunk) continue;
        uintptr_t wp = proc.read<uintptr_t>(chunk + 0x78ULL * (idx & 0x1FF));
        if (!wp) continue;

        uintptr_t item_view = wp + cfg::econ_entity::m_AttributeManager
                                 + cfg::attr_container::m_Item;
        uint16_t def = proc.read<uint16_t>(item_view + cfg::econ_item::m_iItemDefinitionIndex);
        if (!def) continue;

        // ----- Gloves -----
        if (is_glove_def(def) && s.gloves.def_index && s.gloves.enabled) {
            apply_entity_skin(proc, wp, s.gloves.paint_kit, s.gloves.seed,
                              s.gloves.wear, -1, s.gloves.def_index);
            continue;
        }

        // ----- Weapon skin -----
        const SkinEntry* e = find_entry(s.skins, def);
        if (e) {
            apply_entity_skin(proc, wp, e->paint_kit, e->seed, e->wear, e->stat_trak);
        }
    }
}
