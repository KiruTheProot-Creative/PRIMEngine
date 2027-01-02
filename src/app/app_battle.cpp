// app_battle.cpp : part of App (app.h) - what a mech does to the world (E1): shells that fly and burst, blocks shot to pieces, dust under his
// feet; and what his cockpit's screens show. What breaks is worked out in src/game/destruct.cpp, the screens' pictures in src/game/screens.cpp.
#include "app.h"

double App::MechK() const { return std::max(0.4, mechRig.tall / 35.0) * mechDef.scale / 4; }   // how big he is: 1 - the first one (35 pixels) at size 4

uint32_t App::BlockRgb(BlockId v) { v = typeOf(v); if (v == AIR || !reg.has(v)) return 0x8A8478; const uint32_t c = TexAverage(reg.get(v).tex[F_PY]); return c ? (c & 255) << 16 | (c & 0xFF00) | (c >> 16 & 255) : 0x8A8478; }
static uint32_t Mixed(uint32_t a, uint32_t b, float k) { uint32_t o = 0; for (int s = 0; s < 24; s += 8) o |= (uint32_t)((a >> s & 255) * (1 - k) + (b >> s & 255) * k) << s; return o; }

// a sound out there, heard from far away too (the plain ones are silent after 40 blocks): quieter, duller... and from its side
void App::PlayFar(const std::string& file, V3 at, float vol, float pitch, double reach) {
        if (file.empty()) return; const V3 d = at - player.eye(); const double l = length(d); const float v = vol * (float)std::pow(std::max(0.0, 1 - l / reach), 1.5); if (v < 0.01f) return;
        const V3 r = normalize(cross({ 0, 1, 0 }, player.forward())); SoundUse u; u.file = file; u.pitch = pitch; u.pitchVar = 0.07f; soundPan = l > 1 ? (float)(dot(d, r) / l * 0.8) : 0; PlaySoundIn(SND_WEAPONS, u, v); soundPan = 0;
    }

// ---------------------------------------------------------------- dust under his feet
void App::MechDustAt(const Mech& a, const MechDef& d, const MechRig& rig, int foot, float much, bool ring) {
        V3 at = a.feet; if (foot >= 0) { const auto& so = rig.sole[foot]; if (so.empty()) return; V3 mid{ 0, 0, 0 }; for (const V3& p : so) mid = mid + p; at = a.point(d, rig, rig.foot[foot], mid * (1.0 / so.size())); }
        const float k = (float)MechBig(d, rig) * (0.75f + 0.25f * much); Hit h; if (!world->raycast(at + V3{ 0, 1.5, 0 }, V3{ 0, -1, 0 }, 4, h)) return; const V3 on{ h.px, h.py + 0.1, h.pz };
        if (world->liquidAt(on + V3{ 0, 0.2, 0 }) == 1) { double top = on.y; for (int i = 0; i < 24 && world->liquidAt({ on.x, top + 0.5, on.z }) == 1; i++) top += 0.5; if (top - on.y > 8 * k) return;   // (wading: a splash where the water ends)
            ParticleSettings p = particlePreset("Waterfall spray"); p.rate = 0; p.burst = (int)(26 * much); p.burstEvery = 0; p.dir = { 0, 1, 0 }; p.spread = 50; p.speed = 5 * k; p.speedVar = 2; p.gravity = -12; p.life = 0.9f; p.size0 = 0.3f * k; p.size1 = 0.7f * k; p.area = PArea::Disc; p.areaSize = { 0.9 * k, 0, 0.9 * k }; SpawnFx(p, { on.x, top + 0.2, on.z }, { 0, 1, 0 }); return; }
        const BlockId id = world->get(h.x, h.y, h.z); const bool metal = reg.has(typeOf(id)) && Lower(reg.get(typeOf(id)).surface).find("metal") != std::string::npos; const uint32_t c = BlockRgb(id);
        ParticleSettings p = particlePreset("Landing dust"); p.rate = 0; p.burst = std::max(2, (int)((ring ? 60 : 20) * much * (metal ? 0.25f : 1))); p.burstEvery = 0; p.life = ring ? 1.7f : 1.25f; p.lifeVar = 0.4f; p.spread = 84; p.speed = (ring ? 5.5f : 2.6f) * k; p.speedVar = p.speed * 0.4f; p.drag = 2.4f; p.gravity = 0.15f;
        p.size0 = 0.8f * k; p.size1 = (ring ? 3.1f : 2.3f) * k; p.alpha0 = metal ? 0.45f : 1.f; p.color0 = Mixed(c, 0xD8D0C4, 0.35f); p.color1 = Mixed(c, 0x9A948A, 0.4f); p.areaSize = { (ring ? 1.6 : 0.8) * k, 0, (ring ? 1.6 : 0.8) * k }; SpawnFx(p, on + V3{ 0, 0.3 * k, 0 }, { 0, 1, 0 });   // (a puff is thin at its rim: full strength reads as light dust)
        if (metal) return; ParticleSettings q = particlePreset("Impact"); q.rate = 0; q.burst = (int)((ring ? 26 : 7) * much); q.life = 0.8f; q.speed = 3.4f * k; q.speedVar = 1.5f; q.spread = 65; q.gravity = -15; q.shape = PShape::Pixel; q.glow = 0.3f; q.additive = false; q.size0 = 0.15f * k; q.size1 = 0.08f * k; q.color0 = c; q.color1 = Mixed(c, 0, 0.3f); q.area = PArea::Disc; q.areaSize = { 0.9 * k, 0, 0.9 * k }; SpawnFx(q, on, { 0, 1, 0 });
    }

