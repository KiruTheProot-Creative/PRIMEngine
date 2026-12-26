// app_cutscene.cpp : part of App (app.h) - the scene before a boss's fight (cutscene.h, from a .json in the project): the hero walks in by himself,
// the boss talks with his back to him, the room's lights go out and come back red, his name. Seen once, it can be skipped.
#include "app.h"

const Cutscene* App::SceneOf(const EnemyDef& d) const { if (!d.boss) return nullptr; auto it = cutscenes.find(d.prefix); return it == cutscenes.end() ? nullptr : &it->second; }
bool App::SceneWaits(uint32_t id) const {   // still before his scene, or in it: he can't be fought
        if (scene.on && scene.id == id) return true; auto it = enemyRt.find(id); if (it == enemyRt.end() || !it->second.run.set || it->second.introduced || it->second.run.dead || it->second.run.awake()) return false;
        for (const WorldObject& o : objects) if (o.id == id) { const EnemyDef* d = enemyBook.find(o.enemy.type); return d && SceneOf(*d); } return false;
    }

// ---------------------------------------------------------------- the room's lights
float App::SceneTorch(V3 p, float* red) const {   // how bright what stands there is now (0 out), how red
        if (red) *red = 0; if (!sceneLit.on) return 1; const SceneLit& s = sceneLit; const V3 d = p - s.at; if (std::fabs(d.y) > 18) return 1; const double far_ = std::hypot(d.x, d.z); if (far_ > s.span + 14) return 1;
        auto ease = [](double x) { x = std::clamp(x, 0.0, 1.0); return x * x * (3 - 2 * x); };
        const double u = std::clamp((d.x * s.dir.x + d.z * s.dir.z) / std::max(1.0, s.span), 0.0, 1.0), out = s.outNear + (s.outFar - s.outNear) * (1 - u), back = s.relight + far_ * 1.6;
        const double off = ease((s.f - out) / 6), on = ease((s.f - back) / 5); if (red) *red = s.f >= s.relight ? s.k : 0; return (float)(1 - off + off * on);
    }

// ---------------------------------------------------------------- where it plays
bool App::SceneStageFind(const EnemyRt& r, const Cutscene& c, CutsceneStage& st, double& startY) const {   // along the floor from him: toward where he was placed to look, else toward the hero
        const double D = 3.14159265358979 / 180, px = HeroBodyScale() / 16.0, full = (c.from - c.z) * px; const V3 front{ std::sin(r.homeHeading * D), 0, std::cos(r.homeHeading * D) }; V3 th = player.feet - r.pos; th.y = 0; const double hl = length(th); th = hl > 0.1 ? th * (1 / hl) : front;
        double best = -1;
        for (int k = 0; k < 2; k++) {
            const V3 dir = k == 0 ? (dot(th, front) > 0.3 ? front : th) : th; if (k == 1 && best > full * 0.75) break; double y = r.pos.y, free = 0; std::vector<double> ys{ y };
            for (double s = 0.5; s <= full + 0.5; s += 0.5) {
                V3 p = r.pos + dir * s; bool ok = false; for (double up : { 0.0, 0.5, 1.0, -0.5, -1.0 }) { p.y = y + up + 0.04; if (world->boxFree(p, 0.26, 1.7) && !world->boxFree(p - V3{ 0, 0.55, 0 }, 0.26, 0.4)) { ok = true; y += up; break; } } if (!ok) break; free = s; ys.push_back(y);   // (room for him, and a floor)
            }
            free = std::max(1.0, free - 0.5); if (free <= best) continue; best = free; st.at = r.pos; st.dir = dir; st.px = px; st.z = c.z; st.stop = std::max(20.0, c.to - c.z); st.size = r.scale / HeroBodyScale(); st.fit(c.from - c.z, free / px); st.lift = 0;
            auto yAt = [&](double a) { return ys[(size_t)std::clamp(a / 0.5 + 0.5, 0.0, (double)ys.size() - 1)]; }; const double stop = st.along(c.to) * px; if (stop > 0.5) st.lift = (yAt(stop) - r.pos.y) / stop; startY = yAt(st.along(c.from) * px);
        }
        return best > 0;
    }

