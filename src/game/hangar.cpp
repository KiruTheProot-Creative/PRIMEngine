#include "hangar.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

namespace mc {

// ---------------------------------------------------------------- what he chose
static HangarFit sized(const MechDef& d, HangarFit f) { f.guns.resize(d.sockets.size()); f.full.resize(d.sockets.size()); f.items.resize(d.slots.size()); return f; }
std::string HangarChoice::text() const {
    std::ostringstream f; f << "mech " << mech << "\n"; char b[64];
    for (const auto& kv : own) { const Own& o = kv.second; f << "of " << kv.first << "\n"; if (o.painted) { std::snprintf(b, sizeof b, " paint %06x %06x\n", o.paint[0] & 0xffffff, o.paint[1] & 0xffffff); f << b; } f << " load " << o.load << "\n";
        for (int k = 0; k < 3; k++) if (o.made[k]) { f << " fit " << k << "\n"; const HangarFit& q = o.fits[k]; for (size_t i = 0; i < q.guns.size(); i++) f << "  arm " << (i < q.full.size() && q.full[i] ? 1 : 0) << " " << q.guns[i] << "\n"; for (const std::string& i : q.items) f << "  in " << i << "\n"; } }
    return f.str();
}
void HangarChoice::read(const std::string& t) {
    *this = HangarChoice{}; std::istringstream f(t); std::string l; Own* o = nullptr; HangarFit* q = nullptr;
    while (std::getline(f, l)) {
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back(); const size_t a = l.find_first_not_of(' '); if (a == std::string::npos) continue; l = l.substr(a); const size_t sp = l.find(' '); const std::string k = l.substr(0, sp), v = sp == std::string::npos ? "" : l.substr(sp + 1);
        if (k == "mech") mech = v; else if (k == "of") { o = &own[v]; q = nullptr; } else if (o && k == "paint") { unsigned x = 0, y = 0; if (std::sscanf(v.c_str(), "%x %x", &x, &y) == 2) { o->paint[0] = x & 0xffffff; o->paint[1] = y & 0xffffff; o->painted = true; } }
        else if (o && k == "load") o->load = std::clamp(std::atoi(v.c_str()), 0, 2); else if (o && k == "fit") { const int i = std::clamp(std::atoi(v.c_str()), 0, 2); o->made[i] = true; q = &o->fits[i]; *q = HangarFit{}; }
        else if (q && k == "arm") { q->full.push_back(!v.empty() && v[0] == '1'); q->guns.push_back(v.size() > 2 ? v.substr(2) : ""); } else if (q && k == "in") q->items.push_back(v);
    }
}
int HangarChoice::tidy(const MechBook& b) {
    int n = 0; for (auto& kv : own) { const MechDef* d = b.find(kv.first); if (!d) continue; for (int k = 0; k < 3; k++) { if (!kv.second.made[k]) continue; HangarFit f = sized(*d, kv.second.fits[k]); for (size_t s = 0; s < f.guns.size(); s++) { if (f.guns[s].empty()) continue; const MechGun* g = b.gun(f.guns[s]); if (g && mechFits(*g, d->sockets[s])) continue; f.guns[s].clear(); f.full[s] = 0; n++; } for (std::string& i : f.items) if (!i.empty() && !b.item(i)) { i.clear(); n++; } kv.second.fits[k] = f; } } return n;
}
const MechDef* HangarChoice::def(const MechBook& b) const { const MechDef* d = b.find(mech); return d ? d : b.played(); }
void HangarChoice::paintOf(const MechDef& d, uint32_t out[2]) const { auto i = own.find(d.name); const bool p = i != own.end() && i->second.painted; for (int k = 0; k < 2; k++) out[k] = p ? i->second.paint[k] : d.paint[k]; }
int HangarChoice::loadOf(const MechDef& d) const { auto i = own.find(d.name); return i == own.end() ? 0 : i->second.load; }
void HangarChoice::setLoad(const MechDef& d, int k) { own[d.name].load = std::clamp(k, 0, 2); }
HangarFit HangarChoice::fitOf(const MechDef& d) const { auto i = own.find(d.name); return i != own.end() && i->second.made[i->second.load] ? sized(d, i->second.fits[i->second.load]) : factoryFit(d); }
void HangarChoice::setFit(const MechDef& d, const HangarFit& f) { Own& o = own[d.name]; o.made[o.load] = !(f == factoryFit(d)); o.fits[o.load] = f; }
void HangarChoice::setPaint(const MechDef& d, int which, uint32_t c) { uint32_t now[2]; paintOf(d, now); now[which & 1] = c & 0xffffff; Own& o = own[d.name]; o.paint[0] = now[0]; o.paint[1] = now[1]; o.painted = true; }
void HangarChoice::swapPaint(const MechDef& d) { uint32_t now[2]; paintOf(d, now); setPaint(d, 0, now[1]); setPaint(d, 1, now[0]); }
void HangarChoice::factory(const MechDef& d) { own[d.name].painted = false; }
MechDef HangarChoice::worn(const MechDef& d) const {
    MechDef o = d; paintOf(d, o.wear); if (!o.wear[0] && !o.wear[1]) o.wear[0] = o.wear[1] = d.paint[0] || d.paint[1] ? 0x010101 : 0; const HangarFit f = fitOf(d);
    for (size_t s = 0; s < o.sockets.size(); s++) { o.sockets[s].gun = f.guns[s]; o.sockets[s].full = f.full[s] != 0; } for (size_t s = 0; s < o.slots.size(); s++) o.slots[s].item = f.items[s]; return o;
}

// ---------------------------------------------------------------- the workshop's rules
HangarFit factoryFit(const MechDef& d) { HangarFit f; for (const MechSocket& s : d.sockets) { f.guns.push_back(s.gun); f.full.push_back(s.full ? 1 : 0); } for (const MechSlot& s : d.slots) f.items.push_back(s.item); return f; }
HangarSums fitSums(const MechDef& d, const MechBook& b, const HangarFit& f) {
    HangarSums o; o.most = d.tonsMax; float cool = d.cooling, hot = 0; std::map<std::string, std::pair<float, float>> kinds;   // ammunition: shots, shots a second
    for (size_t i = 0; i < f.guns.size(); i++) { const MechGun* g = b.gun(f.guns[i]); if (!g) continue; o.guns++; o.tons += g->tons; const int n = std::max(1, g->barrels); const bool full = i < f.full.size() && f.full[i]; const float rate = g->cannon() ? n / std::max(0.05f, g->wait() + (n > 1 && !full ? g->gap : 0)) : g->rpm / 60; hot += rate * g->heat; if (g->shots > 0) { auto& k = kinds[g->ammo.empty() ? "@" + g->name : g->ammo]; k.first += g->shots; k.second += rate; o.shells |= g->cannon(); } }
    for (const std::string& n : f.items) { const MechItem* i = b.item(n); if (!i) continue; o.tons += i->tons; cool += i->cooling; if (i->shots > 0) { auto k = kinds.find(i->ammo); if (k != kinds.end()) { k->second.first += i->shots; o.inside = false; } } }
    for (const auto& k : kinds) { o.shots += (int)k.second.first; if (k.second.second > 0) { const float t = k.second.first / k.second.second; if (o.ammoFor < 0 || t < o.ammoFor) o.ammoFor = t; } } if (hot > cool + 1e-4f) o.heatFor = d.heatMax / (hot - cool); return o;
}
static std::string tonsText(float t) { char b[24]; std::snprintf(b, sizeof b, std::fabs(t - std::round(t)) < 0.05f ? "%.0f t" : "%.1f t", t); return b; }
std::string fitPut(const MechDef& d, const MechBook& b, HangarFit& f, int at, const std::string& what) {
    const int S = (int)d.sockets.size(); if (at < 0 || at >= S + (int)d.slots.size()) return "There is no such place."; f = sized(d, f); HangarFit n = f; const MechGun* g = b.gun(what); const MechItem* i = g ? nullptr : b.item(what); if (!what.empty() && !g && !i) return "That isn't there any more.";
    if (at < S) { if (i) return "That goes inside him, not onto an arm."; if (g && !mechFits(*g, d.sockets[at])) return d.sockets[at].kind != "arm" ? "Nothing fits there yet." : "This arm takes weapons up to " + mechSizeName(d.sockets[at].size) + ". That one is " + mechSizeName(g->size) + "."; n.guns[at] = what; if (!g || !g->twoShots()) n.full[at] = 0; } else { if (g) return "A weapon goes onto an arm."; n.items[at - S] = what; }
    const float over = fitSums(d, b, n).tons - d.tonsMax; if (!what.empty() && d.tonsMax > 0 && over > 0.001f) return "Too heavy by " + tonsText(over) + "."; f = n; return "";
}
std::string fitSwap(const MechDef& d, const MechBook& b, HangarFit& f, int from, int to) {
    const int S = (int)d.sockets.size(), N = S + (int)d.slots.size(); if (from < 0 || to < 0 || from >= N || to >= N || from == to) return ""; if ((from < S) != (to < S)) return from < S ? "A weapon goes onto an arm." : "That goes inside him, not onto an arm."; f = sized(d, f);
    if (from >= S) { std::swap(f.items[from - S], f.items[to - S]); return ""; } for (int k : { 0, 1 }) { const MechGun* g = b.gun(f.guns[k ? to : from]); if (g && !mechFits(*g, d.sockets[k ? from : to])) return "This arm takes weapons up to " + mechSizeName(d.sockets[k ? from : to].size) + ". That one is " + mechSizeName(g->size) + "."; } std::swap(f.guns[from], f.guns[to]); std::swap(f.full[from], f.full[to]); return "";   // (each gun keeps how it fires)
}
int fitFree(const MechDef& d, const MechBook& b, const HangarFit& f0, int from, const std::string& what) {
    const int S = (int)d.sockets.size(), N = S + (int)d.slots.size(); const MechGun* g = b.gun(what); const HangarFit f = sized(d, f0); for (int k = 0; k < N; k++) { const int at = (std::max(0, from) + k) % N; if (at < S ? g && f.guns[at].empty() && mechFits(*g, d.sockets[at]) : !g && f.items[at - S].empty()) return at; } return -1;
}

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
const HangarLamp* hangarLamps() { static const HangarLamp l[4] = { { { -34, 74, -26 }, 21000, 0xe4f0e8 }, { { 34, 74, -26 }, 16000, 0xe4f0e8 }, { { -34, 74, 34 }, 11000, 0xe4f0e8 }, { { 34, 74, 34 }, 11000, 0xe4f0e8 } }; return l; }
void HangarHall::make() {   // a dark room: floor, wall, a plain disc under him, four pairs of light tubes
    v.clear(); batches.clear();
    auto batch = [&](int pic, uint32_t c, int glow) { HangarBatch b; b.pic = pic; b.glow = glow; for (int k = 0; k < 3; k++) b.tint[k] = (float)std::pow(((c >> (16 - 8 * k)) & 255) / 255.0, 2.2); b.first = (int)v.size(); batches.push_back(b); };
    auto done = [&] { batches.back().count = (int)v.size() - batches.back().first; };
    auto quad = [&](const V3 (&c)[4], V3 n, const double (&uv)[4][2]) { for (int k : { 0, 1, 2, 0, 2, 3 }) v.push_back({ { (float)c[k].x, (float)c[k].y, (float)c[k].z }, { (float)n.x, (float)n.y, (float)n.z }, { (float)uv[k][0], (float)uv[k][1] } }); };
    auto box = [&](double w, double h, double d, double x, double y, double z) { for (int a = 0; a < 3; a++) for (int e : { -1, 1 }) { const V3 n{ a == 0 ? (double)e : 0, a == 1 ? (double)e : 0, a == 2 ? (double)e : 0 }, u = a == 0 ? V3{ 0, 0, d / 2 } : V3{ w / 2, 0, 0 }, t = a == 1 ? V3{ 0, 0, d / 2 } : V3{ 0, h / 2, 0 }, m = V3{ x, y, z } + V3{ n.x * w / 2, n.y * h / 2, n.z * d / 2 }; const V3 c[4] = { m - u + t, m + u + t, m + u - t, m - u - t }; const double uv[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } }; quad(c, n, uv); } };
    batch(HgFloor, 0xffffff, 0); { const V3 c[4] = { { -448, -1.4, 100 }, { 448, -1.4, 100 }, { 448, -1.4, -348 }, { -448, -1.4, -348 } }; const double uv[4][2] = { { 0, 0 }, { 14, 0 }, { 14, 7 }, { 0, 7 } }; quad(c, { 0, 1, 0 }, uv); } done();
    batch(HgWall, 0xffffff, 0); { const V3 c[4] = { { -448, 190.6, 100 }, { 448, 190.6, 100 }, { 448, -1.4, 100 }, { -448, -1.4, 100 } }; const double uv[4][2] = { { 0.1, 0 }, { 14.1, 0 }, { 14.1, 3 }, { 0.1, 3 } }; quad(c, { 0, 0, -1 }, uv); } done();
    for (int part = 0; part < 2; part++) { batch(HgFloor, part ? 0x565a58 : 0xffffff, 0); const int N = 64; for (int i = 0; i < N; i++) { const double a = i * 2 * 3.14159265358979 / N, b = (i + 1) * 2 * 3.14159265358979 / N; const V3 A{ std::sin(a) * 24, 0, std::cos(a) * 24 }, B{ std::sin(b) * 24, 0, std::cos(b) * 24 }, dn{ 0, -1.4, 0 };
            if (part) { const V3 c[4] = { A, B, B + dn, A + dn }; const double uv[4][2] = { { i * 0.04, 0 }, { i * 0.04 + 0.04, 0 }, { i * 0.04 + 0.04, 0.02 }, { i * 0.04, 0.02 } }; quad(c, normalize(A + B), uv); } else for (const V3& q : { V3{ 0, 0, 0 }, A, B }) v.push_back({ { (float)q.x, 0, (float)q.z }, { 0, 1, 0 }, { (float)(q.x / 64 + 0.5), (float)(q.z / 64 + 0.5) } }); } done(); }
    for (int i = 0; i < 4; i++) { batch(HgWhite, 0xdbf7e8, 1 + i); const double x = i & 1 ? 39 : -39, z = i < 2 ? 40 : 92; box(44, 0.8, 0.8, x, 57, z); box(44, 0.8, 0.8, x, 57, z + 2.2); done(); }
    batch(HgWhite, 0xffffff, 0); batches.back().cube = true; box(1, 1, 1, 0, 0, 0); done();
}
std::vector<uint8_t> hangarPlainPic(int pic, int& w, int& h) {   // dark grey with a fine noise, and a thin seam round each piece
    w = h = pic == HgWhite ? 1 : 256; std::vector<uint8_t> o((size_t)w * h * 4, 255); if (pic == HgWhite) return o; uint32_t r = 77 + pic;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { r = r * 1664525u + 1013904223u; const int n = (int)((r >> 24) % 15) - 7; const bool seam = x == 0 || (pic == HgFloor && y == 0); const int g = std::clamp((pic == HgFloor ? 96 : 74) + n - (seam ? 48 : 0), 0, 255); uint8_t* q = &o[((size_t)y * w + x) * 4]; q[0] = (uint8_t)std::max(0, g - 3); q[1] = (uint8_t)g; q[2] = (uint8_t)std::max(0, g - 2); }
    return o;
}