// ---------------------------------------------------------------- blocks that break
void App::MechBroke(const std::vector<Broke>& b, V3 at, float force) {   // they are out of the world already: they come back when play ends; what flies off them
        if (b.empty()) return; for (const Broke& q : b) broken.push_back({ q.at.x, q.at.y, q.at.z, q.was });
        const size_t every = (b.size() + 6) / 7; for (size_t i = 0; i < b.size(); i += every) {
            const V3 c{ b[i].at.x + 0.5, b[i].at.y + 0.5, b[i].at.z + 0.5 }; const uint32_t col = BlockRgb(b[i].was); const bool soft = reg.has(typeOf(b[i].was)) && reg.get(typeOf(b[i].was)).flimsy; V3 way = b[i].fell ? V3{ 0, -1, 0 } : c - at; way = length(way) > 0.2 ? normalize(way + V3{ 0, b[i].fell ? 0.0 : 0.6, 0 }) : V3{ 0, 1, 0 };
            ParticleSettings p = particlePreset("Impact"); p.rate = 0; p.burst = (int)std::min<size_t>(18, 6 + every * 2); p.area = PArea::Box; p.areaSize = { 0.5, 0.5, 0.5 }; p.shape = PShape::Pixel; p.additive = false; p.glow = 0.3f; p.spread = b[i].fell ? 40.f : 70.f; p.speed = b[i].fell ? 2.f : 3 + 5 * force; p.speedVar = p.speed * 0.5f; p.gravity = soft ? -7.f : -20.f; p.drag = soft ? 1.6f : 0.25f;
            p.life = soft ? 1.5f : 1.8f; p.lifeVar = 0.5f; p.size0 = soft ? 0.22f : 0.34f; p.size1 = soft ? 0.14f : 0.2f; p.alpha0 = 1; p.alpha1 = 0.6f; p.color0 = col; p.color1 = Mixed(col, 0, 0.35f); p.collide = true; p.bounce = true; SpawnFx(p, c, way);
            if (!soft && i < every * 3) { ParticleSettings d = particlePreset("Landing dust"); d.rate = 0; d.burst = 7; d.burstEvery = 0; d.spread = 180; d.speed = 1.5f + 2 * force; d.drag = 2; d.life = 1.6f; d.size0 = 0.9f; d.size1 = 2.7f; d.alpha0 = 0.9f; d.gravity = -0.3f; d.color0 = Mixed(col, 0xD8D0C4, 0.3f); d.color1 = Mixed(col, 0x8A8478, 0.4f); d.area = PArea::Box; d.areaSize = { 0.6, 0.6, 0.6 }; SpawnFx(d, c, { 0, 1, 0 }); } }
        if (crumbleT <= 0 && !playerSounds.crumble.empty()) { crumbleT = 0.11f; const V3 c{ b[0].at.x + 0.5, b[0].at.y + 0.5, b[0].at.z + 0.5 }; if (const SoundUse* u = playerSounds.crumble.pick(soundSeed)) PlayFar(u->file, c, u->volume * std::min(1.3f, 0.7f + b.size() * 0.05f), u->pitch, 110); }
    }
