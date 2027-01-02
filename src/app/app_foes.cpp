// app_foes.cpp : part of App (app.h) - mechs against each other (E1): the ones placed on a map, what a shot does to a mech (his own too), a
// mech going dark when he is too hot and starting again. What steers them and where they can be hit is worked out in src/game/mechfoe.cpp.
#include "app.h"

static const double kDeg = 180 / 3.14159265358979;

double App::MechBig(const MechDef& d, const MechRig& rig) { return std::max(0.4, rig.tall / 35.0) * d.scale / 4; }

// ---------------------------------------------------------------- the mechs on the map
bool App::FoeMake(const WorldObject& o, FoeMech& f) {   // the one this object stands for, where it stands
        const MechDef* d = mechBook.find(o.mech.mech); if (!d) return false; if (!MechReady(*d, f.rig, f.clips, f.key)) return false; f.def = *d; f.target = o.mech.target; f.at = o.pos; f.yaw = o.yaw; f.m = Mech{}; f.m.place(o.pos, (o.yaw - 180) / kDeg); f.m.load(f.def, mechBook); f.brain = MechBrain{}; f.brain.seed = o.id * 7919 + 13; f.brain.walkT = 2; f.settled = false; f.smokeT = 0; f.tick = 0; f.pic.ok = false; f.bodyOk = false; return true;
    }
void App::FoesClear() { for (auto& kv : foeMechs) for (auto& v : kv.second.voice) { if (v) StopVoice(v); v = nullptr; } foeMechs.clear(); foeLook = 0; foeLookT = 0; }
void App::FoesEditor() {   // not playing: they stand where they were put, as big as they will be
        bool any = false; for (WorldObject& o : objects) {
            if (o.kind != ObjKind::Mech) continue; any = true; const MechDef* d = mechBook.find(o.mech.mech); if (!d) continue; o.model = d->model; o.scale = d->scale; o.collide = Collide::None; FoeMech& f = foeMechs[o.id];
            std::string key = d->name + d->model; for (const MechSocket& s : d->sockets) key += s.gun + std::to_string(d->sizeOf(s.gun)); key += std::to_string(d->scale); if (f.pic.ok && f.shownAs == key && length(f.at - o.pos) < 1e-6 && f.yaw == o.yaw) continue;
            if (!FoeMake(o, f)) continue; f.shownAs = key; const Mech keep = f.m; f.m.step(f.def, f.rig, f.clips, mechBook, MechOrders{}, 1 / 60.0, [](V3 at, V3& v, bool& g) { g = true; v = { 0, 0, 0 }; return at; }, [&](double, double, double, double& y, V3& n) { y = keep.feet.y; n = { 0, 1, 0 }; return true; }); MechPose(f.m, f.def, f.rig, f.pic); }
        if (!foeMechs.empty()) for (auto it = foeMechs.begin(); it != foeMechs.end();) { bool there = false; if (any) for (const WorldObject& o : objects) there |= o.id == it->first && o.kind == ObjKind::Mech; it = there ? std::next(it) : foeMechs.erase(it); }
    }
V3 App::MechWalk(V3 at, V3& v, bool& g, const Mech* self, double k, double dt) {   // a mech walks: leaves and wood give way, walls and other mechs don't
        const double w = 1.9 * k; const V3 go{ v.x * dt * 2, 0, v.z * dt * 2 }; std::vector<Broke> out; destruct.smash(*world, { at.x - w + std::min(0.0, go.x), at.y + 0.1, at.z - w + std::min(0.0, go.z) }, { at.x + w + std::max(0.0, go.x), at.y + 8.4 * k, at.z + w + std::max(0.0, go.z) }, out); if (!out.empty()) { mechSmashed += (int)out.size(); MechBroke(out, at + V3{ 0, 4 * k, 0 }, 0.35f); }
        V3 to = world->moveBox(at, v, 1.25 * k, 8.2 * k, dt, g, 1.2 * k, 0.55);
        auto keep = [&](const Mech& other, double k2) { if (&other == self) return; V3 f = to; if (!mechApart(f, 2 * k, 8.2 * k, other.feet, 2 * k2, 8.2 * k2)) return; const double now = std::hypot(to.x - other.feet.x, to.z - other.feet.z), was = std::hypot(at.x - other.feet.x, at.z - other.feet.z); if (now < was) { to.x = at.x; to.z = at.z; } };
        if (self != &mech) keep(mech, MechK()); for (const auto& kv : foeMechs) keep(kv.second.m, MechBig(kv.second.def, kv.second.rig)); return to;
    }
bool App::MechGroundAt(double x, double z, double fromY, double k, double& y, V3& n) const { Hit q; if (world->solidAt((int)std::floor(x), (int)std::floor(fromY), (int)std::floor(z)) || !world->raycast(V3{ x, fromY, z }, V3{ 0, -1, 0 }, 12 * k, q)) return false; y = q.py; n = hitNormal(q); return true; }
V3 App::MechMiddle() const { return mech.feet + V3{ 0, 5.4 * MechK(), 0 }; }

