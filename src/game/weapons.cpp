// weapons.cpp : see weapons.h
#include "weapons.h"
#include "meshmodel.h"
#include "objects.h"
#include "game.h"
#include "physics.h"
#include <cmath>
#include <sstream>

namespace mc {

const char* weaponKindName(WeaponKind k) {
    static const char* n[] = { "Sword", "Shield", "Bow", "Staff", "Wand" };
    int i = (int)k; return i >= 0 && i < (int)WeaponKind::COUNT ? n[i] : "?";
}

WeaponDef defaultWeapon(WeaponKind k, const std::string& name, const std::string& model) {
    WeaponDef w; w.name = name; w.model = model; w.kind = k;
    // (a starting point to move from: the left hand holds the sword, the right forearm the shield, the right hand the bow; put away on his back)
    // (a blade along its own -z, like Lorey's grip convention: in his hand it points forward; on his back the handle is up by his left shoulder, the blade down across his back)
    if (k == WeaponKind::Sword) { w.hand.bone = "l_hand"; w.hand.pos = { 0, -1.5, 0 }; w.sheath.bone = "torso"; w.sheath.pos = { 2, 7, 3 }; w.sheath.rot = { -90, 0, -25 }; }
    else if (k == WeaponKind::Shield) { w.hand.bone = "r_lower_arm"; w.hand.pos = { -1.5, -3, 0 }; w.sheath.bone = "torso"; w.sheath.pos = { 0, 4, 3.5 }; }
    else if (k == WeaponKind::Staff) { w.hand.bone = "l_hand"; w.hand.pos = { 0, -1.5, 0 }; w.sheath.bone = "torso"; w.sheath.pos = { 0, 6, 3.2 }; w.sheath.rot = { -90, 0, 35 }; }   // (Lorey: held at l_grip 10 px from the tip, along the hand's -z; across his back put away)
    else if (k == WeaponKind::Wand) { w.hand.bone = "l_hand"; w.hand.pos = { 0, -1.5, 0 }; w.sheath.bone = "torso"; w.sheath.pos = { 3, -1, 1 }; w.sheath.rot = { 0, 0, 0 }; }   // (at his hip put away)
    else { w.hand.bone = "r_hand"; w.hand.pos = { 0, -1.5, 0 }; w.sheath.bone = "torso"; w.sheath.pos = { -2, 6, 3 }; w.sheath.rot = { -90, 0, 30 }; }
    return w;
}

static void putMount(std::ostringstream& o, const WeaponMount& m) {
    o << " " << escText(m.bone.empty() ? "-" : m.bone) << " " << m.pos.x << " " << m.pos.y << " " << m.pos.z << " " << m.rot.x << " " << m.rot.y << " " << m.rot.z << " " << m.scale;
}
static bool getMount(std::istringstream& i, WeaponMount& m) {
    std::string b; if (!(i >> b >> m.pos.x >> m.pos.y >> m.pos.z >> m.rot.x >> m.rot.y >> m.rot.z >> m.scale)) return false;
    m.bone = unescText(b); if (m.bone == "-") m.bone.clear();
    m.scale = std::clamp(m.scale, 0.01f, 100.f); return true;
}
std::string weaponLine(const WeaponDef& w) {
    std::ostringstream o; o << escText(w.name.empty() ? "-" : w.name) << " " << escText(w.model.empty() ? "-" : w.model) << " " << (int)w.kind;
    putMount(o, w.hand); putMount(o, w.sheath);
    for (V3 p : { w.grip, w.bladeBase, w.bladeTip }) o << " " << p.x << " " << p.y << " " << p.z;
    return o.str();
}
bool weaponFromLine(const std::string& line, WeaponDef& w) {
    std::istringstream i(line); std::string n, m; int k = 0; WeaponDef r;
    if (!(i >> n >> m >> k)) return false;
    r.name = unescText(n); r.model = unescText(m); if (r.model == "-") r.model.clear(); if (r.name == "-") r.name.clear();
    r.kind = (WeaponKind)std::clamp(k, 0, (int)WeaponKind::COUNT - 1);
    if (!getMount(i, r.hand) || !getMount(i, r.sheath)) return false;
    for (V3* p : { &r.grip, &r.bladeBase, &r.bladeTip }) if (!(i >> p->x >> p->y >> p->z)) return false;
    w = r; return true;
}

static V3 turnXYZ(V3 v, V3 deg) {   // about x, then y, then z
    const double d = 3.14159265358979 / 180; double a = deg.x * d, b = deg.y * d, c = deg.z * d;
    v = { v.x, v.y * std::cos(a) - v.z * std::sin(a), v.y * std::sin(a) + v.z * std::cos(a) };
    v = { v.x * std::cos(b) + v.z * std::sin(b), v.y, -v.x * std::sin(b) + v.z * std::cos(b) };
    v = { v.x * std::cos(c) - v.y * std::sin(c), v.x * std::sin(c) + v.y * std::cos(c), v.z };
    return v;
}

static int boneNamed(const MeshModel& body, const std::string& n) { for (int i = 0; i < (int)body.parts.size(); i++) if (body.parts[i].name == n) return i; return -1; }
static V3 mountRest(const MeshModel& body, int bone, const WeaponMount& mt, V3 grip, V3 px) {   // a weapon point (its pixels) on the mount's bone, at rest (body file units)
    px = turnXYZ((px - grip) * (double)mt.scale, mt.rot) + mt.pos;
    return body.jointRest(bone) + px * (1.0 / (16 * body.unitScale));
}
bool placeWeapon(const MeshModel& body, const std::vector<double>& pose, const WorldObject& bodyAt, const WeaponMount& mt,
                 const MeshModel& weapon, V3 grip, WorldObject& out, const std::vector<char>* ikOn, const std::vector<MeshReach>* reach) {
    int bone = -1; for (int i = 0; i < (int)body.parts.size(); i++) if (body.parts[i].name == mt.bone) { bone = i; break; }
    if (bone < 0 || body.unitScale <= 0 || weapon.unitScale <= 0) return false;
    // a weapon point (its own model, in blocks as drawn: blockPos) -> the body's file units at rest -> carried by the bone -> the world
    auto restPoint = [&](V3 wblock) { return mountRest(body, bone, mt, grip, wblock * 16.0); };   // (weapon blocks -> its pixels -> on the bone's joint)
    ModelFrame wf = weapon.frame(), bf = body.frame();
    std::vector<V3> pts = { restPoint(wf.pivot), restPoint(wf.pivot + V3{ 1, 0, 0 }), restPoint(wf.pivot + V3{ 0, 1, 0 }), restPoint(wf.pivot + V3{ 0, 0, 1 }) };
    pts = body.partCarry(pose, bone, pts, ikOn, reach);
    V3 w[4]; for (int i = 0; i < 4; i++) w[i] = objectPoint(bodyAt, bf, { (pts[i].x - body.lo.x) * body.unitScale, (pts[i].y - body.lo.y) * body.unitScale, (pts[i].z - body.lo.z) * body.unitScale });
    V3 ax = w[1] - w[0], ay = w[2] - w[0], az = w[3] - w[0]; double s = std::sqrt(dot(ax, ax));
    if (s < 1e-9) return false;
    out = WorldObject{}; out.model = weapon.name; out.kind = ObjKind::Prop; out.pos = w[0]; out.scale = s;
    axesToTurn(ax * (1 / s), ay * (1 / std::max(1e-9, std::sqrt(dot(ay, ay)))), az * (1 / std::max(1e-9, std::sqrt(dot(az, az)))), out.yaw, out.pitch, out.roll);
    return true;
}

V3 weaponPoint(const MeshModel& weapon, const WorldObject& at, V3 px) {
    return objectPoint(at, weapon.frame(), px * (1 / 16.0));
}

}

