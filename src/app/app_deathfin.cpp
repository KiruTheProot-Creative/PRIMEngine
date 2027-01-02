// app_deathfin.cpp : part of App (app.h) - an enemy finishes the hero (deathfin.h; Lorey's v45): the blow that would kill him anyway starts it.
// The enemy plays its clip where it stands, the hero his, his weapons fall, the lantern at his hip goes out and its light goes to the
// killer, black, the death screen. No room, no clip, in the air, an arrow, a fall: he dies as before.
#include "app.h"
#include "uikit.h"
#include <random>
using namespace uik;

void App::LoadDeathFinishers() {   // the newest death_finishers*.json of the project
        deathFins.clear(); deathLoaded = true; deathFile.clear(); if (projectDir.empty()) return; if (!finishersLoaded) LoadFinisherData();
        std::vector<std::pair<std::string, std::string>> names;
        for (const VfsEntry& e : vfsList(projectDir)) { const std::string l = Lower(e.name); if (!e.dir && l.rfind("death_finishers", 0) == 0 && l.size() > 5 && l.substr(l.size() - 5) == ".json") names.push_back({ l, projectDir + "/" + e.name }); }
        if (names.empty()) return; std::sort(names.begin(), names.end()); std::string text, err;
        if (vfsRead(names.back().second, text) && loadDeathFinishers(text, finishers, deathFins, &err)) { deathFile = names.back().first; LogI("Enemy finishers: " + std::to_string(deathFins.size()) + " from " + deathFile); } else LogW("Enemy finishers: can't read " + names.back().first + " " + err);
    }

bool App::BeginDeathFinisher(uint32_t killer, const std::string& cause) {   // called when his blow is sure to kill
        if (!deathLoaded) LoadDeathFinishers();
        if (deathFins.empty() || FinisherOn() || SceneOn() || bossEnd.on || player.flying || heroLedge || heroSwim || heroResting || heroUse.kind || zoneRun.stage || talk.on || !player.onGround) return false;
        const WorldObject* o = nullptr; for (const WorldObject& q : objects) if (q.id == killer) o = &q; auto e = enemyRt.find(killer); auto hm = meshModels.find(game.player.bodyModel); if (!o || e == enemyRt.end() || hm == meshModels.end()) return false;
        const EnemyDef* d = enemyBook.find(o->enemy.type); if (!d) return false; auto em = meshModels.find(d->model); if (em == meshModels.end()) return false; EnemyRt& r = e->second;
        const bool shifter = isShifter(killer); if (shifter && shiftForm < 3) return false;   // (only when it has his face)
        if (std::fabs(r.pos.y - player.feet.y) > 0.8) return false;
        {   // an older version of a model in use: the clips it lacks from a newer one of the project
            std::vector<std::string> hc, fc; for (const DeathFinisher& q : deathFins) { hc.push_back(q.victim); fc.push_back(q.hero); }
            for (auto* m : { &*hm, &*em }) for (const auto& kv : meshModels) if (kv.first != m->first && titleStandIn(kv.first, m->first)) if (const int n = borrowClips(m->second, kv.second, m == &*hm ? hc : fc); n > 0) LogI("Enemy finishers: " + m->first + " borrows " + std::to_string(n) + " clips from " + kv.first);
        }
        auto names = [](const MeshModel& m) { std::vector<std::string> v; for (const AnimClip& c : m.clips) v.push_back(c.name); return v; };
        const std::vector<int> fits = deathFinishersFor(deathFins, names(hm->second), names(em->second), d->size, shifter, d->prefix); if (fits.empty()) return false;
        V3 fw{ player.feet.x - r.pos.x, 0, player.feet.z - r.pos.z }; const double l = length(fw); fw = l > 1e-3 ? fw * (1 / l) : V3{ std::sin(r.heading * 3.14159265358979 / 180), 0, std::cos(r.heading * 3.14159265358979 / 180) }; const double yaw = std::atan2(fw.x, fw.z), pxb = HeroBodyScale() / 16.0;
        // the hero stays where he is, the killer steps to his mark: where there is room for all of it
        std::vector<double> room; std::string s; for (int i : fits) { const V3 at = player.feet - fw * (deathFins[i].offPx * pxb); double y; room.push_back(enemyFloor(*world, at, 1.05, 1.3, y) && std::fabs(y - player.feet.y) < 0.6 ? finisherRoom(*world, at, yaw, deathFins[i]) : 0.0); s += " " + deathFins[i].name + " " + std::to_string((int)(room.back() * 100)) + "%"; }
        static std::mt19937 dice{ std::random_device{}() }; const int w = finisherPick(fits, room, deathUsed, dice()); double have = 0; for (size_t k = 0; k < fits.size(); k++) if (fits[k] == w) have = room[k];
        LogI("An enemy's finisher: room for" + s + (w >= 0 && have > 0.95 ? "; plays " + deathFins[w].name : "; too little room, the usual death")); if (w < 0 || have <= 0.95) return false;
        if ((int)deathUsed.size() <= w) deathUsed.resize(w + 1, 0); deathUsed[w]++;
        const DeathFinisher& fd = deathFins[w]; DeathReset(); deathFoeClip = deathClip(fd, names(em->second), d->prefix); FinisherRun& f = deathFin; f.which = w; f.victim = killer;
        f.L = std::max({ 0.1f, hm->second.clips[hm->second.findClip(fd.victim)].length, em->second.clips[em->second.findClip(deathFoeClip)].length });
        f.yaw = yaw; f.vPos = player.feet; f.feet = player.feet - fw * (fd.offPx * pxb); f.feet.y = player.feet.y; f.vFrom = r.pos; f.vYawFrom = r.heading;
        static std::string why; why = cause; play.cause = why.c_str(); play.health = 0;   // (his life is over now: the clip shows it, then the death itself comes)
        r.run.st = EnemyState::Idle; r.run.t = 0; r.run.active = false; r.run.clip = deathFoeClip; r.run.ct = 0; r.run.cut = true; r.shove = { 0, 0, 0 }; r.own.clear();
        if (menuOn) CloseGameMenu(); wheelOn = false; combatCancel(heroCombat); bowCancel(heroBow); heroRollOn = false; heroLockId = 0; blood.clear();
        JourneyFell();   // (one life: written down at once, leaving now doesn't bring him back)
        return true;
    }