void App::FoesStep(double dt) {
        foeMs = 0; const auto t0 = std::chrono::steady_clock::now(); foeIncoming = std::max(0.f, foeIncoming - (float)dt); foeLookT = std::max(0.f, foeLookT - (float)dt); mechHitT = std::max(0.f, mechHitT - (float)dt);
        for (const WorldObject& o : objects) {
            if (o.kind != ObjKind::Mech || Gone(o)) continue; auto it = foeMechs.find(o.id); if (it == foeMechs.end()) { FoeMech f; if (!FoeMake(o, f)) continue; it = foeMechs.emplace(o.id, std::move(f)).first; }
            FoeMech& f = it->second; Mech& m = f.m; const double k = MechBig(f.def, f.rig); f.tick++;
            if (!world->loaded((int)std::floor(m.feet.x), (int)std::floor(m.feet.y) - 1, (int)std::floor(m.feet.z))) { f.pic.ok = false; continue; }   // (nothing under him yet: he waits)
            const bool calm = !f.brain.engaged && m.onGround && (m.move == Mech::Idle || m.move == Mech::Off) && f.settled; const double away = length(m.feet - player.feet); const int every = calm && m.move == Mech::Idle ? (away > 120 ? 6 : 3) : 1; if (f.pic.ok && (f.tick + o.id) % every) continue; const double h = std::min(0.1, dt * every); f.bodyOk = false;
            // what he sees and wants
            MechSenses s; s.target = MechMiddle(); s.targetVel = mech.vel; s.targetUp = !mech.wreck && !play.dead(); const V3 eye = m.eyeAt(f.def, f.rig, m.feet.y); if (f.brain.engaged) { const V3 d = s.target - eye; const double l = length(d); Hit w; f.sees = l < 420 && !world->raycast(eye, d * (1 / std::max(1e-6, l)), std::max(0.0, l - 2 * MechK()), w); } else f.sees = false; s.sees = f.sees;
            const MechOrders ord = f.brain.think(m, f.def, mechBook, k, s, h);
            m.step(f.def, f.rig, f.clips, mechBook, ord, h, [&](V3 at, V3& v, bool& g) -> V3 { return MechWalk(at, v, g, &m, k, h); }, [&](double x, double z, double fromY, double& y, V3& n) -> bool { return MechGroundAt(x, z, fromY, k, y, n); }); f.settled |= m.onGround;
            if (m.move == Mech::Off && !m.wreck && m.canStart(f.def)) { f.coolT += (float)h; if (f.coolT > 0.8f) { f.coolT = 0; m.powerOn(0.3f); } } else f.coolT = 0;   // (he starts himself again)
            // what is heard and seen of him
            for (const std::string& e : m.events) {
                if (e == "step_l" || e == "step_r" || e == "land" || e == "land_hard") { const int ft = e == "step_l" ? 0 : e == "step_r" ? 1 : -1; if (!f.def.steps.empty()) { soundSeed = soundSeed * 1664525u + 1013904223u; PlayFar(f.def.steps[(soundSeed >> 12) % f.def.steps.size()], m.feet, 0.9f, 1, 150); } MechDustAt(m, f.def, f.rig, ft, ft < 0 ? 1.3f : 1.f, ft < 0); }
                if (e == "overheat") FoeDark(f);
                for (int i = 0; i < 2 && i < (int)f.def.sockets.size(); i++) { const std::string side = f.def.sockets[i].left ? "_l" : "_r"; const MechGun* g = mechBook.gun(f.def.sockets[i].gun); if (!g) continue; const V3 at = m.feet + V3{ 0, 6 * k, 0 };
                    if (e == "gun_fire" + side || e == "gun_both" + side) { if (g->heavy || g->cannon() || g->laser()) PlayFar(g->sndFire, at, 1, 1, 420); else { if (f.voice[i]) StopVoice(f.voice[i]); f.voice[i] = nullptr; const double l = length(at - player.eye()); const float v = 0.8f * (float)std::pow(std::max(0.0, 1 - l / 320), 1.5); if (v > 0.01f && !g->sndFire.empty()) { const V3 r = normalize(cross({ 0, 1, 0 }, player.forward())); soundPan = l > 1 ? (float)(dot(at - player.eye(), r) / l * 0.8) : 0; SoundUse u; u.file = g->sndFire; f.voice[i] = PlaySoundIn(SND_WEAPONS, u, v, nullptr, 0, true); soundPan = 0; } } }
                    if (e == "gun_stop" + side) { if (f.voice[i]) StopVoice(f.voice[i]); f.voice[i] = nullptr; PlayFar(g->sndDown, at, 0.8f, 1, 200); } } }
            for (const MechShot& q : m.shots) { const MeshModel* gm = MechGunModel(f.def.sockets[q.socket], *q.gun); V3 at, dir; if (gm && m.muzzle(f.def, f.rig, q.socket, *q.gun, *gm, at, dir, q.barrel)) { const V3 to = normalize(ord.aim - at); if (dot(to, dir) > std::cos(6 / kDeg)) dir = to; MechShoot(*q.gun, V3{ m.feet.x, at.y, m.feet.z }, at, dir, o.id); } }
            if (m.move == Mech::Off || m.whole(f.def, f.def.coreZone()) < 0.3f) { f.smokeT -= (float)h; if (f.smokeT <= 0) { f.smokeT = m.wreck ? 0.16f : 0.3f; MechSmoke(m.feet + V3{ 0, 7 * k, 0 }, k, m.wreck); } }
            MechPose(m, f.def, f.rig, f.pic);
        }
        if (paused) for (auto& kv : foeMechs) for (auto& v : kv.second.voice) { if (v) StopVoice(v); v = nullptr; }
        foeMs = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count();
    }
