// app_ball_cables.cpp : part of App (app.h)
#include "app.h"

bool App::FreeSpotNear(V3 feet, double halfW, double height, V3& out) {
        double best = 1e9; bool found = false;
        for (int ring = 1; ring <= 8 && !found; ring++) {
            double r = ring * 0.1;
            for (int k = 0; k < 16; k++) {
                double a = k * 3.14159265358979 / 8; V3 off{ std::cos(a) * r, 0, std::sin(a) * r };
                for (double up : { 0.0, 0.25, 0.5 }) {
                    V3 p = feet + off + V3{ 0, up, 0 };
                    if (!world->boxFree(p, halfW, height)) continue;
                    if (!canSee(*world, feet + V3{ 0, std::min(0.3, height * 0.5), 0 }, p + V3{ 0, std::min(0.3, height * 0.5), 0 }, r + 1)) continue;   // (not through a wall)
                    double d = r + up * 1.5; if (d < best) { best = d; out = p; found = true; }
                }
            }
        }
        return found;
    }

void App::MorphFx(bool in) {   // an energy shell (collapsing onto the ball, or bursting from it), sparks, a flash of light, the HUD glowing
        const PlayerRules& r = game.player; morphFlash = (float)animTime; if (r.morphFx <= 0) return;
        V3 c = BallCentre(); double rad = std::max(0.3, (double)r.ballSize * 0.5); uint32_t col = r.morphColor;
        ImpactSphere sp; sp.pos = c; sp.color = col; sp.life = 0.45f; sp.radius = (float)(in ? rad * 2.6 : rad * 3.0); sp.inward = in; spheres.push_back(sp);
        ParticleSettings p = particlePreset("Sparks"); p.burst = (int)(40 * r.morphFx); p.color0 = 0xFFFFFF; p.color1 = col; p.speed = in ? 3.5f : 6; p.spread = 180; p.gravity = -4; p.life = 0.5f; p.collide = false; p.glow = 6; p.area = PArea::Sphere; p.areaSize = { rad, rad, rad };
        SpawnFx(p, c, { 0, 1, 0 });
        flashes.push_back({ c, 0.f, Linear(col) * (2.5 * r.morphFx), 5.0 });
        if (r.morphHudFx) {   // the visor's energy going too: sparks in front of where your eyes were
            V3 eye = player.feet + V3{ 0, game.player.eyeHeight, 0 }, fw = player.forward();
            ParticleSettings h = particlePreset("Sparks"); h.burst = (int)(30 * r.morphFx); h.color0 = 0xFFFFFF; h.color1 = col; h.speed = 2.5f; h.spread = 180; h.gravity = 0; h.life = 0.4f; h.collide = false; h.glow = 5; h.size0 = 0.03f; h.size1 = 0.01f;
            h.area = PArea::Box; h.areaSize = { 0.5, 0.3, 0.05 }; SpawnFx(h, eye + fw * 0.7, fw * -1.0);
        }
    }

float App::MorphHudGlow() const {   // the HUD flaring up as you morph (fades in 0.6 s)
        if (!game.player.morphHudFx || game.player.morphFx <= 0) return 0;
        float t = (float)animTime - morphFlash; if (t < 0 || t > 0.6f) return 0; return (1 - t / 0.6f) * (1 - t / 0.6f) * game.player.morphFx;
    }

void App::WaterSplash(V3 at, float strength, bool shot) {
        splashes.push_back({ at, 0.f }); if (splashes.size() > 8) splashes.erase(splashes.begin());
        ParticleSettings p = particlePreset("Drips"); p.rate = 0; p.burst = (int)(10 + 30 * strength); p.burstEvery = 99; p.speed = 2.5f + 3.5f * strength; p.speedVar = 1.5f; p.spread = 35;
        p.dir = { 0, 1, 0 }; p.gravity = -14; p.life = 0.8f; p.size0 = 0.06f; p.size1 = 0.03f; p.color0 = 0xE8F4FF; p.color1 = 0x9CC8E8; p.glow = 0; p.collide = false;
        SpawnFx(p, at + V3{ 0, 0.05, 0 }, { 0, 1, 0 });
        if (shot) PlaySoundIn(SND_WORLD, playerSounds.shotWater, std::clamp(0.5f + strength * 0.5f, 0.f, 1.f), &at);
    }

void App::UpdateWater(double dt) {
        for (SplashRt& s : splashes) s.t += (float)dt; splashes.erase(std::remove_if(splashes.begin(), splashes.end(), [](const SplashRt& s) { return s.t > 2.5f; }), splashes.end());
        bool feet = playMode && world && world->liquidAt(player.feet + V3{ 0, 0.1, 0 }) == 1;
        bool head = playMode && world && world->liquidAt(player.eye()) == 1;
        if (playMode && feet != feetWet) {   // in or out: a splash where the surface is
            V3 at = player.feet; for (int k = 0; k < 24 && world->liquidAt(at + V3{ 0, 0.1, 0 }) == 1; k++) at.y += 0.25;
            float sp = (float)std::min(1.0, std::fabs(player.vel.y) / 12.0);
            if (feet) { WaterSplash(at, 0.4f + sp, false); PlaySoundIn(SND_MOVEMENT, playerSounds.waterIn, 0.6f + 0.4f * sp); }
            else { WaterSplash(at, 0.3f, false); PlaySoundIn(SND_MOVEMENT, playerSounds.waterOut); }
        }
        if (head) visorWet = 0; else if (headWet && playMode) visorWet = 1;   // up out of the water: the visor is covered in drops ...
        visorWet = std::max(0.f, visorWet - (float)dt / 4.5f);                 // ... that dry off over a few seconds
        {   // rain: drops come and go while you stand in it (not under a roof) - more when you look up, fewer looking down
            float look = 0.35f + 0.65f * std::clamp(0.5f + glass.lookUp * 0.9f, 0.f, 1.f);
            float want = playMode && !head ? std::clamp(weather.now.rain * camOpen * 1.4f * look, 0.f, 1.f) : 0.f;
            visorRain += (want - visorRain) * std::min(1.f, (float)dt * 1.5f);
        }
        if (playMode) {   // the rest on the glass: steam (from emitters that fog the visor), the cold, a bright flash
            V3 eye = player.eye(); float steam = 0;
            for (auto& kv : emitters) {
                const ParticleEmitter& e = kv.second; if (e.s.fogsVisor <= 0) continue;
                for (const Particle& p : e.ps) {
                    ParticleLook l = lookOf(e, p); V3 d = l.pos - eye; double r = std::max(0.3, (double)l.size * 0.6);
                    double dd = d.x * d.x + d.y * d.y + d.z * d.z; if (dd < r * r) steam = std::max(steam, e.s.fogsVisor * std::clamp(l.a * 2.5f, 0.f, 1.f) * (float)(1 - std::sqrt(dd) / r * 0.5));
                }
            }
            const EnvLook& E = envState.now; float cold = E.cold > 0.5f ? std::clamp(E.cold, 0.f, 1.f) * 0.55f * (0.5f + 0.5f * camOpen) * E.atmosphere : 0.f;
            double yawRate = glassYawKnown && dt > 1e-5 ? std::remainder(player.yaw - glassYawLast, 6.283185307) / dt * 57.29578 : 0.0;
            glassYawLast = player.yaw; glassYawKnown = true;
            glass.update(dt, steam, cold, weather.flash * envState.now.atmosphere, head, (float)(player.pitch * 57.29578), (float)yawRate);
        } else if (glassYawKnown) { glass.clear(); glassYawKnown = false; }
        feetWet = feet; headWet = head;
        UpdateMuffle(dt, head && !paused);
        if (head && !paused && !playerSounds.underwater.empty()) {
            if (!underVoice) if (const SoundUse* u = playerSounds.underwater.pick(soundSeed)) { underUse = *u; int c = soundCat; soundCat = SND_MENUS; underVoice = PlaySound(underUse, 0.02f, nullptr, TAG_UNDERWATER, true); soundCat = c; }
            if (underVoice) underVoice->SetVolume(underUse.volume * CatVolume(SND_WORLD));
        } else if (underVoice) { StopSounds(TAG_UNDERWATER); underVoice = nullptr; }
    }

V3 App::GrappleFrom() {   // the arm cannon's muzzle (as it shows on screen)
        V3 from = player.eye() + player.forward() * 0.6;
        if (const Beam* b = CurrentBeam()) { V3 m; if (CannonWorld(*b, b->muzzle.pos, m)) from = m; }
        return from;
    }

V3 App::GrappleTargetPos(const GrappleRt& g) {   // where its target is now (enemies move)
        if (g.what == 3 || g.what == 4 || (g.state == 1 && g.has && g.obj && !g.what)) {
            auto it = enemyRt.find(g.obj);
            if (it != enemyRt.end()) for (const WorldObject& o : objects) if (o.id == g.obj && o.kind == ObjKind::Enemy) { if (const EnemyType* t = enemies.find(o.enemyType)) { Box3 b = enemyBox(it->second, *t); return (b.lo + b.hi) * 0.5; } }
        }
        return g.anchor;
    }

bool App::GrappleFind(GrappleRt& g) {   // the grapple point or enemy nearest the crosshair (within about 9 degrees, in reach, in sight)
        V3 eye = player.eye(), ad = AimDir(); double best = GRAP_CONE;
        for (const WorldObject& o : objects) {
            V3 p; double reach;
            if (o.kind == ObjKind::GrapplePoint) { if (Hid(o.id)) continue; p = o.pos + V3{ 0, 0.5, 0 }; reach = o.grapple.reach; }
            else if (o.kind == ObjKind::Enemy) {
                auto it = enemyRt.find(o.id); if (it == enemyRt.end() || !it->second.alive()) continue;
                const EnemyType* t = enemies.find(o.enemyType); if (!t || t->grapple == 2) continue;
                Box3 b = enemyBox(it->second, *t); p = (b.lo + b.hi) * 0.5; reach = GRAP_RANGE;
            } else continue;
            V3 d = p - eye; double L = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z); if (L < 0.5 || L > reach) continue;
            double cs = (d.x * ad.x + d.y * ad.y + d.z * ad.z) / L; if (cs < best) continue;
            if (!canSee(*world, eye, p, L + 0.5)) continue;
            best = cs; g.has = true; g.obj = o.id; g.anchor = p; g.what = 0;
        }
        return g.has;
    }

void App::DrawGrappleMarker(ImDrawList* dl) {   // where a press of the Grapple Beam would latch: a small spinning hook ring (and a line while latched)
        if (!playMode || paused || mapOpen || hideHud || player.ball || !HasItemType(ItemType::GrappleBeam)) return;
        float ui = settings.uiScale, t = (float)uiClock; ImVec2 p;
        if (grap.state == 2 && Project(grap.anchor, p)) { dl->AddCircle(p, 13 * ui, IM_COL32(127, 232, 255, 220), 24, 2.5f * ui); return; }
        if (grap.state != 0) return;
        GrappleRt g; if (!GrappleFind(g)) { grapHintObj = 0; return; }
        if (g.obj != grapHintObj) { grapHintObj = g.obj; grapHintAge = 0; } grapHintAge += ImGui::GetIO().DeltaTime;
        if (!Project(g.anchor, p)) return;
        float in = std::clamp((float)grapHintAge / 0.15f, 0.f, 1.f), R = (16 + (1 - in) * 14) * ui; ImU32 k = IM_COL32(127, 232, 255, (int)(200 * in + 40));
        for (int i = 0; i < 4; i++) { float a0 = t * 2.2f + i * 1.5708f; dl->PathArcTo(p, R, a0, a0 + 0.9f, 10); dl->PathStroke(k, 0, 2.f * ui); }   // four arcs, turning
        dl->AddCircleFilled(p, 2.5f * ui, k);
    }

void App::GrappleLetGo(bool fling) {
        if (grap.state == 2) {
            if (fling && grap.what == 1) player.vel.y = std::max(player.vel.y, 0.0) + 5.5;   // (jumping off a swing: up and on)
            if (grap.what == 3) grapStun[grap.obj] = 1.6f;   // (a pulled enemy: dizzy a moment longer)
            if (grap.what == 4) grapStun.erase(grap.obj);
            PlaySoundIn(SND_WEAPONS, playerSounds.grappleLetGo);
        }
        if (grap.state != 0) grap.state = 3;
        if (grapVoice) { StopSounds(TAG_GRAPPLE); grapVoice = nullptr; }
    }

void App::UpdateGrapple(double dt, const Controls& c) {
        bool can = !kZS && playMode && Playing() && !play.dead() && !player.ball && HasItemType(ItemType::GrappleBeam);   // (ZS-Engine: no grapple)
        bool held = can && ActDown(Act::Grapple), pressed = held && !grapPrev; grapPrev = held;
        bool jumpNow = c.jump && !grapJumpPrev; grapJumpPrev = c.jump;
        V3 from = GrappleFrom();
        if (!can && grap.state != 0) { GrappleLetGo(false); grap.state = 0; return; }
        if (grap.state == 0 && pressed) {   // fire: at the grapple point or enemy nearest the crosshair (within a few degrees), else straight
            GrappleRt g; g.state = 1; g.dir = AimDir(); g.out = 0; GrappleFind(g);
            if (g.has) { V3 d = g.anchor - from; double L = std::max(1e-3, std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z)); g.dir = d * (1 / L); }
            g.tip = from; grap = g;
            PlaySoundIn(SND_WEAPONS, playerSounds.grappleFire);
        }
        if (grap.state == 1) {   // flying out
            if (!held) { grap.state = 3; }
            else {
                double step = GRAP_SPEED * dt;
                if (grap.has) {
                    V3 tp = GrappleTargetPos(grap); V3 d = tp - from; double L = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
                    grap.dir = L > 1e-3 ? d * (1 / L) : grap.dir; grap.out = std::min(grap.out + step, L); grap.tip = from + grap.dir * grap.out;
                    if (grap.out >= L - 0.05) {   // there: latch on
                        const WorldObject* o = nullptr; for (const WorldObject& q : objects) if (q.id == grap.obj) { o = &q; break; }
                        if (!o) grap.state = 3;
                        else {
                            grap.state = 2; grap.anchor = tp; grap.t = 0;
                            if (o->kind == ObjKind::GrapplePoint) {
                                grap.what = o->grapple.mode == 1 ? 2 : 1;
                                V3 dm = PlayerMiddle() - tp; grap.rope = std::sqrt(dm.x * dm.x + dm.y * dm.y + dm.z * dm.z);
                                if (o->grapple.length > 0) grap.len = o->grapple.length; else grap.len = grap.rope;
                            } else {
                                const EnemyType* t = enemies.find(o->enemyType); grap.what = t && t->grapple == 1 ? 4 : 3;
                                grapStun[grap.obj] = 99;   // (held: it doesn't move on its own)
                            }
                            SpawnFx(particlePreset("Impact"), tp, grap.dir * -1, 0x7FE8FF);
                            PlaySoundIn(SND_WEAPONS, playerSounds.grappleLatch, 1, &tp);
                            if (!grapVoice) if (const SoundUse* u = playerSounds.grappleHum.pick(soundSeed)) { grapUse = *u; grapVoice = PlaySoundIn(SND_WEAPONS, grapUse, 1, nullptr, TAG_GRAPPLE, true); }
                        }
                    }
                } else {   // straight: a block marked breakable by the Grapple Beam is torn out, anything else stops it
                    Hit h; double prev = grap.out; grap.out += step;
                    if (world->raycast(from + grap.dir * prev, grap.dir, step, h)) {
                        grap.tip = from + grap.dir * (prev + h.t);
                        const std::string* br = breakables.breaker(h.x, h.y, h.z);
                        if (br && *br == "Grapple") { grap.state = 2; grap.what = 5; grap.bx = h.x; grap.by = h.y; grap.bz = h.z; grap.anchor = grap.tip; grap.t = 0; PlaySoundIn(SND_WEAPONS, playerSounds.grappleLatch, 1, &grap.tip); }
                        else { SpawnFx(particlePreset("Impact"), grap.tip, grap.dir * -1, 0x7FE8FF); grap.state = 3; grap.out = prev + h.t; }
                    } else { grap.tip = from + grap.dir * grap.out; if (grap.out >= GRAP_RANGE) grap.state = 3; }
                }
            }
        }
        if (grap.state == 2) {   // latched
            grap.t += dt;
            if (!held) GrappleLetGo(false);
            else if (grap.what == 1 && jumpNow) GrappleLetGo(true);
            else {
                V3 mid = PlayerMiddle();
                if (grap.what == 1) {   // swing: a rope - never further than its length (reeling in to a set length), gravity and your steering do the rest
                    grap.rope += (grap.len - grap.rope) * std::min(1.0, dt * 3);
                    V3 d = mid - grap.anchor; double L = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
                    if (L > 1e-3) {
                        V3 n = d * (1 / L); double vr = player.vel.x * n.x + player.vel.y * n.y + player.vel.z * n.z;
                        if (L >= grap.rope - 0.02) {
                            if (vr > 0) player.vel = player.vel - n * vr;                         // the rope holds
                            if (L > grap.rope) player.vel = player.vel - n * ((L - grap.rope) * 6); // (pulled back to its length; by speed, so walls still stop you)
                        }
                    }
                } else if (grap.what == 2 || grap.what == 4) {   // pulled there
                    if (grap.what == 4) grap.anchor = GrappleTargetPos(grap);
                    V3 d = grap.anchor - mid; double L = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
                    if (L < (grap.what == 4 ? 2.2 : 1.4) || grap.t > 3) { player.vel = player.vel * 0.35; player.vel.y = std::max(player.vel.y, 4.0); GrappleLetGo(false); }
                    else player.vel = d * (std::min(20.0, 4 + grap.t * 40) / L);
                } else if (grap.what == 3) {   // an enemy pulled to you
                    auto it = enemyRt.find(grap.obj);
                    if (it == enemyRt.end() || !it->second.alive()) GrappleLetGo(false);
                    else {
                        EnemyState& es = it->second; V3 d = mid - GrappleTargetPos(grap); double L = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
                        if (L < 2.2 || grap.t > 2.5) GrappleLetGo(false);
                        else { double sp = std::min(16.0, 3 + grap.t * 40) * dt; es.pos = es.pos + d * (std::min(sp, L - 2.0) / L); es.vel = { 0, 0, 0 }; es.attached = false; }
                    }
                    grap.anchor = GrappleTargetPos(grap);
                } else if (grap.what == 5) {   // a block torn out
                    if (grap.t > 0.35) { TryBreak(grap.bx, grap.by, grap.bz, "Grapple", false, false); GrappleLetGo(false); }
                }
                if (grap.state == 2) grap.tip = grap.anchor;
            }
        }
        if (grap.state == 3) {   // coming back to the cannon
            V3 d = grap.tip - from; double L = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
            double nl = L - GRAP_SPEED * 1.3 * dt;
            if (nl <= 0.05) grap.state = 0; else grap.tip = from + d * (nl / L);
        }
        if (grapVoice && grap.state != 2) { StopSounds(TAG_GRAPPLE); grapVoice = nullptr; }
        if (grapVoice) grapVoice->SetVolume(grapUse.volume * CatVolume(SND_WEAPONS));
    }

