#include "hud.h"
#include "../core/vfs.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace mc {

const char* hudKindName(HudKind k) { static const char* n[] = { "Panel", "Bar", "Text", "Image", "Circle", "Minimap", "Energy tanks", "Radar" }; return n[std::clamp((int)k, 0, (int)HudKind::COUNT - 1)]; }
const char* hudValueName(HudValue v) { static const char* n[] = { "Nothing", "Health", "A counter", "Has a key", "Beam charge", "Energy in this tank", "Energy tanks you have" }; return n[std::clamp((int)v, 0, (int)HudValue::COUNT - 1)]; }

static const double DEG = 3.14159265358979 / 180;

V3 rotateDeg(V3 p, float yaw, float pitch, float roll) {
    double r = roll * DEG, cr = std::cos(r), sr = std::sin(r);
    p = { p.x * cr - p.y * sr, p.x * sr + p.y * cr, p.z };
    double t = pitch * DEG, ct = std::cos(t), st = std::sin(t);
    p = { p.x, p.y * ct - p.z * st, p.y * st + p.z * ct };
    double y = yaw * DEG, cy = std::cos(y), sy = std::sin(y);
    return { p.x * cy + p.z * sy, p.y, -p.x * sy + p.z * cy };
}
V3 planePoint(const HudPlane& p, float u, float v) {
    double lx = (u - 0.5) * p.width, ly = (0.5 - v) * p.height, x = lx, y = ly, z = 0;
    double a = std::clamp(p.bendX, 0.f, 1.f) * 1.5707963;
    if (a > 1e-4) { double R = p.width / a, th = lx / R; x = R * std::sin(th); z -= R * (1 - std::cos(th)); }
    double b = std::clamp(p.bendY, 0.f, 1.f) * 1.5707963;
    if (b > 1e-4) { double R = p.height / b, ph = ly / R; y = R * std::sin(ph); z -= R * (1 - std::cos(ph)); }
    return rotateDeg({ x, y, z }, p.yaw, p.pitch, p.roll) + p.pos;
}
void planeVisibleU(const HudPlane& p, float v, float fovDeg, float aspect, float& u0, float& u1) {
    double t = std::tan(std::clamp(fovDeg, 5.f, 170.f) * DEG * 0.5) * aspect; u0 = 1; u1 = 0;
    const int N = 400;
    for (int i = 0; i <= N; i++) {
        float u = (float)i / N; V3 q = planePoint(p, u, v);
        if (q.z > 1e-4 && std::fabs(q.x / q.z) <= t) { u0 = std::min(u0, u); u1 = std::max(u1, u); }
    }
    if (u1 < u0) { u0 = 0; u1 = 1; }   // (none of it in view: leave it)
}
float refitX(float x, float w, float a0, float a1, float b0, float b1) {
    if (b1 - b0 >= a1 - a0 - 1e-5f) return x;                     // (the narrow screen shows as much: nothing to do)
    float freeA = (a1 - a0) - w, freeB = (b1 - b0) - w;
    if (freeB <= 0) return (b0 + b1 - w) * 0.5f;                  // wider than what shows: in the middle
    float t = freeA > 1e-5f ? std::clamp((x - a0) / freeA, 0.f, 1.f) : 0.5f;
    return b0 + t * freeB;
}
std::vector<ExtrudeSlice> extrudeSlices(const HudPlane& p) {
    std::vector<ExtrudeSlice> r; if (!p.extrude || std::fabs(p.extrudeDepth) < 1e-5f) return r;
    int n = std::clamp(p.extrudeLayers, 2, 48); float d = std::clamp(p.extrudeDepth, -0.3f, 0.3f), front = std::min(0.f, d), back = std::max(0.f, d);
    for (int k = n; k >= 1; k--) {   // the farthest first (drawn first, the nearer ones over it)
        float f = (float)k / n;      // 1 at the back
        ExtrudeSlice s; s.offset = front + (back - front) * f;
        s.alphaMin = p.extrudeMode == 1 ? std::max(0.08f, f * 0.98f) : 0.35f;   // by alpha: a slice this deep shows only where the picture is at least this solid
        s.shade = 1 + (std::clamp(p.extrudeShade, 0.f, 1.f) - 1) * (0.35f + 0.65f * f);   // darker toward the back (the side's edge just behind the front a little darker already)
        r.push_back(s);
    }
    return r;
}
float extrudeFront(const HudPlane& p) { return p.extrude ? std::min(0.f, std::clamp(p.extrudeDepth, -0.3f, 0.3f)) : 0.f; }
HudPlane extrusionLayerPreset() {
    HudPlane p; p.name = "Extrusion layer"; p.pos = { 0, 0, 0.98 }; p.extrude = true; p.extrudeDepth = 0.03f; p.extrudeShade = 0.4f; p.extrudeLayers = 20; p.glow = false; p.bloom = 0.2f; p.elements.clear();
    return p;
}
void partAxes(const HudPart& p, V3& ax, V3& ay, V3& az) {
    ax = rotateDeg({ 1, 0, 0 }, p.yaw, p.pitch, p.roll) * (p.scale * (p.mirror ? -1 : 1));
    ay = rotateDeg({ 0, 1, 0 }, p.yaw, p.pitch, p.roll) * p.scale;
    az = rotateDeg({ 0, 0, 1 }, p.yaw, p.pitch, p.roll) * p.scale;
}
void mirrorPlane(HudPlane& p) { p.pos.x = -p.pos.x; p.yaw = -p.yaw; p.roll = -p.roll; }
void mirrorPart(HudPart& p) { p.pos.x = -p.pos.x; p.yaw = -p.yaw; p.roll = -p.roll; p.mirror = !p.mirror; }
void mirrorElement(HudElement& e) { e.x = 1 - e.x - e.w; if (e.align != 1) e.align = 2 - e.align; }

