// app_enemies.cpp : part of App (app.h)
#include "app.h"

double App::EnemyFit(const EnemyType& t) {
        WorldObject probe; probe.model = t.model; FrameRef f = ModelOf(probe); if (!f) return 1;
        double m = std::max({ (double)f->sx, (double)f->sy, (double)f->sz, 0.05 }); return t.size / m;
    }

void App::ApplyEnemyType(WorldObject& o) {   // the object shows its type's model, at the type's size
        const EnemyType* t = enemies.find(o.enemyType); if (!t) return;
        o.model = t->model; o.scale = EnemyFit(*t); o.collide = Collide::None;
    }

bool App::EnemySolid(int x, int y, int z) const {
        if (!world->loaded(x, y, z)) return true;   // (not there yet: a wall, so nothing falls out of the world)
        BlockId v = world->get(x, y, z); if (v == AIR) return false;
        const BlockDef& d = reg.get(v); return d.solid && !d.liquid;
    }

Box3 App::PlayerBox() const { double h = player.ball ? std::max(0.1f, game.player.ballSize) : player.height; return { { player.feet.x - player.halfW, player.feet.y, player.feet.z - player.halfW }, { player.feet.x + player.halfW, player.feet.y + h, player.feet.z + player.halfW } }; }

void App::HurtPlayer(float dmg, V3 from, const std::string& by) {
        if (!playMode || play.dead() || playerInvuln > 0 || dmg <= 0) return;
        if (kZS && heroSt.invulnerable) return;   // (in the middle of a roll: nothing hurts)
        play.health -= dmg * playRules.damageTaken; play.hurtFlash = 0.4; playerInvuln = 0.8f; if (play.health > 0) GameSnd(&PlayerSounds::hurt, SND_MOVEMENT);
        V3 k = player.feet - from; k.y = 0; double l = std::sqrt(k.x * k.x + k.z * k.z); if (l > 1e-3) { player.vel.x += k.x / l * 6; player.vel.z += k.z / l * 6; } player.vel.y = std::max(player.vel.y, 4.0); player.onGround = false;
        if (play.health <= 0) { play.health = 0; static std::string why; why = "defeated by " + by; play.cause = why.c_str(); }
    }

void App::DamageEnemy(uint32_t id, float base, const std::string& weapon, bool missile, bool charged, bool bomb, V3 from, const std::string& part) {
        auto it = enemyRt.find(id); if (it == enemyRt.end() || !it->second.alive()) return;
        const WorldObject* o = ObjById(id); const EnemyType* t = enemies.find(it->second.type); if (!o || !t) return;
        float d = enemyDamage(*t, weapon, missile, charged, bomb, base);
        Box3 b = enemyBox(it->second, *t); V3 c = (b.lo + b.hi) * 0.5;
        if (const BossDef* bd = bosses.forType(t->id)) { HitBoss(*o, it->second, *t, *bd, d, part, from); return; }
        if (d <= 0) {   // immune: it glances off
            ParticleSettings p = particlePreset("Impact"); p.burst = 12; p.color0 = 0xC0C0C0; p.color1 = 0x606060; SpawnFx(p, c, { 0, 1, 0 });
            if (it->second.mode == EnemyMode::Idle && t->move != EnemyMove::Drop && t->move != EnemyMove::Crawl) it->second.mode = EnemyMode::Chase;
            return;
        }
        enemyHit(it->second, *t, d, from);
        if (!t->sndHurt.empty() && it->second.alive()) { SoundUse u; u.file = t->sndHurt; PlaySoundIn(SND_ENEMIES, u, 1, &c); }
        if (!it->second.alive()) KillEnemy(*o, it->second, *t);
    }

void App::KillEnemy(const WorldObject& o, EnemyState& s, const EnemyType& t, bool drops) {
        if (s.alive()) { s.mode = EnemyMode::Dead; s.health = 0; s.deadT = 0; }
        Box3 b = enemyBox(s, t); V3 c = (b.lo + b.hi) * 0.5;
        if (!t.sndDie.empty()) { SoundUse u; u.file = t.sndDie; PlaySoundIn(SND_ENEMIES, u, 1, &c); } else PlaySoundIn(SND_ENEMIES, playerSounds.boom, 0.5f, &c);
        { ParticleSettings p = particlePreset("Impact"); p.burst = t.death == EnemyDeath::Burst ? 90 : 35; p.speed = 7; p.color0 = 0xFFFFFF; p.color1 = t.color; p.size0 = 0.09f; SpawnFx(p, c, { 0, 1, 0 }); }
        flashes.push_back({ c, 0, { 2.5, 1.6, 0.8 }, 6 });
        bool animated = false;
        if (t.death == EnemyDeath::Animation) { auto mi = meshModels.find(t.model); animated = mi != meshModels.end() && mi->second.findClip(t.animDie) >= 0; }
        if (t.death == EnemyDeath::Explode || t.death == EnemyDeath::Fracture || (t.death == EnemyDeath::Animation && !animated)) SpawnDebris(o, s, t, t.death == EnemyDeath::Explode);
        if (drops) for (const EnemyDrop& d : t.drops) if (Rand01() < d.chance) {   // what it leaves behind (nothing you could not use: missiles before the launcher ...)
            if (d.what != "Energy" && ((d.what == weapons.missileCounter && MissileMax() <= 0) || (d.what == items.powerBombCounter && PowerBombMax() <= 0))) continue;
            V3 at = c + V3{ (Rand01() - 0.5) * 0.6, 0, (Rand01() - 0.5) * 0.6 }; if (at.y < s.pos.y + 0.3) at.y = s.pos.y + 0.3;
            const DropLook* lk = enemies.drop(d.what);
            enemyDrops.push_back({ at, d.what, d.amount, lk ? std::max(1.f, lk->life) : 12.f, ++dropSeq, V3{ (Rand01() - 0.5) * 2.0, 2.5, (Rand01() - 0.5) * 2.0 } });
        }
        if (t.respawn == EnemyRespawn::Never) enemyGone.insert(GoneKey(o.id));
        s.respawnIn = t.respawn == EnemyRespawn::After ? t.respawnTime : -1;
        Signal(When::Defeated, o.name, t.name);
        for (const WorldObject& z : objects) {   // a zone with every enemy in it defeated
            if (z.kind != ObjKind::Trigger || z.name.empty() || zonesCleared.count(GoneKey(z.id))) continue;
            Box3 zb{ z.pos - z.size * 0.5, z.pos + z.size * 0.5 }; zb.lo.y = z.pos.y; zb.hi.y = z.pos.y + z.size.y;
            int in = 0, alive = 0;
            for (const WorldObject& e : objects) {
                if (e.kind != ObjKind::Enemy) continue;
                V3 p = e.pos; if (p.x < zb.lo.x || p.x > zb.hi.x || p.y < zb.lo.y - 0.5 || p.y > zb.hi.y || p.z < zb.lo.z || p.z > zb.hi.z) continue;
                in++; auto r = enemyRt.find(e.id); if (r == enemyRt.end() || r->second.alive()) alive++;
            }
            if (in > 0 && alive == 0) { zonesCleared.insert(GoneKey(z.id)); Signal(When::ZoneCleared, z.name); }
        }
    }

void App::UpdateBody(double dt) {
        bodyReady = false; heroAnimOn = false;
        const PlayerRules& r = game.player; if (r.bodyModel.empty() || player.flying || play.dead() || spaceMode) return;
        { float ct; if (CutShowing(ct)) return; }   // (a cutscene shows her its own way)
        GpuModel(r.bodyModel); auto mi = meshModels.find(r.bodyModel); if (mi == meshModels.end() || mi->second.raw.empty()) return; const MeshModel& m = mi->second;
        auto smooth = [](double x) { x = std::clamp(x, 0.0, 1.0); return x * x * (3 - 2 * x); };
        double sinceIn = animTime - bodyMorphIn, sinceOut = animTime - bodyMorphOut; float morph = 0;
        if (player.ball) { if (sinceIn > 0.28) return; morph = (float)smooth(sinceIn / 0.28); }   // curling up into the ball, then only the ball
        else if (sinceOut < 0.32) morph = (float)(1 - smooth(sinceOut / 0.32));                    // unfolding out of it
        if (kZS) {   // the hero faces the way he walks (turning quickly, the short way round); standing still, he keeps facing where he was
            double sp = std::hypot(player.vel.x, player.vel.z);
            if (!heroYawSet) { heroYaw = player.yaw; heroYawSet = true; }
            if (heroLocked) { double dyaw = std::remainder(player.yaw - heroYaw, 2 * 3.14159265358979); heroYaw += dyaw * std::min(1.0, dt * 14); }   // (locked on: he faces the target)
            else if (sp > 0.3 && !heroRollOn) {
                double want = std::atan2(player.vel.x, player.vel.z), dyaw = std::remainder(want - heroYaw, 2 * 3.14159265358979);
                heroYaw += dyaw * std::min(1.0, dt * 12);
            }
        }
        double faceYaw = kZS ? heroYaw : player.yaw;
        V3 fw{ std::sin(faceYaw), 0, std::cos(faceYaw) }, rt{ fw.z, 0, -fw.x };
        BodyInput in; in.fwdSpeed = dot(player.vel, fw); in.sideSpeed = dot(player.vel, rt); in.vy = player.vel.y; in.onGround = player.onGround || player.ball;
        in.walkSpeed = r.walkSpeed; in.runSpeed = r.sprintSpeed; in.morph = morph; in.dt = (float)dt;
        BodyClips bc; bc.idle = r.bodyClips[0]; bc.walk = r.bodyClips[1]; bc.run = r.bodyClips[2]; bc.fall = r.bodyClips[3]; bc.land = r.bodyClips[4]; bc.look = r.bodyClips[5];
        std::vector<double> pose;
        if (kZS) {   // ZS-Engine: the hero animator (his speed counted in model pixels, so each clip's feet keep up)
            double standH0 = std::max(0.3f, r.height), k0 = r.bodyScale > 0 ? r.bodyScale : standH0 / std::max(0.05, m.sy);
            HeroInput hi; hi.fwd = in.fwdSpeed; hi.side = in.sideSpeed; hi.vy = player.vel.y; hi.onGround = player.onGround; hi.crouch = heroCrouch; hi.lockedOn = heroLocked;
            hi.pxBlocks = k0 / 16.0; hi.dt = (float)dt;
            pose = heroPose(m, heroClips, heroSt, hi);
            heroRollOn = heroSt.rolling; heroRollVel = heroSt.rolling && dt > 1e-5 ? heroRollDir * (heroSt.rollMove / dt) : V3{ 0, 0, 0 };
            heroAnimOn = true;
        } else pose = bodyPose(m, bc, bodySt, in);
        std::vector<char> ikOn(m.ik.size(), 0);   // an IK chain bends its limb when the animation moves its target away from where it rests
        for (size_t k = 0; k < m.ik.size(); k++) { int tg = m.ik[k].target; if (tg >= 0 && (size_t)tg * 9 + 2 < pose.size()) ikOn[k] = std::fabs(pose[tg * 9]) + std::fabs(pose[tg * 9 + 1]) + std::fabs(pose[tg * 9 + 2]) > 1e-4; }
        std::vector<MeshVert> v = m.posedFrom(pose, &ikOn);
        {   // strafing: her hips turn a little toward where she goes (her legs don't slide sideways)
            double sp = std::hypot(in.fwdSpeed, in.sideSpeed), want = 0;
            if (!kZS && sp > 0.6 && player.onGround && morph <= 0) want = std::clamp(std::atan2(in.sideSpeed, std::fabs(in.fwdSpeed)), -0.75, 0.75) * (in.fwdSpeed < -0.2 ? -1 : 1);
            bodyYawOff += (want - bodyYawOff) * std::min(1.0, dt * 8);
        }
        double standH = std::max(0.3f, r.height), k = r.bodyScale > 0 ? r.bodyScale : standH / std::max(0.05, m.sy);
        WorldObject at; at.model = r.bodyModel; at.kind = ObjKind::Prop; at.yaw = (faceYaw + bodyYawOff) * 180 / 3.14159265358979 + r.bodyTurn;
        V3 base = player.feet - fw * (kZS ? 0.0 : (double)r.bodyBack);   // (first person: pushed back behind the eye; third person: where he stands)
        if (morph > 0) {   // morphing: she shrinks round the ball's middle as she curls
            double ballD = std::max(0.2f, r.ballSize), sm = 1 - morph * (1 - std::min(1.0, ballD / (standH * 0.62)));
            V3 ballMid = player.ball ? BallCentre() : player.feet + V3{ 0, ballD * 0.5, 0 };
            V3 curled = ballMid - V3{ 0, 0.52 * m.sy * k * sm, 0 };
            base = base + (curled - base) * (double)morph; k *= sm;
        }
        at.pos = base; at.scale = k;
        UploadMeshVerts(bodyFull, m, v); bodyFull.mesh = true; bodyFull.tex = GpuModel(r.bodyModel).tex;
        bodyFpView = !kZS && !player.ball;   // (in the ball the camera is behind her: all of her; ZS-Engine: always all of him)
        if (bodyFpView) { std::vector<bool> hid = bodyHiddenParts(m, r.bodyHide); bodyHide(m, v, hid); UploadMeshVerts(bodyFp, m, v); bodyFp.mesh = true; bodyFp.tex = bodyFull.tex; }
        bodyAt = at; bodyReady = true;
    }

void App::DrawBody(int pass, V3 cam, bool cameraView) {   // cameraView: the camera's own picture (else a shadow or a mirror: all of her)
        if (!bodyReady || !playMode) return;
        DrawObject(bodyAt, pass, cam, cameraView && bodyFpView ? &bodyFp : &bodyFull);
    }

App::PhysRt* App::PhysOf(WorldObject& o) {   // its body (made the first time)
        auto it = physRt.find(o.id); if (it != physRt.end()) return &it->second;
        FrameRef f = ModelOf(o); if (!f) return nullptr;
        PhysRt r; V3 k = objectStretch(o, *f);
        std::vector<Box3> mb = GpuModel(o.model).boxes; if (mb.empty()) mb.push_back({ { 0, 0, 0 }, { f->sx, f->sy, f->sz } });
        r.b = makeBody(mb, k.x, o.phys.mass, r.mid);
        V3 ax, ay, az; turnAxes(o.yaw, o.pitch, o.roll, ax, ay, az); r.b.q = quatFromAxes(ax, ay, az);
        r.b.pos = objectPoint(o, *f, r.mid); r.b.bounce = o.phys.bounce; r.b.friction = o.phys.friction; r.b.water = o.phys.water;
        r.b.asleep = true; r.b.check = 0;   // (resting as put - unless nothing holds it up)
        if (!physHome.count(o.id)) physHome[o.id] = { o.pos, o.yaw, o.pitch, o.roll };
        return &(physRt[o.id] = r);
    }

void App::PhysWriteBack(WorldObject& o, const PhysRt& r) {   // the object where its body is
        FrameRef f = ModelOf(o); if (!f) return;
        V3 ax, ay, az; quatAxes(r.b.q, ax, ay, az); axesToTurn(ax, ay, az, o.yaw, o.pitch, o.roll);
        turnAxes(o.yaw, o.pitch, o.roll, ax, ay, az); V3 k = objectStretch(o, *f), d = r.mid - f->pivot; d = { d.x * k.x, d.y * k.y, d.z * k.z };
        o.pos = r.b.pos - (ax * d.x + ay * d.y + az * d.z);
    }

void App::PhysicsHome() {
        for (WorldObject& o : objects) { auto h = physHome.find(o.id); if (h == physHome.end()) continue; o.pos = h->second.pos; o.yaw = h->second.yaw; o.pitch = h->second.pitch; o.roll = h->second.roll; }
        physRt.clear(); physHome.clear();
    }

WorldObject* App::PhysBodyAt(V3 at, double g) {   // the dynamic object this point is on
        WorldObject* best = nullptr; double bv = 1e30;
        for (WorldObject& o : objects) {
            if (o.phys.mode != 1 || Gone(o)) continue; FrameRef f = ModelOf(o); if (!f) continue; Box3 b = objectBounds(o, *f);
            if (at.x < b.lo.x - g || at.x > b.hi.x + g || at.y < b.lo.y - g || at.y > b.hi.y + g || at.z < b.lo.z - g || at.z > b.hi.z + g) continue;
            V3 e = b.hi - b.lo; double v = e.x * e.y * e.z; if (v < bv) { bv = v; best = &o; }
        }
        return best;
    }

void App::PhysBlast(V3 at, double reach, double strength) {   // a bomb: everything near is thrown outward (and a little up)
        if (!playMode) return;
        for (WorldObject& o : objects) {
            if (o.phys.mode != 1 || Gone(o)) continue; PhysRt* r = PhysOf(o); if (!r) continue;
            V3 d = r->b.pos - at; double L = length(d); double gap = L - length(r->b.half) * 0.5; if (gap > reach) continue;
            double k = std::clamp(1 - gap / std::max(0.1, reach), 0.2, 1.0);
            V3 dir = normalize(d + V3{ 0, 0.6, 0 }); physImpulse(r->b, r->b.pos - dir * (length(r->b.half) * 0.3), dir * (strength * k));
        }
    }