void App::MechSmoke(V3 at, double k, bool thick) {
        ParticleSettings p = particlePreset("Smoke"); p.rate = 0; p.burst = thick ? 3 : 2; p.burstEvery = 0; p.life = thick ? 3.6f : 2.2f; p.lifeVar = 0.8f; p.spread = 30; p.speed = 2.4f; p.speedVar = 0.8f; p.drag = 0.5f; p.gravity = 0.9f; p.size0 = (float)(1.1 * k); p.size1 = (float)((thick ? 4.4 : 2.8) * k); p.color0 = thick ? 0x2A2622 : 0xB8B4AE; p.color1 = thick ? 0x151413 : 0x8A8680; p.alpha0 = thick ? 1.f : 0.8f; p.alpha1 = 0; p.glow = 0.3f; p.additive = false; p.shape = PShape::Smoke; p.area = PArea::Sphere; p.areaSize = { 1.1 * k, 0.6 * k, 1.1 * k }; SpawnFx(p, at, { 0, 1, 0 });
    }
void App::FoeDark(FoeMech& f) { for (auto& v : f.voice) { if (v) StopVoice(v); v = nullptr; } MechSmoke(f.m.feet + V3{ 0, 7 * MechBig(f.def, f.rig), 0 }, MechBig(f.def, f.rig), false); }
void App::DrawFoes(int pass, V3 cam) { for (const auto& kv : foeMechs) MechDrawPicture(kv.second.pic, pass, cam, true); }

// ---------------------------------------------------------------- shots that meet a mech
const MechBody& App::FoeBody(FoeMech& f) {
        if (!f.bodyOk) { const MeshModel* g[2] = { nullptr, nullptr }; for (int s = 0; s < 2 && s < (int)f.def.sockets.size(); s++) if (const MechGun* q = mechBook.gun(f.def.sockets[s].gun)) g[s] = MechGunModel(f.def.sockets[s], *q); f.body.make(f.m, f.def, f.rig, mechBook, g); f.bodyOk = true; } return f.body;
    }
const MechBody& App::OwnBody() {
        if (!ownBodyOk) { const MeshModel* g[2] = { nullptr, nullptr }; for (int s = 0; s < 2 && s < (int)mechDef.sockets.size(); s++) if (const MechGun* q = mechBook.gun(mechDef.sockets[s].gun)) g[s] = MechGunModel(mechDef.sockets[s], *q); ownBody.make(mech, mechDef, mechRig, mechBook, g); ownBodyOk = true; } return ownBody;
    }
bool App::MechMeets(V3 from, V3 dir, double far1, uint32_t by, MechMet& h) {   // the first mech on that way (not the one that shoots)
        bool any = false; double best = far1, t; int z; V3 n; if (by != 0 && mechOn && OwnBody().ray(from, dir, best, t, z, &n)) { best = t; h = { 0, z, t, n }; any = true; }
        for (auto& kv : foeMechs) if (kv.first != by && kv.second.pic.ok && FoeBody(kv.second).ray(from, dir, best, t, z, &n)) { best = t; h = { kv.first, z, t, n }; any = true; } return any;
    }
void App::MechStruck(uint32_t who, int zone, float dmg, V3 at, V3 from, uint32_t by, bool big) {   // that part of that mech takes it (0: his own)
        if (dmg <= 0) return; if (by == 0 && who != 0) { mechHitT = 0.14f; foeLook = who; foeLookT = 4; }
        if (who == 0) {
            if (play.dead()) return; const Mech::Hurt h = mech.hurt(mechDef, zone, dmg); if (h.zone < 0) return; cabin.event(big ? "land" : "gun_l", false, false); play.hurtFlash = std::max(play.hurtFlash, big ? 0.3 : 0.1); if (!CockpitOn()) camShake = std::max(camShake, (big ? 0.35f : 0.05f) * mechDef.shake);
            if (h.now > h.was || h.dead) { const bool core = h.zone == mechDef.coreZone(); std::string arm; for (size_t s = 0; s < mechDef.sockets.size(); s++) if (mechDef.sockets[s].kind == "arm" && mechDef.armZone(s) == h.zone) arm = mechDef.sockets[s].left ? "left_arm" : "right_arm";
                if (h.dead) {} else if (!arm.empty() && h.now != 2) MechSay({ arm, h.now == 3 ? "destroyed" : "damaged" }); else if (core && h.now == 1) MechSay({ "center_torso", "damaged" }); else if (core && h.now == 2) MechSay({ "hull_critical" }); if (h.now == 3) MechBoom(at, 0.5f); }
            if (h.dead) { MechBoom(MechMiddle(), 1.6f); MechDark(true); play.health = 0; play.cause = "destroyed"; } return; }
        auto it = foeMechs.find(who); if (it == foeMechs.end()) return; FoeMech& f = it->second; if (!f.target && !f.m.wreck && by == 0) f.brain.engage(from); const Mech::Hurt h = f.m.hurt(f.def, zone, dmg); if (h.zone < 0) return; if (h.now == 3 && h.was < 3 && !h.dead) { MechBoom(at, 0.6f); }
        if (h.dead) { FoeDark(f); MechBoom(f.m.feet + V3{ 0, 5.5 * MechBig(f.def, f.rig), 0 }, 2.f); f.brain.engaged = false; LogI("Mech " + f.def.name + " on the map is destroyed"); }
    }