void HangarCamera::step(HgScreen s, bool options, double tall, double tilt, double zoom, double dt) {
    V3 p{ 14, 24, -88 }, l{ 0, 21, 0 }; double x = 0.19, k = tall / 35; const bool lit1 = s == HgScreen::Sandbox, work = s == HgScreen::Workshop;   // (one twice as tall: twice as far away)
    if (s >= HgScreen::Main) { p = { 12, 24, -66 }; l = { 0, 23.5, 0 }; } if (options || s == HgScreen::Credits) x = 0.27; if (lit1 && !options) { p = { -9, 23, -118 }; l = { 0, 14, 0 }; x = 0; } if (work && !options) { p = { -5, 19, -118 }; l = { 0, 14.2, 0 }; x = -0.1; }
    k = std::clamp(k, 0.4, 4.0); p = p * k; l = l * k; if ((lit1 || work) && !options) { if (lit1 && k < 1) { p.z /= std::sqrt(k); } p.y += tilt * k; p.z *= zoom; }   // (a small one may look small)
    const double e = 1 - std::exp(-dt * 3.4); at = at + (p - at) * e; to = to + (l - to) * e; side += (x - side) * e;
}
void HangarLights::step(float dt, bool flash) {   // on: one pair after the other, each flickers half a second; off: together
    static const float when[4] = { 0.15f, 0.7f, 0.45f, 0.95f }; t += dt; for (int i = 0; i < 4; i++) { const float q = t - when[i]; if (want) on[i] = q > 0 ? (flash && q < 0.5f ? (std::fmod(q * 9.7f + i * 0.37f, 1.f) < 0.55f ? 0.9f : 0.12f) : 1.f) : 0.f; else on[i] = on[i] > 0 ? std::max(0.f, std::min(on[i], 1 - t / 0.16f)) : 0; }
}