void App::UpdatePhysics(double dt) {
        std::vector<RigidBody*> bodies; std::vector<WorldObject*> objs; bool anyAwake = false;
        for (WorldObject& o : objects) {
            if (o.phys.mode != 1) continue;
            if (Gone(o)) { physRt.erase(o.id); continue; }
            PhysRt* r = PhysOf(o); if (!r) continue;
            r->hitCool = std::max(0.f, r->hitCool - (float)dt);
            bodies.push_back(&r->b); objs.push_back(&o); if (!r->b.asleep || r->b.check <= 0) anyAwake = true;
        }
        if (bodies.empty()) return;
        {   // Samus pushes what she walks (or rolls) into: the way she means to go, at about her middle (tall things tip over)
            V3 fw{ std::sin(player.yaw), 0, std::cos(player.yaw) }, rt{ fw.z, 0, -fw.x };
            double mf = (ActDown(Act::Forward) ? 1 : 0) - (ActDown(Act::Back) ? 1 : 0), mr = (ActDown(Act::Right) ? 1 : 0) - (ActDown(Act::Left) ? 1 : 0);
            V3 wish = fw * mf + rt * mr; double wl = length(wish);
            if (wl > 0.1 && Playing() && !play.dead() && !player.flying) {
                wish = wish * (1 / wl); Box3 pb = PlayerBox(); pb.lo.x -= 0.14; pb.lo.z -= 0.14; pb.hi.x += 0.14; pb.hi.z += 0.14; pb.lo.y += 0.15;
                V3 mid = PlayerMiddle();
                for (size_t i = 0; i < objs.size(); i++) {
                    FrameRef f = ModelOf(*objs[i]); if (!f) continue; Box3 b = objectBounds(*objs[i], *f); if (!BoxesTouch(pb, b)) continue;
                    RigidBody& rb = *bodies[i]; V3 to = rb.pos - mid; to.y = 0; if (dot(to, wish) <= 0) continue;   // (only what is in front of where she goes)
                    V3 at{ std::clamp(mid.x + wish.x * 0.6, b.lo.x, b.hi.x), std::clamp(player.feet.y + (player.ball ? 0.3 : player.height * 0.45), b.lo.y, b.hi.y), std::clamp(mid.z + wish.z * 0.6, b.lo.z, b.hi.z) };
                    V3 pv = rb.vel + cross(rb.angVel, at - rb.pos); if (dot(pv, wish) > (player.ball ? 6.0 : 4.0)) continue;   // (already going as fast as she does)
                    physImpulse(rb, at, wish * ((player.ball ? 14.0 : 22.0) * dt)); anyAwake = true;
                }
            }
        }
        if (!anyAwake) {   // all resting: now and then a look whether they are still held up (a block under one broke ...)
            physAcc = 0; physIdle += dt; if (physIdle < 0.35) return;
            physIdle = 0; for (RigidBody* b : bodies) b->check = 0;
        }
        PhysWorld w;
        w.solid = [this](int x, int y, int z) { return EnemySolid(x, y, z); };
        w.liquid = [this](V3 p) { return world->liquidAt(p); };
        {   // the placed things they can land on: every other object's boxes near them (not the moving ones)
            Box3 area{ { 1e30, 1e30, 1e30 }, { -1e30, -1e30, -1e30 } };
            for (RigidBody* b : bodies) { if (b->asleep) continue; double r = length(b->half) + 3; area.lo = { std::min(area.lo.x, b->pos.x - r), std::min(area.lo.y, b->pos.y - r), std::min(area.lo.z, b->pos.z - r) }; area.hi = { std::max(area.hi.x, b->pos.x + r), std::max(area.hi.y, b->pos.y + r), std::max(area.hi.z, b->pos.z + r) }; }
            for (const WorldObject& o : objects) {
                if (o.phys.mode == 1 || Gone(o) || o.collide == Collide::None || o.kind == ObjKind::Enemy || o.kind == ObjKind::Trigger) continue;
                if (o.kind == ObjKind::Door && !DoorNow(o).blocks()) continue;
                FrameRef f = ModelOf(o); if (!f) continue; WorldObject wo = o; if (o.kind == ObjKind::Platform) wo.pos = o.pos + PlatformOffsets(o)[0];
                if (!BoxesTouch(objectBounds(wo, *f), area)) continue;
                for (const Box3& b : objectBoxes(wo, *f, GpuModel(o.model).boxes)) w.boxes.push_back(b);
            }
        }
        if (!player.flying && !play.dead()) {   // Samus herself: they don't go into her (a crate tipping toward her, one falling on her)
            Box3 pb = PlayerBox(); pb.lo.y += 0.06; w.boxes.push_back(pb);
        }
        const double STEP = 1.0 / 120; physAcc = std::min(physAcc + dt, STEP * 5);
        int n = 0; while (physAcc >= STEP && n < 5) { physStep(bodies, w, STEP); physAcc -= STEP; n++; }
        bool moved = false;
        for (size_t i = 0; i < objs.size(); i++) {
            WorldObject& o = *objs[i]; PhysRt& r = physRt[o.id];
            if (r.b.pos.y < -200) { r.b.asleep = true; r.b.vel = r.b.angVel = { 0, 0, 0 }; }   // (fell out of the world)
            if (!r.b.asleep || r.b.still > 0) { V3 was = o.pos; double wy = o.yaw, wp = o.pitch, wr = o.roll; PhysWriteBack(o, r); if (length(o.pos - was) > 1e-5 || wy != o.yaw || wp != o.pitch || wr != o.roll) moved = true; }
            if (r.b.impact > 1.6f) {   // a hit: its sound (louder the harder); a breakable may break
                V3 at = r.b.impactAt;
                if (!o.phys.hitSound.empty() && r.hitCool <= 0) { PlaySoundIn(SND_WORLD, o.phys.hitSound, std::clamp((r.b.impact - 1.6f) / 8.f, 0.12f, 1.f), &at); r.hitCool = 0.12f; }
                if (o.brk.on && o.phys.breakSpeed > 0 && r.b.impact >= o.phys.breakSpeed) { V3 d = normalize(r.b.vel + V3{ 0, 0.01, 0 }); BreakObject(o, d); }
            }
            r.b.impact = 0;
        }
        if (moved) {
            RebuildSolids();
            if (!player.flying && !world->boxFree(player.feet, player.halfW, player.height)) {   // one ended up around her anyway (its box grows as it tilts): she steps out of it, never stuck
                V3 to; if (FreeSpotNear(player.feet, player.halfW, player.height, to)) player.feet = to;
            }
        }
    }

bool App::BrokenNow(const WorldObject& o) const { if (!o.brk.on) return false; auto it = breakRt.find(o.id); return (it != breakRt.end() && it->second.broken) || enemyGone.count(GoneKey(o.id)) > 0; }

WorldObject* App::BreakableAt(V3 at, double g) {   // the unbroken breakable whose box this point is in (the smallest)
        WorldObject* best = nullptr; double bv = 1e30;
        for (WorldObject& o : objects) {
            if (!o.brk.on || Gone(o)) continue; FrameRef f = ModelOf(o); if (!f) continue;
            WorldObject wo = o; if (o.kind == ObjKind::Platform) wo.pos = o.pos + PlatformOffsets(o)[0];
            Box3 b = objectBounds(wo, *f);
            if (at.x < b.lo.x - g || at.x > b.hi.x + g || at.y < b.lo.y - g || at.y > b.hi.y + g || at.z < b.lo.z - g || at.z > b.hi.z + g) continue;
            V3 e = b.hi - b.lo; double v = e.x * e.y * e.z; if (v < bv) { bv = v; best = &o; }
        }
        return best;
    }

ParticleSettings App::BreakBurst(const BreakSettings& B, bool big) {   // its look's burst (big: breaking; else a hit)
        ParticleSettings p = particlePreset("Impact"); p.speed = big ? 6 : 3.5f; p.burst = big ? 60 : 14;
        switch (B.look) {
        case BreakLook::Splinters: p.color0 = 0xC89A60; p.color1 = 0x6A4A28; p.shape = PShape::Pixel; p.size0 = 0.08f; p.size1 = 0.05f; p.glow = 0; p.gravity = -16; p.collide = true; p.bounce = true; break;
        case BreakLook::Sparks: p = particlePreset("Sparks"); p.burst = big ? 70 : 18; p.burstEvery = 99; break;
        case BreakLook::Shards: p.color0 = 0xE8F8FF; p.color1 = 0x7FC8F0; p.shape = PShape::Pixel; p.size0 = 0.07f; p.size1 = 0.03f; p.glow = 1.5f; p.gravity = -14; p.collide = true; p.bounce = true; break;
        case BreakLook::Goo: p.color0 = 0xB8F060; p.color1 = 0x3C7018; p.size0 = 0.11f; p.size1 = 0.04f; p.glow = 0.6f; p.gravity = -12; break;
        default: p.color0 = 0xB0A898; p.color1 = 0x605850; p.shape = PShape::Pixel; p.size0 = 0.09f; p.size1 = 0.05f; p.glow = 0.2f; p.gravity = -14; p.collide = true; break;
        }
        if (B.color) { p.color0 = B.color; p.color1 = ((B.color >> 1) & 0x7F7F7F); }
        return p;
    }

void App::HitBreakable(WorldObject& o, const std::string& weapon, bool missile, bool charged, float base, V3 at, V3 dir) {
        BreakRt& r = breakRt[o.id]; if (r.broken) return;
        float d = breakDamage(o.brk, weapon, missile, charged, base);
        if (d <= 0) {   // not with this: it glances off
            ParticleSettings p = particlePreset("Impact"); p.burst = 10; p.color0 = 0xC0C0C0; p.color1 = 0x606060; SpawnFx(p, at - dir * 0.05, dir * -1);
            return;
        }
        if (o.brk.health > 0) { if (r.hp < 0) r.hp = o.brk.health; r.hp -= d; }
        if (o.brk.health <= 0 || r.hp <= 0) { BreakObject(o, dir); return; }
        r.shake = 1; SpawnFx(BreakBurst(o.brk, false), at - dir * 0.05, dir * -1);
        if (!o.brk.hitSound.empty()) PlaySoundIn(SND_WORLD, o.brk.hitSound, 1, &at);
    }

void App::BombBreakables(V3 at, double reach, float dmg, bool power) {
        std::vector<WorldObject*> hit;
        for (WorldObject& o : objects) {
            if (!o.brk.on || Gone(o)) continue; FrameRef f = ModelOf(o); if (!f) continue; Box3 b = objectBounds(o, *f);
            V3 c{ std::clamp(at.x, b.lo.x, b.hi.x), std::clamp(at.y, b.lo.y, b.hi.y), std::clamp(at.z, b.lo.z, b.hi.z) }, d = c - at;
            if (d.x * d.x + d.y * d.y + d.z * d.z <= (reach + 0.3) * (reach + 0.3)) hit.push_back(&o);
        }
        for (WorldObject* o : hit) {
            FrameRef f = ModelOf(*o); Box3 b = objectBounds(*o, *f); V3 c = (b.lo + b.hi) * 0.5; V3 dir = Norm(c - at + V3{ 0, 0.01, 0 });
            if (power && breakDamage(o->brk, "Power Bomb", false, false, dmg) > 0) HitBreakable(*o, "Power Bomb", false, false, dmg, c, dir);
            else HitBreakable(*o, "Bomb", false, false, dmg, c, dir);
        }
    }

void App::SpawnObjectDebris(const WorldObject& o, bool explode, V3 push) {   // its model in pieces, flung outward (and along the hit)
        FrameRef f = ModelOf(o); if (!f) return; DebrisSet& ds = DebrisOf(o.model, explode); if (ds.pieces.empty()) return;
        V3 k = objectStretch(o, *f), ax, ay, az; turnAxes(o.yaw, o.pitch, o.roll, ax, ay, az); double sc = std::max({ k.x, k.y, k.z, 0.01 });
        Box3 b = objectBounds(o, *f); V3 middle = (b.lo + b.hi) * 0.5; std::string key = o.model + (explode ? "#explode" : "#fracture");
        for (size_t i = 0; i < ds.pieces.size() && debris.size() < 600; i++) {
            V3 l = ds.centres[i] - f->pivot; V3 p = o.pos + ax * (l.x * sc) + ay * (l.y * sc) + az * (l.z * sc);
            V3 out = p - middle; double ol = length(out); out = ol > 1e-4 ? out * (1 / ol) : V3{ 0, 1, 0 };
            double sp = explode ? 2.5 + Rand01() * 4 : 1.5 + Rand01() * 2.5;
            Debris d; d.set = key; d.model = o.model; d.piece = (int)i; d.pos = p; d.vel = out * sp + V3{ 0, 2 + Rand01() * 2.5, 0 } + push * 2.5;
            d.ax = ax; d.ay = ay; d.az = az; d.spinAxis = Norm(V3{ Rand01() - 0.5, Rand01() - 0.5, Rand01() - 0.5 } + V3{ 0, 0.01, 0 }); d.spin = (explode ? 7 : 3.5) * (0.5 + Rand01());
            d.scale = sc; d.maxLife = d.life = (explode ? 1.4f : 2.2f) + Rand01() * 0.8f; debris.push_back(d);
        }
    }

void App::BreakObject(WorldObject& o, V3 dir) {
        BreakRt& r = breakRt[o.id]; if (r.broken) return;
        FrameRef f = ModelOf(o); V3 c = o.pos; if (f) { Box3 b = objectBounds(o, *f); c = (b.lo + b.hi) * 0.5; }
        r.broken = true; r.hp = -1; r.shake = 0; r.room = rooms.roomAt(ifloor(c.x), ifloor(c.y), ifloor(c.z)); r.back = o.brk.back == BreakBack::After ? std::max(1.f, o.brk.backAfter) : -1;
        if (o.brk.back == BreakBack::Never) enemyGone.insert(GoneKey(o.id));   // (for good: in the save)
        if (o.brk.pieces > 0) SpawnObjectDebris(o, o.brk.pieces == 2, dir);
        { ParticleSettings p = BreakBurst(o.brk, true); if (f) { Box3 b = objectBounds(o, *f); V3 e = (b.hi - b.lo) * 0.4; p.area = PArea::Box; p.areaSize = { e.x, e.y, e.z }; } SpawnFx(p, c, { 0, 1, 0 }); }
        if (o.brk.look == BreakLook::Dust || o.brk.look == BreakLook::Splinters) { ParticleSettings sm = particlePreset("Smoke"); sm.rate = 0; sm.burst = 12; sm.burstEvery = 99; SpawnFx(sm, c, { 0, 1, 0 }); }
        if (!o.brk.breakSound.empty()) PlaySoundIn(SND_WORLD, o.brk.breakSound, 1, &c); else PlaySoundIn(SND_WORLD, playerSounds.crumble, 1, &c);
        if (o.brk.shake > 0) camShake = std::max(camShake, o.brk.shake);
        for (const BreakDrop& d : o.brk.drops) if (Rand01() < d.chance) {   // what falls out (nothing you could not use: missiles before the launcher ...)
            if (d.what != "Energy" && ((d.what == weapons.missileCounter && MissileMax() <= 0) || (d.what == items.powerBombCounter && PowerBombMax() <= 0))) continue;
            const DropLook* lk = enemies.drop(d.what);
            enemyDrops.push_back({ c + V3{ (Rand01() - 0.5) * 0.5, 0, (Rand01() - 0.5) * 0.5 }, d.what, d.amount, lk ? std::max(1.f, lk->life) : 12.f, ++dropSeq, V3{ (Rand01() - 0.5) * 2.0, 3.0, (Rand01() - 0.5) * 2.0 } });
        }
        BreakableState(); RebuildSolids();
        if (!o.brk.hides.empty()) if (auto hm = physHome.find(o.id); hm != physHome.end()) for (WorldObject& h : objects) if (h.name == o.brk.hides && h.phys.mode == 0) h.pos = h.pos + (o.pos - hm->second.pos);   // (pushed about: what it hid comes out where it is now)
        if (!o.brk.hides.empty()) for (const WorldObject& h : objects) if (h.name == o.brk.hides && !Gone(h)) { FrameRef hf = ModelOf(h); if (hf) { Box3 hb = objectBounds(h, *hf); SpawnFx(particlePreset("Sparks"), (hb.lo + hb.hi) * 0.5, { 0, 1, 0 }, 0xFFF0B0); } }   // (it shows: a little sparkle)
        Signal(When::Broken, o.name);
    }

void App::BreakableState() {   // what is gone now: broken breakables, and what is still hidden in the unbroken ones
        brkGone.clear();
        for (const WorldObject& o : objects) if (o.brk.on && BrokenNow(o)) brkGone.insert(o.id);
        for (const WorldObject& o : objects) if (o.brk.on && !o.brk.hides.empty() && !brkGone.count(o.id) && !evHidden.count(o.id))
            for (const WorldObject& h : objects) if (h.name == o.brk.hides && h.id != o.id) brkGone.insert(h.id);
    }

bool App::RoomShut(uint32_t room, std::map<uint32_t, bool>& known) {
        auto k = known.find(room); if (k != known.end()) return k->second;
        bool shut = true;
        for (const WorldObject& o : objects) {
            if (o.kind != ObjKind::Door || !shut) continue;
            auto rt = doorRt.find(o.id); if (rt == doorRt.end() || rt->second.state == DoorRuntime::Closed) continue;   // (closed: fine whatever room it is in)
            double a = o.yaw * 3.14159265 / 180, c = std::fabs(std::cos(a)), sn = std::fabs(std::sin(a));
            double hx = c * o.door.w * 0.5 + sn * 0.5, hz = sn * o.door.w * 0.5 + c * 0.5;
            I3 lo{ ifloor(o.pos.x - hx + 0.01) - 1, ifloor(o.pos.y + 0.01), ifloor(o.pos.z - hz + 0.01) - 1 }, hi{ ifloor(o.pos.x + hx - 0.01) + 1, ifloor(o.pos.y + o.door.h - 0.01), ifloor(o.pos.z + hz - 0.01) + 1 };
            for (int y = lo.y; y <= hi.y && shut; y++) for (int z = lo.z; z <= hi.z && shut; z++) for (int x = lo.x; x <= hi.x && shut; x++)
                if (rooms.roomAt(x, y, z) == room) shut = false;   // (this open door is in its wall)
        }
        return known[room] = shut;
    }

void App::UpdateBreakables(double dt) {
        bool changed = false; uint32_t here = 0; bool hereKnown = false; std::map<uint32_t, bool> sealed;
        for (WorldObject& o : objects) {
            if (!o.brk.on) continue; auto it = breakRt.find(o.id); if (it == breakRt.end()) continue; BreakRt& r = it->second;
            r.shake = std::max(0.f, r.shake - (float)dt * 5);
            if (!r.broken || o.brk.back == BreakBack::Never) continue;
            bool back = false;
            if (o.brk.back == BreakBack::After) { r.back -= (float)dt; back = r.back <= 0; }
            else {   // when you have left its room and its doors have all closed behind you - never in front of you (no room there: when you are far away)
                if (!hereKnown) { here = RoomHere(); hereKnown = true; }
                if (r.room) back = here != r.room && (length(o.pos - player.feet) > 48 || RoomShut(r.room, sealed));
                else back = length(o.pos - player.feet) > 48;
            }
            if (back) {
                FrameRef f = ModelOf(o); bool inside = false;
                if (f) { WorldObject at = o; if (auto h = physHome.find(o.id); h != physHome.end()) { at.pos = h->second.pos; at.yaw = h->second.yaw; at.pitch = h->second.pitch; at.roll = h->second.roll; }
                         Box3 b = objectBounds(at, *f); inside = BoxesTouch(b, PlayerBox()); }   // (where it comes back: its own place)
                if (!inside) {   // (never into you)
                    r = BreakRt{}; changed = true;
                    if (auto h = physHome.find(o.id); h != physHome.end()) { o.pos = h->second.pos; o.yaw = h->second.yaw; o.pitch = h->second.pitch; o.roll = h->second.roll; physRt.erase(o.id); }   // (pushed about before it broke: back where it was put, at rest)
                }
            }
        }
        size_t before = brkGone.size(); BreakableState();
        if (changed || brkGone.size() != before) RebuildSolids();
    }