void App::MechBoom(V3 at, float much) {   // a part of a mech, or all of him, blows up (it digs no hole)
        mechFlash.push_back({ at, 0.16f, 30.f * much + 10, 10.f }); ParticleSettings p = particlePreset("Smoke"); p.rate = 0; p.burst = (int)(26 * much); p.burstEvery = 0; p.life = 3.2f; p.lifeVar = 1; p.spread = 180; p.speed = 5 * much; p.speedVar = 2; p.drag = 2; p.gravity = 0.5f; p.size0 = 1.6f * much; p.size1 = 5 * much; p.color0 = 0x3A342E; p.color1 = 0x181614; p.alpha0 = 1; p.alpha1 = 0; p.glow = 0.3f; p.additive = false; p.shape = PShape::Smoke; p.area = PArea::Sphere; p.areaSize = { 1.2 * much, 1.2 * much, 1.2 * much }; SpawnFx(p, at, { 0, 1, 0 });
        p = particlePreset("Fire"); p.rate = 0; p.burst = (int)(24 * much); p.burstEvery = 0; p.life = 0.4f; p.lifeVar = 0.2f; p.spread = 180; p.speed = 9 * much; p.speedVar = 4; p.drag = 3; p.gravity = 0; p.size0 = 2.2f * much; p.size1 = 0.5f; p.color0 = 0xFFE6B0; p.color1 = 0xFF5A10; p.glow = 5; p.light = false; p.area = PArea::Sphere; p.areaSize = { 0.8 * much, 0.8 * much, 0.8 * much }; SpawnFx(p, at, { 0, 1, 0 });
        p = particlePreset("Sparks"); p.rate = 0; p.burst = (int)(60 * much); p.burstEvery = 0; p.life = 1.4f; p.speed = 17; p.speedVar = 8; p.spread = 180; p.size0 = 0.2f; p.size1 = 0.05f; SpawnFx(p, at, { 0, 1, 0 }); if (const std::string s = MechBurstSound(); !s.empty()) PlayFar(s, at, 0.7f + 0.3f * much, much > 1 ? 0.75f : 1.15f, 420);
        if (const double l = length(at - player.feet); !CockpitOn()) camShake = std::max(camShake, (float)std::clamp(0.35 * much - l / 200, 0.0, 0.6) * mechDef.shake);
    }
void App::MechSplash(const MechGun& g, V3 on, uint32_t by, uint32_t direct, V3 from) {   // a shell went off near mechs: what is close to it takes some (not the one it hit itself: he had all of it)
        if (g.splash <= 0) return; auto near1 = [&](uint32_t who, const MechBody& b, size_t zones) { if (length(on - b.mid) > b.round + g.splash) return; const std::vector<double> d = b.near1(on, zones); for (size_t z = 0; z < d.size(); z++) if (d[z] < g.splash) MechStruck(who, (int)z, g.damage * 0.5f * (float)(1 - d[z] / g.splash), on, from, by, true); };
        if (direct != 0 && mechOn) near1(0, MechBody(OwnBody()), mechDef.zones.size()); std::vector<uint32_t> all; for (const auto& kv : foeMechs) all.push_back(kv.first); for (uint32_t w : all) if (w != direct) { FoeMech& f = foeMechs[w]; if (f.pic.ok) near1(w, MechBody(FoeBody(f)), f.def.zones.size()); }
    }

