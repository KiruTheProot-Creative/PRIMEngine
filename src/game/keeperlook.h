// keeperlook.h : how the keeper looks, as chosen in the character creator (Lorey's "Create your keeper", 2026-12-22): his hair style (one
// of the body model's), the hair's and the eyes' colour. The colours are swapped in his texture, exact pixels, before any outfit is laid
// over it. Kept in the journey's save.
#pragma once
#include "armor.h"
#include <cstdint>
#include <string>

namespace mc {

struct HairColour { const char* name; uint32_t base, dark, light; };   // 0xRRGGBB
struct EyeColour { const char* name; uint32_t rgb; };
constexpr int kHairColours = 8, kEyeColours = 8;
extern const HairColour hairColours[kHairColours];   // [0]: as the texture is painted
extern const EyeColour eyeColours[kEyeColours];

struct KeeperLook {
    std::string style;                               // "": the one the project's hero has
    int hair = 0, eyes = 0;
    bool repaints() const { return hair > 0 || eyes > 0; }
    bool operator==(const KeeperLook& o) const { return style == o.style && hair == o.hair && eyes == o.eyes; }
    std::string text() const;                        // "short 3 5"
    void parse(const std::string& t);                // (anything odd: the usual look)
};
int repaintKeeper(ArmorPicture& body, const KeeperLook& k);   // how many pixels it changed
std::string hairStyleName(const std::string& style);          // "tied" -> "Tied back", "short" -> "Short"

}