bool App::ModelTriangles(const std::string& name, std::vector<Vtx>& out, bool& mesh) {   // the model's triangles, as loose triangles (block units)
        out.clear(); mesh = false;
        auto mi = meshModels.find(name);
        if (mi != meshModels.end()) {
            const MeshModel& m = mi->second; mesh = true; int none[3] = { 0, 0, 0 };
            for (size_t i = 0; i + 2 < m.idx.size(); i += 3) for (int k = 0; k < 3; k++) {
                const MeshVert& v = m.raw[m.idx[i + k]]; V3 p = m.blockPos(v);
                out.push_back({ (float)p.x, (float)p.y, (float)p.z, v.uv[0], v.uv[1], 16383.f, packLit(1, none, false), packNormal(v.n[0], v.n[1], v.n[2], 0) });
            }
            return !out.empty();
        }
        const BlockModel* m = models.find(name); if (!m) return false;
        for (int cy = 0; cy * CS < m->sy; cy++) for (int cz = 0; cz * CS < m->sz; cz++) for (int cx = 0; cx * CS < m->sx; cx++) {
            MeshInput in; in.pos = { cx, cy, cz }; in.blocks.assign(PAD * PAD * PAD, AIR);
            for (int y = -1; y <= CS; y++) for (int z = -1; z <= CS; z++) for (int x = -1; x <= CS; x++) { BlockId v = m->at(cx * CS + x, cy * CS + y, cz * CS + z); if (v != AIR && !reg.has(v)) v = AIR; in.blocks[padIdx(x, y, z)] = v; }
            ChunkMesh cm; buildMesh(reg, in, cm);
            for (const MeshData* md : { &cm.opaque, &cm.cutout }) for (uint32_t i : md->i) { Vtx v = md->v[i]; v.x += cx * CS; v.y += cy * CS; v.z += cz * CS; out.push_back(v); }
        }
        return !out.empty();
    }

App::DebrisSet& App::DebrisOf(const std::string& model, bool explode) {
        std::string key = model + (explode ? "#explode" : "#fracture");
        auto it = debrisSets.find(key); if (it != debrisSets.end()) return it->second;
        DebrisSet& ds = debrisSets[key];
        std::vector<Vtx> tris; bool mesh = false; if (!ModelTriangles(model, tris, mesh)) return ds;
        V3 lo{ 1e9, 1e9, 1e9 }, hi{ -1e9, -1e9, -1e9 };
        for (const Vtx& v : tris) { lo.x = std::min(lo.x, (double)v.x); lo.y = std::min(lo.y, (double)v.y); lo.z = std::min(lo.z, (double)v.z); hi.x = std::max(hi.x, (double)v.x); hi.y = std::max(hi.y, (double)v.y); hi.z = std::max(hi.z, (double)v.z); }
        V3 ext = hi - lo; double big = std::max({ ext.x, ext.y, ext.z, 1e-3 });
        std::vector<V3> seeds; double cell = 0;
        if (explode) {   // little cubes: a grid (one block of a block model, or about 1/7 of the model), at most ~180 pieces
            cell = mesh ? big / 7 : 1.0;
            while ((ext.x / cell + 1) * (ext.y / cell + 1) * (ext.z / cell + 1) > 180) cell *= 1.4;
        } else {   // a few big chunks: the nearest of some random points
            uint32_t r = 777; auto rnd = [&]() { r = r * 1664525u + 1013904223u; return (r >> 8) / 16777216.0; };
            int n = 9; for (int i = 0; i < n; i++) seeds.push_back({ lo.x + ext.x * rnd(), lo.y + ext.y * rnd(), lo.z + ext.z * rnd() });
        }
        std::map<long long, std::vector<Vtx>> groups;
        for (size_t i = 0; i + 2 < tris.size(); i += 3) {
            V3 c{ (tris[i].x + tris[i + 1].x + tris[i + 2].x) / 3.0, (tris[i].y + tris[i + 1].y + tris[i + 2].y) / 3.0, (tris[i].z + tris[i + 1].z + tris[i + 2].z) / 3.0 };
            V3 e1{ tris[i + 1].x - tris[i].x, tris[i + 1].y - tris[i].y, tris[i + 1].z - tris[i].z }, e2{ tris[i + 2].x - tris[i].x, tris[i + 2].y - tris[i].y, tris[i + 2].z - tris[i].z };
            V3 nn = cross(e1, e2); { double l = std::sqrt(nn.x * nn.x + nn.y * nn.y + nn.z * nn.z); nn = l > 1e-9 ? nn * (1 / l) : V3{ 0, 1, 0 }; }
            c = c - nn * (explode ? cell * 0.25 : 0.01);   // (a face belongs to the cube behind it)
            long long key;
            if (explode) key = ((long long)std::floor((c.x - lo.x) / cell) * 1000 + (long long)std::floor((c.y - lo.y) / cell)) * 1000 + (long long)std::floor((c.z - lo.z) / cell);
            else { int best = 0; double bd = 1e18; for (int k = 0; k < (int)seeds.size(); k++) { V3 d = c - seeds[k]; double dd = d.x * d.x + d.y * d.y + d.z * d.z; if (dd < bd) { bd = dd; best = k; } } key = best; }
            auto& g = groups[key]; g.push_back(tris[i]); g.push_back(tris[i + 1]); g.push_back(tris[i + 2]);
        }
        for (auto& kv : groups) {
            MeshData md; md.v = kv.second; V3 c{ 0, 0, 0 };
            for (uint32_t k = 0; k < (uint32_t)md.v.size(); k++) { md.i.push_back(k); c = c + V3{ md.v[k].x, md.v[k].y, md.v[k].z }; }
            c = c * (1.0 / std::max<size_t>(1, md.v.size()));
            ModelGpu g; GpuChunk gc; Upload(md, gc.vbO, gc.ibO, gc.nO); g.parts.push_back({ { 0, 0, 0 }, std::move(gc) });
            g.mesh = mesh; if (mesh) g.tex = GpuModel(model).tex;
            ds.pieces.push_back(std::move(g)); ds.centres.push_back(c);
        }
        return ds;
    }

void App::SpawnDebris(const WorldObject& o, const EnemyState& s, const EnemyType& t, bool explode) {
        DebrisSet& ds = DebrisOf(t.model, explode); FrameRef f = ModelOf(o); if (ds.pieces.empty() || !f) return;
        double sc = EnemyFit(t); V3 up = s.up, fw = s.fwd, rt = Norm(cross(up, fw)); fw = cross(rt, up);
        std::string key = t.model + (explode ? "#explode" : "#fracture");
        V3 middle = (enemyBox(s, t).lo + enemyBox(s, t).hi) * 0.5;
        for (size_t i = 0; i < ds.pieces.size() && debris.size() < 600; i++) {
            V3 l = ds.centres[i] - f->pivot; V3 p = s.pos + rt * (l.x * sc) + up * (l.y * sc) + fw * (l.z * sc);
            V3 out = p - middle; double ol = std::sqrt(out.x * out.x + out.y * out.y + out.z * out.z); out = ol > 1e-4 ? out * (1 / ol) : V3{ 0, 1, 0 };
            double sp = explode ? 3 + Rand01() * 5 : 2 + Rand01() * 3;
            Debris d; d.set = key; d.model = t.model; d.piece = (int)i; d.pos = p; d.vel = out * sp + V3{ 0, 2.5 + Rand01() * 2.5, 0 } + s.vel * 0.5;
            d.ax = rt; d.ay = up; d.az = fw; d.spinAxis = Norm(V3{ Rand01() - 0.5, Rand01() - 0.5, Rand01() - 0.5 } + V3{ 0, 0.01, 0 }); d.spin = (explode ? 8 : 4) * (0.5 + Rand01());
            d.scale = sc; d.maxLife = d.life = (explode ? 1.6f : 2.4f) + Rand01() * 0.8f; debris.push_back(d);
        }
    }

const ModelGpu* App::ChipMesh(BlockId b) {   // a tiny cube with the block's own faces (0..1, scaled when drawn)
        auto it = chipGpu.find(b); if (it != chipGpu.end()) return it->second.parts.empty() ? nullptr : &it->second;
        ModelGpu& g = chipGpu[b]; const BlockDef& d = reg.get(b); MeshData md; int none[3] = { 0, 0, 0 };
        for (int f = 0; f < 6; f++) {
            int a = f / 2, sgn = (f % 2 == 0) ? 1 : -1, n[3] = { 0, 0, 0 }; n[a] = sgn; int ua = (a + 1) % 3, va = (a + 2) % 3;
            const int du[4] = { 0, 1, 1, 0 }, dv[4] = { 0, 0, 1, 1 }; uint32_t base = (uint32_t)md.v.size(); Vtx q[4];
            for (int k = 0; k < 4; k++) {
                float p[3] = { 0, 0, 0 }; p[a] = sgn > 0 ? 1.f : 0.f; p[ua] = (float)du[k]; p[va] = (float)dv[k];
                float u = (float)du[k], v = (float)dv[k]; if (a != 1) { u = a == 0 ? p[2] : p[0]; v = 1 - p[1]; }   // (sides: up is up)
                q[k] = { p[0], p[1], p[2], u, v, (float)d.tex[f], packLit(1.f, none, d.light > 0, d.mirror ? 1.f : d.shine, d.mirror, d.roughness), packNormal((float)n[0], (float)n[1], (float)n[2], f) };
                md.v.push_back(q[k]);
            }
            uint32_t t[6] = { 0, 1, 2, 0, 2, 3 };
            for (int tri = 0; tri < 2; tri++) {
                uint32_t i0 = t[tri * 3], i1 = t[tri * 3 + 1], i2 = t[tri * 3 + 2]; const Vtx &A = q[i0], &B = q[i1], &C = q[i2];
                float e1[3] = { B.x - A.x, B.y - A.y, B.z - A.z }, e2[3] = { C.x - A.x, C.y - A.y, C.z - A.z };
                float c3[3] = { e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0] };
                if (c3[0] * n[0] + c3[1] * n[1] + c3[2] * n[2] < 0) std::swap(i1, i2);   // (wound as the blocks are)
                md.i.insert(md.i.end(), { base + i0, base + i1, base + i2 });
            }
        }
        GpuChunk gc; Upload(md, gc.vbO, gc.ibO, gc.nO); g.parts.push_back({ I3{ 0, 0, 0 }, std::move(gc) });
        return &g;
    }

void App::ChipsFrom(int x, int y, int z, V3 at, V3 dir, float strength) {   // strength: 1 a beam shot .. ~3 charged .. ~6 a missile
        BlockId b = world->get(x, y, z); if (b == AIR || b == UNKNOWN) return;
        const BlockDef& d = reg.get(b); if (d.liquid) return;
        V3 c{ x + 0.5, y + 0.5, z + 0.5 }, o = at - c, n{ 0, 0, 0 };   // the face it hit
        double mx = std::fabs(o.x), my = std::fabs(o.y), mz = std::fabs(o.z);
        if (mx >= my && mx >= mz) n.x = o.x > 0 ? 1 : -1; else if (my >= mz) n.y = o.y > 0 ? 1 : -1; else n.z = o.z > 0 ? 1 : -1;
        V3 refl = dir - n * (2 * dot(dir, n)); V3 out = Norm(refl * 0.45 + n * 0.75);
        int count = std::clamp((int)std::lround(3 * std::pow(strength, 0.95f)), 1, 32);
        for (int i = 0; i < count && chips.size() < 500; i++) {
            V3 r{ Rand01() - 0.5, Rand01() - 0.5, Rand01() - 0.5 };
            V3 v = Norm(out + r * 0.9) * ((1.6 + 1.1 * strength) * (0.55 + Rand01() * 0.75)) + V3{ 0, 1.0 + Rand01() * 1.2, 0 };
            Chip ch; ch.block = b; ch.pos = at + n * 0.06 + r * 0.12; ch.vel = v;
            ch.ax = { 1, 0, 0 }; ch.ay = { 0, 1, 0 }; ch.az = { 0, 0, 1 }; ch.spinAxis = Norm(V3{ Rand01() - 0.5, Rand01() - 0.5, Rand01() - 0.5 } + V3{ 0, 0.01, 0 }); ch.spin = 6 + Rand01() * 10;
            ch.size = (0.045 + Rand01() * 0.04) * (1 + 0.06 * strength); ch.maxLife = ch.life = 0.9f + Rand01() * 0.9f + strength * 0.06f;
            chips.push_back(ch);
        }
    }

void App::BombChips(V3 at, float strength, int faces) {   // a bomb: chips off the floor under it and the walls beside it (the nearest block faces)
        struct F { int x, y, z; V3 p, n; double d; }; std::vector<F> fs;
        int bx = ifloor(at.x), by = ifloor(at.y), bz = ifloor(at.z);
        for (int dy = -2; dy <= 1; dy++) for (int dz = -2; dz <= 2; dz++) for (int dx = -2; dx <= 2; dx++) {
            int x = bx + dx, y = by + dy, z = bz + dz; if (!EnemySolid(x, y, z)) continue;
            const int nb[6][3] = { { 0, 1, 0 }, { 1, 0, 0 }, { -1, 0, 0 }, { 0, 0, 1 }, { 0, 0, -1 }, { 0, -1, 0 } };
            for (const auto& n : nb) {
                if (EnemySolid(x + n[0], y + n[1], z + n[2])) continue;   // (only open faces)
                V3 fc{ x + 0.5 + n[0] * 0.5, y + 0.5 + n[1] * 0.5, z + 0.5 + n[2] * 0.5 }, nn{ (double)n[0], (double)n[1], (double)n[2] };
                V3 p{ std::clamp(at.x, (double)x, x + 1.0), std::clamp(at.y, (double)y, y + 1.0), std::clamp(at.z, (double)z, z + 1.0) }; p = p + nn * 0.0;
                if (n[0]) p.x = fc.x; if (n[1]) p.y = fc.y; if (n[2]) p.z = fc.z;
                double d = length(p - at); if (d < 2.2 && dot(at - p, nn) > -0.01) fs.push_back({ x, y, z, p, nn, d });
            }
        }
        std::sort(fs.begin(), fs.end(), [](const F& a, const F& b) { return a.d < b.d; });
        for (int i = 0; i < (int)fs.size() && i < faces; i++) ChipsFrom(fs[i].x, fs[i].y, fs[i].z, fs[i].p, fs[i].n * -1.0, strength * (float)std::clamp(1.4 - fs[i].d * 0.4, 0.4, 1.2));
    }

float App::ShotChips(const Shot& s) {   // how hard a shot knocks chips off
        const Beam* wb = s.beam >= 0 && s.beam < (int)weapons.beams.size() ? &weapons.beams[s.beam] : nullptr;
        const MissileType* wm = s.mtype >= 0 && s.mtype < (int)weapons.missileTypes.size() ? &weapons.missileTypes[s.mtype] : nullptr;
        if (wm || s.missile) return 5.5f * std::clamp(std::sqrt((wm ? wm->damage : 30.f) / 30.f), 0.7f, 1.8f);
        float k = std::clamp(std::sqrt((wb ? wb->damage : 10.f) / 10.f), 0.6f, 2.f);
        return (s.charged ? 2.8f : 1.f) * k;
    }

void App::UpdateChips(double dt) {
        for (Chip& c : chips) {
            c.life -= (float)dt; c.vel.y -= 22 * dt; V3 np = c.pos + c.vel * dt; double h = c.size * 0.5;
            auto solidAt = [&](V3 p) { return EnemySolid((int)std::floor(p.x), (int)std::floor(p.y), (int)std::floor(p.z)); };
            if (solidAt({ np.x, c.pos.y, c.pos.z })) { np.x = c.pos.x; c.vel.x *= -0.35; c.spin *= 0.7; }
            if (solidAt({ np.x, np.y - h, c.pos.z }) && c.vel.y < 0) { np.y = std::floor(np.y - h) + 1 + h; c.vel.y = c.vel.y < -2.5 ? -c.vel.y * 0.3 : 0; c.vel.x *= 0.55; c.vel.z *= 0.55; c.spin *= 0.55; }
            else if (solidAt({ np.x, np.y + h, c.pos.z }) && c.vel.y > 0) { np.y = c.pos.y; c.vel.y = -c.vel.y * 0.3; }
            if (solidAt({ np.x, np.y, np.z })) { np.z = c.pos.z; c.vel.z *= -0.35; }
            c.pos = np;
            double a = c.spin * dt, co = std::cos(a), si = std::sin(a); V3 k = c.spinAxis;
            auto rot = [&](V3 v) { V3 kxv = cross(k, v); double kd = dot(k, v); return v * co + kxv * si + k * (kd * (1 - co)); };
            c.ax = Norm(rot(c.ax)); c.ay = Norm(rot(c.ay)); c.az = Norm(cross(c.ax, c.ay)); c.ay = cross(c.az, c.ax);
        }
        chips.erase(std::remove_if(chips.begin(), chips.end(), [](const Chip& c) { return c.life <= 0; }), chips.end());
    }