void App::DeathReset() { deathFin = FinisherRun{}; deathFrom.clear(); deathArms.clear(); deathDropped = deathDark = false; deathLight = LumenLight{}; deathGlow = 0; deathHeld = deathBlackT = 0; deathArmAcc = 0; }

void App::DeathFinPose(const MeshModel& m, std::vector<double>& pose, double dt) {   // the hero's side of it: time, events, his pose
        const DeathFinisher& fd = deathFins[deathFin.which]; FinisherRun& f = deathFin; if (deathFrom.empty()) deathFrom = pose;
        float rate = 1; if (f.stopLeft > 0) { f.stopLeft -= (float)dt; rate = 0; } else rate = fd.speedAt(f.t * 24);
        f.prevT = f.t; f.t = std::min(f.L, f.t + (float)dt * rate); f.rate = rate; const float fr = f.t * 24, was = f.prevT * 24; auto now = [&](int k) { return k >= 0 && was < k && fr >= k; };
        for (const auto& hs : fd.hitStops) if (now(hs.first)) f.stopLeft = hs.second / 24.f;
        finFlash = fd.flashAt(fr); if (settings.screenShake > 0) camShake = std::max(camShake, fd.shakeAt(fr) * 2.f);
        player.feet = f.vPos; player.vel = { 0, 0, 0 }; player.onGround = true; heroYaw = f.yaw + 3.14159265358979; heroHitClear();
        pose = poseBetween(m, m.findClip(fd.victim), f.t);
        if (const double k = 1 - std::min(1.0, f.t / 0.14); k > 0 && deathFrom.size() == pose.size()) for (size_t i = 0; i < m.parts.size() && i * 9 + 8 < pose.size(); i++) partMix(&pose[i * 9], &deathFrom[i * 9], k * k * (3 - 2 * k), m.parts[i].order);   // (out of what he was doing)
        if (now(fd.lightOut) && heroLanternOn0) {   // the lantern goes dark, its light goes to the one who took it
            deathDark = true; deathLight = LumenLight{}; deathLight.lumen = 0; deathLight.paid = deathLight.on = true; deathLight.t = LumenLight::GLOW; deathLight.fill({}, heroLanternMid, 77); GameSnd(&PlayerSounds::lumenGlow, SND_MOVEMENT);
        }
        // skipped like a boss's scene: Jump held
        deathHeld = f.t > 0.5f && !menuOn && GetForegroundWindow() == hwnd && ActDown(Act::Jump) ? deathHeld + dt : 0; if (deathHeld > 0.6) deathSkip = true;
        float b = fd.blackAt(fr); if (deathSkip) b = std::max(b, deathBlack + (float)dt / 0.25f); deathBlack = std::clamp(std::max(deathBlack, b), 0.f, 1.f);
        if (deathBlack >= 1) deathBlackT += dt;
        if (f.t >= f.L - 1e-4f || deathBlackT > 0.6) { play.health = 0; deathFin = FinisherRun{}; deathBlack = 1; finFlash = 0; heroCombat = CombatState{}; deathSkip = false; finCamW = 0; }   // (the death itself: the next step)
    }

