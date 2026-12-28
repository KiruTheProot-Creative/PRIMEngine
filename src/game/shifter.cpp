// shifter.cpp : see shifter.h
#include "shifter.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace mc {

const char* shifterSoundName(int s) { static const char* n[] = { "He sees it", "It vanishes", "Swings", "Is hit", "Falls", "It appears" }; return s >= 0 && s < ShifterSettings::SOUNDS ? n[s] : ""; }
void shifterSettingsSave(std::ostream& f, const ShifterSettings& s) {
    f << "shifter " << s.looksFrom << " " << s.looksTo << " " << s.farOff << " " << s.wildHealth << " " << s.trueHealth << " " << s.wildDamage << " " << s.trueDamage << " " << s.wildLumen << " " << s.trueLumen << " " << (s.shape.empty() ? "-" : escText(s.shape)) << " " << s.tall << " " << s.most << " " << s.wits << " " << s.pause << " " << (s.again ? 1 : 0) << "\n";
    for (int k = 0; k < ShifterSettings::SOUNDS; k++) for (const SoundUse& u : s.sounds[k].sounds) if (!u.empty()) f << "shiftersound " << k << " " << escText(soundUseText(u)) << "\n";
}
bool shifterSettingsLine(const std::string& line, ShifterSettings& s) {
    std::istringstream l(line); std::string k, a; l >> k;
    if (k == "shifter") {
        ShifterSettings t; if (l >> t.looksFrom >> t.looksTo >> t.farOff >> t.wildHealth >> t.trueHealth >> t.wildDamage >> t.trueDamage >> t.wildLumen >> t.trueLumen) {
            if (l >> a && a != "-") t.shape = unescText(a); if (float h = 0; l >> h) t.tall = std::clamp(h, 1.f, 2.5f); if (int n = 0; l >> n) { t.most = std::clamp(n, 1, kShifters); if (float w = 1; l >> w) t.wits = std::clamp(w, 0.f, 1.f); if (float p = 3; l >> p) { t.pause = std::clamp(p, 0.f, 30.f); if (int g = 1; l >> g) t.again = g != 0; } } else if (t.looksFrom == 5 && t.looksTo == 10) { t.looksFrom = 4; t.looksTo = 8; }   // (from before it changed a little faster)
            for (int i = 0; i < ShifterSettings::SOUNDS; i++) t.sounds[i] = s.sounds[i];
            t.looksFrom = std::clamp(t.looksFrom, 1, 50); t.looksTo = std::clamp(t.looksTo, t.looksFrom, 50); t.farOff = std::clamp(t.farOff, 8.f, 60.f); t.wildHealth = std::max(1.f, t.wildHealth); t.trueHealth = std::max(1.f, t.trueHealth); s = t; }
        return true;
    }
    if (k == "shiftersound") { int i = -1; if (l >> i >> a && i >= 0 && i < ShifterSettings::SOUNDS) { SoundUse u; if (soundUseFrom(unescText(a), u)) s.sounds[i].sounds.push_back(u); } return true; }
    return false;
}

double shifterForm(const ShifterMemory& m) { return m.phase >= 4 ? 3 : m.phase - 1 + (m.need > 0 ? std::min(1.0, (double)m.looks / m.need) : 0); }
ShifterBlend shifterBlend(double f) {
    static const double K[4][3] = { { 0, 0, 0 }, { 0.3, 0.12, 0 }, { 0.8, 0.97, 0.3 }, { 1, 1, 1 } };   // (still a little too tall while it stands close: only finished is it his size)
    f = std::clamp(f, 0.0, 3.0); const int i = std::min(2, (int)f); const double q = f - i;
    auto at = [&](int k) { return K[i][k] + (K[i + 1][k] - K[i][k]) * q; }; return { at(0), at(1), at(2), f >= 1.5, f >= 2 };
}
double shifterDistance(const ShifterSettings& s, double f, double deep) {
    static const double K[4] = { 1, 0.72, 0.42, 0.34 }; f = std::clamp(f, 0.0, 3.0); const int i = std::min(2, (int)f);
    return std::max(4.5, s.farOff * (1 - 0.45 * std::clamp(deep, 0.0, 1.0)) * (K[i] + (K[i + 1] - K[i]) * (f - i)));
}

