// app_body_physics.cpp : part of App (app.h) - the hero's body, being hurt, physics, breakable objects and their pieces
#include "app.h"




Box3 App::PlayerBox() const { return { { player.feet.x - player.halfW, player.feet.y, player.feet.z - player.halfW }, { player.feet.x + player.halfW, player.feet.y + player.height, player.feet.z + player.halfW } }; }

void App::HurtPlayer(float dmg, V3 from, const std::string& by) {
        if (!playMode || play.dead() || playerInvuln > 0 || dmg <= 0) return;
        if (heroSt.invulnerable) return;   // (in the middle of a roll: nothing hurts)
        play.health -= dmg * playRules.damageTaken; play.hurtFlash = 0.4; playerInvuln = 0.8f; if (play.health > 0) GameSnd(&PlayerSounds::hurt, SND_MOVEMENT);
        V3 k = player.feet - from; k.y = 0; double l = std::sqrt(k.x * k.x + k.z * k.z); if (l > 1e-3) { player.vel.x += k.x / l * 6; player.vel.z += k.z / l * 6; } player.vel.y = std::max(player.vel.y, 4.0); player.onGround = false;
        if (play.health <= 0) { play.health = 0; static std::string why; why = "defeated by " + by; play.cause = why.c_str(); }
    }



void App::UpdateBody(double dt) {   // the hero's body model, posed by the hero animator (heroanim.h), whole (third person)
        bodyReady = false; heroAnimOn = false;
        const PlayerRules& r = game.player; if (r.bodyModel.empty() || player.flying || play.dead()) return;
        GpuModel(r.bodyModel); auto mi = meshModels.find(r.bodyModel); if (mi == meshModels.end() || mi->second.raw.empty()) return; const MeshModel& m = mi->second;
        {   // he faces the way he walks (turning quickly, the short way round); standing still, he keeps facing where he was
            double sp = std::hypot(player.vel.x, player.vel.z);
            if (!heroYawSet) { heroYaw = player.yaw; heroYawSet = true; }
            if (heroLocked) { double dyaw = std::remainder(player.yaw - heroYaw, 2 * 3.14159265358979); heroYaw += dyaw * std::min(1.0, dt * 14); }   // (locked on: he faces the target)
            else if (sp > 0.3 && !heroRollOn) {
                double want = std::atan2(player.vel.x, player.vel.z), dyaw = std::remainder(want - heroYaw, 2 * 3.14159265358979);
                heroYaw += dyaw * std::min(1.0, dt * 12);
            }
        }
        V3 fw{ std::sin(heroYaw), 0, std::cos(heroYaw) }, rt{ fw.z, 0, -fw.x };
        double standH = std::max(0.3f, r.height), k = r.bodyScale > 0 ? r.bodyScale : standH / std::max(0.05, m.sy);
        HeroInput hi; hi.fwd = dot(player.vel, fw); hi.side = dot(player.vel, rt); hi.vy = player.vel.y; hi.onGround = player.onGround; hi.crouch = heroCrouch; hi.lockedOn = heroLocked; hi.sprinting = heroSprint; hi.ledge = heroLedge;
        hi.pxBlocks = k / 16.0; hi.dt = (float)dt;   // (his speed counted in model pixels, so each clip's feet keep up)
        std::vector<double> pose = heroPose(m, heroClips, heroSt, hi);
        {   // sword and shield: the stance, attacks, block, parry, bash (over the hero animator's pose)
            CombatInput ci; ci.armed = HeroArmed(WeaponKind::Sword); ci.shield = HeroArmed(WeaponKind::Shield);
            ci.attack = heroKeyAttack; ci.block = heroKeyBlock; ci.parry = heroKeyParry; ci.bash = heroKeyBash; ci.moving = heroSt.wMove; ci.dt = (float)dt;
            if (heroLedge || heroSt.rolling) { ci.attack = ci.block = ci.parry = ci.bash = false; ci.armed = ci.armed && !heroLedge; }
            if (!heroLedge) combatUpdate(m, combatClips, heroCombat, ci, pose);
        }
        heroRollOn = heroSt.rolling; heroRollVel = heroSt.rolling && dt > 1e-5 ? heroRollDir * (heroSt.rollMove / dt) : V3{ 0, 0, 0 };
        heroAnimOn = true;
        std::vector<char> ikOn(m.ik.size(), 0);   // an IK chain bends its limb when the animation moves its target away from where it rests
        for (size_t q = 0; q < m.ik.size(); q++) { int tg = m.ik[q].target; if (tg >= 0 && (size_t)tg * 9 + 2 < pose.size()) ikOn[q] = std::fabs(pose[tg * 9]) + std::fabs(pose[tg * 9 + 1]) + std::fabs(pose[tg * 9 + 2]) > 1e-4; }
        heroDraw.update((float)dt);
        struct Carried { const WeaponDef* w; const MeshModel* m; };   // what he carries, and his arms reaching back for them (drawing, putting away)
        std::vector<Carried> carried; std::vector<MeshReach> reach;
        for (const std::string* nm : { &game.equipSword, &game.equipShield }) {
            if (nm->empty()) continue;
            auto wd = std::find_if(game.weapons.begin(), game.weapons.end(), [&](const WeaponDef& w) { return w.name == *nm; }); if (wd == game.weapons.end()) continue;
            auto wm = meshModels.find(wd->model); if (wm == meshModels.end()) continue;
            carried.push_back({ &*wd, &wm->second }); GpuModel(wd->model);
            MeshReach rr; if (heroDraw.reachWeight() > 0 && weaponReach(m, pose, *wd, heroDraw.reachWeight(), rr, &ikOn)) reach.push_back(rr);
        }
        std::vector<MeshVert> v = m.posedFrom(pose, &ikOn, &reach);
        WorldObject at; at.model = r.bodyModel; at.kind = ObjKind::Prop; at.yaw = heroYaw * 180 / 3.14159265358979 + r.bodyTurn;
        at.pos = player.feet; at.scale = k;
        if (heroLedge) { at.pos = heroLedgeAt.edge; at.yaw = heroLedgeAt.yaw * 180 / 3.14159265358979 + r.bodyTurn; }   // (the ledge clips are posed from the edge)
        UploadMeshVerts(bodyFull, m, v); bodyFull.mesh = true; bodyFull.tex = GpuModel(r.bodyModel).tex;
        bodyAt = at; bodyReady = true;
        heroWeapons.clear();   // where they are: put away, in his hand, or on the way between (turning about the grip in his hand)
        for (const Carried& c : carried) {
            WorldObject away, hand; double k2 = heroDraw.toHand();
            bool a1 = placeWeapon(m, pose, at, c.w->sheath, *c.m, c.w->grip, away, &ikOn, &reach), a2 = k2 > 0 && placeWeapon(m, pose, at, c.w->hand, *c.m, c.w->grip, hand, &ikOn, &reach);
            if (a1 && a2) heroWeapons.push_back(blendWeapon(*c.m, away, hand, c.w->grip, k2)); else if (a2) heroWeapons.push_back(hand); else if (a1) heroWeapons.push_back(away);
        }
    }

