// app_shifter.cpp : part of App (app.h) - the Shifter in play (shifter.h): where it stands in a dark zone, whether he can see it, what it
// looks like now (his own body and what he wears, half made), its fights. Its settings in the Enemies window.
#include "app.h"

void App::ShifterLoad() { shiftSet = ShifterSettings{}; std::istringstream l(enemyBook.shifter); std::string line; while (std::getline(l, line)) shifterSettingsLine(line, shiftSet); }
void App::ShifterKeep() { std::ostringstream o; shifterSettingsSave(o, shiftSet); enemyBook.shifter = o.str(); EnemiesSave(); }

WorldObject* App::ShifterObject() { for (size_t i = objects.size(); i-- > 0;) if (objects[i].id == kShifterId) return &objects[i]; return nullptr; }
const EnvZone* App::ShifterZoneNow() const {   // the dark zone he is in, if one hunts there
        for (const EnvZone& z : info.zones) if (z.dark && z.shifter && z.contains(player.feet + V3{ 0, 0.9, 0 })) return &z; return nullptr;
    }
bool App::ShifterReady() {   // its body: the hero's, with its own clips; the shape it starts as
        auto h = meshModels.find(game.player.bodyModel); if (h == meshModels.end() || h->second.parts.empty() || h->second.findClip("idle") < 0) return false;
        std::string shape = shiftSet.shape; if (shape.empty()) for (const auto& kv : meshModels) if (!kv.first.empty() && kv.first[0] != '@' && Lower(kv.first).find("shifter") != std::string::npos && shifterFits(h->second, kv.second)) { shape = kv.first; break; }   // (the developer's own, by its name)
        const std::string key = h->first + "|" + std::to_string(h->second.raw.size()) + "|" + std::to_string(h->second.clips.size()) + "|" + shape + "|" + std::to_string(shiftSet.tall); if (key == shiftBodyKey && meshModels.count(kShifter)) return true;
        shiftBodyKey = key; shiftBody = shifterBody(h->second); auto s = meshModels.find(shape); shiftShape = s != meshModels.end() && shifterFits(h->second, s->second) ? s->second : shifterThin(shiftBody, shiftSet.tall); shiftShape.clips.clear();
        shiftHead = headTexels(shiftBody); meshModels[kShifter] = shiftBody; modelGpu.erase(kShifter); enemyEyesOf[kShifter] = EnemyEyes{}; shiftForm = -1; for (const WeaponDef& w : game.weapons) if (w.name == HeroSword()) GpuModel(w.model); return true;
    }
static ComPtr<ID3D11ShaderResourceView> pictureOf(ID3D11Device* dev, const ArmorPicture& p) {
        ComPtr<ID3D11ShaderResourceView> v; D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)p.w; d.Height = (UINT)p.h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA sd{ p.rgba.data(), (UINT)p.w * 4, 0 }; ComPtr<ID3D11Texture2D> t; if (p.ok() && SUCCEEDED(dev->CreateTexture2D(&d, &sd, &t))) dev->CreateShaderResourceView(t.Get(), nullptr, &v); return v;
    }
void App::ShifterShape(double form) {   // (only while nobody sees it) as much of him as it has now
        const ShifterBlend b = shifterBlend(form); MeshModel& m = meshModels[kShifter]; shifterMix(m, shiftBody, shiftShape, b.shape); shiftForm = form;
        ArmorPicture p = heroSkinPic; if (!p.ok()) { p.w = shiftBody.tw; p.h = shiftBody.th; p.rgba = shiftBody.tex; } if (p.w == shiftBody.tw && p.h == shiftBody.th) shifterPaint(p, shiftHead, b.body, b.face); else shifterPaint(p, {}, b.body, b.face);
        if (shiftSkin) titleOld.push_back(shiftSkin); shiftSkin = pictureOf(dev.Get(), p); shiftHair = b.hair ? HeroLook(shiftBody) : 0; shiftSwordShows = b.sword; shiftDark = form < 3; shiftSwordOf.clear();
        if (b.sword && shiftDark) for (const WeaponDef& w : game.weapons) if (w.name == HeroSword()) if (auto wm = meshModels.find(w.model); wm != meshModels.end()) { ArmorPicture q{ wm->second.tw, wm->second.th, wm->second.tex }; shifterPaint(q, {}, 0, 0); shiftSword = GpuModel(w.model); shiftSword.tex = pictureOf(dev.Get(), q); shiftSwordOf = w.model; }   // (his sword, black)
        enemyBook.extra.clear(); enemyBook.extra.push_back(shifterDef(shiftSet, m, form >= 3, HeroSword()));
    }