void App::DestructStep(double dt) {   // what the holes cut loose comes down, a few blocks a frame
        crumbleT -= (float)dt; destructT += (float)dt; if (destruct.check.empty() && destruct.falling.empty()) return; const auto t0 = std::chrono::steady_clock::now();
        bool there = true; if (destructT > 0.07f) { int left = 3; I3 last{ INT_MIN, 0, 0 }; for (const I3& q : destruct.check) { const I3 c = chunkOf(q.x, q.y, q.z); if (c == last) continue; last = c; const size_t n0 = world->loadedCount(); const V3 m{ q.x + 0.5, q.y + 0.5, q.z + 0.5 }, w{ (double)CS, (double)CS, (double)CS }; if (!world->needBox(m - w, m + w, left)) there = false; left -= (int)(world->loadedCount() - n0); if (!there) break; } }   // (far off: what stands round the hole is read first, a little each frame - else a house there would never come down)
        if (!destruct.check.empty() && there && destructT > 0.07f) { destructT = 0; const size_t was = destruct.falling.size(); destruct.look(*world); const size_t more = destruct.falling.size() - was; if (more > 60) { const I3 q = destruct.falling.back().at; const V3 c{ q.x + 0.5, q.y + 0.5, q.z + 0.5 }; if (const std::string s = MechBurstSound(); !s.empty()) PlayFar(s, c, std::min(1.f, 0.35f + more * 0.0012f), 0.6f, 260); camShake = std::max(camShake, CockpitOn() ? 0.f : std::min(0.4f, more * 0.0006f)); } }
        if (!destruct.falling.empty()) { std::vector<Broke> out; const int n = std::clamp((int)destruct.falling.size() / 30, 10, 90); destruct.drop(*world, n, out); if (!out.empty()) MechBroke(out, { out[0].at.x + 0.5, out[0].at.y + 2.5, out[0].at.z + 0.5 }, 0.2f); }
        destructMs = std::max(destructMs, std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count());
    }
std::string App::MechBurstSound() {   // one of the sounds of a shell bursting (any gun's that has some)
        for (const MechGun& g : mechBook.guns) if (!g.sndBurst.empty()) { soundSeed = soundSeed * 1664525u + 1013904223u; return g.sndBurst[(soundSeed >> 12) % g.sndBurst.size()]; } return "";
    }

