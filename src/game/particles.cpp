#include "particles.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace mc {

const char* shapeName(PShape s) {
    static const char* n[] = { "Soft dot", "Spark (streak)", "Smoke puff", "Pixel", "Ring", "Flare (star)", "Bubble", "Mist (rainbow in the sun)", "Wisp (flame-like)", "Mote (seen in light only)" };
    return n[std::clamp((int)s, 0, (int)PShape::COUNT - 1)];
}
const char* areaName(PArea a) { static const char* n[] = { "A point", "A ball", "A box", "A disc (flat)" }; return n[std::clamp((int)a, 0, (int)PArea::COUNT - 1)]; }
const char* flickerName(Flicker f) { static const char* n[] = { "Steady", "Candle", "Broken (flickers off)", "Pulse" }; return n[std::clamp((int)f, 0, 3)]; }

std::vector<std::string> particlePresets() { return { "Sparks", "Fire", "Smoke", "Steam", "Steam vent", "Magic", "Drips", "Embers", "Beam trail", "Impact", "Muzzle flash", "Charge",
                                                        "Waterfall spray", "Bubbles", "Phazon wisps", "Electric arc", "Dust motes" }; }
ParticleSettings particlePreset(const std::string& n) {
    ParticleSettings p;
    if (n == "Sparks") { p.rate = 0; p.burst = 25; p.burstEvery = 1.2f; p.life = 0.6f; p.lifeVar = 0.3f; p.spread = 70; p.speed = 6; p.speedVar = 2.5f; p.gravity = -14; p.drag = 0.6f;
        p.size0 = 0.07f; p.size1 = 0.03f; p.color0 = 0xFFF0B0; p.color1 = 0xFF6010; p.glow = 4; p.shape = PShape::Spark; p.collide = true; p.bounce = true; }
    else if (n == "Fire") { p.rate = 45; p.life = 0.9f; p.lifeVar = 0.3f; p.spread = 12; p.speed = 1.6f; p.speedVar = 0.5f; p.gravity = 1.5f; p.drag = 0.8f; p.size0 = 0.45f; p.size1 = 0.1f;
        p.color0 = 0xFFC040; p.color1 = 0xC02008; p.glow = 2.5f; p.area = PArea::Disc; p.areaSize = { 0.35, 0, 0.35 }; p.spin = 0.5f; p.light = true; p.lightRange = 7; p.lightIntensity = 2.2f; }
    else if (n == "Re-entry fire") {   // (cutscenes) a ship burning into the air: a glowing sheath around it, streaming back as it flies
        p.rate = 260; p.life = 0.45f; p.lifeVar = 0.15f; p.spread = 180; p.speed = 1.5f; p.speedVar = 0.8f; p.gravity = 0; p.drag = 0.5f; p.size0 = 1.6f; p.size1 = 0.3f;
        p.color0 = 0xFFF4D0; p.color1 = 0xFF3A08; p.alpha0 = 0.9f; p.glow = 3.5f; p.area = PArea::Sphere; p.areaSize = { 2.2, 1.2, 2.2 }; p.light = true; p.lightRange = 18; p.lightIntensity = 3; p.maxParticles = 3000; }
    else if (n == "Re-entry trail") {   // (cutscenes) the long burning trail a ship leaves as it plunges in: slow embers and smoke that hang back
        p.rate = 180; p.life = 1.8f; p.lifeVar = 0.5f; p.spread = 30; p.dir = { 0, 0, -1 }; p.speed = 0.6f; p.speedVar = 0.4f; p.drag = 0.8f; p.size0 = 1.4f; p.size1 = 3.2f;
        p.color0 = 0xFFC060; p.color1 = 0x401810; p.alpha0 = 0.85f; p.alpha1 = 0; p.glow = 2.6f; p.area = PArea::Sphere; p.areaSize = { 0.8, 0.8, 0.8 }; p.maxParticles = 3000; }
    else if (n == "Cloud rush") {   // (cutscenes) soft cloud puffs all round something diving through a cloud layer: they hang still and it rips past them
        p.rate = 110; p.life = 1.6f; p.lifeVar = 0.4f; p.spread = 180; p.speed = 0.3f; p.speedVar = 0.2f; p.drag = 0.4f; p.size0 = 3.5f; p.size1 = 7.0f;
        p.color0 = 0xF2F5FA; p.color1 = 0xD8E0EA; p.alpha0 = 0.55f; p.alpha1 = 0; p.glow = 0.2f; p.additive = false; p.shape = PShape::Smoke;
        p.area = PArea::Box; p.areaSize = { 18, 8, 18 }; p.maxParticles = 2000; }
    else if (n == "Landing dust") {   // (cutscenes) dust and vapour blown out flat from under something landing
        p.rate = 70; p.life = 2.6f; p.lifeVar = 0.8f; p.spread = 85; p.speed = 4.5f; p.speedVar = 1.5f; p.gravity = -0.4f; p.drag = 1.6f; p.size0 = 0.8f; p.size1 = 3.0f;
        p.color0 = 0xB8AFA0; p.color1 = 0x8A8478; p.alpha0 = 0.5f; p.alpha1 = 0; p.glow = 0.6f; p.additive = false; p.shape = PShape::Smoke; p.area = PArea::Disc; p.areaSize = { 3, 0, 3 }; p.spin = 0.3f; }
    else if (n == "Thrusters") {   // (cutscenes) hot blue jets pushing down
        p.rate = 120; p.life = 0.25f; p.lifeVar = 0.08f; p.dir = { 0, -1, 0 }; p.spread = 8; p.speed = 9; p.speedVar = 2; p.drag = 0.5f; p.size0 = 0.5f; p.size1 = 0.1f;
        p.color0 = 0xD8F0FF; p.color1 = 0x4080FF; p.glow = 4; p.light = true; p.lightRange = 10; p.lightIntensity = 2; }
    else if (n == "Thruster jet") {   // (cutscenes) a flying ship's engine: a hot jet streaming out behind (its own -z)
        p.rate = 160; p.life = 0.22f; p.lifeVar = 0.06f; p.dir = { 0, 0, -1 }; p.spread = 5; p.speed = 14; p.speedVar = 3; p.drag = 0.3f; p.size0 = 0.55f; p.size1 = 0.12f;
        p.color0 = 0xE8F6FF; p.color1 = 0x3C78FF; p.glow = 4.5f; p.light = true; p.lightRange = 9; p.lightIntensity = 2.2f; }
    else if (n == "Landing snow" || n == "Landing ash" || n == "Landing spray" || n == "Landing sand") {   // (cutscenes) Landing dust of other places
        p = particlePreset("Landing dust");
        if (n == "Landing snow") { p.color0 = 0xF4F8FF; p.color1 = 0xD8E4F0; p.alpha0 = 0.65f; p.rate = 90; }
        else if (n == "Landing ash") { p.color0 = 0x4A4038; p.color1 = 0x2A2420; p.alpha0 = 0.6f; p.gravity = 0.2f; }
        else if (n == "Landing sand") { p.color0 = 0xD8B880; p.color1 = 0xB09060; p.alpha0 = 0.6f; p.rate = 95; p.speed = 5.5f; }
        else { p.color0 = 0xF0F8FF; p.color1 = 0xC8DCEC; p.alpha0 = 0.55f; p.gravity = -3; p.speed = 6; p.life = 1.6f; }   // spray off the water
    }
    else if (n == "Smoke") { p.rate = 12; p.life = 4; p.lifeVar = 1; p.spread = 15; p.speed = 0.9f; p.speedVar = 0.3f; p.gravity = 0.3f; p.drag = 0.4f; p.size0 = 0.5f; p.size1 = 2.2f;
        p.color0 = 0x707070; p.color1 = 0x505050; p.alpha0 = 0.55f; p.alpha1 = 0; p.glow = 1; p.additive = false; p.shape = PShape::Smoke; p.area = PArea::Disc; p.areaSize = { 0.3, 0, 0.3 }; p.spin = 0.15f; }
    else if (n == "Steam") { p.rate = 30; p.life = 1.6f; p.lifeVar = 0.4f; p.spread = 8; p.speed = 3.5f; p.speedVar = 0.8f; p.gravity = 0.5f; p.drag = 1.2f; p.size0 = 0.2f; p.size1 = 1.2f;
        p.color0 = 0xF0F4F8; p.color1 = 0xE0E8F0; p.alpha0 = 0.45f; p.alpha1 = 0; p.glow = 1; p.additive = false; p.shape = PShape::Smoke; p.spin = 0.3f; p.fogsVisor = 0.8f; p.wobble = 0.15f; }
    else if (n == "Steam vent") {   // a big hot plume: billowing out, rising, slowly thinning; walk into it and the visor fogs up
        p.rate = 40; p.life = 3.2f; p.lifeVar = 0.8f; p.spread = 14; p.speed = 5; p.speedVar = 1.2f; p.gravity = 0.9f; p.drag = 1.1f; p.size0 = 0.5f; p.size1 = 3.4f;
        p.color0 = 0xF4F7FA; p.color1 = 0xD8E0E8; p.alpha0 = 0.5f; p.alpha1 = 0; p.glow = 1; p.additive = false; p.shape = PShape::Smoke; p.spin = 0.25f;
        p.area = PArea::Disc; p.areaSize = { 0.3, 0, 0.3 }; p.fogsVisor = 1; p.wobble = 0.35f; p.maxParticles = 600; }
    else if (n == "Waterfall spray") {   // mist where falling water hits: soft, drifting, with a rainbow when the sun is behind you
        p.rate = 35; p.life = 3.5f; p.lifeVar = 1; p.spread = 70; p.speed = 1.8f; p.speedVar = 0.8f; p.gravity = 0.15f; p.drag = 0.9f; p.size0 = 0.8f; p.size1 = 2.6f;
        p.color0 = 0xF2F6FA; p.color1 = 0xE6EEF4; p.alpha0 = 0.32f; p.alpha1 = 0; p.glow = 1; p.additive = false; p.shape = PShape::Mist; p.spin = 0.1f;
        p.area = PArea::Disc; p.areaSize = { 1.5, 0, 1.5 }; p.fogsVisor = 0.35f; p.wobble = 0.3f; p.maxParticles = 500; }
    else if (n == "Bubbles") {   // rising in water, wobbling, popping at the surface
        p.rate = 6; p.life = 5; p.lifeVar = 1.5f; p.spread = 10; p.speed = 1.2f; p.speedVar = 0.4f; p.gravity = 1.5f; p.drag = 1.6f; p.size0 = 0.08f; p.size1 = 0.14f;
        p.color0 = 0xD8F4FF; p.color1 = 0xC0E8FF; p.alpha0 = 0.8f; p.alpha1 = 0.6f; p.glow = 0.6f; p.additive = true; p.shape = PShape::Bubble;
        p.area = PArea::Disc; p.areaSize = { 0.4, 0, 0.4 }; p.wobble = 0.12f; p.stayIn = 1; }
    else if (n == "Phazon wisps") {   // glowing blue flames drifting up, swaying and pulsing
        p.rate = 10; p.life = 2.8f; p.lifeVar = 0.8f; p.spread = 25; p.speed = 0.7f; p.speedVar = 0.3f; p.gravity = 0.5f; p.drag = 0.6f; p.size0 = 0.35f; p.size1 = 0.05f;
        p.color0 = 0x40B8FF; p.color1 = 0x1030FF; p.alpha0 = 1; p.alpha1 = 0; p.glow = 3; p.additive = true; p.shape = PShape::Wisp;
        p.area = PArea::Disc; p.areaSize = { 0.8, 0, 0.8 }; p.wobble = 0.25f; p.light = true; p.lightRange = 6; p.lightIntensity = 1.4f; }
    else if (n == "Electric arc") {   // bolts jumping from here to a point above (Arc to), crackling, a few sparks
        p.rate = 4; p.life = 0.5f; p.lifeVar = 0.2f; p.spread = 90; p.speed = 3; p.speedVar = 1.5f; p.gravity = -10; p.drag = 0.5f; p.size0 = 0.05f; p.size1 = 0.01f;
        p.color0 = 0x9FD8FF; p.color1 = 0x4080FF; p.glow = 4; p.shape = PShape::Spark; p.collide = true;
        p.arc = true; p.arcTo = { 0, 2, 0 }; p.arcBolts = 2; p.arcJag = 0.35f; p.light = true; p.lightRange = 6; p.lightIntensity = 1.8f; }
    else if (n == "Dust motes") {   // tiny specks drifting in the air, only seen where light falls (sunbeams through a window)
        p.rate = 20; p.life = 9; p.lifeVar = 3; p.spread = 180; p.speed = 0.05f; p.speedVar = 0.04f; p.gravity = 0; p.drag = 0.2f; p.size0 = 0.035f; p.size1 = 0.035f;
        p.color0 = 0xFFF2DC; p.color1 = 0xFFF2DC; p.alpha0 = 0.8f; p.alpha1 = 0; p.glow = 1; p.additive = false; p.shape = PShape::Mote;
        p.area = PArea::Box; p.areaSize = { 6, 4, 6 }; p.wobble = 0.08f; p.maxParticles = 400; }
    else if (n == "Magic") { p.rate = 25; p.life = 2; p.lifeVar = 0.5f; p.spread = 180; p.speed = 0.6f; p.speedVar = 0.3f; p.gravity = 0.4f; p.drag = 0.3f; p.size0 = 0.12f; p.size1 = 0;
        p.color0 = 0xC0A0FF; p.color1 = 0x40E0FF; p.glow = 3; p.shape = PShape::Flare; p.area = PArea::Sphere; p.areaSize = { 0.8, 0.8, 0.8 }; p.spin = 1; }
    else if (n == "Drips") { p.rate = 3; p.life = 2; p.lifeVar = 0.2f; p.spread = 0; p.dir = { 0, -1, 0 }; p.speed = 0.2f; p.speedVar = 0; p.gravity = -12; p.drag = 0; p.size0 = 0.06f; p.size1 = 0.06f;
        p.color0 = 0x80B8FF; p.color1 = 0x80B8FF; p.alpha0 = 0.8f; p.alpha1 = 0.8f; p.glow = 1.2f; p.shape = PShape::Spark; p.area = PArea::Box; p.areaSize = { 0.6, 0, 0.6 }; p.collide = true; p.bounce = false; }
    else if (n == "Embers") { p.rate = 8; p.life = 3; p.lifeVar = 1; p.spread = 40; p.speed = 0.8f; p.speedVar = 0.4f; p.gravity = 0.6f; p.drag = 0.5f; p.size0 = 0.05f; p.size1 = 0.02f;
        p.color0 = 0xFFB040; p.color1 = 0xFF3000; p.glow = 4; p.shape = PShape::Pixel; p.area = PArea::Disc; p.areaSize = { 1, 0, 1 }; }
    else if (n == "Beam trail") { p.rate = 120; p.life = 0.25f; p.lifeVar = 0.1f; p.spread = 180; p.speed = 0.3f; p.speedVar = 0.2f; p.drag = 2; p.size0 = 0.12f; p.size1 = 0;
        p.color0 = 0xB0F0FF; p.color1 = 0x2080FF; p.glow = 3; p.shape = PShape::Dot; }
    else if (n == "Charge") { p.rate = 90; p.life = 0.5f; p.lifeVar = 0.1f; p.spread = 180; p.speed = 0.25f; p.speedVar = 0.15f; p.drag = 1.5f; p.size0 = 0.035f; p.size1 = 0.012f;   // sucked into the charge
        p.color0 = 0xFFFFFF; p.color1 = 0xFFD860; p.glow = 5; p.shape = PShape::Spark; p.area = PArea::Sphere; p.areaSize = { 0.3, 0.3, 0.3 }; p.spin = 3; p.pull = 9; }
    else if (n == "Muzzle flash") { p.rate = 0; p.burst = 10; p.burstEvery = 99; p.life = 0.07f; p.lifeVar = 0.03f; p.spread = 22; p.speed = 2.2f; p.speedVar = 0.8f; p.drag = 4;
        p.size0 = 0.035f; p.size1 = 0.01f; p.color0 = 0xFFFFF0; p.color1 = 0xFFD060; p.glow = 5; p.shape = PShape::Spark; p.light = false; }
    else if (n == "Impact") { p.rate = 0; p.burst = 30; p.burstEvery = 0; p.life = 0.45f; p.lifeVar = 0.2f; p.spread = 80; p.speed = 5; p.speedVar = 2; p.gravity = -10; p.drag = 1;
        p.size0 = 0.06f; p.size1 = 0.02f; p.color0 = 0xE0FFFF; p.color1 = 0x2090FF; p.glow = 4; p.shape = PShape::Spark; p.collide = true; }
    return p;
}