void App::DrawChips(int pass, V3 cam) {
        if (pass != 0) return;
        for (const Chip& c : chips) {
            const ModelGpu* g = ChipMesh(c.block); if (!g) continue;
            double k = c.size * std::min(1.0, c.life / 0.3);   // (shrinks away at the end)
            V3 ax = c.ax * k, ay = c.ay * k, az = c.az * k, org = c.pos - cam - (ax + ay + az) * 0.5;
            BindModelTex(*g, "");
            const GpuChunk& gc = g->parts[0].second; if (!gc.nO) continue;
            ChunkCB cc{ { (float)org.x, (float)org.y, (float)org.z, 0 }, { (float)ax.x, (float)ax.y, (float)ax.z, 0 }, { (float)ay.x, (float)ay.y, (float)ay.z, 0 }, { (float)az.x, (float)az.y, (float)az.z, 0 } };
            ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0);
            UINT stride = sizeof(Vtx), off = 0; ctx->IASetVertexBuffers(0, 1, gc.vbO.GetAddressOf(), &stride, &off); ctx->IASetIndexBuffer(gc.ibO.Get(), DXGI_FORMAT_R32_UINT, 0);
            ctx->DrawIndexed(gc.nO, 0, 0);
        }
    }

void App::UpdateDebris(double dt) {
        for (Debris& d : debris) {
            d.life -= (float)dt; d.vel.y -= 20 * dt;
            V3 np = d.pos + d.vel * dt;
            if (EnemySolid((int)std::floor(np.x), (int)std::floor(np.y - 0.05), (int)std::floor(np.z)) && d.vel.y < 0) {   // bounce on the floor
                np.y = std::floor(np.y - 0.05) + 1.05; d.vel.y = -d.vel.y * 0.3; d.vel.x *= 0.6; d.vel.z *= 0.6; d.spin *= 0.6;
            }
            if (EnemySolid((int)std::floor(np.x), (int)std::floor(np.y), (int)std::floor(d.pos.z))) { np.x = d.pos.x; d.vel.x *= -0.3; }
            if (EnemySolid((int)std::floor(d.pos.x), (int)std::floor(np.y), (int)std::floor(np.z))) { np.z = d.pos.z; d.vel.z *= -0.3; }
            d.pos = np;
            double a = d.spin * dt, c = std::cos(a), s = std::sin(a); V3 k = d.spinAxis;
            auto rot = [&](V3 v) { V3 kxv = cross(k, v); double kd = k.x * v.x + k.y * v.y + k.z * v.z; return v * c + kxv * s + k * (kd * (1 - c)); };
            d.ax = Norm(rot(d.ax)); d.ay = Norm(rot(d.ay)); d.az = Norm(cross(d.ax, d.ay)); d.ay = cross(d.az, d.ax);
        }
        debris.erase(std::remove_if(debris.begin(), debris.end(), [](const Debris& d) { return d.life <= 0; }), debris.end());
    }

void App::DrawModelPiece(const std::string& model, int pass, V3 cam, V3 pos, V3 ax, V3 ay, V3 az, const ModelGpu& g) {
        WorldObject probe; probe.model = model; FrameRef m = ModelOf(probe); if (!m) return;
        BindModelTex(g, model);
        for (auto& part : g.parts) {
            const GpuChunk& gc = part.second; UINT n = pass == 0 ? gc.nO : pass == 1 ? gc.nC : gc.nW; if (!n) continue;
            V3 l{ part.first.x * (double)CS - m->pivot.x, part.first.y * (double)CS - m->pivot.y, part.first.z * (double)CS - m->pivot.z };
            V3 org = pos - cam + ax * l.x + ay * l.y + az * l.z;
            ChunkCB cc{ { (float)org.x, (float)org.y, (float)org.z, 0 }, { (float)ax.x, (float)ax.y, (float)ax.z, 0 }, { (float)ay.x, (float)ay.y, (float)ay.z, 0 }, { (float)az.x, (float)az.y, (float)az.z, 0 } };
            ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0);
            UINT stride = sizeof(Vtx), off = 0;
            ctx->IASetVertexBuffers(0, 1, pass == 0 ? gc.vbO.GetAddressOf() : pass == 1 ? gc.vbC.GetAddressOf() : gc.vbW.GetAddressOf(), &stride, &off);
            ctx->IASetIndexBuffer(pass == 0 ? gc.ibO.Get() : pass == 1 ? gc.ibC.Get() : gc.ibW.Get(), DXGI_FORMAT_R32_UINT, 0);
            ctx->DrawIndexed(n, 0, 0);
        }
    }

bool App::EnemyDrawable(const WorldObject& o) {   // in play: alive (or playing its die animation)
        auto it = enemyRt.find(o.id); if (it == enemyRt.end()) return false;
        if (it->second.alive()) return true;
        const EnemyType* t = enemies.find(it->second.type);
        if (!t || t->death != EnemyDeath::Animation) return false;
        auto mi = meshModels.find(t->model); if (mi == meshModels.end()) return false; int c = mi->second.findClip(t->animDie);
        return c >= 0 && it->second.deadT < mi->second.clips[c].length / std::max(0.05f, ClipSpeed(t->model, c)) + 0.4f;
    }

void App::DrawEnemy(const WorldObject& o, int pass, V3 cam) {
        const EnemyState& s = enemyRt[o.id]; const EnemyType* t = enemies.find(s.type); if (!t) return;
        double sc = EnemyFit(*t); V3 up = Norm(s.up), fw = s.fwd, rt = Norm(cross(up, fw)); fw = cross(rt, up);
        auto dg = doorGpu.find(o.id); const ModelGpu& g = dg != doorGpu.end() ? dg->second : GpuModel(t->model);
        DrawModelPiece(t->model, pass, cam, s.pos, rt * sc, up * sc, fw * sc, g);
    }

void App::DrawDebris(int pass, V3 cam) {
        for (const Debris& d : debris) {
            auto it = debrisSets.find(d.set); if (it == debrisSets.end() || d.piece >= (int)it->second.pieces.size()) continue;
            double k = d.scale * std::min(1.0, d.life / 0.4);   // shrinks away at the end
            WorldObject probe; probe.model = d.model; FrameRef m = ModelOf(probe); if (!m) continue;
            V3 c = it->second.centres[d.piece] - m->pivot;   // the piece turns about its own middle
            V3 at = d.pos - (d.ax * (c.x * k) + d.ay * (c.y * k) + d.az * (c.z * k));
            DrawModelPiece(d.model, pass, cam, at, d.ax * k, d.ay * k, d.az * k, it->second.pieces[d.piece]);
        }
    }

void App::DrawEnemyDrops(int pass, V3 cam) {
        for (const EnemyDropRt& d : enemyDrops) {
            const DropLook* lk = enemies.drop(d.what);
            if (d.life < (lk ? lk->blinkAt : 3.f) && std::fmod(d.life, 0.25f) < 0.1f) continue;   // blinks before it is gone
            WorldObject at; at.model = d.what == "Energy" ? "@health" : "@gem"; at.scale = 0.55;
            if (lk) {
                bool big = lk->bigFrom > 0 && d.amount >= lk->bigFrom && !lk->bigModel.empty();
                if (big) { at.model = lk->bigModel; at.scale = lk->bigScale; } else { if (!lk->model.empty()) at.model = lk->model; at.scale = lk->scale; }
            }
            if (!ModelOf(at)) { at.model = d.what == "Energy" ? "@health" : "@gem"; }   // (a model that is gone: the placeholder)
            at.pos = d.pos + V3{ 0, (lk ? lk->bob : 0.1) * std::sin(animTime * 3 + d.id), 0 }; at.yaw = animTime * (lk ? lk->spin : 120.f) + d.id * 37;
            DrawObject(at, pass, cam);
        }
    }

void App::EnemyAnimate(const WorldObject& o, const EnemyState& s, const EnemyType& t, double dt, const std::string* force) {   // an imported model's clips: idle, move, attack, hurt, die
        auto mi = meshModels.find(t.model); if (mi == meshModels.end() || mi->second.clips.empty()) { doorGpu.erase(o.id); return; }
        const std::string& want = force && !force->empty() && s.alive() ? *force : !s.alive() ? t.animDie : s.hurtT > 0 ? t.animHurt : s.mode == EnemyMode::Chase || s.mode == EnemyMode::Fall ? (t.shoots && s.seen ? t.animAttack : t.animMove) : (t.move == EnemyMove::Still ? t.animIdle : t.animMove);
        int clip = mi->second.findClip(want); if (clip < 0) clip = mi->second.findClip(t.animIdle);
        if (clip < 0) { doorGpu.erase(o.id); return; }
        float& at = enemyAnimT[o.id]; int& last = enemyAnimClip[o.id];
        if (last != clip) { last = clip; at = 0; }
        at += (float)dt * ClipSpeed(t.model, clip);
        float len = std::max(0.01f, mi->second.clips[clip].length), tt = !s.alive() ? std::min(at, len) : std::fmod(at, len);
        PoseBlender& pb = doorBlend[o.id];
        const PartPose& p = pb.update(mi->second.pose(clip, tt), clip, (float)dt, animBlends.of(t.model));
        std::vector<MeshVert> posed = mi->second.posedFrom(p);
        if (const BossDef* bd = bosses.forType(t.id)) BossPoseBoxes(o.id, mi->second, posed, *bd);
        ModelGpu& g = doorGpu[o.id]; UploadMeshVerts(g, mi->second, posed); g.mesh = true; g.tex = GpuModel(t.model).tex;
    }

void App::UpdateEnemies(double dt) {   // every frame in play
        if (!playMode || !world) return;
        playerInvuln = std::max(0.f, playerInvuln - (float)dt);
        SolidFn solid = [this](int x, int y, int z) { return EnemySolid(x, y, z); };
        if (reg.smoothUsed) setEnemyBoxTest([this](V3 lo, V3 hi) { return !world->boxFreeWith({ (lo.x + hi.x) * 0.5, lo.y, (lo.z + hi.z) * 0.5 }, (hi.x - lo.x) * 0.5, hi.y - lo.y, nullptr, false); });   // (smooth ground: enemies walk its real slopes)
        else setEnemyBoxTest(nullptr);
        V3 you = PlayerMiddle(); Box3 youBox = PlayerBox();
        for (const WorldObject& o : objects) {
            if (o.kind != ObjKind::Enemy || Hid(o.id) || enemyGone.count(GoneKey(o.id))) continue;
            const EnemyType* t = enemies.find(o.enemyType); if (!t) continue;
            auto found = enemyRt.find(o.id);
            if (found == enemyRt.end()) { EnemyState s; s.obj = o.id; enemyStart(s, *t, o.pos, o.yaw, solid); found = enemyRt.emplace(o.id, s).first; }
            EnemyState& s = found->second;
            if (!s.alive()) {
                s.deadT += (float)dt;
                if (t->respawn == EnemyRespawn::After && s.respawnIn > 0 && s.deadT > s.respawnIn) { enemyStart(s, *t, o.pos, o.yaw, solid); continue; }
                if (t->death == EnemyDeath::Animation) EnemyAnimate(o, s, *t, dt);
                continue;
            }
            Box3 b = enemyBox(s, *t); V3 eye = (b.lo + b.hi) * 0.5 + s.up * (enemyHeight(*t) * 0.15);
            V3 d = you - eye; double dist = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
            bool sees = !play.dead() && dist < std::max(t->sight, t->dropReach + 12.f) && canSee(*world, eye, you, dist + 1);
            if (auto gs = grapStun.find(o.id); gs != grapStun.end()) {   // held by the Grapple Beam, or dizzy after it: it doesn't move on its own
                gs->second -= (float)dt;
                if (gs->second <= 0) { grapStun.erase(gs); if (t->move == EnemyMove::Crawl) enemyStart(s, *t, s.pos, o.yaw, solid); }   // (crawlers cling to the nearest block again)
                else { EnemyAnimate(o, s, *t, dt); continue; }
            }
            if (const BossDef* bd = bosses.forType(t->id)) { UpdateBoss(o, s, *t, *bd, solid, you, sees, dt); continue; }   // a boss: its phases and moves
            EnemyTick k = enemyUpdate(s, *t, solid, you, sees, dt);
            if (k.noticed && !t->sndNotice.empty()) { SoundUse u; u.file = t->sndNotice; PlaySoundIn(SND_ENEMIES, u, 1, &eye); }
            if (k.fire) {
                enemyShots.push_back({ k.shotFrom, k.shotDir, t->shotSpeed, t->shotDamage, t->shotRange / std::max(1.f, t->shotSpeed), t->shotColor, t->name });
                if (!t->sndAttack.empty()) { SoundUse u; u.file = t->sndAttack; PlaySoundIn(SND_ENEMIES, u, 1, &k.shotFrom); }
            }
            if (k.burst) {   // the dropper bursts: shrapnel all around, low
                V3 at = s.pos + V3{ 0, 0.3, 0 };
                for (int i = 0; i < std::max(1, t->shrapnel); i++) { double a = i * 6.2831853 / std::max(1, t->shrapnel); enemyShots.push_back({ at, Norm(V3{ std::cos(a), 0.25, std::sin(a) }), 9.f, t->touchDamage * 0.6f, 0.6f, t->color, t->name }); }
                KillEnemy(o, s, *t);
                continue;
            }
            if (BoxesTouch(enemyBox(s, *t), youBox)) HurtPlayer(t->touchDamage, (b.lo + b.hi) * 0.5, t->name);   // touching it hurts
            EnemyAnimate(o, s, *t, dt);
        }
        for (EnemyShot& sh : enemyShots) {   // their shots
            if (sh.gravity > 0) { V3 v = sh.dir * sh.speed; v.y -= sh.gravity * dt; double l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); if (l > 1e-6) { sh.speed = (float)l; sh.dir = v * (1 / l); } }
            if (sh.homing > 0 && !play.dead()) sh.dir = homeDir(sh.dir, sh.pos, you, sh.homing, dt);
            double step = sh.speed * dt; Hit h;
            if (world->raycast(sh.pos, sh.dir, step, h)) { SpawnFx(particlePreset("Impact"), sh.pos + sh.dir * (h.t - 0.05), sh.dir * -1, sh.color); sh.life = 0; continue; }
            V3 np = sh.pos + sh.dir * step;
            Box3 pb = youBox; pb.lo = pb.lo - V3{ 0.1, 0.1, 0.1 }; pb.hi = pb.hi + V3{ 0.1, 0.1, 0.1 }; double tt;
            if (rayBox(sh.pos, sh.dir, pb, tt) && tt <= step) { HurtPlayer(sh.damage, sh.pos, sh.from); SpawnFx(particlePreset("Impact"), np, sh.dir * -1, sh.color); sh.life = 0; continue; }
            sh.pos = np; sh.life -= (float)dt;
        }
        enemyShots.erase(std::remove_if(enemyShots.begin(), enemyShots.end(), [](const EnemyShot& s) { return s.life <= 0; }), enemyShots.end());
        SpawnQueued(); UpdateBossBar(dt);
        for (EnemyDropRt& d : enemyDrops) {   // what they left: it hops out, falls to the ground, and is pulled to you when you are close (like Prime)
            d.life -= (float)dt;
            V3 to = you - d.pos; double dist = std::sqrt(to.x * to.x + to.y * to.y + to.z * to.z);
            if (dist < 3.0 && !play.dead()) { d.vel = to * (std::min(14.0, 4.0 + (3.0 - dist) * 6.0) / std::max(dist, 1e-3)); d.pos = d.pos + d.vel * dt; }
            else {
                d.vel.y -= 14 * dt; d.vel.x *= std::exp(-3 * dt); d.vel.z *= std::exp(-3 * dt);
                V3 np = d.pos + d.vel * dt;
                if (EnemySolid(ifloor(np.x), ifloor(np.y - 0.3), ifloor(np.z))) { np.y = std::floor(np.y - 0.3) + 1.3; d.vel = { 0, 0, 0 }; }
                if (EnemySolid(ifloor(np.x), ifloor(np.y), ifloor(np.z))) { np.x = d.pos.x; np.z = d.pos.z; }
                d.pos = np;
            }
            Box3 db{ d.pos - V3{ 0.45, 0.45, 0.45 }, d.pos + V3{ 0.45, 0.45, 0.45 } };
            if (d.life > 0 && BoxesTouch(db, youBox) && !play.dead()) {
                if (d.what == "Energy") { int got = (int)std::lround(std::min(playRules.maxHealth, play.health + (float)d.amount) - play.health); play.health = std::min(playRules.maxHealth, play.health + (float)d.amount); if (got > 0) Toast("+" + std::to_string(got) + " energy"); DropSound(d, &PlayerSounds::pickHealth); }
                else {
                    int& c = inv.counts[d.what]; int most = d.what == weapons.missileCounter ? MissileMax() : d.what == items.powerBombCounter ? PowerBombMax() : 1 << 20;
                    int got = std::max(0, std::min(most, c + d.amount) - c); c += got; if (got > 0) Toast("+" + std::to_string(got) + " " + d.what); DropSound(d, &PlayerSounds::pickAmmo);   // (full: picked up anyway)
                }
                d.life = 0;
            }
        }
        enemyDrops.erase(std::remove_if(enemyDrops.begin(), enemyDrops.end(), [](const EnemyDropRt& d) { return d.life <= 0; }), enemyDrops.end());
        UpdateDebris(dt); UpdateChips(dt);
    }

void App::DrawEnemyShots() {   // glowing balls, like the beam's orbs
        if (enemyShots.empty()) return;
        BeginSphereDraw(psOrb.Get());
        for (size_t i = 0; i < enemyShots.size(); i++) {
            const EnemyShot& s = enemyShots[i]; V3 c = s.pos - camPos, d = s.dir;
            V3 side = std::fabs(d.y) > 0.95 ? V3{ 1, 0, 0 } : Norm(cross({ 0, 1, 0 }, d)), up = cross(d, side); V3 col = Linear(s.color); double r = std::max(0.05, s.size * 0.5);
            for (int halo = 1; halo >= 0; halo--) {
                double k = halo ? 2.4 : 1.0; ctx->OMSetBlendState(halo ? bsAdd.Get() : bsPremul.Get(), nullptr, 0xFFFFFFFF);
                ChunkCB cc{ { (float)c.x, (float)c.y, (float)c.z, (float)(r * k) }, { (float)d.x, (float)d.y, (float)d.z, 0.f }, { (float)i * 0.618f, (float)halo, (float)animTime, 0 }, { (float)col.x, (float)col.y, (float)col.z, 1 } };
                DrawSphereMesh(c, side * (r * k), up * (r * k), d * (r * k * 1.3), cc);
            }
        }
        EndSphereDraw();
    }