bool App::ShifterSeen(V3 feet, bool* middle) const { ShifterSpot s; s.at = feet; const V3 d = feet - camPos; const double l = std::max(0.05, std::hypot(d.x, d.z)); s.side = { d.z / l, 0, -d.x / l }; return ShifterShows(s, 0, middle); }
bool App::ShifterShows(const ShifterSpot& s, double out, bool* middle) const {   // any of it in the picture with nothing in between (as far out as it leans); its face near the picture's middle
        const double tall = HeroBodyScale() * std::max(0.5, meshModels.count(kShifter) ? meshModels.at(kShifter).sy : 1.0); if (middle) *middle = false; bool any = false; const double W = kShiftWide + 0.05;
        static const double P[8][2] = { { 0.92, 0 }, { 0.97, 1 }, { 0.97, -1 }, { 0.72, 1 }, { 0.72, -1 }, { 0.45, 1 }, { 0.45, -1 }, { 0.1, 0 } };
        for (int k = 0; k < 8; k++) {
            const V3 p = shifterPoint(s, out, tall * P[k][0], W * P[k][1]); ImVec2 q; if (!Project(p, q)) continue; const float u = (q.x - vx) / std::max(1, (int)rw), v = (q.y - vy) / std::max(1, (int)rh); if (u < -0.04f || u > 1.04f || v < -0.04f || v > 1.04f || !SeesFrom(camPos, p)) continue;
            any = true; if (middle && k == 0 && std::fabs(u - 0.5f) < 0.26f && v > 0.05f && v < 0.95f) *middle = true;
        }
        return any;
    }
void App::ShifterTell(int k, V3 at) {   // one of its sounds, from where it is (far off in the fog: still heard, from that side)
        const SoundSet& s = shiftSet.sounds[k]; if (s.empty()) return; const V3 e = player.eye(), d = at - e; const double l = length(d); if (l > 10) at = e + d * (10 / l); PlaySoundIn(SND_ENEMIES, s, 1, &at);
    }
bool App::ShifterPeeks(double dt, int which) {   // behind its cover: out it leans while he doesn't see it, and back behind it when he has walked on. True: some of it can be seen now
        ShiftStand& t = shiftStand[which]; const uint32_t id = kShifterId + (uint32_t)which; const bool shows = ShifterShows(t.spot, t.out); if (shows || !t.spot.cover) { return shows; }
        const V3 moved = camPos - t.eye; t.re -= dt;
        if (dot(moved, moved) > 1.0 && t.re <= 0) {   // (from where he is now, what hid it may not hide it any more)
            t.re = 0.35; const EnvZone* home = nullptr; for (const EnvZone& e : info.zones) if (CurrentWorld() + "|" + e.name == shiftZone) home = &e; auto it = enemyRt.find(id); if (!home || it == enemyRt.end()) return false;
            const V3 d = t.spot.at - player.feet; const double l = std::hypot(d.x, d.z), tall = HeroBodyScale() * meshModels[kShifter].sy; ShifterSpot q;
            for (double a : { 0.0, 0.05, -0.05 }) if (l > 2 && shifterCover(*world, *home, player.feet, camPos, camFwdNow, std::atan2(d.x, d.z) + a, l, tall, shiftForm >= 2, dot(t.spot.side, V3{ d.z, 0, -d.x }) > 0 ? 0.2f : 0.8f, [&](V3 x, V3 y) { return SeesFrom(x, y); }, q) && length(q.at - t.spot.at) < 2.5) {
                t.spot = q; t.out = 0; t.eye = camPos; it->second.pos = q.at; it->second.heading = std::atan2(player.feet.x - q.at.x, player.feet.z - q.at.z) * 180 / 3.14159265358979; return false; }
        }
        const double was = t.out; t.out = std::min(1.0, t.out + dt / 1.4); (void)was; return false;
    }