static V3 turn(V3 v, double yawDeg, double pitchDeg = 0, double rollDeg = 0) {   // as objects turn: rolled, then tilted, then turned round
    const double d = 3.14159265358979 / 180; double cy = std::cos(yawDeg * d), sy = std::sin(yawDeg * d);
    if (pitchDeg != 0 || rollDeg != 0) {
        double cp = std::cos(pitchDeg * d), sp = std::sin(pitchDeg * d), cr = std::cos(rollDeg * d), sr = std::sin(rollDeg * d);
        v = { v.x * cr + v.y * sr, -v.x * sr + v.y * cr, v.z }; v = { v.x, v.y * cp + v.z * sp, -v.y * sp + v.z * cp };
    }
    return { v.x * cy + v.z * sy, v.y, -v.x * sy + v.z * cy };
}

void ParticleEmitter::spawn(V3 o, double yaw) {
    if ((int)ps.size() >= std::max(1, s.maxParticles)) return;
    Particle p;
    V3 off{ 0, 0, 0 };
    switch (s.area) {
    case PArea::Sphere: { double u = rand01() * 6.2831853, v = rand01() * 2 - 1, r = s.pull > 0 ? 0.85 + 0.15 * rand01() : std::cbrt(rand01()); double q = std::sqrt(1 - v * v); off = { std::cos(u) * q * r * s.areaSize.x, v * r * s.areaSize.y, std::sin(u) * q * r * s.areaSize.z }; break; }
    case PArea::Box: off = { (rand01() - 0.5) * s.areaSize.x, (rand01() - 0.5) * s.areaSize.y, (rand01() - 0.5) * s.areaSize.z }; break;
    case PArea::Disc: { double u = rand01() * 6.2831853, r = std::sqrt(rand01()); off = { std::cos(u) * r * s.areaSize.x, 0, std::sin(u) * r * s.areaSize.z }; break; }
    default: break;
    }
    p.pos = o + turn(off, yaw, pitch, roll);
    // a direction inside the cone around dir
    V3 d = s.dir; double l = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z); d = l > 1e-9 ? d * (1 / l) : V3{ 0, 1, 0 };
    double cone = std::clamp((double)s.spread, 0.0, 180.0) * 3.14159265358979 / 180;
    double cz = 1 - rand01() * (1 - std::cos(cone)), sz = std::sqrt(std::max(0.0, 1 - cz * cz)), ph = rand01() * 6.2831853;
    V3 a = std::fabs(d.y) < 0.9 ? V3{ 0, 1, 0 } : V3{ 1, 0, 0 };
    V3 t{ a.y * d.z - a.z * d.y, a.z * d.x - a.x * d.z, a.x * d.y - a.y * d.x }; double tl = std::sqrt(t.x * t.x + t.y * t.y + t.z * t.z); t = t * (1 / tl);
    V3 b{ d.y * t.z - d.z * t.y, d.z * t.x - d.x * t.z, d.x * t.y - d.y * t.x };
    V3 dir = d * cz + t * (sz * std::cos(ph)) + b * (sz * std::sin(ph));
    double sp = std::max(0.0, (double)s.speed + (rand01() * 2 - 1) * s.speedVar);
    p.vel = turn(dir, yaw, pitch, roll) * sp;
    p.life = std::max(0.02f, s.life + (rand01() * 2 - 1) * s.lifeVar);
    p.rot = rand01() * 6.2831853f; p.spin = (rand01() * 2 - 1) * s.spin * 6.2831853f; p.size = 0.8f + rand01() * 0.4f; p.seed = rng;
    ps.push_back(p);
}

