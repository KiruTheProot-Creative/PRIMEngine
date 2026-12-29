// app_ball_cables.cpp : part of App (app.h)
#include "app.h"

static bool SeesThrough(const mc::World& w, mc::V3 a, mc::V3 b, double) {   // nothing solid between a and b
    mc::V3 d = b - a; double L = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z); if (L < 1e-6) return true;
    mc::Hit h; return !w.raycast(a, d * (1 / L), L, h);
}

bool App::FreeSpotNear(V3 feet, double halfW, double height, V3& out) {
        double best = 1e9; bool found = false;
        for (int ring = 1; ring <= 8 && !found; ring++) {
            double r = ring * 0.1;
            for (int k = 0; k < 16; k++) {
                double a = k * 3.14159265358979 / 8; V3 off{ std::cos(a) * r, 0, std::sin(a) * r };
                for (double up : { 0.0, 0.25, 0.5 }) {
                    V3 p = feet + off + V3{ 0, up, 0 };
                    if (!world->boxFree(p, halfW, height)) continue;
                    if (!SeesThrough(*world, feet + V3{ 0, std::min(0.3, height * 0.5), 0 }, p + V3{ 0, std::min(0.3, height * 0.5), 0 }, r + 1)) continue;   // (not through a wall)
                    double d = r + up * 1.5; if (d < best) { best = d; out = p; found = true; }
                }
            }
        }
        return found;
    }



