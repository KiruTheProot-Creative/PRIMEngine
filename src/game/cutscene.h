// cutscene.h : a scene before a fight, from a .json in the project (Lorey's: camera, lines, clips by frame, 24 a second). Its clock runs by itself,
// but waits at the end of each line until the player goes on. Lengths are model pixels in the scene's own space: the hero walks toward -z,
// the other one stands at `z` with his back to him. Plain C++, tested on Linux.
#pragma once
#include "game.h"
#include <string>
#include <vector>

namespace mc {

struct Cutscene {
    struct Clip { double frame = 0; std::string name; };
    struct Line { double opens = 0, holds = 0; std::string text; };   // holds: the clock waits here until it is read; key words between *stars*
    struct Key { double frame = 0; V3 eye, at; double fov = 40; };
    std::string prefix;                              // the clips' prefix: whose scene it is
    std::vector<Clip> clips; std::vector<Line> lines; std::vector<std::vector<Key>> cuts;   // cuts: the camera, each on its own
    double z = -88, from = 205, to = 112, walk = 93; std::string turnAfter;   // the hero's way; at the end of this clip the other one stands turned about
    std::string tag, small_, big; double title = 0, end = 0;
    double starts = 0, slam = 0, relight = 0, outNear = 0, outFar = 0; std::vector<std::pair<float, float>> fire;   // the reveal: frames after `starts`; fire: frame, how far along the blade (pixels)
    double fireAt = 6;
    bool load(const std::string& json);              // false: not a scene
    int clipAt(double f) const;                      // the clip that plays then
    void camera(double f, V3& eye, V3& at, double& fov) const; int cutAt(double f) const;
    double fireTo(double f) const;                   // how much of the blade burns (pixels from fireAt)
};
struct CutsceneRun {                                 // it playing
    bool on = false; double t = 0; int line = -1; bool open = false, over = false;   // t: frames; line: the one said last
    enum { Opens = 1, Jumped = 2, Over = 4 };
    int step(const Cutscene& c, double dt);          // what happened: a line opens now, it is over
    int read(const Cutscene& c);                     // the open line has been read: on to what comes after it
};
// where it plays: from the other one's place toward where the hero comes from. A room too short for it: first the empty middle between them goes (gap: pixels left out),
// then all of it is squeezed (k). size: how big the other one is against the scene's own; lift: the floor rises that much a block toward the hero
struct CutsceneStage { V3 at{ 0, 0, 0 }, dir{ 0, 0, 1 }; double px = 1.8 / 32, k = 1, z = -88, lift = 0, gap = 0, size = 1, stop = 200;   // stop: how far from him the hero stops (pixels)
    double along(double z_) const; V3 world(V3 p) const; V3 view(V3 p) const; double fit(double full, double free);   // along: that place's distance from him; view: a point of the camera (near him it goes with his size, near the hero it stays); fit: into this many pixels, how much of it is left
    };   // at: his feet; dir: toward the hero

}