int fullTanks(const HudValues& v) {
    if (v.tanks <= 0 || v.tankSize <= 0) return 0;
    return std::clamp((int)std::floor(v.health / v.tankSize + 1e-4), 0, v.tanks);
}
float hudValue(const HudElement& e, const HudValues& v) {
    switch (e.value) {
    case HudValue::TankEnergy: return std::max(0.f, v.health - fullTanks(v) * v.tankSize);
    case HudValue::Tanks: return (float)v.tanks;
    case HudValue::Health: return v.health;
    case HudValue::Counter: { auto it = v.counts.find(e.valueName); return it == v.counts.end() ? 0.f : (float)it->second; }
    case HudValue::Key: return v.keys.count(e.valueName) ? 1.f : 0.f;
    case HudValue::Charge: return v.charge * 100;
    default: return hudMax(e, v);
    }
}
float hudMax(const HudElement& e, const HudValues& v) {
    switch (e.value) {
    case HudValue::Health: return v.maxHealth;
    case HudValue::Key: return 1.f;
    case HudValue::Charge: return 100.f;
    case HudValue::TankEnergy: return std::max({ 1.f, v.tankSize, v.maxHealth - v.tanks * v.tankSize });
    case HudValue::Tanks: return std::max(1.f, (float)v.tanks);
    case HudValue::Counter: if (e.fullAtMost) { auto it = v.most.find(e.valueName); if (it != v.most.end()) return std::max(1.f, (float)it->second); } return std::max(1e-3f, e.max);
    default: return std::max(1e-3f, e.max);
    }
}
std::string hudText(const HudElement& e, const HudValues& v) {
    std::string s = e.text;
    auto put = [&](const std::string& key, float x) { char b[32]; snprintf(b, sizeof b, "%d", (int)std::lround(x)); for (size_t at; (at = s.find(key)) != std::string::npos;) s.replace(at, key.size(), b); };
    put("{value}", hudValue(e, v)); put("{max}", hudMax(e, v));
    return s;
}