bool App::ShifterSearch(const EnvZone& home, double form) {   // a few tries each frame (all at once is a hitch). True: over, one way or the other
        if (shiftTries < 0) { shiftTries = 0; shiftBest = ShifterSpot{}; return false; }
        const double tall = HeroBodyScale() * meshModels[kShifter].sy; auto clear = [&](V3 a, V3 b) { return SeesFrom(a, b); };
        if (shiftTries < 72) {
            for (int k = 0; k < 3; k++, shiftTries++) { ShifterSpot q; if (shifterCover(*world, home, player.feet, camPos, camFwdNow, shiftRun.rnd() * 6.283185307, shiftRun.want, tall, form >= 2, shiftRun.rnd(), clear, q) && q.score > shiftBest.score && !ShifterShows(q, 0)) shiftBest = q; }
            if (shiftBest.score > 1.9 || (shiftTries >= 45 && shiftBest.cover)) return true; return false;
        }
        if (shiftBest.cover) return true; shiftTries++;   // nothing to hide behind out there: beside something, or in the open, while he looks elsewhere
        V3 at; if (shifterPlace(*world, home, player.feet, camPos, camFwdNow, shiftRun.want, shiftRun, [&](V3 p) { return ShifterSeen(p); }, clear, at, 4, tall)) { shiftBest = ShifterSpot{}; shiftBest.at = at; shiftBest.score = 0; return true; }
        return shiftTries > 84;
    }

void App::ShifterSmoke(V3 at, double half) {   // black, and a little violet light in it
        for (int k = 0; k < 2; k++) {
            ParticleSettings p; p.rate = 0; p.burst = k ? 40 : 90; p.life = k ? 0.7f : 1.3f; p.lifeVar = 0.4f; p.spread = 180; p.speed = k ? 1.3f : 0.8f; p.speedVar = 0.5f; p.gravity = 0.5f; p.drag = 1.4f; p.area = PArea::Box; p.areaSize = { 0.25, half, 0.25 }; p.shape = k ? PShape::Dot : PShape::Smoke;
            p.size0 = k ? 0.10f : 0.42f; p.size1 = k ? 0.02f : 0.75f; p.additive = k > 0; p.glow = k ? 2.4f : 0.f; p.color0 = k ? 0xA24CFF : 0x08050C; p.color1 = k ? 0x3C0C78 : 0x000000; p.alpha0 = k ? 0.9f : 0.85f; p.alpha1 = 0; SpawnFx(p, at, { 0, 1, 0 });
        }
    }
void App::ShifterGone(uint32_t id, bool smoke) {   // one of them
        for (size_t i = objects.size(); i-- > 0;) if (objects[i].id == id) objects.erase(objects.begin() + i);
        evSlain.erase(id); shiftLies.erase(id); if (heroLockId == id) heroLockId = 0; auto it = enemyRt.find(id); if (it == enemyRt.end()) return; const bool down = it->second.run.down(); const V3 at = it->second.pos + V3{ 0, it->second.tall * (down ? 0.15 : 0.5), 0 }; const double half = down ? 0.2 : it->second.tall * 0.4;
        if (id == kShifterId) shiftGpu = std::move(it->second.gpu); enemyRt.erase(it); if (smoke) { ShifterSmoke(at, half); ShifterTell(ShifterSettings::Gone, at); }
    }
