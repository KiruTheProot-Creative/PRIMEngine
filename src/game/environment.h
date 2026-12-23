// environment.h : the atmosphere of a world or of a zone in it (temperate, desert, arctic, space, volcanic ...).
// Colours of the sky and light, haze, heat shimmer, things floating in the air, what weather can do there.
#pragma once
#include "../core/math.h"
#include "mapnotes.h"
#include <string>
#include <vector>

namespace mc {

struct EnvLook {
    float dayTop[3], dayHorizon[3], lowHorizon[3];   // sky by day; the horizon when the sun is low
    float glowDay[3], glowLow[3];                    // glow around the sun
    float sunHigh[3], sunLow[3];                     // sunlight (high / low sun)
    float ambDay[3], ambLow[3];                      // light from the sky
    float atmosphere;      // 1 = air, 0 = vacuum (black sky, no fog, clouds or weather)
    float haze;            // extra dust in the air everywhere (fog density)
    float clouds;          // multiplies the cloud cover
    float shimmer;         // heat shimmer over hot ground
    float cold;            // 1 = rain falls as snow
    float particleKind;    // 0 none, 2 dust, 3 embers / spores (rise, glow), 4 ice sparkles, 8 black flakes drifting up (a few violet: the dark zones)
    float particleAmount;
    float particleColor[3];
};
struct EnvType { std::string key, name; EnvLook look; };
const std::vector<EnvType>& envTypes();
int findEnv(const std::string& key);   // -1 if unknown
EnvLook lerp(const EnvLook& a, const EnvLook& b, float t);

// a box in the world with its own environment (both corners included)
// look: its own colour look ("": the world's). dark: a dark zone (Lorey's swallowed lands): colour drained, fog thickening toward its middle
// (deep: blocks from its side to the deepest), a wall of fog where it starts, outlines and a violet rim, Wren's lantern pushing it back
// pts: its outline, drawn on the map (none: a box; lo and hi hold what is around it, their heights are its own). beacon: the object that ends
// it once lit (0: nothing does). front, from: in play only - how far the light has pushed it back from there (below 0: not at all; past
// reach: it is gone)
struct EnvZone {
    std::string name, env; I3 lo, hi; std::string look; bool dark = false; float deep = 24;
    std::vector<MapPt> pts; uint32_t beacon = 0; bool shifter = false;   // shifter: one hunts him in here (shifter.h)
    float front = -1, reach = 0; V3 from{ 0, 0, 0 };
    bool drawn() const { return pts.size() >= 3; }
    std::vector<MapPt> outline() const;                  // its corners from above (a box: four)
    void fit();                                          // (drawn, or its corners moved) lo and hi around it
    void lift(V3 beaconAt, double secs);                 // lit so many seconds ago
    bool gone() const { return front >= 0 && front >= reach; }
    bool contains(V3 p) const; float depthAt(V3 p) const;   // depthAt: -1 outside, 0 its side .. 1 its deepest
};
constexpr int kZoneCorners = 32;                         // (as many as the picture can draw)
bool outlineCrosses(const std::vector<MapPt>& v);        // over itself: no inside and outside
void outlineTidy(std::vector<MapPt>& v);                 // doubled corners out, and the ones that matter least past kZoneCorners

// which environment is around you, fading smoothly when you walk into another one
class EnvState {
public:
    EnvLook now = envTypes()[0].look;
    int active = 0;                      // index of the environment you are in
    bool inZone = false; std::string zoneName;   // the zone you are in (none = the world's own environment)
    void update(double dt, V3 pos, const std::string& worldEnv, const std::vector<EnvZone>& zones, bool instant = false);
};

} // namespace mc
