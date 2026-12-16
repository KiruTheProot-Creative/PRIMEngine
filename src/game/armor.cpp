// armor.cpp : the hero's texture with the worn armor (armor.h)
#include "armor.h"

namespace mc {

const char* armorMaskFile(int part) {
    static const char* f[ArmorParts] = { "mask_helmet.png", "mask_chest.png", "mask_hands.png", "mask_legs.png", "mask_feet.png" };
    return part >= 0 && part < ArmorParts ? f[part] : "";
}
static const uint8_t* at(const ArmorPicture& p, int x, int y, int w, int h) {   // the pixel of p at (x, y) of a w x h picture (nearest)
    int px = (int)((x + 0.5) * p.w / w), py = (int)((y + 0.5) * p.h / h);
    if (px >= p.w) px = p.w - 1; if (py >= p.h) py = p.h - 1;
    return &p.rgba[((size_t)py * p.w + px) * 4];
}
int composeArmor(const ArmorPicture& body, const std::array<ArmorPicture, ArmorParts>& masks, const std::array<const ArmorPicture*, ArmorParts>& sets, ArmorPicture& out) {
    out = body; if (!body.ok()) return 0;
    int n = 0; const int W = body.w, H = body.h;
    for (int part : { ArmorLegs, ArmorFeet, ArmorChest, ArmorHands, ArmorHelmet }) {   // (the order only matters if masks are made to overlap later)
        const ArmorPicture* set = sets[part]; const ArmorPicture& mask = masks[part];
        if (!set || !set->ok() || !mask.ok()) continue;
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            const uint8_t* m = at(mask, x, y, W, H); if (m[0] < 128 || m[3] < 128) continue;   // (white and there)
            const uint8_t* s = at(*set, x, y, W, H); if (s[3] == 0) continue;
            uint8_t* o = &out.rgba[((size_t)y * W + x) * 4]; o[0] = s[0]; o[1] = s[1]; o[2] = s[2]; o[3] = s[3];
        }
        n++;
    }
    return n;
}

}