// ---------------------------------------------------------------- what it does
static void away(ShifterRun& r, double wait) { r.st = ShifterRun::Away; r.t = 0; r.wait = wait; r.gaze = r.hidden = r.rush = r.since = 0; r.looked = false; }
static void fed(ShifterRun& r, ShifterMemory& m, const ShifterSettings& s) {   // one look
    if (m.phase >= 4) return; if (m.need <= 0) m.need = s.looksFrom + (int)(r.rnd() * (s.looksTo - s.looksFrom + 1)); if (++m.looks >= m.need) { m.phase++; m.looks = 0; m.need = 0; }
    if (m.need <= 0 && m.phase < 4) m.need = s.looksFrom + (int)(r.rnd() * (s.looksTo - s.looksFrom + 1));
}
ShifterDo shifterStep(ShifterRun& r, ShifterMemory& m, const ShifterSettings& s, const ShifterSenses& in, double deep, double dt) {
    r.t += dt; r.firstLook = false; if (m.beaten) return ShifterDo::None;
    if (r.st == ShifterRun::Fighting) return ShifterDo::None;
    if (r.st == ShifterRun::Away) {
        if (!in.inZone || !in.heroOk || m.rest > 0) return ShifterDo::None; r.wait -= dt; if (r.wait > 0) return ShifterDo::None;
        r.want = shifterDistance(s, shifterForm(m), deep); return ShifterDo::Appear;
    }
    // it stands there
    r.hidden = in.onScreen ? 0 : r.hidden + dt; r.gaze = in.middle ? r.gaze + dt : std::max(0.0, r.gaze - dt); if (r.looked) r.since += dt;
    if (!r.looked && r.gaze >= 0.5) { r.looked = r.firstLook = true; r.since = 0; }
    if (!in.heroOk) return ShifterDo::None;
    if (!in.inZone && r.hidden > 1) { away(r, 4 + r.rnd() * 6); return ShifterDo::Leave; }
    if (m.phase <= 2) {   // he runs at it, or is too near: gone
        r.rush = in.closing > 3 ? r.rush + dt : 0;
        if (in.dist < r.want * 0.6 || (r.rush > 0.35 && in.onScreen && in.dist < r.want * 0.95)) { if (r.looked) fed(r, m, s); away(r, 12 + r.rnd() * 10); return ShifterDo::Vanish; }
    } else if (m.phase >= 4 && ((r.looked && r.since > 0.4) || r.t > 7 || in.dist < 3)) { r.st = ShifterRun::Fighting; r.t = 0; return ShifterDo::Fight; }
    // only while nobody looks: changed a little, somewhere else
    if (r.looked && r.hidden > 1.8) { fed(r, m, s); away(r, 1.4 + r.rnd() * 3.4); return ShifterDo::Leave; }
    if (r.hidden > (in.dist > r.want * 1.8 ? 2 : 22)) { away(r, 0.5 + r.rnd() * 2); return ShifterDo::Leave; }
    return ShifterDo::None;
}
ShifterDo shifterStruck(ShifterRun& r, const ShifterMemory& m) {
    if (r.st != ShifterRun::Watch) return ShifterDo::None; if (m.phase <= 2) { away(r, 12 + r.rnd() * 10); return ShifterDo::Vanish; }
    r.st = ShifterRun::Fighting; r.t = 0; return ShifterDo::Fight;
}
void shifterPlaced(ShifterRun& r, bool ok) { if (!ok) { r.wait = 0.7; return; } const double w = r.want; away(r, 0); r.want = w; r.st = ShifterRun::Watch; }
bool shifterNext(ShifterMemory& m, const ShifterSettings& s) {
    const int most = std::clamp(s.most, 1, kShifters); if (m.wave >= most && !s.again) { m.beaten = true; return false; }
    m.wave = std::min(m.wave + 1, most); m.phase = 2; m.need = std::max(2, (s.looksFrom + s.looksTo) / 2); m.looks = m.need / 2; m.rest = s.pause * 60.0; return true;   // (the middle: his height, his hair beginning)
}
void shifterFightOver(ShifterRun& r) { away(r, 15 + r.rnd() * 10); }
void shifterHeroDied(ShifterRun& r, ShifterMemory& m) { if (m.phase >= 4) { m.phase = 3; m.looks = 0; m.need = 0; } away(r, 20 + r.rnd() * 10); }