// ---------------------------------------------------------------- shells
void App::MechBurst(const MechGun& g, V3 on, V3 dir, const Hit* h, uint32_t by, uint32_t direct, V3 from) {   // a shell goes off: a flash, a dark cloud, and a crater where it hit
        const V3 n = h ? hitNormal(*h) : dir * -1.0, c = on + n * 0.4; mechFlash.push_back({ c, 0.13f, 34.f, 9.f }); if (by == 0) mechHits++;
        { ParticleSettings p = particlePreset("Smoke"); p.rate = 0; p.burst = 36; p.burstEvery = 0; p.life = 2.8f; p.lifeVar = 0.9f; p.spread = 180; p.speed = 4.5f; p.speedVar = 2.5f; p.drag = 2.2f; p.gravity = 0.35f; p.size0 = 1.9f; p.size1 = 5.2f; p.color0 = 0x403A34; p.color1 = 0x1E1C1A; p.alpha0 = 1.f; p.alpha1 = 0; p.glow = 0.3f; p.additive = false; p.shape = PShape::Smoke; p.area = PArea::Sphere; p.areaSize = { 0.9, 0.9, 0.9 }; p.spin = 0.25f; SpawnFx(p, c, n); }
        { ParticleSettings p = particlePreset("Fire"); p.rate = 0; p.burst = 20; p.burstEvery = 0; p.life = 0.24f; p.lifeVar = 0.1f; p.spread = 180; p.speed = 7; p.speedVar = 3; p.drag = 3; p.gravity = 0; p.size0 = 2.3f; p.size1 = 0.5f; p.color0 = 0xFFE6B0; p.color1 = 0xFF5A10; p.glow = 5; p.light = false; p.area = PArea::Sphere; p.areaSize = { 0.5, 0.5, 0.5 }; SpawnFx(p, c, n); }
        { ParticleSettings p = particlePreset("Sparks"); p.rate = 0; p.burst = 46; p.burstEvery = 0; p.life = 0.9f; p.speed = 19; p.speedVar = 8; p.spread = h ? 80.f : 180.f; p.size0 = 0.17f; p.size1 = 0.05f; SpawnFx(p, c, n); }
        std::vector<Broke> out; const I3 b = h ? I3{ h->x, h->y, h->z } : I3{ (int)std::floor(on.x), (int)std::floor(on.y), (int)std::floor(on.z) }; const double sr = g.splash + 1; world->needBox(on - V3{ sr, sr, sr }, on + V3{ sr, sr, sr }); destruct.hit(*world, on, b, g.blocks > 0 ? g.blocks : g.damage, g.splash, out); MechBroke(out, on + n * -1.5, 1.f);
        if (h && out.empty()) { const uint32_t col = BlockRgb(world->get(h->x, h->y, h->z)); ParticleSettings p = particlePreset("Impact"); p.rate = 0; p.burst = 40; p.additive = false; p.glow = 0.3f; p.shape = PShape::Pixel; p.speed = 9; p.speedVar = 4; p.gravity = -18; p.life = 1.3f; p.spread = 60; p.size0 = 0.26f; p.size1 = 0.14f; p.color0 = col; p.color1 = Mixed(col, 0, 0.3f); SpawnFx(p, c, n); }   // (ground that doesn't break: dirt flies)
        if (!g.sndBurst.empty()) PlayFar(MechBurstSound(), on, 1.1f, 1.f, 420); const double l = length(on - mech.feet); if (!CockpitOn()) camShake = std::max(camShake, (float)std::clamp(0.45 - l / 160, 0.0, 0.45) * mechDef.shake);
        MechSplash(g, on, by, direct, from);
    }
void App::MechShellsStep(double dt) {
        for (size_t i = 0; i < mechShells.size();) { MechShell& s = mechShells[i]; const MechGun* g = mechBook.gun(s.gun); const double go = std::min(s.speed * dt, s.range - s.gone); Hit h; s.t += (float)dt;
            bool hit = g && world->rayFar(s.at, s.dir, go, h); MechMet met; if (g && MechMeets(s.at, s.dir, hit ? h.t : go, s.by, met)) { const MechShell q = s; const MechGun gun = *g; mechShells.erase(mechShells.begin() + i); const V3 on = q.at + q.dir * met.t; MechStruck(met.who, met.zone, gun.damage, on, q.from, q.by, true); MechBurst(gun, on, q.dir, nullptr, q.by, met.who, q.from); continue; }
            const bool end = !hit && s.gone + go >= s.range - 1e-3; if (!g || hit || end) { const MechShell q = s; mechShells.erase(mechShells.begin() + i); if (g) MechBurst(*g, hit ? V3{ h.px, h.py, h.pz } : q.at + q.dir * go, q.dir, hit ? &h : nullptr, q.by, 0xFFFFFFFFu, q.from); continue; }
            s.at = s.at + s.dir * go; s.gone += go; i++; }
    }

