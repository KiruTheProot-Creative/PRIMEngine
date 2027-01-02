#pragma once
// Imported models (G2): triangle meshes from Blockbench (.bbmodel), .obj and glTF (.gltf / .glb), with one texture.
// They are stored in the project as <name>.pmesh and placed like block models; collision comes from the shape itself
// (turned into small cubes, then merged into boxes).
#include "objects.h"
#include <string>
#include <vector>

namespace mc {

struct MeshVert { float p[3], uv[2], n[3]; };

// a part that moves in an animation (FBX: a node with animation curves); its vertices are listed in MeshModel::vpart
struct MeshPart {
    std::string name;
    double parent[16];                                // the parent's place at rest (column-major, file units)
    double t[3], r[3], s[3], pre[3], pivot[3];        // its own rest move / turn (degrees, X then Y then Z) / size, pre-turn, turning point
    int parentPart = -1;                              // the nearest moving part above it (it moves along with that one), -1: none
    int order = 0;                                    // FBX rotation order (0 XYZ ...)
};
// an IK chain (Blockbench): the limb root -> mid -> end bends so the end reaches the target part's place, its bend toward the pole (parts; -1: no pole)
struct MeshIK { int root = -1, mid = -1, end = -1, target = -1, pole = -1; };
// a reach: the limb root -> mid -> end bends so the end (a wrist) goes toward a point (file units, the model's own space) - weight 0: as animated, 1: there
// a turn (degrees round x, y, z in this order, as in MeshPart) toward another by w (0..1), the short way round as a real turn: three angles taken
// one by one can go all the way round for the same two poses (an arm wheeling through the air)
void turnMix(double a[3], const double b[3], double w, int order);
// a part's nine pose numbers (move, turn, size) toward another's
// (a clip between two of its frames, every part turned the short way: for baked clips whose joints spin fast)
std::vector<double> poseBetween(const struct MeshModel& m, int clip, float time);
void partMix(double* a, const double* b, double w, int order);
struct PartBox { int part = -1; V3 c, x, y, z; };   // a posed part's box: its middle, and from it to three sides (file units)
struct MeshReach { int root = -1, mid = -1, end = -1; V3 target{ 0, 0, 0 }; double weight = 0;
    bool keep = false; V3 up{ 0, 1, 0 }; };   // keep: the end (a foot) stays turned as the pose has it, not with the limb - then leaned so its up is this one (the slope it stands on)
struct AnimTrack { int part = 0, prop = 0, axis = 0; std::vector<float> time, value; };   // prop: 0 move, 1 turn, 2 size
struct AnimClip { std::string name; float length = 0; std::vector<AnimTrack> tracks; };

struct MeshModel {
    std::string name, source;                         // source: the file it was imported from
    std::vector<MeshVert> raw;                        // positions in the file's units
    std::vector<uint32_t> idx;                        // triangles; cross(b - a, c - a) points outwards (like the block meshes)
    int tw = 1, th = 1; std::vector<uint8_t> tex{ 255, 255, 255, 255 };   // RGBA, one picture (several are packed into one)
    double unitScale = 1;                             // blocks per file unit (Blockbench: 1/16)
    std::vector<MeshPart> parts; std::vector<uint16_t> vpart;   // vpart: per vertex, 0xFFFF = does not move
    std::vector<AnimClip> clips;                      // e.g. "open" and "close" of a door
    std::vector<MeshIK> ik;                           // IK chains: a clip that moves a chain's target bends that limb to it
    // looks to switch between (Lorey's hair styles: Blockbench cubes named hair_<style>_<part>, hidden ones too): per vertex 0 = always
    // there, k = looks[k - 1]'s; lookOn: the one the file shows (1-based, 0 none). They don't count toward its size
    std::vector<std::string> looks; std::vector<uint8_t> vlook; int lookOn = 0;
    int findLook(const std::string& name) const;   // 1-based; 0 if there is none
    // worked out by update()
    V3 lo{ 0, 0, 0 }, hi{ 0, 0, 0 }; double sx = 0, sy = 0, sz = 0; V3 pivot{ 0, 0, 0 }; bool transparent = false;
    void update();
    void mirrorX();                                   // from the files' right-handed space into the engine's left-handed one (x -> -x; done on import)
    ModelFrame frame() const { return { sx, sy, sz, pivot }; }
    V3 blockPos(const MeshVert& v) const { return { (v.p[0] - lo.x) * unitScale, (v.p[1] - lo.y) * unitScale, (v.p[2] - lo.z) * unitScale }; }
    size_t triangles() const { return idx.size() / 3; }
    // the corners with the moving parts where an animation has them at `time` seconds (no clip: as imported)
    std::vector<MeshVert> posed(int clip, float time) const;
    // the same in two steps, so poses can be blended: each moving part's 9 numbers (move xyz, turn xyz in degrees, size xyz)
    // where the clip has them (no clip: at rest), then the corners for such a pose
    std::vector<double> pose(int clip, float time) const;
    std::vector<PartBox> partBoxes(const std::vector<double>& pose, const std::vector<char>* ikOn = nullptr, const std::vector<MeshReach>* reach = nullptr) const;   // round each part that has something to see
    std::vector<MeshVert> posedFrom(const std::vector<double>& pose, const std::vector<char>* ikOn = nullptr, const std::vector<MeshReach>* reach = nullptr) const;   // ikOn: per IK chain, bend it (none: no IK)
    std::vector<char> ikUsedBy(int clip) const;      // per IK chain: does the clip move its target (then the limb follows it)
    V3 jointRest(int part) const;                     // where a part's joint is at rest (file units): Blockbench keeps it as the pivot, FBX in the part's move from its parent
    V3 partPoint(const std::vector<double>& pose, int part) const;
    std::vector<V3> partCarry(const std::vector<double>& pose, int part, const std::vector<V3>& pts, const std::vector<char>* ikOn = nullptr, const std::vector<MeshReach>* reach = nullptr) const;   // points (file units, at rest) carried along with a part, in that pose (a sword in a hand)   // where a part's turning point is in that pose (a socket, a grip, an IK target)
    std::vector<V3> carryAll(const std::vector<double>& pose, const std::vector<std::pair<int, V3>>& pts, const std::vector<MeshReach>* reach = nullptr) const;   // many points at once, each with its own part
    int openingClip(bool closing = false) const;     // "open", or one with that word in its name ("chest open"); closing: the same for "close"; -1: none
    float lidFront() const;                          // a chest's front, across from its lid's hinge: how far round from +Z (0, 90, 180 or -90 degrees)
    bool restClosed();                               // something that only opens and closes, built standing open: at rest as its opening begins. True: it was changed
    int findClip(const std::string& name) const;   // not case-sensitive; -1 if there is none
    bool save(const std::string& path) const;
    bool load(const std::string& path);
};

// by the file's extension: .bbmodel, .obj, .gltf, .glb, .fbx (text or binary). On failure: false and a message for the user.
// see-through gaps between the painted faces of a picture (a face's edge shows the sky through them): each empty pixel that no face covers takes the
// colour of a painted one beside it, `wide` pixels far, the one to its right or below first. mask: that paint mask instead, by the same pixels
int fillGaps(MeshModel& m, int wide = 2); int fillMaskGaps(const MeshModel& m, std::vector<uint8_t>& mask, int wide = 2);
bool importModel(const std::string& path, MeshModel& out, std::string& error);
bool isModelFile(const std::string& path);
// collision: the inside of the shape as boxes, in model space (blocks, 0 .. size)
std::vector<Box3> meshBoxes(const MeshModel& m, int maxCells = 24, bool stillOnly = false);   // cubes of at least 1/8 block; stillOnly: without the moving parts
Box3 doorOpening(const MeshModel& m);   // a door's opening (model space, blocks): where its moving parts are, else the middle of it

// built-in looks for helper objects: "@health", "@key", "@gem" (pickups), "@checkpoint", "@teleporter" (pads), "@zone" (a 1-block cube), "@light", "@emitter"
bool builtinShape(const std::string& name, MeshModel& out);
std::vector<std::string> builtinShapeNames();

// three small example models (for screenshots and tests): a Blockbench lamp post, an .obj rock, a glTF crystal
std::vector<std::string> writeDemoModels(const std::string& dir);

} // namespace mc
