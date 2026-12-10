#pragma once
#include "../process.hpp"
#include "../sdk/entity.hpp"
#include <vector>
#include <string>
#include <cstdint>

// Skin rarity — controls card color in menu
enum class Rarity : uint8_t {
    Consumer   = 0, // white
    Industrial,     // light blue
    MilSpec,        // blue
    Restricted,     // purple
    Classified,     // pink
    Covert,         // red
    Contraband,     // gold
    Knife,          // special gold for knives
};

// Weapon category — used for menu filtering
enum class WepCat : uint8_t {
    Rifle = 0,
    Pistol,
    Sniper,
    SMG,
    Knife,
    Glove,
};

struct SkinEntry {
    uint16_t    def_index;
    int         paint_kit  = 0;
    int         seed       = 0;
    float       wear       = 0.001f;
    int         stat_trak  = -1;   // -1 = off, >=0 = shown value
    std::string name;              // display label (e.g. "AK-47 | Redline")
    Rarity      rarity     = Rarity::Covert;
    WepCat      category   = WepCat::Rifle;
    std::string icon_url;          // Steam CDN URL for preview image (optional)
};

struct GloveEntry {
    uint16_t    def_index  = 0;
    int         paint_kit  = 0;
    int         seed       = 0;
    float       wear       = 0.001f;
    std::string name;
    bool        enabled    = true;
};

struct SkinChangerSettings {
    bool                    enabled = true;
    std::vector<SkinEntry>  skins;
    GloveEntry              gloves;
    bool                    apply_on_buy = true; // re-apply after round buy
};

void skinchanger_tick(const Process& proc,
                      uintptr_t client_base,
                      uintptr_t local_pawn_ptr,
                      const SkinChangerSettings& s);
