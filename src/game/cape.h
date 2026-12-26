// cape.h : a cape that hangs from someone's back (Lorey's concept, tested outside the engine first): a small piece of cloth worked out while
// playing. Its shape at rest, its grid and its two sides come from an imported model (cape_outside and cape_inside, like Lorey's); how it moves
// comes from its weight, the air and the body under it, whose bones are boxes it can't pass. Plain C++, tested on Linux.
#pragma once
#include "bodyshape.h"
#include "meshmodel.h"
#include <vector>

namespace mc {

struct CapeShape {                                   // read from the model: a grid of points, row by row from the shoulders down
    int cols = 0, rows = 0; std::vector<V3> rest;    // file units (the wearer's own space)
    std::vector<float> uvOut, uvIn;                  // two a point: where the picture's outside and inside have it
    bool from(const MeshModel& m);                   // false: not a cape
};
struct CapeCloth { float gravity = 450, air = 0.03f, stiff = 0.6f; };   // Lorey's heavy one (model pixels, seconds). A light one: 225, 0.075, 0.15
enum { CapeLow, CapeMedium, CapeHigh, CapeUltra };

struct Cape {
    int cols = 0, rows = 0, split = 1; bool round = false; std::vector<V3> rest, p, was, top; std::vector<float> uvOut, uvIn;   // p: now, in the world (blocks)
    bool hung = false;                               // it has its place in the world (else it starts hanging still)
    void make(const CapeShape& s, int quality);      // its own grid, finer or coarser than the model's
    // hang: every point of it at rest, where the wearer's back has them now. back: away from his back. floor: the ground's height. px: blocks a model pixel
    V3 backOf(const std::vector<V3>& hang, V3 otherwise) const;   // the way his back looks now (he may turn inside a clip); lying down: as given
    void step(double dt, const CapeCloth& c, const std::vector<V3>& hang, V3 back, const std::vector<BodyBox>& body, double floor, V3 wind, double px);
    void mesh(const std::vector<BodyBox>& body, V3 back, double px, V3 origin, std::vector<MeshVert>& v, std::vector<uint32_t>& idx) const;   // both sides, 0.5 pixels apart, seen from origin
    double stretch(double px) const;                 // the worst of its lengths against rest (1: as at rest)
private:
    struct Link { int a, b; double len; float k; bool only; }; std::vector<Link> links; double left = 0; void small_(double h, const CapeCloth& c, V3 back, const std::vector<BodyBox>& body, double floor, V3 wind, double px);
};
V3 capeOut(V3 p, const std::vector<BodyBox>& body, double by, V3 back);   // out of the boxes (and `by` more), rather through his back than through his front

}
