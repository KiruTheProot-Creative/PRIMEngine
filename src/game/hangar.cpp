#include "hangar.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

namespace mc {

// ---------------------------------------------------------------- what he chose
std::string HangarChoice::text() const {
    std::ostringstream f; f << "mech " << mech << "\n"; char b[64];
    for (const auto& kv : own) { f << "of " << kv.first << "\n"; if (kv.second.painted) { std::snprintf(b, sizeof b, " paint %06x %06x\n", kv.second.paint[0] & 0xffffff, kv.second.paint[1] & 0xffffff); f << b; } for (const auto& g : kv.second.guns) f << " gun " << g.first << "|" << g.second << "\n"; }
    return f.str();
}
void HangarChoice::read(const std::string& t) {
    *this = HangarChoice{}; std::istringstream f(t); std::string l; Own* o = nullptr;
    while (std::getline(f, l)) {
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back(); const size_t a = l.find_first_not_of(' '); if (a == std::string::npos) continue; l = l.substr(a); const size_t sp = l.find(' '); const std::string k = l.substr(0, sp), v = sp == std::string::npos ? "" : l.substr(sp + 1);
        if (k == "mech") mech = v; else if (k == "of") o = &own[v]; else if (o && k == "paint") { unsigned x = 0, y = 0; if (std::sscanf(v.c_str(), "%x %x", &x, &y) == 2) { o->paint[0] = x & 0xffffff; o->paint[1] = y & 0xffffff; o->painted = true; } }
        else if (o && k == "gun") { const size_t q = v.find('|'); if (q != std::string::npos) o->guns[v.substr(0, q)] = v.substr(q + 1); }
    }
}
const MechDef* HangarChoice::def(const MechBook& b) const { const MechDef* d = b.find(mech); return d ? d : b.played(); }
void HangarChoice::paintOf(const MechDef& d, uint32_t out[2]) const { auto i = own.find(d.name); const bool p = i != own.end() && i->second.painted; for (int k = 0; k < 2; k++) out[k] = p ? i->second.paint[k] : d.paint[k]; }
std::string HangarChoice::gunOf(const MechDef& d, size_t s) const {
    if (s >= d.sockets.size()) return ""; auto i = own.find(d.name); if (i != own.end()) { auto g = i->second.guns.find(d.sockets[s].name); if (g != i->second.guns.end()) return g->second == "-" ? "" : g->second; } return d.sockets[s].gun;
}
void HangarChoice::setPaint(const MechDef& d, int which, uint32_t c) { uint32_t now[2]; paintOf(d, now); now[which & 1] = c & 0xffffff; Own& o = own[d.name]; o.paint[0] = now[0]; o.paint[1] = now[1]; o.painted = true; }
void HangarChoice::setGun(const MechDef& d, size_t s, const std::string& g) { if (s < d.sockets.size()) own[d.name].guns[d.sockets[s].name] = g.empty() ? "-" : g; }
void HangarChoice::swapPaint(const MechDef& d) { uint32_t now[2]; paintOf(d, now); setPaint(d, 0, now[1]); setPaint(d, 1, now[0]); }
void HangarChoice::factory(const MechDef& d) { own[d.name].painted = false; }
MechDef HangarChoice::worn(const MechDef& d) const { MechDef o = d; paintOf(d, o.wear); if (!o.wear[0] && !o.wear[1]) o.wear[0] = o.wear[1] = d.paint[0] || d.paint[1] ? 0x010101 : 0; for (size_t s = 0; s < o.sockets.size(); s++) o.sockets[s].gun = gunOf(d, s); return o; }

bool paintPicture(const std::vector<uint8_t>& tex, const std::vector<uint8_t>& mask, const uint32_t paint[2], std::vector<uint8_t>& out) {
    if (tex.empty() || tex.size() != mask.size()) return false; out = tex;
    for (size_t i = 0; i + 3 < tex.size(); i += 4) { const int z = mask[i] > 128 ? 0 : mask[i + 1] > 128 ? 1 : -1; if (z < 0) continue; const float l = mask[i + 2] / 128.f; for (int c = 0; c < 3; c++) out[i + c] = (uint8_t)std::clamp(((paint[z] >> (16 - 8 * c)) & 255) * l + 0.5f, 0.f, 255.f); }
    return true;
}
void rgbToHsv(uint32_t q, float o[3]) {
    const float r = ((q >> 16) & 255) / 255.f, g = ((q >> 8) & 255) / 255.f, b = (q & 255) / 255.f, x = std::max({ r, g, b }), d = x - std::min({ r, g, b }); float h = 0;
    if (d > 0) h = x == r ? std::fmod((g - b) / d + 6, 6.f) : x == g ? (b - r) / d + 2 : (r - g) / d + 4; o[0] = h / 6; o[1] = x > 0 ? d / x : 0; o[2] = x;
}
uint32_t hsvToRgb(const float q[3]) { auto f = [&](float n) { const float k = std::fmod(n + q[0] * 6, 6.f); return (uint32_t)std::clamp(255 * (q[2] - q[2] * q[1] * std::max(0.f, std::min({ k, 4 - k, 1.f }))) + 0.5f, 0.f, 255.f); }; return f(5) << 16 | f(3) << 8 | f(1); }

bool PrintLine::step(float dt) { if (!moving) return false; t += dt; const float k = time > 0 ? std::min(1.f, t / time) : 1; y = from + (to - from) * k; if (k < 1) return false; moving = false; return true; }

// ---------------------------------------------------------------- the hall
const HangarLamp* hangarLamps() { static const HangarLamp l[4] = { { { 46, 84, -50 }, 26000, 0xffe9cc }, { { -46, 84, -46 }, 15000, 0xffdcae }, { { 30, 84, 46 }, 20000, 0xbcd8ff }, { { -34, 84, 52 }, 20000, 0xbcd8ff } }; return l; }
void HangarHall::make() {
    v.clear(); batches.clear();
    auto batch = [&](int pic, uint32_t c, int glow, bool table) { HangarBatch b; b.pic = pic; b.glow = glow; b.table = table; for (int k = 0; k < 3; k++) b.tint[k] = (float)std::pow(((c >> (16 - 8 * k)) & 255) / 255.0, 2.2); b.first = (int)v.size(); batches.push_back(b); };
    auto done = [&] { batches.back().count = (int)v.size() - batches.back().first; };
    auto quad = [&](const V3 (&c)[4], V3 n, const double (&uv)[4][2]) { for (int k : { 0, 1, 2, 0, 2, 3 }) v.push_back({ { (float)c[k].x, (float)c[k].y, (float)c[k].z }, { (float)n.x, (float)n.y, (float)n.z }, { (float)uv[k][0], (float)uv[k][1] } }); };
    // a box whose picture keeps one size: s units to a picture
    auto box = [&](double w, double h, double d, double x, double y, double z, double s = 10.7) {
        for (int a = 0; a < 3; a++) for (int e : { -1, 1 }) {
            const V3 n{ a == 0 ? (double)e : 0, a == 1 ? (double)e : 0, a == 2 ? (double)e : 0 }, u = a == 0 ? V3{ 0, 0, 1 } : V3{ 1, 0, 0 }, t = a == 1 ? V3{ 0, 0, 1 } : V3{ 0, 1, 0 }; const V3 half{ w / 2, h / 2, d / 2 }, m{ x, y, z };
            const double lu = a == 0 ? d : w, lt = a == 1 ? d : h; auto P = [&](int i, int j) { return m + V3{ n.x * half.x, n.y * half.y, n.z * half.z } + u * (lu / 2 * i) + t * (lt / 2 * j); };
            const V3 c[4] = { P(-1, 1), P(1, 1), P(1, -1), P(-1, -1) }; const double uv[4][2] = { { 0, 0 }, { lu / s, 0 }, { lu / s, lt / s }, { 0, lt / s } }; quad(c, n, uv); } };
    auto drum = [&](double r1, double r2, double h, double y, int n, int part, double ru, double rv) {   // part: 0 its side, 1 its top
        for (int i = 0; i < n; i++) { const double a = i * 2 * 3.14159265358979 / n, b = (i + 1) * 2 * 3.14159265358979 / n, m = (a + b) / 2; const V3 A{ std::sin(a), 0, std::cos(a) }, B{ std::sin(b), 0, std::cos(b) }; const V3 up{ 0, y + h / 2, 0 }, dn{ 0, y - h / 2, 0 };
            if (part == 0) { const V3 c[4] = { A * r1 + up, B * r1 + up, B * r2 + dn, A * r2 + dn }; const double uv[4][2] = { { ru * i / n, 0 }, { ru * (i + 1) / n, 0 }, { ru * (i + 1) / n, rv }, { ru * i / n, rv } }; quad(c, normalize(V3{ std::sin(m), (r2 - r1) / std::max(h, 1e-3), std::cos(m) }), uv); }
            else for (const V3& q : { V3{ 0, 0, 0 }, A * r1, B * r1 }) v.push_back({ { (float)q.x, (float)up.y, (float)q.z }, { 0, 1, 0 }, { (float)((q.x / r1 * 0.5 + 0.5) * ru), (float)((q.z / r1 * 0.5 + 0.5) * rv) } }); } };
    batch(HgFloor, 0xffffff, 0, false); { const V3 c[4] = { { -480, -4, 480 }, { 480, -4, 480 }, { 480, -4, -480 }, { -480, -4, -480 } }; const double uv[4][2] = { { 0, 0 }, { 30, 0 }, { 30, 30 }, { 0, 30 } }; quad(c, { 0, 1, 0 }, uv); } done();
    batch(HgPlate, 0x6d7278, 0, false); box(280, 110, 6, 0, 50, 96, 32); done();   // the big door behind him
    batch(HgRib, 0xc8ccd2, 0, false); for (int i = -4; i <= 4; i++) box(7, 100, 7, i * 26, 46, 90, 7); for (int x : { -1, 1 }) box(8, 60, 8, x * 104, 26, 64, 8); done();
    batch(HgHazard, 0xffffff, 0, false); box(244, 5, 5, 0, 8, 88, 6); for (int x : { -1, 1 }) { box(13, 6, 13, x * 50, -1, 30, 6); box(9, 4, 9, x * 33, 46, 2, 5); } done();
    batch(HgPlate, 0xffffff, 0, false); box(300, 9, 12, 0, 92, 84); for (int x : { -1, 1 }) { box(9, 92, 9, x * 50, 42, 30); box(7, 7, 30, x * 50, 62, 14); box(22, 7, 7, x * 42, 62, 2); box(18, 15, 16, x * 78, 3.5, 38); box(16, 13, 16, x * 98, 2.5, 10); } done();   // (the arms that hang the guns on)
    batch(HgDeep, 0xffffff, 0, false); for (int x : { -1, 1 }) { box(6, 16, 6, x * 33, 55, 2, 8); box(13, 11, 13, x * 74, 16.5, 40, 13); } done();
    batch(HgWhite, 0x34373c, 0, false); for (int x : { -118, -112, 112, 118 }) box(3.2, 110, 3.2, x, 46, 80); done();
    const HangarLamp* l = hangarLamps(); for (int i = 0; i < 4; i++) { batch(HgWhite, 0xffffff, 1 + i, false); box(12, 1.4, 5, l[i].at.x * 1.5, 78, std::fabs(l[i].at.z) + 26); done(); }
    // the turntable
    batch(HgHazard, 0xffffff, 0, true); drum(27, 29, 2.4, -2.9, 16, 0, 26, 1); done(); batch(HgPlate, 0xffffff, 0, true); drum(27, 29, 2.4, -2.9, 16, 1, 1, 1); drum(25, 25, 1.7, -0.95, 16, 1, 4, 4); done(); batch(HgPlate, 0x6d7278, 0, true); drum(25, 25, 1.7, -0.95, 16, 0, 16, 1); done();
    batch(HgWhite, 0xa6dcff, 5, true); for (int i = 0; i < 16; i++) { const double a = i * 2 * 3.14159265358979 / 16, b = (i + 1) * 2 * 3.14159265358979 / 16; const V3 A{ std::sin(a), 0, std::cos(a) }, B{ std::sin(b), 0, std::cos(b) }, y{ 0, 0.3, 0 }, o{ 0, -0.1, 0 }; const double uv[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
        const V3 c[4] = { A * 21.1 + y, B * 21.1 + y, B * 21.9 + y, A * 21.9 + y }, in[4] = { A * 21.1 + y, B * 21.1 + y, B * 21.1 + o, A * 21.1 + o }, ou[4] = { A * 21.9 + y, B * 21.9 + y, B * 21.9 + o, A * 21.9 + o }; quad(c, { 0, 1, 0 }, uv); quad(in, { 0, 1, 0 }, uv); quad(ou, { 0, 1, 0 }, uv); } done();
}
std::vector<uint8_t> hangarPlainPic(int pic, int& w, int& h) {
    static const int W[HgPics] = { 64, 64, 32, 24, 48, 1 }, H[HgPics] = { 64, 64, 128, 12, 48, 1 }; w = W[pic]; h = H[pic]; std::vector<uint8_t> o((size_t)w * h * 4, 255); if (pic == HgWhite) return o; uint32_t r = 77 + pic;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { r = r * 1664525u + 1013904223u; const int n = (int)((r >> 24) % 11) - 5; const bool edge = x == 0 || y == 0, low = x == w - 1 || y == h - 1; int c[3] = { 74 + n, 77 + n, 82 + n }; if (pic == HgFloor) for (int& q : c) q -= 20; if (pic == HgHazard && ((x + y) / 6) % 2) { c[0] = 176 + n; c[1] = 134 + n; c[2] = 36 + n; } else if (pic == HgHazard) for (int& q : c) q -= 52; for (int& q : c) q = std::clamp(pic == HgHazard ? q : edge ? q + 28 : low ? q - 40 : q, 0, 255); for (int k = 0; k < 3; k++) o[((size_t)y * w + x) * 4 + k] = (uint8_t)c[k]; }
    return o;
}

void HangarCamera::step(HgScreen s, bool options, double tall, double tilt, double zoom, double dt) {
    V3 p{ 0, 24, -90 }, l{ 0, 22, 0 }; double x = 0, h = 0; const bool on = lit(s, options);
    if (s == HgScreen::Title) { p = { -30, 20, -74 }; l = { 0, 24, 0 }; x = 0.2; h = 1; } else if (on) { p = { 9, 24, -118 }; l = { 0, 13.2, 0 }; h = 0.25; } else if (s == HgScreen::Main || s == HgScreen::Credits || s == HgScreen::Sandbox) { p = { -26, 15, -104 }; l = { 0, 18, 0 }; x = 0.2; h = s == HgScreen::Main && !options ? 1 : 0.5; }
    const double ht = tall / 36; if (on) { p.y += tilt; p.z *= zoom * std::clamp(0.8 + 0.2 * (ht - 0.72) / 0.28, 0.5, 2.5); } l.y *= ht;
    const double e = 1 - std::exp(-dt * 3.4); at = at + (p - at) * e; to = to + (l - to) * e; side += (x - side) * e; holo += (h - holo) * e; quake = std::max(0.f, quake - (float)dt * 3);
}
void HangarLights::step(float dt, bool flash) {   // on: one after the other, each with a short flicker; off: together
    t += dt; for (int i = 0; i < 4; i++) { const float q = t - 0.12f - i * 0.17f; if (want) on[i] = q > 0 ? (flash && q < 0.16f && ((int)(q * 30) & 1) ? 0.25f : 1.f) : 0.f; else on[i] = on[i] > 0 ? std::max(0.f, std::min(on[i], 1 - t * 4)) : 0; }
}

// ---------------------------------------------------------------- buttons, doors
int hangarMove(const std::vector<HgItem>& L, int from, int dx, int dy) {
    if (L.empty()) return -1; if (from < 0 || from >= (int)L.size()) return 0; const HgItem& a = L[from]; const float ax = a.x + a.w / 2, ay = a.y + a.h / 2; int best = from; float bd = 1e9f;
    for (int i = 0; i < (int)L.size(); i++) { if (i == from) continue; const HgItem& b = L[i]; const float x = b.x + b.w / 2 - ax, y = b.y + b.h / 2 - ay, ahead = dx ? x * dx : y * dy, side = dx ? std::max(0.f, std::fabs(y) - (a.h + b.h) / 2 + 2) : std::max(0.f, std::fabs(x) - (a.w + b.w) / 2 + 2); if (ahead <= 4) continue; const float d = ahead + side * 3; if (d < bd) { bd = d; best = i; } }
    return best;
}
int hangarAt(const std::vector<HgItem>& L, float x, float y) { for (int i = (int)L.size() - 1; i >= 0; i--) if (x >= L[i].x && y >= L[i].y && x < L[i].x + L[i].w && y < L[i].y + L[i].h) return i; return -1; }
void HangarDoors::step(float dt) {
    slam = false; if (!way) return; t += dt; if (way > 0) { const float k = std::min(1.f, t / 0.42f); shut = std::max(shut, k * k * k); if (k >= 1) { shut = 1; way = 0; slam = true; } } else { const float k = std::min(1.f, t / 1.1f), e = k * k * (3 - 2 * k); shut = 1 - e; if (k >= 1) { shut = 0; way = 0; } }
}

} // namespace mc