namespace mc {

WorldObject blendWeapon(const MeshModel& weapon, const WorldObject& a, const WorldObject& b, V3 grip, double t) {
    t = std::clamp(t, 0.0, 1.0); if (t <= 0) return a; if (t >= 1) return b;
    V3 ax, ay, az, bx, by, bz; turnAxes(a.yaw, a.pitch, a.roll, ax, ay, az); turnAxes(b.yaw, b.pitch, b.roll, bx, by, bz);
    auto unit = [](V3 v) { double l = std::sqrt(dot(v, v)); return l > 1e-9 ? v * (1 / l) : V3{ 0, 1, 0 }; };
    V3 x = unit(ax + (bx - ax) * t), y = ay + (by - ay) * t; y = unit(y - x * dot(y, x)); V3 z = cross(x, y);   // (mixed, then square again)
    if (dot(z, az + (bz - az) * t) < 0) z = z * -1.0;
    V3 g = weaponPoint(weapon, a, grip) + (weaponPoint(weapon, b, grip) - weaponPoint(weapon, a, grip)) * t;   // the grip goes straight between them
    WorldObject o = a; o.scale = a.scale + (b.scale - a.scale) * t; axesToTurn(x, y, z, o.yaw, o.pitch, o.roll);
    V3 d = grip * (1 / 16.0) - weapon.frame().pivot; d = d * o.scale;
    o.pos = g - (x * d.x + y * d.y + z * d.z);
    return o;
}

static double smooth(double x) { x = std::clamp(x, 0.0, 1.0); return x * x * (3 - 2 * x); }
void WeaponDraw::update(float dt) {
    t += dt;
    if (stage == Reach && t >= reachTime) { stage = Pull; t = 0; }
    else if (stage == Pull && t >= pullTime) { stage = Out; t = 0; }
    else if (stage == ReachBack && t >= reachTime) { stage = Let; t = 0; }
    else if (stage == Let && t >= pullTime) { stage = Away; t = 0; }
}
double WeaponDraw::reachWeight() const {
    switch (stage) {
        case Reach: case ReachBack: return smooth(t / std::max(1e-3f, reachTime));
        case Pull: case Let: return 1 - smooth(t / std::max(1e-3f, pullTime));
        default: return 0;
    }
}
double WeaponDraw::toHand() const {
    switch (stage) {
        case Pull: return smooth(t / std::max(1e-3f, pullTime));
        case Out: return 1;
        case ReachBack: return 1 - smooth(t / std::max(1e-3f, reachTime));
        default: return 0;
    }
}

bool weaponReach(const MeshModel& body, const std::vector<double>& pose, const WeaponDef& w, double weight, MeshReach& out, const std::vector<char>* ikOn) {
    int mb = boneNamed(body, w.hand.bone), sb = boneNamed(body, w.sheath.bone); if (mb < 0 || sb < 0) return false;
    int end = -1;   // the hand: the mount's bone if it is a hand, else a hand hanging from it (a shield on the forearm: that arm's hand)
    if (body.parts[mb].name.find("hand") != std::string::npos) end = mb;
    else for (int i = 0; i < (int)body.parts.size(); i++) if (body.parts[i].parentPart == mb && body.parts[i].name.find("hand") != std::string::npos) { end = i; break; }
    if (end < 0) return false;
    int mid = body.parts[end].parentPart, root = mid >= 0 ? body.parts[mid].parentPart : -1; if (mid < 0 || root < 0) return false;
    // where the grip is put away, and how far his wrist is from where he holds the grip (so the wrist goes where the hand closes on it)
    V3 away = body.partCarry(pose, sb, { mountRest(body, sb, w.sheath, w.grip, w.grip) }, ikOn)[0];
    std::vector<V3> h = body.partCarry(pose, end, { body.jointRest(end), mountRest(body, mb, w.hand, w.grip, w.grip) }, ikOn);
    if (mb != end) h[1] = body.partCarry(pose, mb, { mountRest(body, mb, w.hand, w.grip, w.grip) }, ikOn)[0];
    out.root = root; out.mid = mid; out.end = end; out.target = away + (h[0] - h[1]); out.weight = 1;
    for (int it = 0; it < 3; it++) {   // (the arm turns the hand as it reaches, turning the grip around the wrist: aim again where it missed)
        std::vector<MeshReach> r{ out };
        V3 g = body.partCarry(pose, mb, { mountRest(body, mb, w.hand, w.grip, w.grip) }, ikOn, &r)[0];
        out.target = out.target + (away - g);
    }
    out.weight = weight;
    return true;
}

}