// ---------------------------------------------------------------- it runs
void App::SceneSay(const std::string& who, const std::string& text) { const float fade = talk.fade; talk = TalkState{}; talk.fade = fade; talk.on = true; talk.scene = true; talk.who = who; TalkSay(text); }
void App::SceneControls(Controls& c, V3& keys, V3 camFwd, V3 camRight) {   // he walks in by himself
        if (!scene.on) return; c = Controls{}; keys = { 0, 0, 0 }; heroMoveHeld = false; if (!scene.c || scene.pre > 0 || scene.run.t >= scene.c->walk) return;
        keys = scene.st.dir * -1.0; heroMoveHeld = true; const double k = std::clamp(0.65 * scene.st.k, 0.35, 0.65); c.stick = true; c.stickX = (float)(dot(keys, camRight) * k); c.stickY = (float)(dot(keys, camFwd) * k);
    }
void App::ScenePlaceHero(double z, bool still) {
        const V3 p = scene.st.world({ 0, 0, z }); player.feet.x = p.x; player.feet.z = p.z; if (still) player.vel = { 0, 0, 0 }; heroYaw = std::atan2(-scene.st.dir.x, -scene.st.dir.z); heroYawSet = true;
    }
void App::SceneBegin(uint32_t id, const Cutscene& c, EnemyRt& r) {
        double y = 0; CutsceneStage st; if (!SceneStageFind(r, c, st, y)) return; scene = Scene{}; scene.on = true; scene.id = id; scene.st = st; scene.startY = y; scene.pre = 0.45; scene.c = &c;
        scene.maySkip = scenesSeen.count(c.prefix) || npcMet.count("scene:" + c.prefix); if (talk.on) TalkEnd(); if (menuOn) CloseGameMenu();
        heroUse = HeroUseRun{}; combatCancel(heroCombat); bowCancel(heroBow); castCancel(heroCast); heroTargetOn = false; heroLockId = 0; heroCrouchOn = false; if (heroDraw.stage != WeaponDraw::Away) heroDraw.putAway(); player.vel.x = player.vel.z = 0;
        if (!bossMusic) { bossMusic = true; bossMusicWas = musicUse; }
        for (const WorldObject& o : objects) if (o.id == id) if (const EnemyDef* d = enemyBook.find(o.enemy.type)) { if (!d->talkMusic.empty()) PlayMusic(d->talkMusic, 1.2f); if (!d->music.empty()) SoundReady(d->music.file); }   // (the fight's track: read now, so it is there at once)
    }
void App::SceneMusic(const EnemyDef& d) {   // the fight's track, from the part that repeats
        if (d.music.empty()) return; const mc::MusicLoop* L = musicLoops.find(d.music.file); PlayMusic(d.music, 0.05f, L && L->on ? L->loopStart : 0.f);
    }
void App::SceneEnd(const EnemyDef& d, EnemyRt& r, bool skipped) {   // both on guard
        const Cutscene& c = *scene.c; const V3 dir = scene.st.dir; r.introduced = true; r.heading = std::atan2(dir.x, dir.z) * 180 / 3.14159265358979; r.pos = scene.st.at; r.run.st = EnemyState::Guard; r.run.t = 0; r.run.wait = 0.8; r.run.seen = 0; r.run.sinceHit = 99;
        if (r.run.clip != d.prefix + "guard") { r.run.clip = d.prefix + "guard"; r.run.ct = 0; } r.run.cut = false; r.fade = 0; r.swingBy = heroCombat.swing;
        if (skipped) { if (scene.run.t < c.starts + c.slam) SceneMusic(d); player.feet.y = std::max(player.feet.y, scene.st.world({ 0, 0, c.to }).y); ScenePlaceHero(c.to, true); r.cape.hung = false; finCamW = 0; sceneBlack = 1; }
        sceneLit.f = 1e6; if (talk.on) { talk.on = false; talk.choosing = false; } player.yaw = std::atan2(-dir.x, -dir.z); player.pitch = -0.08; heroCamSet = false;
        npcMet.insert("scene:" + c.prefix); scenesSeen.insert(c.prefix); scene.on = false;
    }