void App::WaterSplash(V3 at, float strength, bool shot) {
        splashes.push_back({ at, 0.f }); if (splashes.size() > 8) splashes.erase(splashes.begin());
        ParticleSettings p = particlePreset("Drips"); p.rate = 0; p.burst = (int)(10 + 30 * strength); p.burstEvery = 99; p.speed = 2.5f + 3.5f * strength; p.speedVar = 1.5f; p.spread = 35;
        p.dir = { 0, 1, 0 }; p.gravity = -14; p.life = 0.8f; p.size0 = 0.06f; p.size1 = 0.03f; p.color0 = 0xE8F4FF; p.color1 = 0x9CC8E8; p.glow = 0; p.collide = false;
        SpawnFx(p, at + V3{ 0, 0.05, 0 }, { 0, 1, 0 });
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
        visorWet = visorRain = 0;   // (no visor: a third-person camera)
        feetWet = feet; headWet = head;
        UpdateMuffle(dt, head && !paused);
        if (head && !paused && !playerSounds.underwater.empty()) {
            if (!underVoice) if (const SoundUse* u = playerSounds.underwater.pick(soundSeed)) { underUse = *u; int c = soundCat; soundCat = SND_MENUS; underVoice = PlaySound(underUse, 0.02f, nullptr, TAG_UNDERWATER, true); soundCat = c; }
            if (underVoice) underVoice->SetVolume(underUse.volume * CatVolume(SND_WORLD));
        } else if (underVoice) { StopSounds(TAG_UNDERWATER); underVoice = nullptr; }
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












static bool waterTop(const World& w, V3 p, double& top) {   // the water's surface above p (false: no water at p)
    if (w.liquidAt(p) != 1) return false;
    double y = std::floor(p.y); bool first = true;
    for (int i = 0; i < 96 && w.liquidAt({ p.x, y + 1.5, p.z }) == 1; i++) { y += 1; first = false; }   // (up through whole blocks of water)
    double lo = first ? p.y : y + 0.5, hi = y + 1;   // (in the top block: where the water stops)
    if (w.liquidAt({ p.x, hi - 0.001, p.z }) == 1) { top = hi; return true; }
    for (int i = 0; i < 12; i++) { double mid = (lo + hi) / 2; if (w.liquidAt({ p.x, mid, p.z }) == 1) lo = mid; else hi = mid; }
    top = lo; return true;
}

void App::ClimbDownGo() {   // over the edge in front of him, onto the ladder or the climbable wall below it
        auto mi = meshModels.find(game.player.bodyModel); if (mi == meshModels.end() || heroLedge || heroSwim || !player.onGround || play.dead()) return;
        const ClimbSize cz = HeroClimbSize(mi->second); ClimbSpot s; LedgeSpot l;
        if (!findClimbDown(*world, player.feet, { std::sin(heroYaw), 0, std::cos(heroYaw) }, cz, s, l) || !climbHasClips(mi->second, s.kind)) return;
        climbStartDown(heroClimb, mi->second, s, l, player.feet, heroYaw, heroPoseLast);
        heroLedge = 4; heroClimbKeys = false; heroClimbDown = false; player.vel = { 0, 0, 0 };
    }
void App::HeroControls(Controls& c, bool lockedOn) {   // what the keys make the hero do (with his body model; without one, the plain jump)
        double dt = std::clamp((double)ImGui::GetIO().DeltaTime, 0.0, 0.1);
        bool fg = GetForegroundWindow() == hwnd || (bench.replay && bench.on), act = fg && Playing() && !play.dead() && !wheelOn && !talk.on && !zoneRun.stage && !SceneOn() && !doorWalk.on;
        if (talkClickHold && !ActDown(Act::Attack)) talkClickHold = false;   // (an answer was clicked: the click isn't an attack)
        act = act && !talkClickHold;   // (the magic wheel open: his hands are busy)
        {   // the target button (Zelda style): held, he faces where the camera looks and strafes, walks back and side-rolls; with enemies later it locks onto them
            bool lockKey = act && ActDown(Act::LockOn);
            if (settings.lockMode == 2) { if (lockKey && !heroLockKeyPrev) heroTargetOn = !heroTargetOn; } else heroTargetOn = lockKey;
            if (!act) heroTargetOn = false;
            heroLockKeyPrev = lockKey;
            if (heroTargetOn && !heroLedge && !heroSwim && !player.flying) lockedOn = true;
        }
        heroLocked = lockedOn; if (heroAnimOn && heroSt.wStair > 0.3f && !lockedOn) { const bool sp = c.sprint && playRules.canSprint; const double v = std::max(0.05f, sp ? playRules.sprintSpeed : playRules.walkSpeed); c.groundMul = stairSpeed(stairClips, heroStair.kind, heroSt.stairWay, v, sp) / v; }   // (stairs take a little longer)
        if (lockedOn) {   // (no sprinting while targeting)
            c.targeting = true; c.sprint = false;
            if (heroClipsNow.eight && heroAnimOn) {   // (v34: 36 px a second ahead and sideways, 28 backward, at the usual targeting speed of 1.3)
                double fx = c.stick ? c.stickX : (c.right ? 1 : 0) - (c.left ? 1 : 0), fy = c.stick ? c.stickY : (c.forward ? 1 : 0) - (c.back ? 1 : 0), a = player.yaw + std::atan2(fx, fy) - heroYaw;   // (the way the keys point, from where he faces)
                bool back = (fx != 0 || fy != 0) && std::cos(a) < -0.38; c.targetMul = (back ? heroClipsNow.guardBackPx : heroClipsNow.guardPx) * HeroBodyScale() / 16.0 / 1.3;
            }
        }
        {   // his weapons: Attack, the target button or a shield key draws them (his hand reaches back for the grip); with nothing to fight he puts them away
            bool carries = !HeroSword().empty() || !HeroShield().empty();
            heroKeyAttack = act && ActDown(Act::Attack) && !HeroSword().empty(); heroKeyBlock = act && ActDown(Act::Block) && (!HeroShield().empty() || HeroTwoHanded()); heroKeyLower = act && ActDown(Act::Block);
            heroKeyParry = act && ActDown(Act::Parry) && !HeroShield().empty(); heroKeyBash = act && ActDown(Act::Bash) && !HeroShield().empty();
            bool fighting = heroKeyAttack || heroKeyBlock || heroKeyParry || heroKeyBash || heroCombat.busy || heroCombat.blocking;
            if (!carries || heroLedge || heroSwim || player.flying) { heroDraw = WeaponDraw{}; heroDrawIdle = 0; combatCancel(heroCombat); heroKeyAttack = heroKeyBlock = heroKeyParry = heroKeyBash = false; }   // (hanging on a ledge: hands free)
            else if ((fighting || lockedOn) && !heroRollOn && !heroUse.kind) { heroDraw.draw(); heroDrawIdle = 0; }
            else if (heroDraw.out() && heroDraw.stage == WeaponDraw::Out && game.sheatheAfter > 0 && (heroDrawIdle += dt) >= game.sheatheAfter) { heroDraw.putAway(); heroDrawIdle = 0; }
        }
        bool jumpDown = c.jump, dodgeDown = act && ActDown(Act::Dodge), crouchKey = act && ActDown(Act::Crouch);
        bool jumpEdge = jumpDown && !heroJumpPrev, crouchPress = crouchKey && !heroCrouchKeyPrev;
        const MeshModel* m = nullptr;
        if (heroAnimOn) { auto mi = meshModels.find(game.player.bodyModel); if (mi != meshModels.end()) m = &mi->second; }
        V3 cf{ std::sin(player.yaw), 0, std::cos(player.yaw) }, cr{ cf.z, 0, -cf.x };   // where the keys point (the camera's way)
        V3 keys = c.stick ? cf * (double)c.stickY + cr * (double)c.stickX : cf * (double)((c.forward ? 1 : 0) - (c.back ? 1 : 0)) + cr * (double)((c.right ? 1 : 0) - (c.left ? 1 : 0));   // (a controller's stick: its way)
        { double kl = std::sqrt(keys.x * keys.x + keys.z * keys.z); keys = kl > 1e-6 ? keys * (1 / kl) : V3{ 0, 0, 0 }; }
        heroMoveHeld = act && (keys.x != 0 || keys.z != 0);
        heroAnyHeld = heroMoveHeld || (act && (jumpDown || dodgeDown || ActDown(Act::Attack))); heroUseHeld = act && ActDown(Act::Use);
        ZoneControls(c, keys, cf, cr);   // (a loading zone: it moves him)
        SceneControls(c, keys, cf, cr);   // (the scene before a boss's fight: he walks in)
        DoorWalkControls(c, keys, cf, cr, dt);   // (a door he opened: he runs through)
        HeroRestStep(dt);
        if (heroSt.locked || heroResting || heroUse.kind) {   // (staggered, lying, getting up, a hard landing, resting, the start of a turn: the keys can't move him)
            c.forward = c.back = c.left = c.right = false; c.stick = false; c.jump = false; c.sprint = false; jumpEdge = false; dodgeDown = false; crouchPress = false;
            heroKeyAttack = heroKeyBlock = heroKeyParry = heroKeyBash = false;
        }
        UseStep(c, cf, cr, dt);   // (his hands on something: it moves him)
        if (heroSt.over >= 0 && heroSt.overDrink) { c.targeting = true; c.targetMul = 1; c.sprint = false; c.jump = false; jumpEdge = false; dodgeDown = false; heroKeyAttack = heroKeyBlock = heroKeyParry = heroKeyBash = false; }   // (drinking: a slow walk, as in the Souls games)
        if (m && act && player.onGround && !heroLedge && !lockedOn && !heroCrouch && !heroCombat.busy && !heroBow.busy() && !FinisherOn() && !heroSt.locked && !player.flying) {
            double sp = std::hypot(player.vel.x, player.vel.z);
            // turning on the spot: standing still, the keys ask for a turn past 60 degrees (past 135: turn_180)
            if (heroMoveHeld && !heroKeysPrev && sp < 0.3 && heroSt.wMove < 0.25f && heroSt.shot == HeroShot::None) {
                double want = std::atan2(keys.x, keys.z), d = std::remainder(want - heroYaw, 2 * 3.14159265358979), ad = std::fabs(d) * 180 / 3.14159265358979;
                std::string clip;
                if (ad > 135 && m->findClip(heroClipsNow.turnAround) >= 0) clip = heroClipsNow.turnAround;
                else if (ad > 60) {   // (which clip turns him that way in the world: measured on the clips themselves)
                    float tl = heroClipTurn(*m, heroClipsNow.turnLeft) * heroYawSign, tr = heroClipTurn(*m, heroClipsNow.turnRight) * heroYawSign;
                    if (tl != 0 && (tl > 0) == (d > 0)) clip = heroClipsNow.turnLeft; else if (tr != 0 && (tr > 0) == (d > 0)) clip = heroClipsNow.turnRight;
                }
                if (!clip.empty() && heroTurn(*m, heroClipsNow, heroSt, clip)) { c.forward = c.back = c.left = c.right = false; c.stick = false; player.vel.x = player.vel.z = 0; }
            }
            // stopping from a jog: the keys let go at a jog or faster - run_stop carries him on and brakes
            if (!heroMoveHeld && heroKeysPrev && heroSt.speedPx > heroClipsNow.runPx * 0.7f && heroSt.shot == HeroShot::None && heroRunStop(*m, heroClipsNow, heroSt)) { player.vel.x = player.vel.z = 0; }
        }
        if (heroSt.shot == HeroShot::RunStop && !heroMoveHeld) { player.vel.x = player.vel.z = 0; }   // (braking: the clip moves him, not what is left of his speed)
        heroKeysPrev = heroMoveHeld;
        {   // Finisher (F) by a stunned training dummy: the paired clips; while one plays, the keys do nothing
            bool finKey = act && ActDown(Act::Finisher);
            if (finKey && !heroFinKeyPrev && !FinisherOn()) StartFinisher();
            heroFinKeyPrev = finKey;
            if (FinisherOn()) { c = Controls{}; jumpEdge = false; heroKeyAttack = heroKeyBlock = heroKeyParry = heroKeyBash = false; heroDrawIdle = 0; }
        }
        {   // fighting: attacking or parrying he stands his ground; behind the shield he moves at the targeting pace; a swing goes where the keys point
            if (heroCombat.busy) { c.forward = c.back = c.left = c.right = false; c.stick = false; c.jump = false; c.sprint = false; jumpEdge = false; }   // (attacking or parrying: he stands his ground)
            if (heroCombat.blocking) { c.targeting = true; c.sprint = false; c.jump = false; jumpEdge = false; }   // (behind the shield: the targeting pace)
            if (heroBow.busy()) { c.targeting = true; c.sprint = false; c.jump = false; jumpEdge = false; }   // (the bow drawn: the targeting pace, no jumping)
            if (heroKeyAttack && heroCombat.move == Move::None && !lockedOn && !HeroBowWeapon() && (keys.x != 0 || keys.z != 0)) { heroYaw = std::atan2(keys.x, keys.z); heroYawSet = true; }   // (a swing goes where the keys point)
        }

        // ---- crouching: held or pressed (Options > Controls); standing up again only where there is room
        if (settings.crouchMode == 1) { if (crouchPress && !heroLedge) heroCrouchOn = !heroCrouchOn; }
        else heroCrouchOn = crouchKey;
        if (heroSwim) heroCrouchOn = false;   // (swimming: Crouch dives and goes down)
        bool crouchNow = heroCrouchOn && !player.flying && !heroLedge && !heroSwim;
        if (!crouchNow && player.crouched) {
            Player t = player; t.crouched = false; t.applySize(game.player);
            if (!world->boxFree(player.feet, t.halfW, t.height)) crouchNow = true;   // (a low ceiling: he stays down)
        }
        if (player.crouched != crouchNow) { player.crouched = crouchNow; player.applySize(game.player); }
        heroCrouch = crouchNow;
        if (heroCrouch) { c.crouch = true; c.sprint = false; c.jump = false; jumpEdge = false; }   // (no sprinting or jumping crouched)
        if (!stam.canSprint(playRules.staminaLimits)) c.sprint = false;   // (run dry: no sprint until a fifth is back)
        heroSprint = c.sprint && !heroCrouch;   // (the sprint clip: while Sprint is held)

        // ---- ledges: in the air, steering toward a wall whose top is near his head: he grabs it, hangs, climbs up or lets go
        heroLedgeCool = std::max(0.0, heroLedgeCool - dt);
        if (!heroLedge && !heroSwim && m && heroCanLedge(*m, heroClips) && !player.onGround && !player.flying && !heroRollOn && heroLedgeCool <= 0 && player.vel.y < 2.5
            && (keys.x != 0 || keys.z != 0)) {
            const MeshModel& bm = *m; double k = game.player.bodyScale > 0 ? game.player.bodyScale : std::max(0.3f, game.player.height) / std::max(0.05, bm.sy);
            LedgeReach lr; lr.standBack = 6 * k / 16.0;   // (the climb ends 6 px back from the edge)
            LedgeSpot sp = findLedge(*world, player.feet, keys, player.halfW, player.height, lr);
            if (sp.found) { heroLedge = 1; heroLedgeUpReady = false; heroLedgeAt = sp; player.feet = sp.hangFeet; player.vel = { 0, 0, 0 }; heroYaw = sp.yaw; heroYawSet = true; heroCrouchOn = false; }
        }
        // ---- climbing: a ladder, or a wall of climbable blocks he walks into or jumps at (climb.h); from above: Use at the edge (ClimbDownGo)
        heroClimbDown = false;
        if (m && !heroSwim && !player.flying && (climbHasClips(*m, 1) || climbHasClips(*m, 2))) {
            const ClimbSize cz = HeroClimbSize(*m);
            const bool hold = act && !heroRollOn && !play.dead() && !FinisherOn() && !heroResting && !talk.on && !heroSt.locked && !heroSt.diving;
            if (!heroLedge) {
                ClimbSpot sp; const bool to = hold && heroMoveHeld && !lockedOn && !heroCrouch && !heroCombat.busy && !heroCombat.blocking && !heroBow.busy() && !heroCast.busy() && heroLedgeCool <= 0 && (player.onGround || player.vel.y < 4.5);
                if (to) sp = findClimb(*world, player.feet, keys, cz, player.onGround ? 0.12 : 0.3);
                if (sp.kind && !climbHasClips(*m, sp.kind)) sp.kind = 0;
                heroClimbPush = sp.kind ? heroClimbPush + dt : 0;
                if (sp.kind && (!player.onGround || heroClimbPush > 0.15)) {   // (on the ground: walking against it for a moment)
                    climbStart(heroClimb, *world, *m, sp, player.feet, player.onGround, heroPoseLast, cz);
                    if (heroClimb.on()) { heroLedge = 4; heroClimbKeys = false; heroClimbPush = 0; heroCrouchOn = false; player.vel = { 0, 0, 0 }; }
                } else if (hold && player.onGround && !heroCrouch && !lockedOn && !heroCombat.busy) {
                    ClimbSpot ds; LedgeSpot dl; heroClimbDown = findClimbDown(*world, player.feet, { std::sin(heroYaw), 0, std::cos(heroYaw) }, cz, ds, dl) && climbHasClips(*m, ds.kind);
                }
            } else if (heroLedge == 4) {
                ClimbInput ci; ci.dt = dt; ci.jump = jumpEdge; ci.letGo = crouchPress || play.dead(); ci.fast = heroSprint; ci.canLeap = stam.can(playRules.costJump, playRules.staminaLimits);
                V3 n = heroClimb.normal, along{ -n.z, 0, n.x };
                if (!heroMoveHeld) heroClimbKeys = true;   // (until the keys that brought him here are let go, they mean "at the wall": up)
                if (heroClimbKeys) {   // forward is up, back is down; left and right as seen by the camera
                    double seen = cr.x * along.x + cr.z * along.z;
                    ci.up = keys.x * cf.x + keys.z * cf.z; ci.side = (keys.x * cr.x + keys.z * cr.z) * (seen < -0.3 ? -1 : 1);
                } else { ci.up = std::max(0.0, -(keys.x * n.x + keys.z * n.z)); if (ci.up < 0.5) ci.up = 0; }
                ClimbEvent ev = climbStep(heroClimb, *world, *m, ci, cz);
                if (heroClimb.leapt) stam.spend(playRules.costJump);
                player.feet = heroClimb.feet; player.vel = { 0, 0, 0 }; heroYaw = heroClimb.drawYaw; heroYawSet = true;
                if (ev == ClimbEvent::Ledge) { heroLedge = 2; heroLedgeAt = heroClimb.ledge; }
                else if (ev != ClimbEvent::None) {
                    heroLedge = 0; heroLedgeCool = 0.5;
                    if (ev == ClimbEvent::Off) player.onGround = true;
                    if (ev == ClimbEvent::LetGo) { player.vel = heroClimb.normal * 1.0; heroLedgeDrop(*m, heroClipsNow, heroSt); }
                    if (ev == ClimbEvent::JumpOff) player.vel = heroClimb.normal * 3.5 + V3{ 0, 4.5, 0 };
                }
            }
        }
        heroShimmy = 0;
        if (heroLedge == 1) {
            double toward = -(keys.x * heroLedgeAt.normal.x + keys.z * heroLedgeAt.normal.z);
            V3 along{ -heroLedgeAt.normal.z, 0, heroLedgeAt.normal.x };   // (along the wall: his right, facing it)
            double side = keys.x * along.x + keys.z * along.z;
            if (toward < 0.3) heroLedgeUpReady = true;   // (the key that steered him into the wall must be let go first, or he'd climb the moment he grabs)
            if (jumpEdge || (toward > 0.5 && heroLedgeUpReady)) heroLedge = 2;   // up
            else if (toward < -0.5 || crouchPress) {   // let go: ledge_drop (the hands open into the fall), a moment before he can grab again
                heroLedge = 0; heroLedgeCool = 0.5; player.feet = heroLedgeAt.hangFeet + heroLedgeAt.normal * 0.05; player.vel = heroLedgeAt.normal * 1.0;
                if (m) heroLedgeDrop(*m, heroClipsNow, heroSt);
            }
            else if (std::fabs(side) > 0.5 && m && m->findClip(side > 0 ? heroClipsNow.shimmyRight : heroClipsNow.shimmyLeft) >= 0) {   // moving along the ledge (8 px/s), where it goes on
                const MeshModel& bm = *m; double k = game.player.bodyScale > 0 ? game.player.bodyScale : std::max(0.3f, game.player.height) / std::max(0.05, bm.sy);
                double stepB = heroClipsNow.shimmyPx * k / 16.0 * dt; V3 mv = along * (side > 0 ? stepB : -stepB);
                LedgeReach lr; lr.standBack = 6 * k / 16.0;
                V3 from = heroLedgeAt.hangFeet + mv + heroLedgeAt.normal * 0.3; V3 into = heroLedgeAt.normal * -1.0;
                LedgeSpot sp = findLedge(*world, from, into, player.halfW, player.height, lr);
                if (sp.found && std::fabs(sp.edge.y - heroLedgeAt.edge.y) < 0.3) {
                    V3 fl = (sp.edge - heroLedgeAt.edge); fl.y = 0; double along2 = fl.x * along.x + fl.z * along.z;   // (only the step along: no drifting off the wall)
                    heroLedgeAt.edge = heroLedgeAt.edge + along * along2; heroLedgeAt.hangFeet = heroLedgeAt.hangFeet + along * along2; heroLedgeAt.topFeet = heroLedgeAt.topFeet + along * along2;
                    player.feet = heroLedgeAt.hangFeet; heroShimmy = side > 0 ? 1 : -1;
                }
            }
        }
        // ---- swimming (v27): deep water floats him with the body's swim clips. On the surface he treads water and swims (Sprint: the crawl), Crouch dives under;
        // under it he swims where the camera looks, Jump goes up and Crouch down, and near the surface he comes up. A bank in front: Jump or swimming into it climbs out
        const bool canSwim = m && heroCanSwim(*m, heroClipsNow) && !player.flying && !game.player.freeInLiquid && !heroLedge;
        const double spx = (m ? (game.player.bodyScale > 0 ? game.player.bodyScale : std::max(0.3f, game.player.height) / std::max(0.05, m->sy)) : 0.9) / 16.0;   // (one model pixel, in blocks)
        auto swimBox = [&](bool on) {   // swimming: a slim box around his hips, as thick as he lies in the water (the standing one would reach 30 px below him); HeroRoom sees to his head and feet
            player.crouched = false; player.applySize(game.player);
            if (on) { player.height = 0.5; player.halfW = std::min(player.halfW, 0.25); player.eyeH = 0.55; player.stepH = 0.05; }
        };
        if (canSwim && !heroSwim) {   // into deep water: walking in, falling in (water_land) or diving in (dive_enter)
            double top;
            if (waterTop(*world, player.feet + V3{ 0, 0.05, 0 }, top) && top - player.feet.y >= 29.5 * spx * 0.92) {
                int how = heroSt.diving ? 0 : (!player.onGround && player.vel.y < -3.0) ? 1 : -1;
                double lift = 29.6 * spx - 0.25;
                V3 to = player.feet + V3{ 0, lift - (how == 0 ? 10.6 * spx : 0), 0 };   // (head-first: 10.6 px further down, where dive_enter starts)
                if (world->boxFree(to, std::min(player.halfW, 0.25), 0.5)) {
                    heroSwim = how == 0 ? 2 : 1; heroSwimLift = lift; swimBox(true); player.feet = to;
                    player.vel.y = std::max(player.vel.y, how == 0 ? -6.0 : -4.0);   // (the water takes the fall)
                    if (how >= 0) heroIntoWater(*m, heroClipsNow, heroSt, how); else heroSt.diving = false;
                    heroDraw = WeaponDraw{}; heroDrawIdle = 0; combatCancel(heroCombat); bowCancel(heroBow); castCancel(heroCast); heroTargetOn = false; heroCrouch = false;
                }
            }
        }
        if (heroSwim) {
            double top = 0; V3 hips = player.feet + V3{ 0, 0.25, 0 };
            bool wet = waterTop(*world, hips, top) || waterTop(*world, player.feet + V3{ 0, 0.05, 0 }, top);
            double originY = player.feet.y - heroSwimLift, floatO = top - 29.5 * spx;   // (where the model's origin is; where it floats on the surface)
            Hit h; double floorY = -1e9;
            if (world->raycast(hips, V3{ 0, -1, 0 }, 29.6 * spx + 0.5, h)) floorY = hips.y - h.t;
            bool shallow = heroSwim == 1 && floorY > -1e8 && top - floorY < 29.5 * spx * 0.85;
            heroFallTop = player.feet.y;
            if (!canSwim || !wet || shallow) {   // shallow enough to stand, or out of the water: back on his feet
                Player t = player; t.applySize(game.player);
                V3 to{ player.feet.x, floorY > -1e8 ? std::max(floorY, originY) : originY, player.feet.z };
                if (!wet || world->boxFree(to, t.halfW, t.height)) {
                    heroSwim = 0; swimBox(false); heroSwimPitch = 0;
                    if (wet || world->boxFree(to, t.halfW, t.height)) player.feet = to;
                }
            }
        }
        if (heroSwim == 1) {   // on the surface
            double top = 0; waterTop(*world, player.feet + V3{ 0, 0.25, 0 }, top) || waterTop(*world, player.feet + V3{ 0, 0.05, 0 }, top);
            double originY = player.feet.y - heroSwimLift, floatO = top - 29.5 * spx;
            bool fast = c.sprint && heroMoveHeld;
            c.swim = 1; c.floatFeetY = floatO + heroSwimLift;
            c.swimVel = keys * ((fast ? heroClipsNow.swimFastPx : heroClipsNow.swimPx) * spx);
            if (crouchPress && !heroSt.locked && heroSwimDown(*m, heroClipsNow, heroSt)) heroSwim = 2;
            else if (heroMoveHeld || jumpEdge) {   // a bank in front, 0 to 8 px above the water: climb out (water_exit, placed like the ledge clips)
                V3 dir = heroMoveHeld ? keys : V3{ std::sin(heroYaw), 0, std::cos(heroYaw) };
                Player t = player; t.applySize(game.player);
                LedgeReach lr; lr.standBack = 6 * spx; lr.reach = 0.8;   // (stretched out, his head is at the bank before his middle is)
                LedgeSpot sp = findLedge(*world, V3{ player.feet.x, originY, player.feet.z }, dir, t.halfW, t.height, lr);
                bool into = sp.found && -(dir.x * sp.normal.x + dir.z * sp.normal.z) > 0.7;
                if (sp.found && sp.edge.y >= top - 0.1 && sp.edge.y <= top + 8 * spx + 0.1 && (jumpEdge || into)) {
                    heroSwim = 0; swimBox(false); heroSwimPitch = 0;
                    heroLedge = 3; heroLedgeAt = sp; heroLedgeAt.hangFeet = V3{ sp.hangFeet.x, originY, sp.hangFeet.z };
                    player.feet = heroLedgeAt.hangFeet; player.vel = { 0, 0, 0 }; heroYaw = sp.yaw; heroYawSet = true;
                }
            }
        } else if (heroSwim == 2) {   // under the surface
            double top = 0; waterTop(*world, player.feet + V3{ 0, 0.25, 0 }, top) || waterTop(*world, player.feet + V3{ 0, 0.05, 0 }, top);
            double originY = player.feet.y - heroSwimLift, floatO = top - 29.5 * spx;
            bool fast = c.sprint && (heroMoveHeld || jumpDown || crouchKey);
            double cp = std::clamp(player.pitch, -1.3, 1.3);
            V3 look{ std::sin(player.yaw) * std::cos(cp), std::sin(cp), std::cos(player.yaw) * std::cos(cp) };
            double fa = keys.x * cf.x + keys.z * cf.z, sa = keys.x * cr.x + keys.z * cr.z;
            V3 v = look * fa + cr * sa + V3{ 0, (jumpDown ? 1.0 : 0.0) - (crouchKey ? 1.0 : 0.0), 0 };
            double vl = length(v); if (vl > 1) v = v * (1 / vl);
            c.swim = 2; c.swimVel = v * ((fast ? heroClipsNow.underFastPx : heroClipsNow.underPx) * spx);
            if (heroSt.shot == HeroShot::SwimDown) {   // the surface dive: 22 px down and 8 px forward over its frames 4 to 25
                double t = heroSt.shotT, T = 21 / 24.0; V3 hf{ std::sin(heroYaw), 0, std::cos(heroYaw) };
                c.swimVel = t >= 4 / 24.0 && t <= 25 / 24.0 ? hf * (8 * spx / T) + V3{ 0, -22 * spx / T, 0 } : V3{ 0, 0, 0 };
                player.vel = c.swimVel;   // (the clip's own path, not eased)
            } else if (originY > floatO - 14 * spx && c.swimVel.y > 0.05) { heroSwimUp(*m, heroClipsNow, heroSt); heroSwim = 1; }   // (coming up: swim_surface, the float lifts him the last 14 px)
            else if (originY > floatO) heroSwim = 1;
        }
        heroSprint = heroSprint && (!heroSwim || heroMoveHeld || heroSwim == 2);

        if (heroLedge == 2 || heroLedge == 3) {   // climbing: up first, then back over the edge (the camera follows his head, never through the wall); 3: out of the water
            float k = heroSt.climbDone;
            const LedgeSpot& L = heroLedgeAt; double up = k, back = k; if (m) ledgeClimbPath(*m, heroLedge == 3 ? heroClips.waterExit : heroClips.ledgeClimb, k, up, back);   // (as the clip pulls him up)
            player.feet = { L.hangFeet.x + (L.topFeet.x - L.hangFeet.x) * back, L.hangFeet.y + (L.topFeet.y - L.hangFeet.y) * up, L.hangFeet.z + (L.topFeet.z - L.hangFeet.z) * back };
            if (k >= 1) { heroLedge = 0; player.feet = L.topFeet; player.vel = { 0, 0, 0 }; player.onGround = true; }
        }
        if (heroLedge) { c = Controls{}; player.vel = { 0, 0, 0 }; }

        if (m && !heroLedge && !heroSwim) {
            if (heroSt.pushOffNow && heroSt.diving) { double sp = std::hypot(player.vel.x, player.vel.z); heroDiveVel = V3{ std::sin(heroYaw), 0, std::cos(heroYaw) } * std::max(sp, 3.5); }   // (a dive: off the edge, out over the water)
            c.jump = heroSt.pushOffNow && player.onGround && !heroCrouch; heroSt.pushOffNow = false;   // (the jump goes up when the clip pushes off)
            auto diveSpot = [&]() {   // at an edge with deep water below in front: Jump dives in
                if (!canSwim) return false;
                V3 d = heroMoveHeld ? keys : V3{ std::sin(heroYaw), 0, std::cos(heroYaw) };
                V3 p = player.feet + d * (player.halfW + 0.7);
                if (!world->boxFree(p + V3{ 0, 0.05, 0 }, 0.2, 1.0) || !world->boxFree(p + V3{ 0, -0.6, 0 }, 0.2, 0.6)) return false;   // (a wall, or ground right ahead: no edge)
                for (int i = 1; i <= 24; i++) {   // (down to the water, at most 6 blocks)
                    V3 q = p + V3{ 0, -0.25 * i, 0 }; double top; Hit h;
                    if (waterTop(*world, q, top)) return top < player.feet.y - 0.2 && (!world->raycast(V3{ q.x, top, q.z }, V3{ 0, -1, 0 }, 2.0, h));   // (2 blocks deep at least)
                    if (!world->boxFree(q, 0.2, 0.2)) return false;
                }
                return false;
            };
            if (jumpEdge && player.onGround && !heroRollOn && !play.dead() && stam.can(playRules.costJump, playRules.staminaLimits)) {
                if (diveSpot() && heroDive(*m, heroClipsNow, heroSt, heroSt.speedPx > heroClipsNow.runPx * 0.7f)) stam.spend(playRules.costJump);
                else { heroJump(*m, heroClipsNow, heroSt); stam.spend(playRules.costJump); if (heroSt.pushOffNow) { c.jump = true; heroSt.pushOffNow = false; } }
            }
            if (heroSt.diving && heroSt.pushed) { c.push = true; c.pushVel = heroDiveVel; if (player.onGround && heroSt.shot != HeroShot::DiveStart) heroSt.diving = false; }   // (through the air head-first; missed the water: just landed)
            if (dodgeDown && !heroDodgePrev && player.onGround && !heroRollOn && !play.dead() && heroCombat.canCancel && !FinisherOn() && stam.can(playRules.costRoll, playRules.staminaLimits)) {   // a roll: the way the keys point (or the way he faces); cuts a recover after its hold
                combatCancel(heroCombat);
                V3 d = keys; V3 hf{ std::sin(heroYaw), 0, std::cos(heroYaw) };
                bool none = d.x == 0 && d.z == 0, backstep = false;
                if (none) d = hf;
                int dir = 0;
                if (lockedOn) {   // locked on he keeps facing the target: sideways keys roll to the side
                    V3 hr{ hf.z, 0, -hf.x };
                    double side = d.x * hr.x + d.z * hr.z, fwd = d.x * hf.x + d.z * hf.z;
                    if (std::fabs(side) > std::fabs(fwd)) dir = side > 0 ? 1 : -1;
                    else if (fwd < 0 || none) backstep = true;   // (backwards: the backstep, still facing the target)
                } else if (none) backstep = true;   // (no direction: a backstep, as in the Souls games)
                else heroYaw = std::atan2(d.x, d.z);   // (he turns at once and rolls that way)
                if (backstep) {
                    if (m->findClip(heroClipsNow.dodgeBack) >= 0) { dir = 2; d = hf * -1.0; }   // (Lorey's dodge_back: 24 px back, facing the same way)
                    else if (lockedOn && !none) heroYaw = std::atan2(d.x, d.z);   // (no such clip: turn and roll away, as before; no direction: roll forward)
                }
                if (heroCrouch) { Player t = player; t.crouched = false; t.applySize(game.player); if (world->boxFree(player.feet, t.halfW, t.height)) { heroCrouchOn = false; player.crouched = false; player.applySize(game.player); heroCrouch = false; } }   // (a roll from crouching stands him up - where there is room)
                if (dir != 2 && Learned("vow_stone") && m->findClip(heroClipsNow.dodgeBack) >= 0) dir = 2;   // (Vow of Stone: no roll, only a step - that way)
                if (!heroCrouch && heroRoll(*m, heroClipsNow, heroSt, dir)) { heroRollDir = d; bowCancel(heroBow); stam.spend((dir == 2 ? playRules.costBackstep : playRules.costRoll) * std::max(0.1f, 1 + SkillFx("roll_stamina") / 100)); }
            }
            if (heroRollOn && heroSt.shot == HeroShot::Roll && heroSt.rollDir != 2 && heroSt.shotT <= heroClipsNow.bonkUntil && player.onGround) {   // (v29) rolling into a wall during the dive: he bonks
                V3 d{ heroRollDir.x, 0, heroRollDir.z }; double dl = std::sqrt(d.x * d.x + d.z * d.z);
                if (dl > 1e-6) {
                    d = d * (1 / dl); V3 ahead = player.feet + d * 0.12;
                    bool wall = !world->boxFree(ahead + V3{ 0, 0.02, 0 }, player.halfW, player.height - 0.04) && !world->boxFree(ahead + V3{ 0, player.stepH + 0.03, 0 }, player.halfW, player.height - 0.04);   // (blocked even a step up: a wall, not a step)
                    if (wall && world->boxFree(player.feet + V3{ 0, 0.02, 0 }, player.halfW, player.height - 0.04)) {
                        if (heroSt.rollDir != 0) { heroYaw = std::atan2(d.x, d.z); heroYawSet = true; }   // (a side roll: turned to face the wall)
                        if (heroBonk(*m, heroClipsNow, heroSt)) {
                            heroRollOn = false; player.vel.x = player.vel.z = 0;
                            if (settings.screenShake > 0) camShake = std::max(camShake, 0.35f);
                            GameSnd(&PlayerSounds::land, SND_MOVEMENT, 1.4f);   // (a thud; its own sound later)
                        }
                    }
                }
            }
            heroCarried = false;
            if (heroRollOn) { c.push = true; c.pushVel = heroRollVel; c.jump = false; }
            else if (heroStepOn && player.onGround && heroCombat.move != Move::None && (heroStepVel != 0 || heroCombat.piece != Piece::Windup)) { heroCarried = c.push = true; c.pushVel = V3{ std::sin(heroYaw), 0, std::cos(heroYaw) } * heroStepVel; }   // (stepping into the swing)
        }
        heroJumpPrev = jumpDown; heroDodgePrev = dodgeDown; heroCrouchKeyPrev = crouchKey;
        if (playMode) HudStaminaStep((float)dt, heroSprint && std::hypot(player.vel.x, player.vel.z) > 1.0);   // (stamina: sprinting drains it, a pause brings it back)
    }

void App::HeroCamera(V3& eye, V3& fwd) {   // behind and above the hero's head, looking where the mouse looks; a wall in between pulls it in
        double dt = std::clamp((double)ImGui::GetIO().DeltaTime, 0.0, 0.1);
        V3 head = player.feet + V3{ 0, std::max(0.3, player.eyeH) * 0.97, 0 };   // (crouched: lower)
        double cp = std::clamp(player.pitch, -1.25, 1.1);
        V3 d{ std::sin(player.yaw) * std::cos(cp), std::sin(cp), std::cos(player.yaw) * std::cos(cp) };
        aimZoom += ((heroBow.aiming() || heroBow.stage == BowState::Release ? 1.f : 0.f) - aimZoom) * (float)std::min(1.0, dt * 9);   // (aiming the bow: closer, over his left shoulder)
        double camD = heroCamDist + (std::min((double)heroCamDist, 1.9) - heroCamDist) * aimZoom;
        V3 side{ -std::cos(player.yaw), 0, std::sin(player.yaw) };   // (the camera's left)
        V3 want = head - d * camD + V3{ 0, 0.45 - 0.2 * aimZoom, 0 } + side * (0.55 * aimZoom);
        V3 e = want - head; double L = std::sqrt(e.x * e.x + e.y * e.y + e.z * e.z); e = e * (1 / std::max(1e-6, L));
        Hit h; if (world->raycast(head, e, L, h)) want = head + e * std::max(0.3, h.t - 0.3);
        if (!heroCamSet) { heroCamEye = want; heroCamSet = true; }
        if (zoneRun.stage == ZoneRun::In) { eye = heroCamEye = zoneEye; fwd = Norm(d); return; }   // (running into a loading zone: the camera stays behind)
        { V3 q = want - head; double ql = length(q); if (ql > 1e-3) want = head + q * (ZoneCamera(head, q * (1 / ql), ql) / ql); }
        V3 dv = want - heroCamEye; double dd = std::sqrt(dv.x * dv.x + dv.y * dv.y + dv.z * dv.z);
        if (dd > 6) heroCamEye = want;                                        // (a teleport, a respawn: straight there)
        else heroCamEye = heroCamEye + dv * std::min(1.0, dt * 16);           // (follows quickly, never jerky)
        { V3 c = heroCamEye - head; double cl = std::sqrt(c.x * c.x + c.y * c.y + c.z * c.z);   // (and never stays behind a wall it slid past)
          if (cl > 1e-3) { Hit h2; V3 cd = c * (1 / cl); if (world->raycast(head, cd, cl, h2)) heroCamEye = head + cd * std::max(0.3, h2.t - 0.3); heroCamEye = head + cd * std::min(length(heroCamEye - head), ZoneCamera(head, cd, cl)); } }
        eye = heroCamEye; fwd = Norm(d);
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

std::vector<std::string> App::Breakers() { return { "", "Bomb" }; }   // (what can break a marked block: anything; or bombs only - the sword and the hero's other things come with the combat)

std::string App::BreakerLabel(const std::string& b) { return b.empty() ? "Anything that hits it" : b == "Bomb" ? "Bombs only" : b == "Missile" ? "Missiles only (any kind)" : b == "Charged shot" ? "Charged shots only" : b + " only"; }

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
                 "Click a cable to change it; right click one to take it down.\nIn play it swings when the hero walks through it - and its end sparks if it is live.");
            return;
        }
        ImGui::SeparatorText("New cables");
        ImGui::Text("Looks like: %s", (cableTool.block.empty() ? HeldBlockName() + " (the held block)" : cableTool.block).c_str());
        if (!cableTool.block.empty()) { ImGui::SameLine(); if (ImGui::SmallButton("Follow the held block##cb")) cableTool.block.clear(); }
        else { ImGui::SameLine(); if (ImGui::SmallButton("Keep this one##cb")) cableTool.block = HeldBlockName(); }
        CableLook(cableTool);
        Hint("Left click a wall where it starts, then where it goes (more clicks: more nodes, it hangs between each). Right click: hung. Ctrl: on a quarter-block grid.\n"
             "It takes the look of the block in your hand (T, pick a block, T back). Click a cable to change it; right click one to take it down.\n"
             "In play it sways when the hero walks through it.");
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

