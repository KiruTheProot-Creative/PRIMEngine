// skills.h : the skill trees (Lorey's Skills artboard, the skill tree request of 2026-12-12): six trees, one per attribute; each has
// use skills (One-handed, Shield ...) that rise as he uses them, and skills (nodes joined by lines) with any number of ranks, bought with
// skill points from level-ups. A rank can need a use level; a skill can need others before it. All in the project's skills.txt.
#pragma once
#include <map>
#include <string>
#include <vector>

namespace mc {

struct Bag;

struct SkillRank {
    std::string text;                                 // what the player reads: "+10% damage, +5% stagger"
    std::string effect;                               // what the game does: "damage_one_handed 10; stagger 5" (the rank's total, not added to the ranks before)
    int needUse = 0;                                  // the use level it needs
};
struct SkillDef {
    std::string id, name, line;
    int tree = 0;                                     // STR .. CHA (items.h)
    std::string use;                                  // the use skill whose level its ranks need (an id in the same tree)
    float x = 200, y = 500;                           // where it sits in its tree (the tree's own 1000 x 860 space)
    int cost = 1;                                     // skill points a rank
    std::vector<SkillRank> ranks;
    std::vector<std::string> needs;                   // skills that need a rank before it (the lines in the tree)
};
struct UseSkill {
    std::string id, name;                             // "one_handed", "One-handed"
    int tree = 0; float x = 120;                      // its use bar, in the tree (it runs from y 724 at 0 to y 144 at 100)
    std::string raisedBy = "hit_one_handed";          // what raises it (skillUseKinds)
    std::string raisedText = "hitting with one-handed weapons";
    float rate = 0.6f;                                // use levels a use, near 0 (slower as it climbs)
};
extern const char* const kSkillUses[];                // what can raise a use skill (the game calls them): "hit_one_handed" ...
extern const int kSkillUseCount;
extern const char* const kSkillEffects[];             // the effect names the game knows: "damage_one_handed" ...
extern const int kSkillEffectCount;
inline float skillUseY(float level) { return 724 - level * 5.8f; }   // a use level's height in the tree (Lorey's layout)

struct SkillTrees {
    std::vector<UseSkill> uses; std::vector<SkillDef> skills;
    int pointsPerLevel = 2, xpPerLevel = 250;         // a level needs xpPerLevel x the level it is
    float levelHealth = 4, levelStamina = 4, levelMana = 4;   // each level-up also gives a little of each
    SkillDef* find(const std::string& id); const SkillDef* find(const std::string& id) const;
    const UseSkill* findUse(const std::string& id) const;
    std::string uniqueId(const std::string& name) const;
    std::string text() const; bool parse(const std::string& text);
    bool load(const std::string& path); bool save(const std::string& path) const;
    static SkillTrees examples();                     // Lorey's Strength tree (One-handed, Two-handed, Shield)
};

// what a journey has: unspent points, the ranks bought (confirmed and still to confirm), the use levels, the levels' extras
struct SkillProgress {
    enum State { Owned, Partial, Buy, Locked };
    int points = 0;
    std::map<std::string, int> ranks, pending;        // pending: bought in the menu, not confirmed yet (can be taken back)
    std::map<std::string, float> useLevel;
    int levelsGained = 0;                             // (for the health / stamina / mana a level gives)
    int rank(const std::string& id) const;            // with the pending ones
    int pendingTotal() const;
    float use(const std::string& id) const;
    State state(const SkillTrees& t, const SkillDef& d) const;
    bool canAdd(const SkillTrees& t, const SkillDef& d, std::string& why) const;
    bool add(const SkillTrees& t, const std::string& id, std::string& why);
    bool takeBack(const SkillTrees& t, const std::string& id);
    int pendingCost(const SkillTrees& t) const; int available(const SkillTrees& t) const;   // points: the unspent ones, with the pending ranks still in them
    void confirm(const SkillTrees& t); void cancel(const SkillTrees& t);
    int raise(const SkillTrees& t, const std::string& kind, float times = 1);   // a use: every use skill it raises (how many rose a whole level)
    float effect(const SkillTrees& t, const std::string& name) const;   // the confirmed ranks' total of one effect
    std::string text() const; bool parse(const std::string& text);
};
// XP into levels: while the bag has a level's worth, a level up (its points into p); how many
int levelUps(Bag& bag, const SkillTrees& t, SkillProgress& p);

}