void App::SceneStep(double dt) {
        sceneBlack = std::max(0.f, sceneBlack - (float)dt / 0.45f);
        if (!playMode) { scene = Scene{}; sceneLit = SceneLit{}; bladeFire.ps.clear(); return; }
        // the red room stays while he lives; beaten: slowly as it was. He is back at the start (the hero rested, fell): at once
        if (sceneLit.on && !scene.on) { auto it = enemyRt.find(sceneLit.id); if (it == enemyRt.end() || !it->second.introduced) sceneLit = SceneLit{}; else if (it->second.run.dead && !bossEnd.on && (sceneLit.k -= (float)dt / 3) <= 0) sceneLit = SceneLit{}; }
        if (!scene.on) {   // he comes near enough and sees him
            if (Frozen() || play.dead() || player.flying || zoneRun.stage || bossEnd.on || heroFin.which >= 0 || heroLedge || heroSwim || !player.onGround || talk.on || heroResting) { SceneBladeFire(dt); return; }
            for (const WorldObject& o : objects) {
                if (o.kind != ObjKind::Enemy || !SceneWaits(o.id)) continue; EnemyRt& r = enemyRt[o.id]; const EnemyDef* d = enemyBook.find(o.enemy.type); const Cutscene* c = d ? SceneOf(*d) : nullptr; if (!c) continue; const V3 to = player.feet - r.pos;
                if (std::hypot(to.x, to.z) > (c->from - c->z) * HeroBodyScale() / 16 + 2 || std::fabs(to.y) > 5 || !SeesFrom(r.pos + V3{ 0, 1.5, 0 }, player.feet + V3{ 0, 1.3, 0 })) continue; SceneBegin(o.id, *c, r); break;
            }
            SceneBladeFire(dt); return;
        }
        auto it = enemyRt.find(scene.id); const EnemyDef* d = nullptr; for (const WorldObject& o : objects) if (o.id == scene.id && !Gone(o)) d = enemyBook.find(o.enemy.type);
        scene.c = d ? SceneOf(*d) : nullptr; if (it == enemyRt.end() || !scene.c || play.dead()) { scene = Scene{}; sceneLit = SceneLit{}; if (talk.on && talk.scene) talk.on = false; return; }
        EnemyRt& r = it->second; const Cutscene& c = *scene.c;
        if (scene.pre > 0) {   // a short black; behind it he is put where he walks in
            sceneBlack = (float)std::clamp(1 - (scene.pre - 0.08) / 0.32, 0.0, 1.0); if ((scene.pre -= dt) > 0) return; scene.pre = 0; sceneBlack = 1; player.feet.y = scene.startY + 0.02; ScenePlaceHero(c.from, true); scene.run.on = true; finCamW = 1; r.run.clip.clear();
            sceneLit = SceneLit{}; sceneLit.id = scene.id; sceneLit.at = r.pos; sceneLit.dir = scene.st.dir; sceneLit.span = scene.st.along(c.to) * scene.st.px; sceneLit.outNear = c.outNear; sceneLit.outFar = c.outFar; sceneLit.relight = c.relight; sceneLit.on = true;
        }
        // skipping: the jump key held a moment
        const bool hold = scene.maySkip && scene.run.t > 6 && GetForegroundWindow() == hwnd && !menuOn && ActDown(Act::Jump); scene.held = hold ? scene.held + dt : 0; if (scene.held > 0.6) { SceneEnd(*d, r, true); return; }
        const double was = scene.run.t; int did = 0;
        if (scene.run.open && !talk.on) { V3 e, a; double f = 40; c.camera(scene.run.t, e, a, f); if (scene.run.read(c) & CutsceneRun::Jumped) { scene.fromEye = e; scene.fromAt = a; scene.fromFov = f; scene.blend = c.cutAt(was) == c.cutAt(scene.run.t) ? 1 : 0; } }
        did = scene.run.step(c, dt); const double f = scene.run.t; scene.blend = std::max(0.0, scene.blend - dt / 0.6); if (c.cutAt(was) != c.cutAt(f)) scene.blend = 0;
        if (did & CutsceneRun::Opens) SceneSay(c.tag, c.lines[scene.run.line].text);
        // the hero's way
        const double w = std::clamp(f / std::max(1.0, c.walk), 0.0, 1.0); if (w < 1 || was < c.walk) ScenePlaceHero(c.from + (c.to - c.from) * w, w >= 1);
        // the reveal
        sceneLit.f = f - c.starts; auto passed = [&](double k) { return was < c.starts + k && f >= c.starts + k; };
        if (passed(c.outNear)) StopMusic((float)std::max(1.0, (c.outFar - c.outNear) / 24 + 0.6));
        if (!c.fire.empty() && passed(c.fire[0].first)) EnemySound(*d, r, EnemyDef::Burn);
        if (c.slam > 0 && passed(c.slam)) {   // the sword into the floor: a ring of embers, the fight's track
            SceneMusic(*d); EnemySound(*d, r, EnemyDef::Thud); if (settings.screenShake > 0) camShake = std::max(camShake, 1.0f); V3 tip = r.bladeOn ? r.blade1[1] : r.pos + scene.st.dir; tip.y = r.pos.y + 0.12;
            for (int k = 0; k < 2; k++) { ParticleSettings e; e.rate = 0; e.burst = k ? 60 : 130; e.life = k ? 0.8f : 1.3f; e.lifeVar = 0.5f; e.spread = k ? 180 : 86; e.speed = k ? 3.0f : 5.5f; e.speedVar = 0.45f; e.gravity = k ? 0.6f : -3.5f; e.drag = 1.7f; e.size0 = k ? 0.05f : 0.07f; e.size1 = 0.012f; e.glow = 3.4f; e.shape = PShape::Dot; e.color0 = 0xFFC060; e.color1 = 0xE02A0A; e.collide = true; e.bounce = true; SpawnFx(e, tip, { 0, 1, 0 }); }
        }
        SceneBladeFire(dt); if (did & CutsceneRun::Over) SceneEnd(*d, r, false);
    }