// ------------------------------------------------------------------ sway
void HudSway::update(const HudSwaySettings& s, double dt, float turnYaw, float turnPitch, float speed, bool landed, float fallSpeed) {
    if (!s.enabled) { reset(); return; }
    dt = std::clamp(dt, 0.0, 0.1);
    float st = std::max(0.f, s.strength), lim = 8 * st;
    yaw = std::clamp(yaw - turnYaw * 0.6f * st, -lim, lim);           // the camera turned right: the HUD is left behind
    pitch = std::clamp(pitch + turnPitch * 0.6f * st, -lim, lim);
    float rollTarget = dt > 0 ? std::clamp(-turnYaw / (float)dt * 0.02f * s.tilt * st, -4.f, 4.f) : 0.f;
    float sm = std::clamp(s.smoothness, 0.f, 1.f), k = 220 + (18 - 220) * sm, c = 2 * std::sqrt(k) * 0.85f;
    if (landed) {   // a dip, and a shake that grows with how fast you came down
        float v = std::max(0.f, fallSpeed), impact = std::clamp((v - 4) / 22, 0.f, 1.f);
        dropVel -= std::min(v, 40.f) * 0.007f * s.land;
        shake = std::max(shake, impact * 2.5f * s.land); shakeT = 0;
    }
    shake *= (float)std::exp(-dt * 7); shakeT += (float)dt; if (shake < 1e-3f) shake = 0;
    for (double left = dt; left > 1e-9; left -= 1.0 / 240) {   // small steps: steady for any frame rate
        float h = (float)std::min(left, 1.0 / 240);
        vy += (-k * yaw - c * vy) * h; yaw += vy * h;
        vp += (-k * pitch - c * vp) * h; pitch += vp * h;
        vr += (-k * (roll - rollTarget) - c * vr) * h; roll += vr * h;
        dropVel += (-150 * drop - 2 * std::sqrt(150.f) * 0.7f * dropVel) * h; drop += dropVel * h;
    }
    float walking = std::min(speed / 4.3f, 1.f);
    walk += dt * speed * 1.7;
    offset = { std::sin(walk) * 0.004 * s.bob * walking, std::sin(walk * 2) * 0.006 * s.bob * walking + drop, 0 };
}
V3 HudSway::apply(V3 p, float amount) const {
    float sp = shake * std::sin(shakeT * 47.f), sr = shake * 0.6f * std::sin(shakeT * 31.f + 1.f);
    return rotateDeg(p, yaw * amount, (pitch + sp) * amount, (roll + sr) * amount) + offset * amount;
}

// ------------------------------------------------------------------ the starter visor
HudLayout defaultHud() {
    HudLayout h;
    HudPlane v; v.name = "Visor"; v.pos = { 0, 0, 1 }; v.width = 1.75f; v.height = 1.15f; v.bendX = 0.35f; v.bendY = 0.12f;
    auto el = [&](const char* name, HudKind k, float x, float y, float w, float hh) { HudElement e; e.name = name; e.kind = k; e.x = x; e.y = y; e.w = w; e.h = hh; e.color = 0x8FE6FF; return e; };
    HudElement frame = el("Frame", HudKind::Panel, 0.03f, 0.04f, 0.94f, 0.92f); frame.filled = false; frame.alpha = 0.22f; frame.thickness = 2; v.elements.push_back(frame);
    HudElement et = el("Energy", HudKind::Text, 0.07f, 0.07f, 0.3f, 0.05f); et.text = "ENERGY {value}"; et.value = HudValue::Health; et.textSize = 1; v.elements.push_back(et);
    HudElement eb = el("Energy bar", HudKind::Bar, 0.07f, 0.125f, 0.3f, 0.022f); eb.value = HudValue::Health; eb.segments = 10; v.elements.push_back(eb);
    HudElement mt = el("Missiles", HudKind::Text, 0.73f, 0.07f, 0.2f, 0.06f); mt.text = "{value}"; mt.value = HudValue::Counter; mt.valueName = "Missile"; mt.align = 2; mt.textSize = 1; v.elements.push_back(mt);
    HudElement ml = el("Missile label", HudKind::Text, 0.73f, 0.13f, 0.2f, 0.03f); ml.text = "MISSILES"; ml.align = 2; ml.textSize = 1; ml.alpha = 0.6f; v.elements.push_back(ml);
    HudElement radar = el("Radar", HudKind::Circle, 0.06f, 0.7f, 0.09f, 0.16f); radar.filled = false; radar.thickness = 3; radar.alpha = 0.6f; radar.onMap = false; v.elements.push_back(radar);
    HudElement mm = el("Minimap", HudKind::Minimap, 0.77f, 0.64f, 0.18f, 0.3f); mm.alpha = 0.9f; mm.onMap = false; v.elements.push_back(mm);
    HudElement aim = el("Aim", HudKind::Circle, 0.49f, 0.482f, 0.02f, 0.036f); aim.filled = false; aim.alpha = 0.5f; aim.onMap = false; v.elements.push_back(aim);
    h.planes.push_back(v);
    HudPart s; s.name = "Left strut"; s.model = "@visor-strut"; s.pos = { -0.62, -0.42, 0.55 }; s.roll = 18; s.yaw = -20; s.scale = 0.8;
    h.parts.push_back(s); mirrorPart(s); s.name = "Right strut"; h.parts.push_back(s);
    return h;
}