void App::DrawEnemyFlashes() {
        bool any = false; float gl[3]; for (auto& kv : enemyRt) any |= kv.second.alive() && (kv.second.hurtT > 0 || BossGlow(kv.first, gl));
        if (!any || !playMode) return;
        ctx->OMSetRenderTargets(1, reflRTV.GetAddressOf(), dsv.Get());
        D3D11_VIEWPORT v{ 0, 0, (float)rw, (float)rh, 0, 1 }; ctx->RSSetViewports(1, &v);
        ctx->OMSetDepthStencilState(dsTestOnly.Get(), 0); ctx->OMSetBlendState(bsAdd.Get(), nullptr, 0xFFFFFFFF); ctx->RSSetState(rsNoCull.Get());
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->IASetInputLayout(layout.Get()); ctx->VSSetShader(vsBlock.Get(), nullptr, 0); ctx->PSSetShader(psFlat.Get(), nullptr, 0);
        ID3D11Buffer* cbs[2] = { cbFrame.Get(), cbChunk.Get() }; ctx->VSSetConstantBuffers(0, 2, cbs); ctx->PSSetConstantBuffers(7, 1, cbFlat.GetAddressOf());
        for (const WorldObject& o : objects) {
            if (o.kind != ObjKind::Enemy) continue; auto it = enemyRt.find(o.id); if (it == enemyRt.end() || !it->second.alive()) continue;
            bool glow = BossGlow(o.id, gl); if (it->second.hurtT <= 0 && !glow) continue;
            const EnemyType* t = enemies.find(it->second.type); if (!t) continue;
            float k = it->second.hurtT / 0.25f * 1.1f; float col[4] = { k, k * 0.9f, k * 0.8f, 0 };
            if (glow) { col[0] += gl[0]; col[1] += gl[1]; col[2] += gl[2]; }
            ctx->UpdateSubresource(cbFlat.Get(), 0, nullptr, col, 0, 0);
            DrawEnemy(o, 0, camPos);
        }
        ctx->RSSetState(rsCull.Get()); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
    }

std::vector<WorldObject> App::SavedObjects() const {
        if (spawnedIds.empty() && physHome.empty()) return objects;
        std::vector<WorldObject> v; for (const WorldObject& o : objects) if (!spawnedIds.count(o.id)) {
            v.push_back(o); auto h = physHome.find(o.id); if (h != physHome.end()) { v.back().pos = h->second.pos; v.back().yaw = h->second.yaw; v.back().pitch = h->second.pitch; v.back().roll = h->second.roll; }   // (physics moved it: saved where it was put)
        }
        return v;
    }

void App::ClearSpawned() {
        if (spawnedIds.empty()) return;
        for (uint32_t id : spawnedIds) { enemyRt.erase(id); doorGpu.erase(id); }
        objects.erase(std::remove_if(objects.begin(), objects.end(), [&](const WorldObject& o) { return spawnedIds.count(o.id) > 0; }), objects.end());
        spawnedIds.clear(); spawnQueue.clear();
    }

void App::StartBossFight(const WorldObject& o) {
        if (!playMode || o.kind != ObjKind::Enemy || Hid(o.id) || enemyGone.count(GoneKey(o.id))) return;
        const BossDef* d = bosses.forType(o.enemyType); const EnemyType* t = enemies.find(o.enemyType); if (!d || !t) return;
        auto it = enemyRt.find(o.id); if (it == enemyRt.end() || !it->second.alive()) return;
        BossState& b = bossRt[o.id]; if (b.fighting) return;
        bossStart(b, *d, it->second); bossShown = o.id; bossBarLag = 1; bossBarFade = 0;
        V3 c = Mid(enemyBox(it->second, *t));
        if (!d->roar.empty()) PlaySoundIn(SND_ENEMIES, d->roar, 1, &c); else if (!t->sndNotice.empty()) { SoundUse u; u.file = t->sndNotice; PlaySoundIn(SND_ENEMIES, u, 1, &c); }
        camShake = std::max(camShake, 0.35f);
        if (!d->music.empty()) PlayMusic(d->music, 1.0f);
        if (d->sealDoors && !d->arena.empty())   // the arena's doors shut and lock
            for (const WorldObject& z : objects) if (z.kind == ObjKind::Trigger && z.name == d->arena) {
                Box3 zb = ZoneBox(z); zb.lo = zb.lo - V3{ 2, 2, 2 }; zb.hi = zb.hi + V3{ 2, 2, 2 };
                for (const WorldObject& dr : objects) {
                    if (dr.kind != ObjKind::Door) continue; V3 p = dr.pos;
                    if (p.x < zb.lo.x || p.x > zb.hi.x || p.y < zb.lo.y || p.y > zb.hi.y || p.z < zb.lo.z || p.z > zb.hi.z) continue;
                    evHeld.erase(dr.id); DoorRuntime& r = doorRt[dr.id];
                    if (r.state == DoorRuntime::Open || r.state == DoorRuntime::Opening || r.state == DoorRuntime::Dissolving) { r.state = DoorRuntime::Closing; r.t = 0; }
                    evLocked.insert(dr.id); bossSealed.insert(dr.id);
                }
            }
        Signal(When::FightStarts, o.name, t->name);
    }

void App::ResetBossFights() {   // you died: the fight starts over when you come back
        bool any = false;
        for (auto& kv : bossRt) {
            if (!kv.second.fighting) continue; any = true;
            auto it = enemyRt.find(kv.first); V3 home = kv.second.home; kv.second = BossState{};
            if (it != enemyRt.end() && it->second.alive()) { it->second.pos = home; it->second.vel = { 0, 0, 0 }; if (const EnemyType* t = enemies.find(it->second.type)) it->second.health = t->health; }
        }
        if (!any) return;
        UnsealDoors(); StopMusic(1.5f); bossShown = 0; countdownT = -1; ClearSpawned();
        for (EnemyShot& s : enemyShots) s.life = 0;
    }

void App::UpdateBoss(const WorldObject& o, EnemyState& s, const EnemyType& t, const BossDef& d, const SolidFn& solid, V3 you, bool sees, double dt) {
        BossState& b = bossRt[o.id];
        if (fightNowId == o.id) { fightNowId = 0; StartBossFight(o); }
        if (!b.fighting) {   // waiting: in its arena, or until it sees you
            bool go = false;
            if (d.arena.empty()) go = sees;
            else for (const WorldObject& z : objects) if (z.kind == ObjKind::Trigger && z.name == d.arena && !Gone(z) && Overlaps(ZoneBox(z), player.feet, player.halfW, player.height, 0)) { go = true; break; }
            if (go && !play.dead()) StartBossFight(o);
            if (!b.fighting) { s.hurtT = std::max(0.f, s.hurtT - (float)dt); EnemyAnimate(o, s, t, dt, &t.animIdle); return; }
        }
        V3 c = Mid(enemyBox(s, t));
        if (b.dying) {   // explosions all over it, then it goes
            float before = b.dieT; bossUpdate(b, d, s, t, solid, you, nullptr, dt);
            if (std::floor(b.dieT / 0.2f) != std::floor(before / 0.2f)) {
                Box3 eb = enemyBox(s, t); V3 at{ eb.lo.x + (eb.hi.x - eb.lo.x) * Rand01(), eb.lo.y + (eb.hi.y - eb.lo.y) * Rand01(), eb.lo.z + (eb.hi.z - eb.lo.z) * Rand01() };
                ParticleSettings p = particlePreset("Fire"); p.burst = 30; p.life = 0.5f; SpawnFx(p, at, { 0, 1, 0 }, t.color);
                ParticleSettings q = particlePreset("Impact"); q.burst = 25; q.speed = 6; SpawnFx(q, at, { 0, 1, 0 });
                flashes.push_back({ at, 0, { 2.0, 1.4, 0.7 }, 5 }); PlaySoundIn(SND_ENEMIES, playerSounds.boom, 0.45f, &at); camShake = std::max(camShake, 0.25f);
            }
            if (b.dieT >= d.deathTime) {
                b.fighting = b.dying = false; bossBarFade = 2.f;
                UnsealDoors(); StopMusic(2.f);
                evRun.flags.insert(d.flag.empty() ? BossTitle(d) + " defeated" : d.flag);
                camShake = std::max(camShake, 0.6f);
                KillEnemy(o, s, t);
                return;
            }
            EnemyAnimate(o, s, t, dt, &t.animHurt); return;
        }
        BossTick k = bossUpdate(b, d, s, t, solid, you, [this](const std::string& n) { return evRun.flags.count(n) > 0; }, dt);
        if (k.phaseStarted >= 0 && k.phaseStarted < (int)d.phases.size()) {
            const BossPhase& p = d.phases[k.phaseStarted];
            if (p.musicMode == 1 && !p.music.empty()) PlayMusic(p.music, 1.0f);
            Signal(When::BossPhase, o.name, t.name, (float)(k.phaseStarted + 1));
        }
        if (k.sound) PlaySoundIn(SND_ENEMIES, *k.sound, 1, &c);
        for (const BossShot& sh : k.shots) {
            double sp = std::sqrt(sh.vel.x * sh.vel.x + sh.vel.y * sh.vel.y + sh.vel.z * sh.vel.z);
            EnemyShot e{ sh.from, sp > 1e-6 ? sh.vel * (1 / sp) : V3{ 0, 0, 1 }, (float)std::max(0.1, sp), sh.damage, sh.life, sh.color, BossTitle(d) };
            e.gravity = sh.gravity; e.homing = sh.homing; e.size = sh.size; enemyShots.push_back(e);
        }
        if (k.spawnCount > 0 && enemies.find(k.spawnType)) {   // it calls in enemies (a dozen at most)
            int alive = 0; for (uint32_t id : spawnedIds) { auto r = enemyRt.find(id); if (r == enemyRt.end() || r->second.alive()) alive++; }
            for (int i = 0; i < k.spawnCount && alive + (int)spawnQueue.size() < 12; i++)
                spawnQueue.push_back({ k.spawnType, k.spawnAt + V3{ (Rand01() - 0.5) * 2, 0.3, (Rand01() - 0.5) * 2 } });
        }
        if (k.slam) {   // a shockwave along the floor: jump over it
            ParticleSettings p = particlePreset("Impact"); p.burst = 80; p.speed = 9; SpawnFx(p, s.pos + V3{ 0, 0.2, 0 }, { 0, 1, 0 }, t.color);
            double dx = player.feet.x - s.pos.x, dz = player.feet.z - s.pos.z;
            if (std::sqrt(dx * dx + dz * dz) < k.slamRadius && player.onGround && std::fabs(player.feet.y - s.pos.y) < 1.5) HurtPlayer(k.slamDamage, s.pos, BossTitle(d));
        }
        camShake = std::max(camShake, k.shake);
        if (b.introT <= 0 && BoxesTouch(enemyBox(s, t), PlayerBox())) HurtPlayer(t.touchDamage, c, BossTitle(d));   // touching it hurts
        EnemyAnimate(o, s, t, dt, b.anim.empty() ? nullptr : &b.anim);
    }

void App::HitBoss(const WorldObject& o, EnemyState& s, const EnemyType& t, const BossDef& d, float dmg, const std::string& part, V3 from) {
        BossState& b = bossRt[o.id];
        if (!b.fighting && d.arena.empty() && !play.dead()) StartBossFight(o);   // shooting it wakes it up
        BossHitResult r = bossHit(b, d, s, part, dmg);
        if (r.deflected) {   // armour, a closed weak point, its shield: it glances off
            ParticleSettings p = particlePreset("Impact"); p.burst = 14; p.color0 = 0xE0E0E0; p.color1 = 0x707070; SpawnFx(p, from, { 0, 1, 0 });
            return;
        }
        if (r.broke) {
            V3 at = Mid(enemyBox(s, t));
            for (const BossPart& bp : d.parts) if (bp.name == part) { Box3 pb; if (BossPartWorld(o.id, s, t, bp, pb)) at = Mid(pb); }
            ParticleSettings p = particlePreset("Impact"); p.burst = 90; p.speed = 8; p.color0 = 0xFFFFFF; p.color1 = t.color; p.size0 = 0.1f; SpawnFx(p, at, { 0, 1, 0 });
            flashes.push_back({ at, 0, { 2.5, 1.6, 0.8 }, 6 }); PlaySoundIn(SND_ENEMIES, playerSounds.boom, 0.7f, &at); camShake = std::max(camShake, 0.35f);
        }
        if (r.damage > 0 && !t.sndHurt.empty()) { V3 c = Mid(enemyBox(s, t)); SoundUse u; u.file = t.sndHurt; PlaySoundIn(SND_ENEMIES, u, 1, &c); }
    }

void App::BossPoseBoxes(uint32_t id, const MeshModel& m, const std::vector<MeshVert>& posed, const BossDef& d) {
        for (const BossPart& p : d.parts) {
            if (p.modelPart.empty()) continue;
            int pi = -1; for (int i = 0; i < (int)m.parts.size(); i++) if (m.parts[i].name == p.modelPart) { pi = i; break; }
            if (pi < 0) continue;
            Box3 b{ { 1e30, 1e30, 1e30 }, { -1e30, -1e30, -1e30 } }; bool any = false;
            for (size_t i = 0; i < posed.size() && i < m.vpart.size(); i++) if (m.vpart[i] == pi) {
                V3 q = m.blockPos(posed[i]); any = true;
                b.lo = { std::min(b.lo.x, q.x), std::min(b.lo.y, q.y), std::min(b.lo.z, q.z) }; b.hi = { std::max(b.hi.x, q.x), std::max(b.hi.y, q.y), std::max(b.hi.z, q.z) };
            }
            if (any) bossPose[id][p.modelPart] = b;
        }
    }

bool App::BossPartWorld(uint32_t id, const EnemyState& s, const EnemyType& t, const BossPart& p, Box3& out) {   // where a part is now (world blocks)
        if (p.modelPart.empty()) { out = bossPartBox(p, s, t); return true; }
        auto mi = meshModels.find(t.model); if (mi == meshModels.end()) return false;
        Box3 lb; bool have = false;
        auto pi = bossPose.find(id);
        if (pi != bossPose.end()) { auto bi = pi->second.find(p.modelPart); if (bi != pi->second.end()) { lb = bi->second; have = true; } }
        if (!have) {   // not animated: where the part is in the model as it was made
            std::string key = t.model + "#" + p.modelPart; auto ri = bossRest.find(key);
            if (ri == bossRest.end()) {
                const MeshModel& m = mi->second; int idx = -1; for (int i = 0; i < (int)m.parts.size(); i++) if (m.parts[i].name == p.modelPart) { idx = i; break; }
                Box3 b{ { 1e30, 1e30, 1e30 }, { -1e30, -1e30, -1e30 } };
                if (idx >= 0) for (size_t i = 0; i < m.raw.size() && i < m.vpart.size(); i++) if (m.vpart[i] == idx) {
                    V3 q = m.blockPos(m.raw[i]); b.lo = { std::min(b.lo.x, q.x), std::min(b.lo.y, q.y), std::min(b.lo.z, q.z) }; b.hi = { std::max(b.hi.x, q.x), std::max(b.hi.y, q.y), std::max(b.hi.z, q.z) };
                }
                ri = bossRest.emplace(key, b).first;
            }
            lb = ri->second;
        }
        if (lb.lo.x > lb.hi.x) return false;
        WorldObject probe; probe.model = t.model; FrameRef f = ModelOf(probe); if (!f) return false;
        double sc = EnemyFit(t); V3 up = Norm(s.up), fw = s.fwd, rt = Norm(cross(up, fw)); fw = cross(rt, up);
        out = { { 1e30, 1e30, 1e30 }, { -1e30, -1e30, -1e30 } };
        for (int i = 0; i < 8; i++) {
            V3 l{ ((i & 1) ? lb.hi.x : lb.lo.x) - f->pivot.x, ((i & 2) ? lb.hi.y : lb.lo.y) - f->pivot.y, ((i & 4) ? lb.hi.z : lb.lo.z) - f->pivot.z };
            V3 w = s.pos + rt * (l.x * sc) + up * (l.y * sc) + fw * (l.z * sc);
            out.lo = { std::min(out.lo.x, w.x), std::min(out.lo.y, w.y), std::min(out.lo.z, w.z) }; out.hi = { std::max(out.hi.x, w.x), std::max(out.hi.y, w.y), std::max(out.hi.z, w.z) };
        }
        out.lo = out.lo - V3{ 0.05, 0.05, 0.05 }; out.hi = out.hi + V3{ 0.05, 0.05, 0.05 };
        return true;
    }

bool App::BossGlow(uint32_t id, float gl[3]) {   // a boss glowing: its phase's colour, its shield, dying
        auto bi = bossRt.find(id); if (bi == bossRt.end() || !bi->second.fighting) return false;
        auto ei = enemyRt.find(id); if (ei == enemyRt.end()) return false;
        const BossDef* d = bosses.forType(ei->second.type); if (!d) return false;
        const BossState& b = bi->second; gl[0] = gl[1] = gl[2] = 0; bool any = false;
        if (b.dying) { float k = 0.45f + 0.45f * (float)std::sin(animTime * 40); gl[0] = k; gl[1] = k * 0.8f; gl[2] = k * 0.6f; return true; }
        if (b.shieldT > 0) { float k = 0.3f + 0.15f * (float)std::sin(animTime * 12); gl[0] += k * 0.4f; gl[1] += k * 0.8f; gl[2] += k; any = true; }
        if (b.introT <= 0 && b.phase >= 0 && b.phase < (int)d->phases.size() && d->phases[b.phase].tintAmount > 0) {
            const BossPhase& p = d->phases[b.phase]; float k = p.tintAmount * (0.6f + 0.4f * (float)std::sin(animTime * 5));
            gl[0] += ((p.tint >> 16) & 255) / 255.f * k; gl[1] += ((p.tint >> 8) & 255) / 255.f * k; gl[2] += (p.tint & 255) / 255.f * k; any = true;
        }
        return any;
    }