bool shifterPlace(const World& w, const EnvZone& z, V3 hero, V3 eye, V3 look, double dist, ShifterRun& r, const std::function<bool(V3)>& seenNow, const std::function<bool(V3, V3)>& clear, V3& out, int tries, double tall) {
    const V3 up{ 0, 1, 0 }; V3 fw{ look.x, 0, look.z }; { const double l = std::hypot(fw.x, fw.z); fw = l > 1e-6 ? fw * (1 / l) : V3{ 0, 0, 1 }; } const V3 rt{ fw.z, 0, -fw.x }; double best = -1;
    auto solid = [&](V3 p) { return !w.boxFree({ p.x, p.y, p.z }, 0.2, 0.4); };
    for (int k = 0; k < tries; k++) {
        const double a = r.rnd() * 6.283185307, d = dist * (0.85 + 0.3 * r.rnd()); V3 p{ hero.x + std::sin(a) * d, hero.y, hero.z + std::cos(a) * d }; double y; if (!enemyFloor(w, p, 7, 9, y)) continue; p.y = y;
        if (z.depthAt(p + up * 0.9) < 0 || !w.boxFree(p + up * 0.05, 0.3, tall) || seenNow(p)) continue;
        const V3 head = p + up * 1.6; bool peek = clear(eye, head); if (!peek) for (V3 q : { eye + rt * 2.5, eye - rt * 2.5, eye + fw * 3.5 }) if (clear(eye, q) && clear(q, head)) { peek = true; break; } if (!peek) continue;   // (a few steps and he sees it)
        const V3 to = normalize(V3{ hero.x - p.x, 0, hero.z - p.z }), side{ to.z, 0, -to.x }; double score = r.rnd() * 0.6 + ((p.x - hero.x) * fw.x + (p.z - hero.z) * fw.z > 0 ? 0.5 : 0);
        if (solid(p + side * 0.9 + up * 1.2) || solid(p - side * 0.9 + up * 1.2)) score += 2; else if (solid(p - to * 1.1 + up * 1.2)) score += 0.8; if (solid(p + to * 0.9 + side * 0.6 + up * 0.7) || solid(p + to * 0.9 - side * 0.6 + up * 0.7)) score += 1;   // (beside something, in front of it, half behind it)
        if (score > best) { best = score; out = p; }
    }
    return best >= 0;
}

V3 shifterPoint(const ShifterSpot& s, double out, double high, double across) {
    const double a = s.lean * out * 3.14159265358979 / 180; return s.at + s.side * (s.shift * out + std::sin(a) * high + std::cos(a) * across) + V3{ 0, std::cos(a) * high - std::sin(a) * across, 0 };
}
bool shifterCover(const World& w, const EnvZone& z, V3 hero, V3 eye, V3 look, double angle, double dist, double tall, bool bold, float rnd, const std::function<bool(V3, V3)>& clear, ShifterSpot& out) {
    const V3 d{ std::sin(angle), 0, std::cos(angle) }; auto solid = [&](V3 p) { return !w.boxFree({ p.x, p.y - 0.1, p.z }, 0.08, 0.2); };
    double ground = hero.y, y; if (enemyFloor(w, hero + d * dist, 7, 9, y)) ground = y;   // (the ground out there may be higher or lower)
    // from him outward, at the height of its chest: the first thing it could stand behind, and the free place right after it
    double s = dist * 0.75; for (; s < dist * 1.25; s += 0.25) if (solid({ hero.x + d.x * s, ground + tall * 0.6, hero.z + d.z * s })) break; if (s >= dist * 1.25) return false;
    double b = s; for (; b < s + 3; b += 0.1) if (!solid({ hero.x + d.x * b, ground + tall * 0.6, hero.z + d.z * b })) break; if (b >= s + 3) return false;
    V3 at = hero + d * (b + kShiftWide + 0.08); at.y = ground; if (!enemyFloor(w, at, 2.2, 3, y)) return false; at.y = y;
    if (z.depthAt(at + V3{ 0, 0.9, 0 }) < 0 || !w.boxFree(at + V3{ 0, 0.05, 0 }, 0.24, tall * 0.97)) return false;
    V3 to{ at.x - eye.x, 0, at.z - eye.z }; { const double l = std::hypot(to.x, to.z); if (l < 1) return false; to = to * (1 / l); } ShifterSpot q; q.at = at; q.side = { to.z, 0, -to.x }; q.cover = true;
    for (double h : { 0.96, 0.7, 0.45, 0.12 }) for (double a : { -kShiftWide, 0.0, kShiftWide }) if (clear(eye, shifterPoint(q, 0, tall * h, a))) return false;   // (all of it has to be out of sight)
    for (int k = 0; k < 2; k++) {
        q.side = q.side * ((k == 0) == (rnd < 0.5f) ? 1 : -1);
        for (double sh = 0.05; sh < 1.15; sh += 0.1) {
            q.shift = sh; q.lean = 14; const V3 foot = q.at + q.side * sh; if (!enemyFloor(w, foot, 0.4, 0.4, y) || !w.boxFree(foot + V3{ 0, 0.45, 0 }, 0.2, tall * 0.5)) break;
            if (!clear(eye, shifterPoint(q, 1, tall * 0.92, 0))) continue; if (!w.boxFree(shifterPoint(q, 1, tall * 0.92, 0) - V3{ 0, 0.15, 0 }, 0.14, 0.3)) break;
            if (bold) { const V3 more = q.at + q.side * (sh + 0.25); if (enemyFloor(w, more, 0.4, 0.4, y) && w.boxFree(more + V3{ 0, 0.45, 0 }, 0.2, tall * 0.5)) q.shift += 0.25; }
            else if (clear(eye, shifterPoint(q, 1, tall * 0.12, 0)) && clear(eye, shifterPoint(q, 1, tall * 0.45, -kShiftWide))) break;   // (more than a peek: the other side, perhaps)
            const double ahead = (at.x - hero.x) * look.x + (at.z - hero.z) * look.z; q.score = 1 + rnd * 0.6 + (ahead > 0 ? 0.6 : 0) - std::fabs(b - dist) / std::max(1.0, dist); out = q; return true;
        }
        q.side = q.side * ((k == 0) == (rnd < 0.5f) ? 1 : -1);
    }
    return false;
}