void App::ToggleBall() {
        if (kZS) return;   // (ZS-Engine: no morph ball)
        if (!playMode || play.dead()) return;
        if (!player.ball) {
            if (!HasMorphBall()) { Toast(game.player.morphBall == 0 ? "No morph ball in this game" : "You have not found the Morph Ball yet"); return; }
            player.ball = true; player.applySize(game.player); ballCamSet = false; PlaySoundIn(SND_MOVEMENT, playerSounds.morph);
            if (!world->boxFree(player.feet, player.halfW, player.height)) { V3 to; if (FreeSpotNear(player.feet, player.halfW, player.height, to)) player.feet = to; }   // a ball bigger than you: pushed out of the walls
            MorphFx(true); bodyMorphIn = animTime;
            StopChargeTimeline(); chargeTlOn = false; weapState.charging = false; weapState.charge = 0;
        } else {
            PlayerRules r = game.player; Player stand = player; stand.ball = false; stand.applySize(r);
            V3 at = player.feet;
            if (!world->boxFree(at, stand.halfW, stand.height) && !FreeSpotNear(player.feet, stand.halfW, stand.height, at)) { Toast("No room to stand up here"); return; }   // a little off a wall or a step: pushed to where you fit
            player.feet = at; player.ball = false; player.applySize(game.player);
            if (!playerSounds.unmorph.empty()) PlaySoundIn(SND_MOVEMENT, playerSounds.unmorph); else PlaySoundIn(SND_MOVEMENT, playerSounds.morph, 0.8f);
            MorphFx(false); bodyMorphOut = animTime;
        }
    }

void App::BreakBlock(int x, int y, int z) {
        BlockId was = world->get(x, y, z); if (was == AIR) return;
        broken.push_back({ x, y, z, was }); world->set(x, y, z, AIR);
        V3 c{ x + 0.5, y + 0.5, z + 0.5 };
        ParticleSettings d = particlePreset("Impact"); d.burst = 40; d.color0 = 0xB0A898; d.color1 = 0x605850; d.glow = 0.3f; d.shape = PShape::Pixel; d.size0 = 0.09f; d.size1 = 0.05f; d.areaSize = { 0.5, 0.5, 0.5 }; d.area = PArea::Box; SpawnFx(d, c, { 0, 1, 0 });
        ParticleSettings sm = particlePreset("Smoke"); sm.rate = 0; sm.burst = 10; sm.burstEvery = 99; SpawnFx(sm, c, { 0, 1, 0 });
        PlaySound(playerSounds.crumble, 1, &c);
    }

bool App::TryBreak(int x, int y, int z, const std::string& weapon, bool missile, bool charged) {
        const std::string* br = breakables.breaker(x, y, z); if (!br || !breaksWith(*br, weapon, missile, charged)) return false;
        BreakBlock(x, y, z); return true;
    }

void App::DropBomb() {
        if (!HasBombs()) { if (game.player.bombs == 2) Toast("You have not found the Bombs yet"); return; }
        if ((int)bombsOut.size() >= std::max(1, game.player.bombsAtOnce)) return;
        ParticleSettings p = particlePreset("Charge"); p.color0 = 0xFFFFFF; p.color1 = 0xFFC040; p.areaSize = { 0.06, 0.06, 0.06 }; p.rate = 40; p.size1 = 0.06f;
        bombsOut.push_back({ BallCentre(), std::max(0.1f, game.player.bombFuse), ParticleEmitter(p, (uint32_t)(GetTickCount() + bombsOut.size())) });
        PlaySoundIn(SND_MOVEMENT, playerSounds.bomb);
    }

void App::DropPowerBomb() {   // rolled up, F (the missile key): a Power Bomb (one at a time)
        if (!itemFx.powerBombs) return;
        for (const Bomb& b : bombsOut) if (b.power) return;
        int& n = inv.counts[items.powerBombCounter]; if (n <= 0) { Toast("No " + items.powerBombCounter + " left"); GameSnd(&PlayerSounds::empty, SND_WEAPONS); return; }
        n--;
        ParticleSettings p = particlePreset("Charge"); p.color0 = 0xFFFFFF; p.color1 = 0xFFF0A0; p.areaSize = { 0.1, 0.1, 0.1 }; p.rate = 60; p.size1 = 0.09f;
        Bomb b{ BallCentre(), itemFx.pbFuse, ParticleEmitter(p, (uint32_t)(GetTickCount() + 99)) }; b.power = true; bombsOut.push_back(b);
        PlaySoundIn(SND_MOVEMENT, playerSounds.bomb);
    }

void App::BombEnemies(V3 at, double reach, float dmg, const char* what) {
        std::vector<uint32_t> hit;
        for (auto& kv : enemyRt) {
            if (!kv.second.alive()) continue; const EnemyType* et = enemies.find(kv.second.type); if (!et) continue; Box3 b = enemyBox(kv.second, *et);
            V3 c{ std::clamp(at.x, b.lo.x, b.hi.x), std::clamp(at.y, b.lo.y, b.hi.y), std::clamp(at.z, b.lo.z, b.hi.z) }, d = c - at;
            if (d.x * d.x + d.y * d.y + d.z * d.z <= (reach + 0.3) * (reach + 0.3)) hit.push_back(kv.first);
        }
        for (uint32_t id : hit) DamageEnemy(id, dmg, what, false, false, true, at);
    }

void App::Explode(V3 at, bool power) {   // a bomb (or a Power Bomb) goes off
        if (power) {
            double reach = itemFx.pbReach;
            ParticleSettings b = particlePreset("Impact"); b.burst = 160; b.speed = 14; b.color0 = 0xFFFFFF; b.color1 = 0xFFE080; b.size0 = 0.14f; SpawnFx(b, at, { 0, 1, 0 });
            flashes.push_back({ at, 0, { 6.0, 5.0, 3.0 }, (float)(reach * 3) });
            AddSphere(at, itemFx.pbSphere, 0xFFF4C0, 1.4f);
            PlaySoundIn(SND_MOVEMENT, playerSounds.boom, 1, &at);
            BombChips(at, 4.5f, 8);
            for (auto& p : blocksInReach(at, reach)) { TryBreak(p[0], p[1], p[2], "Power Bomb", false, false); TryBreak(p[0], p[1], p[2], "Bomb", false, false); }
            BombEnemies(at, reach, 60, "Power Bomb"); PhysBlast(at, reach * 1.3, 30); CableBlast(at, reach * 1.5, 25); BombBreakables(at, reach, 60, true);
            for (WorldObject& o : objects) {   // Power Bomb (and bomb) doors
                if (o.kind != ObjKind::Door || (o.door.openedBy != "Power Bomb" && o.door.openedBy != "Bomb") || Gone(o)) continue;
                FrameRef f = ModelOf(o); if (!f) continue; Box3 fb = fieldBox(o, *f, OpeningOf(o.model));
                V3 c{ std::clamp(at.x, fb.lo.x, fb.hi.x), std::clamp(at.y, fb.lo.y, fb.hi.y), std::clamp(at.z, fb.lo.z, fb.hi.z) }, d = c - at;
                if (d.x * d.x + d.y * d.y + d.z * d.z <= (reach + 0.4) * (reach + 0.4) && DoorNow(o).blocks()) doorRt[o.id].shoot(0.5f, 0.5f);
            }
            for (const WorldObject& o : objects) {
                if (o.name.empty() || Gone(o) || o.kind == ObjKind::Trigger) continue;
                FrameRef f = ModelOf(o); if (!f) continue; Box3 bb = objectBounds(o, *f); double g = reach;
                if (at.x > bb.lo.x - g && at.x < bb.hi.x + g && at.y > bb.lo.y - g && at.y < bb.hi.y + g && at.z > bb.lo.z - g && at.z < bb.hi.z + g) Signal(When::Shot, o.name);
            }
            return;
        }

        ParticleSettings b = particlePreset("Impact"); b.burst = 70; b.speed = 6; b.color0 = 0xFFFFE0; b.color1 = 0xFF9020; b.size0 = 0.08f; SpawnFx(b, at, { 0, 1, 0 });
        ParticleSettings f = particlePreset("Fire"); f.rate = 0; f.burst = 30; f.burstEvery = 99; f.life = 0.4f; SpawnFx(f, at, { 0, 1, 0 });
        flashes.push_back({ at, 0, { 3.0, 1.8, 0.6 }, 7 });
        AddSphere(at, game.player.bombSphere, 0xFFB850, 0.5f);
        PlaySoundIn(SND_MOVEMENT, playerSounds.boom, 1, &at);
        double reach = std::max(0.3f, game.player.bombReach);
        BombChips(at, 2.2f, 3);
        for (auto& p : blocksInReach(at, reach)) TryBreak(p[0], p[1], p[2], "Bomb", false, false);
        BombEnemies(at, reach, 15, "Bomb"); PhysBlast(at, reach + 1.2, 7); CableBlast(at, reach + 1.5, 9); BombBreakables(at, reach, 15, false);
        if (player.ball) { double up = bombLift(at, BallCentre(), reach + 0.35, game.player.bombJumpSpeed()); if (up > 0) { player.vel.y = std::max(player.vel.y, up); player.onGround = false; } }
        for (WorldObject& o : objects) {   // bomb doors
            if (o.kind != ObjKind::Door || o.door.openedBy != "Bomb" || Gone(o)) continue;
            FrameRef f = ModelOf(o); if (!f) continue; Box3 fb = fieldBox(o, *f, OpeningOf(o.model));
            V3 c{ std::clamp(at.x, fb.lo.x, fb.hi.x), std::clamp(at.y, fb.lo.y, fb.hi.y), std::clamp(at.z, fb.lo.z, fb.hi.z) }, d = c - at;
            if (d.x * d.x + d.y * d.y + d.z * d.z <= (reach + 0.4) * (reach + 0.4) && DoorNow(o).blocks()) doorRt[o.id].shoot(0.5f, 0.5f);
        }
        for (const WorldObject& o : objects) {   // "when something is shot" counts bombs too
            if (o.name.empty() || Gone(o) || o.kind == ObjKind::Trigger) continue;
            FrameRef f = ModelOf(o); if (!f) continue; Box3 b = objectBounds(o, *f); double g = reach * 0.6;
            if (at.x > b.lo.x - g && at.x < b.hi.x + g && at.y > b.lo.y - g && at.y < b.hi.y + g && at.z > b.lo.z - g && at.z < b.hi.z + g) Signal(When::Shot, o.name);
        }
    }

void App::UpdateBall(double dt) {   // bombs tick, flashes fade, and the ball turns as it rolls
        for (Bomb& b : bombsOut) { b.fuse -= (float)dt; b.fx.update(dt, b.pos, 0, nullptr, b.fuse > 0); }
        for (size_t i = 0; i < bombsOut.size();) { if (bombsOut[i].fuse <= 0) { V3 at = bombsOut[i].pos; bool pw = bombsOut[i].power; fx.push_back(bombsOut[i].fx); bombsOut.erase(bombsOut.begin() + i); Explode(at, pw); } else i++; }
        for (Flash& f : flashes) f.t += (float)dt;
        flashes.erase(std::remove_if(flashes.begin(), flashes.end(), [](const Flash& f) { return f.t > 0.35f; }), flashes.end());
        double sp = std::sqrt(player.vel.x * player.vel.x + player.vel.z * player.vel.z);
        bool rolling = playMode && player.ball && sp > 0.3;
        if (player.ball) {
            if (sp > 1e-4) ballHeading = V3{ player.vel.x / sp, 0, player.vel.z / sp };
            else if (std::fabs(ballHeading.x) + std::fabs(ballHeading.z) < 1e-6) ballHeading = V3{ std::sin(player.yaw), 0, std::cos(player.yaw) };
            RollBall(ballAx, ballAy, ballAz, ballHeading, sp, dt, game.player);
        }
        {   // the tail: from the trail point while it rolls
            const PlayerRules& r = game.player; ballTrailFx.s = BallTrailLook(r, sp);
            V3 tp = BallTrailPoint(r, BallCentre(), ballHeading);
            ballTrailFx.update(dt, tp, 0, nullptr, rolling && r.ballTrail && r.trailStyle != 1);
            double keep = std::max(0.05f, r.trailLife) * (r.ribbonStreaks ? 1.5 : 1.0);
            for (RibbonPt& p : ballRibbon) p.age += dt;
            while (!ballRibbon.empty() && ballRibbon.front().age > keep) ballRibbon.erase(ballRibbon.begin());
            if (rolling && r.ballTrail && r.trailStyle != 0) {
                ballRibbon.push_back({ tp, 0 }); if (ballRibbon.size() > 500) ballRibbon.erase(ballRibbon.begin());
            }
        }
    }

void App::RollBall(V3& ax, V3& ay, V3& az, V3 heading, double speed, double dt, const PlayerRules& r) {
        double rad = std::max(0.05, r.ballSize * 0.5);
        V3 axis = Norm(cross({ 0, 1, 0 }, heading));
        auto turn = [](V3& x, V3& y, V3& z, V3 k, double a) {
            double c = std::cos(a), s = std::sin(a);
            auto rot = [&](V3 v) { V3 kxv = cross(k, v); double kd = k.x * v.x + k.y * v.y + k.z * v.z; return v * c + kxv * s + k * (kd * (1 - c)); };
            x = Norm(rot(x)); y = Norm(rot(y)); z = Norm(cross(x, y)); y = cross(z, x);
        };
        if (speed > 1e-4) turn(ax, ay, az, axis, speed * dt / rad);
        if (r.ballBalance > 0 && speed > 0.05) {   // balancing: the axle (in the model's own directions) comes round to the rolling axis (the nearer end)
            V3 m = Norm(r.ballAxle), a = Norm(ax * m.x + ay * m.y + az * m.z);
            V3 t = (a.x * axis.x + a.y * axis.y + a.z * axis.z) < 0 ? axis * -1.0 : axis;
            V3 c = cross(a, t); double sn = std::sqrt(c.x * c.x + c.y * c.y + c.z * c.z), cs = a.x * t.x + a.y * t.y + a.z * t.z;
            double k = 1 - std::exp(-r.ballBalance * dt * std::min(1.0, speed / 2.0));
            if (sn > 1e-6) turn(ax, ay, az, c * (1 / sn), std::atan2(sn, cs) * k);
        }
    }

V3 App::BallTrailPoint(const PlayerRules& r, V3 centre, V3 heading) {   // behind, up, to the side of the ball's middle
        V3 side = Norm(cross({ 0, 1, 0 }, heading));
        return centre - heading * r.trailPoint.x + V3{ 0, r.trailPoint.y, 0 } + side * r.trailPoint.z;
    }

ParticleSettings App::BallTrailLook(const PlayerRules& r, double speed) {
        ParticleSettings p = particlePreset("Beam trail");
        p.rate = (float)std::clamp(40 + speed * 18, 40.0, 260.0); p.life = std::max(0.05f, r.trailLife); p.lifeVar = p.life * 0.25f;
        p.size0 = std::max(0.01f, r.trailSize); p.size1 = 0; p.color0 = r.trailColor; p.color1 = r.trailColor; p.speed = 0.2f; p.speedVar = 0.15f;
        return p;
    }

V3 App::RibbonSide(int facing, V3 d, V3 view, V3 prev) {
        auto nrm = [&](V3 v) { double l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); return l > 1e-9 ? v * (1 / l) : prev; };
        double dl = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z); if (dl < 1e-9) return prev; d = d * (1 / dl);
        if (facing == 1) { V3 up{ 0, 1, 0 }; return nrm(up - d * d.y); }
        if (facing == 2) return nrm(cross({ 0, 1, 0 }, d));
        return nrm(cross(view, d));
    }

V3 App::BallPivotIn(const ModelFrame& m) const {
        double big = std::max({ m.sx, m.sy, m.sz });
        return V3{ 0, m.sy * 0.5, 0 } + game.player.ballPivot * big;
    }

void App::BallCamera(V3& eye, V3& fwd) {
        V3 c = BallCentre(); double cp = std::clamp(player.pitch, -1.1, 0.4);
        V3 d{ std::sin(player.yaw) * std::cos(cp), std::sin(cp), std::cos(player.yaw) * std::cos(cp) };
        double dist = 2.6 + game.player.ballSize; V3 want = c - d * dist + V3{ 0, 0.5 + game.player.ballSize * 0.3, 0 };
        V3 e = want - c; double L = std::sqrt(e.x * e.x + e.y * e.y + e.z * e.z); e = e * (1 / std::max(1e-6, L));
        Hit h; if (world->raycast(c, e, L, h)) want = c + e * std::max(0.25, h.t - 0.25);
        if (!ballCamSet) { ballCamEye = want; ballCamSet = true; }
        ballCamEye = ballCamEye + (want - ballCamEye) * 0.35;
        eye = ballCamEye; fwd = Norm(c + V3{ 0, 0.25, 0 } - eye);
    }