void App::SpawnQueued() {
        for (auto& q : spawnQueue) {
            const EnemyType* t = enemies.find(q.first); if (!t) continue;
            WorldObject o; o.id = nextObjId++; o.kind = ObjKind::Enemy; o.enemyType = q.first; o.pos = q.second; o.yaw = Rand01() * 360; o.folder = "(spawned)";
            ApplyEnemyType(o); objects.push_back(o); spawnedIds.insert(o.id);
            ParticleSettings p = particlePreset("Impact"); p.burst = 30; SpawnFx(p, q.second + V3{ 0, 0.4, 0 }, { 0, 1, 0 }, t->color);
        }
        spawnQueue.clear();
    }

void App::UpdateBossBar(double dt) {
        if (!bossShown) return;
        auto bi = bossRt.find(bossShown); auto ei = enemyRt.find(bossShown);
        if (bi == bossRt.end() || ei == enemyRt.end()) { bossShown = 0; return; }
        if (bi->second.fighting) { float f = bossHealthFrac(bi->second, ei->second); bossBarLag = f > bossBarLag ? f : std::max(f, bossBarLag - (float)dt * 0.35f); }
        else { bossBarLag = std::max(0.f, bossBarLag - (float)dt * 0.6f); bossBarFade -= (float)dt; if (bossBarFade <= 0) bossShown = 0; }
    }

void App::DrawBossBar(ImDrawList* dl) {
        if (!bossShown) return;
        auto bi = bossRt.find(bossShown); auto ei = enemyRt.find(bossShown); const WorldObject* o = ObjById(bossShown);
        if (bi == bossRt.end() || ei == enemyRt.end() || !o) return;
        const BossDef* d = bosses.forType(o->enemyType); if (!d) return;
        const BossState& b = bi->second; float a = b.fighting ? 1.f : std::clamp(bossBarFade, 0.f, 1.f); if (a <= 0) return;
        float f = b.fighting && !b.dying ? bossHealthFrac(b, ei->second) : 0.f, lag = bossBarLag;
        if (b.fighting && b.introT > 0 && d->introTime > 0) { f *= 1 - b.introT / d->introTime; lag = f; }   // it fills up while it roars
        const float W = (float)rw, ui = settings.uiScale; float bw = std::min(W * 0.6f, 560 * ui), bh = 12 * ui;
        ImVec2 p(vx + (W - bw) * 0.5f, vy + 44 * ui);
        std::string title = BossTitle(*d);
        ImGui::PushFont(nullptr, ImGui::GetFontSize() * 1.25f); ImVec2 ts = ImGui::CalcTextSize(title.c_str());
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(p.x + (bw - ts.x) * 0.5f + 1, p.y - ts.y - 3 + 1), IM_COL32(0, 0, 0, (int)(180 * a)), title.c_str());
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(p.x + (bw - ts.x) * 0.5f, p.y - ts.y - 3), IM_COL32(255, 255, 255, (int)(240 * a)), title.c_str());
        ImGui::PopFont();
        uint32_t bc = d->barColor; ImU32 fill = IM_COL32((bc >> 16) & 255, (bc >> 8) & 255, bc & 255, (int)(255 * a));
        dl->AddRectFilled(ImVec2(p.x - 3, p.y - 3), ImVec2(p.x + bw + 3, p.y + bh + 3), IM_COL32(0, 0, 0, (int)(170 * a)), 3.f);
        if (lag > f) dl->AddRectFilled(ImVec2(p.x + bw * f, p.y), ImVec2(p.x + bw * lag, p.y + bh), IM_COL32(255, 255, 255, (int)(190 * a)), 2.f);
        if (f > 0) dl->AddRectFilled(p, ImVec2(p.x + bw * f, p.y + bh), fill, 2.f);
        if (bi->second.shieldT > 0) dl->AddRect(ImVec2(p.x - 2, p.y - 2), ImVec2(p.x + bw + 2, p.y + bh + 2), IM_COL32(140, 220, 255, (int)(220 * a)), 3.f, 2.f, 0);
    }

void App::DrawCountdown(ImDrawList* dl) {
        if (countdownT <= 0) return;
        const float W = (float)rw, ui = settings.uiScale;
        int cs = (int)std::floor(countdownT * 100); char tb[32]; snprintf(tb, sizeof tb, "%d:%02d.%02d", cs / 6000, (cs / 100) % 60, cs % 100);
        std::string t = countdownLabel.empty() ? std::string(tb) : countdownLabel + "   " + tb;
        bool urgent = countdownT < 10, blink = urgent && std::fmod(animTime, 0.5) < 0.25;
        ImGui::PushFont(nullptr, ImGui::GetFontSize() * 2.0f); ImVec2 ts = ImGui::CalcTextSize(t.c_str());
        ImVec2 p(vx + (W - ts.x) * 0.5f, vy + (bossShown ? 70 : 24) * ui);
        dl->AddRectFilled(ImVec2(p.x - 14, p.y - 6), ImVec2(p.x + ts.x + 14, p.y + ts.y + 6), IM_COL32(0, 0, 0, 140), 6.f);
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), p, blink ? IM_COL32(255, 60, 50, 255) : urgent ? IM_COL32(255, 200, 190, 255) : IM_COL32(255, 255, 255, 240), t.c_str());
        ImGui::PopFont();
    }

void App::FightNow(int type) {   // play, standing in front of the first one placed in this world, and the fight starts
        const WorldObject* o = nullptr; for (const WorldObject& x : objects) if (x.kind == ObjKind::Enemy && x.enemyType == type) { o = &x; break; }
        if (!o) { Toast("Place one first: Tools > Objects > Add > Enemy, then pick its type"); return; }
        const EnemyType* t = enemies.find(type); double dist = std::max(8.0, (t ? t->size : 1) * 3.0), a = o->yaw * 3.14159265358979 / 180;
        V3 spot = o->pos + V3{ std::sin(a) * dist, 0.2, std::cos(a) * dist }; uint32_t id = o->id; V3 at = o->pos;
        StartPlay(); if (!playMode) return;
        player.feet = spot; player.vel = { 0, 0, 0 }; V3 dd = at - spot; player.yaw = std::atan2(dd.x, dd.z); player.pitch = 0; playSpawn = spot; playYaw = player.yaw;
        fightNowId = id;
    }

bool App::PartCombo(const char* id, const BossDef& d, std::string& v, bool weakOnly, const char* none) {
        bool ch = false;
        if (ImGui::BeginCombo(id, v.empty() ? (none[0] ? none : "(pick one)") : v.c_str())) {
            if (none[0] && ImGui::Selectable(none, v.empty())) { v.clear(); ch = true; }
            for (const BossPart& p : d.parts) if ((!weakOnly || p.role == PartRole::Weak) && ImGui::Selectable(p.name.c_str(), p.name == v)) { v = p.name; ch = true; }
            ImGui::EndCombo();
        }
        return ch;
    }

