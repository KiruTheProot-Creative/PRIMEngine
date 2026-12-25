// facing.h : a chunk's triangles sorted by the side they face, so the ones turned away from the camera are never sent to the card.
// Of a cube's six sides at most three can face a point outside it. The card throws the others away too, but only after working out all
// their corners. The index list is written so that each of the eight possible sets of three sides lies in one piece: still one draw a chunk.
#pragma once
#include <cstdint>

namespace mc {

struct MeshData;

struct FaceSort {
    static constexpr int SLOTS = 12;       // the sides in the order FACE_SLOT (each twice), after the triangles that always go (slopes, plants, odd shapes)
    bool on = false;                       // not sorted: draw everything (0 .. the mesh's own count)
    bool sways = false;                    // leaves in the wind: their sides tilt a little
    uint32_t at[SLOTS + 1] = {};           // where each slot starts in the index list; at[0]: how many indices always go
    float edge[6] = {};                    // per side: the plane that shows first (+ sides: the lowest, - sides: the highest); relative to the mesh's origin
    uint8_t have = 0;                      // which sides there are any of
    uint32_t all() const { return at[6]; } // (everything once: from 0, this many)
};
struct FaceRange { uint32_t first = 0, count = 0; };

// sorts the mesh in place (its corners too: what is drawn together lies together). Afterwards the index list holds everything once
// (0 .. all()), then the sides again in another order. Moves nothing and drops nothing.
void sortByFacing(MeshData& m, FaceSort& out);
void setFaceSorting(bool on);   // (the workers sort what they build; off: only to compare the two ways)
bool faceSorting();
// the sides (bit f: side f, F_PX ...) that can face the eye. eye: relative to the mesh's origin; size: the mesh's box (0 .. size);
// sway: how strong the leaves move (the shader's gExtra.z)
int facingSides(const FaceSort& s, const float eye[3], float size, float sway);
// what to draw for these sides: 0, 1 or 2 pieces of the index list. Returns how many
int facingRanges(const FaceSort& s, int sides, FaceRange out[2]);
// the sides facingRanges(s, sides) leaves out, each once (at most 6 pieces): only to check that they really show nothing
int leftOutRanges(const FaceSort& s, int sides, FaceRange out[6]);
// where a view-projection looks from (row vectors, as the shaders use it: 16 floats, row by row). false: a parallel view (the sun)
bool eyeOf(const float m[16], float eye[3]);

} // namespace mc