// one shot of anybody's gun (by: 0 - his own, else the object's number). mid: inside the one who shoots, as high as the muzzle
void App::MechShoot(const MechGun& g, V3 mid, V3 at, V3 dir, uint32_t by) {
        const bool own = by == 0; if (!g.sndShot.empty()) { int& l = shotLast[g.name]; l = mechNext(g.sndShot.size(), shotLast.size() && l > 0 ? l - 1 : -1, soundSeed) + 1; const std::string& f = g.sndShot[std::clamp(l - 1, 0, (int)g.sndShot.size() - 1)]; if (own) { SoundUse u; u.file = f; u.pitchVar = 0.02f; PlaySoundIn(SND_WEAPONS, u, 0.55f); } else PlayFar(f, at, 0.7f, 1, 320); }   // (every shot its own sound, over the last ones)
        auto rnd = [&]() { mechSeed = mechSeed * 1664525u + 1013904223u; return (double)(mechSeed >> 8) / 8388608.0 - 1; }; const double sp = g.spread / kDeg; dir = normalize(dir + V3{ rnd() * sp, rnd() * sp, rnd() * sp });
        { const V3 way = at - mid; Hit in; if (length(way) > 0.1 && world->raycast(mid, normalize(way), length(way), in)) { at = V3{ in.px, in.py, in.pz } - normalize(way) * 0.1; } }   // (the barrel stuck through a wall: the shot stops at it)
        if (g.speed > 0) {
            MechShell s; s.gun = g.name; s.at = at; s.dir = dir; s.speed = g.speed; s.range = g.range; s.by = by; s.from = mid; if (mechShells.size() < 60) mechShells.push_back(s); if (!own && foeIncoming <= 0) { foeIncoming = 30; MechSay({ "incoming" }); }
            mechFlash.push_back({ at + dir, 0.08f, 20.f, 7.f }); ParticleSettings f = particlePreset("Fire"); f.rate = 0; f.burst = 12; f.burstEvery = 0; f.life = 0.12f; f.lifeVar = 0.04f; f.speed = 16; f.spread = 22; f.gravity = 0; f.size0 = 0.9f; f.size1 = 0.25f; f.glow = 5; f.light = false; f.color0 = 0xFFE6B0; f.color1 = 0xFF6A18; SpawnFx(f, at, dir); f = particlePreset("Landing dust"); f.rate = 0; f.burst = 9; f.burstEvery = 0; f.life = 1.1f; f.speed = 6; f.spread = 30; f.drag = 3; f.size0 = 0.8f; f.size1 = 2.4f; f.alpha0 = 0.85f; f.gravity = 0.4f; f.color0 = 0x8A847C; f.color1 = 0x4A4744; f.areaSize = { 0.3, 0.3, 0.3 }; SpawnFx(f, at, dir);
            if (own) { if (!CockpitOn()) camShake = std::max(camShake, 0.22f * mechDef.shake); cabinFlash = 1.f; } return; }
        Hit w; double far1 = g.range; bool hit = world->raycast(at, dir, far1, w); if (hit) far1 = w.t; MechMet met; const bool struck = MechMeets(at, dir, far1, by, met); if (struck) { far1 = met.t; hit = false; }
        MechTracer t; t.from = at; t.dir = dir; t.len = far1; t.heavy = g.heavy; t.beam = g.beam; t.color = g.beamColor; if (g.tracer || g.laser()) mechTracers.push_back(t); if (mechTracers.size() > 200) mechTracers.erase(mechTracers.begin());
        const V3 on = at + dir * far1; const V3 lc{ ((g.beamColor >> 16) & 255) / 255.0, ((g.beamColor >> 8) & 255) / 255.0, (g.beamColor & 255) / 255.0 };
        MechGlow gl{ at + dir * 0.6, g.laser() ? g.beam : 0.05f, g.heavy ? 14.f : 8.f, g.heavy ? 5.f : 2.2f }; if (g.laser()) gl.tint = lc; mechFlash.push_back(gl);
        if (!g.laser()) { ParticleSettings p = particlePreset("Sparks"); p.rate = 0; p.burst = g.heavy ? 26 : 4; p.life = 0.12f; p.speed = 14; p.spread = 16; p.size0 = 0.22f; p.size1 = 0.05f; p.color0 = 0xFFE2A0; p.color1 = 0xFF7A20; SpawnFx(p, at, dir); }
        if (struck) { ParticleSettings p = particlePreset("Sparks"); p.rate = 0; p.burst = g.heavy || g.laser() ? 30 : 7; p.life = 0.35f; p.speed = 9; p.speedVar = 4; p.spread = 70; p.size0 = 0.2f; p.size1 = 0.05f; p.color0 = 0xFFF0C8; p.color1 = 0xFF7A20; SpawnFx(p, on + met.n * 0.1, met.n); MechStruck(met.who, met.zone, g.damage, on, mid, by, g.heavy); }
        if (hit) { const V3 n = hitNormal(w); if (own) mechHits++;
            if (!g.laser()) { ParticleSettings p = particlePreset("Impact"); p.rate = 0; p.burst = g.heavy ? 60 : 9; p.speed = g.heavy ? 9.f : 5.f; p.size0 = g.heavy ? 0.5f : 0.2f; p.size1 = 0.05f; p.life = g.heavy ? 0.9f : 0.45f; p.color0 = 0xC8BCA8; p.color1 = 0x605850; SpawnFx(p, on + n * 0.08, n); }
            std::vector<Broke> out; destruct.hit(*world, on, { w.x, w.y, w.z }, g.blocks > 0 ? g.blocks : g.damage, g.splash, out); MechBroke(out, on - n * 1.5, 0.45f); if (g.heavy) mechFlash.push_back({ on + n * 0.5, 0.08f, 12.f, 4.f }); }
        if (g.laser() && (hit || struck)) {   // where it burns: a spot that glows on and cools, a little smoke, a few sparks
            const V3 n = struck ? met.n : hitNormal(w); MechGlow b{ on + n * 0.4, 0.22f, 9.f, 2.6f }; b.tint = { 1, 0.5, 0.18 }; mechFlash.push_back(b); ParticleSettings p = particlePreset("Fire"); p.rate = 0; p.burstEvery = 0; p.light = false; p.gravity = 0; p.drag = 0; if (hit) { p.burst = 5; p.life = 2.6f; p.lifeVar = 0.6f; p.speed = 0; p.speedVar = 0; p.spread = 0; p.size0 = 0.55f; p.size1 = 0.3f; p.glow = 3.5f; p.color0 = 0xFFB060; p.color1 = 0x801800; p.area = PArea::Sphere; p.areaSize = { 0.1, 0.1, 0.1 }; SpawnFx(p, on + n * 0.06, n); }
            p = particlePreset("Sparks"); p.rate = 0; p.burst = 10; p.burstEvery = 0; p.life = 0.5f; p.speed = 6; p.spread = 60; p.size0 = 0.14f; p.size1 = 0.04f; SpawnFx(p, on + n * 0.1, n); p = particlePreset("Smoke"); p.rate = 0; p.burst = 3; p.burstEvery = 0; p.life = 1.3f; p.speed = 1.2f; p.spread = 30; p.gravity = 0.5f; p.size0 = 0.3f; p.size1 = 1.1f; p.alpha0 = 0.7f; p.alpha1 = 0; p.color0 = 0xB0ACA6; p.color1 = 0x807C76; p.additive = false; p.shape = PShape::Smoke; SpawnFx(p, on + n * 0.15, n); }
        if (own) { if (g.heavy && !CockpitOn()) camShake = std::max(camShake, 0.25f); cabinFlash = g.heavy ? 1.f : g.laser() ? cabinFlash : std::max(cabinFlash, 0.35f); }
    }