bool App::BossMoveEdit(BossMove& m, const BossDef& d, const EnemyType* t, PickOrder order) {
        bool ch = false; float ui = settings.uiScale; const std::string model = t ? t->model : std::string();
        Prop("Takes"); ch |= ImGui::SliderFloat("##mt", &m.time, 0.1f, 10, "%.1f s");
        switch (m.kind) {
        case BossMoveKind::Walk: case BossMoveKind::Chase: case BossMoveKind::Dash:
            Prop("Speed"); ch |= ImGui::SliderFloat("##msp", &m.speed, 0.2f, 20, "%.1f blocks/s"); break;
        case BossMoveKind::MoveTo:
            Prop("To (from where it starts)"); { float v[3] = { (float)m.offset.x, (float)m.offset.y, (float)m.offset.z }; if (ImGui::DragFloat3("##mof", v, 0.1f, -60, 60, "%.1f")) { m.offset = { v[0], v[1], v[2] }; ch = true; } }
            Prop("Speed"); ch |= ImGui::SliderFloat("##msp", &m.speed, 0.2f, 20, "%.1f blocks/s"); break;
        case BossMoveKind::Hover:
            Prop("This high"); ch |= ImGui::SliderFloat("##mh", &m.height, 0, 20, "%.1f blocks");
            Prop("Speed"); ch |= ImGui::SliderFloat("##msp", &m.speed, 0.2f, 20, "%.1f blocks/s"); break;
        case BossMoveKind::JumpAt: case BossMoveKind::Hop:
            Prop("Jump height"); ch |= ImGui::SliderFloat("##mh", &m.height, 0.2f, 12, "%.1f blocks");
            Prop("Speed"); ch |= ImGui::SliderFloat("##msp", &m.speed, 0.2f, 20, "%.1f blocks/s"); break;
        case BossMoveKind::Slam:
            Prop("Jump height"); ch |= ImGui::SliderFloat("##mh", &m.height, 0.2f, 12, "%.1f blocks");
            Prop("Shockwave reaches"); ch |= ImGui::SliderFloat("##msr", &m.slamRadius, 1, 30, "%.1f blocks");
            Prop("Shockwave hurts"); ch |= ImGui::DragFloat("##msd", &m.slamDamage, 0.2f, 0, 500, "%.0f");
            Prop("Screen shake"); ch |= ImGui::SliderFloat("##msh", &m.shake, 0, 1.5f, "%.2f"); break;
        case BossMoveKind::Roar:
            Prop("Screen shake"); ch |= ImGui::SliderFloat("##msh", &m.shake, 0, 1.5f, "%.2f"); break;
        case BossMoveKind::Spawn: {
            Prop("Enemy"); const EnemyType* st = enemies.find(m.spawnType);
            if (ImGui::BeginCombo("##mst", st ? st->name.c_str() : "(pick one)")) { for (const EnemyType& x : enemies.types) if ((!t || x.id != t->id) && ImGui::Selectable(x.name.c_str(), x.id == m.spawnType)) { m.spawnType = x.id; ch = true; } ImGui::EndCombo(); }
            Prop("How many"); ch |= ImGui::SliderInt("##msc", &m.spawnCount, 1, 6); break;
        }
        case BossMoveKind::OpenWeak: case BossMoveKind::CloseWeak:
            Prop("Weak point"); ch |= PartCombo("##mpt", d, m.part, true, "(all of them)"); break;
        case BossMoveKind::Shoot: {
            Prop("Pattern"); int pt = (int)m.pattern;
            if (ImGui::BeginCombo("##mpat", shotPatternName(m.pattern))) { for (int i = 0; i < (int)ShotPattern::COUNT; i++) if (ImGui::Selectable(shotPatternName((ShotPattern)i), i == pt)) { m.pattern = (ShotPattern)i; ch = true; } ImGui::EndCombo(); }
            Prop("Shots"); ch |= ImGui::SliderInt("##mcnt", &m.count, 1, 32);
            if (m.pattern == ShotPattern::Spread || m.pattern == ShotPattern::Homing || m.pattern == ShotPattern::Lob || m.pattern == ShotPattern::Aimed) { Prop("Fanned over"); ch |= ImGui::SliderFloat("##mspr", &m.spread, 0, 180, "%.0f degrees"); }
            if (m.pattern == ShotPattern::Rain) { Prop("Spread around you"); ch |= ImGui::SliderFloat("##mspr", &m.spread, 10, 120, "%.0f"); }
            Prop("Again every"); ch |= ImGui::SliderFloat("##mev", &m.every, 0, 5, m.every <= 0 ? "once" : "%.2f s");
            Prop("Speed"); ch |= ImGui::SliderFloat("##mss", &m.shotSpeed, 1, 60, "%.0f");
            Prop("Damage"); ch |= ImGui::DragFloat("##mdmg", &m.damage, 0.2f, 0, 500, "%.0f");
            Prop("Size"); ch |= ImGui::SliderFloat("##msz", &m.size, 0.08f, 2, "%.2f blocks");
            Prop("Colour"); ch |= ColorU32("##mcol", m.color);
            if (m.pattern == ShotPattern::Lob) { Prop("Gravity"); ch |= ImGui::SliderFloat("##mgr", &m.gravity, 2, 40, "%.0f"); }
            if (m.pattern == ShotPattern::Homing) { Prop("Turns toward you"); ch |= ImGui::SliderFloat("##mho", &m.homing, 0.2f, 10, "%.1f"); }
            if (m.pattern != ShotPattern::Rain) {
                Prop("From (right, up, ahead)"); float v[3] = { (float)m.from.x, (float)m.from.y, (float)m.from.z };
                if (ImGui::DragFloat3("##mfr", v, 0.05f, -20, 20, "%.2f")) { m.from = { v[0], v[1], v[2] }; ch = true; }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Where the shots leave it: blocks from its middle (right, up, ahead). It turns with it.");
            }
            break;
        }
        default: break;
        }
        Prop("Animation"); ch |= ClipField("##man", model, m.anim);
        Prop("Sound"); ch |= SoundEdit("##msnd", m.sound, false);
        if (order != PickOrder::InOrder) { Prop("How often"); ch |= ImGui::SliderFloat("##mw", &m.weight, 0, 10, "%.1f"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Picked at random: a move with 2 comes twice as often as one with 1. 0: never."); }
        if (order == PickOrder::ByDistance) { Prop("Only within"); ch |= ImGui::SliderFloat("##mrg", &m.range, 0, 60, m.range <= 0 ? "any distance" : "%.0f blocks"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Picked when you are this close (moves for your distance come first; \"any distance\" ones when none fits)."); }
        (void)ui;
        return ch;
    }

void App::BossesTab() {
        float ui = settings.uiScale; bool ch = false;
        auto typeName = [&](int id) { const EnemyType* t = enemies.find(id); return t ? t->name : "(type " + std::to_string(id) + " is gone)"; };
        float listW = 230 * ui;
        ImGui::BeginChild("bosslist", ImVec2(listW, 0), ImGuiChildFlags_Borders);
        for (BossDef& b : bosses.bosses) { ImGui::PushID(b.enemyType); std::string l = BossTitle(b) + "   (" + typeName(b.enemyType) + ")"; if (ImGui::Selectable(l.c_str(), b.enemyType == bossEd)) bossEd = b.enemyType; ImGui::PopID(); }
        if (bosses.bosses.empty()) Hint("No bosses yet.");
        ImGui::Separator();
        ImGui::TextDisabled("Make an enemy type a boss:");
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::BeginCombo("##mkboss", "pick an enemy type...")) {
            for (const EnemyType& t : enemies.types) if (!bosses.forType(t.id) && ImGui::Selectable(t.name.c_str())) {
                BossDef d = defaultBoss(t.id); d.health = std::max(300.f, t.health); bosses.bosses.push_back(d); bossEd = t.id; ch = true;
                if (EnemyType* et = enemies.find(t.id)) { et->respawn = EnemyRespawn::Never; SaveEnemies(); }
            }
            if (enemies.types.empty()) ImGui::TextDisabled("Make an enemy type first (Enemies tab)");
            ImGui::EndCombo();
        }
        if (ImGui::Button("+ Kraid-like example")) {   // a new enemy type and a boss on it, ready to place
            EnemyType t; t.name = "Kraid"; t.model = "@enemy-walker"; t.size = 4; t.health = 800; t.touchDamage = 20; t.knockback = 0; t.move = EnemyMove::Walk; t.respawn = EnemyRespawn::Never; t.color = 0x60C060; t.sight = 30;
            int id = enemies.add(t); SaveEnemies(); bosses.bosses.push_back(kraidExample(id)); bossEd = id; ch = true;
            Toast("Made the enemy type \"Kraid\" and its boss fight. Place it: Tools > Objects > Add > Enemy");
        }
        ImGui::EndChild(); ImGui::SameLine();
        BossDef* dp = bosses.forType(bossEd);
        if (!dp && !bosses.bosses.empty()) { bossEd = bosses.bosses[0].enemyType; dp = bosses.forType(bossEd); }
        ImGui::BeginChild("bossprops", ImVec2(0, 0), ImGuiChildFlags_Borders);
        if (!dp) {
            Hint("A boss is an enemy type with a health bar, weak points and armour, phases, moves, an arena that seals its doors, its own music and a big death.");
            Hint("Make one: pick an enemy type on the left (Kraid, Ridley, Mother Brain: make the enemy type in the Enemies tab first, with its model and size), or start from the Kraid-like example.");
            ImGui::EndChild(); if (ch) SaveBosses(); return;
        }
        BossDef& d = *dp; const EnemyType* t = enemies.find(d.enemyType);
        if (ImGui::Button("Fight it now (F5 back)")) FightNow(d.enemyType);
        ImGui::SameLine(); if (ImGui::Button("Edit the enemy type...")) { enemyEd = d.enemyType; selectEnemiesTab = true; }
        ImGui::SameLine(); if (ImGui::Button("Not a boss any more")) { bosses.bosses.erase(std::remove_if(bosses.bosses.begin(), bosses.bosses.end(), [&](const BossDef& b) { return b.enemyType == bossEd; }), bosses.bosses.end()); SaveBosses(); ImGui::EndChild(); return; }
        ImGui::SeparatorText("Boss");
        Prop("Enemy type"); ImGui::TextUnformatted(typeName(d.enemyType).c_str());
        Prop("Name on the bar"); ch |= ImGui::InputTextWithHint("##btitle", t ? t->name.c_str() : "Boss", &d.title);
        Prop("Health"); ch |= ImGui::DragFloat("##bhp", &d.health, 1, 1, 100000, "%.0f");
        Prop("Bar colour"); ch |= ColorU32("##bcol", d.barColor);
        Prop("Shots on its body hurt"); ch |= ImGui::Checkbox("##bbody", &d.bodyHurts);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Off: only its weak points can hurt it (everything else glances off).\nThe enemy type's weaknesses still count (e.g. only missiles).");

        ImGui::SeparatorText("The fight");
        Prop("Arena (a zone)"); ch |= ObjectPick("##barena", d.arena, "zone", true);
        Hint(d.arena.empty() ? "No arena: the fight starts when it sees you (or you shoot it)." : "Walking into this zone starts the fight.");
        if (!d.arena.empty()) { Prop("Doors seal"); ch |= ImGui::Checkbox("##bseal", &d.sealDoors); if (ImGui::IsItemHovered()) ImGui::SetTooltip("The doors in and around the arena close and lock until it is defeated."); }
        Prop("Intro (roars, can't be hurt)"); ch |= ImGui::SliderFloat("##bintro", &d.introTime, 0, 6, "%.1f s");
        Prop("Intro animation"); ch |= ClipField("##bian", t ? t->model : "", d.introAnim);
        Prop("Roar"); ch |= SoundEdit("##broar", d.roar, false);
        Prop("Music"); ch |= MusicEdit("##bmus", d.music);
        Hint("The music starts with the fight and fades out when it is defeated.");
        Prop("Explodes for"); ch |= ImGui::SliderFloat("##bdie", &d.deathTime, 0.2f, 8, "%.1f s");
        Prop("Flag when defeated"); ch |= ImGui::InputTextWithHint("##bflag", (BossTitle(d) + " defeated").c_str(), &d.flag);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Event cards can check this flag (\"only if a flag is on\"): statues, doors, the escape.\nEvent cards can also use \"when an enemy is defeated\".");

        ImGui::SeparatorText("Weak points and armour");
        Hint("Parts of it that take hits differently. A weak point: more damage (only while open, if it opens and closes). Armour: shots bounce off. Breakable armour: takes hits until it breaks off.");
        const MeshModel* mm = nullptr; if (t) { auto mi = meshModels.find(t->model); if (mi != meshModels.end()) mm = &mi->second; }
        { int drop = -1;
          for (int i = 0; i < (int)d.parts.size(); i++) {
              BossPart& p = d.parts[i]; ImGui::PushID(3000 + i);
              std::string hdr = p.name + "  (" + partRoleName(p.role) + ")###part";
              bool open = ImGui::TreeNodeEx(hdr.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth);
              ImGui::SameLine(ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX() - ImGui::GetFrameHeight()); if (ImGui::SmallButton("x")) drop = i;
              if (open) {
                  Prop("Name"); ch |= ImGui::InputText("##pn", &p.name);
                  Prop("It is"); int r = (int)p.role;
                  if (ImGui::BeginCombo("##pr", partRoleName(p.role))) { for (int k = 0; k < (int)PartRole::COUNT; k++) if (ImGui::Selectable(partRoleName((PartRole)k), k == r)) { p.role = (PartRole)k; ch = true; } ImGui::EndCombo(); }
                  Prop("Where");
                  if (ImGui::BeginCombo("##pm", p.modelPart.empty() ? "a box on its body" : p.modelPart.c_str())) {
                      if (ImGui::Selectable("a box on its body", p.modelPart.empty())) { p.modelPart.clear(); ch = true; }
                      if (mm) for (const MeshPart& q : mm->parts) if (ImGui::Selectable(q.name.c_str(), q.name == p.modelPart)) { p.modelPart = q.name; ch = true; }
                      if (!mm || mm->parts.empty()) ImGui::TextDisabled("(its model has no moving parts: use a box)");
                      ImGui::EndCombo();
                  }
                  if (ImGui::IsItemHovered()) ImGui::SetTooltip("A moving part of its imported model (it follows the animation: a mouth that opens, an eye),\nor a box on its body.");
                  if (p.modelPart.empty()) {
                      auto range = [&](const char* label, const char* id, double& lo, double& hi) {
                          Prop(label); float v[2] = { (float)lo * 100, (float)hi * 100 };
                          if (ImGui::DragFloat2(id, v, 0.5f, 0, 100, "%.0f%%")) { lo = std::clamp(std::min(v[0], v[1]), 0.f, 100.f) / 100; hi = std::clamp(std::max(v[0], v[1]), 0.f, 100.f) / 100; ch = true; }
                      };
                      range("Left .. right", "##bx", p.box.lo.x, p.box.hi.x);
                      range("Bottom .. top", "##by", p.box.lo.y, p.box.hi.y);
                      range("Back .. front", "##bz", p.box.lo.z, p.box.hi.z);
                  }
                  if (p.role == PartRole::Weak) {
                      Prop("Damage"); ch |= ImGui::SliderFloat("##pd", &p.damage, 0.5f, 10, "x %.1f");
                      Prop("Open from the start"); ch |= ImGui::Checkbox("##po", &p.startsOpen);
                      if (ImGui::IsItemHovered()) ImGui::SetTooltip("Off: it can only be hit after an \"Open weak point\" move (and until a \"Close weak point\" one).");
                  }
                  if (p.role == PartRole::Breakable) { Prop("Its own health"); ch |= ImGui::DragFloat("##ph", &p.health, 0.5f, 1, 10000, "%.0f"); Hint("A phase can start when it breaks."); }
                  ImGui::TreePop();
              }
              ImGui::PopID();
          }
          if (drop >= 0) { d.parts.erase(d.parts.begin() + drop); ch = true; }
          if (ImGui::SmallButton("+ Weak point")) { BossPart p; p.name = "Weak point " + std::to_string(d.parts.size() + 1); d.parts.push_back(p); ch = true; }
          ImGui::SameLine(); if (ImGui::SmallButton("+ Armour")) { BossPart p; p.name = "Armour " + std::to_string(d.parts.size() + 1); p.role = PartRole::Armour; p.box = { { 0, 0.2, 0.8 }, { 1, 0.8, 1 } }; d.parts.push_back(p); ch = true; }
          ImGui::SameLine(); if (ImGui::SmallButton("+ Breakable armour")) { BossPart p; p.name = "Plate " + std::to_string(d.parts.size() + 1); p.role = PartRole::Breakable; p.health = 80; p.box = { { 0.2, 0.3, 0.8 }, { 0.8, 0.7, 1 } }; d.parts.push_back(p); ch = true; } }

        ImGui::SeparatorText("Phases");
        Hint("The fight in parts. The first phase starts with the fight; each later one starts when its moment comes (health low, a part broken, time, a flag), and it plays its own moves.");
        if (d.phases.empty()) { BossPhase p; d.phases.push_back(p); ch = true; }
        bossPhaseEd = std::clamp(bossPhaseEd, 0, (int)d.phases.size() - 1);
        if (ImGui::BeginTabBar("phases", ImGuiTabBarFlags_FittingPolicyScroll)) {
            for (int i = 0; i < (int)d.phases.size(); i++) {
                std::string l = std::to_string(i + 1) + ". " + d.phases[i].name + "###ph" + std::to_string(i);
                if (ImGui::BeginTabItem(l.c_str())) { bossPhaseEd = i; ImGui::EndTabItem(); }
            }
            if (ImGui::TabItemButton("+", ImGuiTabItemFlags_Trailing)) {
                BossPhase p = d.phases.back(); p.name = "Phase " + std::to_string(d.phases.size() + 1); p.start = PhaseStart::HealthBelow;
                p.value = std::max(5.f, (d.phases.size() == 1 ? 100.f : d.phases.back().value) * 0.5f); p.speed = std::min(3.f, p.speed * 1.25f);
                d.phases.push_back(p); bossPhaseEd = (int)d.phases.size() - 1; ch = true;
            }
            ImGui::EndTabBar();
        }
        BossPhase& ph = d.phases[bossPhaseEd]; ImGui::PushID(5000 + bossPhaseEd);
        Prop("Name"); ch |= ImGui::InputText("##phn", &ph.name);
        if (bossPhaseEd == 0) Hint("Starts with the fight.");
        else {
            Prop("Starts when"); int st = (int)ph.start;
            if (ImGui::BeginCombo("##phs", phaseStartName(ph.start))) { for (int k = 0; k < (int)PhaseStart::COUNT; k++) if (ImGui::Selectable(phaseStartName((PhaseStart)k), k == st)) { ph.start = (PhaseStart)k; ch = true; } ImGui::EndCombo(); }
            if (ph.start == PhaseStart::HealthBelow) { Prop("  health below"); ch |= ImGui::SliderFloat("##phv", &ph.value, 1, 100, "%.0f%%"); }
            if (ph.start == PhaseStart::AfterTime) { Prop("  seconds"); ch |= ImGui::DragFloat("##phv", &ph.value, 0.5f, 0, 3600, "%.0f s"); }
            if (ph.start == PhaseStart::PartBroken) { Prop("  part"); ch |= PartCombo("##phw", d, ph.what, false, ""); }
            if (ph.start == PhaseStart::Flag) { Prop("  flag"); ch |= ImGui::InputTextWithHint("##phw", "Statue raised", &ph.what); }
        }
        Prop("Moves are picked"); int po = (int)ph.order;
        if (ImGui::BeginCombo("##pho", pickOrderName(ph.order))) { for (int k = 0; k < (int)PickOrder::COUNT; k++) if (ImGui::Selectable(pickOrderName((PickOrder)k), k == po)) { ph.order = (PickOrder)k; ch = true; } ImGui::EndCombo(); }
        Prop("Speed"); ch |= ImGui::SliderFloat("##phsp", &ph.speed, 0.25f, 4, "x %.2f");
        Prop("Glows"); ch |= ColorU32("##phtc", ph.tint);
        Prop("  how much"); ch |= ImGui::SliderFloat("##phta", &ph.tintAmount, 0, 1, ph.tintAmount <= 0 ? "no" : "%.2f");
        Prop("Music"); { const char* mm2[] = { "keep playing", "change to" }; ch |= ImGui::Combo("##phm", &ph.musicMode, mm2, 2); }
        if (ph.musicMode == 1) { Prop("  this"); ch |= MusicEdit("##phmus", ph.music); }
        if (bossPhaseEd > 0) { if (ImGui::SmallButton("Remove this phase")) { d.phases.erase(d.phases.begin() + bossPhaseEd); bossPhaseEd = 0; ImGui::PopID(); ImGui::EndChild(); SaveBosses(); return; } }
        ImGui::SeparatorText("Moves");
        { int drop = -1, up = -1;
          for (int i = 0; i < (int)ph.moves.size(); i++) {
              BossMove& m = ph.moves[i]; ImGui::PushID(6000 + i);
              char hdr[160]; snprintf(hdr, sizeof hdr, "%d. %s  (%.1f s)%s###mv", i + 1, bossMoveName(m.kind), m.time, m.kind == BossMoveKind::Shoot ? (std::string("  ") + shotPatternName(m.pattern)).c_str() : "");
              bool open = ImGui::TreeNodeEx(hdr, ImGuiTreeNodeFlags_SpanAvailWidth);
              float bw = ImGui::GetFrameHeight();
              ImGui::SameLine(ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX() - bw * 2 - ImGui::GetStyle().ItemSpacing.x);
              ImGui::BeginDisabled(i == 0); if (ImGui::ArrowButton("##up", ImGuiDir_Up)) up = i; ImGui::EndDisabled();
              ImGui::SameLine(); if (ImGui::Button("x", ImVec2(bw, 0))) drop = i;
              if (open) {
                  Prop("Move"); int k = (int)m.kind;
                  if (ImGui::BeginCombo("##mk", bossMoveName(m.kind))) { for (int j = 0; j < (int)BossMoveKind::COUNT; j++) if (ImGui::Selectable(bossMoveName((BossMoveKind)j), j == k)) { m.kind = (BossMoveKind)j; ch = true; } ImGui::EndCombo(); }
                  ch |= BossMoveEdit(m, d, t, ph.order);
                  ImGui::TreePop();
              }
              ImGui::PopID();
          }
          if (drop >= 0) { ph.moves.erase(ph.moves.begin() + drop); ch = true; }
          if (up > 0) { std::swap(ph.moves[up], ph.moves[up - 1]); ch = true; }
          ImGui::SetNextItemWidth(220 * ui);
          if (ImGui::BeginCombo("##addmove", "+ Add a move...")) {
              for (int j = 0; j < (int)BossMoveKind::COUNT; j++) if (ImGui::Selectable(bossMoveName((BossMoveKind)j))) {
                  BossMove m; m.kind = (BossMoveKind)j;
                  if (m.kind == BossMoveKind::Shoot) { m.pattern = ShotPattern::Spread; m.count = 3; }
                  if (m.kind == BossMoveKind::Roar) m.shake = 0.3f;
                  if (m.kind == BossMoveKind::Slam) { m.height = 2.5f; m.time = 1.6f; m.shake = 0.5f; }
                  if (m.kind == BossMoveKind::Spawn && !enemies.types.empty()) m.spawnType = enemies.types[0].id;
                  ph.moves.push_back(m); ch = true;
              }
              ImGui::EndCombo();
          }
          if (ph.moves.empty()) Hint("No moves: it just stands there. Add some: walking, shooting, jumping at you, slams, a shield, opening its weak point...");
        }
        ImGui::PopID();
        ImGui::SeparatorText("With event cards");
        Hint("Event cards can react to the fight: \"a boss fight starts\", \"a boss reaches phase\", \"an enemy is defeated\". And do things: \"start the boss fight of\", \"shake the screen\", \"start a countdown\" (an escape: when it runs out, kill the player), \"play music\".");
        ImGui::EndChild();
        if (ch) SaveBosses();
    }

void App::RenderEnemyView() {   // the picked type's model, turning
        if (enemyViewModel.empty() || enemyViewWant.x < 16 || enemyViewWant.y < 16) return;
        RenderModelSpin(enemyView, enemyViewDSV, evDW, evDH, (int)enemyViewWant.x, (int)enemyViewWant.y, enemyViewModel, 0.18f, 0.20f, 0.24f, 1.f);
        enemyViewModel.clear();
    }

std::vector<std::string> App::WeaponNames() {   // what can hurt an enemy, for its weaknesses
        std::vector<std::string> v = { "Any beam", "Missile", "Charged", "Bomb", "Power Bomb" };
        for (const Beam& b : weapons.beams) if (std::find(v.begin(), v.end(), b.name) == v.end()) v.push_back(b.name);
        for (const MissileType& m : weapons.missileTypes) if (std::find(v.begin(), v.end(), m.name) == v.end()) v.push_back(m.name);
        return v;
    }

bool App::ClipField(const char* id, const std::string& model, std::string& v) {   // an animation of the model (or a name to type)
        auto mi = meshModels.find(model);
        if (mi == meshModels.end() || mi->second.clips.empty()) return ImGui::InputText(id, &v);
        bool ch = false; std::string shown = v.empty() ? "(none)" : v; if (!v.empty() && mi->second.findClip(v) < 0) shown += "  (not in the model)";
        if (ImGui::BeginCombo(id, shown.c_str())) {
            if (ImGui::Selectable("(none)", v.empty())) { v.clear(); ch = true; }
            for (auto& c : mi->second.clips) if (ImGui::Selectable(c.name.c_str(), c.name == v)) { v = c.name; ch = true; }
            ImGui::EndCombo();
        }
        return ch;
    }

bool App::SoundFileField(const char* id, std::string& file) {
        SoundUse u; u.file = file; bool ch = SoundEdit(id, u, false); if (ch) file = u.file; return ch;
    }

void App::DropSound(const EnemyDropRt& d, SoundSet PlayerSounds::* fallback) {   // the drop's own pickup sound, or the game's
        const DropLook* lk = enemies.drop(d.what);
        if (lk && !lk->sound.empty()) PlaySoundIn(SND_WORLD, lk->sound, 1); else GameSnd(fallback, SND_WORLD);
    }

std::vector<std::string> App::DropKinds() const {   // Energy, the counters, and anything enemies drop
        std::vector<std::string> v{ "Energy" };
        auto add = [&](const std::string& w) { if (!w.empty() && std::find(v.begin(), v.end(), w) == v.end()) v.push_back(w); };
        add(weapons.missileCounter); add(items.powerBombCounter);
        for (const EnemyType& t : enemies.types) for (const EnemyDrop& d : t.drops) add(d.what);
        for (const DropLook& d : enemies.drops) add(d.what);
        return v;
    }

void App::DropLooksUI(bool& ch) {
        ImGui::TextWrapped("How the drops look - what enemies leave when they die. A kind without its own look uses the placeholder.");
        for (const std::string& kind : DropKinds()) {
            ImGui::PushID(kind.c_str());
            DropLook* lk = nullptr; for (DropLook& d : enemies.drops) if (d.what == kind) lk = &d;
            bool open = ImGui::CollapsingHeader((kind + (lk ? "" : "   (placeholder)")).c_str());
            if (open) {
                if (!lk) { if (ImGui::Button("Give it its own look")) { DropLook d; d.what = kind; if (kind == "Energy") d.lightColor = 0xFFC060; else d.lightColor = 0xFF6040; enemies.drops.push_back(d); ch = true; } ImGui::PopID(); continue; }
                auto modelCombo = [&](const char* id, std::string& m, const char* none) {
                    if (ImGui::BeginCombo(id, m.empty() ? none : m.c_str())) {
                        if (ImGui::Selectable(none, m.empty())) { m.clear(); ch = true; }
                        for (const std::string& n : PartModels()) if (ImGui::Selectable(n.c_str(), m == n)) { m = n; ch = true; }
                        ImGui::EndCombo();
                    }
                };
                Prop("Model"); modelCombo("##dm", lk->model, "(the placeholder)");
                Prop("Size"); ch |= ImGui::SliderFloat("##ds", &lk->scale, 0.05f, 3, "%.2f");
                Prop("Bigger one from"); ch |= ImGui::DragInt("##dbf", &lk->bigFrom, 1, 0, 10000, lk->bigFrom <= 0 ? "never" : "%d on");
                if (lk->bigFrom > 0) { Prop("... its model"); modelCombo("##dbm", lk->bigModel, "(none)"); Prop("... its size"); ch |= ImGui::SliderFloat("##dbs", &lk->bigScale, 0.05f, 3, "%.2f"); }
                Prop("Spins"); ch |= ImGui::SliderFloat("##dsp", &lk->spin, -720, 720, "%.0f deg/s");
                Prop("Bobs"); ch |= ImGui::SliderFloat("##dbo", &lk->bob, 0, 0.5f, "%.2f blocks");
                Prop("Light"); ch |= ImGui::SliderFloat("##dl", &lk->light, 0, 8, lk->light <= 0 ? "none" : "%.1f blocks");
                if (lk->light > 0) {
                    float c[3] = { ((lk->lightColor >> 16) & 255) / 255.f, ((lk->lightColor >> 8) & 255) / 255.f, (lk->lightColor & 255) / 255.f };
                    Prop("... colour"); if (ImGui::ColorEdit3("##dlc", c, ImGuiColorEditFlags_NoInputs)) { lk->lightColor = ((uint32_t)std::lround(c[0] * 255) << 16) | ((uint32_t)std::lround(c[1] * 255) << 8) | (uint32_t)std::lround(c[2] * 255); ch = true; }
                    Prop("... brightness"); ch |= ImGui::SliderFloat("##dlp", &lk->lightPower, 0, 4, "%.2f");
                }
                Prop("Pickup sound"); ch |= SoundEdit("dsnd", lk->sound, true);
                Prop("Stays for"); ch |= ImGui::SliderFloat("##dlife", &lk->life, 1, 60, "%.0f s");
                Prop("Blinks the last"); ch |= ImGui::SliderFloat("##dbl", &lk->blinkAt, 0, 10, "%.1f s");
                Hint("Its material (glow, emission, fake shine): Assets > the model. No pickup sound: the game's (Sounds tab > Pickups).");
                if (ImGui::SmallButton("Back to the placeholder")) { enemies.drops.erase(enemies.drops.begin() + (lk - enemies.drops.data())); ch = true; }
            }
            ImGui::PopID();
        }
    }

void App::EnemiesTab() {
        float ui = settings.uiScale; bool ch = false;
        if (enemies.types.empty()) {
            Hint("Enemy types: made once here, placed in the world as Enemy objects (Tools > Objects > Add > Enemy).");
            if (ImGui::Button("Start with the placeholder enemies")) { enemies = defaultEnemies(); SaveEnemies(); }
            ImGui::SameLine(); if (ImGui::Button("Start with one")) { EnemyType t; t.name = "Enemy"; enemyEd = enemies.add(t); SaveEnemies(); }
            return;
        }
        if (!enemies.find(enemyEd)) enemyEd = enemies.types[0].id;
        float listW = 230 * ui, sp = ImGui::GetStyle().ItemSpacing.x;
        ImGui::BeginChild("enemylist", ImVec2(listW, 0), ImGuiChildFlags_Borders);
        for (const EnemyType& t : enemies.types) { ImGui::PushID(t.id); std::string l = t.name + "   (" + std::to_string(EnemyUses(t.id)) + ")"; if (ImGui::Selectable(l.c_str(), t.id == enemyEd && !enemyDropsPage)) { enemyEd = t.id; enemyDropsPage = false; } ImGui::PopID(); }
        ImGui::Separator();
        if (ImGui::Button("+ New")) { EnemyType t; t.name = "Enemy " + std::to_string(enemies.types.size() + 1); enemyEd = enemies.add(t); ch = true; }
        ImGui::SameLine(); if (ImGui::Button("Duplicate")) { EnemyType c = *enemies.find(enemyEd); c.id = 0; c.name += " copy"; enemyEd = enemies.add(c); ch = true; }
        int uses = EnemyUses(enemyEd);
        ImGui::BeginDisabled(uses > 0); ImGui::SameLine(); if (ImGui::Button("Delete")) { enemies.types.erase(std::remove_if(enemies.types.begin(), enemies.types.end(), [&](const EnemyType& t) { return t.id == enemyEd; }), enemies.types.end()); ch = true; } ImGui::EndDisabled();
        if (uses > 0 && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("%d placed enem%s use%s it", uses, uses == 1 ? "y" : "ies", uses == 1 ? "s" : "");
        ImGui::Spacing(); if (ImGui::SmallButton("Add the placeholder enemies")) { for (EnemyType t : defaultEnemies().types) { t.id = 0; enemies.add(t); } ch = true; }
        ImGui::Separator(); if (ImGui::Selectable("Drops: how they look", enemyDropsPage)) enemyDropsPage = true;
        ImGui::EndChild(); ImGui::SameLine();
        if (enemyDropsPage) { ImGui::BeginChild("droplooks", ImVec2(0, 0), ImGuiChildFlags_Borders); DropLooksUI(ch); ImGui::EndChild(); if (ch) SaveEnemies(); return; }
        EnemyType* tp = enemies.find(enemyEd);
        if (!tp) { if (ch) SaveEnemies(); return; }
        EnemyType& t = *tp;
        float viewW = 300 * ui;
        ImGui::BeginChild("enemyview", ImVec2(viewW, 0), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
        {
            ImVec2 sz(viewW, viewW); enemyViewWant = sz; enemyViewModel = t.model;
            if (enemyView.srv && evDW == (int)sz.x && evDH == (int)sz.y) ImGui::Image((ImTextureID)(intptr_t)enemyView.srv.Get(), sz); else ImGui::Dummy(sz);
            ImGui::TextDisabled("ID %d, placed %d time%s", t.id, uses, uses == 1 ? "" : "s");
            Hint("Place it: Tools > Objects > Add > Enemy, then pick this type in its inspector.");
        }
        ImGui::EndChild(); ImGui::SameLine();
        ImGui::BeginChild("enemyprops", ImVec2(0, 0), ImGuiChildFlags_Borders);
        ImGui::SeparatorText("Enemy");
        Prop("Name"); ch |= ImGui::InputText("##ename", &t.name);
        Prop("Model");
        if (ImGui::BeginCombo("##emodel", t.model.c_str())) {
            for (const char* b : { "@enemy-crawler", "@enemy-hopper", "@enemy-flyer", "@enemy-walker", "@enemy-skree", "@enemy-turret" }) if (ImGui::Selectable(b, t.model == b)) { t.model = b; ch = true; }
            ImGui::Separator();
            for (auto& kv : meshModels) if (!IsBuiltin(kv.first) && ImGui::Selectable(kv.first.c_str(), t.model == kv.first)) { t.model = kv.first; ch = true; }
            for (auto& kv : models.models) if (ImGui::Selectable(kv.first.c_str(), t.model == kv.first)) { t.model = kv.first; ch = true; }
            ImGui::EndCombo();
        }
        { std::string f; if (AcceptAsset(AssetType::Model, f)) { t.model = f; ch = true; } }
        Prop("Size (blocks)"); ch |= ImGui::SliderFloat("##esize", &t.size, 0.2f, 8, "%.2f");
        Prop("Colour"); ch |= ColorU32("##ecol", t.color);
        ImGui::SeparatorText("Health and harm");
        Prop("Health"); ch |= ImGui::DragFloat("##ehp", &t.health, 0.5f, 1, 5000, "%.0f");
        Prop("Hurts when touched"); ch |= ImGui::DragFloat("##etd", &t.touchDamage, 0.2f, 0, 500, "%.0f");
        Prop("Knocked back"); ch |= ImGui::SliderFloat("##ekb", &t.knockback, 0, 15, "%.1f");
        Prop("Can be locked onto"); ch |= ImGui::Checkbox("##elock", &t.lockable);
        { Prop("Grapple Beam"); const char* gm[] = { "Pulled to you (and stunned)", "Pulls you to it (heavy)", "Nothing (it slips off)" }; ImGui::SetNextItemWidth(-1); ch |= ImGui::Combo("##egrap", &t.grapple, gm, 3); }
        Prop("Shows on the radar"); ch |= ImGui::Checkbox("##eradar", &t.onRadar);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("A dot on the HUD's radar when it is near.\nOff: sneaky enemies, or tiny critters that would clutter it.");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Lock-on (right mouse) can pick it.\nOff: for tiny or harmless things you should not keep locking onto.");
        ImGui::SeparatorText("What hurts it");
        Prop("Only its weaknesses"); ch |= ImGui::Checkbox("##eonly", &t.onlyWeak);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("On: everything else just bounces off (grey sparks).\nOff: everything hurts it, its weaknesses more.");
        { std::vector<std::string> wn = WeaponNames(); int drop = -1;
          for (int i = 0; i < (int)t.weak.size(); i++) {
              ImGui::PushID(i); EnemyWeak& w = t.weak[i];
              ImGui::SetNextItemWidth(150 * ui); if (ImGui::BeginCombo("##wb", w.by.c_str())) { for (auto& n : wn) if (ImGui::Selectable(n.c_str(), n == w.by)) { w.by = n; ch = true; } ImGui::EndCombo(); }
              ImGui::SameLine(); ImGui::SetNextItemWidth(90 * ui); ch |= ImGui::DragFloat("##wt", &w.times, 0.05f, 0, 20, "x %.2f");
              ImGui::SameLine(); if (ImGui::SmallButton("x")) drop = i;
              ImGui::PopID();
          }
          if (drop >= 0) { t.weak.erase(t.weak.begin() + drop); ch = true; }
          if (ImGui::SmallButton("+ Weakness")) { t.weak.push_back({ "Missile", 2 }); ch = true; } }
        ImGui::SeparatorText("How it moves");
        int mv = (int)t.move; Prop("Moves");
        if (ImGui::BeginCombo("##emove", enemyMoveName(t.move))) { for (int i = 0; i < (int)EnemyMove::COUNT; i++) if (ImGui::Selectable(enemyMoveName((EnemyMove)i), i == mv)) { t.move = (EnemyMove)i; ch = true; } ImGui::EndCombo(); }
        if (t.move != EnemyMove::Still) { Prop(t.move == EnemyMove::Crawl ? "Speed (along blocks)" : "Speed"); ch |= ImGui::SliderFloat("##esp", &t.speed, 0.2f, 15, "%.1f"); }
        if (t.move == EnemyMove::Walk || t.move == EnemyMove::Fly || t.move == EnemyMove::Hop) { Prop("Goes after you"); ch |= ImGui::Checkbox("##ech", &t.chases); if (t.chases && t.move != EnemyMove::Hop) { Prop("  that fast"); ch |= ImGui::SliderFloat("##ecs", &t.chaseSpeed, 0.2f, 20, "%.1f"); } }
        if (t.move != EnemyMove::Crawl && t.move != EnemyMove::Drop) { Prop("Sees you from"); ch |= ImGui::SliderFloat("##esight", &t.sight, 2, 60, "%.0f blocks"); }
        if (t.move == EnemyMove::Hop) { Prop("Hop height"); ch |= ImGui::SliderFloat("##ehh", &t.hopHeight, 0.2f, 6, "%.1f"); Prop("Hops every"); ch |= ImGui::SliderFloat("##ehe", &t.hopEvery, 0.2f, 6, "%.1f s"); }
        if (t.move == EnemyMove::Fly) { Prop("Flies this high"); ch |= ImGui::SliderFloat("##ehv", &t.hover, 0, 12, "%.1f blocks"); Prop("Wanders"); ch |= ImGui::SliderFloat("##erm", &t.roam, 0, 20, "%.1f blocks"); }
        if (t.move == EnemyMove::Drop) { Prop("Drops when you are within"); ch |= ImGui::SliderFloat("##edr", &t.dropReach, 0.5f, 10, "%.1f blocks"); Prop("Shrapnel when it bursts"); ch |= ImGui::SliderInt("##esh", &t.shrapnel, 0, 16); }
        const char* moveHint[] = { "Stays where it is and turns toward you.", "Walks back and forth, turning at walls and edges; once it sees you it comes for you (and stops at edges).",
            "Crawls along the blocks it is on: over the top, down the sides, around the bottom, up walls (like a Zoomer).", "Floats around where it was put; once it sees you it flies at you.",
            "Hops about; once it sees you it hops toward you.", "Hangs from the ceiling above where it was put. When you walk under it, it drops, digs into the floor and bursts into shrapnel (like a Skree)." };
        Hint(moveHint[std::clamp((int)t.move, 0, 5)]);
        ImGui::SeparatorText("Shooting");
        Prop("Shoots"); ch |= ImGui::Checkbox("##eshoot", &t.shoots);
        if (t.shoots) {
            Prop("Every"); ch |= ImGui::SliderFloat("##esev", &t.shootEvery, 0.2f, 10, "%.1f s");
            Prop("Shot damage"); ch |= ImGui::DragFloat("##esd", &t.shotDamage, 0.2f, 0, 500, "%.0f");
            Prop("Shot speed"); ch |= ImGui::SliderFloat("##esspd", &t.shotSpeed, 2, 60, "%.0f");
            Prop("Reaches"); ch |= ImGui::SliderFloat("##esr", &t.shotRange, 4, 100, "%.0f blocks");
            Prop("Shot colour"); ch |= ColorU32("##esc", t.shotColor);
        }
        ImGui::SeparatorText("When it is defeated");
        int de = (int)t.death; Prop("It");
        if (ImGui::BeginCombo("##edeath", enemyDeathName(t.death))) { for (int i = 0; i < (int)EnemyDeath::COUNT; i++) if (ImGui::Selectable(enemyDeathName((EnemyDeath)i), i == de)) { t.death = (EnemyDeath)i; ch = true; } ImGui::EndCombo(); }
        { int drop = -1; std::vector<std::string> what = { "Energy" }; if (!weapons.missileCounter.empty()) what.push_back(weapons.missileCounter); if (!items.powerBombCounter.empty()) what.push_back(items.powerBombCounter);
          for (int i = 0; i < (int)t.drops.size(); i++) {
              ImGui::PushID(100 + i); EnemyDrop& d = t.drops[i];
              ImGui::SetNextItemWidth(120 * ui); if (ImGui::BeginCombo("##dw", d.what.c_str())) { for (auto& n : what) if (ImGui::Selectable(n.c_str(), n == d.what)) { d.what = n; ch = true; } ImGui::EndCombo(); }
              ImGui::SameLine(); ImGui::SetNextItemWidth(70 * ui); ch |= ImGui::DragInt("##da", &d.amount, 0.2f, 1, 999, "+%d");
              ImGui::SameLine(); ImGui::SetNextItemWidth(90 * ui); float pc = d.chance * 100; if (ImGui::SliderFloat("##dc", &pc, 0, 100, "%.0f%%")) { d.chance = pc / 100; ch = true; }
              ImGui::SameLine(); if (ImGui::SmallButton("x")) drop = i;
              ImGui::PopID();
          }
          if (drop >= 0) { t.drops.erase(t.drops.begin() + drop); ch = true; }
          if (ImGui::SmallButton("+ Something it drops")) { t.drops.push_back({ "Energy", 10, 0.3f }); ch = true; } }
        int rs = (int)t.respawn; Prop("Comes back");
        if (ImGui::BeginCombo("##eresp", enemyRespawnName(t.respawn))) { for (int i = 0; i < (int)EnemyRespawn::COUNT; i++) if (ImGui::Selectable(enemyRespawnName((EnemyRespawn)i), i == rs)) { t.respawn = (EnemyRespawn)i; ch = true; } ImGui::EndCombo(); }
        if (t.respawn == EnemyRespawn::After) { Prop("  after"); ch |= ImGui::SliderFloat("##erst", &t.respawnTime, 1, 600, "%.0f s"); }
        ImGui::SeparatorText("Animations (an imported model's clips)");
        Prop("Standing"); ch |= ClipField("##aid", t.model, t.animIdle);
        Prop("Moving"); ch |= ClipField("##amv", t.model, t.animMove);
        Prop("Attacking"); ch |= ClipField("##aat", t.model, t.animAttack);
        Prop("Hurt"); ch |= ClipField("##ahu", t.model, t.animHurt);
        Prop("Dying"); ch |= ClipField("##adi", t.model, t.animDie);
        ImGui::SeparatorText("Sounds");
        Prop("Notices you"); ch |= SoundFileField("esn", t.sndNotice);
        Prop("Attacks"); ch |= SoundFileField("esa", t.sndAttack);
        Prop("Is hurt"); ch |= SoundFileField("esh", t.sndHurt);
        Prop("Dies"); ch |= SoundFileField("esd", t.sndDie);
        ImGui::SeparatorText("Scan");
        Prop("Scan entry");
        { const ScanDef* d = scanLib.find(t.scanId); std::string shown = d ? "#" + std::to_string(d->id) + "  " + d->name : "(none)";
          if (ImGui::BeginCombo("##escan", shown.c_str())) {
              if (ImGui::Selectable("(none)", t.scanId == 0)) { t.scanId = 0; ch = true; }
              if (ImGui::Selectable("+ New entry")) { ScanDef n; n.name = t.name; n.category = "Creatures"; t.scanId = scanLib.add(n); SaveScans(); ch = true; }
              for (const ScanDef& x : scanLib.defs) { std::string l = "#" + std::to_string(x.id) + "  " + x.name; if (ImGui::Selectable(l.c_str(), x.id == t.scanId)) { t.scanId = x.id; ch = true; } }
              ImGui::EndCombo();
          }
          if (ScanDef* sd = scanLib.find(t.scanId)) { ImGui::TextDisabled("Text"); if (ImGui::InputTextMultiline("##esctext", &sd->text, ImVec2(-1, 90 * ui))) SaveScans(); } }
        Hint("Every enemy of this type can be scanned with this entry (Scan Visor). Their scan goes into the Logbook under its category.");
        ImGui::EndChild();
        if (ch) { SaveEnemies(); for (WorldObject& o : objects) if (o.kind == ObjKind::Enemy && o.enemyType == t.id) ApplyEnemyType(o); }
    }

void App::EnemyInspector(WorldObject& o) {
        ImGui::SeparatorText("Enemy");
        const EnemyType* t = enemies.find(o.enemyType);
        Prop("Type");
        if (ImGui::BeginCombo("##etype", t ? t->name.c_str() : "(pick one)")) {
            for (const EnemyType& x : enemies.types) if (ImGui::Selectable(x.name.c_str(), x.id == o.enemyType)) { o.enemyType = x.id; ApplyEnemyType(o); }
            ImGui::Separator();
            if (ImGui::Selectable("+ New type...")) { EnemyType n; n.name = "Enemy " + std::to_string(enemies.types.size() + 1); o.enemyType = enemies.add(n); SaveEnemies(); ApplyEnemyType(o); enemyEd = o.enemyType; playerEdOpen = true; focusPlayerEd = true; selectEnemiesTab = true; }
            ImGui::EndCombo();
        }
        if (t) {
            ImGui::TextDisabled("%s, %.0f health, hurts %.0f%s", enemyMoveName(t->move), t->health, t->touchDamage, t->shoots ? ", shoots" : "");
            if (ImGui::Button("Edit the type...")) { enemyEd = t->id; playerEdOpen = true; focusPlayerEd = true; selectEnemiesTab = true; }
            Hint(t->move == EnemyMove::Drop ? "It hangs from the ceiling above where it is put." : t->move == EnemyMove::Crawl ? "It clings to the block it is put on (or the nearest one) and crawls the way it faces." : t->move == EnemyMove::Fly ? "It floats above where it is put." : "It starts where it is put, facing the way it is turned.");
        } else if (enemies.types.empty()) { if (ImGui::Button("Make the placeholder enemy types")) { enemies = defaultEnemies(); SaveEnemies(); o.enemyType = enemies.types[0].id; ApplyEnemyType(o); } }
    }