// ---------------------------------------------------------------- buttons, doors
int hangarMove(const std::vector<HgItem>& L, int from, int dx, int dy) {
    if (L.empty()) return -1; if (from < 0 || from >= (int)L.size()) return 0; const HgItem& a = L[from]; const float ax = a.x + a.w / 2, ay = a.y + a.h / 2; int best = from; float bd = 1e9f;
    for (int i = 0; i < (int)L.size(); i++) { if (i == from) continue; const HgItem& b = L[i]; const float x = b.x + b.w / 2 - ax, y = b.y + b.h / 2 - ay, ahead = dx ? x * dx : y * dy, side = dx ? std::max(0.f, std::fabs(y) - (a.h + b.h) / 2 + 2) : std::max(0.f, std::fabs(x) - (a.w + b.w) / 2 + 2); if (ahead <= 4) continue; const float d = ahead + side * 3; if (d < bd) { bd = d; best = i; } }
    return best;
}
int hangarAt(const std::vector<HgItem>& L, float x, float y) { for (int i = (int)L.size() - 1; i >= 0; i--) if (x >= L[i].x && y >= L[i].y && x < L[i].x + L[i].w && y < L[i].y + L[i].h) return i; return -1; }
void HangarDoors::step(float dt) {
    slam = false; if (!way) return; t += dt; if (way > 0) { const float k = std::min(1.f, t / 0.16f); shut = std::max(shut, k); if (k >= 1) { shut = 1; way = 0; slam = true; } } else { const float k = std::min(1.f, t / 1.f), e = k * k * (3 - 2 * k); shut = 1 - e; if (k >= 1) { shut = 0; way = 0; } }
}

} // namespace mc