// ------------------------------------------------------------------ saving (one line each, texts escaped)
static std::string esc(const std::string& s) { std::string o; for (char c : s) { if (c == '%') o += "%25"; else if (c == ' ') o += "%20"; else if (c == '\n') o += "%0A"; else o += c; } return o.empty() ? "-" : o; }
static std::string unesc(const std::string& s) {
    if (s == "-") return ""; std::string o;
    for (size_t i = 0; i < s.size(); i++) { if (s[i] == '%' && i + 2 < s.size()) { o += (char)std::stoi(s.substr(i + 1, 2), nullptr, 16); i += 2; } else o += s[i]; }
    return o;
}
V3 planeLight(const HudPlane& p) {
    V3 sum{ 0, 0, 0 }; if (!p.visible) return sum;
    for (const HudElement& e : p.elements) {
        if (!e.visible) continue;
        double cover = e.kind == HudKind::Text ? 0.3 : (e.kind == HudKind::Panel || e.kind == HudKind::Circle) && !e.filled ? 0.15 : e.kind == HudKind::Circle ? 0.785 : e.kind == HudKind::Minimap ? 0.2 : 1.0;   // how much of its box is lit
        double k = std::clamp((double)e.w, 0.0, 1.0) * std::clamp((double)e.h, 0.0, 1.0) * cover * std::clamp((double)e.alpha, 0.0, 1.0);
        auto lin = [](uint32_t c, int sh) { return std::pow(((c >> sh) & 255) / 255.0, 2.2); };
        sum = sum + V3{ lin(e.color, 16), lin(e.color, 8), lin(e.color, 0) } * k;
    }
    return sum * (double)std::clamp(p.opacity, 0.f, 1.f);
}