void App::ShifterTake(bool smoke) {   // gone from the world, all of it
        for (int k = 0; k < kShifters; k++) ShifterGone(kShifterId + (uint32_t)k, smoke); for (ShiftStand& t : shiftStand) t = ShiftStand{}; shiftMore = 0; shiftPairTries = 0; shiftLies.clear();
    }
bool App::ShifterOneMore(const EnvZone& home) {   // another one steps out of the dark, near him, rather where he doesn't look
        uint32_t id = 0; for (int k = 0; k < kShifters && !id; k++) { const uint32_t q = kShifterId + (uint32_t)k; if (!enemyRt.count(q) && std::none_of(objects.begin(), objects.end(), [&](const WorldObject& o) { return o.id == q; })) id = q; } if (!id) return true;
        const V3 lk = player.forward(); V3 at; bool ok = false; shiftMoreTries++;
        for (int k = 0; k < 4 && !ok; k++) { if (!enemyBlinkSpot(*world, player.feet, player.feet, 12, player.feet, std::atan2(lk.x, lk.z), HeroBodyScale() / 16.0, (uint32_t)(shiftRun.rnd() * 1e9f), at) || home.depthAt(at + V3{ 0, 0.9, 0 }) < 0) continue; ok = true; if (shiftMoreTries < 8) for (int j = 0; j < kShifters; j++) if (auto e = enemyRt.find(kShifterId + (uint32_t)j); e != enemyRt.end() && length(e->second.pos - at) < 1.8) ok = false; }
        if (!ok) return false; shiftMoreTries = 0; evSlain.erase(id); shiftLies.erase(id);
        ShifterStands(id, at);
        ShifterSmoke(at + V3{ 0, 0.9, 0 }, 0.7); ShifterTell(ShifterSettings::Appears, at + V3{ 0, 1.5, 0 }); return true;
    }
void App::ShifterFighting(double dt, const EnvZone* home, bool inZone, bool heroOk) {   // the ones that are out; beaten, they lie there a moment, then they are smoke; then more of them come
        int left = 0; double closest = 99; bool outside = false, lost = false; std::vector<uint32_t> gone;
        for (int k = 0; k < kShifters; k++) {
            const uint32_t id = kShifterId + (uint32_t)k; auto it = enemyRt.find(id); if (it == enemyRt.end()) { left += std::any_of(objects.begin(), objects.end(), [&](const WorldObject& o) { return o.id == id; }); continue; } const EnemyRt& r = it->second;
            if (r.run.dead) { if (heroFin.which >= 0 && heroFin.victim == id) left++; else if ((shiftLies[id] += dt) > 1.6) gone.push_back(id); else left++; continue; }
            left++; closest = std::min(closest, length(player.feet - r.pos)); outside = outside || !home || !home->contains(r.pos + V3{ 0, 0.9, 0 }); lost = lost || r.run.st == EnemyState::Home;
        }
        for (uint32_t id : gone) ShifterGone(id, true);
        if (!home || !home->dark || lost || (!inZone && (closest > 4 || outside))) { shifterFightOver(shiftRun); ShifterTake(true); return; }   // (the light of a beacon, or he got out, or they lost him; how many come is kept)
        if (shiftMore > 0) { if (heroOk && (shiftMoreT -= dt) <= 0) { shiftMoreT = 0.45; if (ShifterOneMore(*home)) shiftMore--; else if (shiftMoreTries > 60) { shiftMoreTries = 0; shifterFightOver(shiftRun); ShifterTake(true); } } return; }
        if (left) return; SaveGame::Shifted& q = shifterMem[shiftZone]; ShifterMemory m{ q.phase, q.looks, q.need, q.beaten, q.wave, q.rest }; const bool more = shifterNext(m, shiftSet); q = { m.phase, m.looks, m.need, m.beaten, m.wave, m.rest };
        (void)more; shifterFightOver(shiftRun); ShifterTake(false);   // (quiet now: m.rest)
    }
