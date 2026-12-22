// heropicture.h : the hero in the menu's Inventory tab (Lorey's Main.dc.html): how he stands with what he wears, and the camera in front of
// him. The picture itself is drawn by the app (app_menuhero.cpp).
#pragma once
#include "heroanim.h"
#include "weapons.h"
#include <string>

namespace mc {

// the clips he stands with, holding this (main: the weapon, -1 empty hands; shield: one on his arm; twoHanded: a sword for both hands):
// that weapon's own standing clip if the model has it, else its guard, else the plain one
HeroClips heroPictureClips(const MeshModel& m, const HeroClips& base, int main, bool shield, bool twoHanded);

// the camera: in front of someone bodyH blocks tall whose feet are at 0, 0, 0 (facing +z when not turned), seeing him whole with room for
// what he holds. fill: how much of the picture's height he takes. eye: where it is; it looks straight along -z
struct PictureCamera { V3 eye{ 0, 0, 0 }; double fovY = 0.35; };   // (radians; narrow: hardly any perspective)
PictureCamera heroPictureCamera(double bodyH, double fill);
// where a point lands in the picture: 0..1 from its left and top (aspect: width / height)
void heroPicturePoint(const PictureCamera& c, double aspect, V3 p, double& u, double& v);

}