bool saveHud(const std::string& path, const HudLayout& h) {
    std::ofstream f(path); if (!f) return false;
    f << "hud 1\n";
    f << "sway " << h.sway.enabled << " " << h.sway.strength << " " << h.sway.smoothness << " " << h.sway.bob << " " << h.sway.tilt << " " << h.sway.land << "\n";
    f << "view " << h.fov << "\n";
    for (const HudPlane& p : h.planes) {
        f << "plane " << esc(p.name) << " " << p.pos.x << " " << p.pos.y << " " << p.pos.z << " " << p.yaw << " " << p.pitch << " " << p.roll << " " << p.width << " " << p.height
          << " " << p.bendX << " " << p.bendY << " " << p.sway << " " << p.opacity << " " << p.glow << " " << p.visible << " " << p.bloom << " " << p.lightUp << "\n";
        if (p.extrude || p.extrudeDepth != 0.025f || p.extrudeMode || p.extrudeShade != 0.45f || p.extrudeLayers != 16)
            f << "pext " << (p.extrude ? 1 : 0) << " " << p.extrudeDepth << " " << p.extrudeMode << " " << p.extrudeShade << " " << p.extrudeLayers << "\n";
        for (const HudElement& e : p.elements)
            f << "el " << esc(e.name) << " " << (int)e.kind << " " << e.x << " " << e.y << " " << e.w << " " << e.h << " " << e.color << " " << e.alpha << " " << esc(e.text) << " " << esc(e.image)
              << " " << (int)e.value << " " << esc(e.valueName) << " " << e.max << " " << e.segments << " " << e.textSize << " " << e.align << " " << e.filled << " " << e.thickness << " " << e.visible << " " << e.mapRange << " " << e.mapTilt << " " << e.mapTurns << " " << e.onPause << " " << e.onMap << " " << (int)e.visors << " " << e.fullAtMost << " " << e.tankRows << " " << e.tankShape << " " << e.radarShape << " " << e.radarSweep << " " << esc(soundUseText(e.radarSound)) << " " << esc(e.needs) << "\n";
    }
    for (const HudPart& p : h.parts) {
        f << "part " << esc(p.name) << " " << esc(p.model) << " " << p.pos.x << " " << p.pos.y << " " << p.pos.z << " " << p.yaw << " " << p.pitch << " " << p.roll << " " << p.scale
          << " " << p.mirror << " " << p.sway << " " << p.visible << " " << p.onPause << " " << p.onMap << " " << (int)p.visors << "\n";
        if (p.glow > 0) f << "partglow " << p.glow << " " << p.glowColor << " " << p.glowSize << "\n";   // (right after its part)
    }
    return (bool)f;
}
bool loadHud(const std::string& path, HudLayout& h) {
    VIn f(path); if (!f) return false;
    h = HudLayout{}; std::string line;
    while (std::getline(f, line)) {
        std::istringstream l(line); std::string k; l >> k;
        if (k == "sway") { l >> h.sway.enabled >> h.sway.strength >> h.sway.smoothness >> h.sway.bob >> h.sway.tilt; float v; if (l >> v) h.sway.land = v; }
        else if (k == "view") { float v; if (l >> v) h.fov = std::clamp(v, 20.f, 150.f); }
        else if (k == "pext" && !h.planes.empty()) { HudPlane& p = h.planes.back(); int on = 0; if (l >> on >> p.extrudeDepth >> p.extrudeMode >> p.extrudeShade >> p.extrudeLayers) { p.extrude = on != 0;
            p.extrudeDepth = std::clamp(p.extrudeDepth, -0.3f, 0.3f); p.extrudeMode = std::clamp(p.extrudeMode, 0, 1); p.extrudeShade = std::clamp(p.extrudeShade, 0.f, 1.f); p.extrudeLayers = std::clamp(p.extrudeLayers, 2, 48); } }
        else if (k == "plane") { HudPlane p; std::string n; l >> n >> p.pos.x >> p.pos.y >> p.pos.z >> p.yaw >> p.pitch >> p.roll >> p.width >> p.height >> p.bendX >> p.bendY >> p.sway >> p.opacity >> p.glow >> p.visible; { float b, lu; if (l >> b >> lu) { p.bloom = b; p.lightUp = lu; } } p.name = unesc(n); h.planes.push_back(p); }
        else if (k == "el" && !h.planes.empty()) {
            HudElement e; std::string n, t, im, vn; int kind = 0, val = 0;
            l >> n >> kind >> e.x >> e.y >> e.w >> e.h >> e.color >> e.alpha >> t >> im >> val >> vn >> e.max >> e.segments >> e.textSize >> e.align >> e.filled >> e.thickness >> e.visible;
            if (kind == (int)HudKind::Minimap) e.onMap = false;   // (older files: the minimap hides on the map screen)
            { float mr, mt; int tu; if (l >> mr >> mt >> tu) { e.mapRange = std::clamp(mr, 4.f, 200.f); e.mapTilt = std::clamp(mt, 10.f, 90.f); e.mapTurns = tu != 0; int op, om; if (l >> op >> om) { e.onPause = op != 0; e.onMap = om != 0; int vm; if (l >> vm) { e.visors = (uint8_t)(vm & 15); int fm, tr, ts; if (l >> fm >> tr >> ts) { e.fullAtMost = fm != 0; e.tankRows = std::clamp(tr, 1, 8); e.tankShape = std::clamp(ts, 0, 2); int rs, rw; std::string rsnd; if (l >> rs >> rw >> rsnd) { e.radarShape = std::clamp(rs, 0, 2); e.radarSweep = rw != 0; soundUseFrom(unesc(rsnd), e.radarSound); std::string nd; if (l >> nd) e.needs = unesc(nd); } } } } } }
            e.name = unesc(n); e.text = unesc(t); e.image = unesc(im); e.valueName = unesc(vn);
            e.kind = (HudKind)std::clamp(kind, 0, (int)HudKind::COUNT - 1); e.value = (HudValue)std::clamp(val, 0, (int)HudValue::COUNT - 1);
            h.planes.back().elements.push_back(e);
        } else if (k == "partglow" && !h.parts.empty()) { HudPart& p = h.parts.back(); l >> p.glow >> p.glowColor >> p.glowSize;
        } else if (k == "part") { HudPart p; std::string n, m; l >> n >> m >> p.pos.x >> p.pos.y >> p.pos.z >> p.yaw >> p.pitch >> p.roll >> p.scale >> p.mirror >> p.sway >> p.visible; { int op, om; if (l >> op >> om) { p.onPause = op != 0; p.onMap = om != 0; int vm; if (l >> vm) p.visors = (uint8_t)(vm & 15); } } p.name = unesc(n); p.model = unesc(m); h.parts.push_back(p); }
    }
    return true;
}

} // namespace mc