// ---------------------------------------------------------------- too hot, or destroyed: everything goes dark, until he is started again
void App::MechDark(bool wreck) {
        mech.shutDown(); mechOff = 0; mechBoot = -1; cabinLights.event("lamps_red"); cabinLights.event("light_off"); cabinLights.event("screen_heat_off"); cabinLights.event("screen_mech_off"); cabinLights.event("screen_weapons_off"); MechQuiet(); for (const char* n : { "screen_heat_off", "mech_power_off" }) CockpitEvent(n, true);
        sayNext.clear(); sayWait = 0.15f; if (!wreck) MechSay({ "shutdown" }); MechSmoke(mech.feet + V3{ 0, 7.4 * MechK(), 0 }, MechK(), false); LogI(wreck ? "The mech is destroyed" : "The mech is too hot and goes dark");
    }
void App::MechDarkStep(double dt) {   // he is dark: the pilot puts his levers back; cool enough, the button starts him
        if (mechOff < 0) return; const bool pressed = Playing() && !menuOn && (Down('E') || Down(VK_RETURN) || pad.down(PadButton::West)), edge = pressed && !mechStartHeld; mechStartHeld = pressed; const float was = mechOff; mechOff += (float)dt; MechSayStep(dt);
        if (const CockpitClip* q = cabinClips.find("cockpit_power_off")) for (const auto& e : q->events) if (e.first >= was && e.first < mechOff && (e.second == "lever" || e.second == "key" || e.second == "wheel")) CockpitEvent(e.second, mechCockpit);
        if (mech.wreck) return; const bool ready = mech.canStart(mechDef) && mechOff >= 1.2f; if (ready && !mechOffReady) { mechOffReady = true; cabinLights.event("lamps_amber"); CockpitEvent("lamps_amber", true); }
        if (edge || (demoDrive && mechDemoStart)) { if (ready) { mechOff = -1; mechOffReady = false; MechBootStart(true); } else { SoundUse u; u.file = "cockpit/UI-DENY 002.wav"; if (vfsExists(SoundsDir() + "/" + u.file)) PlaySoundIn(SND_MENUS, u, 0.7f); mechDenyT = 0.5f; } }
        mechDenyT = std::max(0.f, mechDenyT - (float)dt);
    }

