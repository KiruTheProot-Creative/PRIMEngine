// enemypack.h : enemies that fight him together. One shared mind gives each a place around him and says who may attack when: they wake each
// other, spread out round him (running in an arc, not through him), strike in waves, warn before they strike from behind, step in for
// one who is down, and the last one left changes his mood. Plain C++, tested on Linux.
#pragma once
#include "enemy.h"
#include <functional>
#include <map>

namespace mc {

struct PackFoe {                                     // one enemy, as he is this frame
    uint32_t id = 0; V3 pos{ 0, 0, 0 }; EnemyState st = EnemyState::Idle;
    int atOnce = 3;                                  // this many may attack together, says his kind (EnemyDef::atOnce)
    double ring = 3;                                 // how far from him he waits (blocks)
    double call = 9;                                 // wakes friends this near (0: never)
};
struct PackOrder {                                   // what he is to do (into his EnemySenses)
    bool together = false;                           // there are others: the rest of this counts
    bool may = true, start = true;                   // may close in and attack; may begin this very moment
    bool called = false, warn = false;               // a friend woke him; make a sound now (about to strike from behind)
    V3 goal{ 0, 0, 0 };                              // where to run
    double arc = 0;                                  // how far round he still has to go (blocks; + the way yaw grows)
    int drift = 1;                                   // waiting in place: which way round they all circle
    double mood = 1;                                 // his pauses are this many times as long
};
struct EnemyPack {
    // sees: nothing solid between two of them. room: he can walk straight from the hero to there. look: which way the hero looks (radians, sin x cos z)
    using Clear = std::function<bool(V3, V3)>;
    std::map<uint32_t, PackOrder> step(const std::vector<PackFoe>& foes, V3 hero, double look, bool open, const Clear& sees, const Clear& room, double dt);
    int attacking = 0, fighting = 0;                 // (this frame)
private:
    struct Mind { bool token = false, was = false, seen = false, clear = true; double tokenT = 0, wait = 0, call = 0, warn = -1, roomT = 0; };
    std::map<uint32_t, Mind> mind; double sinceStart = 9, sincePair = 0, driftT = 4, turnT = 0; int drift = 1, peak = 0; uint32_t next = 0;
};

}