bool App::ArmFrom(const WorldObject& w, V3 vel, V3 spin, DeathArm& a) {   // a weapon let go: a loose thing, from where it is
        FrameRef fr = ModelOf(w); if (!fr) return false; a.at = w; std::vector<Box3> mb = GpuModel(w.model).boxes; if (mb.empty() || mb.size() > 24) mb = { { { 0, 0, 0 }, { fr->sx, fr->sy, fr->sz } } };
        a.b = makeBody(mb, objectStretch(w, *fr).x, 4, a.mid); V3 ax, ay, az; turnAxes(w.yaw, w.pitch, w.roll, ax, ay, az); a.b.q = quatFromAxes(ax, ay, az); a.b.pos = objectPoint(w, *fr, a.mid);
        a.b.vel = vel; a.b.angVel = spin; a.b.bounce = 0.2; a.b.friction = 0.7; a.b.asleep = false; return true;
    }
void App::ArmsFall(std::vector<DeathArm>& arms, double& acc, double dt) {
        bool any = false; for (const DeathArm& a : arms) any |= !a.b.asleep; if (!any) return;
        PhysWorld w; w.solid = [this](int x, int y, int z) { return SolidAt(x, y, z); }; for (const Box3& b : world->objectSolids) if (length((b.lo + b.hi) * 0.5 - arms[0].b.pos) < 8) w.boxes.push_back(b);
        std::vector<RigidBody*> bs; for (DeathArm& a : arms) bs.push_back(&a.b); acc = std::min(acc + dt, 5 / 120.0); while (acc >= 1 / 120.0) { physStep(bs, w, 1 / 120.0); acc -= 1 / 120.0; }
        for (DeathArm& a : arms) if (FrameRef f = ModelOf(a.at)) { V3 ax, ay, az; quatAxes(a.b.q, ax, ay, az); axesToTurn(ax, ay, az, a.at.yaw, a.at.pitch, a.at.roll); turnAxes(a.at.yaw, a.at.pitch, a.at.roll, ax, ay, az); const V3 k = objectStretch(a.at, *f); V3 d = a.mid - f->pivot; d = { d.x * k.x, d.y * k.y, d.z * k.z }; a.at.pos = a.b.pos - (ax * d.x + ay * d.y + az * d.z); }
    }