void App::HeroControls(Controls& c, bool lockedOn) {   // ZS-Engine: what the keys make the hero do (with his body model; without one, the plain jump)
        heroLocked = lockedOn;
        bool fg = GetForegroundWindow() == hwnd || (bench.replay && bench.on);
        bool jumpDown = c.jump, dodgeDown = fg && Playing() && ActDown(Act::Dodge);
        heroCrouch = fg && Playing() && ActDown(Act::Crouch) && !play.dead();
        if (heroCrouch) c.sneak = true;
        const MeshModel* m = nullptr;
        if (heroAnimOn) { auto mi = meshModels.find(game.player.bodyModel); if (mi != meshModels.end()) m = &mi->second; }
        if (m) {
            bool jumpEdge = jumpDown && !heroJumpPrev;
            c.jump = heroSt.pushOffNow && player.onGround; heroSt.pushOffNow = false;   // (the jump goes up when the clip pushes off)
            if (jumpEdge && player.onGround && !heroRollOn && !play.dead()) { heroJump(*m, heroClips, heroSt); if (heroSt.pushOffNow) { c.jump = true; heroSt.pushOffNow = false; } }
            if (dodgeDown && !heroDodgePrev && player.onGround && !heroRollOn && !play.dead()) {   // a roll: the way the keys point (or the way he faces)
                V3 fw{ std::sin(player.yaw), 0, std::cos(player.yaw) }, rt{ fw.z, 0, -fw.x };
                V3 d = fw * (double)((c.forward ? 1 : 0) - (c.back ? 1 : 0)) + rt * (double)((c.right ? 1 : 0) - (c.left ? 1 : 0));
                double dl = std::sqrt(d.x * d.x + d.z * d.z);
                if (dl < 1e-6) d = { std::sin(heroYaw), 0, std::cos(heroYaw) }; else d = d * (1 / dl);
                int dir = 0;
                if (lockedOn) {   // locked on he keeps facing the target: sideways keys roll to the side
                    V3 hf{ std::sin(heroYaw), 0, std::cos(heroYaw) }, hr{ hf.z, 0, -hf.x };
                    double side = d.x * hr.x + d.z * hr.z, fwd = d.x * hf.x + d.z * hf.z;
                    if (std::fabs(side) > std::fabs(fwd)) dir = side > 0 ? 1 : -1;
                    else if (fwd < 0) heroYaw = std::atan2(d.x, d.z);   // (backwards: he turns and rolls away)
                } else heroYaw = std::atan2(d.x, d.z);   // (he turns at once and rolls that way)
                if (heroRoll(*m, heroClips, heroSt, dir)) heroRollDir = d;
            }
            if (heroRollOn) { c.push = true; c.pushVel = heroRollVel; c.jump = false; }
        }
        heroJumpPrev = jumpDown; heroDodgePrev = dodgeDown;
    }

void App::HeroCamera(V3& eye, V3& fwd) {   // behind and above the hero's head, looking where the mouse looks; a wall in between pulls it in
        double dt = std::clamp((double)ImGui::GetIO().DeltaTime, 0.0, 0.1);
        V3 head = player.feet + V3{ 0, std::max(0.5f, game.player.eyeHeight) * 0.97, 0 };
        double cp = std::clamp(player.pitch, -1.25, 1.1);
        V3 d{ std::sin(player.yaw) * std::cos(cp), std::sin(cp), std::cos(player.yaw) * std::cos(cp) };
        V3 want = head - d * (double)heroCamDist + V3{ 0, 0.45, 0 };
        V3 e = want - head; double L = std::sqrt(e.x * e.x + e.y * e.y + e.z * e.z); e = e * (1 / std::max(1e-6, L));
        Hit h; if (world->raycast(head, e, L, h)) want = head + e * std::max(0.3, h.t - 0.3);
        if (!heroCamSet) { heroCamEye = want; heroCamSet = true; }
        V3 dv = want - heroCamEye; double dd = std::sqrt(dv.x * dv.x + dv.y * dv.y + dv.z * dv.z);
        if (dd > 6) heroCamEye = want;                                        // (a teleport, a respawn: straight there)
        else heroCamEye = heroCamEye + dv * std::min(1.0, dt * 16);           // (follows quickly, never jerky)
        { V3 c = heroCamEye - head; double cl = std::sqrt(c.x * c.x + c.y * c.y + c.z * c.z);   // (and never stays behind a wall it slid past)
          if (cl > 1e-3) { Hit h2; V3 cd = c * (1 / cl); if (world->raycast(head, cd, cl, h2)) heroCamEye = head + cd * std::max(0.3, h2.t - 0.3); } }
        eye = heroCamEye; fwd = Norm(d);
    }

void App::DrawBall(int pass, V3 cam) {
        if (!playMode || !player.ball) return;
        const std::string& model = game.player.ballModel.empty() ? std::string("@morph-ball") : game.player.ballModel;
        FrameRef m = ModelNamed(model); if (!m) return;
        double s = game.player.ballSize / std::max(0.05, std::max({ m->sx, m->sy, m->sz }));   // scaled so its biggest side is the ball size
        V3 pv = BallPivotIn(*m); DrawModelAxes(pass, model, BallCentre(), ballAx * s, ballAy * s, ballAz * s, cam, &pv);
    }

void App::BeCamera(int w, int h, V3& eye, XMMATRIX& vp, V3& right, V3& up, V3& fwd) const {
        V3 c = BeCentre(); double dist = (game.player.ballSize * 2.4 + 0.9) * beZoom;
        V3 d{ std::sin(beYaw) * std::cos(bePitch), std::sin(bePitch), std::cos(beYaw) * std::cos(bePitch) };
        eye = c + d * dist; fwd = Norm(c - eye); right = Norm(cross({ 0, 1, 0 }, fwd)); up = cross(fwd, right);
        vp = XMMatrixLookToLH(XMVectorZero(), XMVectorSet((float)fwd.x, (float)fwd.y, (float)fwd.z, 0), XMVectorSet(0, 1, 0, 0)) * XMMatrixPerspectiveFovLH(XMConvertToRadians(40), (float)w / std::max(1, h), 0.02f, (float)(dist * 6 + 20));
    }

