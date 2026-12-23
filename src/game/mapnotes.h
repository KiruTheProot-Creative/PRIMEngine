// mapnotes.h : the map editor's notes on a world (the developer draws them by hand): areas (a house, a shop, a field ... an outline),
// paths (lines with a width: also the NPCs' roads) and text labels in three sizes. Saved per world as plain text (mapnotes.txt);
// shown on the in-game map where he has explored.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace mc {

enum class AreaKind { House, Shop, Inn, Plaza, Field, Forest, Water, Other, COUNT };
const char* areaKindName(AreaKind k);
uint32_t areaKindColor(AreaKind k);   // a parchment-friendly tint (0xBBGGRR)

struct MapPt { double x = 0, z = 0; };
struct MapArea { std::string name; AreaKind kind = AreaKind::House; std::vector<MapPt> pts; bool onMap = true; int id = 0; };
struct MapPath { std::string name; std::vector<MapPt> pts; float width = 2; int id = 0; };
enum class LabelSize { Region, Place, Small };
struct MapLabel { std::string text; MapPt at; LabelSize size = LabelSize::Place; int id = 0; };

struct MapNotes {
    std::vector<MapArea> areas; std::vector<MapPath> paths; std::vector<MapLabel> labels;
    int nextId = 1;
    bool save(const std::string& path) const;   // (areas under 3 points and paths under 2 are left out)
    bool load(const std::string& path);         // (no file: empty, true)
};

bool outlineContains(const std::vector<MapPt>& pts, double x, double z);
bool areaContains(const MapArea& a, double x, double z);   // (even-odd: a point in the outline)

}
