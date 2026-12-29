#pragma once
// packrule.h : one rule of the enemies that turn up by themselves in a world (packs.h), as world.txt keeps it
#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>

namespace mc {

constexpr uint32_t kPackId = 0xFFFFFE00u;                // its objects in play (never saved): 64 numbers, one after the other
constexpr int kPackIds = 64, kPackMost = 8;              // (never more than kPackMost together)
inline bool isPackFoe(uint32_t id) { return id >= kPackId && id < kPackId + (uint32_t)kPackIds; }

struct PackRule {
    enum When { Always, Night, Day };
    std::string name; bool on = true;
    std::string where;                                   // "": the whole world but its dark zones; "a:<number>": an area of the map; "z:<name>": a zone
    std::vector<std::string> kinds;                      // the kinds' ids; each one that comes is one of them, by chance
    int from = 3, to = 4;                                // so many
    float minutes = 6;                                   // about this long between two packs
    int when = Always; bool call = true;                 // call: heard before they come
};
void packRulesSave(std::ostream& f, const std::vector<PackRule>& v); bool packRuleLine(const std::string& rest, PackRule& r);   // (a line "pack ..." of world.txt)

} // namespace mc
