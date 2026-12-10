#pragma once
#include "../process.hpp"
#include "../sdk/entity.hpp"
#include <vector>
#include <string>
#include <cstdint>

struct SkinEntry {
    uint16_t    def_index;         // weapon definition index
    int         paint_kit  = 0;    // paint kit ID (0 = default)
    int         seed       = 0;    // pattern seed 0-999
    float       wear       = 0.001f;
    int         stat_trak  = -1;   // -1 = off, >=0 = shown value
    std::string name;              // display name in menu
};

struct GloveEntry {
    uint16_t def_index = 0;        // 0 = disabled
    int      paint_kit = 0;
    int      seed      = 0;
    float    wear      = 0.001f;
    std::string name;
};

struct SkinChangerSettings {
    bool               enabled     = true;
    std::vector<SkinEntry>  skins;
    GloveEntry              gloves;
};

void skinchanger_tick(const Process& proc,
                      uintptr_t client_base,
                      uintptr_t local_pawn_ptr,
                      const SkinChangerSettings& s);