// ---------------------------------------------------------------- over the picture
void App::MechFoeHud(ImDrawList* dl) {
        const float ui = settings.uiScale, cx = vx + rw * 0.5f, cy = vy + rh * 0.5f; ImFont* font = ImGui::GetFont(); auto text = [&](float x, float y, float size, ImU32 c, const char* t) { const float w = font->CalcTextSizeA(size, 9999, 0, t).x; dl->AddText(font, size, ImVec2(x - w / 2 + 1.5f * ui, y + 1.5f * ui), IM_COL32(0, 0, 0, 190), t); dl->AddText(font, size, ImVec2(x - w / 2, y), c, t); };
        if (mechOff >= 0 && !mech.wreck && !play.dead()) {   // dark: how hot he still is, and the button
            const float part = mechDef.heatMax > 0 ? mech.heat / mechDef.heatMax : 0; const bool ready = mech.canStart(mechDef) && mechOff >= 1.2f; char b[96]; const float y = vy + rh * 0.34f; text(cx, y, 30 * ui, mechDenyT > 0 ? IM_COL32(255, 70, 50, 255) : IM_COL32(255, 176, 60, 240), ready ? "Cool enough" : "Too hot: everything is off"); snprintf(b, sizeof b, ready ? (pad.connected ? "X / E: start him up" : "E: start him up") : "Cooling down  %d %%", (int)std::lround(part * 100)); const float k = ready ? 0.65f + 0.35f * std::sin((float)mechScreenT * 6) : 1; text(cx, y + 38 * ui, 21 * ui, IM_COL32(200, 255, 220, (int)(240 * k)), b);
            const float W = 240 * ui, h = 6 * ui, x0 = cx - W / 2, y0 = y + 70 * ui; dl->AddRectFilled(ImVec2(x0 - 2, y0 - 2), ImVec2(x0 + W + 2, y0 + h + 2), IM_COL32(0, 0, 0, 150)); dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + W * std::clamp(part, 0.f, 1.f), y0 + h), ready ? IM_COL32(170, 255, 200, 230) : IM_COL32(255, 120, 50, 230)); const float xm = x0 + W * Mech::kStartAt; dl->AddLine(ImVec2(xm, y0 - 5 * ui), ImVec2(xm, y0 + h + 5 * ui), IM_COL32(255, 255, 255, 200), 1.5f * ui); return; }
        if (mechHitT > 0 && !mechFree) { const int a = (int)(255 * std::min(1.f, mechHitT / 0.1f)); for (int i = 0; i < 4; i++) { const float dx = i & 1 ? 1.f : -1.f, dy = i & 2 ? 1.f : -1.f; dl->AddLine(ImVec2(cx + dx * 9 * ui, cy + dy * 9 * ui), ImVec2(cx + dx * 16 * ui, cy + dy * 16 * ui), IM_COL32(255, 235, 200, a), 2.2f * ui); } }
        // the one he shot at or looks at: his name, how whole he is, and which parts are going
        { const V3 look = normalize(mechAim - mechEye); MechMet m; if (!mechFree && MechMeets(mechEye, look, std::min(400.0, length(mechAim - mechEye) + 3), 0, m) && m.who) { foeLook = m.who; foeLookT = std::max(foeLookT, 1.2f); } }
        auto it = foeMechs.find(foeLook); if (foeLookT <= 0 || it == foeMechs.end()) return; const FoeMech& f = it->second; const int al = (int)(235 * std::min(1.f, foeLookT)); const float W = 300 * ui, h = 7 * ui, y = vy + (mechHintT > 0 ? 92 : 66) * ui, x0 = cx - W / 2; auto tone = [&](float k) { return k <= 0 ? IM_COL32(90, 90, 90, al) : k < 0.3f ? IM_COL32(255, 80, 60, al) : k < 0.7f ? IM_COL32(255, 190, 90, al) : IM_COL32(190, 255, 215, al); };
        char b[96]; snprintf(b, sizeof b, "%s   %.0f m", f.def.name.c_str(), length(f.m.feet - mech.feet)); text(cx, y - 27 * ui, 19 * ui, IM_COL32(225, 255, 236, al), b); const float core = f.m.whole(f.def, f.def.coreZone()); dl->AddRectFilled(ImVec2(x0 - 2, y - 2), ImVec2(x0 + W + 2, y + h + 2), IM_COL32(0, 0, 0, al * 6 / 10)); dl->AddRectFilled(ImVec2(x0, y), ImVec2(x0 + W * core, y + h), tone(core));
        float x = x0; const float gap = 6 * ui, w = (W - gap * 3) / 4; for (int z : { f.def.armZone(0), f.def.legZone(0), f.def.legZone(1), f.def.armZone(1) }) { const float k = f.m.whole(f.def, z); dl->AddRectFilled(ImVec2(x - 1, y + 13 * ui), ImVec2(x + w + 1, y + 18 * ui), IM_COL32(0, 0, 0, al * 6 / 10)); dl->AddRectFilled(ImVec2(x, y + 14 * ui), ImVec2(x + w * k, y + 17 * ui), tone(k)); x += w + gap; }
        if (f.m.wreck || f.m.move == Mech::Off) text(cx, y + 24 * ui, 17 * ui, IM_COL32(255, 190, 90, al), f.m.wreck ? "Destroyed" : "Overheated");
    }

// ---------------------------------------------------------------- the editor
void App::PlaceMech(const std::string& name) {
        const MechDef* d = mechBook.find(name); if (!d || !meshModels.count(d->model)) { Toast("Pick his model first"); return; } StartPlacing(d->model); placingMech = name; placeScale = (float)d->scale; Toast("Placing " + name + ": click to put him down, R turns him, right click stops");
    }
void App::MechInspector(WorldObject& o) {
        ImGui::SeparatorText("Mech"); Prop("Which one"); if (ImGui::BeginCombo("##mk", o.mech.mech.empty() ? "(none)" : o.mech.mech.c_str())) { for (const MechDef& d : mechBook.mechs) if (ImGui::Selectable(d.name.c_str(), d.name == o.mech.mech)) { o.mech.mech = d.name; o.model = d.model; o.scale = d.scale; } ImGui::EndCombo(); }
        Prop("Only a target"); ImGui::Checkbox("##mt", &o.mech.target); if (ImGui::IsItemHovered()) ImGui::SetTooltip("On: he only stands there. Off: he fights back once he is hit"); Hint("He stands calm until you hit him. His guns, paint and health are the ones in the Mech editor."); if (ImGui::Button("Open the Mech editor")) { mechWin = true; for (int i = 0; i < (int)mechBook.mechs.size(); i++) if (mechBook.mechs[i].name == o.mech.mech) { edSel = i; edFor.clear(); } }
    }