// ---------------------------------------------------------------- his cockpit's screens
ScreenNow App::CockpitScreens() {
        ScreenNow n; n.time = mechScreenT; n.heat = mechDef.heatMax > 0 ? mech.heat / mechDef.heatMax : 0; n.legs = -mech.torso; for (size_t z = 0; z < std::max<size_t>(1, mechDef.zones.size()); z++) n.zones.push_back(mech.whole(mechDef, (int)z));
        for (size_t s = 0; s < mechDef.sockets.size() && s < 6; s++) { const MechSocket& k = mechDef.sockets[s]; ScreenGun q; const MechGun* g = mechBook.gun(k.gun); if (!g || s >= 2) { q.none = true; n.guns.push_back(q); continue; }
            q.name = g->brief.empty() ? g->name : g->brief; q.left = mech.left(mechDef, mechBook, (int)s); q.full = mech.full(mechDef, mechBook, (int)s); q.barrels = g->twoShots() ? 2 : 1; q.both = k.full; if (mech.gone(mechDef.armZone(s))) q.left = 0; if (g->laser()) { q.laser = true; q.ready = 1 - std::clamp(mech.cool[s] / (60 / std::max(1.f, g->rpm)), 0.f, 1.f); q.firing = mech.gunT[s] < 0.2f && !mech.gunClip[s].empty(); } else if (g->cannon()) { q.ready = mech.spin[s]; q.firing = mech.gunT[s] > 0 && !mech.gunClip[s].empty() && mech.gunT[s] < 0.45f; } else { q.firing = mech.firing[s]; q.spinning = mech.spin[s] > 0.02f && !mech.firing[s]; } n.guns.push_back(q); }
        for (size_t i = 0; i + 1 < n.guns.size(); i += 2) if (!mechDef.sockets[i].left && mechDef.sockets[i + 1].left) std::swap(n.guns[i], n.guns[i + 1]);   // (his left side first)
        return n;
    }
void App::CockpitScreensPaint(const MeshModel& cm) {   // their pictures: one above the other in one small texture, painted 20 times a second
        static const char* sn[3][2] = { { "screen_weapons", "screen_weapons_glass" }, { "screen_mech", "screen_mech_glass" }, { "screen_heat", "screen_heat_glass" } };
        if (screenFor != &cm) { screenFor = &cm; screenAt = -1; for (int i = 0; i < 3; i++) { const auto sp = cabinClips.spots.find(sn[i][0]); CockpitScreen& sc = screenGlass[i]; sc = cockpitScreen(cm, sn[i][1], sp == cabinClips.spots.end() ? nullptr : &sp->second); if (!sc.on) sc = cockpitScreen(cm, sn[i][0]); if (sc.on) { int w, h; screenSize(length(sc.c[1] - sc.c[0]), length(sc.c[3] - sc.c[0]), w, h); screenPic[i].size(w, h); } } mechFaceFor.clear(); }
        if (!screenTx) { D3D11_TEXTURE2D_DESC d{}; d.Width = 160; d.Height = 216; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE; if (FAILED(dev->CreateTexture2D(&d, nullptr, &screenTx)) || FAILED(dev->CreateShaderResourceView(screenTx.Get(), nullptr, &screenSRV))) { screenTx.Reset(); return; } }
        if (screenAt >= 0 && mechScreenT - screenAt < 0.05) return; screenAt = mechScreenT; const ScreenNow n = CockpitScreens();
        if (screenGlass[1].on) { std::string key = mechFor + std::to_string(screenPic[1].h); for (const MechSocket& s : mechDef.sockets) key += "|" + s.gun; if (key != mechFaceFor) { mechFaceFor = key; const MeshModel* gm[2] = { nullptr, nullptr }; for (int s = 0; s < 2 && s < (int)mechDef.sockets.size(); s++) if (const MechGun* g = mechBook.gun(mechDef.sockets[s].gun)) gm[s] = MechGunModel(mechDef.sockets[s], *g); mechFace.make(mechDef, mechBook, mechRig, gm, screenPic[1].w - 8, screenPic[1].h - 17); } }
        for (int i = 0; i < 3; i++) { ScreenPic& p = screenPic[i]; if (!screenGlass[i].on || !p.w) continue; p.size(p.w, p.h); if (i == 0) screenWeapons(p, n); else if (i == 1) screenMech(p, n, mechFace); else screenHeat(p, n); const D3D11_BOX b{ 0, (UINT)i * 72, 0, (UINT)p.w, (UINT)(i * 72 + p.h), 1 }; ctx->UpdateSubresource(screenTx.Get(), 0, &b, p.px.data(), (UINT)p.w * 4, 0); }
    }