void App::UpdateCables(double dt) {   // play: the hero and the wind move them
        if (cables.cables.empty()) return;
        double t = animTime; V3 feet = player.feet; double rad = player.halfW + 0.05;
        int steps = std::clamp((int)std::ceil(dt / (1.0 / 60)), 1, 4); double h = dt / steps;
        for (const Cable& c : cables.cables) {
            CableSim& s = CableSimOf(c); Box3 b = s.bounds(); double pad = c.thick + 1.0;
            bool nearHer = feet.x > b.lo.x - pad && feet.x < b.hi.x + pad && feet.z > b.lo.z - pad && feet.z < b.hi.z + pad && feet.y < b.hi.y + pad && feet.y + player.height > b.lo.y - pad;
            if (nearHer) s.pushCapsule(feet, player.height, rad + c.thick, player.vel);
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
        if (k == "platform") return o.kind == ObjKind::Platform || o.kind == ObjKind::Contraption;
        if (k == "light") return o.kind == ObjKind::Light || o.kind == ObjKind::Particles || o.lit;
        if (k == "breakable") return o.brk.on;
        if (k == "chest") return o.kind == ObjKind::Chest;
        if (k == "lever") return o.kind == ObjKind::Lever;
        if (k == "button") return o.kind == ObjKind::Button || o.kind == ObjKind::Plate;
        if (k == "contraption") return o.kind == ObjKind::Contraption;
        if (k == "beacon") return o.kind == ObjKind::Beacon;
        if (k == "enemy") return o.kind == ObjKind::Enemy;
        return true;
    }

std::vector<std::string> App::NamesOf(const std::string& kind) const {
        std::vector<std::string> v;
        for (const WorldObject& o : objects) if (!o.name.empty() && KindFits(o, kind) && std::find(v.begin(), v.end(), o.name) == v.end()) v.push_back(o.name);
        std::sort(v.begin(), v.end()); return v;
    }

std::vector<std::string> App::KnownNames(char what) const {
        std::vector<std::string> v; auto add = [&](const std::string& n) { if (!n.empty() && std::find(v.begin(), v.end(), n) == v.end()) v.push_back(n); };
        for (const WorldObject& o : objects) {
            if (what == 'k') { if (o.kind == ObjKind::Pickup && o.pickup.type == PickupType::Key) add(o.pickup.name); if (o.kind == ObjKind::Door) add(o.door.key); if (o.kind == ObjKind::Chest || o.kind == ObjKind::Lever || o.kind == ObjKind::Button || o.kind == ObjKind::Plate) { add(o.use.key); for (const ChestItem& c : o.use.items) if (c.what == 1) add(c.name); } }
            if (what == 'm' && (o.kind == ObjKind::Contraption || o.kind == ObjKind::Plate || o.kind == ObjKind::Button || o.kind == ObjKind::Lever || o.kind == ObjKind::Door)) add(o.name);
            if (what == 'c' && o.kind == ObjKind::Pickup && o.pickup.type != PickupType::Health) add(o.pickup.name);
            if (what == 'p' && o.kind == ObjKind::Pickup) add(o.pickup.type == PickupType::Health ? "Health" : o.pickup.name);
        }
        if (what == 'f') for (const EventCard& c : events) { for (auto& i : c.ifs) if (i.kind == If::FlagOn || i.kind == If::FlagOff) add(i.name); for (auto& d : c.dos) if (d.kind == Do::FlagOn || d.kind == Do::FlagOff) add(d.text); }
        if (what == 'k') for (const EventCard& c : events) for (auto& d : c.dos) if (d.kind == Do::GiveKey) add(d.text);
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
        if (n.number && std::string(n.numberLabel) == "place") { next(); int pl = (int)std::lround(num); if (ImGui::DragInt("##num", &pl, 0.05f, 0, 32, pl ? "place %d" : isWhen ? "any place" : "the next place")) { num = (float)pl; ch = true; } }
        else if (n.number) { next(); std::string f = std::string("%.1f ") + (std::string(n.numberLabel) == "seconds" ? "s" : n.numberLabel); ch |= ImGui::DragFloat("##num", &num, 0.1f, 0, 10000, f.c_str()); }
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
                if (d.kind == Do::SetQuest) {   // the quest's name and its objective (the HUD shows both under the minimap)
                    float w2 = (ImGui::GetContentRegionAvail().x - btn - sp * 2) * 0.5f;
                    ImGui::SameLine(); ImGui::SetNextItemWidth(w2); ch |= ImGui::InputTextWithHint("##qn", "quest name", &d.target);
                    ImGui::SameLine(); ImGui::SetNextItemWidth(w2); ch |= ImGui::InputTextWithHint("##qo", "objective (one line)", &d.text);
                }
                else if (d.kind == Do::PlayMusic) { ImGui::SameLine(); ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - btn); { SoundUse u; u.file = d.text; if (MusicEdit("evmus", u)) { d.text = u.file; ch = true; } } }
                else { inlineTextHint = d.kind == Do::Countdown ? "label (Escape!)" : nullptr;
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