void ParticleEmitter::burstNow(int n, V3 origin, double yaw) { for (int i = 0; i < n; i++) spawn(origin, yaw); }

void ParticleEmitter::update(double dt, V3 origin, double yaw, const World* w, bool emitting) {
    V3 shift = origin - lastOrigin; bool follow = s.pull > 0 && started; lastOrigin = origin; lastYaw = yaw; emittingNow = emitting;
    if (follow) for (Particle& p : ps) p.pos = p.pos + shift;   // sucked-in ones move along with what they fly into
    if (emitting) {
        if (!started) { started = true; if (s.burst > 0) burstNow(s.burst, origin, yaw); }
        else if (s.burst > 0 && s.burstEvery > 0) { burstT += (float)dt; while (burstT >= s.burstEvery) { burstT -= s.burstEvery; burstNow(s.burst, origin, yaw); } }
        if (s.rate > 0) { accum += (float)(s.rate * dt); while (accum >= 1) { accum -= 1; spawn(origin, yaw); } }
    }
    double drag = std::exp(-std::max(0.f, s.drag) * dt);
    for (Particle& p : ps) {
        p.age += (float)dt;
        p.vel.y += s.gravity * dt; p.vel = p.vel * drag;
        if (s.pull > 0) {   // into the middle; gone once there
            V3 to = origin - p.pos; double d = std::sqrt(to.x * to.x + to.y * to.y + to.z * to.z);
            if (d < 0.015 || (p.vel.x * to.x + p.vel.y * to.y + p.vel.z * to.z > 0 && d < std::sqrt(p.vel.x * p.vel.x + p.vel.y * p.vel.y + p.vel.z * p.vel.z) * dt)) { p.age = p.life; continue; }
            p.vel = p.vel + to * (s.pull * dt / d);
        }
        V3 next = p.pos + p.vel * dt;
        if (s.wobble > 0) {   // swaying side to side (each its own way)
            double ph = (p.seed % 1000) * 0.0063, a = p.age * (2.1 + (p.seed % 7) * 0.25) + ph, k = s.wobble * 2.2 * dt;
            next.x += std::cos(a) * k; next.z += std::sin(a * 1.3 + ph) * k;
        }
        if (s.stayIn == 1 && w && w->liquidAt(next) != 1) { p.age = p.life; continue; }   // a bubble: pops at the surface
        if (s.collide && w && w->solidAt((int)std::floor(next.x), (int)std::floor(next.y), (int)std::floor(next.z))) {
            if (!s.bounce) { p.age = p.life; continue; }
            // bounce off the side it came through
            int cx = (int)std::floor(p.pos.x), cy = (int)std::floor(p.pos.y), cz = (int)std::floor(p.pos.z);
            if ((int)std::floor(next.y) != cy && w->solidAt(cx, (int)std::floor(next.y), cz)) p.vel.y = -p.vel.y * 0.35;
            else if ((int)std::floor(next.x) != cx) p.vel.x = -p.vel.x * 0.35;
            else p.vel.z = -p.vel.z * 0.35;
            p.vel = p.vel * 0.7; next = p.pos;
        }
        p.pos = next; p.rot += p.spin * (float)dt;
    }
    ps.erase(std::remove_if(ps.begin(), ps.end(), [](const Particle& p) { return p.age >= p.life; }), ps.end());
}

