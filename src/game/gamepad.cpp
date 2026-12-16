// gamepad.cpp : see gamepad.h
#include "gamepad.h"
#include "game.h"
#include <algorithm>
#include <cmath>

namespace mc {

static const char* kKeys[(int)PadButton::COUNT] = { "south", "east", "west", "north", "back", "start", "left_stick", "right_stick", "left_shoulder", "right_shoulder",
                                                    "dpad_up", "dpad_down", "dpad_left", "dpad_right", "left_trigger", "right_trigger" };
const char* padButtonKey(PadButton b) { int i = (int)b; return i >= 0 && i < (int)PadButton::COUNT ? kKeys[i] : ""; }
int padButtonFromKey(const std::string& k) { for (int i = 0; i < (int)PadButton::COUNT; i++) if (k == kKeys[i]) return i; return -1; }

std::string padButtonLabel(PadButton b, PadKind k) {
    static const char* xb[] = { "A", "B", "X", "Y", "View", "Menu", "LS", "RS", "LB", "RB", "D-pad up", "D-pad down", "D-pad left", "D-pad right", "LT", "RT" };
    static const char* ps[] = { "Cross", "Circle", "Square", "Triangle", "Create", "Options", "L3", "R3", "L1", "R1", "D-pad up", "D-pad down", "D-pad left", "D-pad right", "L2", "R2" };
    static const char* sw[] = { "B", "A", "Y", "X", "-", "+", "L stick", "R stick", "L", "R", "D-pad up", "D-pad down", "D-pad left", "D-pad right", "ZL", "ZR" };
    int i = (int)b; if (i < 0 || i >= (int)PadButton::COUNT) return "-";
    return k == PadKind::PlayStation ? ps[i] : k == PadKind::SwitchPro ? sw[i] : xb[i];
}

PadBinds::PadBinds() {
    for (int& x : btn) x = -1;
    auto put = [&](Act a, PadButton p) { btn[(int)a] = (int)p; };
    put(Act::Jump, PadButton::South); put(Act::Dodge, PadButton::East); put(Act::Use, PadButton::West); put(Act::Finisher, PadButton::North);
    put(Act::Attack, PadButton::RightShoulder); put(Act::Block, PadButton::LeftShoulder); put(Act::LockOn, PadButton::LeftTrigger); put(Act::Parry, PadButton::RightTrigger);
    put(Act::Bash, PadButton::RightStick); put(Act::Sprint, PadButton::LeftStick); put(Act::Crouch, PadButton::DpadDown); put(Act::Map, PadButton::Back); put(Act::Menu, PadButton::DpadUp); put(Act::Wheel, PadButton::DpadLeft); put(Act::Cast, PadButton::DpadRight);
}
int PadBinds::of(Act a) const { int i = (int)a; return i >= 0 && i < 32 ? btn[i] : -1; }
bool PadBinds::uses(Act a, int button) const { return button >= 0 && of(a) == button; }
void PadBinds::set(Act a, int button) {
    if (button >= 0) for (int i = 0; i < (int)Act::COUNT; i++) if (i != (int)a && btn[i] == button) btn[i] = -1;
    btn[(int)a] = button;
}
bool padActBindable(Act a) { return a != Act::Forward && a != Act::Back && a != Act::Left && a != Act::Right; }

void padStick(float x, float y, float dz, float& ox, float& oy) {
    float l = std::sqrt(x * x + y * y); dz = std::clamp(dz, 0.f, 0.9f);
    if (l <= dz || l < 1e-6f) { ox = oy = 0; return; }
    float k = std::min(1.f, (l - dz) / (1 - dz)) / l; ox = x * k; oy = y * k;
}

PadButton padConfirm(PadKind k, int mode) { bool right = mode == 2 || (mode == 0 && k == PadKind::SwitchPro); return right ? PadButton::East : PadButton::South; }
PadButton padCancel(PadKind k, int mode) { return padConfirm(k, mode) == PadButton::East ? PadButton::South : PadButton::East; }

int PadMenuNav::step(const PadState& s, float dt, int mode, PadNav out[8]) {
    int n = 0; if (!s.connected) { for (bool& p : prev) p = false; for (float& h : hold) h = 0; return 0; }
    auto press = [&](PadButton b) { return s.b[(int)b] && !prev[(int)b]; };
    // the four ways: the d-pad or the stick; the first at once, held: again after 0.4 s, then every 0.1 s
    float sx, sy; padStick(s.lx, s.ly, 0.5f, sx, sy);
    bool sU = sy < -0.01f, sD = sy > 0.01f, sL = sx < -0.01f, sR = sx > 0.01f;
    if ((sU || sD) && (sL || sR)) { if (std::fabs(sx) > std::fabs(sy)) sU = sD = false; else sL = sR = false; }   // (a diagonal stick: its stronger way)
    bool dir[4] = { s.down(PadButton::DpadUp) || sU, s.down(PadButton::DpadDown) || sD, s.down(PadButton::DpadLeft) || sL, s.down(PadButton::DpadRight) || sR };
    const PadNav ways[4] = { PadNav::Up, PadNav::Down, PadNav::Left, PadNav::Right };
    for (int i = 0; i < 4; i++) {
        if (!dir[i]) { hold[i] = 0; continue; }
        if (hold[i] == 0) { out[n++] = ways[i]; hold[i] = 1e-4f; continue; }
        float before = hold[i]; hold[i] += dt;
        if (hold[i] >= 0.4f && n < 8) { int a = (int)std::floor((before - 0.4f) / 0.1f), b = (int)std::floor((hold[i] - 0.4f) / 0.1f); if (b > a) out[n++] = ways[i]; }
    }
    if (press(padConfirm(s.kind, mode))) out[n++] = PadNav::Confirm;
    if (press(padCancel(s.kind, mode)) && n < 8) out[n++] = PadNav::Back;
    if (press(PadButton::LeftShoulder) && n < 8) out[n++] = PadNav::TabLeft;
    if (press(PadButton::RightShoulder) && n < 8) out[n++] = PadNav::TabRight;
    if (press(PadButton::North) && n < 8) out[n++] = PadNav::Reset;
    if (press(PadButton::Start) && n < 8) out[n++] = PadNav::Start;
    for (int i = 0; i < (int)PadButton::COUNT; i++) prev[i] = s.b[i];
    return n;
}

}