bool App::BallEditorUI(PlayerRules& r) {
        bool ch = false; ImGuiIO& io = ImGui::GetIO(); float dt = std::min(0.05f, io.DeltaTime);
        float W = std::min(ImGui::GetContentRegionAvail().x, 420.f), H = std::floor(W * 0.75f);
        if (W < 40) return false;
        beShown = true; beWantW = (int)W; beWantH = (int)H;
        // the ball rolls forward (+z) on the spot
        double speed = bePause ? 0.0 : r.ballSpeed * beSpeedK;
        RollBall(beAx, beAy, beAz, V3{ 0, 0, 1 }, speed, dt, r); beScroll += speed * dt;
        V3 C = BeCentre(), fwdH{ 0, 0, 1 };
        {   // the example trail: dots leave the trail point and the floor carries them away behind
            float life = std::max(0.05f, r.trailLife), rate = (float)std::clamp(40 + speed * 18, 40.0, 260.0);
            if (speed > 0.05) { beAcc += rate * dt; while (beAcc >= 1) { beAcc -= 1; float sd = (float)((beTrail.size() * 7919 + (size_t)(beScroll * 1000)) % 1000) / 1000.f; beTrail.push_back({ BallTrailPoint(r, C, fwdH), 0, life * (0.8f + 0.4f * sd), sd }); } }
            for (BeDot& d : beTrail) { d.age += dt; d.pos.z -= speed * dt; d.pos.y += (d.seed - 0.5) * 0.3 * dt; d.pos.x += (std::fmod(d.seed * 7.3f, 1.f) - 0.5) * 0.3 * dt; }
            beTrail.erase(std::remove_if(beTrail.begin(), beTrail.end(), [](const BeDot& d) { return d.age >= d.life; }), beTrail.end());
            if (beTrail.size() > 600) beTrail.erase(beTrail.begin(), beTrail.begin() + (beTrail.size() - 600));
            double keep = life * (r.ribbonStreaks ? 1.5 : 1.0);   // the ribbon: the trail point's path, carried away by the floor
            for (RibbonPt& p : beRibbon) { p.age += dt; p.pos.z -= speed * dt; }
            while (!beRibbon.empty() && beRibbon.front().age > keep) beRibbon.erase(beRibbon.begin());
            if (speed > 0.05) { beRibbon.push_back({ BallTrailPoint(r, C, fwdH), 0 }); if (beRibbon.size() > 400) beRibbon.erase(beRibbon.begin()); }
        }
        ImVec2 p0 = ImGui::GetCursorScreenPos();
        if (ballEdView.srv && beDW == (int)W && beDH == (int)H) ImGui::Image((ImTextureID)(intptr_t)ballEdView.srv.Get(), ImVec2(W, H)); else ImGui::Dummy(ImVec2(W, H));
        ImGui::SetCursorScreenPos(p0); ImGui::InvisibleButton("##balled", ImVec2(W, H), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        bool hov = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
        V3 eye, right, up, fwd; XMMATRIX vp; BeCamera((int)W, (int)H, eye, vp, right, up, fwd);
        double focal = H * 0.5 / std::tan(XMConvertToRadians(20));
        auto proj = [&](V3 p, ImVec2& out, double* depth = nullptr) {
            V3 q = p - eye; XMVECTOR v = XMVector4Transform(XMVectorSet((float)q.x, (float)q.y, (float)q.z, 1), vp); float w = XMVectorGetW(v); if (w < 0.02f) return false;
            out = ImVec2(p0.x + (XMVectorGetX(v) / w * 0.5f + 0.5f) * W, p0.y + (0.5f - XMVectorGetY(v) / w * 0.5f) * H); if (depth) *depth = w; return true;
        };
        // the handles
        double big = 1;   // ball sizes -> world
        V3 m = Norm(r.ballAxle), axW = Norm(beAx * m.x + beAy * m.y + beAz * m.z), axTip = C + axW * (r.ballSize * 0.8);
        V3 midW = C - (beAx * r.ballPivot.x + beAy * r.ballPivot.y + beAz * r.ballPivot.z) * (r.ballSize * big);   // where the model's middle is now
        V3 trW = BallTrailPoint(r, C, fwdH);
        ImVec2 sTip, sMid, sTr, sC; bool okTip = proj(axTip, sTip), okMid = proj(midW, sMid), okTr = proj(trW, sTr), okC = proj(C, sC);
        auto near2 = [&](ImVec2 a) { float dx = io.MousePos.x - a.x, dy = io.MousePos.y - a.y; return dx * dx + dy * dy < 11 * 11; };
        if (ImGui::IsItemActivated()) {
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) beDrag = 4;
            else if (okTr && r.ballTrail && near2(sTr)) beDrag = 3;
            else if (okTip && near2(sTip)) beDrag = 1;
            else if (okMid && near2(sMid)) beDrag = 2;
            else beDrag = 4;
        }
        if (!act) beDrag = 0;
        if (act && (io.MouseDelta.x != 0 || io.MouseDelta.y != 0)) {
            auto moved = [&](V3 p) { double depth = (p - eye).x * fwd.x + (p - eye).y * fwd.y + (p - eye).z * fwd.z, k = std::max(0.05, depth) / focal; return p + right * (io.MouseDelta.x * k) - up * (io.MouseDelta.y * k); };
            if (beDrag == 4) { beYaw += io.MouseDelta.x * 0.01f; bePitch = std::clamp(bePitch + io.MouseDelta.y * 0.01f, -1.2f, 1.45f); }
            else if (beDrag == 1) {   // the axle: its end follows the mouse; stored in the model's own directions
                V3 d = Norm(moved(axTip) - C); r.ballAxle = V3{ d.x * beAx.x + d.y * beAx.y + d.z * beAx.z, d.x * beAy.x + d.y * beAy.y + d.z * beAy.z, d.x * beAz.x + d.y * beAz.y + d.z * beAz.z }; ch = true;
            } else if (beDrag == 2) {   // the model's middle, dragged off the turning point
                V3 o = (moved(midW) - C) * (-1.0 / std::max(0.05f, r.ballSize));
                r.ballPivot = V3{ std::clamp(o.x * beAx.x + o.y * beAx.y + o.z * beAx.z, -1.0, 1.0), std::clamp(o.x * beAy.x + o.y * beAy.y + o.z * beAy.z, -1.0, 1.0), std::clamp(o.x * beAz.x + o.y * beAz.y + o.z * beAz.z, -1.0, 1.0) }; ch = true;
            } else if (beDrag == 3) {   // the trail point: behind, up, to the side
                V3 o = moved(trW) - C; r.trailPoint = V3{ std::clamp(-o.z, -3.0, 3.0), std::clamp(o.y, -3.0, 3.0), std::clamp(o.x, -3.0, 3.0) }; ch = true;
            }
        }
        if (hov && io.MouseWheel != 0) beZoom = std::clamp(beZoom * (io.MouseWheel > 0 ? 0.88f : 1.0f / 0.88f), 0.35f, 4.f);
        ImDrawList* dl = ImGui::GetWindowDrawList(); dl->PushClipRect(p0, ImVec2(p0.x + W, p0.y + H), true);
        {   // the floor: lines running past
            const int N = 8; double step = std::max(0.25, r.ballSize * 0.5), off = std::fmod(beScroll, step);
            for (int i = -N; i <= N; i++) {
                ImVec2 a, b; double z = i * step - off;
                if (proj(V3{ -N * step, 0, z }, a) && proj(V3{ N * step, 0, z }, b)) dl->AddLine(a, b, IM_COL32(120, 140, 170, 60));
                if (proj(V3{ i * step, 0, -N * step }, a) && proj(V3{ i * step, 0, N * step }, b)) dl->AddLine(a, b, IM_COL32(120, 140, 170, 60));
            }
            ImVec2 a, b; if (proj(C - V3{ 0, C.y, 0 }, a) && proj(C - V3{ 0, C.y, 0 } + fwdH * (r.ballSize * 1.4), b)) { dl->AddLine(a, b, IM_COL32(255, 255, 255, 110), 2); dl->AddCircleFilled(b, 3, IM_COL32(255, 255, 255, 140)); }
        }
        if (r.trailStyle != 0 && beRibbon.size() >= 2) {   // the example ribbon: a strip facing you, in layers (soft outside, bright middle)
            uint32_t tc = r.trailColor; float on = r.ballTrail ? 1.f : 0.25f; double life = std::max(0.05f, r.trailLife);
            auto strip = [&](double width, double lifeK, double offset, float bright, int facing, int offFacing) {   // in 3D like the game's: each corner projected
                size_t n = beRibbon.size(); std::vector<V3> sd(n), od(n); std::vector<float> f(n);
                for (size_t i = 0; i < n; i++) {
                    V3 a = beRibbon[i > 0 ? i - 1 : 0].pos, b = beRibbon[i + 1 < n ? i + 1 : n - 1].pos;
                    sd[i] = RibbonSide(facing, b - a, beRibbon[i].pos - eye, i ? sd[i - 1] : V3{ 0, 1, 0 });
                    od[i] = RibbonSide(offFacing, b - a, beRibbon[i].pos - eye, i ? od[i - 1] : V3{ 0, 1, 0 });
                    f[i] = (float)std::min(1.0, beRibbon[i].age / (life * lifeK));
                }
                for (int layer = 0; layer < 3; layer++) {
                    float wk = layer == 0 ? 1.f : layer == 1 ? 0.6f : 0.18f, ak = layer == 0 ? 0.35f : layer == 1 ? 0.45f : 0.8f;
                    for (size_t i = 0; i + 1 < n; i++) {
                        if (f[i] >= 1 && f[i + 1] >= 1) continue;
                        ImVec2 q[4]; bool good = true;
                        for (int k = 0; k < 2 && good; k++) {
                            size_t j = i + k; double tk = 1 - r.ribbonTaper * f[j], w = width * tk * 0.5 * wk; V3 m = beRibbon[j].pos + od[j] * (offset * tk);
                            good = proj(m - sd[j] * w, q[k == 0 ? 0 : 1]) && proj(m + sd[j] * w, q[k == 0 ? 3 : 2]);
                        }
                        if (!good) continue;
                        float al = (float)std::pow(1.0 - (f[i] + f[i + 1]) * 0.5, 1.6) * ak * bright * on * std::min(1.f, r.ribbonGlow);
                        ImU32 col = IM_COL32((tc >> 16) & 255, (tc >> 8) & 255, tc & 255, (int)std::clamp(al * 255.f, 0.f, 255.f));
                        dl->AddQuadFilled(q[0], q[1], q[2], q[3], col);
                        if (facing == 0 && width < 0.1) dl->AddLine(ImVec2((q[0].x + q[3].x) * 0.5f, (q[0].y + q[3].y) * 0.5f), ImVec2((q[1].x + q[2].x) * 0.5f, (q[1].y + q[2].y) * 0.5f), col, 1.f);   // thin streaks: at least a line
                    }
                }
            };
            int fc = std::clamp(r.ribbonFacing, 0, 3); double W = std::max(0.02f, r.ribbonWidth);
            if (fc == 3) { strip(W, 1, 0, 0.6f, 1, 1); strip(W, 1, 0, 0.6f, 2, 2); } else strip(W, 1, 0, 1, fc, fc);
            if (r.ribbonStreaks) { int of = fc == 3 ? 1 : fc; double t = std::max(0.015, r.ribbonWidth * 0.06), e = r.ribbonWidth * 0.42; strip(t, 1.5, e, 1.2f, 0, of); strip(t, 1.5, -e, 1.2f, 0, of); }
        }
        if (r.trailStyle != 1) {   // the example trail (faint when the trail is off)
            uint32_t tc = r.trailColor; float on = r.ballTrail ? 1.f : 0.25f;
            for (const BeDot& d : beTrail) {
                ImVec2 s; double dep; if (!proj(d.pos, s, &dep)) continue; float k = 1 - d.age / d.life;
                float rad = (float)std::max(0.6, r.trailSize * 0.5 * k * focal / dep);
                dl->AddCircleFilled(s, rad, IM_COL32((tc >> 16) & 255, (tc >> 8) & 255, tc & 255, (int)(200 * k * on)));
            }
        }
        {   // the handles: axle (yellow), the model's middle (pink) on its line to the turning point (white), the trail point (trail colour)
            ImVec2 sTail; if (okC && proj(C - axW * (r.ballSize * 0.8), sTail) && okTip) { dl->AddLine(sTail, sTip, IM_COL32(255, 210, 60, 230), 2.5f); }
            if (okTip) dl->AddCircleFilled(sTip, beDrag == 1 || near2(sTip) ? 8.f : 6.f, IM_COL32(255, 210, 60, 255));
            if (okC) dl->AddCircle(sC, 5, IM_COL32(255, 255, 255, 220), 0, 2);
            if (okC && okMid) dl->AddLine(sC, sMid, IM_COL32(255, 120, 200, 160), 1.5f);
            if (okMid) dl->AddCircleFilled(sMid, beDrag == 2 || near2(sMid) ? 7.f : 5.f, IM_COL32(255, 120, 200, 255));
            if (okTr && r.ballTrail) { uint32_t tc = r.trailColor; dl->AddCircle(sTr, beDrag == 3 || near2(sTr) ? 9.f : 7.f, IM_COL32((tc >> 16) & 255, (tc >> 8) & 255, tc & 255, 255), 0, 2.5f); dl->AddCircleFilled(sTr, 3, IM_COL32(255, 255, 255, 255)); }
        }
        dl->AddText(ImVec2(p0.x + 6, p0.y + 4), IM_COL32(220, 225, 235, 200), "drag the handles  -  drag empty space / right mouse: turn  -  wheel: zoom");
        dl->PopClipRect();
        ImGui::Checkbox("Pause rolling", &bePause); ImGui::SameLine(); ImGui::SetNextItemWidth(140); ImGui::SliderFloat("##bes", &beSpeedK, 0.05f, 2.f, "speed x%.2f");
        ImGui::SameLine(); if (ImGui::SmallButton("Reset turn")) { beAx = { 1, 0, 0 }; beAy = { 0, 1, 0 }; beAz = { 0, 0, 1 }; }
        ImGui::TextColored(ImVec4(1, 0.82f, 0.25f, 1), "Axle"); ImGui::SameLine(); ImGui::TextDisabled("(yellow: the line it should roll around, like a wheel)");
        Prop("Axle (model)"); { float a[3] = { (float)r.ballAxle.x, (float)r.ballAxle.y, (float)r.ballAxle.z }; if (ImGui::DragFloat3("##bax", a, 0.01f, -1, 1, "%.2f")) { r.ballAxle = V3{ a[0], a[1], a[2] }; ch = true; } }
        Prop("... snap to"); for (int i = 0; i < 3; i++) { ImGui::SameLine(); if (ImGui::SmallButton(i == 0 ? "X" : i == 1 ? "Y" : "Z")) { r.ballAxle = V3{ i == 0 ? 1.0 : 0, i == 1 ? 1.0 : 0, i == 2 ? 1.0 : 0 }; ch = true; } }
        Prop("Balancing"); ch |= ImGui::SliderFloat("##bbal", &r.ballBalance, 0, 20, r.ballBalance <= 0 ? "off (tumbles freely)" : "%.1f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("How fast the ball rights itself while rolling: the axle comes round across the way it rolls,\nso the ball rolls around it and its middle stays in the middle.");
        ImGui::TextColored(ImVec4(1, 0.47f, 0.78f, 1), "Turning point"); ImGui::SameLine(); ImGui::TextDisabled("(pink: the model's middle - drag it off the white point it turns around)");
        Prop("Offset (ball sizes)"); { float a[3] = { (float)r.ballPivot.x, (float)r.ballPivot.y, (float)r.ballPivot.z }; if (ImGui::DragFloat3("##bpv", a, 0.005f, -1, 1, "%.3f")) { r.ballPivot = V3{ a[0], a[1], a[2] }; ch = true; } }
        if (ImGui::SmallButton("Middle")) { r.ballPivot = V3{ 0, 0, 0 }; ch = true; }
        ImGui::SeparatorText("Trail");
        Prop("Trail while rolling"); ch |= ImGui::Checkbox("##btr", &r.ballTrail);
        if (r.ballTrail) {
            Prop("Behind / up / side"); { float a[3] = { (float)r.trailPoint.x, (float)r.trailPoint.y, (float)r.trailPoint.z }; if (ImGui::DragFloat3("##btp", a, 0.01f, -3, 3, "%.2f")) { r.trailPoint = V3{ a[0], a[1], a[2] }; ch = true; } }
            float c[3] = { ((r.trailColor >> 16) & 255) / 255.f, ((r.trailColor >> 8) & 255) / 255.f, (r.trailColor & 255) / 255.f }; Prop("Colour");
            if (ImGui::ColorEdit3("##btc", c, ImGuiColorEditFlags_NoInputs)) { r.trailColor = ((uint32_t)std::lround(c[0] * 255) << 16) | ((uint32_t)std::lround(c[1] * 255) << 8) | (uint32_t)std::lround(c[2] * 255); ch = true; }
            Prop("Style"); { static const char* st[] = { "Glowing dots", "Ribbon of light", "Both" }; ImGui::SetNextItemWidth(180); ch |= ImGui::Combo("##bsty", &r.trailStyle, st, 3); }
            Prop("Length"); ch |= ImGui::SliderFloat("##btl", &r.trailLife, 0.05f, 2, "%.2f s");
            if (r.trailStyle != 1) { Prop("Dot size"); ch |= ImGui::SliderFloat("##bts", &r.trailSize, 0.02f, 1, "%.2f blocks"); }
            if (r.trailStyle != 0) {
                Prop("Ribbon width"); ch |= ImGui::SliderFloat("##brw", &r.ribbonWidth, 0.05f, 3, "%.2f blocks");
                Prop("Thinner at the end"); ch |= ImGui::SliderFloat("##brt", &r.ribbonTaper, 0, 1, "%.2f");
                Prop("Glow"); ch |= ImGui::SliderFloat("##brg", &r.ribbonGlow, 0.1f, 5, "%.2f");
                Prop("Turned"); { static const char* fn[] = { "Facing the camera", "Upright (a standing band)", "Flat (lying down)", "Cross (upright + flat)" }; ImGui::SetNextItemWidth(200); ch |= ImGui::Combo("##brf", &r.ribbonFacing, fn, 4); }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Upright / flat / cross stay put in the world (they don't turn with the camera).\nCross looks solid from every side.");
                Prop("Edge streaks"); ch |= ImGui::Checkbox("##brs", &r.ribbonStreaks);
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Two thin lines along the ribbon's edges that stay a little longer (like a light streak).");
                ImGui::TextDisabled("Tip: put the trail point in the ball's middle (0 / 0 / 0) and the ribbon as wide as the ball,\nfor a streak of light the ball pulls behind it.");
            }
        } else ImGui::TextDisabled("(the faint dots: what it would look like)");
        return ch;
    }

void App::RenderBallEditor() {
        bool shown = beShown; beShown = false;
        if (!shown || beWantW < 16 || beWantH < 16) return;
        const std::string& model = game.player.ballModel.empty() ? std::string("@morph-ball") : game.player.ballModel;
        FrameRef m = ModelNamed(model); if (!m) return;
        int w = beWantW, h = beWantH;
        if (w != beDW || h != beDH) { MakeTarget(ballEdView, w, h, &ballEdDSV); beDW = w; beDH = h; }
        const float clear[4] = { 0.10f, 0.11f, 0.14f, 1 };
        ctx->OMSetRenderTargets(1, ballEdView.rtv.GetAddressOf(), ballEdDSV.Get()); ctx->ClearRenderTargetView(ballEdView.rtv.Get(), clear); ctx->ClearDepthStencilView(ballEdDSV.Get(), D3D11_CLEAR_DEPTH, 1, 0);
        D3D11_VIEWPORT v{ 0, 0, (float)w, (float)h, 0, 1 }; ctx->RSSetViewports(1, &v);
        V3 eye, right, up, fwd; XMMATRIX vp; BeCamera(w, h, eye, vp, right, up, fwd);
        ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->RSSetState(rsNoCull.Get());
        PreviewCB pc{}; XMStoreFloat4x4((XMFLOAT4X4*)pc.vp, vp); pc.light[0] = -0.45f; pc.light[1] = 0.8f; pc.light[2] = -0.4f;
        ctx->UpdateSubresource(cbPreview.Get(), 0, nullptr, &pc, 0, 0);
        ctx->VSSetConstantBuffers(2, 1, cbPreview.GetAddressOf()); ctx->PSSetConstantBuffers(2, 1, cbPreview.GetAddressOf()); ctx->VSSetConstantBuffers(1, 1, cbChunk.GetAddressOf());
        ctx->IASetInputLayout(layout.Get()); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vsPreview.Get(), nullptr, 0); ctx->PSSetShader(psPreview.Get(), nullptr, 0);
        ctx->PSSetShaderResources(0, 1, texArray.GetAddressOf()); ctx->PSSetShaderResources(14, 1, emitArray.GetAddressOf()); ctx->PSSetSamplers(0, 1, sampBlocks.GetAddressOf());
        double s = game.player.ballSize / std::max(0.05, std::max({ m->sx, m->sy, m->sz }));
        V3 pv = BallPivotIn(*m);
        for (int pass = 0; pass < 2; pass++) DrawModelAxes(pass, model, BeCentre(), beAx * s, beAy * s, beAz * s, eye, &pv);
        ID3D11ShaderResourceView* none[10] = {}; ctx->PSSetShaderResources(0, 10, none); ctx->RSSetState(rsCull.Get());
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
    }

bool App::FaceVaryUI(FaceVary& v, const char* label, int baseLayer, const std::string& baseName) {   // a block face that varies from block to block (block editor)
        bool ch = false; float ui = settings.uiScale;
        ImGui::SeparatorText((std::string("Variation: ") + label).c_str());
        const char* tn[] = { "No", "Half turns (0 or 180 degrees)", "Quarter turns (any way)" };
        Prop("Random turns"); ImGui::SetNextItemWidth(230 * ui); ch |= ImGui::Combo("##fvt", &v.turns, tn, 3);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Half turns: for textures with a direction (bricks, panels) - they stay lying the right way.\nQuarter turns: for textures without one (stone, dirt, sand, grates).");
        Prop("Mirrored too"); ch |= ImGui::Checkbox("##fvm", &v.mirror);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("About half of them are mirrored as well (with quarter turns: 8 looks out of one texture).");
        ImGui::SeparatorText("Other textures");
        Prop(baseName.empty() ? "Its own" : baseName.c_str()); ImGui::SetNextItemWidth(160 * ui); ch |= ImGui::SliderFloat("##fvo", &v.ownWeight, 0, 10, "how often: %.1f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("How often its own texture comes up, against the others below (e.g. 7 : 2 : 1).");
        v.weights.resize(v.others.size(), 1.f);
        for (size_t i = 0; i < v.others.size(); i++) {
            ImGui::PushID((int)i);
            int t = reg.textureIndex(v.others[i]); ImVec2 q = ImGui::GetCursorScreenPos(); float s = 22 * ui;
            ImGui::Dummy(ImVec2(s, s)); if (t > 0) TextureImage(t, q, s, 1); ImGui::SameLine();
            ImGui::TextUnformatted(t > 0 ? v.others[i].c_str() : (v.others[i] + " (not there)").c_str()); ImGui::SameLine(200 * ui);
            ImGui::SetNextItemWidth(130 * ui); ch |= ImGui::SliderFloat("##fvw", &v.weights[i], 0, 10, "how often: %.1f"); ImGui::SameLine();
            bool drop = ImGui::SmallButton("x");
            ImGui::PopID();
            if (drop) { v.others.erase(v.others.begin() + i); v.weights.erase(v.weights.begin() + i); ch = true; break; }
        }
        if (ImGui::Button("+ Add a texture")) ImGui::OpenPopup("fvpick");
        if (ImGui::BeginPopup("fvpick")) {
            float s = 48 * ui; int n = 0;
            ImGui::BeginChild("fvgrid", ImVec2(GridChildWidth(s, 8), (s + ImGui::GetStyle().ItemSpacing.y) * 4 + 12), ImGuiChildFlags_Borders);
            for (int t = 1; t < (int)reg.textureCount(); t++) {
                if (reg.image(t).variant()) continue;
                ImGui::PushID(t); ImVec2 q;
                if (Tile("t", q, s)) { v.others.push_back(reg.image(t).name); v.weights.push_back(1.f); ch = true; ImGui::CloseCurrentPopup(); }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", reg.image(t).name.c_str());
                TextureImage(t, q, s, 3);
                ImGui::PopID(); if (++n % 8) ImGui::SameLine();
            }
            ImGui::EndChild(); ImGui::EndPopup();
        }
        ImGui::SeparatorText("How it looks");
        {   // a 6 x 6 patch of this face, picked exactly as the world picks it
            BlockDef tmp; tmp.vary[F_PY] = v; reg.resolveVary(tmp);
            const int N = 6; float cell = 30 * ui; ImVec2 o = ImGui::GetCursorScreenPos(); ImDrawList* dl = ImGui::GetWindowDrawList();
            ImGui::Dummy(ImVec2(cell * N, cell * N));
            dl->AddCallback(PointSampling, nullptr);
            for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) {
                float cu[4] = { 0, 1, 1, 0 }, cv[4] = { 0, 0, 1, 1 }; int layer = baseLayer;
                for (int k = 0; k < 4; k++) layer = varyFace(tmp, F_PY, x, 0, z, baseLayer, cu[k], cv[k]);
                ImVec2 p0(o.x + x * cell, o.y + z * cell);
                dl->AddImageQuad(Icon(layer), p0, ImVec2(p0.x + cell, p0.y), ImVec2(p0.x + cell, p0.y + cell), ImVec2(p0.x, p0.y + cell),
                                 ImVec2(cu[0], cv[0]), ImVec2(cu[1], cv[1]), ImVec2(cu[2], cv[2]), ImVec2(cu[3], cv[3]));
            }
            dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
            ImGui::SameLine();
            ImGui::BeginGroup();
            if (ImGui::Button("Shuffle")) { v.seed = v.seed * 1103515245u + 12345u + (uint32_t)(uiClock * 1000); ch = true; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Another pick for every block (if a wall turned out with a pattern you don't like).");
            if (v.on() && ImGui::Button("Turn it off")) { v = FaceVary{}; ch = true; }
            ImGui::EndGroup();
        }
        Hint("Each block picks by its place in the world: the same spot always looks the same. Costs no speed (it is picked when the chunk is built). Save the block to see it.");
        return ch;
    }

bool App::FaceGlowUI(FaceGlow& g, const char* label) {   // a block face's own glow (block editor)
        bool ch = false; float ui = settings.uiScale;
        ImGui::SeparatorText((std::string("Glow: ") + label).c_str());
        const char* modes[] = { "Off (the texture's own)", "The whole face", "Only its bright parts", "An emission picture" };
        Prop("Glows"); ImGui::SetNextItemWidth(220 * ui); ch |= ImGui::Combo("##fgm", &g.mode, modes, 4);
        if (g.on()) {
            float c[3] = { ((g.color >> 16) & 255) / 255.f, ((g.color >> 8) & 255) / 255.f, (g.color & 255) / 255.f }; Prop("Colour");
            if (ImGui::ColorEdit3("##fgc", c, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_PickerHueWheel)) { g.color = ((uint32_t)std::lround(c[0] * 255) << 16) | ((uint32_t)std::lround(c[1] * 255) << 8) | (uint32_t)std::lround(c[2] * 255); ch = true; }
            ImGui::SameLine(); if (ImGui::SmallButton("Its own")) { g.color = 0xFFFFFF; ch = true; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("White: it glows in the texture's own colours. Any other colour tints the glow.");
            Prop("Brightness"); ImGui::SetNextItemWidth(220 * ui); ch |= ImGui::SliderFloat("##fgs", &g.strength, 0.05f, 6, "%.2f");
            if (g.mode == 2) { Prop("Brighter than"); ImGui::SetNextItemWidth(220 * ui); ch |= ImGui::SliderFloat("##fgf", &g.from, 0, 1, "%.2f"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Only the texture's pixels brighter than this glow (like a lamp's bulb, or runes)."); }
            if (g.mode == 3) {
                Prop("Picture"); ImGui::SetNextItemWidth(220 * ui);
                if (ImGui::BeginCombo("##fgp", g.map.empty() ? "(choose one)" : g.map.c_str())) {
                    std::error_code ec; std::vector<std::string> files;
                    for (auto& e : fs::directory_iterator(fs::u8path(EmissionDir()), ec)) if (e.is_regular_file(ec)) { std::string x = ExtOf(e.path().u8string()); if (x == ".png" || x == ".jpg" || x == ".jpeg") files.push_back(e.path().filename().u8string()); }
                    std::sort(files.begin(), files.end());
                    for (const std::string& f : files) if (ImGui::Selectable(f.c_str(), g.map == f)) { g.map = f; ch = true; }
                    ImGui::Separator();
                    if (ImGui::Selectable("Pick a picture...")) {
                        auto pick = PickFiles("Pictures\0*.png;*.jpg;*.jpeg\0", "The emission picture (black: nothing glows)");
                        if (!pick.empty()) {
                            fs::create_directories(fs::u8path(EmissionDir()), ec);
                            std::string to = fs::u8path(pick[0]).filename().u8string();
                            fs::copy_file(fs::u8path(pick[0]), fs::u8path(EmissionDir() + "/" + to), fs::copy_options::overwrite_existing, ec);
                            g.map = to; ch = true;
                        }
                    }
                    if (ImGui::Selectable("Open the emission folder")) { fs::create_directories(fs::u8path(EmissionDir()), ec); ShowInExplorer(EmissionDir()); }
                    ImGui::EndCombo();
                }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("A picture laid out like the texture: black where nothing glows, colours where it does.");
            }
            Prop("Lights up around it"); ImGui::SetNextItemWidth(220 * ui); ch |= ImGui::SliderInt("##fgl", &g.lights, 0, 15, g.lights ? "light level %d" : "no");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The block lights up what is around it, in the colour this face glows (the block's own \"Glows\" setting comes first).");
        }
        Hint("Only this block's face glows. Other blocks with the same texture stay as they are. Save the block to see it.");
        return ch;
    }

void App::DrawModelAxes(int pass, const std::string& model, V3 centre, V3 ax, V3 ay, V3 az, V3 cam, const V3* turnAt) {
        FrameRef m = ModelNamed(model); if (!m) return;
        const ModelGpu& g = GpuModel(model); BindModelTex(g, model);
        V3 mc = turnAt ? *turnAt : V3{ 0, m->sy * 0.5, 0 };   // the model's middle (or the point given), from its pivot (bottom middle)
        V3 base = centre - cam - (ax * mc.x + ay * mc.y + az * mc.z);
        for (auto& part : g.parts) {
            const GpuChunk& gc = part.second; UINT n = pass == 0 ? gc.nO : pass == 1 ? gc.nC : gc.nW; if (!n) continue;
            V3 l{ part.first.x * (double)CS - m->pivot.x, part.first.y * (double)CS - m->pivot.y, part.first.z * (double)CS - m->pivot.z };
            V3 org = base + ax * l.x + ay * l.y + az * l.z;
            ChunkCB cc{ { (float)org.x, (float)org.y, (float)org.z, 0 }, { (float)ax.x, (float)ax.y, (float)ax.z, 0 }, { (float)ay.x, (float)ay.y, (float)ay.z, 0 }, { (float)az.x, (float)az.y, (float)az.z, 0 } };
            ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0);
            UINT stride = sizeof(Vtx), off = 0;
            ctx->IASetVertexBuffers(0, 1, pass == 0 ? gc.vbO.GetAddressOf() : pass == 1 ? gc.vbC.GetAddressOf() : gc.vbW.GetAddressOf(), &stride, &off);
            ctx->IASetIndexBuffer(pass == 0 ? gc.ibO.Get() : pass == 1 ? gc.ibC.Get() : gc.ibW.Get(), DXGI_FORMAT_R32_UINT, 0);
            ctx->DrawIndexed(n, 0, 0);
        }
    }

ImU32 App::BreakerColour(const std::string& b) {
        if (b.empty()) return IM_COL32(230, 235, 255, 220);
        if (b == "Bomb") return IM_COL32(255, 170, 60, 230);
        if (b == "Missile") return IM_COL32(255, 70, 70, 230);
        if (b == "Charged shot") return IM_COL32(255, 230, 90, 230);
        for (const Beam& w : weapons.beams) if (w.name == b) return IM_COL32((w.color >> 16) & 255, (w.color >> 8) & 255, w.color & 255, 230);
        for (const MissileType& m : weapons.missileTypes) if (m.name == b) return IM_COL32((m.color >> 16) & 255, (m.color >> 8) & 255, m.color & 255, 230);
        return IM_COL32(200, 120, 255, 230);
    }

void App::DrawBreakables(ImDrawList* dl) {
        if (playMode || breakables.marks.empty()) return;
        bool tool = toolMode && toolSel == 4; double reach = tool ? 48 : 28; int drawn = 0; V3 e = player.eye();
        for (auto& kv : breakables.marks) {
            const auto& p = kv.first; double dx = p[0] + 0.5 - e.x, dy = p[1] + 0.5 - e.y, dz = p[2] + 0.5 - e.z;
            if (dx * dx + dy * dy + dz * dz > reach * reach || world->get(p[0], p[1], p[2]) == AIR) continue;
            if (++drawn > 4000) break;
            ImU32 col = BreakerColour(kv.second); const double g = 0.02;
            V3 a{ p[0] - g, p[1] - g, p[2] - g }, b{ p[0] + 1 + g, p[1] + 1 + g, p[2] + 1 + g };
            V3 c[8]; for (int i = 0; i < 8; i++) c[i] = { (i & 1) ? b.x : a.x, (i & 2) ? b.y : a.y, (i & 4) ? b.z : a.z };
            const int ed[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
            for (auto& k : ed) Line3D(dl, c[k[0]], c[k[1]], col);
            Line3D(dl, c[0], c[7], (col & 0x00FFFFFF) | 0x60000000); Line3D(dl, c[3], c[4], (col & 0x00FFFFFF) | 0x60000000);   // a cross: "this one breaks"
        }
    }

std::vector<std::string> App::Breakers() { std::vector<std::string> v{ "", "Bomb", "Power Bomb", "Speed Booster", "Boost Ball", "Grapple", "Missile", "Charged shot" }; for (const Beam& b : weapons.beams) v.push_back(b.name); for (const MissileType& m : weapons.missileTypes) if (m.name != "Missile") v.push_back(m.name); return v; }

std::string App::BreakerLabel(const std::string& b) { return b.empty() ? "Any shot (or bomb, or missile)" : b == "Bomb" ? "Bombs only" : b == "Missile" ? "Missiles only (any kind)" : b == "Charged shot" ? "Charged shots only" : b + " only"; }

bool App::BreakerCombo(const char* id, std::string& v) {
        bool ch = false;
        if (ImGui::BeginCombo(id, BreakerLabel(v).c_str())) { for (const std::string& b : Breakers()) if (ImGui::Selectable(BreakerLabel(b).c_str(), v == b)) { v = b; ch = true; } ImGui::EndCombo(); }
        return ch;
    }

void App::FillToolClick(bool L, bool R) {
        if (!world || !toolValid || (!L && !R)) return;
        I3 p{ toolHit.x + toolHit.nx, toolHit.y + toolHit.ny, toolHit.z + toolHit.nz };   // the open block in front of what you clicked
        EndStroke();
        if (L) {
            FloodResult f = floodBasin(*world, p, fillKind);
            if (f.leaked) {
                fillNote = f.tooBig ? "Too big: more than 250 000 blocks would fill. Close it in, or pour lower."
                                    : "It would run out at " + std::to_string(f.leakAt.x) + " " + std::to_string(f.leakAt.y) + " " + std::to_string(f.leakAt.z) + " - close the gap there, or pour lower.";
                Toast(fillNote); return;
            }
            if (f.cells.empty()) { fillNote = "Nothing to fill there (click the wall or floor of a hole, at the height it should come up to)."; Toast(fillNote); return; }
            stroking = true; stroke.apply(*world, floodEdits(*world, f, fillKind)); EndStroke();
            fillNote = "Filled " + std::to_string(f.cells.size()) + " blocks up to y " + std::to_string(p.y) + " (Ctrl+Z undoes it)";
        } else {   // right: empty the water (lava) joined to where you clicked
            std::vector<Edit> e; std::unordered_set<I3, I3Hash> seen; std::vector<I3> todo;
            auto liq = [&](I3 q) { BlockId v = world->get(q.x, q.y, q.z); return v != AIR && reg.get(v).liquid == fillKind; };
            I3 s = liq(p) ? p : I3{ toolHit.x, toolHit.y, toolHit.z };
            if (liq(s)) { todo.push_back(s); seen.insert(s); }
            while (!todo.empty() && e.size() < 250000) {
                I3 q = todo.back(); todo.pop_back(); e.push_back({ q.x, q.y, q.z, world->get(q.x, q.y, q.z), AIR });
                for (int k = 0; k < 6; k++) { I3 n = q; (k < 2 ? n.x : k < 4 ? n.y : n.z) += (k % 2 ? -1 : 1); if (!seen.count(n) && world->loaded(n.x, n.y, n.z) && liq(n)) { seen.insert(n); todo.push_back(n); } }
            }
            if (e.empty()) { fillNote = std::string("No ") + (fillKind == 2 ? "lava" : "water") + " there to empty."; Toast(fillNote); return; }
            stroking = true; stroke.apply(*world, e); EndStroke(); fillNote = "Emptied " + std::to_string(e.size()) + " blocks (Ctrl+Z undoes it)";
        }
    }

void App::FillToolInspector() {
        ImGui::RadioButton("Water", &fillKind, 1); ImGui::SameLine(); ImGui::RadioButton("Lava", &fillKind, 2);
        Hint("Left click the wall (or floor) of a hole, at the height it should come up to: everything open that is joined to it, at that height or lower, "
             "fills at once with still water - it does not flow, so nothing spills. If it would run out somewhere, nothing fills and you are told where.\n"
             "Right click water: it is all emptied again. Ctrl+Z undoes either.");
        if (!fillNote.empty()) ImGui::TextWrapped("%s", fillNote.c_str());
    }

void App::FlickToolClick(bool L, bool R) {
        if (!toolValid || !world) return;
        int x = toolHit.x, y = toolHit.y, z = toolHit.z;
        if (L) {
            BlockId b = world->get(x, y, z); if (b == AIR) return;
            const FlickerMark* m = flickers.at(x, y, z);
            if (!m || m->style != flickTool.style || m->speed != flickTool.speed || m->low != flickTool.low) {
                const BlockDef& d = world->reg.get(b);
                if (!d.lightOf() && !(m)) { static double warned = -10; if (animTime - warned > 3) { Toast("That block gives no light - it flickers only if it glows"); warned = animTime; } }
                flickers.marks[{ x, y, z }] = flickTool; lampScanAge = 99;
            }
        }
        if (R && flickers.marks.erase({ x, y, z })) lampScanAge = 99;
    }

void App::FlickToolInspector() {
        Prop("Flicker"); if (ImGui::BeginCombo("##flk", lampFlickerName(flickTool.style))) { for (int k = 0; k < (int)LampFlicker::COUNT; k++) if (ImGui::Selectable(lampFlickerName((LampFlicker)k), (int)flickTool.style == k)) flickTool.style = (LampFlicker)k; ImGui::EndCombo(); }
        Prop("Speed"); ImGui::SliderFloat("##flks", &flickTool.speed, 0.1f, 4, "%.2fx", ImGuiSliderFlags_Logarithmic);
        Prop("Darkest"); ImGui::SliderFloat("##flkl", &flickTool.low, 0, 1, flickTool.low <= 0.005f ? "off" : "%.2f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("How dark it gets at its darkest (off: it goes out completely).");
        Hint("Left click a lamp block to make it flicker like this (hold and sweep for many; clicking a marked one gives it these settings). Right click: it stops.\nIts light and its glow flicker, each lamp at its own moment - in the editor too. Marked lamps are outlined while this tool is out.");
        ImGui::Text("%d flickering blocks in this world", (int)flickers.marks.size());
        if (!flickers.marks.empty() && ImGui::SmallButton("Unmark all##flk")) { flickers.marks.clear(); lampScanAge = 99; Toast("No lamp flickers any more"); }
    }

void App::UploadFlickers() {   // the nearest flickering blocks and how bright each is now: for the blocks' glow (the shader)
        std::vector<float> d(4 * 33, 0.f);
        if (world && !flickers.marks.empty()) {
            struct N { double dd; int x, y, z; }; std::vector<N> nl;
            double D = std::clamp((double)settings.lampDistance, 16.0, 256.0);
            for (const auto& kv : flickers.marks) { V3 p{ kv.first[0] + 0.5, kv.first[1] + 0.5, kv.first[2] + 0.5 }; double dd = length(p - camPos); if (dd < D) nl.push_back({ dd, kv.first[0], kv.first[1], kv.first[2] }); }
            std::sort(nl.begin(), nl.end(), [](const N& a, const N& b) { return a.dd < b.dd; }); if (nl.size() > 32) nl.resize(32);
            const double wrapP = 14400; double ox = std::round(camPos.x / wrapP) * wrapP, oz = std::round(camPos.z / wrapP) * wrapP;   // (as the shader counts: x and z wrapped with the camera, centred)
            d[0] = (float)nl.size();
            for (size_t i = 0; i < nl.size(); i++) { float* e = &d[4 * (i + 1)]; e[0] = (float)(nl[i].x - ox); e[1] = (float)nl[i].y; e[2] = (float)(nl[i].z - oz); e[3] = FlickNow(nl[i].x, nl[i].y, nl[i].z); }
        }
        if (!flickBuf) flickBuf = MakeStructured(33, 16, flickSRV);
        Upload(flickBuf.Get(), d.data(), d.size() * 4);
        ctx->PSSetShaderResources(55, 1, flickSRV.GetAddressOf());
    }

void App::DrawFlickers(ImDrawList* dl) {   // the editor, with the Flicker tool out: marked lamps outlined, blinking as they do
        if (playMode || !toolMode || toolSel != 6 || flickers.marks.empty()) return;
        V3 e = player.eye(); int drawn = 0;
        for (const auto& kv : flickers.marks) {
            const auto& p = kv.first; V3 c{ p[0] + 0.5, p[1] + 0.5, p[2] + 0.5 }; if (length(c - e) > 48 || ++drawn > 2000) continue;
            float v = FlickNow(p[0], p[1], p[2]); ImU32 col = IM_COL32(255, (int)(150 + 100 * v), 60, (int)(90 + 160 * v)); const double g = 0.03;
            V3 a{ p[0] - g, p[1] - g, p[2] - g }, b{ p[0] + 1 + g, p[1] + 1 + g, p[2] + 1 + g }; V3 cc[8]; for (int i = 0; i < 8; i++) cc[i] = { (i & 1) ? b.x : a.x, (i & 2) ? b.y : a.y, (i & 4) ? b.z : a.z };
            const int ed[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
            for (auto& k : ed) Line3D(dl, cc[k[0]], cc[k[1]], col);
        }
    }

uint32_t App::CableRand() { cableRng ^= cableRng << 13; cableRng ^= cableRng >> 17; cableRng ^= cableRng << 5; return cableRng; }   // cableTool: how new ones are made; cableDraft: the nodes clicked so far

CableSim& App::CableSimOf(const Cable& c) { auto it = cableSim.find(c.id); if (it == cableSim.end()) { it = cableSim.emplace(c.id, CableSim{}).first; it->second.init(c); cableDirty.insert(c.id); } return it->second; }

V3 App::CablePoint() const {   // where the crosshair is on a wall - exactly (Ctrl: on a quarter-block grid)
        V3 p{ toolHit.px, toolHit.py, toolHit.pz };
        if (ImGui::GetIO().KeyCtrl) { p.x = std::round(p.x * 4) / 4; p.y = std::round(p.y * 4) / 4; p.z = std::round(p.z * 4) / 4; }
        return p;
    }

uint32_t App::CableUnderCrosshair(double maxT) {   // the cable the crosshair passes nearest (within its thickness and a bit), before maxT
        V3 o = player.eye(), d = player.forward(); uint32_t best = 0; double bt = maxT;
        for (const Cable& c : cables.cables) {
            auto it = cableSim.find(c.id); std::vector<V3> pts = it != cableSim.end() ? it->second.p : cableRest(c);
            for (size_t i = 0; i < pts.size(); i++) {
                V3 q = pts[i] - o; double t = dot(q, d); if (t < 0 || t > bt) continue;
                if (length(q - d * t) < c.thick + 0.12 + t * 0.004) { bt = t; best = c.id; }
            }
        }
        return best;
    }

void App::CableToolClick(bool L, bool R) {
        if (L) {
            if (cableDraft.empty()) { uint32_t hit = CableUnderCrosshair(toolValid ? toolHit.t : 160); if (hit) { cableSel = hit; sel = Sel::Tool; return; } }   // (clicking a cable: it is picked, to change it)
            if (!toolValid) return;
            V3 p = CablePoint(); if (!cableDraft.empty() && length(p - cableDraft.back()) < 0.05) return;
            cableDraft.push_back(p); cableSel = 0;
        }
        if (R) {
            if (cableDraft.size() >= 2) {
                Cable c = cableTool; c.id = cables.nextId++; c.nodes = cableDraft; c.block = cableTool.block.empty() ? HeldBlockName() : cableTool.block;
                cables.cables.push_back(c); CableEdited(c.id); cableSel = c.id; Toast("Cable hung (" + std::to_string(c.nodes.size()) + " nodes) - right click it to take it down");
            } else if (cableDraft.empty()) {   // nothing being drawn: right click a cable takes it down
                uint32_t hit = CableUnderCrosshair(toolValid ? toolHit.t : 160);
                if (hit) { cables.cables.erase(std::remove_if(cables.cables.begin(), cables.cables.end(), [&](const Cable& c) { return c.id == hit; }), cables.cables.end()); cableSim.erase(hit); cableGpu.erase(hit); if (cableSel == hit) cableSel = 0; lampScanAge = 99; Toast("Cable taken down"); }
            }
            cableDraft.clear();
        }
    }

void App::LooseToolClick(bool L, bool R) {   // loose cables (tool slot 9): click where it hangs from - it is hung right away
        if (L) {
            uint32_t hit = CableUnderCrosshair(toolValid ? toolHit.t : 160); if (hit) { cableSel = hit; sel = Sel::Tool; return; }   // (clicking a cable: it is picked, to change it)
            if (!toolValid) return;
            Cable c = looseTool; c.id = cables.nextId++; c.nodes = { CablePoint() }; c.block = looseTool.block.empty() ? HeldBlockName() : looseTool.block;
            cables.cables.push_back(c); CableEdited(c.id); cableSel = c.id; Toast(c.spark ? "Live wire hung - it sparks in play" : "Loose cable hung");
        }
        if (R) {   // right click a cable: taken down
            uint32_t hit = CableUnderCrosshair(toolValid ? toolHit.t : 160);
            if (hit) { cables.cables.erase(std::remove_if(cables.cables.begin(), cables.cables.end(), [&](const Cable& c) { return c.id == hit; }), cables.cables.end()); cableSim.erase(hit); cableGpu.erase(hit); if (cableSel == hit) cableSel = 0; lampScanAge = 99; Toast("Cable taken down"); }
        }
    }

bool App::LooseLook(Cable& c) {   // a loose cable's own: how long, its sparks
        bool ch = false;
        Prop("Length"); ch |= ImGui::SliderFloat("##lcl", &c.length, 0.2f, 16, "%.2f blocks");
        ch |= ImGui::Checkbox("Sparks##lcs", &c.spark); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Its free end sparks now and then in play (a flash of light, a shower of sparks, a twitch).");
        if (c.spark) {
            Prop("Every"); ch |= ImGui::SliderFloat("##lce", &c.sparkEvery, 0.1f, 10, "about %.1f s", ImGuiSliderFlags_Logarithmic);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("About how often (each time a little different, like a real faulty wire).");
            Prop("Sound"); SoundUse su; su.file = c.sparkSound; if (SoundEdit("##lcsnd", su, false)) { c.sparkSound = su.file; ch = true; }
        }
        return ch;
    }

bool App::CableLook(Cable& c, bool loose) {   // its looks: sag, thickness, roundness, wind - true if changed
        bool ch = false;
        if (!loose) { Prop("Hangs"); ch |= ImGui::SliderFloat("##cbs", &c.sag, 0, 6, c.sag < 0.005f ? "tight" : "%.2f blocks"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("How far it hangs down in the middle of each span (0: pulled tight)."); }
        Prop("Thickness"); ch |= ImGui::SliderFloat("##cbt", &c.thick, 0.01f, 0.5f, "%.3f", ImGuiSliderFlags_Logarithmic);
        Prop("Roundness"); ch |= ImGui::SliderInt("##cbr", &c.sides, 3, 12, "%d sides");
        ch |= ImGui::Checkbox("Sways in the wind", &c.wind); if (ImGui::IsItemHovered()) ImGui::SetTooltip("In play it swings gently all the time (more when the weather is windy).");
        return ch;
    }

void App::CableToolInspector() {
        Cable* s = cables.byId(cableSel);
        if (s) {
            ImGui::SeparatorText("This cable");
            ImGui::Text("Looks like: %s", s->block.c_str()); ImGui::SameLine(); if (ImGui::SmallButton("Use the held block##cb")) { s->block = HeldBlockName(); CableEdited(s->id); }
            if (s->loose() && LooseLook(*s)) CableEdited(s->id);
            if (CableLook(*s, s->loose())) CableEdited(s->id);
            for (size_t i = 0; i < s->nodes.size(); i++) {
                ImGui::PushID((int)i); Prop(("Node " + std::to_string(i + 1)).c_str());
                double v[3] = { s->nodes[i].x, s->nodes[i].y, s->nodes[i].z };
                if (ImGui::DragScalarN("##nd", ImGuiDataType_Double, v, 3, 0.02f, nullptr, nullptr, "%.2f")) { s->nodes[i] = { v[0], v[1], v[2] }; CableEdited(s->id); }
                ImGui::PopID();
            }
            if (ImGui::SmallButton("Take it down##cb")) { uint32_t id = s->id; cables.cables.erase(std::remove_if(cables.cables.begin(), cables.cables.end(), [&](const Cable& c) { return c.id == id; }), cables.cables.end()); cableSim.erase(id); cableGpu.erase(id); cableSel = 0; lampScanAge = 99; return; }
            ImGui::SameLine(); if (ImGui::SmallButton("Done##cb")) cableSel = 0;
            return;
        }
        if (toolSel == 8) {   // loose cables
            ImGui::SeparatorText("New loose cables");
            ImGui::Text("Looks like: %s", (looseTool.block.empty() ? HeldBlockName() + " (the held block)" : looseTool.block).c_str());
            if (!looseTool.block.empty()) { ImGui::SameLine(); if (ImGui::SmallButton("Follow the held block##lc")) looseTool.block.clear(); }
            else { ImGui::SameLine(); if (ImGui::SmallButton("Keep this one##lc")) looseTool.block = HeldBlockName(); }
            LooseLook(looseTool); CableLook(looseTool, true);
            Hint("Left click a ceiling or wall where it hangs from: it hangs free from there (Ctrl: on a quarter-block grid).\n"
                 "Click a cable to change it; right click one to take it down.\nIn play it swings when Samus walks through it, shots and bombs hit it - and its end sparks if it is live.");
            return;
        }
        ImGui::SeparatorText("New cables");
        ImGui::Text("Looks like: %s", (cableTool.block.empty() ? HeldBlockName() + " (the held block)" : cableTool.block).c_str());
        if (!cableTool.block.empty()) { ImGui::SameLine(); if (ImGui::SmallButton("Follow the held block##cb")) cableTool.block.clear(); }
        else { ImGui::SameLine(); if (ImGui::SmallButton("Keep this one##cb")) cableTool.block = HeldBlockName(); }
        CableLook(cableTool);
        Hint("Left click a wall where it starts, then where it goes (more clicks: more nodes, it hangs between each). Right click: hung. Ctrl: on a quarter-block grid.\n"
             "It takes the look of the block in your hand (T, pick a block, T back). Click a cable to change it; right click one to take it down.\n"
             "In play it sways when Samus walks through it, and when shots and bombs hit it.");
        if (!cableDraft.empty()) ImGui::Text("%d node%s so far - right click to hang it", (int)cableDraft.size(), cableDraft.size() == 1 ? "" : "s");
        ImGui::Text("%d cables in this world", (int)cables.cables.size());
    }

void App::DrawCablesEditor(ImDrawList* dl) {   // the editor, with the Cable tool out: the one being drawn (as it will hang), the nodes, the picked one
        if (playMode || !toolMode || (toolSel != 7 && toolSel != 8)) return;
        if (toolSel == 8 && toolValid) { V3 p = CablePoint(); Line3D(dl, p, p - V3{ 0, (double)looseTool.length, 0 }, IM_COL32(255, 230, 120, 230)); }   // (how it will hang)
        if (!cableDraft.empty()) {
            Cable c = cableTool; c.nodes = cableDraft; if (toolValid) c.nodes.push_back(CablePoint());
            std::vector<V3> r = cableRest(c); for (size_t i = 0; i + 1 < r.size(); i++) Line3D(dl, r[i], r[i + 1], IM_COL32(255, 230, 120, 230));
        }
        for (const Cable& c : cables.cables) {
            ImU32 col = c.id == cableSel ? IM_COL32(120, 255, 200, 255) : IM_COL32(255, 255, 255, 140);
            for (const V3& n : c.nodes) { const double g = 0.08; Line3D(dl, n - V3{ g, 0, 0 }, n + V3{ g, 0, 0 }, col); Line3D(dl, n - V3{ 0, g, 0 }, n + V3{ 0, g, 0 }, col); Line3D(dl, n - V3{ 0, 0, g }, n + V3{ 0, 0, g }, col); }
            if (c.id == cableSel) { std::vector<V3> r = cableRest(c); for (size_t i = 0; i + 1 < r.size(); i++) Line3D(dl, r[i], r[i + 1], col); }
        }
        if (toolValid) { V3 p = CablePoint(); const double g = 0.06; Line3D(dl, p - V3{ g, 0, 0 }, p + V3{ g, 0, 0 }, IM_COL32(255, 230, 120, 255)); Line3D(dl, p - V3{ 0, g, 0 }, p + V3{ 0, g, 0 }, IM_COL32(255, 230, 120, 255)); Line3D(dl, p - V3{ 0, 0, g }, p + V3{ 0, 0, g }, IM_COL32(255, 230, 120, 255)); }
    }

void App::UpdateCables(double dt) {   // play: Samus, shots and the wind move them
        if (cables.cables.empty()) return;
        double t = animTime; V3 feet = player.feet; double rad = player.halfW + 0.05;
        int steps = std::clamp((int)std::ceil(dt / (1.0 / 60)), 1, 4); double h = dt / steps;
        for (const Cable& c : cables.cables) {
            CableSim& s = CableSimOf(c); Box3 b = s.bounds(); double pad = c.thick + 1.0;
            bool nearHer = feet.x > b.lo.x - pad && feet.x < b.hi.x + pad && feet.z > b.lo.z - pad && feet.z < b.hi.z + pad && feet.y < b.hi.y + pad && feet.y + player.height > b.lo.y - pad;
            if (nearHer) s.pushCapsule(feet, player.height, rad + c.thick, player.vel);
            for (const Shot& sh : shots) {
                V3 a = sh.pos - sh.dir * (sh.speed * dt); if (std::max(a.x, sh.pos.x) < b.lo.x - 1 || std::min(a.x, sh.pos.x) > b.hi.x + 1 || std::max(a.z, sh.pos.z) < b.lo.z - 1 || std::min(a.z, sh.pos.z) > b.hi.z + 1) continue;
                s.impulse(a, sh.pos, 0.35 + c.thick, sh.dir * (sh.missile ? 14.0 : sh.charged ? 9.0 : 4.0));
            }
            if (c.loose() && c.spark && !s.p.empty()) {   // a live wire: its end sparks now and then (a flash, a shower, a twitch)
                float& in = cableSparkIn[c.id]; if (in <= 0 || in > c.sparkEvery * 3) in = c.sparkEvery * (0.3f + 1.4f * (float)((c.id * 2654435761u >> 8) % 1000) / 1000.f);
                in -= (float)dt;
                if (in <= 0) {
                    V3 tip = s.p.back(), dir = s.p.size() > 1 ? Norm(s.p.back() - s.p[s.p.size() - 2]) : V3{ 0, -1, 0 };
                    ParticleSettings ps = particlePreset("Sparks"); ps.burst = 10 + (int)(CableRand() % 14); ps.speed = 4.5f; SpawnFx(ps, tip, dir);
                    flashes.push_back({ tip, 0.f, { 1.7, 1.6, 1.3 }, 3.5 });
                    if (!c.sparkSound.empty()) { SoundUse su; su.file = c.sparkSound; su.pitchVar = 0.15f; PlaySoundIn(SND_WORLD, su, 0.8f, &tip); }
                    double a = (CableRand() % 6283) / 1000.0; s.impulse(tip, tip, 0.8, V3{ std::cos(a), 0.3, std::sin(a) } * (2.5 + (CableRand() % 100) / 40.0));   // (it twitches)
                    in = c.sparkEvery * (0.4f + 1.2f * (float)(CableRand() % 1000) / 1000.f);
                }
            }
            V3 wind{ 0, 0, 0 };
            if (c.wind) { double k = (0.6 + 2.5 * weather.now.wind) * (0.55 + 0.3 * std::sin(t * 0.9 + c.id * 1.3) + 0.15 * std::sin(t * 2.7 + c.id)); wind = V3{ std::cos(c.id * 0.7), 0, std::sin(c.id * 0.7) } * k; s.asleep = false; }
            if (s.asleep) continue;
            for (int i = 0; i < steps; i++) s.step(h, { 0, -20, 0 }, wind);
            cableDirty.insert(c.id);
        }
    }

void App::CableBlast(V3 at, double reach, double strength) { if (!playMode) return; for (const Cable& c : cables.cables) if (CableSimOf(c).blast(at, reach, strength)) cableDirty.insert(c.id); }

void App::BuildCableMesh(const Cable& c, const std::vector<V3>& pts) {   // a tube along its points, with its block's side texture
        ModelGpu& g = cableGpu[c.id]; g.parts.clear(); if (pts.size() < 2) return;
        BlockId b = reg.find(c.block); if (b == AIR || !reg.has(b)) b = reg.find("stone"); const BlockDef& d = reg.get(b); int none[3] = { 0, 0, 0 };
        V3 org = pts[0]; cableOrg[c.id] = org; int S = std::clamp(c.sides, 3, 16); double r = c.thick * 0.5;
        uint32_t lit = packLit(1.f, none, d.light > 0, d.mirror ? 1.f : d.shine, d.mirror, d.roughness); float layer = (float)d.tex[0];
        MeshData md; V3 nrm{ 0, 0, 0 }; double along = 0, uScale = 1.0 / std::max(0.25, 2 * 3.14159265 * r * 2);   // (the texture about square on it)
        for (size_t i = 0; i < pts.size(); i++) {
            V3 tg = Norm(pts[std::min(i + 1, pts.size() - 1)] - pts[i > 0 ? i - 1 : 0]);
            if (i == 0) { V3 up = std::fabs(tg.y) < 0.9 ? V3{ 0, 1, 0 } : V3{ 1, 0, 0 }; nrm = Norm(cross(cross(tg, up), tg)); }
            else { nrm = Norm(nrm - tg * dot(nrm, tg)); }   // (carried along: it doesn't twist)
            V3 bn = cross(tg, nrm); if (i > 0) along += length(pts[i] - pts[i - 1]);
            for (int k = 0; k <= S; k++) {
                double a = 2 * 3.14159265 * k / S; V3 n = nrm * std::cos(a) + bn * std::sin(a), p = pts[i] + n * r - org;
                double ax = std::fabs(n.x), ay = std::fabs(n.y), az = std::fabs(n.z); int f = ax >= ay && ax >= az ? (n.x > 0 ? 0 : 1) : ay >= az ? (n.y > 0 ? 2 : 3) : (n.z > 0 ? 4 : 5);
                md.v.push_back({ (float)p.x, (float)p.y, (float)p.z, (float)(along * uScale), (float)k / S, layer, lit, packNormal((float)n.x, (float)n.y, (float)n.z, f) });
            }
        }
        uint32_t W = (uint32_t)S + 1;
        for (uint32_t i = 0; i + 1 < (uint32_t)pts.size(); i++) for (uint32_t k = 0; k < (uint32_t)S; k++) {
            uint32_t q[4] = { i * W + k, (i + 1) * W + k, (i + 1) * W + k + 1, i * W + k + 1 }; uint32_t tri[6] = { 0, 1, 2, 0, 2, 3 };
            for (int ti = 0; ti < 2; ti++) {
                uint32_t i0 = q[tri[ti * 3]], i1 = q[tri[ti * 3 + 1]], i2 = q[tri[ti * 3 + 2]]; const Vtx &A = md.v[i0], &B = md.v[i1], &C = md.v[i2];
                V3 e1{ B.x - A.x, B.y - A.y, B.z - A.z }, e2{ C.x - A.x, C.y - A.y, C.z - A.z }, ctr{ (A.x + B.x + C.x) / 3.0, (A.y + B.y + C.y) / 3.0, (A.z + B.z + C.z) / 3.0 };
                V3 axisP = pts[i] - org; V3 tg = pts[i + 1] - pts[i]; V3 rel = ctr - axisP; V3 out = rel - Norm(tg) * dot(rel, Norm(tg));   // (outward: away from its middle line)
                if (dot(cross(e1, e2), out) < 0) std::swap(i1, i2);   // (wound as the blocks are)
                md.i.insert(md.i.end(), { i0, i1, i2 });
            }
        }
        if (c.loose()) {   // its free end: closed (else you see into the tube from below)
            V3 tg = Norm(pts.back() - pts[pts.size() - 2]), e = pts.back() - org; uint32_t base = (uint32_t)(pts.size() - 1) * W, mid = (uint32_t)md.v.size();
            int f = std::fabs(tg.x) >= std::fabs(tg.y) && std::fabs(tg.x) >= std::fabs(tg.z) ? (tg.x > 0 ? 0 : 1) : std::fabs(tg.y) >= std::fabs(tg.z) ? (tg.y > 0 ? 2 : 3) : (tg.z > 0 ? 4 : 5);
            md.v.push_back({ (float)e.x, (float)e.y, (float)e.z, 0.5f, 0.5f, layer, lit, packNormal((float)tg.x, (float)tg.y, (float)tg.z, f) });
            for (uint32_t k = 0; k < (uint32_t)S; k++) {
                uint32_t i1 = base + k, i2 = base + k + 1; const Vtx &A = md.v[mid], &B = md.v[i1], &C = md.v[i2];
                V3 e1{ B.x - A.x, B.y - A.y, B.z - A.z }, e2{ C.x - A.x, C.y - A.y, C.z - A.z };
                if (dot(cross(e1, e2), tg) < 0) std::swap(i1, i2);   // (facing out of the end)
                md.i.insert(md.i.end(), { mid, i1, i2 });
            }
        }
        GpuChunk gc; Upload(md, gc.vbO, gc.ibO, gc.nO); g.parts.push_back({ I3{ 0, 0, 0 }, std::move(gc) });
    }

void App::DrawCables(int pass, V3 cam) {
        if (pass != 0 || cables.cables.empty()) return;
        for (const Cable& c : cables.cables) {
            if (cableDirty.count(c.id) || !cableGpu.count(c.id)) { auto it = cableSim.find(c.id); BuildCableMesh(c, it != cableSim.end() ? it->second.p : cableRest(c)); }
            const ModelGpu& g = cableGpu[c.id]; if (g.parts.empty() || !g.parts[0].second.nO) continue;
            V3 org = cableOrg[c.id] - cam; BindModelTex(g, "");
            ChunkCB cc{ { (float)org.x, (float)org.y, (float)org.z, 0 }, { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 } };
            ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0);
            const GpuChunk& gc = g.parts[0].second; UINT stride = sizeof(Vtx), off = 0; ctx->IASetVertexBuffers(0, 1, gc.vbO.GetAddressOf(), &stride, &off); ctx->IASetIndexBuffer(gc.ibO.Get(), DXGI_FORMAT_R32_UINT, 0);
            ctx->DrawIndexed(gc.nO, 0, 0);
        }
        cableDirty.clear();
    }

void App::BreakToolClick(bool L, bool R) {   // tool slot 5: left marks (hold and sweep to paint), right unmarks
        if (!toolValid) return;
        int x = toolHit.x, y = toolHit.y, z = toolHit.z;
        if (L) { const std::string* b = breakables.breaker(x, y, z); if (!b || *b != breakTool) breakables.mark(x, y, z, breakTool); }
        if (R) breakables.unmark(x, y, z);
    }

void App::BreakToolInspector() {
        Prop("Breaks with"); BreakerCombo("##bt", breakTool);
        Hint("Left click marks a block (hold and sweep to mark many), right click unmarks it. In the game, marked blocks break when hit with what you picked, and come back when Play ends. The outline colour says what breaks them.");
        ImGui::Text("%d blocks marked in this world", (int)breakables.marks.size());
        if (!breakables.marks.empty() && ImGui::SmallButton("Unmark all")) { breakables.marks.clear(); Toast("All marks removed"); }
        ImGui::TextDisabled("A box of blocks: the selection box tool can mark it too.");
    }

bool App::KindFits(const WorldObject& o, const std::string& k) {
        if (k == "zone") return o.kind == ObjKind::Trigger;
        if (k == "door") return o.kind == ObjKind::Door;
        if (k == "platform") return o.kind == ObjKind::Platform;
        if (k == "light") return o.kind == ObjKind::Light || o.kind == ObjKind::Particles;
        if (k == "enemy") return o.kind == ObjKind::Enemy;
        if (k == "breakable") return o.brk.on;
        return true;
    }

std::vector<std::string> App::NamesOf(const std::string& kind) const {
        std::vector<std::string> v;
        for (const WorldObject& o : objects) if (!o.name.empty() && (kind == "scannable" ? ScanDefOf(o) != nullptr : KindFits(o, kind)) && std::find(v.begin(), v.end(), o.name) == v.end()) v.push_back(o.name);
        std::sort(v.begin(), v.end()); return v;
    }

std::vector<std::string> App::KnownNames(char what) const {
        std::vector<std::string> v; auto add = [&](const std::string& n) { if (!n.empty() && std::find(v.begin(), v.end(), n) == v.end()) v.push_back(n); };
        for (const WorldObject& o : objects) {
            if (what == 'k') { if (o.kind == ObjKind::Pickup && o.pickup.type == PickupType::Key) add(o.pickup.name); if (o.kind == ObjKind::Door) add(o.door.key); }
            if (what == 'c' && o.kind == ObjKind::Pickup && o.pickup.type != PickupType::Health) add(o.pickup.name);
            if (what == 'p' && o.kind == ObjKind::Pickup) add(o.pickup.type == PickupType::Health ? "Health" : o.pickup.name);
        }
        if (what == 'f') for (const EventCard& c : events) { for (auto& i : c.ifs) if (i.kind == If::FlagOn || i.kind == If::FlagOff) add(i.name); for (auto& d : c.dos) if (d.kind == Do::FlagOn || d.kind == Do::FlagOff) add(d.text); }
        if (what == 'k') for (const EventCard& c : events) for (auto& d : c.dos) if (d.kind == Do::GiveKey) add(d.text);
        if (what == 'h') for (const HudPlane& p : hud.planes) for (const HudElement& e : p.elements) add(e.name);
        if (what == 'c') for (const EventCard& c : events) for (auto& d : c.dos) if (d.kind == Do::AddCount) add(d.text);
        std::sort(v.begin(), v.end()); return v;
    }

bool App::ObjectPick(const char* id, std::string& v, const char* kind, bool allowAny) {
        std::vector<std::string> names = NamesOf(kind); bool ch = false;
        std::string shown = v.empty() ? (allowAny ? "(any)" : "(pick one)") : v;
        bool missing = !v.empty() && std::find(names.begin(), names.end(), v) == names.end();
        if (missing) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.55f, 0.4f, 1));
        if (ImGui::BeginCombo(id, shown.c_str())) {
            if (missing) ImGui::PopStyleColor();
            if (allowAny && ImGui::Selectable("(any)", v.empty())) { v.clear(); ch = true; }
            for (const std::string& n : names) if (ImGui::Selectable(n.c_str(), v == n)) { v = n; ch = true; }
            if (names.empty()) ImGui::TextDisabled(std::string(kind) == "any" ? "Name an object in the Inspector first" : "No %s with a name yet", kind);
            ImGui::EndCombo();
        } else if (missing) ImGui::PopStyleColor();
        if (missing && ImGui::IsItemHovered()) ImGui::SetTooltip("There is no object called \"%s\" in this world", v.c_str());
        return ch;
    }

bool App::NamePick(const char* id, std::string& v, char what, const char* hint) {
        float bw = ImGui::GetFrameHeight(); bool ch = false;
        ImGui::SetNextItemWidth(std::max(40.f, ImGui::GetContentRegionAvail().x - bw - ImGui::GetStyle().ItemSpacing.x));
        ch |= ImGui::InputTextWithHint(id, hint, &v);
        ImGui::SameLine(); std::string pid = std::string(id) + "pick";
        if (ImGui::BeginCombo(pid.c_str(), "", ImGuiComboFlags_NoPreview | ImGuiComboFlags_PopupAlignLeft)) {
            auto names = KnownNames(what);
            for (const std::string& n : names) if (ImGui::Selectable(n.c_str(), v == n)) { v = n; ch = true; }
            if (names.empty()) ImGui::TextDisabled("Nothing yet: type a name");
            ImGui::EndCombo();
        }
        return ch;
    }

char App::NameKind(Do d) { return d == Do::GiveKey || d == Do::TakeKey ? 'k' : d == Do::AddCount ? 'c' : d == Do::HudShow || d == Do::HudHide || d == Do::HudFlash ? 'h' : 'f'; }

EventCard App::Template(int t) {
        EventCard c; std::string zone = FirstName("zone"), door = FirstName("door"), light = FirstName("light"), plat = FirstName("platform");
        switch (t) {
        case 0: c.name = "Welcome message"; c.when = { When::EnterZone, zone }; c.once = true; c.dos = { { Do::Message, "", "Welcome!", 3 } }; break;
        case 1: c.name = "Key opens the door"; c.when = { When::EnterZone, zone }; c.ifs = { { If::HasKey, "Red key" } }; c.dos = { { Do::UnlockDoor, door }, { Do::OpenDoor, door } }; break;
        case 2: c.name = "Trap: doors shut"; c.when = { When::EnterZone, zone }; c.once = true;
            c.dos = { { Do::CloseDoor, door }, { Do::LockDoor, door }, { Do::Message, "", "It's a trap!", 2 }, { Do::Wait, "", "", 5 }, { Do::UnlockDoor, door }, { Do::OpenDoor, door } }; break;
        case 3: c.name = "Collect 3 gems"; c.when = { When::CountReaches, "Gem", 3 }; c.dos = { { Do::Message, "", "All gems found!", 3 }, { Do::OpenDoor, door } }; break;
        case 4: c.name = "Lights on"; c.when = { When::EnterZone, zone }; c.dos = { { Do::LightOn, light }, { Do::Particles, light, "Sparks" } }; break;
        case 5: c.name = "Call the lift"; c.when = { When::Shot, "" }; c.dos = { { Do::MovePlatform, plat } }; break;
        case 7: c.name = "Low energy warning"; c.when = { When::Every, "", 1 }; c.ifs = { { If::HealthBelow, "", 30 } }; c.dos = { { Do::HudFlash, "", "Energy" } }; break;
        case 6: c.name = "Hidden at the start"; c.when = { When::GameStarts }; c.dos = { { Do::Hide, FirstName("any") } }; break;
        }
        return c;
    }

void App::ShowTab(const char* name) {   // bring a docked panel to the front (its tab selected)
        ImGuiWindow* w = ImGui::FindWindowByName(name);
        if (!w) { ImGui::SetNextWindowFocus(); return; }
        ImGui::FocusWindow(w);
        if (w->DockNode && w->DockNode->TabBar) w->DockNode->TabBar->NextSelectedTabId = w->TabId;
    }

bool App::InlineFields(const Need& n, std::string& obj, std::string& name, std::string& text, float& num, char nk, bool anyObj, bool isWhen, bool isParticles, float width) {
        int count = (int)n.object + (int)n.name + (int)n.text + (int)n.number; if (!count) return false;
        float sp = ImGui::GetStyle().ItemSpacing.x, w = std::floor((width - sp * (count - 1)) / count); bool ch = false; bool first = true;
        auto next = [&] { if (!first) ImGui::SameLine(); first = false; ImGui::SetNextItemWidth(w); };
        if (n.object) { next(); ch |= ObjectPick("##obj", obj, n.objectKind, anyObj); if (ImGui::IsItemHovered() && !obj.empty()) ImGui::SetTooltip("%s", obj.c_str()); }
        if (n.name) { if (!first) ImGui::SameLine(); first = false; ImGui::BeginGroup(); ImGui::PushItemWidth(w); ch |= NamePickW("##nm", isWhen ? obj : name, nk, NameHint(nk), w); ImGui::PopItemWidth(); ImGui::EndGroup(); }
        if (n.text) {
            next();
            if (isParticles) { if (ImGui::BeginCombo("##fx", text.empty() ? "Sparks" : text.c_str())) { for (auto& pn : particlePresets()) if (ImGui::Selectable(pn.c_str(), text == pn)) { text = pn; ch = true; } ImGui::EndCombo(); } }
            else if (inlineChoices) { const auto& cs = *inlineChoices; if (ImGui::BeginCombo("##ch", text.empty() ? cs[0].c_str() : text.c_str())) { for (auto& cn : cs) if (ImGui::Selectable(cn.c_str(), text == cn)) { text = cn; ch = true; } ImGui::EndCombo(); } }
            else ch |= ImGui::InputTextWithHint("##txt", inlineTextHint ? inlineTextHint : "what it says", &text);
        }
        if (n.number) { next(); std::string f = std::string("%.1f ") + (std::string(n.numberLabel) == "seconds" ? "s" : n.numberLabel); ch |= ImGui::DragFloat("##num", &num, 0.1f, 0, 10000, f.c_str()); }
        return ch;
    }

bool App::NamePickW(const char* id, std::string& v, char what, const char* hint, float w) {
        float bw = ImGui::GetFrameHeight(); bool ch = false;
        ImGui::SetNextItemWidth(std::max(30.f, w - bw - ImGui::GetStyle().ItemSpacing.x));
        ch |= ImGui::InputTextWithHint(id, hint, &v);
        ImGui::SameLine(); std::string pid = std::string(id) + "pick";
        if (ImGui::BeginCombo(pid.c_str(), "", ImGuiComboFlags_NoPreview | ImGuiComboFlags_PopupAlignLeft)) {
            auto names = KnownNames(what);
            for (const std::string& n : names) if (ImGui::Selectable(n.c_str(), v == n)) { v = n; ch = true; }
            if (names.empty()) ImGui::TextDisabled("Nothing yet: type a name");
            ImGui::EndCombo();
        }
        return ch;
    }

void App::CardEditor(EventCard& c, bool& ch) {
        float ui = settings.uiScale, bw = ImGui::GetFrameHeight(), sp = ImGui::GetStyle().ItemSpacing.x;
        ch |= ImGui::Checkbox("##on", &c.enabled); if (ImGui::IsItemHovered()) ImGui::SetTooltip("On / off");
        ImGui::SameLine(); ImGui::SetNextItemWidth(std::min(260 * ui, ImGui::GetContentRegionAvail().x * 0.5f)); ch |= ImGui::InputTextWithHint("##name", "card name", &c.name);
        ImGui::SameLine(); ch |= ImGui::Checkbox("Only once", &c.once);
        if (playMode) { ImGui::SameLine(); ImGui::TextDisabled("  ran %d times", evRun.firedCount(evSel)); }
        bool wide = ImGui::GetContentRegionAvail().x > 760 * ui;
        auto whenCol = [&] {
            SectionLabel("WHEN", ImVec4(1, 0.75f, 0.35f, 1));
            ImGui::PushID("when"); bool kc; std::string dummy;
            KindRow(c.when.kind, 0, kc);
            if (kc) { const Need& n = needOf(c.when.kind); if (n.object) c.when.target = FirstName(n.objectKind); else if (!n.name) c.when.target.clear(); if (c.when.kind == When::Every || c.when.kind == When::After) c.when.number = 5; ch = true; }
            ch |= InlineFields(needOf(c.when.kind), c.when.target, dummy, dummy, c.when.number, NameKind(c.when.kind), true, true, false, ImGui::GetContentRegionAvail().x);
            ImGui::PopID();
        };
        auto ifCol = [&] {
            SectionLabel(c.ifs.empty() ? "ONLY IF  (always)" : "ONLY IF  (all of these)", ImVec4(0.55f, 0.8f, 1, 1));
            int drop = -1;
            for (int k = 0; k < (int)c.ifs.size(); k++) {
                EventIf& e = c.ifs[k]; ImGui::PushID(1000 + k); bool kc; std::string o, t;
                KindRow(e.kind, bw + sp, kc); ch |= kc;
                ch |= InlineFields(needOf(e.kind), o, e.name, t, e.number, NameKind(e.kind), false, false, false, ImGui::GetContentRegionAvail().x - bw - sp);
                ImGui::SameLine(); if (ImGui::Button("x", ImVec2(bw, 0))) drop = k;
                ImGui::PopID();
            }
            if (drop >= 0) { c.ifs.erase(c.ifs.begin() + drop); ch = true; }
            if (ImGui::SmallButton("+ condition")) { auto keys = KnownNames('k'); c.ifs.push_back({ If::HasKey, keys.empty() ? "Red key" : keys[0] }); ch = true; }
        };
        auto doCol = [&] {
            SectionLabel("DO  (in order)", ImVec4(0.6f, 1, 0.6f, 1));
            int drop = -1, up = -1;
            for (int k = 0; k < (int)c.dos.size(); k++) {
                EventDo& d = c.dos[k]; ImGui::PushID(2000 + k); bool kc;
                ImGui::AlignTextToFramePadding(); ImGui::TextDisabled("%d", k + 1); ImGui::SameLine();
                float btn = bw * 2 + sp * 2;
                KindRow(d.kind, btn, kc);
                if (kc) { const Need& n = needOf(d.kind); if (n.object && d.target.empty()) d.target = FirstName(n.objectKind); if (d.kind == Do::Wait) d.number = 1; ch = true; }
                if (d.kind == Do::PlayMusic) { ImGui::SameLine(); ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - btn); { SoundUse u; u.file = d.text; if (MusicEdit("evmus", u)) { d.text = u.file; ch = true; } } }
                else { static const std::vector<std::string> glassNames = glassHitNames();
                       std::vector<std::string> cutNames = CutsceneNames();
                       inlineTextHint = d.kind == Do::Countdown ? "label (Escape!)" : d.kind == Do::PlayCutscene ? "cutscene name" : nullptr; inlineChoices = d.kind == Do::VisorEffect ? &glassNames : d.kind == Do::PlayCutscene && !cutNames.empty() ? &cutNames : nullptr;
                       if (kc && d.kind == Do::VisorEffect) { d.text = glassNames[0]; d.number = 1; }
                       ch |= InlineFields(needOf(d.kind), d.target, d.text, d.text, d.number, NameKind(d.kind), false, false, d.kind == Do::Particles, ImGui::GetContentRegionAvail().x - btn); inlineTextHint = nullptr; inlineChoices = nullptr; }
                ImGui::SameLine(); ImGui::BeginDisabled(k == 0); if (ImGui::ArrowButton("##up", ImGuiDir_Up)) up = k; ImGui::EndDisabled();
                ImGui::SameLine(); if (ImGui::Button("x", ImVec2(bw, 0))) drop = k;
                ImGui::PopID();
            }
            if (drop >= 0) { c.dos.erase(c.dos.begin() + drop); ch = true; }
            if (up > 0) { std::swap(c.dos[up], c.dos[up - 1]); ch = true; }
            if (ImGui::SmallButton("+ action")) { c.dos.push_back({ Do::Message, "", "Hello!", 3 }); ch = true; }
        };
        if (wide && ImGui::BeginTable("parts", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_PadOuterX)) {
            ImGui::TableSetupColumn("w", ImGuiTableColumnFlags_WidthStretch, 1.0f); ImGui::TableSetupColumn("i", ImGuiTableColumnFlags_WidthStretch, 1.0f); ImGui::TableSetupColumn("d", ImGuiTableColumnFlags_WidthStretch, 1.6f);
            ImGui::TableNextColumn(); whenCol(); ImGui::TableNextColumn(); ifCol(); ImGui::TableNextColumn(); doCol();
            ImGui::EndTable();
        } else { whenCol(); ImGui::Spacing(); ifCol(); ImGui::Spacing(); doCol(); }
    }

void App::EventsPanel() {
        if (ImGuiWindow* a = ImGui::FindWindowByName("Assets")) if (a->DockId) ImGui::SetNextWindowDockID(a->DockId, evShotPose == 2 ? ImGuiCond_Always : ImGuiCond_FirstUseEver);
        if (evShotPose == 1) {   // screenshots: the panel floating big, to show the wide layout
            const ImGuiViewport* vp = ImGui::GetMainViewport();
            ImGui::SetNextWindowDockID(0, ImGuiCond_Always); ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + 30, vp->WorkPos.y + 120), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x - 60, vp->WorkSize.y * 0.55f), ImGuiCond_Always); ImGui::SetNextWindowFocus();
        }
        if (evShotPose == 2) evShotPose = 0;
        if (focusEvents) { ShowTab("Events"); focusEvents = false; }
        if (!ImGui::Begin("Events")) { ImGui::End(); return; }
        float ui = settings.uiScale; bool ch = false;
        if (ImGui::Button("+ New card")) { EventCard c; c.when.target = FirstName("zone"); c.name = "Event " + std::to_string(events.size() + 1); events.push_back(c); evSel = (int)events.size() - 1; ch = true; }
        ImGui::SameLine(); ImGui::SetNextItemWidth(200 * ui);
        if (ImGui::BeginCombo("##tpl", "+ From an example...")) {
            const char* tn[] = { "Message when you walk in", "A key opens a door", "Trap: the door shuts for 5 s", "Collect 3 gems, a door opens", "Lights on when you walk in", "Shoot it: the lift comes", "Hidden until something shows it", "Low energy: flash the HUD" };
            for (int t = 0; t < 8; t++) if (ImGui::Selectable(tn[t])) { events.push_back(Template(t)); evSel = (int)events.size() - 1; ch = true; }
            ImGui::EndCombo();
        }
        if (playMode && !evRun.flags.empty()) { std::string f; for (auto& x : evRun.flags) f += (f.empty() ? "" : ", ") + x; ImGui::SameLine(); ImGui::TextColored(ImVec4(0.6f, 0.9f, 1, 1), "  Flags on: %s", f.c_str()); }
        else { ImGui::SameLine(); ImGui::TextDisabled(playMode ? "  Cards light up when they run." : "  Objects are found by name."); }
        if (events.empty()) { ImGui::Separator(); Hint("No event cards yet. A card says: when something happens (the player walks into a zone, a door is shot...), only if something is true (has a key...), do these things in order (open a door, show a message, switch on a light...). Try \"+ From an example...\"."); ImGui::End(); return; }
        evSel = std::clamp(evSel, 0, (int)events.size() - 1);
        // left: every card as one sentence; right: the picked card
        ImGui::BeginChild("list", ImVec2(std::max(220 * ui, ImGui::GetContentRegionAvail().x * 0.3f), 0), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX);
        int drop = -1, dup = -1, moveBy = 0, moveFrom = -1;
        for (int i = 0; i < (int)events.size(); i++) {
            EventCard& c = events[i]; ImGui::PushID(i);
            double lit = playMode && evFlash.count(i) ? std::max(0.0, 1 - (animTime - evFlash[i]) / 1.2) : 0;
            ImVec2 p0 = ImGui::GetCursorScreenPos(); float rightX = p0.x + ImGui::GetContentRegionAvail().x;
            ImGui::BeginGroup();
            ImGui::PushStyleColor(ImGuiCol_Text, c.enabled ? ImVec4(1, 1, 1, 1) : ImVec4(0.5f, 0.5f, 0.5f, 1));
            if (ImGui::Selectable(c.name.empty() ? "(no name)" : c.name.c_str(), evSel == i)) evSel = i;
            ImGui::PopStyleColor();
            if (ImGui::BeginPopupContextItem("cardmenu")) {
                if (ImGui::MenuItem("Duplicate")) dup = i;
                if (ImGui::MenuItem("Move up", nullptr, false, i > 0)) { moveBy = -1; moveFrom = i; }
                if (ImGui::MenuItem("Move down", nullptr, false, i + 1 < (int)events.size())) { moveBy = 1; moveFrom = i; }
                if (ImGui::MenuItem(c.enabled ? "Switch off" : "Switch on")) { c.enabled = !c.enabled; ch = true; }
                ImGui::Separator(); if (ImGui::MenuItem("Delete")) drop = i;
                ImGui::EndPopup();
            }
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.62f, 0.64f, 0.7f, c.enabled ? 1.f : 0.5f));
            ImGui::Indent(8 * ui); ImGui::PushTextWrapPos(0); ImGui::TextUnformatted(describe(c).c_str()); ImGui::PopTextWrapPos(); ImGui::Unindent(8 * ui);
            ImGui::PopStyleColor();
            ImGui::EndGroup();
            if (ImGui::IsItemClicked()) evSel = i;
            if (lit > 0) { ImVec2 p1(rightX, ImGui::GetItemRectMax().y);
                ImGui::GetWindowDrawList()->AddRect(ImVec2(p0.x - 3, p0.y - 2), ImVec2(p1.x, p1.y + 2), IM_COL32(255, 200, 80, (int)(255 * lit)), 4.0f, 2.0f, 0); }
            ImGui::Spacing();
            ImGui::PopID();
        }
        ImGui::EndChild();
        if (dup >= 0) { EventCard c = events[dup]; c.name += " copy"; events.insert(events.begin() + dup + 1, c); evSel = dup + 1; ch = true; }
        if (drop >= 0) { events.erase(events.begin() + drop); ch = true; }
        if (moveFrom >= 0) { std::swap(events[moveFrom], events[moveFrom + moveBy]); evSel = moveFrom + moveBy; ch = true; }
        if (events.empty()) { ImGui::End(); return; }
        evSel = std::clamp(evSel, 0, (int)events.size() - 1);
        ImGui::SameLine();
        ImGui::BeginChild("edit", ImVec2(0, 0), ImGuiChildFlags_Borders);
        ImGui::PushID(evSel); CardEditor(events[evSel], ch); ImGui::PopID();
        ImGui::Spacing(); ImGui::TextDisabled("Right-click a card on the left to duplicate, move or delete it.");
        ImGui::EndChild();
        ImGui::End();
        (void)ch;
    }