void App::ScenePose(const WorldObject& o, EnemyRt& r, const EnemyDef& d, const Cutscene& c, const MeshModel& m, double dt) {   // him, before the fight: his back to the door; in the scene as it says
        const double D = 180 / 3.14159265358979; const bool runs = scene.on && scene.id == o.id && scene.run.on; const V3 dir = scene.st.dir; const double base = runs ? std::atan2(dir.x, dir.z) * D : r.homeHeading, f = runs ? scene.run.t : 0; const int k = c.clipAt(f); const std::string& clip = c.clips[k].name;
        bool turned = false; for (int i = 0; i < k; i++) turned |= c.clips[i].name == c.turnAfter; const double head = base + (turned ? 0 : 180); const bool flips = std::fabs(std::remainder(head - r.heading, 360.0)) > 90;
        const bool runsOn = clip.find("_loop") != std::string::npos || clip.find("_idle") != std::string::npos || clip == d.prefix + "guard", fresh = r.run.clip != clip; r.run.st = EnemyState::Idle; r.run.eyes = 0; r.pos = r.home;
        if (fresh) { r.run.cut = !flips && !r.run.clip.empty(); r.run.clip = clip; r.run.ct = 0; } else if (runsOn) r.run.ct += dt;   // (the waiting ones go on while a line is open)
        if (!runsOn) { const int q = m.findClip(clip); r.run.ct = std::min((f - c.clips[k].frame) / 24, q >= 0 ? m.clips[q].length - 1e-4 : 0.0); } r.heading = head; if (flips) { r.fade = 0; r.cape.hung = r.cape.hung && turned; }
        EnemyPose(o, r, d, m, dt);
    }

