// weapons.h : ZS-Engine's weapons - a model the hero carries, where it sits on his body in his hand and put away, its grip and blade
#pragma once
#include "../core/math.h"
#include <string>
#include <vector>

namespace mc {

struct MeshModel; struct WorldObject; struct MeshReach;   // (meshmodel.h, objects.h)

enum class WeaponKind { Sword = 0, Shield = 1, Bow = 2, Staff = 3, Wand = 4, COUNT };   // (staff and wand: Lorey's v27 stances; Attack casts the readied spell)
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
                 const MeshModel& weapon, V3 grip, WorldObject& out, const std::vector<char>* ikOn = nullptr, const std::vector<MeshReach>* reach = nullptr);
// a point of the weapon (its own pixels) in the world, drawn as `at` (from placeWeapon)
V3 weaponPoint(const MeshModel& weapon, const WorldObject& at, V3 px);
// between two places (put away -> in his hand), turning about the grip (t 0..1)
WorldObject blendWeapon(const MeshModel& weapon, const WorldObject& a, const WorldObject& b, V3 grip, double t);

// drawing a weapon and putting it away (the developer's idea): his hand reaches for its grip where it is put away (IK), takes it,
// and pulls it into his hand while the arm goes back to the animation; putting it away is the same backwards
struct WeaponDraw {
    enum Stage { Away, Reach, Pull, Out, ReachBack, Let } stage = Away;
    float t = 0;                      // how far into this stage (seconds)
    float reachTime = 0.22f, pullTime = 0.3f;
    void draw() { if (stage == Away || stage == Let) { stage = Reach; t = 0; } }
    void putAway() { if (stage == Out || stage == Pull) { stage = ReachBack; t = 0; } }
    void update(float dt);
    bool out() const { return stage == Pull || stage == Out; }   // in his hand (or on its way there): drawing done or nearly
    double reachWeight() const;       // how much his arm reaches for the grip where the weapon is put away (0: as animated, 1: there)
    double toHand() const;            // where the weapon is: 0 put away, 1 in his hand (between: on its way, turning about the grip)
};
// the arm that holds it (the mount's hand: "l_hand", or the hand below "r_lower_arm") reaching for its grip where it is put away.
// false: no such arm in this body
bool weaponReach(const MeshModel& body, const std::vector<double>& pose, const WeaponDef& w, double weight, MeshReach& out, const std::vector<char>* ikOn = nullptr);

}
