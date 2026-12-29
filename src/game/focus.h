#pragma once
// Depth of field: which distances are sharp. The eye pulls its focus by itself - on who you talk to, on the enemy you are locked on, else on what
// the middle of the picture shows - and the hero always stays sharp. PS_FocusDown/Blur/Mix in block.hlsl draw it with farFrom and nearTo.
#include <algorithm>
#include <cmath>

struct FocusAim { enum Kind { Free, Fight, Talk } kind = Free; double hero = 4, subject = 0, middle = 400; };   // distances from the camera (subject: the enemy or who talks)

struct FocusPull {
    double farFrom = 40, nearTo = 1; double farV = 0, nearV = 0; bool fresh = true;   // sharp from nearTo to farFrom; fresh: the next step jumps there
    static void wanted(const FocusAim& a, double& farTo, double& nearAt) {
        const double hero = std::clamp(a.hero, 0.3, 60.0), s = a.subject > 0 ? a.subject : hero;
        if (a.kind == FocusAim::Talk) { farTo = std::max(hero, s) * 1.15 + 1.5; nearAt = std::min(hero, s) * 0.6; }
        else if (a.kind == FocusAim::Fight) { farTo = std::max(hero, s) * 1.3 + 9; nearAt = std::min(hero, s) * 0.4; }   // (the others who come at you stay sharp too)
        else { farTo = std::max(hero, std::clamp(a.middle, 0.0, 400.0)) * 1.5 + 14; nearAt = hero * 0.4; }
    }
    void step(const FocusAim& a, double dt) {   // (starts softly and ends softly, in about a second, however far it has to go)
        double f, n; wanted(a, f, n); if (fresh) { farFrom = f; nearTo = n; farV = nearV = 0; fresh = false; return; }
        const double w = 4.5, t = std::clamp(dt, 0.0, 0.1), e = std::exp(-w * t);
        auto glide = [&](double x, double to, double& v) { const double d = x - to, q = (v + w * d) * t; v = (v - w * q) * e; return to + (d + q) * e; };
        farFrom = std::exp(glide(std::log(farFrom), std::log(f), farV)); nearTo = std::max(0.01, glide(nearTo, n, nearV));
    }
    // how blurred something this far away is: -0.8..0 in front of the sharp part, 0 sharp, 0..1 behind it (as focusBlur in the shader)
    double blur(double z) const { return z > farFrom ? 1 - farFrom / z : -0.8 * std::clamp((nearTo - z) / std::max(nearTo, 1e-3), 0.0, 1.0); }
};