ParticleLook lookOf(const ParticleEmitter& e, const Particle& p) {
    const ParticleSettings& s = e.s; float t = e.alive01(p);
    static const std::array<float, 256> lin = [] { std::array<float, 256> a{}; for (int i = 0; i < 256; i++) a[i] = std::pow(i / 255.f, 2.2f); return a; }();   // (worked out once, not 6 times a particle a frame)
    auto ch = [](uint32_t c, int sh) { return lin[(c >> sh) & 255]; };
    ParticleLook l;
    l.pos = p.pos; l.vel = p.vel; l.size = (s.size0 + (s.size1 - s.size0) * t) * p.size; l.rot = p.rot;
    l.r = ch(s.color0, 16) + (ch(s.color1, 16) - ch(s.color0, 16)) * t; l.g = ch(s.color0, 8) + (ch(s.color1, 8) - ch(s.color0, 8)) * t; l.b = ch(s.color0, 0) + (ch(s.color1, 0) - ch(s.color0, 0)) * t;
    l.a = s.alpha0 + (s.alpha1 - s.alpha0) * t;
    if (t < 0.08f) l.a *= t / 0.08f;   // fade in a little, no popping
    return l;
}

float flickerAt(Flicker f, double time, uint32_t seed) {
    double t = time + (seed % 1000) * 0.137;
    switch (f) {
    case Flicker::Candle: return (float)std::clamp(0.82 + 0.1 * std::sin(t * 11.3) + 0.06 * std::sin(t * 23.7 + 1.3) + 0.04 * std::sin(t * 41.1), 0.0, 1.0);
    case Flicker::Broken: { double k = std::sin(t * 1.7) + std::sin(t * 4.3 + 2) + std::sin(t * 9.1); return k > 1.6 ? 0.05f : (k > 1.3 ? 0.5f : 1.f); }
    case Flicker::Pulse: return (float)(0.55 + 0.45 * std::sin(t * 2.4));
    default: return 1;
    }
}

float ImpactSphere::radiusNow() const { float x = std::clamp(t / std::max(0.01f, life), 0.f, 1.f); float g = 1 - (1 - x) * (1 - x) * (1 - x); return inward ? radius * (1 - 0.75f * g) : radius * g; }
float ImpactSphere::alphaNow() const { float x = std::clamp(t / std::max(0.01f, life), 0.f, 1.f); return (1 - x) * (1 - x); }

} // namespace mc
