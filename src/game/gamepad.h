// gamepad.h : controllers (Xbox, PlayStation, the Switch Pro Controller...) - what each button is called on each one, which action each
// button does, the sticks' dead zone, and a controller moving through the menus (held directions repeat). The app reads the controller
// through SDL3 (app_gamepad.cpp); this part is plain C++, tested.
#pragma once
#include <string>

namespace mc {

enum class Act;

// the buttons by where they sit (SDL's positions): South is Xbox A / PlayStation Cross / Switch B
enum class PadButton { South, East, West, North, Back, Start, LeftStick, RightStick, LeftShoulder, RightShoulder,
                       DpadUp, DpadDown, DpadLeft, DpadRight, LeftTrigger, RightTrigger, COUNT };
enum class PadKind { Xbox, PlayStation, SwitchPro, Other };

const char* padButtonKey(PadButton b);                  // "south"... (in settings.txt)
int padButtonFromKey(const std::string& k);            // -1: none
std::string padButtonLabel(PadButton b, PadKind k);     // what is printed on it: "A", "Cross", "ZR", "+"...

// which button does each action (-1: none; moving is the left stick, the camera the right one)
struct PadBinds {
    int btn[32];
    PadBinds();
    int of(Act a) const;
    void set(Act a, int button);                        // another action using that button loses it
    bool uses(Act a, int button) const;
};
bool padActBindable(Act a);                             // (not the four ways of moving: the stick is those)

// the controller's state this frame
struct PadState {
    bool connected = false; PadKind kind = PadKind::Other; std::string name;
    bool b[(int)PadButton::COUNT] = {};
    float lx = 0, ly = 0, rx = 0, ry = 0;               // sticks, -1..1 (y: down is +)
    bool down(PadButton x) const { return connected && b[(int)x]; }
};
// a stick with its dead zone (round, the rest stretched to reach 1): out x / y, its length 0..1
void padStick(float x, float y, float deadzone, float& ox, float& oy);

// which face button says yes (the Switch: A, on the right; others: the bottom one). confirmMode: 0 by the controller, 1 bottom, 2 right
PadButton padConfirm(PadKind k, int confirmMode);
PadButton padCancel(PadKind k, int confirmMode);

// moving through the menus: the d-pad or the left stick (held: repeats), yes / back, the shoulders for tabs
enum class PadNav { None, Up, Down, Left, Right, Confirm, Back, TabLeft, TabRight, Reset, Start };
struct PadMenuNav {
    float hold[4] = {}; bool prev[(int)PadButton::COUNT] = {}; bool stickPrev[4] = {};
    // the events this frame (at most a few), into out[]; returns how many
    int step(const PadState& s, float dt, int confirmMode, PadNav out[8]);
};

}
