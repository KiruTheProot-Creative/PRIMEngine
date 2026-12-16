// armor.h : armor is texture, not models (Lorey's menus, 2026-12-15): every armor set is a full-body picture in the hero's own UV
// layout; each worn piece takes its slot's part of its set through that slot's mask (the project's armor folder: mask_helmet.png ...,
// white = this slot covers that pixel). The hero's texture: his bare body, then legs, feet, chest, hands, helmet on top.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace mc {

enum ArmorPart { ArmorHelmet, ArmorChest, ArmorHands, ArmorLegs, ArmorFeet, ArmorParts };
const char* armorMaskFile(int part);   // "mask_helmet.png" ...
struct ArmorPicture { int w = 0, h = 0; std::vector<uint8_t> rgba; bool ok() const { return w > 0 && h > 0 && rgba.size() == (size_t)w * h * 4; } };
// the body with the worn sets on it (each picture and mask scaled to the body's size, nearest pixel; a see-through pixel of a set
// leaves the body showing there). Missing masks or sets: that part stays bare. Returns how many parts were put on.
int composeArmor(const ArmorPicture& body, const std::array<ArmorPicture, ArmorParts>& masks, const std::array<const ArmorPicture*, ArmorParts>& sets, ArmorPicture& out);

}