void App::FolderDrop(FolderKind& k, const std::string& path) {   // things (or folders) dropped onto a folder
        if (!ImGui::BeginDragDropTarget()) return;
        if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload(k.dragType)) { std::string item((const char*)pl->Data); FolderKind kk = k; folderAction = [kk, item, path] { kk.moveItem(item, path); }; }
        std::string ft = std::string("PRIM_FOLDER") + std::to_string(k.kind);
        if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload(ft.c_str())) {
            std::string src((const char*)pl->Data); FolderKind kk = k;
            folderAction = [kk, src, path] { std::string to = FolderTree::join(path, FolderTree::leaf(src)); if (kk.tree->rename(src, to)) kk.renamed(src, to); };
        }
        ImGui::EndDragDropTarget();
    }

void App::FolderMenu(FolderKind& k, const std::string& path) {   // right-click a folder: a new one inside, rename, delete
        if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) folderText = path.empty() ? "New folder" : FolderTree::leaf(path);
        if (!ImGui::BeginPopupContextItem("fmenu")) return;
        ImGui::SetNextItemWidth(200 * settings.uiScale); ImGui::InputText("##fname", &folderText);
        FolderKind kk = k; std::string name = FolderTree::clean(folderText);
        ImGui::BeginDisabled(name.empty());
        if (ImGui::Button(path.empty() ? "New folder" : "New folder inside")) { std::string np = FolderTree::join(path, name); folderAction = [kk, np] { kk.tree->add(np); }; ImGui::CloseCurrentPopup(); }
        if (!path.empty()) {
            ImGui::SameLine();
            if (ImGui::Button("Rename")) { std::string to = FolderTree::join(FolderTree::parent(path), name); folderAction = [kk, path, to] { if (kk.tree->rename(path, to)) kk.renamed(path, to); }; ImGui::CloseCurrentPopup(); }
        }
        ImGui::EndDisabled();
        if (!path.empty()) {
            ImGui::Separator();
            if (ImGui::MenuItem("Delete folder (what is in it moves up one)")) folderAction = [kk, path] { kk.deleted(path); kk.tree->remove(path); };
        }
        ImGui::EndPopup();
    }

