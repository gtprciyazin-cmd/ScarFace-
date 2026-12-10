#pragma once
#include "../process.hpp"
#include "../sdk/entity.hpp"
#include <vector>
#include <cstdint>
#include <string>

// A skin entry maps a weapon definition index to a paintkit + wear.
// Set stat_trak >= 0 to enable StatTrak (value shown on counter; -1 = off).
// quality: 0 = normal, 3 = strange (StatTrak), 4 = unusual. Leave 0 unless you need StatTrak.
struct SkinEntry {
    uint16_t def_index;      // weapon definition index (m_iItemDefinitionIndex)
    int      paint_kit;      // paint kit ID
    int      seed    = 0;    // pattern seed (0–999)
    float    wear    = 0.001f; // 0.0 (FN) – 1.0 (BS)
    int      stat_trak = -1; // -1 = off, >=0 = shown value
    int      quality   = 0;
};

struct SkinChangerSettings {
    bool enabled = true;
    std::vector<SkinEntry> skins;
};

// Apply skins once per frame.
// local_pawn_ptr: local player's pawn for glove entity access.
void skinchanger_tick(const Process& proc,
                      uintptr_t client_base,
                      uintptr_t local_pawn_ptr,
                      const SkinChangerSettings& s);
