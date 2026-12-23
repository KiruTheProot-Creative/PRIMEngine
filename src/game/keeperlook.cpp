#include "keeperlook.h"
#include <algorithm>
#include <sstream>

namespace mc {

const HairColour hairColours[kHairColours] = {
    { "Brown", 0x462400, 0x331a00, 0x5c3410 }, { "Black", 0x1c1a1d, 0x121013, 0x2e2a30 }, { "Dark brown", 0x2e1c12, 0x20130b, 0x432b1d }, { "Chestnut", 0x6a3a1c, 0x4e2912, 0x86502a },
    { "Auburn", 0x6b2413, 0x4c180b, 0x8a3820 }, { "Blond", 0xb08a4a, 0x8d6b34, 0xcda766 }, { "Ash", 0x746a60, 0x5a5149, 0x8f857a }, { "Silver", 0xa9a9ad, 0x86868b, 0xc8c8cc } };
const EyeColour eyeColours[kEyeColours] = { { "Brown", 0x6b4a2a }, { "Dark", 0x33241a }, { "Hazel", 0x8a6a2e }, { "Amber", 0xb5742a }, { "Green", 0x4c7a3f }, { "Teal", 0x2f7f7c }, { "Blue", 0x3f6fae }, { "Grey", 0x7d8790 } };

std::string KeeperLook::text() const { return (style.empty() ? std::string("-") : style) + " " + std::to_string(hair) + " " + std::to_string(eyes); }
void KeeperLook::parse(const std::string& t) {
    *this = KeeperLook{}; std::istringstream f(t); std::string s; int h = 0, e = 0; if (!(f >> s >> h >> e)) return;
    if (s != "-") style = s; hair = h >= 0 && h < kHairColours ? h : 0; eyes = e >= 0 && e < kEyeColours ? e : 0;
}
int repaintKeeper(ArmorPicture& b, const KeeperLook& k) {
    if (!b.ok() || !k.repaints()) return 0; const HairColour& f = hairColours[0], & t = hairColours[std::clamp(k.hair, 0, kHairColours - 1)];
    const uint32_t from[4] = { f.base, f.dark, f.light, eyeColours[0].rgb }, to[4] = { t.base, t.dark, t.light, eyeColours[std::clamp(k.eyes, 0, kEyeColours - 1)].rgb }; int n = 0;
    for (size_t i = 0; i + 3 < b.rgba.size(); i += 4) {
        const uint32_t c = ((uint32_t)b.rgba[i] << 16) | ((uint32_t)b.rgba[i + 1] << 8) | b.rgba[i + 2];
        for (int q = 0; q < 4; q++) if (c == from[q]) { if (from[q] != to[q]) { b.rgba[i] = (uint8_t)(to[q] >> 16); b.rgba[i + 1] = (uint8_t)(to[q] >> 8); b.rgba[i + 2] = (uint8_t)to[q]; n++; } break; }
    }
    return n;
}
std::string hairStyleName(const std::string& s) {
    if (s == "tied") return "Tied back"; std::string r = s; for (char& c : r) if (c == '_') c = ' '; if (!r.empty() && r[0] >= 'a' && r[0] <= 'z') r[0] = (char)(r[0] - 32); return r;
}

}
