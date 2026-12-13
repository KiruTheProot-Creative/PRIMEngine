// weapons.h : ZS-Engine's weapons - a model the hero carries, where it sits on his body in his hand and put away, its grip and blade
#pragma once
#include "../core/math.h"
#include <string>
#include <vector>

namespace mc {

struct MeshModel; struct WorldObject;   // (meshmodel.h, objects.h)

enum class WeaponKind { Sword = 0, Shield = 1, Bow = 2, COUNT };
const char* weaponKindName(WeaponKind k);

// where it sits on the body: on a bone, moved and turned from that bone's turning point (as the bone is at rest)
struct WeaponMount {
    std::string bone;                 // the body model's part ("l_hand", "torso", ...)
    V3 pos{ 0, 0, 0 };                // pixels (1/16 block of the body model's own size, as the hero animator counts them)
    V3 rot{ 0, 0, 0 };                // degrees: about x, then y, then z (the body's own axes at rest)
    float scale = 1;
};
struct WeaponDef {
    std::string name, model;          // model: an imported model (MeshModel)
    WeaponKind kind = WeaponKind::Sword;
    WeaponMount hand, sheath;         // in his hand; put away (sheathed on his back...)
    V3 grip{ 0, 0, 0 };               // the weapon's own pixels: the point his hand holds (the mounts put this point on the bone)
    V3 bladeBase{ 0, 0, 0 }, bladeTip{ 0, 0, 0 };   // the weapon's own pixels: the blade's line, for hits and the swing trail (swords)
};
WeaponDef defaultWeapon(WeaponKind k, const std::string& name, const std::string& model);   // the hand and the back to start from (the hero is left-handed)

// a weapon's line in a settings file (all on one line) and back
std::string weaponLine(const WeaponDef& w);
bool weaponFromLine(const std::string& line, WeaponDef& w);

// where the weapon is drawn: an object for its model, placed so its grip sits on the mount's bone as the body is posed.
// bodyAt: where the body is drawn (its pos, yaw and scale); pose: the body's pose (MeshModel::pose / the hero animator). false: no such bone
bool placeWeapon(const MeshModel& body, const std::vector<double>& pose, const WorldObject& bodyAt, const WeaponMount& mt,
                 const MeshModel& weapon, V3 grip, WorldObject& out, const std::vector<char>* ikOn = nullptr);
// a point of the weapon (its own pixels) in the world, drawn as `at` (from placeWeapon)
V3 weaponPoint(const MeshModel& weapon, const WorldObject& at, V3 px);

}