// ---------------------------------------------------------------- its body
static const AnimClip* clipOf(const MeshModel& m, const std::string& n) { const int k = m.findClip(n); return k < 0 ? nullptr : &m.clips[k]; }
static AnimClip slower(AnimClip c, const std::string& name, float by) { c.name = name; c.length *= by; for (AnimTrack& t : c.tracks) for (float& x : t.time) x *= by; return c; }
static AnimClip heldAt(const AnimClip& c, const std::string& name, float at) {   // one moment of it, for as long as wanted
    AnimClip o; o.name = name; o.length = 1;
    for (const AnimTrack& t : c.tracks) {
        if (t.time.empty()) continue; size_t i = 0; while (i + 1 < t.time.size() && t.time[i + 1] <= at) i++; float v = t.value[i];
        if (i + 1 < t.time.size() && at > t.time[i]) v += (t.value[i + 1] - v) * (at - t.time[i]) / std::max(1e-6f, t.time[i + 1] - t.time[i]);
        AnimTrack q; q.part = t.part; q.prop = t.prop; q.axis = t.axis; q.time = { 0 }; q.value = { v }; o.tracks.push_back(q);
    }
    return o;
}
MeshModel shifterBody(const MeshModel& hero) {
    MeshModel m = hero; m.name = kShifter; m.clips.clear();
    auto add = [&](const std::string& as, std::initializer_list<const char*> from, float slow = 1) { for (const char* n : from) if (const AnimClip* c = clipOf(hero, n)) { m.clips.push_back(slower(*c, as, slow)); return; } };
    for (const std::string P : { "shw_", "sht_" }) {
        add(P + "idle", { "idle" }); add(P + "run", { "sw_run", "run" }); add(P + "walk", { "sw_walk", "walk" }); add(P + "notice", { "sw_guard", "ss_guard", "idle" }); add(P + "guard", { "sw_guard", "ss_guard", "idle" });
        add(P + "guard_walk", { "sw_walk_guard", "ss_walk_guard" }); add(P + "guard_back", { "sw_walk_back", "ss_walk_back" }); add(P + "guard_left", { "sw_strafe_left", "ss_strafe_left" }); add(P + "guard_right", { "sw_strafe_right", "ss_strafe_right" });
        for (const char* h : { "hit_front", "hit_back", "hit_left", "hit_right" }) { const std::string sw = std::string("sw_") + h; add(P + h, { sw.c_str(), h }); }
        add(P + "stagger", { "stagger" }); add(P + "stunned", { "enemy_stunned" }); add(P + "collapse", { "knockdown", "stagger" });
        const AnimClip* k = clipOf(hero, "knockdown"); if (!k) k = clipOf(hero, "stagger"); if (k) m.clips.push_back(heldAt(*k, P + "pile", k->length));
    }
    // its attacks: his own cuts. A run of them (they follow one another without a seam), wound up quicker or slower
    auto chain = [&](const std::string& as, std::vector<std::string> of, float wind) {
        for (const std::string& c : of) for (const char* p : { "_windup", "_strike", "_recover" }) if (!clipOf(hero, "ss_" + c + p)) return;
        for (size_t i = 0; i < of.size(); i++) { const std::string b = as + (of.size() > 1 ? "_" + std::to_string(i + 1) : ""), s = "ss_" + of[i]; m.clips.push_back(slower(*clipOf(hero, s + "_windup"), b + "_windup", wind)); m.clips.push_back(slower(*clipOf(hero, s + "_strike"), b + "_strike", 1)); if (i + 1 == of.size()) m.clips.push_back(slower(*clipOf(hero, s + "_recover"), b + "_recover", wind > 1.5f ? 1.25f : 0.7f)); }
    };
    chain("shw_two", { "light_1", "light_2" }, 1.15f); chain("shw_three", { "light_1", "light_2", "light_3" }, 1.1f); chain("shw_late", { "light_3", "light_4", "light_5" }, 1.1f); chain("shw_all", { "light_1", "light_2", "light_3", "light_4", "light_5" }, 1.05f); chain("shw_heavy", { "heavy" }, 0.9f);
    chain("sht_three", { "light_1", "light_2", "light_3" }, 2.0f); chain("sht_heavy", { "heavy" }, 1.7f); chain("sht_low", { "light_5" }, 2.1f);
    for (const AnimClip& c : hero.clips) if (c.name.rfind("fin_", 0) == 0 && c.name.size() > 7 && c.name.compare(c.name.size() - 7, 7, "_victim") == 0) m.clips.push_back(c);   // (the hero's finishers work on it)
    return m;
}
bool shifterFits(const MeshModel& a, const MeshModel& b) { return a.raw.size() == b.raw.size() && a.parts.size() == b.parts.size() && a.vpart == b.vpart; }
MeshModel shifterThin(const MeshModel& b, double tall) {   // narrower, taller, its arms too long
    MeshModel m = b; m.clips.clear(); const double y0 = b.lo.y, cx = (b.lo.x + b.hi.x) * 0.5, cz = b.parts.empty() ? 0 : b.parts[0].pivot[2], X = 0.6, Y = tall, Z = 0.62, ARM = 1.2;
    std::vector<double> shoulder(b.parts.size(), NAN);   // of the arm a part belongs to: how high its joint is
    for (size_t i = 0; i < b.parts.size(); i++) { const int p = b.parts[i].parentPart; if (p >= 0 && p < (int)i && !std::isnan(shoulder[p])) shoulder[i] = shoulder[p]; else if (p >= 0 && b.parts[i].name.find("arm") != std::string::npos) shoulder[i] = y0 + (b.parts[i].pivot[1] - y0) * Y; }
    auto move = [&](double& x, double& y, double& z, int part) { x = cx + (x - cx) * X; y = y0 + (y - y0) * Y; z = cz + (z - cz) * Z; if (part >= 0 && part < (int)shoulder.size() && !std::isnan(shoulder[part])) y = shoulder[part] + (y - shoulder[part]) * ARM; };
    for (size_t i = 0; i < m.raw.size(); i++) { double x = m.raw[i].p[0], y = m.raw[i].p[1], z = m.raw[i].p[2]; move(x, y, z, i < m.vpart.size() && m.vpart[i] != 0xFFFF ? m.vpart[i] : -1); m.raw[i].p[0] = (float)x; m.raw[i].p[1] = (float)y; m.raw[i].p[2] = (float)z; }
    for (size_t i = 0; i < m.parts.size(); i++) move(m.parts[i].pivot[0], m.parts[i].pivot[1], m.parts[i].pivot[2], (int)i);
    m.update(); return m;
}
void shifterMix(MeshModel& out, const MeshModel& body, const MeshModel& shape, double t) {
    if (!shifterFits(body, shape) || out.raw.size() != body.raw.size() || out.parts.size() != body.parts.size()) return; t = std::clamp(t, 0.0, 1.0);
    for (size_t i = 0; i < out.raw.size(); i++) for (int k = 0; k < 3; k++) out.raw[i].p[k] = (float)(shape.raw[i].p[k] + (body.raw[i].p[k] - shape.raw[i].p[k]) * t);
    for (size_t i = 0; i < out.parts.size(); i++) for (int k = 0; k < 3; k++) { out.parts[i].pivot[k] = shape.parts[i].pivot[k] + (body.parts[i].pivot[k] - shape.parts[i].pivot[k]) * t; out.parts[i].t[k] = shape.parts[i].t[k] + (body.parts[i].t[k] - shape.parts[i].t[k]) * t; }
    out.update();
}
std::vector<uint8_t> headTexels(const MeshModel& m) {
    std::vector<uint8_t> v((size_t)m.tw * m.th, 0); std::vector<char> on(m.parts.size(), 0); if (m.vpart.size() != m.raw.size()) return v;
    for (size_t i = 0; i < m.parts.size(); i++) { const int p = m.parts[i].parentPart; on[i] = m.parts[i].name == "head" || (p >= 0 && p < (int)i && on[p]); }
    for (size_t i = 0; i + 2 < m.idx.size(); i += 3) {
        const uint16_t p = m.vpart[m.idx[i]]; if (p == 0xFFFF || !on[p]) continue; double u0 = 1e9, u1 = -1e9, w0 = 1e9, w1 = -1e9;   // (a box's faces lie straight in the picture: the rectangle round the triangle)
        for (int k = 0; k < 3; k++) { const MeshVert& q = m.raw[m.idx[i + k]]; u0 = std::min(u0, (double)q.uv[0] * m.tw); u1 = std::max(u1, (double)q.uv[0] * m.tw); w0 = std::min(w0, (double)q.uv[1] * m.th); w1 = std::max(w1, (double)q.uv[1] * m.th); }
        for (int y = std::max(0, (int)std::floor(w0 + 0.01)); y < std::min(m.th, (int)std::ceil(w1 - 0.01)); y++) for (int x = std::max(0, (int)std::floor(u0 + 0.01)); x < std::min(m.tw, (int)std::ceil(u1 - 0.01)); x++) v[(size_t)y * m.tw + x] = 1;
    }
    return v;
}
void shifterPaint(ArmorPicture& p, const std::vector<uint8_t>& head, double body, double face) {
    if (!p.ok()) return; const bool heads = head.size() == (size_t)p.w * p.h;
    for (int y = 0; y < p.h; y++) for (int x = 0; x < p.w; x++) {
        const size_t i = (size_t)y * p.w + x; uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; const double q = (h & 0xFFFFFF) / 16777216.0;   // (each dot's own number: once his, it stays his)
        if (q < (heads && head[i] ? face : body)) continue; uint8_t* c = &p.rgba[i * 4]; const int l = (h >> 24) % 5; c[0] = (uint8_t)(9 + l); c[1] = (uint8_t)(6 + l); c[2] = (uint8_t)(13 + l);
    }
}
EnemyDef shifterDef(const ShifterSettings& s, const MeshModel& body, bool finished, const std::string& sword) {
    EnemyDef d; d.id = d.model = kShifter; d.name = finished ? "something with your face" : "something not quite you"; d.prefix = finished ? "sht_" : "shw_"; d.weapon = sword; d.eyes = false; d.blood = false;
    d.health = finished ? s.trueHealth : s.wildHealth; d.poise = finished ? 120.f : 80.f; d.lumen = finished ? s.trueLumen : s.wildLumen; d.sight = d.hearing = 60; d.lose = 90; d.speed = finished ? 1.15f : 1.5f; d.atOnce = finished ? 2 : 9; d.call = 0;
    d.pause0 = finished ? 0.9f : 0.05f; d.pause1 = finished ? 0.9f : 0.5f; d.inOrder = finished; d.kneel = 2.5f;
    auto add = [&](const char* clip, float dmg, float weight, float lunge, float farPx = 40) { EnemyAttack a; a.clip = clip; a.damage = dmg; a.weight = weight; a.lunge = lunge; a.nearPx = 10; a.farPx = farPx; a.from = a.from2 = 1; a.to = a.to2 = 4; if (!enemyPieces(body, d, a).empty()) d.attacks.push_back(a); };
    if (finished) { add("three", s.trueDamage * 0.7f, 1, 40); add("heavy", s.trueDamage * 1.3f, 1, 45, 44); add("low", s.trueDamage, 1, 40); }
    else { add("two", s.wildDamage, 2, 80); add("three", s.wildDamage, 2, 80); add("late", s.wildDamage, 1.5f, 80); add("all", s.wildDamage, 1.2f, 80); add("heavy", s.wildDamage * 1.6f, 1, 90); }
    d.sounds[EnemyDef::Swing] = s.sounds[ShifterSettings::Swing]; d.sounds[EnemyDef::Hurt] = s.sounds[ShifterSettings::Hurt]; d.sounds[EnemyDef::Fall] = s.sounds[ShifterSettings::Falls];
    return d;
}

}