void App::FolderNodes(FolderKind& k, const std::string& parent) {
        for (const std::string& p : k.tree->children(parent)) {
            ImGui::PushID(p.c_str());
            bool leaf = k.tree->children(p).empty(), sel = k.showing() && *k.selected == p;
            ImGuiTreeNodeFlags f = ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick | (leaf ? ImGuiTreeNodeFlags_Leaf : 0) | (sel ? ImGuiTreeNodeFlags_Selected : 0);
            bool open = ImGui::TreeNodeEx("f", f, "%s  (%d)", FolderTree::leaf(p).c_str(), k.count(p));
            if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) { *k.selected = p; assetKind = k.kind; }
            if (ImGui::BeginDragDropSource()) {   // folders can be dragged into other folders
                std::string ft = std::string("PRIM_FOLDER") + std::to_string(k.kind); ImGui::SetDragDropPayload(ft.c_str(), p.c_str(), p.size() + 1);
                ImGui::Text("Folder %s", FolderTree::leaf(p).c_str()); ImGui::EndDragDropSource();
            }
            FolderDrop(k, p); FolderMenu(k, p);
            if (open) { FolderNodes(k, p); ImGui::TreePop(); }
            ImGui::PopID();
        }
    }

void App::DragItem(const char* type, const std::string& name) {   // the last item can be dragged onto a folder
        if (ImGui::BeginDragDropSource()) { ImGui::SetDragDropPayload(type, name.c_str(), name.size() + 1); ImGui::Text("%s", name.c_str()); ImGui::EndDragDropSource(); }
    }

