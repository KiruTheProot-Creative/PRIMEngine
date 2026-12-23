// difficulty.h : how hard a journey is (Lorey's six levels, 2026-12-23): how much damage gets through to him, and how fast the enemies are.
// Nothing else. The last one is one life: it is chosen at the start and stays.
#pragma once

namespace mc {

struct Difficulty { const char* name; float damage, speed; const char* about; };   // (1: as made)
constexpr int kDifficulties = 6, kNormal = 2, kOneLife = 5;
inline const Difficulty& difficulty(int i) {
    static const Difficulty d[kDifficulties] = {
        { "Story", 0.4f, 0.8f, "For those who came to hear the legend." }, { "Easy", 0.7f, 0.9f, "Room to learn. A mistake hurts, but it rarely kills." }, { "Normal", 1, 1, "The way it was meant to be." },
        { "Hard", 1.3f, 1.1f, "Walking away no longer helps. Now you have to run." }, { "Nightmare", 1.6f, 1.2f, "You will learn every one of their moves, or you will not get far." }, { "I genuinely hate myself", 2, 1.3f, "" } };
    return d[i < 0 || i >= kDifficulties ? kNormal : i];
}
inline int difficultyNext(int now, int by) { return now == kOneLife ? kOneLife : (now + by + kOneLife) % kOneLife; }   // changed during a journey: never into the last one, never out of it

}