void App::ShifterFights() {   // from standing there to fighting, at once, all that stand there
        const EnemyDef* d = enemyBook.find(kShifter); if (!d || !enemyRt.count(kShifterId)) return; int here = 0;
        for (int k = 0; k < kShifters; k++) {
            auto it = enemyRt.find(kShifterId + (uint32_t)k); if (it == enemyRt.end()) continue; here++; EnemyRt& r = it->second; const double ct = r.run.ct;
            enemyStart(*d, r.run, false, false, shiftRun.rng + (uint32_t)k * 77); r.run.st = EnemyState::Chase; r.run.clip = d->prefix + "run"; r.run.ct = ct; r.run.cut = true; r.sees = true; r.lookT = 0; r.twin.reset(); r.own.clear();
        }
        shiftLieT = 0; shiftLies.clear(); shiftMore = std::max(0, std::clamp(shifterMem[shiftZone].wave, 1, std::clamp(shiftSet.most, 1, kShifters)) - here); shiftMoreT = 1.3; shiftMoreTries = 0;   // (one that found no place to watch from: a moment later)
        if (*d->problem(&meshModels[kShifter])) { shifterFightOver(shiftRun); shiftLieT = -1; }   // (his model has no sword clips: it can only vanish)
    }
void App::ShifterStands(uint32_t id, V3 at) {   // there it stands, looking at him
        WorldObject n; n.id = id; n.kind = ObjKind::Enemy; n.model = kShifter; n.enemy.type = kShifter; n.collide = Collide::None; n.scale = HeroBodyScale(); n.pos = at; n.yaw = std::atan2(player.feet.x - at.x, player.feet.z - at.z) * 180 / 3.14159265358979 + 180; evSlain.erase(id); objects.push_back(n); enemyRt.erase(id);
    }
void App::ShifterPair(const EnvZone& home) {   // the second one: behind something else, about as far off, a few looks for a place each frame
        const uint32_t id = kShifterId + 1; if (shiftPairTries <= 0 || enemyRt.count(id) || !enemyRt.count(kShifterId)) return; shiftPairTries--; const double tall = HeroBodyScale() * meshModels[kShifter].sy, want = std::max(5.0, shiftRun.want); ShifterSpot q;
        if (!shifterCover(*world, home, player.feet, camPos, camFwdNow, shiftRun.rnd() * 6.283185307, want, tall, shiftForm >= 2, shiftRun.rnd(), [&](V3 a, V3 b) { return SeesFrom(a, b); }, q) || length(q.at - shiftSpot.at) < 3.5 || length(q.at - player.feet) < want * 0.8 || ShifterShows(q, 0)) return;
        shiftPairTries = 0; ShifterStands(id, q.at); shiftStand[1] = ShiftStand{}; shiftStand[1].spot = q; shiftStand[1].eye = camPos; ShifterTell(ShifterSettings::Appears, q.at + V3{ 0, 1.5, 0 });
    }
bool App::ShifterMayHit(const WorldObject& o) {   // false: the blow does nothing to it
        if (!isShifter(o.id) || shiftRun.st == ShifterRun::Fighting) return true; const ShifterDo w = shifterStruck(shiftRun, [&] { const SaveGame::Shifted& q = shifterMem[shiftZone]; return ShifterMemory{ q.phase, q.looks, q.need, q.beaten, q.wave, q.rest }; }());
        if (w == ShifterDo::Fight) { ShifterFights(); return shiftRun.st == ShifterRun::Fighting; } shiftRun.wait = std::max(shiftRun.wait, 12.0); shiftLieT = -1; return false;   // (it is taken out in ShifterStep: whoever hit it is still going through the objects)
    }
void App::ShifterHeroDied() { if (shiftZone.empty()) return; SaveGame::Shifted& q = shifterMem[shiftZone]; ShifterMemory m{ q.phase, q.looks, q.need, q.beaten, q.wave, q.rest }; shifterHeroDied(shiftRun, m); q = { m.phase, m.looks, m.need, m.beaten, m.wave, m.rest }; ShifterTake(true); }
void App::ShifterRested() { if (shiftRun.st != ShifterRun::Away) shifterFightOver(shiftRun); ShifterTake(false); }

