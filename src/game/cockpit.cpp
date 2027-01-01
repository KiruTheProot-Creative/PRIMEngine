// cockpit.cpp : what moves in a mech's cockpit (cockpit.h)
#include "cockpit.h"
#include "../core/json.h"
#include <algorithm>
#include <cmath>

namespace mc {

static const double PI2 = 6.28318530717959, RAD = 3.14159265358979 / 180;
void Spring::step(double to, double hz, double damp, double dt) {
    const double w = PI2 * hz; const int n = std::max(1, (int)std::ceil(dt * 480)); dt /= n;
    for (int i = 0; i < n; i++) { v += (w * w * (to - x) - 2 * damp * w * v) * dt; x += v * dt; }
}
void Cockpit::step(const CockpitNow& n, double dt) {
    move[0].step(-12 * std::clamp((double)n.go, -1.0, 1.0), 6, 0.8, dt); move[1].step(12 * std::clamp((double)n.turn, -1.0, 1.0), 6, 0.8, dt);     // (forward: -x; to the right, his -x side: +z)
    aim[0].step(10 * std::clamp((double)n.aimPitch, -1.0, 1.0), 6, 0.8, dt); aim[1].step(10 * std::clamp((double)n.aimYaw, -1.0, 1.0), 6, 0.8, dt);   // (up: pulled back)
    lever.step(-25 * std::clamp((double)n.speed, -1.0, 1.0), 4, 1, dt);
    for (int i = 0; i < 2; i++) { const bool on = n.onSpot && (i ? n.turn > 0.2f : n.turn < -0.2f); pedal[i].step(on ? -10 : n.braking ? -5 : 0, 4, 1, dt); }
    speed.step(60 - 120 * std::clamp((double)std::fabs(n.speed), 0.0, 1.0), 3, 0.45, dt); power.step(60 - 120 * std::clamp((double)n.power, 0.0, 1.0), 3, 0.45, dt);
    for (int i = 0; i < 3; i++) { off[i].step(0, 5, 0.5, dt); turn[i].step(0, 5, 0.5, dt); }
}
void Cockpit::kick(V3 a, V3 d) {
    const double k = PI2 * 5 / 0.54631;                    // (a spring of 5 a second, damping 0.5: a push of this size gets it exactly that far)
    off[0].v += a.x * k; off[1].v += a.y * k; off[2].v += a.z * k; turn[0].v += d.x * k; turn[1].v += d.y * k; turn[2].v += d.z * k;
}
void Cockpit::event(const std::string& e, bool run, bool heavy) {
    if (e == "step_l" || e == "step_r") { const double s = e == "step_l" ? -1 : 1; kick({ 0, run ? -0.6 : -0.35, 0 }, { 0, 0, s * (run ? 0.5 : 0.3) }); }   // (down on the side of the foot that lands)
    else if (e == "land") kick({ 0, -0.7, 0 }, { -0.5, 0, 0 }); else if (e == "land_hard") kick({ 0, -1.2, 0 }, { -1, 0, 0 });
    else if (e == "gun_l" || e == "gun_r") { if (heavy) kick({ 0, 0, 0.7 }, { 0.8, e == "gun_l" ? -0.3 : 0.3, 0 }); else kick({ 0, 0, 0.08 }, { 0, 0, 0 }); }
}
V3 Cockpit::shaken() const { V3 o = V3{ off[0].x, off[1].x, off[2].x } * (double)shake; const double l = length(o); return l > 1.5 ? o * (1.5 / l) : o; }
V3 Cockpit::tilted() const { auto c = [&](double a) { return std::clamp(a * shake, -3.0, 3.0); }; return { c(turn[0].x), c(turn[1].x), c(turn[2].x) }; }
V3 cockpitPoint(const Cockpit& c, V3 p) {
    const V3 t = c.tilted() * RAD; double s = std::sin(t.x), k = std::cos(t.x); p = { p.x, p.y * k - p.z * s, p.y * s + p.z * k }; s = std::sin(t.y); k = std::cos(t.y); p = { p.x * k + p.z * s, p.y, -p.x * s + p.z * k };
    s = std::sin(t.z); k = std::cos(t.z); return V3{ p.x * k - p.y * s, p.x * s + p.y * k, p.z } + c.shaken();
}
V3 cockpitWorld(const Cockpit& c, V3 eye, double way, V3 p) {   // (the cabin's space: 20 a block, his left +x, back +z)
    const V3 right{ std::cos(way), 0, -std::sin(way) }, back{ -std::sin(way), 0, -std::cos(way) }, d = (p - eye) * 20.0, q = cockpitPoint(c, V3{ -dot(d, right), d.y, dot(d, back) }); return eye + (right * -q.x + V3{ 0, q.y, 0 } + back * q.z) * (1 / 20.0);
}
static int part(const MeshModel& m, const char* n) { for (size_t i = 0; i < m.parts.size(); i++) if (m.parts[i].name == n) return (int)i; return -1; }
void Cockpit::pose(const MeshModel& m, std::vector<double>& p, bool started) const {
    auto add = [&](const char* n, double x, double y, double z) { const int i = part(m, n); if (i < 0 || (size_t)i * 9 + 5 >= p.size()) return; p[i * 9 + 3] += x; p[i * 9 + 4] += y; p[i * 9 + 5] += z; };
    add("stick_move", move[0].x, 0, move[1].x); add("stick_aim", aim[0].x, 0, aim[1].x); add("throttle", lever.x, 0, 0); add("pedal_l", pedal[0].x, 0, 0); add("pedal_r", pedal[1].x, 0, 0);
    // a needle turns about the way its dial faces (Lorey's file; mirrored: x and the angle the other way round)
    auto needle = [&](const char* n, V3 a, double deg) {
        a = normalize(a); const double c = std::cos(deg * RAD), s = std::sin(deg * RAD), t = 1 - c;
        const double r00 = c + a.x * a.x * t, r10 = a.y * a.x * t + a.z * s, r20 = a.z * a.x * t - a.y * s, r21 = a.z * a.y * t + a.x * s, r22 = c + a.z * a.z * t;
        add(n, std::atan2(r21, r22) / RAD, std::asin(std::clamp(-r20, -1.0, 1.0)) / RAD, std::atan2(r10, r00) / RAD); };   // (as turns about x, then y, then z)
    auto dial = [&](const char* n, double deg) { const int i = part(m, n); if (i >= 0) needle(n, { m.jointRest(i).x > 0 ? -0.558 : 0.558, 0.070, 0.827 }, deg); };   // (a dial faces him from the side it is on)
    dial("gauge_speed", -speed.x); dial("gauge_power", -power.x);
    if (!started && part(m, "ignition_key") >= 0) { add("ignition_key", 90, 0, 0); add("lever_main", 48, 0, 0); }   // (started with a key: while he runs it is turned, and the handle is pulled)
}
void pilotHands(const MeshModel& cabin, const std::vector<double>& cp, const MeshModel& pilot, const std::vector<double>& pp, std::vector<MeshReach>& reach, const double* weight) {
    for (int i = 0; i < 2; i++) {
        if (weight && weight[i] <= 0.001) continue;
        const int st = part(cabin, i ? "stick_aim" : "stick_move"), hand = part(pilot, i ? "r_hand" : "l_hand"); if (st < 0 || hand < 0) continue; const int mid = pilot.parts[hand].parentPart, root = mid >= 0 ? pilot.parts[mid].parentPart : -1; if (root < 0) continue;
        const V3 grip{ i ? -9.6 : 9.6, -8.8, -9.8 }, now = cabin.partCarry(cp, st, { grip })[0]; MeshReach r; r.root = root; r.mid = mid; r.end = hand; r.weight = weight ? weight[i] : 1; r.target = pilot.partCarry(pp, hand, { pilot.jointRest(hand) })[0] + (now - grip); reach.push_back(r);
    }
}
V3 CockpitClip::lookAt(float t) const {
    if (look.empty()) return V3{ 0, 0, 0 }; if (t <= look.front().x) return { 0, look.front().y, look.front().z }; for (size_t i = 1; i < look.size(); i++) if (t < look[i].x) { const V3 a = look[i - 1], b = look[i]; const double k = (t - a.x) / std::max(1e-6, b.x - a.x); return { 0, a.y + (b.y - a.y) * k, a.z + (b.z - a.z) * k }; } return { 0, look.back().y, look.back().z };
}
double CockpitClip::hold(int hand, float t) const {   // (a fifth of a second to let go and to take hold again)
    const float* f = hand ? freeR : freeL; if (f[0] < 0) return 1; const double a = f[0] <= 0 ? 0 : std::clamp((f[0] - t) / 0.2, 0.0, 1.0), b = std::clamp((t - f[1]) / 0.2, 0.0, 1.0); return std::max(a, b);
}
bool CockpitClips::parse(const std::string& text) {
    Json j; if (!parseJson(text, j) || !j["clips"].size()) return false; by.clear(); sounds.clear(); const float fps = (float)std::max(1.0, j["fps"].num(24));
    for (const auto& kv : j["clips"].o) {
        const Json& q = kv.second; CockpitClip c; c.seconds = (float)std::max(0.01, q["seconds"].num(q["frames"].num(24) / fps)); for (size_t i = 0; i < q["events"].size(); i++) c.events.push_back({ (float)q["events"][i][0].num() / fps, q["events"][i][1].str() });
        for (size_t i = 0; i < q["look"].size(); i++) c.look.push_back({ q["look"][i][0].num() / fps, q["look"][i][1].num(), q["look"][i][2].num() });
        for (int k = 0; k < 2; k++) if (q["left_free"].size() == 2) c.freeL[k] = (float)q["left_free"][k].num() / fps; for (int k = 0; k < 2; k++) if (q["right_free"].size() == 2) c.freeR[k] = (float)q["right_free"][k].num() / fps; by[kv.first] = c;
    }
    spots.clear(); for (const auto& kv : j["glow"].o) if (kv.second.size() >= 4) spots[kv.first] = { { -kv.second[0].num(), kv.second[1].num(), kv.second[2].num() }, kv.second[3].num() };   // (mirrored, like the model when it came in)
    models.clear(); for (size_t i = 0; i < j["models"].size(); i++) models.push_back(j["models"][i].str());
    for (const auto& kv : j["sounds_proposal"].o) { std::vector<std::string>& v = sounds[kv.first]; if (kv.second.size()) for (size_t i = 0; i < kv.second.size(); i++) v.push_back(kv.second[i].str()); else v.push_back(kv.second.str()); }
    return true;
}
void CockpitLights::off() { lamps = 0; lightTo = light = 0; for (int i = 0; i < 3; i++) screenTo[i] = screen[i] = 0; }
void CockpitLights::event(const std::string& e) {
    if (e == "lamps_off") lamps = 0; else if (e == "lamps_red") lamps = 1; else if (e == "lamps_amber") lamps = 2; else if (e == "lamps_green") lamps = 3; else if (e == "light_on") lightTo = 1; else if (e == "light_off") lightTo = 0;
    static const char* n[3] = { "screen_weapons", "screen_mech", "screen_heat" }; for (int i = 0; i < 3; i++) { if (e == std::string(n[i]) + "_on") screenTo[i] = 1; if (e == std::string(n[i]) + "_off") screenTo[i] = 0; }
}
void CockpitLights::step(double dt) { auto to = [&](float& v, float t, double s) { const float d = (float)(dt / s); v += std::clamp(t - v, -d, d); }; to(light, lightTo, 0.12); for (int i = 0; i < 3; i++) to(screen[i], screenTo[i], 0.35); }
CockpitWindow cockpitWindow(const MeshModel& m) {
    CockpitWindow w; const int g = part(m, "glass"), mid = part(m, "screen_mech"); if (g < 0 || m.vpart.size() != m.raw.size()) return w; double x = 0, y0 = 1e9, y1 = -1e9, z0 = 1e9, z1 = -1e9;
    for (size_t i = 0; i < m.raw.size(); i++) if (m.vpart[i] == g) { const float* p = m.raw[i].p; x = std::max(x, (double)std::fabs(p[0])); y0 = std::min(y0, (double)p[1]); y1 = std::max(y1, (double)p[1]); z0 = std::min(z0, (double)p[2]); z1 = std::max(z1, (double)p[2]); }
    if (x < 1) return w; w.half = x - 0.5; w.top = y1 - 0.7; w.bottom = y0 + 1; w.z = (z0 + z1) / 2; w.low = mid >= 0 && std::fabs(m.jointRest(mid).x) < 2 ? -9.2 * (w.z / -29.5) : w.bottom; return w;   // (a screen in the middle stands in the way)
}
std::vector<size_t> spotTriangles(const MeshModel& m, const CockpitClips::Spot& s) {
    std::vector<size_t> o; for (size_t t = 0; t + 2 < m.idx.size(); t += 3) { bool in = true; for (int k = 0; k < 3; k++) { const float* p = m.raw[m.idx[t + k]].p; in &= length(V3{ p[0], p[1], p[2] } - s.at) < s.r * 1.02 + 0.02; } if (in) o.push_back(t); } return o;
}
CockpitScreen cockpitScreen(const MeshModel& m, const std::string& name, const CockpitClips::Spot* spot) {
    CockpitScreen s; const int p = part(m, name.c_str()); if ((p < 0 && !spot) || m.vpart.size() != m.raw.size()) return s; double best = -1e9;
    if (spot) {   // the biggest face of that box, the one that looks at the pilot
        const std::vector<size_t> T = spotTriangles(m, *spot); for (size_t i = 0; i < T.size(); i++) for (size_t j = i + 1; j < T.size(); j++) {
            auto at = [&](size_t t, int k) { const float* q = m.raw[m.idx[t + k]].p; return V3{ q[0], q[1], q[2] }; }; const V3 a = cross(at(T[i], 1) - at(T[i], 0), at(T[i], 2) - at(T[i], 0)), b = cross(at(T[j], 1) - at(T[j], 0), at(T[j], 2) - at(T[j], 0)); if (length(a) < 1e-6 || length(b) < 1e-6) continue; const V3 n = normalize(a); if (dot(n, normalize(b)) < 0.999 || std::fabs(dot(at(T[j], 0) - at(T[i], 0), n)) > 1e-2) continue;
            std::vector<V3> c; for (size_t t : { T[i], T[j] }) for (int k = 0; k < 3; k++) { const V3 v = at(t, k); bool have = false; for (const V3& q : c) have |= length(q - v) < 1e-3; if (!have) c.push_back(v); } if (c.size() != 4) continue; const V3 mid = (c[0] + c[1] + c[2] + c[3]) * 0.25; const double see = dot(n, normalize(mid * -1.0)) * length(a); if (dot(n, normalize(mid * -1.0)) < 0.2 || see <= best) continue; best = see; s.on = true;
            const V3 right = normalize(cross(n, V3{ 0, 1, 0 })), up = cross(right, n); for (const V3& v : c) { const bool r = dot(v - mid, right) > 0, u = dot(v - mid, up) > 0; s.c[u ? (r ? 1 : 0) : (r ? 2 : 3)] = v; } }
        return s; }
    for (size_t t = 0; t + 5 < m.idx.size(); t += 3) {     // two triangles of one flat face, big enough, the nearest to the pilot
        const uint32_t* q = &m.idx[t]; if (m.vpart[q[0]] != p) continue; auto at = [&](uint32_t i) { return V3{ m.raw[i].p[0], m.raw[i].p[1], m.raw[i].p[2] }; };
        const V3 n0 = cross(at(q[1]) - at(q[0]), at(q[2]) - at(q[0])), n1 = cross(at(q[4]) - at(q[3]), at(q[5]) - at(q[3])); const double area = (length(n0) + length(n1)) / 2; if (area < 30 || dot(normalize(n0), normalize(n1)) < 0.999) continue;
        const V3 n = normalize(n0); if (n.z < 0.4) continue; std::vector<V3> c; for (int k = 0; k < 6; k++) { const V3 v = at(q[k]); bool have = false; for (const V3& o : c) have |= length(o - v) < 1e-3; if (!have) c.push_back(v); } if (c.size() != 4) continue;
        const V3 mid = (c[0] + c[1] + c[2] + c[3]) * 0.25; const double nearer = dot(mid, n); if (nearer <= best) continue; best = nearer; s.on = true;
        const V3 right = normalize(cross(n, V3{ 0, 1, 0 })), up = cross(right, n); for (const V3& v : c) { const bool r = dot(v - mid, right) > 0, u = dot(v - mid, up) > 0; s.c[u ? (r ? 1 : 0) : (r ? 2 : 3)] = v; }
    }
    return s;
}

} // namespace mc