// ---------------------------------------------------------------- the fire along his blade
void App::SceneBladeFire(double dt) {
        ParticleSettings& s = bladeFire.s; s.additive = true; s.glow = 1.7f; s.shape = PShape::Smoke; s.color0 = 0xFFB040; s.color1 = 0xC81E04; s.alpha0 = 0.75f; s.alpha1 = 0; { auto q = enemyRt.find(sceneLit.id); const float z = q == enemyRt.end() ? 1.f : (float)(q->second.scale / std::max(0.05, HeroBodyScale())); s.size0 = 0.15f * z; s.size1 = 0.035f * z; } s.gravity = 1.5f; s.drag = 1.2f; s.rate = 0; s.collide = false; s.light = false; bladeFire.update(dt, { 0, 0, 0 }, 0, nullptr, false); bladeLit = 0;
        bladeFire.ps.erase(std::remove_if(bladeFire.ps.begin(), bladeFire.ps.end(), [](const Particle& p) { return p.age >= p.life; }), bladeFire.ps.end());
        if (!sceneLit.on) return; auto it = enemyRt.find(sceneLit.id); const EnemyDef* d = nullptr; for (const WorldObject& o : objects) if (o.id == sceneLit.id) d = enemyBook.find(o.enemy.type); const Cutscene* c = d ? SceneOf(*d) : nullptr; if (!c || it == enemyRt.end() || c->fire.empty()) return;
        const EnemyRt& r = it->second; if (r.run.dead || r.run.hidden || !r.bladeOn || !r.sword) return; const double to = scene.on ? c->fireTo(scene.run.t) : c->fire.back().second; if (to <= 0) return;
        const double u = r.scale / 16.0, big = scene.on ? 1 - 0.45 * std::clamp((scene.run.t - c->title) / 60, 0.0, 1.0) : 0.55; V3 ax = r.blade1[1] - r.blade1[0]; const double L = length(ax); if (L < 0.1) return; ax = ax * (1 / L); const double a0 = std::clamp((c->fireAt - 2.6) * u, 0.0, L), a1 = std::clamp((c->fireAt - 2.6 + to) * u, a0, L);
        bladeAt = r.blade1[0] + ax * ((a0 + a1) * 0.5); bladeLit = (float)(big * std::min(1.0, to / 12)); bladeOwes += dt * (a1 - a0) * (90 + 160 * big); auto rnd = [&] { bladeSeed = bladeSeed * 1664525u + 1013904223u; return (bladeSeed >> 8) / 16777216.0; };
        const V3 mv0 = r.bladeWas && dt > 1e-4 ? (r.blade1[0] - r.blade0[0]) * (0.25 / dt) : V3{ 0, 0, 0 }, mv1 = r.bladeWas && dt > 1e-4 ? (r.blade1[1] - r.blade0[1]) * (0.25 / dt) : V3{ 0, 0, 0 };
        for (; bladeOwes >= 1; bladeOwes -= 1) { if (bladeFire.ps.size() > 700) continue; const double t = rnd(), a = a0 + (a1 - a0) * t; Particle p; const V3 off{ rnd() - 0.5, rnd() - 0.5, rnd() - 0.5 }; p.pos = r.blade1[0] + ax * a + off * (1.6 * u); V3 v = mv0 + (mv1 - mv0) * (a / L); const double vl = length(v); if (vl > 3) v = v * (3 / vl); p.vel = v + off * 0.7 + V3{ 0, 0.35, 0 }; p.life = (float)(0.22 + 0.3 * rnd()); p.size = (float)((0.55 + 0.7 * rnd()) * (0.55 + 0.45 * big)); p.rot = (float)(rnd() * 6.28); p.seed = bladeSeed; bladeFire.ps.push_back(p); }
    }