void App::ShifterStep(double dt) {
        if (!playMode || !world) return; const auto t0 = std::chrono::steady_clock::now(); struct Took { App* a; std::chrono::steady_clock::time_point t; ~Took() { const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); a->shiftSlowest = std::max(a->shiftSlowest, ms); a->SlowNote("the Shifter", ms); } } took{ this, t0 };
        if (shiftRun.st == ShifterRun::Fighting) { for (ShiftStand& t : shiftStand) t.out *= std::exp(-dt * 10); } if (shiftLieT < 0) { shiftLieT = 0; ShifterTake(true); }
        for (auto& kv : shifterMem) if (kv.second.rest > 0) kv.second.rest = std::max(0.0, kv.second.rest - dt);   // (beaten: the pause until they come again, wherever he is)
        const EnvZone* z = ShifterZoneNow(); const std::string key = z ? CurrentWorld() + "|" + z->name : "";
        if (z && key != shiftZone && shiftRun.st == ShifterRun::Away) { shiftZone = key; shiftRun.wait = 5 + shiftRun.rnd() * 6; }   // (just come in)
        WorldObject* o = ShifterObject(); if (shiftRun.st == ShifterRun::Watch && (!o || !enemyRt.count(kShifterId))) { if (!o || shiftRun.t > 1) { shifterFightOver(shiftRun); ShifterTake(false); o = nullptr; } }
        if (shiftZone.empty()) return; SaveGame::Shifted& q = shifterMem[shiftZone]; ShifterMemory m{ q.phase, q.looks, q.need, q.beaten, q.wave, q.rest }; if (m.beaten && shiftRun.st == ShifterRun::Away) return;
        ShifterSenses s; s.inZone = z && key == shiftZone; s.heroOk = !play.dead() && !player.flying && !talk.on && !zoneRun.stage && heroFin.which < 0 && !heroSwim;
        auto it = enemyRt.find(kShifterId); const EnvZone* home = nullptr; for (const EnvZone& e : info.zones) if (CurrentWorld() + "|" + e.name == shiftZone) home = &e;
        if (shiftRun.st == ShifterRun::Fighting) { ShifterFighting(dt, home, s.inZone, s.heroOk); return; }
        if (shiftRun.st != ShifterRun::Away && it != enemyRt.end()) {
            const V3 d = player.feet - it->second.pos; s.dist = length(d); auto two = enemyRt.find(kShifterId + 1); if (two != enemyRt.end()) s.dist = std::min(s.dist, length(player.feet - two->second.pos)); s.closing = (shiftDist - s.dist) / std::max(1e-4, dt); if (std::fabs(s.closing) > 30) s.closing = 0; shiftDist = s.dist; if (shiftRun.st == ShifterRun::Watch) { ShifterPeeks(dt); s.onScreen = ShifterShows(shiftSpot, shiftOut, &s.middle); if (two != enemyRt.end()) { ShifterPeeks(dt, 1); bool mid = false; s.onScreen = ShifterShows(shiftStand[1].spot, shiftStand[1].out, &mid) || s.onScreen; s.middle = s.middle || mid; } else if (home) ShifterPair(*home); }   // (a look at either feeds them both)
            if (!home || !home->dark || !home->contains(it->second.pos + V3{ 0, 0.9, 0 })) if (!it->second.run.down() || (home && home->front >= 0)) { shifterFightOver(shiftRun); ShifterTake(true); return; }   // (the light of a beacon reached it, or it ran out of the dark)
        }
        const double deep = home ? std::max(0.f, home->depthAt(player.feet + V3{ 0, 0.9, 0 })) : 0; const V3 was = it != enemyRt.end() ? it->second.pos + V3{ 0, 1, 0 } : V3{ 0, 0, 0 };
        const ShifterDo w = shifterStep(shiftRun, m, shiftSet, s, deep, dt); q = { m.phase, m.looks, m.need, m.beaten, m.wave, m.rest };
        if (w != ShifterDo::Appear) shiftTries = -1;   // (he went out while it looked for a place: from the start next time)
        if (shiftRun.firstLook) ShifterTell(ShifterSettings::Looked, was);
        if (w == ShifterDo::Leave) ShifterTake(false); else if (w == ShifterDo::Vanish) ShifterTake(true); else if (w == ShifterDo::Fight) ShifterFights();
        else if (w == ShifterDo::Appear) {
            if (!home || !ShifterReady()) { shiftRun.wait = 5; return; }
            const double form = shifterForm(m); if (shiftTries < 0) { if (std::fabs(form - shiftForm) > 1e-6 || form >= 1) ShifterShape(form); if (objects.capacity() < objects.size() + 2) objects.reserve(objects.size() + 64); }   // (one thing a frame: its looks first - what he wears may have changed too -, then where, then it is there)
            shiftRun.wait = 0; if (!ShifterSearch(*home, form)) return; shiftTries = -1; if (shiftBest.score < 0 || ShifterShows(shiftBest, 0)) { const bool seen = shiftBest.score >= 0; shifterPlaced(shiftRun, false); shiftRun.wait = seen ? 0.1 : 2; return; }
            ShifterTake(false); shiftSpot = shiftBest; if (!shiftSpot.cover) { const V3 d = shiftSpot.at - camPos; const double l = std::max(0.05, std::hypot(d.x, d.z)); shiftSpot.side = { d.z / l, 0, -d.x / l }; } shiftOut = 0; shiftEye = camPos; shiftRe = 0; const V3 at = shiftSpot.at; shifterPlaced(shiftRun, true); shiftRun.want = std::max(3.0, length(player.feet - at));
            ShifterStands(kShifterId, at); shiftPairTries = shifterMem[shiftZone].wave > 1 && shiftSet.most > 1 ? 160 : 0; enemyRt[kShifterId].gpu = std::move(shiftGpu); ShifterTell(ShifterSettings::Appears, at + V3{ 0, 1.5, 0 });
            const MeshModel& b = meshModels[kShifter]; const char* stand = form >= 2 ? "shw_guard" : "shw_idle"; const int c = b.findClip(stand); shiftClip = stand; shiftPoseAt = c >= 0 ? shiftRun.rnd() * b.clips[c].length : 0; shiftDist = length(player.feet - at);
        }
    }