// ---------------------------------------------------------------- the quick look: a second mech on the map, hit, fighting back, too hot, destroyed (called from MechSelfTest: the plain-box mech, on its floor)
std::string App::FoesSelfTest(int& n, int bx, int by, int bz) {
        std::string bad; const size_t n0 = objects.size(); const MechBook keep = mechBook; MechGun& g = mechBook.guns[0]; const float flash0 = settings.screenShake; settings.screenShake = 0;
        auto go = [&](double s) { for (int k = 0; k < (int)(s * 60); k++) UpdateGame(1 / 60.0); };
        auto shot = [&](const char* name) { for (int k = 0; k < 6; k++) { RenderWorld(backRTV.Get()); if (k == 5) { ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::NewFrame(); MechHud(ImGui::GetForegroundDrawList()); ImGui::Render(); ctx->OMSetRenderTargets(1, backRTV.GetAddressOf(), nullptr); ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData()); char p[256]; snprintf(p, sizeof p, "%s/%02d_%s.png", shotDir.c_str(), ++n, name); SaveShot(std::string(p)); Log(p); } swap->Present(0, 0); retired.clear(); } };
        for (MechZone& z : mechBook.mechs[0].zones) z.hp *= 4; mechBook.mechs[0].paint[0] = 0; g.damage = 5; g.range = 300; g.rpm = 600; g.spinUp = 0.2f; g.heat = 0; mechDef = mechBook.mechs[0]; mechFor.clear();
        WorldObject o; o.id = nextObjId++; o.kind = ObjKind::Mech; o.name = "Tester M"; o.mech.mech = mechBook.mechs[0].name; o.model = mechBook.mechs[0].model; o.scale = mechBook.mechs[0].scale; o.collide = Collide::None; o.pos = { bx + 0.5, by + 2.0, bz + 21.5 }; o.yaw = 0; objects.push_back(o); RebuildSolids();
        player.feet = { bx + 0.5, by + 1.0, bz - 5.5 }; player.vel = { 0, 0, 0 }; player.yaw = 0; player.pitch = -0.02; mechOn = false; mechCockpit = false; heroCamDist = 4; mechDemoFire = false; go(2); FoeMech* f = foeMechs.count(o.id) ? &foeMechs[o.id] : nullptr;
        if (!f || !f->pic.ok) bad += " no other mech on the map"; else {
            const float own0 = mech.hp.empty() ? 0 : mech.hp[mechDef.coreZone()]; go(1.5); const bool calm = !f->brain.engaged && f->m.rounds[0] == 0 && mech.hp[mechDef.coreZone()] == own0; if (!calm) bad += " he isn't calm before he is hit"; if (std::fabs(f->m.feet.y - (by + 2.0)) > 0.2) bad += " he doesn't stand on the ground"; shot("foe_calm");
            mechDemoFire = true; go(0.8); mechDemoFire = false; float lost = 0; for (size_t z = 0; z < f->m.hp.size(); z++) lost += f->def.zones[z].hp - f->m.hp[z]; if (lost < 10) bad += " my shots don't hurt him"; if (!f->brain.engaged) bad += " he doesn't notice"; go(3.5); shot("foe_fights"); go(2); float mine = 0; for (size_t z = 0; z < mech.hp.size(); z++) mine += mechDef.zones[z].hp - mech.hp[z]; const int fired = f->m.rounds[0] + f->m.rounds[1]; if (fired < 5 || mine < 5) bad += " he doesn't shoot back";
            const double apart = std::hypot(f->m.feet.x - mech.feet.x, f->m.feet.z - mech.feet.z); mechCockpit = true; go(0.3); shot("foe_from_cockpit"); mechCockpit = false; Log("mechs: he lost " + std::to_string(lost) + " to my shots, then fired " + std::to_string(fired) + " and took " + std::to_string(mine) + " from me, " + std::to_string(apart) + " blocks away, his frame " + std::to_string(foeMs) + " ms");
            // his own heat: dark, a button, and up again
            f->brain.engaged = false; f->target = true; mech.hp.clear(); for (const MechZone& z : mechDef.zones) mech.hp.push_back(z.hp); mech.heat = mechDef.heatMax + 1; go(0.2); const bool off = mech.move == Mech::Off && mechOff >= 0; go(0.8); shot("mech_overheated"); mechCockpit = true; go(0.2); shot("mech_overheated_cockpit"); mechCockpit = false; mechDemoStart = true; go(12); mechDemoStart = false; for (int k = 0; k < 600 && (mechBoot >= 0 || mech.move == Mech::Boot); k++) UpdateGame(1 / 60.0); const bool up = mechOff < 0 && mech.move != Mech::Off && mech.move != Mech::Boot; if (!off || !up) bad += " overheating and starting again";
            // a laser, and a smaller gun
            { MechGun& q = mechBook.guns[0]; q.beam = 0.5f; q.beamColor = 0x58e8d0; q.rpm = 100; q.spinUp = 0; q.tracer = false; mechBook.mechs[0].gunSize[q.name] = 0.6f; mechDef = mechBook.mechs[0]; mechCockpit = false; player.yaw = 0.25; go(0.6); mechDemoFire = true; for (int k = 0; k < 60 && mech.shots.empty(); k++) UpdateGame(1 / 60.0); UpdateGame(1 / 60.0); shot("mech_laser"); mechDemoFire = false; go(1); shot("mech_laser_spot"); player.yaw = 0; }
            f->target = false; MechStruck(o.id, f->def.coreZone(), 1e6f, f->m.feet + V3{ 0, 6, 0 }, mech.feet, 0, true); go(0.15); shot("foe_destroyed"); go(2.5); shot("foe_wreck"); if (!f->m.wreck || f->m.rounds[0] + f->m.rounds[1] > fired + 400) bad += " he can't be destroyed"; }
        objects.resize(n0); FoesClear(); RebuildSolids(); mechBook = keep; mechDef = mechBook.mechs[0]; mechFor.clear(); settings.screenShake = flash0; mechOff = -1; fx.clear(); mechTracers.clear(); Log(std::string("mechs on the map: ") + (bad.empty() ? "fine" : "FAILED:" + bad)); return bad;
    }