// ---------------------------------------------------------------- its camera, its picture
void App::SceneCamera(V3& eye, V3& target, float& fov) const {
        V3 e, a; double f = 40; const Cutscene& c = *scene.c; c.camera(scene.run.t, e, a, f); if (scene.blend > 0) { const double k = scene.blend * scene.blend * (3 - 2 * scene.blend); e = e + (scene.fromEye - e) * k; a = a + (scene.fromAt - a) * k; f = f + (scene.fromFov - f) * k; } eye = scene.st.world(scene.st.view(e)); target = scene.st.world(scene.st.view(a)); fov = (float)f;
    }
void App::SceneDraw(ImDrawList* dl) {   // his name, how to skip it, the black
        if (!playMode) return; const float s = rh / 1080.f, cx = vx + (float)rw * 0.5f; auto col = [](int R, int G, int B, float a) { return IM_COL32(R, G, B, (int)(255 * std::clamp(a, 0.f, 1.f))); };
        if (scene.on && scene.c && scene.run.on) {
            const Cutscene& c = *scene.c; const double f = scene.run.t;
            if (c.title > 0 && f >= c.title) {
                const float a = (float)(std::clamp((f - c.title) / 16, 0.0, 1.0) * std::clamp((c.end - f) / 22, 0.0, 1.0)), y = vy + 742 * s, wide = 0.10f + 0.05f * (float)std::clamp((f - c.title) / std::max(1.0, c.end - c.title), 0.0, 1.0);
                dl->AddRectFilledMultiColor(ImVec2(vx, y - 130 * s), ImVec2(vx + (float)rw, y), col(0, 0, 0, 0), col(0, 0, 0, 0), col(0, 0, 0, 0.55f * a), col(0, 0, 0, 0.55f * a)); dl->AddRectFilledMultiColor(ImVec2(vx, y), ImVec2(vx + (float)rw, y + 150 * s), col(0, 0, 0, 0.55f * a), col(0, 0, 0, 0.55f * a), col(0, 0, 0, 0), col(0, 0, 0, 0));
                SpacedText(dl, 30 * s, ImVec2(cx + 2 * s, y - 62 * s + 2 * s), col(0, 0, 0, 0.8f * a), c.small_.c_str(), 0.2f); SpacedText(dl, 30 * s, ImVec2(cx, y - 62 * s), col(206, 196, 178, a), c.small_.c_str(), 0.2f);
                SpacedText(dl, 92 * s, ImVec2(cx + 3 * s, y + 14 * s + 3 * s), col(0, 0, 0, 0.85f * a), c.big.c_str(), wide); SpacedText(dl, 92 * s, ImVec2(cx, y + 14 * s), col(214, 44, 32, a), c.big.c_str(), wide);
            }
            if (scene.maySkip && f < c.end - 30) {
                const std::string key = padLast && pad.connected ? padButtonLabel((PadButton)std::max(0, settings.pad.of(Act::Jump)), pad.kind) : KeyLabel(settings.keys.key[(int)Act::Jump][0]); const float a = scene.held > 0 ? 1.f : 0.55f, y = vy + 62 * s, rx = vx + (float)rw - 60 * s, ww = SpacedWidth(18 * s, "HOLD TO SKIP", 0.16f), cw = std::max(SpacedWidth(15 * s, key.c_str(), 0.05f) + 16 * s, 30 * s);
                UiKeyCap(dl, ImVec2(rx - ww - 10 * s - cw, y), key.c_str(), s, 15); SpacedText(dl, 18 * s, ImVec2(rx, y), col(212, 212, 212, a), "HOLD TO SKIP", 0.16f, 1.f);
                if (scene.held > 0) dl->AddRectFilled(ImVec2(rx - ww, y + 16 * s), ImVec2(rx - ww + ww * (float)std::min(1.0, scene.held / 0.6), y + 19 * s), col(236, 230, 218, 0.95f));
            }
        }
        if (sceneBlack > 0.002f) dl->AddRectFilled(ImVec2(vx - 1, vy - 1), ImVec2(vx + (float)rw + 1, vy + (float)rh + 1), col(0, 0, 0, sceneBlack));
    }