void App::SetBlockFolder(BlockId id, const std::string& folder) {
        if (!reg.has(id)) return; BlockDef nd = reg.get(id); nd.category = folder.empty() ? "Building" : folder;
        ChangeBlocks([&] { reg.put(id, nd); }); library.saveBlocks(reg); assetFolders.blocks.add(nd.category);
    }

App::FolderKind App::ObjectFolders() {   // objects keep their folder on themselves; empty folders are remembered here
        for (auto& o : objects) if (!FolderTree::clean(o.folder).empty()) assetFolders.objects.add(o.folder);
        FolderKind k; k.kind = 9; k.tree = &assetFolders.objects; k.dragType = "PRIM_OBJ"; k.selected = &objFolderSel; k.showing = [] { return false; };
        k.count = [this](const std::string& f) { int n = 0; for (auto& o : objects) n += FolderTree::within(FolderTree::clean(o.folder), f); return n; };
        k.moveItem = [this](const std::string& item, const std::string& f) { for (auto& o : objects) if (o.name == item) { o.folder = f; break; } SaveObjectsNow(); };
        k.renamed = [this](const std::string& a, const std::string& b) { for (auto& o : objects) o.folder = FolderTree::moved(FolderTree::clean(o.folder), a, b); SaveObjectsNow(); };
        k.deleted = [this](const std::string& f) { std::string up = FolderTree::parent(f); for (auto& o : objects) if (FolderTree::within(FolderTree::clean(o.folder), f)) o.folder = up; SaveObjectsNow(); };
        return k;
    }

