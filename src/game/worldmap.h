// worldmap.h : the world map (Lorey's Map tab, 2026-12-15): what he has seen of the world (recorded as he walks, a chunk at a time:
// each column's kind and height), drawn as a hand-inked parchment: the paper mottled, water darker and hatched along the shore, an
// inked coastline, small trees for forests and peaks for hills, dotted roads; unexplored ground burnt away at the edges.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace mc {

enum class MapKind : uint8_t { Unknown, Land, Water, Trees, Rock, Sand, Road, Snow };
struct MapColumn { MapKind kind = MapKind::Unknown; int16_t h = 0; uint32_t rgb = 0; };   // rgb: the top block's colour (0xBBGGRR; 0 unknown)
MapKind mapKindOfBlock(const std::string& blockName, bool liquid);   // "Oak Leaves" -> Trees, water -> Water, "Gravel path" -> Road ...

struct WorldMapData {
    std::map<std::pair<int, int>, std::array<MapColumn, 256>> chunks;   // 16 x 16 columns each, by chunk (x >> 4, z >> 4)
    bool explored(int cx, int cz) const { return chunks.count({ cx, cz }) > 0; }
    MapColumn at(int x, int z) const;                 // (Unknown where not explored)
    void put(int cx, int cz, const std::array<MapColumn, 256>& cols) { chunks[{ cx, cz }] = cols; }
    bool bounds(int& x0, int& z0, int& x1, int& z1) const;   // the explored area, in blocks (x1, z1 one past the end)
    std::vector<uint8_t> bytes() const; bool fromBytes(const std::vector<uint8_t>& b);   // (saved beside the journey)
};

struct Parchment { int w = 0, h = 0; int x0 = 0, z0 = 0; int ppb = 4; std::vector<uint8_t> rgba; };   // ppb: pixels a block; (x0, z0): the block at the top left
// draws blocks [x0, x1) x [z0, z1) at ppb pixels a block (unexplored: see-through, the edge around it burnt)
void drawParchment(const WorldMapData& map, int x0, int z0, int x1, int z1, int ppb, Parchment& out, uint32_t seed = 7);

}
