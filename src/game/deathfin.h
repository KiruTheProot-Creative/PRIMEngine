// deathfin.h : an enemy finishes the hero (Lorey's death_finishers*.json, v45). A blow that would kill him anyway becomes a finisher: the
// enemy plays one clip, the hero another, then black and the death screen. They are built like the hero's own finishers (combat.h) with
// the roles swapped: here "hero" is the ATTACKER's clip and "victim" the hero's; the numbers are in the attacker's frame.
#pragma once
#include "combat.h"
#include <string>
#include <vector>

namespace mc {

struct DeathFinisher : FinisherDef {
    std::string enemy;                                // whose it is, in Lorey's words ("skeleton", "shifter")
    float size = 1;                                   // the attacker's pixels are this many of the hero's: made for that size only
    int drop = -1, lightOut = -1, glows = -1;         // frames: his weapons fall; the lantern at his hip goes dark; the killer begins to glow
    float blackFrom = 0, blackTo = 0;                 // the picture fades to black over these frames
    float blackAt(float frame) const;                 // 0..1
};
// own: the hero's finishers (the Shifter's are those, with the roles swapped). False: not readable, the list stays as it was
bool loadDeathFinishers(const std::string& text, const std::vector<FinisherDef>& own, std::vector<DeathFinisher>& list, std::string* error = nullptr);
// which of them this enemy can play on this hero: both have the clip, he is about the size it was made for, the Shifter only his own
std::vector<int> deathFinishersFor(const std::vector<DeathFinisher>& list, const std::vector<std::string>& heroClips, const std::vector<std::string>& foeClips, double foeSize, bool shifter, const std::string& prefix = "");
// the attacker's clip under his kind's own prefix (skel_fin_look: skelshield_fin_look), if he has that one; else its name as written
std::string deathClip(const DeathFinisher& d, const std::vector<std::string>& foeClips, const std::string& prefix);

// clips an older version of a model lacks, taken from another version with the very same parts (body_v44 from body_v47): how many
int borrowClips(struct MeshModel& m, const MeshModel& from, const std::vector<std::string>& names);

// the death screen (seconds since he died, or since the finisher's black): its two lines, how far each has come up
constexpr double kDeathScreen = 4.6;                  // at least so long before he comes back ...
constexpr double kDeathWait = 2.2;                    // ... a key may end it from here on
inline float deathLine(double t, int line) { const double x = std::min(1.0, std::max(0.0, (t - (line ? 1.5 : 0.4)) / 0.8)); return (float)(x * x * (3 - 2 * x)); }

}
