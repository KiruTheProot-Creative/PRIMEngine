// mech.cpp : a mech (mech.h)
#include "mech.h"
#include "physics.h"
#include "../core/json.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <sstream>

namespace mc {

static const double DEG = 180 / 3.14159265358979;
static std::string low(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
static int partOf(const MeshModel& m, const std::string& n) { if (!n.empty()) for (size_t i = 0; i < m.parts.size(); i++) if (low(m.parts[i].name) == low(n)) return (int)i; return -1; }

// ---------------------------------------------------------------- the clips' own numbers
float MechClipInfo::way(float t, float fps) const {
    if (dist.empty()) return speed * t;
    const float f = std::clamp(t * fps, 0.f, (float)(dist.size() - 1)); const size_t i = (size_t)f; return i + 1 < dist.size() ? dist[i] + (dist[i + 1] - dist[i]) * (f - i) : dist.back();
}
bool MechClips::parse(const std::string& text) {
    Json j; if (!parseJson(text, j) || !j["clips"].size()) return false; by.clear(); fps = (float)std::max(1.0, j["fps"].num(24));
    for (const auto& kv : j["clips"].o) {
        const Json& q = kv.second; MechClipInfo c; c.seconds = (float)std::max(0.01, q["seconds"].num(q["frames"].num(24) / fps)); c.loop = q["loop"].num() != 0; c.speed = (float)q["speed_px_s"].num(); c.turn = (float)q["turn_deg_s"].num(); c.from = (float)q["from_frame"].num() / fps;
        for (size_t i = 0; i < q["distance_px"].size(); i++) c.dist.push_back((float)q["distance_px"][i].num());
        for (size_t i = 0; i < q["events"].size(); i++) c.events.push_back({ (float)q["events"][i][0].num() / fps, q["events"][i][1].str() });
        by[kv.first] = c;
    }
    return true;
}

// ---------------------------------------------------------------- the book: mechs.txt
const MechDef* MechBook::find(const std::string& n) const { for (const MechDef& d : mechs) if (d.name == n) return &d; return nullptr; }
const MechGun* MechBook::gun(const std::string& n) const { for (const MechGun& g : guns) if (g.name == n) return &g; return nullptr; }
int MechDef::zoneOf(const std::string& b) const { for (size_t i = 0; i < zones.size(); i++) for (const std::string& q : zones[i].bones) if (low(q) == low(b)) return (int)i; return -1; }
static std::string hexOf(uint32_t c) { char b[16]; std::snprintf(b, sizeof b, "%06x", c & 0xffffff); return b; }
std::string MechBook::text() const {   // a word, then its value; "mech" and "gun" begin a new one, "socket" and "zone" a new one of the mech above
    std::ostringstream f; auto v3 = [](V3 v) { std::ostringstream q; q << v.x << " " << v.y << " " << v.z; return q.str(); };
    f << "play " << use << "\n";
    for (const MechGun& g : guns) f << "gun " << g.name << "\n model_r " << g.modelR << "\n model_l " << g.modelL << "\n pivot " << v3(g.pivot) << "\n muzzle " << v3(g.muzzle) << "\n rpm " << g.rpm << "\n spin " << g.spinUp << " " << g.spinDown << " " << g.barrelTurn
        << "\n hit " << g.damage << " " << g.range << " " << g.spread << "\n kick " << g.kick << " " << (g.heavy ? 1 : 0) << " " << (g.tracer ? 1 : 0) << "\n mask " << g.mask << "\n group " << g.group << "\n brief " << g.brief << "\n size " << g.size << "\n ammo " << g.ammo << "\n load " << g.shots << " " << g.tons << " " << g.heat << "\n cooldown" << [&] { std::ostringstream q; for (float c : g.cooldown) q << " " << c; return q.str(); }() << "\n barrels " << g.barrels << " " << g.gap << "\n shell " << g.speed << " " << g.splash << " " << g.blocks << "\n loud " << g.loud << "\n beam " << g.beam << " " << hexOf(g.beamColor) << "\n snd_up " << g.sndUp << "\n snd_fire " << g.sndFire << "\n snd_down " << g.sndDown << "\n" << [&] { std::string q; for (const std::string& b : g.sndBurst) q += " snd_burst " + b + "\n"; for (const std::string& b : g.sndShot) q += " snd_shot " + b + "\n"; return q; }();
    for (const MechItem& i : items) f << "item " << i.name << "\n label " << i.label << "\n ammo " << i.ammo << "\n gives " << i.shots << " " << i.cooling << " " << i.tons << "\n";
    for (const MechDef& d : mechs) {
        f << "mech " << d.name << "\n model " << d.model << "\n clips " << d.clips << "\n scale " << d.scale << "\n torso " << d.torso << "\n hips " << d.hips << "\n cockpit " << d.cockpit << "\n cabin " << d.cockpitModel << "\n pilot " << d.pilotModel << "\n cabin_clips " << d.cabinClips << "\n cabin_mask " << d.cabinMask << "\n kind " << d.kind << "\n mask " << d.mask << "\n paint " << hexOf(d.paint[0]) << " " << hexOf(d.paint[1])
          << "\n leg_l " << d.leg[0].thigh << "|" << d.leg[0].shin << "|" << d.leg[0].foot << "\n leg_r " << d.leg[1].thigh << "|" << d.leg[1].shin << "|" << d.leg[1].foot
          << "\n turns " << d.torsoMax << " " << d.torsoSpeed << " " << d.gunSpeed << " " << d.walkTurn << " " << d.starts << " " << (d.feetIK ? 1 : 0) << "\n feel " << d.runBlend << " " << d.shake << "\n carries " << d.tonsMax << " " << d.heatMax << " " << d.cooling << "\n";
        for (const auto& q : d.gunSize) if (std::fabs(q.second - 1) > 1e-4f) f << " gun_size " << q.second << " " << q.first << "\n";
        for (const std::string& s : d.steps) f << " step " << s << "\n";
        for (const MechSocket& s : d.sockets) f << " socket " << s.name << "\n  bone " << s.bone << "\n  aim " << s.aim << "\n  mount " << s.gun << "\n  at " << v3(s.off) << "\n  turn " << s.up << " " << s.down << " " << s.side << " " << (s.left ? 1 : 0) << "\n  fits " << s.kind << " " << s.size << " " << (s.full ? 1 : 0) << "\n";
        for (const MechSlot& s : d.slots) f << " slot " << s.zone << "\n  on " << s.bone << "\n  where " << v3(s.at) << "\n  holds " << s.item << "\n";
        for (const MechZone& z : d.zones) { f << " zone " << z.name << "\n  hp " << z.hp << "\n"; for (const std::string& b : z.bones) f << "  has " << b << "\n"; }
    }
    return f.str();
}
void MechBook::read(const std::string& t) {
    *this = MechBook{}; std::istringstream f(t); std::string line; MechGun* g = nullptr; MechDef* d = nullptr; MechItem* it = nullptr;
    while (std::getline(f, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back(); const size_t a = line.find_first_not_of(' '); if (a == std::string::npos) continue; line = line.substr(a);
        const size_t sp = line.find(' '); const std::string k = line.substr(0, sp), v = sp == std::string::npos ? "" : line.substr(sp + 1); std::istringstream q(v);
        auto v3 = [&](V3& o) { q >> o.x >> o.y >> o.z; }; auto leg = [&](MechLeg& l) { std::istringstream z(v); std::getline(z, l.thigh, '|'); std::getline(z, l.shin, '|'); std::getline(z, l.foot, '|'); };
        if (k == "play") use = v; else if (k == "gun") { guns.push_back({}); g = &guns.back(); d = nullptr; it = nullptr; g->name = v; } else if (k == "item") { items.push_back({}); it = &items.back(); g = nullptr; d = nullptr; it->name = it->label = v; } else if (k == "mech") { mechs.push_back({}); d = &mechs.back(); g = nullptr; it = nullptr; d->name = v; }
        else if (it) { if (k == "label") it->label = v; else if (k == "ammo") it->ammo = v; else if (k == "gives") q >> it->shots >> it->cooling >> it->tons; }
        else if (g) {
            int h = 0, tr = 1;
            if (k == "model_r") g->modelR = v; else if (k == "model_l") g->modelL = v; else if (k == "pivot") v3(g->pivot); else if (k == "muzzle") v3(g->muzzle); else if (k == "rpm") q >> g->rpm; else if (k == "spin") q >> g->spinUp >> g->spinDown >> g->barrelTurn;
            else if (k == "hit") q >> g->damage >> g->range >> g->spread; else if (k == "kick") { q >> g->kick >> h >> tr; g->heavy = h != 0; g->tracer = tr != 0; } else if (k == "mask") g->mask = v; else if (k == "group") g->group = v; else if (k == "brief") g->brief = v; else if (k == "size") g->size = v; else if (k == "ammo") g->ammo = v; else if (k == "load") q >> g->shots >> g->tons >> g->heat; else if (k == "cooldown") { float c1; while (q >> c1) g->cooldown.push_back(std::max(0.05f, c1)); } else if (k == "barrels") q >> g->barrels >> g->gap; else if (k == "shell") q >> g->speed >> g->splash >> g->blocks; else if (k == "loud") { q >> g->loud; g->loud = std::clamp(g->loud, 0.f, 4.f); } else if (k == "beam") q >> g->beam >> std::hex >> g->beamColor; else if (k == "snd_up") g->sndUp = v; else if (k == "snd_fire") g->sndFire = v; else if (k == "snd_down") g->sndDown = v; else if (k == "snd_burst") g->sndBurst.push_back(v); else if (k == "snd_shot") g->sndShot.push_back(v);
        }
        else if (d) {
            MechSocket* s = d->sockets.empty() ? nullptr : &d->sockets.back(); MechZone* z = d->zones.empty() ? nullptr : &d->zones.back(); int n = 1;
            if (k == "cabin_clips") d->cabinClips = v; else if (k == "cabin_mask") d->cabinMask = v; else if (k == "kind") d->kind = v; else if (k == "mask") d->mask = v; else if (k == "paint") { q >> std::hex >> d->paint[0] >> d->paint[1]; } else if (k == "model") d->model = v; else if (k == "clips") d->clips = v; else if (k == "scale") q >> d->scale; else if (k == "torso") d->torso = v; else if (k == "hips") d->hips = v; else if (k == "cockpit") d->cockpit = v; else if (k == "cabin") d->cockpitModel = v; else if (k == "pilot") d->pilotModel = v; else if (k == "leg_l") leg(d->leg[0]); else if (k == "leg_r") leg(d->leg[1]);
            else if (k == "turns") { q >> d->torsoMax >> d->torsoSpeed >> d->gunSpeed >> d->walkTurn >> d->starts >> n; d->feetIK = n != 0; } else if (k == "feel") q >> d->runBlend >> d->shake; else if (k == "carries") q >> d->tonsMax >> d->heatMax >> d->cooling; else if (k == "slot") { d->slots.push_back({}); d->slots.back().zone = v; } else if (k == "on" && !d->slots.empty()) d->slots.back().bone = v; else if (k == "where" && !d->slots.empty()) v3(d->slots.back().at); else if (k == "holds" && !d->slots.empty()) d->slots.back().item = v; else if (k == "step") d->steps.push_back(v); else if (k == "gun_size") { float z = 1; std::string n1; q >> z; std::getline(q >> std::ws, n1); if (!n1.empty()) d->gunSize[n1] = std::clamp(z, 0.1f, 4.f); }
            else if (k == "socket") { d->sockets.push_back({}); d->sockets.back().name = v; } else if (k == "zone") { d->zones.push_back({}); d->zones.back().name = v; }
            else if (s && k == "bone") s->bone = v; else if (s && k == "aim") s->aim = v; else if (s && k == "mount") s->gun = v; else if (s && k == "at") v3(s->off); else if (s && k == "turn") { q >> s->up >> s->down >> s->side >> n; s->left = n != 0; } else if (s && k == "fits") { n = 0; q >> s->kind >> s->size >> n; s->full = n != 0; }
            else if (z && k == "hp") q >> z->hp; else if (z && k == "has") z->bones.push_back(v);
        }
    }
    for (MechDef& m : mechs) { m.scale = std::clamp(m.scale, 0.1f, 40.f); m.starts = std::clamp(m.starts, 0.2f, 4.f); }
}
void MechDef::guess(const MeshModel& m) {
    auto has = [&](const char* n) { return partOf(m, n) >= 0; };
    if (!has(torso.c_str())) for (const char* n : { "torso_aim", "torso", "body", "chest" }) if (has(n)) { torso = n; break; }
    if (!has(hips.c_str())) for (const char* n : { "root", "hips", "pelvis" }) if (has(n)) { hips = n; break; }
    if (sockets.empty()) for (int i = 0; i < 2; i++) { const std::string p = i ? "r_" : "l_"; if (!has((p + "socket").c_str())) continue; MechSocket s; s.left = i == 0; s.name = i ? "Right" : "Left"; s.bone = p + "socket"; s.aim = has((p + "aim").c_str()) ? p + "aim" : p + "socket"; sockets.push_back(s); }
    if (zones.empty()) {
        MechZone z[5]; const char* n[5] = { "Torso", "Left leg", "Right leg", "Left gun", "Right gun" }; for (int i = 0; i < 5; i++) { z[i].name = n[i]; z[i].hp = i == 0 ? 200.f : i < 3 ? 120.f : 60.f; }
        for (const MeshPart& p : m.parts) { const std::string q = low(p.name); const bool l = q.rfind("l_", 0) == 0, r = q.rfind("r_", 0) == 0; const bool leg = q.find("thigh") != q.npos || q.find("shin") != q.npos || q.find("foot") != q.npos || q.find("toe") != q.npos || q.find("piston") != q.npos;
            z[(l || r) ? (leg ? (l ? 1 : 2) : (l ? 3 : 4)) : 0].bones.push_back(p.name); }
        for (MechZone& q : z) if (!q.bones.empty()) zones.push_back(q);
    }
}

// ---------------------------------------------------------------- his bones
void MechRig::make(const MechDef& d, const MeshModel& model) {
    *this = MechRig{}; m = &model; tall = std::max(4.0, (double)model.hi.y - model.lo.y); torso = partOf(model, d.torso); hips = partOf(model, d.hips); cockpit = partOf(model, d.cockpit);
    for (const MechSocket& s : d.sockets) { socket.push_back(partOf(model, s.bone)); aim.push_back(partOf(model, s.aim)); }
    for (int i = 0; i < 2; i++) {
        thigh[i] = partOf(model, d.leg[i].thigh); shin[i] = partOf(model, d.leg[i].shin); foot[i] = partOf(model, d.leg[i].foot); if (foot[i] < 0) continue;
        if (thigh[i] >= 0 && shin[i] >= 0) leg[i] = length(model.jointRest(thigh[i]) - model.jointRest(shin[i])) + length(model.jointRest(shin[i]) - model.jointRest(foot[i]));
        auto under = [&](int p) { for (int k = 0; p >= 0 && k < 64; k++, p = model.parts[p].parentPart) if (p == foot[i]) return true; return false; };
        // his sole: the four corners of everything at the bottom of his foot
        V3 a{ 1e9, 1e9, 1e9 }, b{ -1e9, -1e9, -1e9 }; if (model.vpart.size() == model.raw.size()) for (int pass = 0; pass < 2; pass++) for (size_t v = 0; v < model.raw.size(); v++) if (model.vpart[v] < model.parts.size() && under(model.vpart[v])) {
            const float* p = model.raw[v].p; if (!pass) a.y = std::min(a.y, (double)p[1]); else if (p[1] < a.y + 0.8) { a.x = std::min(a.x, (double)p[0]); b.x = std::max(b.x, (double)p[0]); a.z = std::min(a.z, (double)p[2]); b.z = std::max(b.z, (double)p[2]); } }
        if (b.x < a.x) continue; int toe = foot[i]; for (size_t p = 0; p < model.parts.size(); p++) if (model.parts[p].parentPart == foot[i] && low(model.parts[p].name).find("toe") != std::string::npos) toe = (int)p;
        for (int c = 0; c < 4; c++) { sole[i].push_back({ c & 1 ? b.x : a.x, a.y, c & 2 ? b.z : a.z }); soleOf[i].push_back(c & 2 ? foot[i] : toe); }   // (the front ones go with his toes)
    }
}

int measureClips(const MeshModel& m, const MechRig& rig, MechClips& c) {
    int done = 0; if (rig.foot[0] < 0 || rig.foot[1] < 0 || rig.sole[0].empty() || rig.sole[1].empty()) return 0;
    std::vector<std::pair<int, V3>> ask; for (int i = 0; i < 2; i++) for (size_t k = 0; k < rig.sole[i].size(); k++) ask.push_back({ rig.soleOf[i][k], rig.sole[i][k] });
    const size_t left = rig.sole[0].size();
    for (int ci = 0; ci < (int)m.clips.size(); ci++) {
        const std::string n = low(m.clips[ci].name); if (n.rfind("mech_", 0) != 0 || c.by.count(m.clips[ci].name)) continue;
        MechClipInfo q; q.seconds = std::max(0.05f, m.clips[ci].length); const bool still = n.find("walk") == std::string::npos && n.find("run") == std::string::npos && n.find("back") == std::string::npos && n.find("turn") == std::string::npos;
        const bool part = n.find("start") != std::string::npos || n.find("stop") != std::string::npos, turns = n.find("turn") != std::string::npos, back = n.find("back") != std::string::npos; q.loop = !part && (!still || n == "mech_idle" || n == "mech_fall");
        if (!still) {
            const int N = std::max(2, (int)std::lround(q.seconds * c.fps)); double way = 0, angle = 0; std::vector<V3> was; bool down[2] = { true, true }; if (part) q.dist.push_back(0);
            for (int f = 0; f <= N; f++) {
                const std::vector<V3> at = m.carryAll(m.pose(ci, std::min(q.seconds * 0.9999f, q.seconds * f / N)), ask); double low1[2] = { 1e9, 1e9 }; for (size_t k = 0; k < at.size(); k++) low1[k >= left] = std::min(low1[k >= left], at[k].y);
                if (f) {
                    double best = 1e9; for (size_t k = 0; k < at.size(); k++) best = std::min(best, std::max(at[k].y, was[k].y)); double z = 0, a = 0; int held = 0;   // (the corners that stay on the ground)
                    for (size_t k = 0; k < at.size(); k++) if (std::max(at[k].y, was[k].y) < best + 0.15) { z += at[k].z - was[k].z; const double r = at[k].x * at[k].x + at[k].z * at[k].z; if (r > 1) a += (at[k].z * (at[k].x - was[k].x) - at[k].x * (at[k].z - was[k].z)) / r; held++; }
                    way += z / std::max(1, held); angle += a / std::max(1, held); if (part) q.dist.push_back((float)std::max((double)q.dist.back(), back ? -way : way));
                    for (int i = 0; i < 2; i++) { if (!down[i] && low1[i] < 0.35) { down[i] = true; q.events.push_back({ q.seconds * f / N, i ? "step_r" : "step_l" }); } else if (down[i] && low1[i] > 0.9) down[i] = false; }
                } else for (int i = 0; i < 2; i++) down[i] = low1[i] < 0.35;
                was = at;
            }
            if (turns) q.turn = (float)(angle * DEG / q.seconds); else if (!part) q.speed = (float)(way / q.seconds);
        }
        c.by[m.clips[ci].name] = q; done++;
    }
    return done;
}

static double toward(double a, double b, double by) { return a < b ? std::min(b, a + by) : std::max(b, a - by); }
// the mounts go with the cabin alone; the guns on them turn to the aim, worked out in the cabin's calm space (the walking clips can't get into it)
void MechCalm::step(const Mech& a, const MechDef& d, const MechRig& rig, double feetY, Mech& seen, const V3* aim, double dt) {
    if (!rig.m) return; seen.feet = V3{ a.feet.x, feetY, a.feet.z }; seen.heading = a.heading; seen.torso = a.torso; for (int i = 0; i < 2; i++) { seen.kick[i] = 0; seen.barrel[i] = a.barrel[i]; seen.spin[i] = a.spin[i]; }
    seen.reach.clear(); seen.pose = rig.m->pose(-1, 0); if (rig.torso >= 0) seen.pose[rig.torso * 9 + 4] += a.torso;
    for (size_t s = 0; s < rig.aim.size() && s < 2; s++) {
        if (rig.aim[s] < 0) continue; const MechSocket& k = d.sockets[s]; double up = -k.down * 0.6, side = 0;
        if (aim) { const V3 at = seen.toWorld(d, rig.m->partCarry(seen.pose, rig.aim[s], { rig.m->jointRest(rig.aim[s]) })[0]), to = *aim - at; const double th = seen.heading + seen.torso / DEG, fz = to.x * std::sin(th) + to.z * std::cos(th), rx = to.x * std::cos(th) - to.z * std::sin(th); up = std::atan2(to.y, std::hypot(fz, rx)) * DEG; side = std::atan2(rx, std::max(0.1, fz)) * DEG; }
        seen.pitch[s] = (float)toward(seen.pitch[s], std::clamp(up, -(double)k.down, (double)k.up), d.gunSpeed * dt); seen.side[s] = (float)toward(seen.side[s], std::clamp(side, -(double)k.side, (double)k.side), d.gunSpeed * dt);
        seen.pose[rig.aim[s] * 9 + 3] += seen.pitch[s]; seen.pose[rig.aim[s] * 9 + 4] += seen.side[s];
    }
}
std::vector<double> mechGunPose(const Mech& a, int s, const MeshModel& gm, bool left) {
    const int c = a.gunClip[s & 1].empty() ? -1 : gm.findClip(a.gunClip[s & 1]); std::vector<double> p = c >= 0 && a.gunT[s & 1] < gm.clips[c].length ? gm.pose(c, a.gunT[s & 1]) : gm.pose(-1, 0);
    for (int b = 0; b < 4; b++) if (a.barT[s & 1][b] < 5) {   // barrels that take turns: each with its own clip, on top of each other
        const int q = gm.findClip(b ? "gun_fire_" + std::to_string(b + 1) : std::string("gun_fire")); if (q < 0 || a.barT[s & 1][b] >= gm.clips[q].length) continue; const std::vector<double> w = gm.pose(q, a.barT[s & 1][b]); for (size_t i = 0; i < gm.parts.size(); i++) for (int k = 0; k < 6; k++) p[i * 9 + k] += w[i * 9 + k] - (k < 3 ? gm.parts[i].t[k] : gm.parts[i].r[k - 3]); }
    if (a.barrel[s & 1] != 0) for (size_t i = 0; i < gm.parts.size(); i++) if (low(gm.parts[i].name) == "barrels") p[i * 9 + 5] += a.barrel[s & 1] * (left ? 1 : -1); return p;
}

// ---------------------------------------------------------------- ammunition
void Mech::load(const MechDef& d, const MechBook& book) {
    counted = true; boxes.clear(); heat = 0; sinks = 0; for (const MechSlot& q : d.slots) if (const MechItem* i = book.item(q.item)) { if (!i->ammo.empty()) boxes[i->ammo] += i->shots; sinks += i->cooling; }
    hp.clear(); for (const MechZone& z : d.zones) hp.push_back(std::max(1.f, z.hp)); wreck = hotSaid = false; boxesFull = boxes; for (size_t s = 0; s < 2; s++) { dry[s] = false; const MechGun* g = s < d.sockets.size() ? book.gun(d.sockets[s].gun) : nullptr; inGun[s] = g ? g->shots : 0; }
}
int Mech::left(const MechDef& d, const MechBook& book, int s) const { const MechGun* g = s < (int)d.sockets.size() ? book.gun(d.sockets[s].gun) : nullptr; if (!g) return 0; if (!counted || (!g->shots && g->ammo.empty())) return -1; auto b = boxes.find(g->ammo); return inGun[s & 1] + (b == boxes.end() ? 0 : b->second); }
int Mech::full(const MechDef& d, const MechBook& book, int s) const { const MechGun* g = s < (int)d.sockets.size() ? book.gun(d.sockets[s].gun) : nullptr; if (!g) return 0; if (!counted || (!g->shots && g->ammo.empty())) return -1; auto b = boxesFull.find(g->ammo); return g->shots + (b == boxesFull.end() ? 0 : b->second); }

// ---------------------------------------------------------------- damage, and everything off
static int stateOf(float k) { return k <= 0 ? 3 : k < 0.3f ? 2 : k < 0.7f ? 1 : 0; }
Mech::Hurt Mech::hurt(const MechDef& d, int z, float dmg) {
    Hurt h; h.zone = z; if (wreck || dmg <= 0 || hp.size() != d.zones.size() || hp.empty()) { h.zone = -1; return h; } const int core = std::min(d.coreZone(), (int)hp.size() - 1); if (z < 0 || z >= (int)hp.size()) h.zone = z = core;
    h.was = stateOf(whole(d, z)); const float took = std::min(std::max(0.f, hp[z]), dmg); hp[z] -= took; if (hp[z] < 1e-3f) hp[z] = 0; h.now = stateOf(whole(d, z));
    if (const float rest = dmg - took; rest > 0 && z != core) hp[core] = std::max(0.f, hp[core] - rest * 0.5f);
    if (hp[core] <= 0) { h.dead = wreck = falls = true; shutDown(); } return h;
}
int Mech::feel(const MechDef& d, const MechClips& c, V3 from, float dmg, bool ram) {
    if (hp.empty() || wreck || move == Off || move == Boot) return 0; const int core = std::min(d.coreZone(), (int)hp.size() - 1); const float all = std::max(1.f, d.zones[core].hp); joltSum += dmg; heavySum += dmg;
    if ((ram || heavySum > all * 0.1f) && heavyT <= 0 && onGround && c.find("mech_stagger")) { heavyT = ram ? 5.f : 11.f; heavySum = joltSum = 0; joltT = 0.5f; if (fromClean.size()) fromPose = fromClean; move = Stagger; clip = "mech_stagger"; t = 0; run = 0; back = false; blendT = 0; blendN = 0.08f; return 2; }
    if (joltSum < all * 0.025f || joltT > 0) return 0; joltSum = 0; joltT = 0.45f; const V3 to = from - feet; const double a = std::remainder(std::atan2(to.x, to.z) - heading - torso / DEG, 2 * 3.14159265358979) * DEG; const std::string n = std::fabs(a) < 45 ? "add_hit_front" : std::fabs(a) > 135 ? "add_hit_back" : a > 0 ? "add_hit_right" : "add_hit_left"; adds.erase(std::remove_if(adds.begin(), adds.end(), [](const Add& q) { return q.clip.rfind("add_hit", 0) == 0; }), adds.end()); adds.push_back({ n, 0 }); return 1;
}
void Mech::shutDown() { if (move == Off) return; if (fromClean.size()) fromPose = fromClean; move = Off; clip = "mech_power_off"; t = 0; run = 0; back = false; blendT = 0; blendN = 0.3f; pending[0] = pending[1] = -1; }

// ---------------------------------------------------------------- one step
static float wrapT(float t, float n) { t = std::fmod(t, n); return t < 0 ? t + n : t; }

V3 Mech::point(const MechDef& d, const MechRig& rig, int part, V3 rest) const {
    if (!rig.m || part < 0 || pose.size() != rig.m->parts.size() * 9) return toWorld(d, rest); return toWorld(d, rig.m->partCarry(pose, part, { rest }, nullptr, &reach)[0]);
}
V3 Mech::eyeAt(const MechDef& d, const MechRig& rig, double feetY) const {   // (the torso turns about its own joint, which is not the middle of him)
    V3 p = rig.m && rig.cockpit >= 0 ? rig.m->jointRest(rig.cockpit) : V3{ 0, 30, 0 }; if (rig.m && rig.torso >= 0) { const V3 j = rig.m->jointRest(rig.torso); const double a = torso / DEG, s = std::sin(a), c = std::cos(a), x = p.x - j.x, z = p.z - j.z; p.x = j.x + x * c + z * s; p.z = j.z - x * s + z * c; }
    V3 w = toWorld(d, p); w.y += feetY - feet.y; return w;
}
V3 Mech::gunRest(const MechDef& d, const MechRig& rig, int s, const MechGun& g, V3 p) const {
    const V3 j = rig.m->jointRest(rig.socket[s]); const double z = d.sizeOf(g.name); return j + d.sockets[s].off + (p - g.pivot + V3{ 0, 0, kick[s & 1] }) * z;   // (his back is +z)
}
bool Mech::muzzle(const MechDef& d, const MechRig& rig, int s, const MechGun& g, const MeshModel& gun, V3& at, V3& dir, int second) const {
    if (!rig.m || s >= (int)rig.socket.size() || rig.socket[s] < 0) return false; int mz = partOf(gun, second > 0 ? "muzzle_" + std::to_string(second + 1) : std::string("muzzle")); if (mz < 0) mz = partOf(gun, "muzzle");
    const V3 p = (mz >= 0 ? gun.jointRest(mz) : V3{ (gun.lo.x + gun.hi.x) / 2, (gun.lo.y + gun.hi.y) / 2, gun.lo.z }) + g.muzzle; const V3 a = point(d, rig, rig.socket[s], gunRest(d, rig, s, g, p)), b = point(d, rig, rig.socket[s], gunRest(d, rig, s, g, p + V3{ 0, 0, -8 }));
    at = a; dir = normalize(b - a); return true;
}

void Mech::step(const MechDef& d, const MechRig& rig, const MechClips& c, const MechBook& book, const MechOrders& asked0, double dt, const std::function<V3(V3, V3&, bool&)>& walk, const MechGround& ground) {
    MechOrders o = asked0; if (move == Off) o = MechOrders{}; const int lame = (gone(d.legZone(0)) ? 1 : 0) + (gone(d.legZone(1)) ? 1 : 0); if (lame) o.run = false; if (lame > 1) o.go = o.turn = 0;   // (a leg gone: he only limps; both: he stands)
    events.clear(); shots.clear(); reach.clear(); if (!rig.m) return; const MeshModel& m = *rig.m; joltT = std::max(0.f, joltT - (float)dt); heavyT = std::max(0.f, heavyT - (float)dt); joltSum *= (float)std::exp(-dt * 0.7); heavySum *= (float)std::exp(-dt * 1.6);
    if (falls) { falls = false; if (m.findClip("mech_destroyed") >= 0) { move = Off; clip = "mech_destroyed"; t = 0; blendT = 0; blendN = 0.1f; fromPose = pose; } }   // (destroyed: he goes down for good)
    if (move == Stagger) { o.go = o.turn = 0; o.fire[0] = o.fire[1] = false; } const double u = px(d); const float fdt = (float)dt;
    auto info = [&](const std::string& n) -> const MechClipInfo* { return c.find(n); };
    const std::vector<double> before = pose; 
    // ---- which clip: standing, starting, walking or running, stopping, turning on the spot, in the air
    static thread_local const MechClipInfo none{}; auto len = [&](const std::string& n) { const MechClipInfo* i = info(n); return i ? i->seconds : 1.f; };
    auto go = [&](Move w, const std::string& n, float at, float blend) { if (n != clip || w != move) { fromPose = before; blendT = 0; blendN = blend; } move = w; clip = n; t = at; };
    const int want = o.go > 0.3f ? 1 : o.go < -0.3f ? -1 : 0; const int spin1 = o.turn > 0.3f ? 1 : o.turn < -0.3f ? -1 : 0;
    double speed = 0, turning = 0;   // pixels a second; degrees a second to his right
    const std::string was = clip; const float t0 = t;
    if (!onGround) airT += fdt; else { if (airT > 0.2f && move == Fall) { const bool hard = fallV > 11; go(Land, hard ? "mech_land_hard" : "mech_land", 0, 0.05f); events.push_back(hard ? "land_hard" : "land"); } airT = 0; }
    if (airT > 0.2f && move != Fall && move != Boot && move != Off) go(Fall, "mech_fall", 0, 0.25f);
    const bool startsBack = want < 0; auto begin = [&](float blend) { back = startsBack; const std::string n = back ? "mech_back_start" : "mech_walk_start"; if (info(n)) go(Start, n, 0, blend); else go(Loop, back ? "mech_back" : "mech_walk", 0, blend); };
    switch (move) {
    case Idle: run = 0; if (want) begin(0.15f); else if (spin1) go(Turn, spin1 > 0 ? "mech_turn_r" : "mech_turn_l", 0, 0.15f); else t = wrapT(t + fdt, len(clip)); break;
    case Turn: {
        if (want) { begin(0.2f); break; } const std::string n = spin1 > 0 ? "mech_turn_r" : "mech_turn_l"; const float L = len(clip), half = L / 2;
        if (!spin1) { const float to = half - wrapT(t, half); if (to < fdt * 1.5f || wrapT(t, half) < 0.12f) { go(Idle, "mech_idle", 0, 0.25f); break; } }   // (both feet down first)
        else if (n != clip) { go(Turn, n, 0, 0.15f); }
        t = wrapT(t + fdt, L); const MechClipInfo* i = info(clip); turning = -(i ? i->turn : 0); break; }
    case Start: {
        const MechClipInfo* i = info(clip); const float at = std::min(t + fdt * d.starts, i->seconds); speed = (i->way(at, c.fps) - i->way(t, c.fps)) / std::max(1e-4f, fdt) * (back ? -1 : 1); t = at;
        if (want != (back ? -1 : 1) && t < i->seconds * 0.35f) { go(Idle, "mech_idle", 0, 0.3f); break; }
        if (t >= i->seconds - 1e-4f) go(Loop, back ? "mech_back" : "mech_walk", 0, 0); break; }
    case Loop: {
        const MechClipInfo *a = info(clip), *b = back ? nullptr : info("mech_run"); run = (float)toward(run, o.run && b && want > 0 ? 1 : 0, dt / std::max(0.05f, d.runBlend)); const float r = b ? run : 0; const float L = a ? a->seconds : 1, LR = b ? b->seconds : 1;
        const float pace = lame ? slow * 0.6f : slow, rate = ((1 - r) / L + r / LR) * pace, p0 = t / L, p1 = p0 + rate * fdt; speed = ((a ? a->speed : 0) * (1 - r) + (b ? b->speed : 0) * r) * pace; t = wrapT(p1, 1) * L;
        still = want == (back ? -1 : 1) && press < 0.5f ? 0.f : still + fdt; if (still < 0.07f) break;   // (a key let go for a moment is nothing)
        // stopping: with the next foot that comes down (or the one that just did)
        const std::string s = back ? "mech_back_stop_" : r > 0.5f ? "mech_run_stop_" : "mech_walk_stop_"; const float p = t / L, h = p * 2, whole = std::floor(h), part = h - whole; const bool right = ((int)whole & 1) != (part > 0.6f);
        const std::string n = s + (right ? "r" : "l"); const MechClipInfo* q = info(n); if (!q) { go(Idle, "mech_idle", 0, 0.3f); break; }
        if (part > 0.6f) break;                                   // (wait for it)
        go(Stop, n, part * 0.5f * (r > 0.5f ? LR : L), 0.1f); break; }
    case Stop: {
        const MechClipInfo* i = info(clip); const float at = std::min(t + fdt * d.starts, i->seconds); speed = (i->way(at, c.fps) - i->way(t, c.fps)) / std::max(1e-4f, fdt) * (back ? -1 : 1); t = at;
        if (want && press < 0.5f && t > i->seconds * 0.45f) { begin(0.25f); break; } if (t >= i->seconds - 1e-4f) { run = 0; go(Idle, "mech_idle", 0, 0); } break; }
    case Boot: t += fdt; if (t >= 0 && (!info(clip) || t >= len(clip))) go(Idle, "mech_idle", 0, 0.25f); break;
    case Stagger: { const MechClipInfo* i = info(clip); const float at = t + fdt; if (i && !i->dist.empty()) speed = (i->way(at, c.fps) - i->way(t, c.fps)) / std::max(1e-4f, fdt); t = at; if (t >= len(clip)) go(Idle, "mech_idle", 0, 0.2f); break; }
    case Off: t = std::min(t + fdt, std::max(0.f, len(clip) - 1e-3f)); break;
    case Fall: t = wrapT(t + fdt, len(clip)); break;
    case Land: t += fdt; if (t >= len(clip) * (want ? 0.6f : 1.f)) { if (want) begin(0.25f); else go(Idle, "mech_idle", 0, 0.15f); } break;
    }
    if (move == Start || move == Loop || move == Stop) turning = o.turn * d.walkTurn;
    // the clip's own moments: his feet coming down
    auto tell = [&](const std::string& n, float a, float b) { const MechClipInfo* i = info(n); if (!i) return; for (const auto& e : i->events) if (b >= a ? e.first >= a && e.first < b : e.first >= a || e.first < b) events.push_back(e.second); };
    if (was == clip && t != t0) { if (move == Loop && run > 0.5f && info("mech_run")) { const float k = len("mech_run") / len(clip); tell("mech_run", t0 * k, t * k); } else tell(clip, t0, t); }
    // ---- where he goes
    heading = std::remainder(heading + turning / DEG * dt, 2 * 3.14159265358979); const V3 f = fwd(); vel.x = f.x * speed * u; vel.z = f.z * speed * u; vel.y -= 24 * dt; if (!onGround) { vel.x += airV.x; vel.z += airV.z; fallV = (float)std::max(0.0, -vel.y); } else airV = V3{ 0, 0, 0 };
    { const V3 at = feet, asked = vel; const bool g0 = onGround; feet = walk(feet, vel, onGround); const double way = std::hypot(asked.x, asked.z) * dt, did = std::hypot(feet.x - at.x, feet.z - at.z);
      if (g0 && !onGround) airV = V3{ asked.x * 0.8, 0, asked.z * 0.8 };
      const double k = way > 1e-5 ? std::clamp(did / way, 0.0, 1.0) : 1; press = k < 0.25 && way > 1e-5 ? press + fdt : std::max(0.f, press - fdt * (want ? 0.f : 3.f)); if (!want) press = 0; slow = (float)toward(slow, k < 0.6 ? std::max(0.35, k) : 1, dt * 4); }
    // ---- his pose: the clip (walking and running mixed), out of the one before, the shakes on top
    pose = m.pose(m.findClip(clip), std::max(0.f, t)); const size_t n = m.parts.size();
    if (move == Loop && run > 0 && !back) { const int rc = m.findClip("mech_run"); if (rc >= 0) { const std::vector<double> b = m.pose(rc, t / len(clip) * len("mech_run")); for (size_t i = 0; i < n; i++) partMix(&pose[i * 9], &b[i * 9], run, m.parts[i].order); } }
    clean = pose;
    if (blendT < blendN && fromClean.size() == pose.size()) { if (blendT == 0) fromPose = fromClean; blendT += fdt; const double k = std::min(1.f, blendT / blendN), w = k * k * (3 - 2 * k); std::vector<double> a = fromPose; for (size_t i = 0; i < n; i++) partMix(&a[i * 9], &pose[i * 9], w, m.parts[i].order); pose = a; }
    fromClean = pose;
    for (size_t i = 0; i < adds.size();) {
        adds[i].t += fdt; const int ac = m.findClip(adds[i].clip); if (ac < 0 || adds[i].t >= m.clips[ac].length) { adds.erase(adds.begin() + i); continue; }
        const std::vector<double> a = m.pose(ac, adds[i].t); for (size_t p = 0; p < n; p++) for (int k = 0; k < 6; k++) pose[p * 9 + k] += a[p * 9 + k] - (k < 3 ? m.parts[p].t[k] : m.parts[p].r[k - 3]); i++;
    }
    // ---- his torso and guns toward the point he should hit (the engine's own bones: no clip touches them)
    const bool still2 = move == Off || move == Boot; double wantT = still2 ? torso : 0; if (o.hasAim && rig.torso >= 0) { const V3 c0 = toWorld(d, m.jointRest(rig.torso)); wantT = std::remainder(std::atan2(o.aim.x - c0.x, o.aim.z - c0.z) - heading, 2 * 3.14159265358979) * DEG; }
    const double held = std::clamp(wantT, -(double)d.torsoMax, (double)d.torsoMax); { const double k = std::fabs(held - torso); torso = (float)toward(torso, held, std::min(d.torsoSpeed * dt, k * std::min(1.0, dt * 14) + 2 * dt)); }   // (quick, and no hard stop at the end)
    if (rig.torso >= 0) pose[rig.torso * 9 + 4] += torso;
    aimOk = o.hasAim && !still2 && std::fabs(wantT - torso) < 3;
    for (size_t s = 0; s < rig.socket.size() && s < 2; s++) {
        const MechSocket& k = d.sockets[s]; if (rig.aim[s] < 0) continue; const V3 j = m.jointRest(rig.aim[s]); const bool limp = move == Off || gone(d.armZone(s)); double wp = limp ? -k.down * 0.6 : 0, wy = 0;   // (no power in it: it hangs)
        if (o.hasAim && !limp) { const std::vector<V3> q = m.partCarry(pose, rig.aim[s], { j, j + V3{ 0, 0, -8 } }); const V3 at = toWorld(d, q[0]), lean = normalize(toWorld(d, q[1]) - at), to = o.aim - at; const double th = heading + torso / DEG; const double fz = to.x * std::sin(th) + to.z * std::cos(th), rx = to.x * std::cos(th) - to.z * std::sin(th); wp = std::atan2(to.y, std::hypot(fz, rx)) * DEG; wy = std::atan2(rx, std::max(0.1, fz)) * DEG;
            wp -= std::asin(std::clamp(lean.y, -1.0, 1.0)) * DEG; wy -= std::atan2(lean.x * std::cos(th) - lean.z * std::sin(th), lean.x * std::sin(th) + lean.z * std::cos(th)) * DEG; }   // (his chassis leans when he runs, and rocks at every step: the guns hold against it)
        pitch[s] = (float)toward(pitch[s], std::clamp(wp, -(double)k.down, (double)k.up), d.gunSpeed * dt); side[s] = (float)toward(side[s], std::clamp(wy, -(double)k.side, (double)k.side), d.gunSpeed * dt);
        pose[rig.aim[s] * 9 + 3] += pitch[s]; pose[rig.aim[s] * 9 + 4] += side[s];
    }
    // ---- his feet on the real ground: a foot that is down stays where it came down; his hips sink so both reach
    if (d.feetIK && rig.legs() && onGround && ground && move != Fall && !(move == Off && wreck)) {
        double off[2] = { 0, 0 }; V3 ankle[2];
        std::vector<std::pair<int, V3>> ask; for (int i = 0; i < 2; i++) { ask.push_back({ rig.foot[i], m.jointRest(rig.foot[i]) }); for (size_t c1 = 0; c1 < rig.sole[i].size(); c1++) ask.push_back({ rig.soleOf[i][c1], rig.sole[i][c1] }); }
        const std::vector<V3> got = m.carryAll(pose, ask); size_t gi = 0;
        for (int i = 0; i < 2; i++) {
            Foot& q = foot[i]; ankle[i] = toWorld(d, got[gi++]); double least = 1e9; V3 mid{ 0, 0, 0 }; const size_t ns = rig.sole[i].size(), g0 = gi; for (size_t c1 = 0; c1 < ns; c1++) { const V3 p = got[gi++]; least = std::min(least, p.y); mid = mid + p * (1.0 / ns); }
            const bool down = ns && least < 0.45; const V3 now = ankle[i];
            if (down && !q.down) q.at = now + q.rest;             // (where it is when it comes down)
            if (down) { V3 off2 = q.at - now; off2.y = 0; const double l = length(off2), most = 5 * u; if (l > most) { off2 = off2 * (most / l); q.at = now + off2; } q.rest = off2; }
            else q.rest = q.rest * std::exp(-dt * 12);
            q.down = down; ankle[i] = now + q.rest;
            // the ground under it: the height in the middle of his sole, and how it leans
            V3 w = toWorld(d, mid) + q.rest, nn{ 0, 1, 0 }; double y = feet.y; if (!ground(w.x, w.z, feet.y + rig.leg[i] * u * 0.75, y, nn)) { y = feet.y; nn = V3{ 0, 1, 0 }; }
            if (nn.y < 0.6) nn = V3{ 0, 1, 0 };
            if (down) for (size_t c1 = 0; c1 < ns; c1++) {        // (no corner of it in the ground: on a step's edge it rests on the edge)
                const V3 p = toWorld(d, got[g0 + c1]) + q.rest; double yc; V3 n2; if (!ground(p.x, p.z, feet.y + rig.leg[i] * u * 0.75, yc, n2)) continue;
                const double plane = y - (nn.x * (p.x - w.x) + nn.z * (p.z - w.z)) / nn.y; if (yc > plane) y += std::min(yc - plane, 1.5 * d.scale / 4); }
            double ty = std::clamp(y - feet.y, -rig.leg[i] * u * 0.55, rig.leg[i] * u * 0.7);
            q.off = down ? q.off + (ty - q.off) * std::min(1.0, dt * 22) : q.off + (std::max(ty, 0.0) * 1.0 + std::min(ty, 0.0) - q.off) * std::min(1.0, dt * 10); 
            q.n = normalize(q.n + (nn - q.n) * std::min(1.0, dt * (down ? 16 : 6))); off[i] = q.off;
        }
        const double low2 = std::min(off[0], off[1]), high = std::max(off[0], off[1]); double h = low2 + (high - low2) * 0.12; hip += (h - hip) * std::min(1.0, dt * 9);
        if (rig.hips >= 0) pose[rig.hips * 9 + 1] += hip / u;
        for (int i = 0; i < 2; i++) { MeshReach r; r.root = rig.thigh[i]; r.mid = rig.shin[i]; r.end = rig.foot[i]; V3 w = ankle[i]; w.y += off[i]; r.target = toModel(d, w); r.weight = 1; r.keep = true; const V3 a = toModel(d, feet + foot[i].n); r.up = normalize(a); reach.push_back(r); }
    } else { hip *= std::exp(-dt * 8); for (Foot& q : foot) { q.down = false; q.rest = V3{ 0, 0, 0 }; q.off *= std::exp(-dt * 8); } if (rig.hips >= 0) pose[rig.hips * 9 + 1] += hip / u; }
    // ---- his guns
    heat = std::max(0.f, heat - (d.cooling + sinks) * (move == Off ? kCoolOff : 1.f) * fdt);
    for (size_t s = 0; s < d.sockets.size() && s < 2; s++) {
        const MechGun* g = book.gun(d.sockets[s].gun); kick[s] = (float)toward(kick[s], 0, dt * 14); gunT[s] += fdt; for (float& q : barT[s]) q = std::min(99.f, q + fdt); if (!g) { spin[s] = 0; pending[s] = -1; continue; }
        cool[s] = g->cannon() ? std::max(0.f, cool[s] - fdt) : std::max(-0.1f, cool[s] - fdt);
        const std::string side2 = d.sockets[s].left ? "_l" : "_r"; const bool pull = o.fire[s] && !gone(d.armZone(s)) && move != Off; const float s0 = spin[s];
        auto take = [&]() -> bool { const int n1 = left(d, book, (int)s); if (n1 == 0) return false; if (n1 > 0) { int& b = boxes[g->ammo]; if (b > 0) b--; else inGun[s]--; if (n1 == 1) { dry[s] = true; events.push_back("gun_empty" + side2); } } heat += g->heat; rounds[s]++; return true; };   // (out of the boxes first: what is in the gun itself is the last of it)
        auto shake = [&](const std::string& rc) { adds.erase(std::remove_if(adds.begin(), adds.end(), [&](const Add& a) { return a.clip == rc; }), adds.end()); adds.push_back({ rc, 0 }); };
        auto shell = [&](int barrel2, bool both) { MechShot sh; sh.socket = (int)s; sh.gun = g; sh.barrel = barrel2; sh.both = both; shots.push_back(sh); };
        if (g->cannon()) {   // a cannon: one shot, or two shells, then a long wait. Nothing turns
            spin[s] = 1 - std::min(1.f, cool[s] / std::max(0.05f, g->wait()));   // (how far it is ready again)
            if (pending[s] >= 0 && (pending[s] -= fdt) <= 0) { pending[s] = -1; if (take()) { shell(0, false); kick[s] = g->kick; events.push_back("gun_fire" + side2); shake("add_recoil_heavy" + side2); } }   // (the upper one; the lower one went first)
            if (!pull || cool[s] > 0 || pending[s] >= 0) continue; const int n1 = left(d, book, (int)s); if (n1 == 0) continue; const bool two = g->barrels > 1 && n1 != 1, full2 = two && d.sockets[s].full;
            take(); shell(g->barrels > 1 ? 1 : 0, full2); if (full2) { take(); shell(0, true); } else if (two) pending[s] = g->gap;
            cool[s] = g->wait() + (two && !full2 ? g->gap : 0); kick[s] = g->kick; gunT[s] = 0; gunClip[s] = full2 ? "gun_fire_both" : two ? "gun_fire_burst" : g->barrels > 1 ? "gun_fire_2" : "gun_fire"; events.push_back((full2 ? "gun_both" : "gun_fire") + side2); shake((full2 ? "add_recoil_double" : "add_recoil_heavy") + side2); continue;
        }
        const bool has = left(d, book, (int)s) != 0, turnIt = pull && has;
        spin[s] = g->spinUp <= 0.01f ? (turnIt ? 1.f : 0.f) : (float)toward(spin[s], turnIt ? 1 : 0, dt / std::max(0.05f, turnIt ? g->spinUp : g->spinDown));
        barrel[s] = std::fmod(barrel[s] + g->barrelTurn * spin[s] * fdt, 360.f);
        if (turnIt && s0 <= 0 && spin[s] > 0) events.push_back("gun_up" + side2); if (!turnIt && firing[s]) { events.push_back("gun_stop" + side2); firing[s] = false; }
        if (!turnIt || spin[s] < 0.999f) continue;
        for (int k = 0; k < 4 && cool[s] <= 0; k++) {
            if (!take()) break; cool[s] += 60.f / std::max(1.f, g->rpm); int from = 0; if (g->barrels > 1) { from = turnOf[s] % std::min(4, g->barrels); turnOf[s] = from + 1; barT[s][from] = 0; } shell(from, false); kick[s] = g->kick; if (g->laser()) { gunClip[s] = "gun_fire"; gunT[s] = 0; } if (!firing[s]) { events.push_back("gun_fire" + side2); firing[s] = !g->heavy && !g->laser(); }
            shake((g->heavy ? "add_recoil_heavy" : "add_recoil_light") + side2);
        }
    }
    if (counted && d.heatMax > 0 && move != Off) {   // too hot: everything goes off by itself
        if (heat >= d.heatMax) { heat = d.heatMax; shutDown(); events.push_back("overheat"); } else if (heat > d.heatMax * 0.9f && !hotSaid) { hotSaid = true; events.push_back("heat_high"); } else if (heat < d.heatMax * 0.75f) hotSaid = false; }
}

// ---------------------------------------------------------------- as objects to draw
static bool asObject(const std::string& name, const ModelFrame& mf, const V3 w[4], WorldObject& out) {
    const V3 ax = w[1] - w[0], ay = w[2] - w[0], az = w[3] - w[0]; const double s = length(ax); if (s < 1e-9) return false; (void)mf;
    out = WorldObject{}; out.model = name; out.kind = ObjKind::Prop; out.pos = w[0]; out.scale = s; axesToTurn(normalize(ax), normalize(ay), normalize(az), out.yaw, out.pitch, out.roll); return true;
}
WorldObject mechObject(const Mech& a, const MechDef& d, const MeshModel& m) {
    const ModelFrame f = m.frame(); auto px = [&](V3 b) { return V3{ b.x / m.unitScale + m.lo.x, b.y / m.unitScale + m.lo.y, b.z / m.unitScale + m.lo.z }; };   // (blocks of the model -> its pixels)
    const V3 w[4] = { a.toWorld(d, px(f.pivot)), a.toWorld(d, px(f.pivot + V3{ 1, 0, 0 })), a.toWorld(d, px(f.pivot + V3{ 0, 1, 0 })), a.toWorld(d, px(f.pivot + V3{ 0, 0, 1 })) }; WorldObject o; asObject(m.name, f, w, o); return o;
}
bool mechGunObject(const Mech& a, const MechDef& d, const MechRig& rig, int s, const MechGun& g, const MeshModel& gun, WorldObject& out, const std::function<V3(V3)>& also) {
    if (!rig.m || s >= (int)rig.socket.size() || rig.socket[s] < 0) return false; const ModelFrame f = gun.frame(); std::vector<V3> p;
    for (V3 e : { V3{ 0, 0, 0 }, V3{ 1, 0, 0 }, V3{ 0, 1, 0 }, V3{ 0, 0, 1 } }) { const V3 b = f.pivot + e; p.push_back(a.gunRest(d, rig, s, g, V3{ b.x / gun.unitScale + gun.lo.x, b.y / gun.unitScale + gun.lo.y, b.z / gun.unitScale + gun.lo.z })); }
    p = rig.m->partCarry(a.pose, rig.socket[s], p, nullptr, &a.reach); V3 w[4]; for (int i = 0; i < 4; i++) { w[i] = a.toWorld(d, p[i]); if (also) w[i] = also(w[i]); } return asObject(gun.name, f, w, out);
}

// ---------------------------------------------------------------- a stand-in made of plain boxes, with clips worked out here
static int part(MeshModel& q, const char* n, int up, V3 piv) { MeshPart p{}; p.name = n; for (int i = 0; i < 16; i++) p.parent[i] = i % 5 == 0; for (int k = 0; k < 3; k++) { p.t[k] = p.r[k] = p.pre[k] = 0; p.s[k] = 1; } p.pivot[0] = piv.x; p.pivot[1] = piv.y; p.pivot[2] = piv.z; p.parentPart = up; q.parts.push_back(p); return (int)q.parts.size() - 1; }
static void box(MeshModel& q, int p, V3 a, V3 b, int col) {
        static const int F[6][4][3] = { { { 1, 0, 0 }, { 1, 1, 0 }, { 1, 1, 1 }, { 1, 0, 1 } }, { { 0, 0, 1 }, { 0, 1, 1 }, { 0, 1, 0 }, { 0, 0, 0 } }, { { 0, 1, 0 }, { 0, 1, 1 }, { 1, 1, 1 }, { 1, 1, 0 } }, { { 0, 0, 1 }, { 0, 0, 0 }, { 1, 0, 0 }, { 1, 0, 1 } }, { { 1, 0, 1 }, { 1, 1, 1 }, { 0, 1, 1 }, { 0, 0, 1 } }, { { 0, 0, 0 }, { 0, 1, 0 }, { 1, 1, 0 }, { 1, 0, 0 } } };
        static const float N[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
        for (int f = 0; f < 6; f++) { const uint32_t i0 = (uint32_t)q.raw.size(); for (int k = 0; k < 4; k++) { MeshVert v{}; const int* e = F[f][k]; v.p[0] = (float)(e[0] ? b.x : a.x); v.p[1] = (float)(e[1] ? b.y : a.y); v.p[2] = (float)(e[2] ? b.z : a.z); v.uv[0] = (col + 0.5f) / 4; v.uv[1] = 0.5f; for (int j = 0; j < 3; j++) v.n[j] = N[f][j]; q.raw.push_back(v); q.vpart.push_back((uint16_t)p); }
            const MeshVert &A = q.raw[i0], &B = q.raw[i0 + 1], &C = q.raw[i0 + 2]; const V3 x = cross(V3{ (double)B.p[0] - A.p[0], (double)B.p[1] - A.p[1], (double)B.p[2] - A.p[2] }, V3{ (double)C.p[0] - A.p[0], (double)C.p[1] - A.p[1], (double)C.p[2] - A.p[2] }); const bool ok = x.x * N[f][0] + x.y * N[f][1] + x.z * N[f][2] > 0;
            for (int t : { 0, 1, 2, 0, 2, 3 }) q.idx.push_back(i0 + t); if (!ok) { const size_t n = q.idx.size(); std::swap(q.idx[n - 2], q.idx[n - 1]); std::swap(q.idx[n - 5], q.idx[n - 4]); } } }
void demoMech(MeshModel& m, MeshModel& gun, MechDef& d, MechGun& g, MechClips& c) {
    m = MeshModel{}; gun = MeshModel{}; m.name = "demo_mech"; gun.name = "demo_gun"; m.unitScale = gun.unitScale = 1.0 / 16;
    for (MeshModel* q : { &m, &gun }) { q->tw = 4; q->th = 1; q->tex = { 60, 110, 70, 255, 70, 72, 78, 255, 150, 150, 155, 255, 220, 170, 60, 255 }; }
    const int root = part(m, "root", -1, { 0, 0, 0 }), hips = part(m, "hips", root, { 0, 19, 0 }); int th[2], sh[2], ft[2];
    for (int i = 0; i < 2; i++) { const double x = i ? -4.5 : 4.5; const std::string s = i ? "r_" : "l_"; th[i] = part(m, (s + "thigh").c_str(), hips, { x, 18, 0 }); sh[i] = part(m, (s + "shin").c_str(), th[i], { x, 11, 5 }); ft[i] = part(m, (s + "foot").c_str(), sh[i], { x, 3, 0 });
        box(m, th[i], { x - 1.5, 10, 0 }, { x + 1.5, 19, 4 }, 0); box(m, sh[i], { x - 1, 3, 1 }, { x + 1, 11, 5 }, 1); box(m, ft[i], { x - 2, 0, -5 }, { x + 2, 3, 2 }, 0); }
    const int ta = part(m, "torso_aim", hips, { 0, 22, 0 }), to = part(m, "torso", ta, { 0, 22, 0 }); box(m, hips, { -3, 17, -2 }, { 3, 21, 3 }, 1); box(m, to, { -5, 22, -5 }, { 5, 34, 6 }, 0); box(m, to, { -2.5, 28, -5.5 }, { 2.5, 32, -5 }, 3); part(m, "cockpit", to, { 0, 30, -3 });
    for (int i = 0; i < 2; i++) { const double x = i ? -5 : 5; const std::string s = i ? "r_" : "l_"; const int a = part(m, (s + "aim").c_str(), to, { x, 30, 1 }); part(m, (s + "socket").c_str(), a, { x + (i ? -1 : 1), 30, 1 }); box(m, a, { x - 1, 28, -1 }, { x + 1, 32, 3 }, 1); }
    const int gg = part(gun, "gun", -1, { 0, 0, 0 }), gb = part(gun, "barrels", gg, { 0, 0, -4 }); part(gun, "muzzle", gb, { 0, 0, -16 }); box(gun, gg, { -2, -2, -4 }, { 2, 2, 4 }, 1); for (int k = 0; k < 4; k++) { const double x = k & 1 ? 1 : -1, y = k & 2 ? 1 : -1; box(gun, gb, { x - 0.5, y - 0.5, -16 }, { x + 0.5, y + 0.5, -4 }, 2); }
    // his clips: the feet go back at the walking speed while they are down, and swing forward in between (a two-bone leg worked out for every frame)
    c = MechClips{}; const double h1 = std::hypot(7.0, 5.0), h2 = std::hypot(8.0, 5.0);
    auto clip = [&](const char* n, int frames, double stride, double lift, int turn, bool loop) {
        AnimClip a; a.name = n; a.length = frames / 24.f; for (int i = 0; i < 2; i++) for (int j = 0; j < 3; j++) { AnimTrack t; t.part = j == 0 ? th[i] : j == 1 ? sh[i] : ft[i]; t.prop = 1; t.axis = 0;
            for (int f = 0; f <= frames; f++) { double p = (double)f / frames + (i ? 0.5 : 0); p -= std::floor(p); const double z = p < 0.5 ? -stride * (0.25 - p) * 2 : -stride * (p - 0.75) * 2, y = p < 0.5 ? 0 : lift * std::sin((p - 0.5) * 2 * 3.14159265); // (down for half of it)
                const double dz = z, dy = 3 + y - 18, L = std::clamp(std::hypot(dz, dy), 1.0, h1 + h2 - 0.01), base = std::atan2(dz, -dy), A = std::acos(std::clamp((h1 * h1 + L * L - h2 * h2) / (2 * h1 * L), -1.0, 1.0)), t1 = base + A, kz = h1 * std::sin(t1), ky = -h1 * std::cos(t1), t2 = std::atan2(dz - kz, -(dy - ky)), r1 = std::atan2(5.0, 7.0), r2 = std::atan2(-5.0, 8.0);
                const double a1 = -(t1 - r1), a2 = -(t2 - r2) - a1; t.time.push_back(f / 24.f); t.value.push_back((float)((j == 0 ? a1 : j == 1 ? a2 : -(a1 + a2)) * DEG)); }
            a.tracks.push_back(t); }
        m.clips.push_back(a); MechClipInfo q; q.seconds = a.length; q.loop = loop; q.speed = turn || stride == 0 ? 0.f : (float)(stride / 2 / (a.length / 2) * 1.0) * 2; q.turn = turn * 50.f; if (stride != 0 || turn) { q.events.push_back({ 0.f, "step_l" }); q.events.push_back({ a.length / 2, "step_r" }); } c.by[n] = q; };
    clip("mech_idle", 24, 0, 0, 0, true); clip("mech_walk", 28, 12, 4, 0, true); clip("mech_run", 18, 18, 5, 0, true); clip("mech_back", 28, -9, 3, 0, true); clip("mech_turn_l", 18, 0, 2, 1, true); clip("mech_turn_r", 18, 0, 2, -1, true); clip("mech_fall", 24, 0, 3, 0, true);
    m.update(); gun.update(); d = MechDef{}; d.name = "Demo"; d.model = m.name; d.guess(m); g = MechGun{}; g.name = "Demo gun"; g.modelL = g.modelR = gun.name; for (MechSocket& s : d.sockets) s.gun = g.name;
}

void demoCabin(MeshModel& m) {
    m = MeshModel{}; m.name = "demo_cabin"; m.unitScale = 1.0 / 16; m.tw = 4; m.th = 1; m.tex = { 60, 110, 70, 255, 70, 72, 78, 255, 150, 150, 155, 255, 220, 170, 60, 255 };
    const int c = part(m, "cockpit", -1, { 0, 0, 0 }), h = part(m, "hull", c, { 0, 0, 0 }), g = part(m, "glass", c, { 0, 0, 0 }), a = part(m, "stick_aim", c, { -9.6, -13.6, -9.8 }), s = part(m, "stick_move", c, { 9.6, -13.6, -9.8 }), sc = part(m, "screen_mech", c, { 0, -14, -27 }), q = part(m, "gauge_speed", c, { 17.7, -0.6, -24.6 });
    box(m, h, { -23, -28, -31 }, { 23, -10, -29 }, 1); box(m, h, { -23, 11, -31 }, { 23, 14, 12 }, 0); box(m, h, { -23, -28, -31 }, { 23, -27, 12 }, 1); box(m, h, { 21, -28, -31 }, { 23, 14, 12 }, 0); box(m, h, { -23, -28, -31 }, { -21, 14, 12 }, 0); box(m, h, { -23, -28, 11 }, { 23, 14, 12 }, 0); box(m, h, { -23, -28, -29 }, { 23, -17, -24 }, 1);
    box(m, g, { -21, -10, -30.2 }, { 21, 11, -30 }, 2); box(m, a, { -10.4, -13.4, -10.6 }, { -8.8, -6, -9 }, 3); box(m, s, { 8.8, -13.4, -10.6 }, { 10.4, -6, -9 }, 3); box(m, sc, { -5, -17, -23.9 }, { 5, -11, -23.4 }, 2); box(m, q, { 17.5, -0.6, -24.8 }, { 17.9, 1, -24.4 }, 3);
    for (int i = 0; i < 3; i++) { const double x = -12 - i * 2.2; const int l = part(m, ("lamp_" + std::to_string(i + 1)).c_str(), c, { x, -12, -24 }); box(m, l, { x - 0.7, -13.4, -24.4 }, { x + 0.7, -12, -23.4 }, 2); }
    AnimClip on; on.name = "cockpit_power_on"; on.length = 4; AnimTrack t; t.part = a; t.prop = 1; t.axis = 0; t.time = { 0.f, 4.f }; t.value = { 20.f, 0.f }; on.tracks.push_back(t); m.clips.push_back(on); m.update();
}

} // namespace mc