App::FolderKind App::TextureFolders() {
        FolderKind k; k.kind = 1; k.tree = &assetFolders.textures; k.dragType = "PRIM_TEX"; k.selected = &assetCat; k.showing = [this] { return assetKind == 1; };
        k.count = [this](const std::string& f) { int n = 0; for (int t = 1; t < (int)reg.textureCount(); t++) if (!reg.image(t).variant()) n += FolderTree::within(assetFolders.folderOf(assetFolders.textureIn, reg.image(t).name), f); return n; };
        k.moveItem = [this](const std::string& item, const std::string& f) { assetFolders.textureIn[item] = f; };
        k.renamed = [this](const std::string& a, const std::string& b) { AssetFolders::renameIn(assetFolders.textureIn, a, b); if (assetKind == 1) assetCat = FolderTree::moved(assetCat, a, b); };
        k.deleted = [this](const std::string& f) { AssetFolders::dropIn(assetFolders.textureIn, f); if (assetKind == 1 && FolderTree::within(assetCat, f)) assetCat = FolderTree::parent(f); };
        return k;
    }

App::FolderKind App::ModelFolders() {
        FolderKind k; k.kind = 3; k.tree = &assetFolders.models; k.dragType = "PRIM_MODEL"; k.selected = &assetCat; k.showing = [this] { return assetKind == 3; };
        k.count = [this](const std::string& f) { int n = 0; for (const std::string& m : AllModelNames()) n += FolderTree::within(assetFolders.folderOf(assetFolders.modelIn, m), f); return n; };
        k.moveItem = [this](const std::string& item, const std::string& f) { assetFolders.modelIn[item] = f; };
        k.renamed = [this](const std::string& a, const std::string& b) { AssetFolders::renameIn(assetFolders.modelIn, a, b); if (assetKind == 3) assetCat = FolderTree::moved(assetCat, a, b); };
        k.deleted = [this](const std::string& f) { AssetFolders::dropIn(assetFolders.modelIn, f); if (assetKind == 3 && FolderTree::within(assetCat, f)) assetCat = FolderTree::parent(f); };
        return k;
    }

App::FolderKind App::BlockFolders() {   // blocks keep their folder on themselves (their category); empty folders are remembered here
        for (const std::string& c : BlockCategories()) assetFolders.blocks.add(c);
        FolderKind k; k.kind = 0; k.tree = &assetFolders.blocks; k.dragType = "PRIM_BLOCK"; k.selected = &assetCat; k.showing = [this] { return assetKind == 0; };
        k.count = [this](const std::string& f) { int n = 0; for (BlockId id = 1; id < reg.count(); id++) n += reg.has(id) && FolderTree::within(BlockFolderOf(id), f); return n; };
        k.moveItem = [this](const std::string& item, const std::string& f) { SetBlockFolder(reg.find(item), f); };
        k.renamed = [this](const std::string& a, const std::string& b) {
            std::vector<std::pair<BlockId, std::string>> ch; for (BlockId id = 1; id < reg.count(); id++) if (reg.has(id) && FolderTree::within(BlockFolderOf(id), a)) ch.push_back({ id, FolderTree::moved(BlockFolderOf(id), a, b) });
            if (!ch.empty()) { ChangeBlocks([&] { for (auto& c : ch) { BlockDef d = reg.get(c.first); d.category = c.second; reg.put(c.first, d); } }); library.saveBlocks(reg); }
            if (assetKind == 0) assetCat = FolderTree::moved(assetCat, a, b);
        };
        k.deleted = [this](const std::string& f) {
            std::string up = FolderTree::parent(f); if (up.empty()) up = "Building";
            std::vector<BlockId> ch; for (BlockId id = 1; id < reg.count(); id++) if (reg.has(id) && FolderTree::within(BlockFolderOf(id), f)) ch.push_back(id);
            if (!ch.empty()) { ChangeBlocks([&] { for (BlockId id : ch) { BlockDef d = reg.get(id); d.category = up; reg.put(id, d); } }); library.saveBlocks(reg); }
            if (assetKind == 0 && FolderTree::within(assetCat, f)) assetCat = FolderTree::parent(f);
        };
        return k;
    }

void App::FolderRoot(FolderKind& k, const char* label, int count) {   // "All ...": shows everything; drop here to take things out of their folder
        ImGui::PushID(label);
        ImGuiTreeNodeFlags f = ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanAvailWidth | (k.showing() && k.selected->empty() ? ImGuiTreeNodeFlags_Selected : 0);
        ImGui::TreeNodeEx("all", f, "%s  (%d)", label, count);
        if (ImGui::IsItemClicked()) { k.selected->clear(); assetKind = k.kind; }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Right-click: a new folder.  Drag things onto a folder to put them in it\n(here: out of their folder). Drag folders into each other too.");
        FolderDrop(k, ""); FolderMenu(k, "");
        ImGui::PopID();
    }

void App::BoostBallFx(double dt) {   // the Boost Ball while playing: charging (energy drawn in, a sound), the burst, and what a boosted ball smashes into
        V3 c = BallCentre(); double r = player.height * 0.5;
        if (player.bbCharging) {
            if (!bbWasCharging) PlaySoundIn(SND_MOVEMENT, playerSounds.boostCharge);
            bbChargeFx -= (float)dt;
            if (bbChargeFx <= 0) {   // (energy drawn into the ball, more the fuller the charge)
                ParticleSettings p = particlePreset("Charge"); p.rate = 0; p.burst = 3 + (int)(player.bbCharge * 6); p.color0 = 0xFFFFFF; p.color1 = 0x80C8FF;
                p.areaSize = { r * 2.2, r * 2.2, r * 2.2 }; SpawnFx(p, c, V3{ 0, 1, 0 });
                bbChargeFx = 0.05f;
            }
            if (player.bbCharge > 0.3f) flashes.push_back({ c, 0.f, { 0.5 * player.bbCharge, 0.8 * player.bbCharge, 1.2 * player.bbCharge }, 2.0 + 2.0 * player.bbCharge });
        }
        bbWasCharging = player.bbCharging;
        if (player.bbJust) {   // the burst
            bbHitIds.clear();
            PlaySoundIn(SND_MOVEMENT, playerSounds.boostGo);
            double hs = std::sqrt(player.vel.x * player.vel.x + player.vel.z * player.vel.z); V3 d = hs > 0.1 ? V3{ player.vel.x / hs, 0, player.vel.z / hs } : V3{ 0, 0, 1 };
            ParticleSettings p = particlePreset("Sparks"); p.burst = 18 + (int)(player.bbLevel * 22); p.color0 = 0xFFFFFF; p.color1 = 0x60B0FF; p.gravity = 0; p.speed = 3 + 4 * player.bbLevel;
            SpawnFx(p, c - d * r, d * -1);
            flashes.push_back({ c, 0.f, { 1.0, 1.4, 2.0 }, 5.0 + 3.0 * player.bbLevel });
        }
        double hs = std::sqrt(player.vel.x * player.vel.x + player.vel.z * player.vel.z);
        if (!player.bbBoosted || hs < playRules.ballSpeed * 1.3) return;
        V3 d{ player.vel.x / hs, 0, player.vel.z / hs }; V3 front = c + d * (r + 0.15);
        for (int y = (int)std::floor(player.feet.y + 0.05); y <= (int)std::floor(player.feet.y + player.height - 0.05); y++)   // blocks marked "Boost Ball" in front of it
            for (int x = (int)std::floor(front.x - r * 0.8); x <= (int)std::floor(front.x + r * 0.8); x++)
                for (int z = (int)std::floor(front.z - r * 0.8); z <= (int)std::floor(front.z + r * 0.8); z++) TryBreak(x, y, z, "Boost Ball", false, false);
        for (WorldObject& o : objects) {   // breakable objects it rams
            if (!o.brk.on || Gone(o) || bbHitIds.count(o.id | 0x80000000u)) continue; FrameRef f = ModelOf(o); if (!f) continue; Box3 b = objectBounds(o, *f);
            V3 q{ std::clamp(c.x, b.lo.x, b.hi.x), std::clamp(c.y, b.lo.y, b.hi.y), std::clamp(c.z, b.lo.z, b.hi.z) }; if (length(q - c) > r + 0.25) continue;
            bbHitIds.insert(o.id | 0x80000000u); HitBreakable(o, "Boost Ball", false, false, playRules.bbDamage, q, d);
        }
        for (auto& kv : enemyRt) {   // enemies it slams into (once each per boost)
            if (!kv.second.alive() || bbHitIds.count(kv.first)) continue; const EnemyType* et = enemies.find(kv.second.type); if (!et) continue; Box3 b = enemyBox(kv.second, *et);
            V3 q{ std::clamp(c.x, b.lo.x, b.hi.x), std::clamp(c.y, b.lo.y, b.hi.y), std::clamp(c.z, b.lo.z, b.hi.z) }; if (length(q - c) > r + 0.3) continue;
            bbHitIds.insert(kv.first); DamageEnemy(kv.first, playRules.bbDamage * (float)std::max(0.5, (double)player.bbLevel), "Boost Ball", false, false, false, c);
        }
    }