void App::ShifterUI() {
        bool save = false; auto done = [&]() { if (ImGui::IsItemDeactivatedAfterEdit()) save = true; }; ShifterSettings& s = shiftSet;
        Hint("It lives in dark zones that have it ticked (the Map editor, or the zone's own settings), one in each. It watches, never moves while he sees it, comes nearer and turns into him. Hit it before it is finished and it fights wildly; finished, it attacks by itself with his own moves.");
        int n = 0; for (EnvZone& z : info.zones) if (z.dark) { ImGui::PushID(n++); if (ImGui::Checkbox(z.name.empty() ? "(a dark zone)" : z.name.c_str(), &z.shifter)) ZonesSave(); ImGui::PopID(); } if (!n) ImGui::TextDisabled("No dark zone in this world yet: draw one in the Map editor.");
        if (!playMode && ImGui::IsWindowAppearing()) shiftBodyKey.clear();
        ImGui::SeparatorText("How it hunts"); Prop("Looks to the next phase"); ImGui::DragIntRange2("##shl", &s.looksFrom, &s.looksTo, 0.1f, 1, 50, "from %d", "to %d"); done(); Prop("Starts this far off"); ImGui::SliderFloat("##shf", &s.farOff, 8, 60, "%.0f blocks"); done(); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Near the zone's side. Deep inside, where the fog hides more, about half of it.");
        ImGui::SeparatorText("Attacked too early: wild"); Prop("Health"); ImGui::SliderFloat("##shh", &s.wildHealth, 10, 1000, "%.0f"); done(); Prop("Each cut"); ImGui::SliderFloat("##shd", &s.wildDamage, 1, 60, "%.0f"); done(); Prop("Lumen"); ImGui::InputInt("##shu", &s.wildLumen); s.wildLumen = std::max(0, s.wildLumen); done();
        ImGui::SeparatorText("Finished: him"); Prop("Health"); ImGui::SliderFloat("##sth", &s.trueHealth, 10, 1000, "%.0f"); done(); Prop("Each cut"); ImGui::SliderFloat("##std", &s.trueDamage, 1, 90, "about %.0f"); done(); Prop("Lumen"); ImGui::InputInt("##stu", &s.trueLumen); s.trueLumen = std::max(0, s.trueLumen); done();
        Prop("Reads him"); ImGui::SliderFloat("##stw", &s.wits, 0, 1, s.wits <= 0 ? "not at all" : "%.2f"); done(); if (ImGui::IsItemHovered()) ImGui::SetTooltip("It has its own mouse and keyboard: his moves, his rolls, his stamina, his shield. It learns what he likes to do\nand when, from every fight of his (its own and those it watches count more), and answers that before it happens. Kept in his save. 0: only its three attacks, always in the same order.");
        Prop("Together at most"); ImGui::SliderInt("##stm", &s.most, 1, kShifters); done(); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Beaten the first time, it comes back with a second one, and they stalk him together.");
        Prop("Comes back after"); ImGui::SliderFloat("##stp", &s.pause, 0, 15, "%.1f minutes"); done(); if (ImGui::IsItemHovered()) ImGui::SetTooltip("They begin half way to him then, not as the thin shape.");
        Prop("Every time"); if (ImGui::Checkbox("##sta", &s.again)) save = true; if (ImGui::IsItemHovered()) ImGui::SetTooltip("On: they keep coming until the zone's beacon is lit. Off: once the two have fallen, the zone is free of them.");
        if (habits.seen > 4) { const Guess g = habits.guess(Moment::Near), w = habits.guess(Moment::Winding); ImGui::TextDisabled("It expects %s (%.0f %%); when it swings: %s (%.0f %%)", actName(g.best), g.sure * 100, actName(w.best), w.sure * 100); if (ImGui::SmallButton("Let it forget him")) habits = Habits{}; }
        ImGui::SeparatorText("Its first shape"); Prop("Taller than him"); ImGui::SliderFloat("##sht", &s.tall, 1, 2.5f, "x %.2f"); done(); if (ImGui::IsItemHovered()) ImGui::SetTooltip("At first. It shrinks to his size as it turns into him. (The worked-out shape; your own model is as tall as you made it.)"); auto h = meshModels.find(game.player.bodyModel); Prop("Model"); if (ImGui::BeginCombo("##shs", s.shape.empty() ? "worked out (or a model called shifter)" : s.shape.c_str())) { if (ImGui::Selectable("worked out", s.shape.empty())) { s.shape.clear(); save = true; } if (h != meshModels.end()) for (const auto& kv : meshModels) if (!kv.first.empty() && kv.first[0] != '@' && kv.first != h->first && shifterFits(h->second, kv.second) && ImGui::Selectable(kv.first.c_str(), kv.first == s.shape)) { s.shape = kv.first; save = true; } ImGui::EndCombo(); }
        Hint("Your own: a copy of the hero's Blockbench file with the same boxes and joints, only moved, stretched and thinned. Only models that fit are listed.");
        ImGui::SeparatorText("Sounds"); for (int k = 0; k < ShifterSettings::SOUNDS; k++) { static const int order[] = { ShifterSettings::Appears, ShifterSettings::Looked, ShifterSettings::Gone, ShifterSettings::Swing, ShifterSettings::Hurt, ShifterSettings::Falls }; const int q = order[k]; ImGui::TextDisabled("%s", shifterSoundName(q)); if (SoundSetEdit(("##shn" + std::to_string(q)).c_str(), s.sounds[q])) save = true; }
        if (save) ShifterKeep();
    }
