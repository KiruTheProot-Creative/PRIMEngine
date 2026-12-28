// interact.cpp : see interact.h
#include "interact.h"
#include <algorithm>
#include <cmath>

namespace mc {

static const double PI = 3.14159265358979323846;

V3 useFront(const WorldObject& o) { double a = (o.yaw + o.use.faceYaw) * PI / 180; return { std::sin(a), 0, std::cos(a) }; }
double useHalf(const WorldObject& o, const ModelFrame& m, V3 d) {
    V3 ax, ay, az; turnAxes(o.yaw, 0, 0, ax, ay, az); V3 k = objectStretch(o, m);
    return std::fabs(dot(d, ax)) * m.sx * k.x * 0.5 + std::fabs(dot(d, az)) * m.sz * k.z * 0.5;
}
V3 useMiddle(const WorldObject& o, const ModelFrame& m) { V3 c = objectPoint(o, m, { m.sx * 0.5, 0, m.sz * 0.5 }); return c; }
static UseSpot facing(V3 at, V3 front) { UseSpot s; s.feet = at; s.yaw = std::atan2(-front.x, -front.z); return s; }

UseSpot chestSpot(const WorldObject& o, const ModelFrame& m, double px) {
    V3 n = useFront(o); return facing(useMiddle(o, m) + n * (useHalf(o, m, n) + 9.5 * px), n);
}
UseSpot leverSpot(const WorldObject& o, const ModelFrame& m, double px) {   // (the handle to his right: 7 px)
    V3 n = useFront(o), f = n * -1.0, right{ f.z, 0, -f.x }; return facing(useMiddle(o, m) + n * (useHalf(o, m, n) + 7.8 * px) - right * (7 * px), n);
}
UseSpot beaconSpot(const WorldObject& o, const ModelFrame& m, V3 feet, double px) {
    V3 c = useMiddle(o, m), n = feet - c; n.y = 0; const double l = std::sqrt(n.x * n.x + n.z * n.z); n = l > 0.05 ? n * (1 / l) : useFront(o); return facing(c + n * (useHalf(o, m, n) + 14 * px), n);
}
UseSpot pickSpot(V3 thing, V3 feet, double yaw, double px) {
    V3 f{ thing.x - feet.x, 0, thing.z - feet.z }; double l = std::sqrt(f.x * f.x + f.z * f.z);
    f = l > 0.05 ? f * (1 / l) : V3{ std::sin(yaw), 0, std::cos(yaw) };
    V3 right{ f.z, 0, -f.x }; UseSpot s; s.feet = thing - f * (8.6 * px) - right * (4.4 * px); s.yaw = std::atan2(f.x, f.z); return s;
}
UseSpot pushSpot(const WorldObject& o, const ModelFrame& m, V3 feet, double px) {
    V3 c = useMiddle(o, m), n = doorNormal(o); if (doorSide(feet - c, n) < 0) n = n * -1.0;
    V3 along{ n.z, 0, -n.x }; double side = dot(feet - c, along), room = std::max(0.0, o.door.w * 0.5 - 0.6);
    if (o.door.w < 3.5) side = 0; else side = std::clamp(side, -room, room);   // (a doorway: its middle; a wide gate: where he is)
    return facing(c + along * side + n * (useHalf(o, m, n) + 13 * px), n);
}
void DoorWalk::begin(const WorldObject& o, const ModelFrame& m, V3 feet) {
    *this = DoorWalk{}; on = true; id = o.id; mid = useMiddle(o, m); V3 n = doorNormal(o); if (doorSide(feet - mid, n) < 0) n = n * -1.0;
    go = n * -1.0; along = { n.z, 0, -n.x }; last = feet; const double room = std::max(0.0, o.door.w * 0.5 - 0.6);
    lane = o.door.w < 3.5 ? 0 : std::clamp(dot(feet - mid, along), -room, room);   // (a doorway: its middle; a wide gate: where he is)
    end = std::max(2.0, useHalf(o, m, n) + 1.2);
}
V3 DoorWalk::step(double dt, V3 feet, bool open, double drop) {
    const V3 none{ 0, 0, 0 }; if (!on || dt <= 0) return none; t += dt;
    const V3 rel = feet - mid; const double p = rel.x * go.x + rel.z * go.z, q = rel.x * along.x + rel.z * along.z - lane;   // p: how far along the way (0 in the doorway), q: beside his lane
    const double moved = std::hypot(feet.x - last.x, feet.z - last.z); last = feet;
    if (p >= end || t > 7) { on = false; return none; }
    const bool aside = std::fabs(q) > 0.18 && p < -0.3; if (!open && !aside) { waited += dt; if (waited > 3.5) on = false; return none; }   // (in line: he waits for it)
    if (open && drop > 1.3) { on = false; return none; }
    still = moved < 0.4 * dt ? still + dt : 0; if (still > 0.7) { on = false; return none; }
    V3 to = go * (aside ? std::max(-0.8, p) - p : 1.4) - along * q; const double l = std::hypot(to.x, to.z); if (l < 1e-6) return none;
    return to * ((aside && !open ? 0.6 : 1.0) / l);
}
bool useInFront(const WorldObject& o, const ModelFrame& m, V3 feet) { V3 d = feet - useMiddle(o, m), n = useFront(o); double l = std::sqrt(d.x * d.x + d.z * d.z); return l > 1e-6 && (d.x * n.x + d.z * n.z) / l > 0.35; }
bool doorOpensHere(const DoorSettings& d, int side, bool unlocked) {
    if (d.hand == 3) return false; if (d.hand == 0 || unlocked) return true;
    return side == 0 || (d.hand == 1) == (side > 0);
}

double pushTravel(float t) {   // (Lorey's table, by frame)
    static const float d[] = { 0.06f, 0.25f, 0.54f, 0.95f, 1.44f, 2.03f, 2.7f, 3.44f, 4.24f, 5.1f, 6.01f, 6.96f, 7.94f, 8.95f, 9.97f, 11, 12.03f, 13.05f, 14.06f, 15.04f, 15.99f, 16.9f, 17.76f, 18.56f, 19.3f, 19.97f, 20.56f, 21.05f, 21.46f, 21.75f, 21.94f, 22 };
    const int n = (int)(sizeof d / sizeof d[0]); double f = t * 24.0 - 12; if (f <= 0) return 0; if (f >= n) return 22;
    int i = (int)f; double a = i == 0 ? 0 : d[i - 1]; return a + (d[i] - a) * (f - i);
}

std::vector<Found> chestGive(const UseSettings& u, PlayInventory& inv, Bag& bag, const ItemLibrary& lib) {
    std::vector<Found> got;
    for (const ChestItem& c : u.items) {
        const int n = std::max(1, c.amount);
        if (c.what == 0) { const ItemDef* d = lib.find(c.name); if (!d) continue; bag.give(lib, d->id, n); got.push_back({ d->id, d->name, n, 0 }); }
        else if (c.what == 1) { if (c.name.empty()) continue; inv.keys.insert(c.name); got.push_back({ "", c.name, 1, 1 }); }
        else if (c.what == 2) { bag.gold += n; got.push_back({ "", "Gold", n, 2 }); }
        else { if (c.name.empty()) continue; inv.counts[c.name] += n; got.push_back({ "", c.name, n, 3 }); }
    }
    return got;
}

}