bool App::HeroArmed(WeaponKind k) const {   // he carries that kind of weapon, and it is in his hand
        const std::string& nm = k == WeaponKind::Shield ? game.equipShield : game.equipSword; if (nm.empty() || heroDraw.stage != WeaponDraw::Out) return false;
        auto wd = std::find_if(game.weapons.begin(), game.weapons.end(), [&](const WeaponDef& w) { return w.name == nm; });
        return wd != game.weapons.end() && wd->kind == k;
    }

void App::DrawBody(int pass, V3 cam, bool cameraView) {   // (cameraView: the camera's own picture, else a shadow or a mirror - all of him either way)
        (void)cameraView; if (!bodyReady || !playMode) return;
        DrawObject(bodyAt, pass, cam, &bodyFull);
        for (const WorldObject& w : heroWeapons) DrawObject(w, pass, cam);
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
                    V3 at{ std::clamp(mid.x + wish.x * 0.6, b.lo.x, b.hi.x), std::clamp(player.feet.y + player.height * 0.45, b.lo.y, b.hi.y), std::clamp(mid.z + wish.z * 0.6, b.lo.z, b.hi.z) };
                    V3 pv = rb.vel + cross(rb.angVel, at - rb.pos); if (dot(pv, wish) > 4.0) continue;   // (already going as fast as he does)
                    physImpulse(rb, at, wish * (22.0 * dt)); anyAwake = true;
                }
            }
        }
        if (!anyAwake) {   // all resting: now and then a look whether they are still held up (a block under one broke ...)
            physAcc = 0; physIdle += dt; if (physIdle < 0.35) return;
            physIdle = 0; for (RigidBody* b : bodies) b->check = 0;
        }
        PhysWorld w;
        w.solid = [this](int x, int y, int z) { return SolidAt(x, y, z); };
        w.liquid = [this](V3 p) { return world->liquidAt(p); };
        {   // the placed things they can land on: every other object's boxes near them (not the moving ones)
            Box3 area{ { 1e30, 1e30, 1e30 }, { -1e30, -1e30, -1e30 } };
            for (RigidBody* b : bodies) { if (b->asleep) continue; double r = length(b->half) + 3; area.lo = { std::min(area.lo.x, b->pos.x - r), std::min(area.lo.y, b->pos.y - r), std::min(area.lo.z, b->pos.z - r) }; area.hi = { std::max(area.hi.x, b->pos.x + r), std::max(area.hi.y, b->pos.y + r), std::max(area.hi.z, b->pos.z + r) }; }
            for (const WorldObject& o : objects) {
                if (o.phys.mode == 1 || Gone(o) || o.collide == Collide::None || o.kind == ObjKind::Trigger) continue;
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

bool App::BrokenNow(const WorldObject& o) const { if (!o.brk.on) return false; auto it = breakRt.find(o.id); return (it != breakRt.end() && it->second.broken) || goneForGood.count(GoneKey(o.id)) > 0; }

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
        r.broken = true; r.hp = -1; r.shake = 0; r.back = o.brk.back == BreakBack::After ? std::max(1.f, o.brk.backAfter) : -1;
        if (o.brk.back == BreakBack::Never) goneForGood.insert(GoneKey(o.id));   // (for good)
        if (o.brk.pieces > 0) SpawnObjectDebris(o, o.brk.pieces == 2, dir);
        { ParticleSettings p = BreakBurst(o.brk, true); if (f) { Box3 b = objectBounds(o, *f); V3 e = (b.hi - b.lo) * 0.4; p.area = PArea::Box; p.areaSize = { e.x, e.y, e.z }; } SpawnFx(p, c, { 0, 1, 0 }); }
        if (o.brk.look == BreakLook::Dust || o.brk.look == BreakLook::Splinters) { ParticleSettings sm = particlePreset("Smoke"); sm.rate = 0; sm.burst = 12; sm.burstEvery = 99; SpawnFx(sm, c, { 0, 1, 0 }); }
        if (!o.brk.breakSound.empty()) PlaySoundIn(SND_WORLD, o.brk.breakSound, 1, &c); else PlaySoundIn(SND_WORLD, playerSounds.crumble, 1, &c);
        if (o.brk.shake > 0) camShake = std::max(camShake, o.brk.shake);
        // (what falls out of it: comes back with the new pickups)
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


void App::UpdateBreakables(double dt) {
        bool changed = false;
        for (WorldObject& o : objects) {
            if (!o.brk.on) continue; auto it = breakRt.find(o.id); if (it == breakRt.end()) continue; BreakRt& r = it->second;
            r.shake = std::max(0.f, r.shake - (float)dt * 5);
            if (!r.broken || o.brk.back == BreakBack::Never) continue;
            bool back = false;
            if (o.brk.back == BreakBack::After) { r.back -= (float)dt; back = r.back <= 0; }
            else back = length(o.pos - player.feet) > 48;   // "when you have left": once you are far away (rooms come back as loading zones)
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








void App::UpdateDebris(double dt) {
        for (Debris& d : debris) {
            d.life -= (float)dt; d.vel.y -= 20 * dt;
            V3 np = d.pos + d.vel * dt;
            if (SolidAt((int)std::floor(np.x), (int)std::floor(np.y - 0.05), (int)std::floor(np.z)) && d.vel.y < 0) {   // bounce on the floor
                np.y = std::floor(np.y - 0.05) + 1.05; d.vel.y = -d.vel.y * 0.3; d.vel.x *= 0.6; d.vel.z *= 0.6; d.spin *= 0.6;
            }
            if (SolidAt((int)std::floor(np.x), (int)std::floor(np.y), (int)std::floor(d.pos.z))) { np.x = d.pos.x; d.vel.x *= -0.3; }
            if (SolidAt((int)std::floor(d.pos.x), (int)std::floor(np.y), (int)std::floor(np.z))) { np.z = d.pos.z; d.vel.z *= -0.3; }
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
































std::vector<WorldObject> App::SavedObjects() const {
    if (physHome.empty()) return objects;
    std::vector<WorldObject> v = objects;
    for (WorldObject& o : v) { auto h = physHome.find(o.id); if (h != physHome.end()) { o.pos = h->second.pos; o.yaw = h->second.yaw; o.pitch = h->second.pitch; o.roll = h->second.roll; } }   // (physics moved it: saved where it was put)
    return v;
}

bool App::SolidAt(int x, int y, int z) const {
        if (!world->loaded(x, y, z)) return true;   // (not there yet: a wall, so nothing falls out of the world)
        BlockId v = world->get(x, y, z); if (v == AIR) return false;
        const BlockDef& d = reg.get(v); return d.solid && !d.liquid;
    }