void App::DeathArms() {   // (after his weapons were placed) from the blow on they lie on the ground, not in his hands
        if (deathFin.which < 0) return; const DeathFinisher& fd = deathFins[deathFin.which];
        if (!deathDropped && fd.drop >= 0 && deathFin.t * 24 >= fd.drop) {
            deathDropped = true; if (heroDraw.toHand() > 0.5) { const V3 fw{ std::sin(deathFin.yaw), 0, std::cos(deathFin.yaw) }; int k = 0;
                for (const WorldObject& w : heroWeapons) {
                    const V3 side{ fw.z, 0, -fw.x }; DeathArm a; if (ArmFrom(w, fw * 0.9 + side * (k++ % 2 ? 1.1 : -1.1) + V3{ 0, 1.2, 0 }, side * 2.6 + V3{ 0, 1.7, 0 }, a)) deathArms.push_back(a);
                } }
        }
        if (deathDropped && heroDraw.toHand() > 0.5) heroWeapons.clear();
    }

void App::DeathStep(double dt) {   // each step of play: what fell, the light on its way, the black, the screen's time
        ArmsFall(deathArms, deathArmAcc, dt);
        if (deathFin.which >= 0) {
            const DeathFinisher& fd = deathFins[deathFin.which]; auto e = enemyRt.find(deathFin.victim); if (e != enemyRt.end()) deathGlowAt = e->second.pos + V3{ 0, e->second.tall * 0.62, 0 };
            if (deathLight.on) deathLight.step(dt * 1.7, deathGlowAt);
            if (fd.glows >= 0 && deathFin.t * 24 >= fd.glows) deathGlow = std::min(1.f, deathGlow + (float)dt / 0.5f);
        }
        if (play.dead()) { deathShownT += dt; deathBlack = std::min(1.f, deathBlack + (float)dt / 0.9f); }
        else if (deathFin.which < 0) { deathShownT = 0; deathBlack = std::max(0.f, deathBlack - (float)dt / 0.9f); if (deathDropped || deathDark) DeathReset(); }
        if (play.dead() && deathShownT > kDeathWait && Playing() && (ActDown(Act::Jump) || ActDown(Act::Use) || ActDown(Act::Attack))) play.deadFor = 1e6;   // (a key: back at once)
    }

void App::DeathScreen(ImDrawList* dl) {   // the black, and the two lines (the developer's words)
        if (deathBlack <= 0.002f && !play.dead()) return; const float W = (float)rw, H = (float)rh, s = std::min(H / 1080.f, W / 1500.f); const ImVec2 c(vx + W * 0.5f, vy + H * 0.45f);
        const float k = deathBlack * deathBlack * (3 - 2 * deathBlack); dl->AddRectFilled(ImVec2(vx, vy), ImVec2(vx + W, vy + H), IM_COL32(0, 0, 0, (int)(255 * k)));
        if (!play.dead()) return;
        const float a = deathLine(deathShownT, 0), b = deathLine(deathShownT, 1);
        if (mechOn) { if (a > 0) SpacedText(dl, 76 * s, c, col(0xD8E6DE, a), "MECH DESTROYED", 0.12f); if (b > 0) SpacedText(dl, 28 * s, ImVec2(c.x, c.y + 110 * s), col(0xFFBE5A, b), "E: back to the start", 0.03f); return; }
        if (a > 0) SpacedText(dl, 84 * s, c, col(0xD8D6D2, a), "YOU HAVE PERISHED", 0.10f + 0.012f * (float)std::min(4.0, deathShownT));   // (it breathes apart, slowly)
        if (b > 0) { dl->AddLine(ImVec2(c.x - 170 * s * b, c.y + 74 * s), ImVec2(c.x + 170 * s * b, c.y + 74 * s), col(0x8A6A34, 0.8f * b), std::max(1.f, s)); SpacedText(dl, 32 * s, ImVec2(c.x, c.y + 116 * s), col(0xE0B463, b), "Find your light where you have lost it", 0.03f); }
        if (journeyFell && b > 0) SpacedText(dl, 24 * s, ImVec2(c.x, c.y + 190 * s), col(0x8A8780, b), "This journey is over.", 0.03f);
    }
