// difficulty.h : how hard a journey is (Lorey's six levels, 2026-12-23): how much damage gets through to him, and how fast the enemies are.
// Since 2026-12-24 also how much health they have (the last level: 2.5 times) and how much stagger brings them to their knee. Nothing else. The last one is one life: it is chosen at the start and stays.
#pragma once

namespace mc {

struct Difficulty { const char* name; float damage, speed, health, poise; const char* about; };   // (1: as made)
constexpr int kDifficulties = 6, kNormal = 2, kOneLife = 5;
inline const Difficulty& difficulty(int i) {
    static const Difficulty d[kDifficulties] = {
        { "Story", 0.4f, 0.8f, 0.7f, 0.6f, "For those who came to hear the legend." }, { "Easy", 0.7f, 0.9f, 0.85f, 0.8f, "Room to learn. A mistake hurts, but it rarely kills." }, { "Normal", 1, 1, 1, 1, "The way it was meant to be." },
        { "Hard", 1.7f, 1.1f, 1.4f, 1.2f, "Walking away no longer helps. Now you have to run." }, { "Nightmare", 2.5f, 1.2f, 1.8f, 1.4f, "You will learn every one of their moves, or you will not get far." }, { "I genuinely hate myself", 3.5f, 1.3f, 2.5f, 1.6f, "" } };
    return d[i < 0 || i >= kDifficulties ? kNormal : i];
}
inline float difficultyFelt(int i) { const float d = difficulty(i).damage; return d > 2 ? 2 / d : 1.f; }   // how hard a hit throws him about: only up to twice as hard, or every small cut would knock him down
inline int difficultyNext(int now, int by) { return now == kOneLife ? kOneLife : (now + by + kOneLife) % kOneLife; }   // changed during a journey: never into the last one, never out of it

}
