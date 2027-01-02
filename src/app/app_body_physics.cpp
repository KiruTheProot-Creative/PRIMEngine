// app_body_physics.cpp : part of App (app.h) - the hero's body, being hurt, physics, breakable objects and their pieces
#include "app.h"
#include <functional>
#include <random>




Box3 App::PlayerBox() const { return { { player.feet.x - player.halfW, player.feet.y, player.feet.z - player.halfW }, { player.feet.x + player.halfW, player.feet.y + player.height, player.feet.z + player.halfW } }; }

void App::HeroHitNumbers(Move mv, float& dmgMul, float& stunMul, std::string& use, bool behind, bool stunned) const {   // a hit's damage and stun (as multipliers of the move's own), and what it trains
        bool bash = isShieldMove(mv); const ItemDef* wi = items.find(bag.eq[EquipSlot::Weapon]);
        std::string ln = wi ? Lower(wi->line) : std::string(); bool two = ln.find("two-handed") != std::string::npos || ln.find("two handed") != std::string::npos;
        use = bash ? "shield" : two ? "hit_two_handed" : "hit_one_handed";
        float dm = 1, sm = 1;
        if (!bash && wi && wi->kind == ItemKind::Weapon && wi->st.damage > 0 && moveDamage(mv) > 0) {   // (the weapon's damage, its share by the move; its stagger against a light hit's 20)
            dm = bag.weaponDamage(items, *wi) * moveFactor((int)mv) / moveDamage(mv);
            if (wi->st.stagger > 0) sm = wi->st.stagger / 20.f;
        }
        dmgMul = dm * (bash ? 1.f : 1 + SkillFx(two ? "damage_two_handed" : "damage_one_handed") / 100); stunMul = sm * (1 + (bash ? SkillFx("bash_stun") : SkillFx("stagger")) / 100);
        dmgMul *= HeroHitExtra(mv, two, behind, stunned, stunMul); if (mv == Move::Spin && heroCombat.full) { dmgMul *= 1.5f; stunMul *= 1.4f; }   // (the spin, fully gathered)
    }
float App::HeroBlock(float dmg, V3 from, bool hasFrom) {   // behind his raised shield, a hit from in front: the shield's block % kept off it, paid for in stamina; what gets through
        if (!heroCombat.blocking || dmg <= 0 || !hasFrom) return dmg;   // (from nowhere - a trap, an event: a shield can't be in its way)
        const ItemDef* sh = items.find(bag.eq[EquipSlot::Support]); float pct = sh && !HeroTwoHanded() ? sh->st.block : 50.f;   // (a shield from the Player window, not an item: half)
        { V3 to = from - player.feet; to.y = 0; double l = std::sqrt(to.x * to.x + to.z * to.z); if (l > 1e-3 && (to.x * std::sin(heroYaw) + to.z * std::cos(heroYaw)) / l < -0.2) return dmg; }   // (from behind: not blocked)
        float kept = dmg * (1 - blockTakes(pct)), cost = (kept * 0.8f + 4) * std::max(0.1f, 1 + (SkillFx("block_stamina") + (HeroTwoHanded() ? SkillFx("block_stamina_two_handed") : 0)) / 100);
        if (skillWeb.on() && heroCombat.guard == CombatState::Block && heroCombat.gt <= (4 + SkillFx("late_block_window")) / 24.f) { cost *= 0.5f; stam.value = std::min(stam.max, stam.value + SkillFx("late_block_stamina")); ClipEvent("parry_works", player.feet + V3{ std::sin(heroYaw) * 0.5, 1.2, std::cos(heroYaw) * 0.5 }, 0.6f); }   // (raised at the last moment: half the price)
        if (stam.value < cost && Learned("rooted") && !heroGuardBroke) { heroGuardBroke = true; cost = stam.value; }   // (Rooted: one blow too many does not break it - until he has his breath back)
        if (stam.value < cost) { float part = std::max(0.f, stam.value) / std::max(1.f, cost); kept *= part; stam.spend(stam.value); combatCancel(heroCombat); heroCombat.guard = CombatState::Off; Toast("Guard broken"); }   // (out of breath: the guard breaks, the rest of the blow gets through)
        else { stam.spend(cost); combatBlockHit(heroCombat); }
        SkillUse("shield"); if (!clipSounds.clips.count(heroCombatClips.blockHit)) GameSnd(&PlayerSounds::hurt, SND_MOVEMENT);   // (else the block's own sound, on its clip)
        return dmg - kept;
    }
void App::HurtPlayer(float dmg, V3 from, const std::string& by, uint32_t striker, float feel) {
        if (!playMode || play.dead() || deathFin.which >= 0 || playerInvuln > 0 || dmg <= 0) return;
        if (SceneOn()) return;
        if (heroSt.invulnerable) return;   // (in the middle of a roll: nothing hurts)
        dmg = HeroBlock(dmg, from, true); if (dmg <= 0.01f) return;
        if (striker && play.health - dmg * playRules.damageTaken <= 0 && BeginDeathFinisher(striker, "defeated by " + by)) return;   // (sure to kill: past his roll, his parry and his shield)
        play.health -= dmg * playRules.damageTaken; play.hurtFlash = 0.4; playerInvuln = 0.8f; ClipEvent("hero_is_cut", player.feet + V3{ 0, 1.1, 0 }); if (play.health > 0) GameSnd(&PlayerSounds::hurt, SND_MOVEMENT);
        if (play.health > 0) HeroHitReact(dmg * playRules.damageTaken * difficultyFelt(journeyHard) * feel, from, true);
        V3 k = player.feet - from; k.y = 0; double l = std::sqrt(k.x * k.x + k.z * k.z); if (l > 1e-3) { player.vel.x += k.x / l * 6; player.vel.z += k.z / l * 6; } player.vel.y = std::max(player.vel.y, 4.0); player.onGround = false;
        if (play.health <= 0) { play.health = 0; static std::string why; why = "defeated by " + by; play.cause = why.c_str(); }
    }



void App::HeroHitReact(float dmg, V3 from, bool hasFrom) {   // a hit he felt: a light one jolts his upper body from its side; a heavy one staggers him; a very heavy one knocks him down (Lorey's v27)
        const PlayerRules& r = game.player; auto mi = meshModels.find(r.bodyModel); if (mi == meshModels.end() || heroLedge) return;
        float frac = dmg / std::max(1.f, playRules.maxHealth) / (1 + (SkillFx("poise") + (heroCast.busy() ? SkillFx("poise_casting") : 0)) / 100);
        if (heroCombat.move == Move::Spin && heroCombat.piece != Piece::Strike && heroCombat.piece != Piece::Recover) combatCancel(heroCombat);   // (hit while he gathers light: it is lost)
        if (Learned("vow_stone") && frac < 0.35f) return;
        int kind = 0;
        if (frac >= 0.35f) kind = 5; else if (frac >= 0.18f) kind = 4;
        else if (hasFrom) {
            V3 to = from - player.feet; to.y = 0; double l = std::sqrt(to.x * to.x + to.z * to.z);
            if (l > 1e-3) { V3 fw{ std::sin(heroYaw), 0, std::cos(heroYaw) }, rt{ fw.z, 0, -fw.x }; double f = (to.x * fw.x + to.z * fw.z) / l, s = (to.x * rt.x + to.z * rt.z) / l;
                kind = std::fabs(f) >= std::fabs(s) ? (f >= 0 ? 0 : 1) : (s > 0 ? 3 : 2); }
        }
        if (heroHit(mi->second, heroClipsNow, heroSt, kind) && kind >= 4) { combatCancel(heroCombat); bowCancel(heroBow); heroResting = false; player.vel.x *= 0.15; player.vel.z *= 0.15; player.vel.y = std::min(player.vel.y, 1.5); }   // (the clip carries him back, not the knock)
    }
bool App::HeroNearCheckpoint(V3* at) const {   // a checkpoint (shrine) within reach (2 blocks, about his height)
        for (const WorldObject& o : objects) if (o.kind == ObjKind::Checkpoint && !Gone(o)) { V3 d = o.pos - player.feet; if (d.x * d.x + d.z * d.z < 4 && std::fabs(d.y) < 2.5) { if (at) *at = o.pos; return true; } }
        return false;
    }
void App::HeroStartRest() {   // kneeling at the shrine: rest_enter, rest_loop (healed, saved), any key: rest_exit
        const PlayerRules& r = game.player; auto mi = meshModels.find(r.bodyModel); if (mi == meshModels.end() || !player.onGround || heroLedge || heroResting) return;
        V3 cp; if (!HeroNearCheckpoint(&cp)) return;
        if (!heroRest(mi->second, heroClipsNow, heroSt, true)) { return; }
        heroResting = true; heroRestHealed = false; heroRestT = 0; heroRestAt = cp; combatCancel(heroCombat); bowCancel(heroBow);
        V3 d = cp - player.feet; if (d.x * d.x + d.z * d.z > 1e-4) heroYaw = std::atan2(d.x, d.z);   // (facing the shrine)
        player.vel = { 0, 0, 0 }; if (heroDraw.stage != WeaponDraw::Away) heroDraw.putAway();
    }
void App::HeroRestStep(double dt) {
        if (!heroResting) return;
        heroRestT += dt;
        if (!heroRestHealed && (heroSt.shot == HeroShot::Rest || heroRestT > 0.7)) {   // (kneeling: all back, the journey saved, he comes back here)
            EnemiesReturn(); ShifterRested(); heroRestHealed = true; play.health = playRules.maxHealth; stam.value = stam.max; mana = playRules.maxMana;
            playSpawn = player.feet; playYaw = player.yaw;
            shrineTo.clear(); for (const WorldObject& o : objects) if (o.kind == ObjKind::Checkpoint && length(o.pos - heroRestAt) < 1e-6) { const WorldObject at = o; ShrineRested(at); break; }   // (its burst of light; found)
            if (journeySlot >= 0) SaveJourney(nullptr);
        }
        if (heroRestT > 1.0 && (heroAnyHeld || (heroUseHeld && heroRestHealed && shrineTo.empty())))   // (Use: the other shrines, if there are any; PlayKeys)
            { const PlayerRules& r = game.player; auto mi = meshModels.find(r.bodyModel); if (mi != meshModels.end()) heroRest(mi->second, heroClipsNow, heroSt, false); heroResting = false; }
        if (heroSt.shot != HeroShot::RestEnter && heroSt.shot != HeroShot::Rest && heroSt.shot != HeroShot::RestExit && heroRestT > 0.2) heroResting = false;
    }

bool App::HeroTouches(const Box3& b, double grow) const {   // some part of him, as he is posed now, touches the box (without his model: his upright box)
        if (heroBoxes.empty() || !heroAnimOn) return Overlaps(b, player.feet, player.halfW, player.height, grow);
        const V3 g{ grow, grow, grow }, mv = player.feet - heroBoxesFeet; Box3 o{ b.lo - g - mv, b.hi + g - mv };   // (moved on since he was posed)
        if (length(mv) > 3) return Overlaps(b, player.feet, player.halfW, player.height, grow);                     // (somewhere else altogether: a teleporter)
        for (const BodyBox& p : heroBoxes) if (bodyBoxTouches(p, o)) return true;
        return false;
    }
bool App::HeroStretched() const { return heroSwim != 0 || heroSt.shot == HeroShot::Knockdown || heroSt.shot == HeroShot::Lying || heroSt.shot == HeroShot::GetUp; }
void App::HeroRoom(const MeshModel& m, double dt) {   // swimming or lying: his head and his feet need room as well, not only the box round his middle
        if (!playMode || !world || player.flying || heroLedge || !HeroStretched()) return;
        V3 head{ 0, 0, 0 }, foot{ 0, 0, 0 }; int nh = 0, nf = 0;
        for (const BodyBox& b : heroBoxes) { const std::string& n = m.parts[b.part].name; if (n == "head") { head = b.c; nh = 1; } else if (n == "l_foot" || n == "r_foot") { foot = foot + b.c; nf++; } }
        std::vector<V3> ends; if (nh) ends.push_back(head); if (nf) ends.push_back(foot * (1.0 / nf)); if (ends.empty()) return;
        const double half = heroSwim ? 0.17 : std::min(0.17, player.halfW * 0.6); V3 mid = player.feet + V3{ 0, 0.25, 0 }, d = bodyRoom(*world, mid, ends, half);
        if (heroSwim == 2 && heroMoveHeld) {   // under water, his head at the rim of a gap he fits through: he slips up or down into it instead of stopping there
            V3 to{ player.vel.x, 0, player.vel.z }; if (length(to) < 0.1) to = V3{ std::sin(heroYaw), 0, std::cos(heroYaw) }; to = to * (1 / length(to)); double dy = 0; if (bodySlip(*world, mid, ends, 0.25, to, 0.5, dy)) d = V3{ 0, dy, 0 };
        }
        if (heroSwim != 2) d.y = 0;   // (on the surface the water holds him, on the ground the ground)
        double l = length(d); if (l < 1e-4) return;
        double most = (d.x == 0 && d.z == 0 && heroSwim == 2 ? 3 : 8) * dt; if (l > most) d = d * (most / l);
        V3 v = d; bool ground = player.onGround; player.feet = world->moveBox(player.feet, v, player.halfW, player.height, 1, ground, 0, 0);
        if (d.x * player.vel.x < 0) player.vel.x = 0; if (d.z * player.vel.z < 0) player.vel.z = 0; if (d.y * player.vel.y < 0) player.vel.y = 0;
    }
void App::DrawHitbox(ImDrawList* dl) {   // F4: his hitbox (each part of him), and the plain box he walks with
        if (!heroBoxes.empty()) {
            const V3 mv = player.feet - heroBoxesFeet;
            for (const BodyBox& b : heroBoxes) {
                V3 q[8]; for (int i = 0; i < 8; i++) q[i] = b.c + mv + b.x * ((i & 1) ? 1.0 : -1.0) + b.y * ((i & 2) ? 1.0 : -1.0) + b.z * ((i & 4) ? 1.0 : -1.0);
                const int e[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
                for (auto& k : e) Line3D(dl, q[k[0]], q[k[1]], IM_COL32(120, 255, 150, 255));
            }
        }
        Box3 w = PlayerBox(); DrawBox3(dl, w.lo, w.hi, IM_COL32(255, 200, 90, 110));
    }

void App::UpdateBody(double dt) {   // the hero's body model, posed by the hero animator (heroanim.h), whole (third person)
        struct Steps { std::vector<std::pair<const char*, double>> v; const char* now = "his pose"; std::chrono::steady_clock::time_point t = std::chrono::steady_clock::now();   // (a slow one is named: which part of it)
            void next(const char* n) { const auto q = std::chrono::steady_clock::now(); v.push_back({ now, std::chrono::duration<double, std::milli>(q - t).count() }); t = q; now = n; }
            ~Steps() { next(""); double all = 0; for (auto& k : v) all += k.second; if (all < 15) return; std::sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.second > b.second; }); std::string s; for (size_t i = 0; i < v.size() && i < 4; i++) { char b[80]; snprintf(b, sizeof b, "%s%.0f ms %s", i ? ", " : "", v[i].second, v[i].first); s += b; } LogW("The hero's update took long: " + s); } } steps;
        heroLanternOn0 = heroLanternOn; bodyReady = false; heroAnimOn = false; heroLanternOn = false;
        const PlayerRules& r = game.player; if (r.bodyModel.empty() || player.flying || play.dead()) return;
        GpuModel(r.bodyModel); auto mi = meshModels.find(r.bodyModel); if (mi == meshModels.end() || mi->second.raw.empty()) return; const MeshModel& m = mi->second;
        {   // he faces the way he walks (turning quickly, the short way round); standing still, he keeps facing where he was
            heroWalkedT = heroMoveHeld ? 0.f : heroCarried ? 9.f : heroWalkedT + (float)dt;
            if (!heroYawSet) { heroYaw = player.yaw; heroYawSet = true; }
            if (heroBow.aiming() || heroBow.stage == BowState::Release) {   // (the bow up: his legs stay planted and his upper body turns to the aim; past 45 degrees his feet turn after it)
                double tw = std::remainder(player.yaw - heroYaw, 2 * 3.14159265358979), lim = 45 * 3.14159265358979 / 180;
                if (std::fabs(tw) > lim) heroYaw += (std::fabs(tw) - lim) * (tw > 0 ? 1 : -1) * std::min(1.0, dt * 10);
            }
            else if (heroLocked) {   // (locked on: he faces the target - a training dummy in view - else where the camera looks)
                V3 tp; double want = player.yaw; if (HudTargetPos(tp)) want = std::atan2(tp.x - player.feet.x, tp.z - player.feet.z);
                double dyaw = std::remainder(want - heroYaw, 2 * 3.14159265358979); heroYaw += dyaw * std::min(1.0, dt * 14); }
            else heroYaw = turnToWalk(heroYaw, player.vel, heroWalkedT < 0.25f, heroRollOn || heroCarried, dt);   // (a quick tap of a key: he finishes turning)
        }
        V3 fw{ std::sin(heroYaw), 0, std::cos(heroYaw) }, rt{ fw.z, 0, -fw.x };
        double standH = std::max(0.3f, r.height), k = r.bodyScale > 0 ? r.bodyScale : standH / std::max(0.05, m.sy);
        HeroInput hi; hi.fwd = dot(player.vel, fw); hi.side = dot(player.vel, rt); hi.vy = player.vel.y; hi.onGround = player.onGround; hi.crouch = heroCrouch; hi.lockedOn = heroLocked; hi.sprinting = heroSprint; hi.ledge = heroLedge;
        hi.moveInput = heroMoveHeld; hi.anyInput = heroAnyHeld; hi.shimmy = heroShimmy; hi.own = heroLedge == 4 ? &heroClimb.pose : nullptr; hi.swim = heroSwim; hi.swimFast = heroSprint && heroSwim;
        if (player.onGround || heroLedge) { hi.fallBlocks = std::max(0.0, heroFallTop - player.feet.y); heroFallTop = player.feet.y; }   // (how far he came down: a long fall lands hard)
        else { heroFallTop = std::max(heroFallTop, player.feet.y); hi.fallBlocks = heroFallTop - player.feet.y; }
        hi.pxBlocks = k / 16.0; hi.dt = (float)dt;   // (his speed counted in model pixels, so each clip's feet keep up)
        // the clips for what he has drawn (Lorey's v26): sword and shield ss_, the sword alone sw_, else the base ones; a change crossfades
        const bool two = HeroTwoHanded();
        std::string set = HeroArmed(WeaponKind::Sword) ? (two ? "gs_" : HeroArmed(WeaponKind::Shield) ? "ss_" : "sw_") : "";
        {   // (v27: the staff, the wand and the bow have a guard and its locked-on moves; not locked on, their guard rides on his upper body)
            std::string g = HeroArmed(WeaponKind::Staff) ? "st_" : HeroArmed(WeaponKind::Wand) ? "wd_" : HeroArmed(WeaponKind::Bow) ? "bow_" : "";
            if (!g.empty() && m.findClip(g + "guard") < 0) g.clear();
            const bool carry = !g.empty() && m.findClip(g + "walk") >= 0;   // (v34: they have their own relaxed idle, walk, run and sprint - nothing to lay over)
            if (!g.empty()) heroGuardSet = g;
            if (!g.empty() && (heroLocked || carry)) set = g;
            heroGuardW = std::clamp(heroGuardW + (float)dt * (!g.empty() && !heroLocked && !carry ? 7.f : -7.f), 0.f, 1.f);
        }
        bool weaponMoves = heroHasWeaponMoves(m, set); if (!weaponMoves) set.clear();
        heroClipsNow = heroClipSet(m, heroClips, set, heroLocked);
        {   // (v34) nothing drawn and nobody to fight: he looks around after a while; out of stamina and standing still: hands on his knees until some of it is back
            hi.relaxed = playMode && set.empty() && heroDraw.stage == WeaponDraw::Away && !heroLocked && !heroResting && !FinisherOn() && !heroCast.busy() && !talk.on;
            if (stam.value <= 1) heroWinded = true; else if (stam.value >= stam.max * 0.6f) heroWinded = false;
            hi.winded = playMode && heroWinded;
        }
        if (heroClipsNow.guardJumps != heroGuardJumps) { heroGuardJumps = heroClipsNow.guardJumps; if (heroSt.wAir > 0.01f) { heroSetFrom = heroPoseLast; heroSetXf = 0; } }   // (locking on or letting go in mid-air: a short blend)
        if (set != heroSetNow) { heroSetFrom = heroPoseLast; heroSetXf = 0; heroSetNow = set; }
        if (heroLedge) { heroSetXf = 1; heroGuardW = 0; }   // (on a ledge or climbing: his hands are free at once - those clips stand elsewhere, a change of set mustn't blend into them)
        heroStair = player.onGround && !heroLedge && !heroSwim && !stairClips.clips.empty() ? stairsAt(*world, player.feet) : StairSpot{};
        hi.stairs = stairClips.clips.empty() ? nullptr : &stairClips; hi.stair = heroStair.kind; hi.stairWay = stairWay(heroStair, player.vel); hi.stairU = heroStair.s * hi.stairWay;
        std::vector<double> pose = heroPose(m, heroClipsNow, heroSt, hi);
        if (heroSetXf < 1 && heroSetFrom.size() == pose.size()) {
            heroSetXf = std::min(1.f, heroSetXf + (float)dt / 0.25f); float k = heroSetXf * heroSetXf * (3 - 2 * heroSetXf);
            std::vector<double> f = heroSetFrom; heroPoseMix(m, f, pose, k); pose = f;
        }
        if (heroGuardW > 0 && !heroGuardSet.empty()) {   // the weapon's guard on his upper body (torso and up)
            int gc = m.findClip(heroGuardSet + "guard");
            if (gc >= 0) {
                heroGuardT += (float)dt; std::vector<double> gp = m.pose(gc, std::fmod(heroGuardT, std::max(0.05f, m.clips[gc].length)));
                int torso = bowTorso(m);
                for (size_t i = 0; i < pose.size() && i < gp.size(); i += 9) {
                    int part = (int)(i / 9); bool up = false; for (int q = part, g2 = 0; q >= 0 && g2 < 64; q = m.parts[q].parentPart, g2++) if (q == torso) { up = true; break; }
                    if (up) partMix(&pose[i], &gp[i], heroGuardW, m.parts[part].order);
                }
            }
        }
        heroPoseLast = pose;
        steps.next("sword and shield");
        {   // sword and shield: the stance, attacks, block, parry, bash (over the hero animator's pose)
            CombatInput ci; ci.armed = HeroArmed(WeaponKind::Sword); ci.shield = HeroArmed(WeaponKind::Shield);
            bool caster = HeroArmed(WeaponKind::Staff) || HeroArmed(WeaponKind::Wand);
            if (caster && playMode && heroKeyAttack && !heroCastKeyPrev && !FinisherOn()) CastReadied();   // (a staff or a wand: Attack casts the readied spell)
            heroCastKeyPrev = heroKeyAttack;
            ci.attack = heroKeyAttack && !HeroBowWeapon() && !caster; ci.block = heroKeyBlock; ci.parry = heroKeyParry; ci.bash = heroKeyBash; ci.moving = heroSt.wMove; ci.dt = (float)dt;   // (with a bow, Attack draws the bow instead)
            const bool guardJump = heroClipsNow.guardJumps && (heroSt.wAir > 0.01f || heroSt.shot == HeroShot::JumpStart || heroSt.shot == HeroShot::Land);   // (v49: the jump out of the stance has its own guard, legs and all)
            if (guardJump) { heroCombat.wGuard = std::max(0.f, heroCombat.wGuard - (float)dt * 12); heroCombat.tGuard = 0; }
            ci.stance = (!weaponMoves || heroLocked) && !guardJump;   // (with Lorey's weapon-movement clips: the raised guard only locked on; else their relaxed carry)
            if (heroLedge || heroSwim || heroSt.rolling) { ci.attack = ci.block = ci.parry = ci.bash = false; ci.armed = ci.armed && !heroLedge && !heroSwim; }
            if (heroSt.rolling && heroSt.rollDir != 2 && heroKeyAttack && !heroRollAtk) heroRollCut = Learned(two ? "gs_rise_slam" : "rise_slam") && HeroArmed(WeaponKind::Sword) && !heroLedge && !heroSwim; heroRollAtk = heroKeyAttack;   // (Attack in a roll: the slam, once he is round)
            if (heroSt.rolling && heroSt.rollDir != 2) { heroSinceRoll = 0; afterRollT = 1.5f; const float L = heroSt.shotClip >= 0 && heroSt.shotClip < (int)m.clips.size() ? m.clips[heroSt.shotClip].length : 16 / 24.f; if (heroRollCut && heroSt.shotT >= L * 0.75f) { heroSt.shot = HeroShot::None; heroSt.shotW = 0; heroSt.rolling = heroSt.invulnerable = false; heroSt.rollMove = 0; ci.attack = true; heroRollCut = false; } } else heroRollCut = false;
            ci.afterRoll = heroSinceRoll < 0.25f; ci.sprinting = heroSprint && player.onGround && std::hypot(player.vel.x, player.vel.z) > 2; ci.pace = std::max(1.f, (float)(std::hypot(player.vel.x, player.vel.z) / (k / 16.0) / 90)); ci.speed = 1 + SkillFx(two ? "swing_speed_two_handed" : "swing_speed_one_handed") / 100;
            if (heroCombat.move == Move::Charge || heroCombat.move == Move::SprintCut) ci.pace = heroPace; else heroPace = ci.pace;
            if (playMode && !stam.can(1, playRules.staminaLimits)) { ci.attack = ci.attack && heroCombat.move != Move::None; ci.bash = false; }   // (out of stamina: no new attack)
            if (two && HeroArmed(WeaponKind::Sword)) { ci.shield = true; ci.parry = ci.bash = false; }   // (a greatsword blocks with its blade)
            CombatClips cc = two ? greatswordClips(&m) : combatClips; HeroLearnedMoves(cc, two);   // (the raised guard of the set that plays: the sword alone has its own sw_guard, not the shield's)
            if (weaponMoves && !set.empty() && m.findClip(set + "guard") >= 0) cc.guard = set + "guard";
            heroCombatClips = cc; if (!heroLedge && !FinisherOn()) combatUpdate(m, cc, heroCombat, ci, pose);
            if (playMode && heroCombat.move == Move::Charge && heroCombat.piece == Piece::Hold) stam.spend((float)dt * playRules.costSprint * std::max(0.f, 1 + SkillFx("bash_stamina") / 100));
            heroStepOn = playMode && heroCombat.move != Move::None && combatSteps(m) && !heroLedge && !FinisherOn();   // (v30: the attack's own steps - the clips play in place)
            heroStepVel = heroStepOn && dt > 1e-5 ? HeroStepLimit(heroCombat.stepPx * k / 16.0) / dt : 0;
            if (playMode && heroCombat.move != Move::None && heroCombat.swing != heroSwingSeen) HeroSwingBegins();
            if (playMode && heroCombat.move != Move::None && (heroCombat.swing != heroSwingSeen || heroCombat.move != heroMoveSeen)) {   // an attack started (or turned heavy): its stamina
                bool newSwing = heroCombat.swing != heroSwingSeen; const PlayerRules& pr = playRules;
                float light = pr.costLight, heavy = pr.costHeavy;   // (the worn weapon's stamina per swing, if it has one: heavy swings take 1.8 times it)
                if (const ItemDef* wi = items.find(bag.eq[EquipSlot::Weapon]); wi && wi->st.swingStamina > 0) { light = wi->st.swingStamina; heavy = wi->st.swingStamina * 1.8f; }
                { const float k2 = std::max(0.1f, 1 + (SkillFx("swing_stamina") + (two ? SkillFx("swing_stamina_two_handed") : 0)) / 100); light *= k2; heavy *= k2; }
                const bool big = isCharged(heroCombat.move) || heroCombat.move == Move::RiseSlam; float cost = big ? heavy : isShieldMove(heroCombat.move) ? pr.costBash * std::max(0.1f, 1 + SkillFx("bash_stamina") / 100) : light;
                if (!newSwing && isCharged(heroCombat.move) && !isCharged(heroMoveSeen)) cost = std::max(0.f, heavy - light);
                if (newSwing || isCharged(heroCombat.move)) stam.spend(cost);
                heroSwingSeen = heroCombat.swing; heroMoveSeen = heroCombat.move;
            }
        }
        steps.next("bow, casting, finisher");
        if (HeroBowWeapon()) {   // the bow: draw, aim, loose (over the pose); his upper body turned to the aim
            BowInput bi; bi.armed = HeroArmed(WeaponKind::Bow) && !heroLedge && !heroSwim && !heroSt.rolling && !FinisherOn(); bi.attack = heroKeyAttack && !heroSt.rolling; bi.idleOff = m.findClip("bow_guard") >= 0;
            bi.guard = heroLocked && m.findClip("bow_guard") >= 0; bi.letDown = heroKeyLower;
            bi.canShoot = !HeroAmmo().empty() || !playMode; bi.pitchDeg = (float)(std::clamp(player.pitch, -1.2, 1.2) * 180 / 3.14159265358979);
            bi.twistDeg = (float)(std::remainder(player.yaw - heroYaw, 2 * 3.14159265358979) * 180 / 3.14159265358979) * bowTwistSign; bi.moving = heroSt.wMove; bi.dt = (float)dt;
            if (bi.attack && !heroBow.attackPrev && bi.armed && !bi.canShoot) Toast("No arrows in the pack");
            if (playMode && !stam.can(1, playRules.staminaLimits) && heroBow.stage == BowState::Idle) bi.attack = false;   // (out of stamina: no new draw)
            if (heroBow.stage == BowState::Draw || heroBow.stage == BowState::Nock) bi.dt *= 1 + SkillFx("draw_speed") / 100;
            bowUpdate(m, bowClips, heroBow, bi, pose);
            if (heroBow.started && playMode) { const ItemDef* wi = items.find(bag.eq[EquipSlot::Weapon]); stam.spend((wi && wi->st.swingStamina > 0 ? wi->st.swingStamina : playRules.costLight) * std::max(0.f, 1 + SkillFx("draw_hold_stamina") / 100)); }
            if (!bowHasClips(m, bowClips) && heroKeyAttack && !bladeWarned) { bladeWarned = true; Toast("The hero's model has no bow clips (bow_draw, bow_aim, bow_release): they come with Lorey's animation file"); }
        } else heroBow = BowState{};
        {   // casting (Lorey's v27): the cast over his upper body (only the torso, head and casting arm with a weapon in the other hand); the spell goes on its frame
            bool left = heroCast.busy() ? heroCast.left : HeroArmed(WeaponKind::Wand);
            CastInput cin; cin.dt = (float)dt; cin.moving = heroSt.wMove; cin.pitchDeg = (float)(std::clamp(player.pitch, -1.2, 1.2) * 180 / 3.14159265358979);
            cin.weaponOther = left ? HeroArmed(WeaponKind::Shield) : (HeroArmed(WeaponKind::Sword) || HeroArmed(WeaponKind::Staff) || HeroArmed(WeaponKind::Bow));
            if (heroLedge || heroSwim || heroSt.locked || heroSt.rolling) castCancel(heroCast);
            if (heroCast.busy()) cin.dt *= 1 + SkillFx("cast_speed") / 100;
            castUpdate(m, castClips, heroCast, cin, pose);
            if (heroCast.fire && playMode) if (const SpellDef* sd = spellBook.find(heroCastSpell)) SpellFire(*sd, heroCastPower);
        }
        if (heroFin.which >= 0 && heroFin.which < (int)finishers.size()) {   // a finisher: his clip alone (it moves its own root); he stands where it began
            const FinisherDef& fd = finishers[heroFin.which]; int hc2 = m.findClip(fd.hero);
            float rate = 1;   // (Lorey's timing: a hit stop holds the moment, slow motion around the cut)
            if (heroFin.stopLeft > 0) { heroFin.stopLeft -= (float)dt; rate = 0; } else rate = fd.speedAt(heroFin.t * 24);
            heroFin.prevT = heroFin.t; heroFin.t += (float)dt * rate; heroFin.rate = rate;
            for (const auto& hs : fd.hitStops) if (heroFin.prevT * 24 < hs.first && heroFin.t * 24 >= hs.first) heroFin.stopLeft = hs.second / 24.f;
            { float fr = heroFin.t * 24; finFlash = fd.flashAt(fr); if (settings.screenShake > 0) camShake = std::max(camShake, fd.shakeAt(fr) * 2.f); }
            player.feet = heroFin.feet; player.vel = { 0, 0, 0 }; heroYaw = heroFin.yaw;
            if (hc2 >= 0) pose = poseBetween(m, hc2, std::min(heroFin.t, heroFin.L));
            if (heroFin.t >= heroFin.L) {   // done: he stands where the clip left him; the victim is finished
                V3 fw2{ std::sin(heroFin.yaw), 0, std::cos(heroFin.yaw) }; double pxb = k / 16.0;
                V3 rt2{ fw2.z, 0, -fw2.x };   // (his right; z is behind him)
                V3 to = heroFin.feet - fw2 * (fd.endPx.z * pxb) + rt2 * (fd.endPx.x * pxb);
                if (world->boxFree(to, player.halfW, player.height)) player.feet = to;
                if (auto dr = dummyRt.find(heroFin.victim); dr != dummyRt.end()) dr->second.d.finished(); else EnemyFinished(heroFin.victim);
                HeroFinished();
                heroFin = FinisherRun{}; heroCombat = CombatState{}; finFlash = 0;
            }
        }
        steps.next("where he looks");
        HeroLooks(m, pose, dt);
        if (deathFin.which >= 0) DeathFinPose(m, pose, dt);   // (an enemy finishes him)
        steps.next("the clips' sounds");
        HeroClipSounds(m, dt);
        steps.next("weapons, IK, his corners");
        heroRollOn = heroSt.rolling; heroRollVel = heroSt.rolling && dt > 1e-5 ? heroRollDir * (heroSt.rollMove / dt) : V3{ 0, 0, 0 };
        heroAnimOn = true;
        std::vector<char> ikOn(m.ik.size(), 0);   // an IK chain bends its limb when the animation moves its target away from where it rests
        for (size_t q = 0; q < m.ik.size(); q++) { int tg = m.ik[q].target; if (tg >= 0 && (size_t)tg * 9 + 2 < pose.size()) ikOn[q] = std::fabs(pose[tg * 9]) + std::fabs(pose[tg * 9 + 1]) + std::fabs(pose[tg * 9 + 2]) > 1e-4; }
        heroDraw.update((float)dt * (Learned("skirmisher") ? 1.5f : 1.f));
        struct Carried { const WeaponDef* w; const MeshModel* m; };   // what he carries, and his arms reaching back for them (drawing, putting away)
        std::vector<Carried> carried; std::vector<MeshReach> reach;
        for (const std::string* nm : { &HeroSword(), &HeroShield() }) {   // (the worn items' weapons, else the Player window's)
            if (nm->empty()) continue;
            auto wd = std::find_if(game.weapons.begin(), game.weapons.end(), [&](const WeaponDef& w) { return w.name == *nm; }); if (wd == game.weapons.end()) continue;
            auto wm = meshModels.find(wd->model); if (wm == meshModels.end()) continue;
            carried.push_back({ &*wd, &wm->second }); GpuModel(wd->model);
            MeshReach rr; if (heroDraw.reachWeight() > 0 && weaponReach(m, pose, *wd, heroDraw.reachWeight(), rr, &ikOn)) reach.push_back(rr);
        }
        if (heroLedge == 4) {   // his hands and feet on their holds
            WorldObject on; on.model = r.bodyModel; on.kind = ObjKind::Prop; on.scale = k; on.pos = heroClimb.drawAt; on.yaw = heroClimb.drawYaw * 180 / 3.14159265358979 + r.bodyTurn;
            climbReach(heroClimb, *world, m, on, &ikOn, dt, HeroClimbSize(m), reach);
        }
        std::vector<MeshVert> v = m.posedFrom(pose, &ikOn, &reach);
        WorldObject at; at.model = r.bodyModel; at.kind = ObjKind::Prop; at.yaw = heroYaw * 180 / 3.14159265358979 + r.bodyTurn;
        at.pos = player.feet; at.scale = k;
        {   // on a slope his collision box rests on its uphill edge: he is drawn standing on the ground under his middle
            double want = 0; Hit gh;
            if (player.onGround && !heroLedge && !heroSwim && world->raycast(player.feet + V3{ 0, 0.3, 0 }, { 0, -1, 0 }, 1.0, gh)) {
                double drop = player.feet.y - gh.py, ny = hitNormal(gh).y; if (drop > 0 && drop <= (ny > 0.4 && ny < 0.999 ? player.halfW * 2.1 : player.halfW * 1.1) + 0.02) want = drop;
            }
            heroSink += (want - heroSink) * std::min(1.0, dt * 20); at.pos.y -= heroSink;
            if (heroStair.kind && heroSt.wStair > 0) at.pos.y += (heroStair.line - at.pos.y) * heroSt.wStair;   // on stairs he glides along the line through the middles of the treads (his clip lifts each foot onto its step)
            // a step up or down (a slab, the edge of a flight): his box jumps onto it in one frame, he himself is lifted softly
            const double moved = at.pos.y - heroDrawnY, most = std::hypot(player.vel.x, player.vel.z) * dt * 1.1 + std::fabs(player.vel.y) * dt + 0.12; heroDrawnY = at.pos.y;
            if (heroLedge || heroSwim || std::fabs(moved) > 0.75) heroLift = 0; else if (std::fabs(moved) > most) heroLift = std::clamp(heroLift - moved, -0.65, 0.65);
            at.pos.y += heroLift; heroLift *= std::exp(-dt / 0.045);
        }
        if (heroLedge == 4) { at.pos = heroClimb.drawAt; at.yaw = heroClimb.drawYaw * 180 / 3.14159265358979 + r.bodyTurn; }   // (climbing)
        else if (heroLedge) { at.pos = heroLedgeAt.edge; at.yaw = heroLedgeAt.yaw * 180 / 3.14159265358979 + r.bodyTurn; }   // (the ledge clips are posed from the edge)
        {   // swimming: the model's origin sits below his swimming box; under water he tilts up and down about his hips (Lorey: origin + 29.6 px)
            float want = 0;
            if (heroSwim) {
                at.pos.y -= heroSwimLift;
                double hs = std::hypot(player.vel.x, player.vel.z);
                if (heroSwim == 2 && heroSt.shot != HeroShot::SwimDown && heroSt.shot != HeroShot::SwimUp && hs + std::fabs(player.vel.y) > 0.2)
                    want = (float)std::clamp(std::atan2(player.vel.y, hs) * 180 / 3.14159265358979, -70.0, 70.0) * heroSt.wUnder;
            }
            heroSwimPitch += (want - heroSwimPitch) * (float)std::min(1.0, dt * 4);
            if (!heroSwim && !heroSt.diving) heroSwimPitch = 0;
            if (std::fabs(heroSwimPitch) > 0.01f && k > 0) {
                double a = at.yaw * 3.14159265358979 / 180, pz = std::sin(heroYaw) * std::sin(a) + std::cos(heroYaw) * std::cos(a);   // (his forward, in the model: its tilt turns it up for a positive pitch)
                double hip = 29.6 * k / 16; ModelFrame fr = m.frame(); V3 l = fr.pivot + V3{ 0, hip / k, 0 }, want3 = at.pos + V3{ 0, hip, 0 };
                at.pitch = heroSwimPitch * (pz >= 0 ? 1 : -1);
                at.pos = at.pos + (want3 - objectPoint(at, fr, l));
            }
        }
        steps.next("hitbox");
        heroBoxes = bodyBoxes(m, pose, &ikOn, &reach, at); heroBoxesFeet = player.feet;   // his hitbox, as he is drawn
        {   // taking hold of an edge: the last bit to it is a quick pull, not a jump
            V3 mid = at.pos; for (const BodyBox& b : heroBoxes) if (m.parts[b.part].name == "torso") mid = b.c;
            const bool edge = heroLedge >= 1 && heroLedge <= 3;
            if (edge && !heroEdgePrev && length(heroMidPrev - mid) < 1.5) heroPull = heroMidPrev - mid;
            if (!edge) heroPull = { 0, 0, 0 };
            heroEdgePrev = heroLedge != 0;
            at.pos = at.pos + heroPull; for (BodyBox& b : heroBoxes) b.c = b.c + heroPull;
            heroMidPrev = mid + heroPull; heroPull = heroPull * std::exp(-dt / 0.045);
        }
        HeroRoom(m, dt);
        steps.next("his texture");
        HeroSkinStep();   // (armor is texture: his own with the worn sets on it)
        steps.next("to the card");
        UploadMeshVerts(bodyFull, m, v, HeroLook(m)); bodyFull.mesh = true; bodyFull.tex = heroSkinSRV ? heroSkinSRV : GpuModel(r.bodyModel).tex;
        bodyAt = at; bodyReady = true; if (deathFin.which >= 0) FinisherBlood(deathFins[deathFin.which], m, pose, at, deathFin);
        steps.next("the lantern");
        LanternStep(m, pose, at, &ikOn, &reach, dt);
        steps.next("weapons in place, root motion");
        heroWeapons.clear();   // where they are: put away, in his hand, or on the way between (turning about the grip in his hand)
        bool swordOut = false, shieldOut = false, bowOut = false;
        for (const Carried& c : carried) {
            WorldObject away, hand; double k2 = heroDraw.toHand();
            bool a1 = placeWeapon(m, pose, at, c.w->sheath, *c.m, c.w->grip, away, &ikOn, &reach), a2 = k2 > 0 && placeWeapon(m, pose, at, c.w->hand, *c.m, c.w->grip, hand, &ikOn, &reach);
            if (a1 && a2) heroWeapons.push_back(blendWeapon(*c.m, away, hand, c.w->grip, k2)); else if (a2) heroWeapons.push_back(hand); else if (a1) heroWeapons.push_back(away);
            if ((a1 || a2) && k2 >= 0.999) {   // in his hand: where its blade (or the shield) is, for hits
                const WorldObject& wo = heroWeapons.back();
                if (c.w->kind == WeaponKind::Sword && length(c.w->bladeTip - c.w->bladeBase) > 1e-6) { bladeNow[0] = weaponPoint(*c.m, wo, c.w->bladeBase); bladeNow[1] = weaponPoint(*c.m, wo, c.w->bladeTip); swordOut = true; }
                if (c.w->kind == WeaponKind::Shield) { shieldNow = weaponPoint(*c.m, wo, { c.m->sx * 8, c.m->sy * 8, c.m->sz * 8 }); shieldOut = true; }
                if (c.w->kind == WeaponKind::Bow) { bowGripNow = weaponPoint(*c.m, wo, c.w->grip); bowOut = true; }
            }
        }
        bladeHas = swordOut; shieldHas = shieldOut; bowHas = bowOut; DeathArms();
        auto bp = [&](V3 q) { return objectPoint(at, m.frame(), V3{ (q.x - m.lo.x) * m.unitScale, (q.y - m.lo.y) * m.unitScale, (q.z - m.lo.z) * m.unitScale }); };
        if (bowTwistFor != r.bodyModel) {   // (which way his torso and his root turn in the world for a + turn of their bones: measured once on his own model)
            bowTwistFor = r.bodyModel;
            auto sign = [&](int tp) -> float {
                if (tp < 0) return 1.f;
                std::vector<double> p0 = m.pose(-1, 0), p1 = p0; p1[(size_t)tp * 9 + 4] += 20;
                V3 j = m.jointRest(tp), f = j + V3{ 0, 0, -8 };   // (a point in front of it: the model's forward is -z)
                auto world = [&](const std::vector<double>& pp) { std::vector<V3> c2 = m.partCarry(pp, tp, { j, f }); V3 d = bp(c2[1]) - bp(c2[0]); return std::atan2(d.x, d.z); };
                return std::remainder(world(p1) - world(p0), 2 * 3.14159265358979) >= 0 ? 1.f : -1.f;
            };
            bowTwistSign = sign(bowTorso(m)); heroYawSign = sign(heroRootPart(m));
        }
        if (!heroLedge && (heroSt.rootX != 0 || heroSt.rootZ != 0 || heroSt.rootYaw != 0) && dt > 1e-6) {   // root motion (a turn, run_stop, a stagger, knocked down, getting up): the clip moves and turns him
            int rp = heroRootPart(m);
            if (rp >= 0) {
                V3 j = m.jointRest(rp); V3 d = bp(j + V3{ heroSt.rootX, 0, heroSt.rootZ }) - bp(j); d.y = 0;
                if (d.x * d.x + d.z * d.z > 1e-12) { V3 v = d * (1 / dt); bool og = player.onGround; player.feet = world->moveBox(player.feet, v, player.halfW, player.height, dt, og, 0.5, 0.6); }
            }
            heroYaw += heroSt.rootYaw * heroYawSign * 3.14159265358979 / 180;
        }
        if (heroSt.drinkNow) {   // the sip: the flask works
            ItemStats gives; if (!heroDrinkItem.empty()) bag.use(items, heroDrinkItem, gives); heroDrinkItem.clear();
            if (gives.health > 0) play.health = std::min(playRules.maxHealth, play.health + gives.health);
            if (gives.stamina > 0) stam.value = std::min(stam.max, stam.value + gives.stamina);
            if (gives.mana > 0) mana = std::min(playRules.maxMana, mana + gives.mana);
        }
        if (heroBow.loosed && playMode) ShootArrow(heroBow.power);
        if (heroCombat.active && heroCombat.move != Move::None && heroCombat.move != Move::Bash && !swordOut && !bladeWarned) {
            bladeWarned = true; Toast("The sword has no blade line yet, so it can't hit anything: Item maker > the sword > Blade: along its length");
        }
        steps.next("training dummies, arrows");
        UpdateDummies(dt);
        UpdateArrows(dt);
    }

V3 App::FoeFace(const WorldObject& o) const {   // a foe's face (his model's head; none: near the top of him)
        if (auto it = enemyRt.find(o.id); o.kind == ObjKind::Enemy && it != enemyRt.end()) {
            if (auto mi = meshModels.find(o.model); mi != meshModels.end() && !it->second.run.hidden) for (const BodyBox& b : it->second.body) if (b.part >= 0 && b.part < (int)mi->second.parts.size() && mi->second.parts[b.part].name == "head") return b.c;
            return FoePos(o) + V3{ 0, it->second.tall * 0.85, 0 };
        }
        return FoePos(o) + V3{ 0, 1.5, 0 };
    }
void App::HeroLooks(const MeshModel& m, std::vector<double>& pose, double dt) {   // locked on: his face stays on the enemy; else his head turns a little after the camera
        HeadWant w; const double PI = 3.14159265358979; const HeroShot sh = heroSt.shot;
        w.allowed = playMode && !FinisherOn() && !heroLedge && !heroSwim && !heroResting && !scene.on && !talk.on && !play.dead() && !heroSt.rolling
            && (sh == HeroShot::None || sh == HeroShot::JumpStart || sh == HeroShot::Land || sh == HeroShot::RunStop || sh == HeroShot::LandRun || sh == HeroShot::CrouchEnter || sh == HeroShot::CrouchExit || sh == HeroShot::Turn);
        if (heroLocked && heroLockId) for (const WorldObject& o : objects) if (o.id == heroLockId) {
            const V3 d = FoeFace(o) - (player.feet + V3{ 0, playRules.height * 0.9, 0 }); const double l = std::hypot(d.x, d.z);
            if (l > 0.25) { w.foe = true; w.foeYaw = (std::atan2(d.x, d.z) - heroYaw) * 180 / PI; w.foePitch = std::atan2(d.y, l) * 180 / PI; } break; }
        const bool busy = heroBow.aiming() || heroBow.stage == BowState::Release || heroCombat.move != Move::None;   // (aiming, swinging: his clip looks where it goes)
        w.follow = busy || heroLocked ? 0 : game.player.headFollow; w.camYaw = (player.yaw - heroYaw) * 180 / PI; w.camPitch = (player.pitch + 0.2) * 180 / PI;   // (the camera hangs a little above him: that much down is straight ahead)
        headLook(m, pose, heroHead, w, game.player.bodyTurn, dt);
    }

double App::HeroBodyScale() const {
        const PlayerRules& r = game.player; auto mi = meshModels.find(r.bodyModel); if (mi == meshModels.end()) return 1;
        return r.bodyScale > 0 ? r.bodyScale : std::max(0.3f, r.height) / std::max(0.05, mi->second.sy);
    }

void App::SpawnBlood(V3 at, V3 vel, int count, double spread) {
        if (!meshModels.count("@part:blood")) { MeshModel bm = bloodDropModel(); bm.name = "@part:blood"; meshModels[bm.name] = bm; }
        GpuModel("@part:blood");
        for (int i = 0; i < count && blood.size() < 1500; i++) {
            V3 r{ (std::rand() / (double)RAND_MAX) * 2 - 1, (std::rand() / (double)RAND_MAX) * 2 - 1, (std::rand() / (double)RAND_MAX) * 2 - 1 };
            if (dot(r, r) > 1) { i--; continue; }
            float sz = (float)(0.7 + 1.0 * (std::rand() / (double)RAND_MAX)) * (float)(HeroBodyScale() / 16.0);   // (0.7 to 1.7 of his pixels: visible, not chunky)
            blood.push_back({ at + r * (0.02 * HeroBodyScale()), vel + r * spread, 4 + 3 * (std::rand() / (float)RAND_MAX), sz, false });
        }
    }

void App::FinisherBlood(const FinisherDef& fd, const MeshModel& m, const std::vector<double>& pose, const WorldObject& at, const FinisherRun& run) {   // on its frames (Lorey's events): from a bone's joint or a point on it, thrown in the hero's frame
        const V3 fw{ std::sin(run.yaw), 0, std::cos(run.yaw) }, rt{ fw.z, 0, -fw.x }; const double pxb = HeroBodyScale() / 16.0;
        auto heroDir = [&](V3 h) { return (rt * h.x + V3{ 0, h.y, 0 } + fw * -h.z) * pxb; }; auto now = [&](int f) { return run.prevT * 24 < f && run.t * 24 >= f; };
        auto spill = [&](const FinisherDef::Blood& b) {
            int bone = -1; for (int pi = 0; pi < (int)m.parts.size(); pi++) if (m.parts[pi].name == b.bone) bone = pi; if (bone < 0 || pose.size() < (size_t)(bone + 1) * 9) return;
            std::vector<double> bp = pose; for (int k2 = 6; k2 < 9; k2++) bp[bone * 9 + k2] = std::max(bp[bone * 9 + k2], 1e-3);   // (where the part is, even cut off)
            const V3 pt = b.atJoint ? m.jointRest(bone) : V3{ -b.point.x, b.point.y, b.point.z } * (1.0 / (16 * m.unitScale));   // (Blockbench's px, mirrored like the model)
            const V3 q = m.partCarry(bp, bone, { pt })[0];
            SpawnBlood(objectPoint(at, m.frame(), { (q.x - m.lo.x) * m.unitScale, (q.y - m.lo.y) * m.unitScale, (q.z - m.lo.z) * m.unitScale }), heroDir(b.vel), b.count, b.spread * pxb);
        };
        for (const FinisherDef::Blood& b : fd.blood) if (now(b.frame)) spill(b);
        if (fd.blood.empty()) for (const auto& mk : fd.marks) if (now(mk.first)) {   // (made without blood, but this one bleeds: at its blows)
            const std::string& w = mk.second; FinisherDef::Blood b; b.bone = w == "chop" ? "head" : "torso"; b.spread = 9;
            if (w == "chop" || w == "stab") { b.vel = { 0, 34, -8 }; b.count = 50; } else if (w == "cut") { b.vel = { 28, 26, -6 }; b.count = 50; } else if (w == "blade_free" || w == "break_apart") { b.vel = { 0, 22, 14 }; b.count = 32; } else continue; spill(b);
        }
        if (fd.bloodFlick >= 0 && now(fd.bloodFlick) && bladeHas) SpawnBlood(bladeNow[1], heroDir({ 0, -10, -18 }), 14, 6 * pxb);   // (he flicks it off his blade)
    }

void App::LoadFinisherData() {   // the built-in finishers, then the newest finishers*.json in the project (its folder, or models and the like inside it) on top (Lorey's cameras and events)
        finishers = finisherList(); finishersFile.clear(); finishersError.clear(); finishersLoaded = true;
        if (projectDir.empty()) return;
        std::vector<std::pair<std::string, std::string>> names;   // (name, where)
        std::function<void(const std::string&, int)> look = [&](const std::string& dir, int deep) {
            for (const VfsEntry& ve : vfsList(dir)) {
                const std::string n = fs::u8path(ve.name).filename().u8string(), l = Lower(n); if (n.empty() || n == "." || n == "..") continue;
                if (ve.dir) { if (deep < 3 && l != "worlds" && l != "saves" && l != "textures" && l[0] != '_') look(dir + "/" + n, deep + 1); continue; }
                if (l.rfind("finishers", 0) == 0 && l.size() > 5 && l.substr(l.size() - 5) == ".json") names.push_back({ n, dir + "/" + n });
            }
        };
        look(projectDir, 0);
        if (names.empty()) return;
        std::sort(names.begin(), names.end()); std::string text;
        if (!vfsRead(names.back().second, text)) { finishersError = "can't read " + names.back().first; return; }
        if (loadFinishers(text, finishers, &finishersError)) finishersFile = names.back().first; else finishers = finisherList();
    }

void App::FinisherCamera(V3& eye, V3& fwd, float& fov) {   // during a finisher: Lorey's camera (keys in the hero's frame), blended in and back out
        double dt = std::clamp((double)ImGui::GetIO().DeltaTime, 0.0, 0.1);
        const FinisherRun& run = deathFin.which >= 0 ? deathFin : heroFin; const FinisherDef* def = deathFin.which >= 0 ? &deathFins[deathFin.which] : heroFin.which >= 0 && heroFin.which < (int)finishers.size() ? &finishers[heroFin.which] : nullptr; const bool on = def && !def->camera.empty();
        if (on) {
            const FinisherDef& fd = *def; V3 p, t; float fv = 46; fd.cameraAt(run.t * 24, p, t, fv);
            V3 fw{ std::sin(run.yaw), 0, std::cos(run.yaw) }, rt{ fw.z, 0, -fw.x }; double pxb = HeroBodyScale() / 16.0;
            auto W = [&](V3 h) { return run.feet + (rt * h.x + V3{ 0, h.y, 0 } + fw * -h.z) * pxb; };
            V3 ce = W(p), tg = W(t), e = ce - tg; double L = length(e);
            if (L > 1e-3) { Hit h; V3 ed = e * (1 / L); if (world->raycast(tg, ed, L, h)) ce = tg + ed * std::max(0.25, h.t - 0.25); }   // (a wall in the way: in front of it)
            finCamEye = ce; finCamFwd = L > 1e-6 ? normalize(tg - ce) : fwd; finCamFov = fv;
            finCamW = std::min(1.f, finCamW + (float)dt / 0.15f);
        } else if (bossEnd.on) {   // a boss's defeat
            V3 ce, tg; float fv = 46; BossCamera(ce, tg, fv); V3 e = ce - tg; const double L = length(e); if (L > 1e-3) { Hit h; const V3 ed = e * (1 / L); if (world->raycast(tg, ed, L, h)) ce = tg + ed * std::max(0.4, h.t - 0.25); } finCamEye = ce; finCamFwd = normalize(tg - ce); finCamFov = fv; finCamW = std::min(1.f, finCamW + (float)dt / 0.4f);
        } else if (scene.on && scene.run.on && scene.c) {   // the scene before a boss's fight
            V3 ce, tg; float fv = 40; SceneCamera(ce, tg, fv); V3 e = ce - tg; const double L = length(e); if (L > 1e-3) { Hit h; const V3 ed = e * (1 / L); if (world->raycast(tg, ed, L, h)) ce = tg + ed * std::max(0.4, h.t - 0.25); } finCamEye = ce; finCamFwd = normalize(tg - ce); finCamFov = fv; finCamW = 1;
        } else finCamW = std::max(0.f, finCamW - (float)dt / 0.35f);
        if (finCamW <= 0) return;
        double k = finCamW * finCamW * (3 - 2 * finCamW);
        eye = eye + (finCamEye - eye) * k; fwd = normalize(fwd + (finCamFwd - fwd) * k); fov = fov + (finCamFov - fov) * (float)k;
    }

void App::UpdateDummies(double dt) {   // training dummies: hits from his blade (swept since last frame) or shield bash, their poses, the swing trail
        std::set<uint32_t> seen;
        for (WorldObject& o : objects) {
            if (o.kind != ObjKind::Dummy || Gone(o)) continue;
            auto mi = meshModels.find(o.model); FrameRef f = ModelOf(o); if (mi == meshModels.end() || !f) continue;
            seen.insert(o.id); DummyRt& r = dummyRt[o.id]; const MeshModel& m = mi->second;
            r.d.update((float)dt); r.t += (float)dt;
            if (r.d.down <= 0 && heroFin.victim != o.id) {   // (up again: back where it was placed, its head back on)
                r.moved = false;
                if (!r.cut.empty()) { r.cut.clear(); looseParts.erase(std::remove_if(looseParts.begin(), looseParts.end(), [&](const LoosePiece& lp) { return lp.owner == o.id; }), looseParts.end()); }
            }
            V3 at = r.moved ? r.pos : o.pos; Box3 b = objectBounds(o, *f); double h = b.hi.y - b.lo.y, rad = std::clamp(h * 0.17, 0.2, 0.7);
            V3 feet{ at.x + ((b.lo.x + b.hi.x) * 0.5 - o.pos.x), b.lo.y - o.pos.y + at.y, at.z + ((b.lo.z + b.hi.z) * 0.5 - o.pos.z) };
            if (heroCombat.active && heroCombat.move != Move::None && !FinisherOn()) {
                bool hit = false; V3 where = feet + V3{ 0, h * 0.6, 0 };
                if (isShieldMove(heroCombat.move)) { if (shieldHas && sphereHits(shieldNow, 0.4 * HeroBodyScale(), feet, h, rad)) { hit = true; where = shieldNow; } }
                else if (bladeHas && bladePrevHas) hit = bladeHits(bladePrev[0], bladePrev[1], bladeNow[0], bladeNow[1], feet, h, rad, &where);
                if (hit) {   // the worn weapon's numbers (its damage with his attributes, its stagger), the skill trees' ranks; the use skill the hit raises
                    float dm = 1, sm = 1; std::string use; HeroHitNumbers(heroCombat.move, dm, sm, use, false, r.d.stunned > 0); r.d.stunTime = 5 * (1 + SkillFx("stun_time") / 100);
                    if (r.d.hit(heroCombat.move, heroCombat.swing, where, std::atan2(feet.x - player.feet.x, feet.z - player.feet.z) * 180 / 3.14159265358979, dm, sm)) { SkillUse(use); HeroHitLands(heroCombat.move, &o, where); BladeSound(isShieldMove(heroCombat.move), true, where); }
                }
            }
            // its pose: the finisher's victim clip, else stunned (Lorey's enemy_stunned) or standing (idle); knocked down: the last pose it had
            std::vector<double> pose; int c = -1;
            if (heroFin.victim == o.id && heroFin.which >= 0) {
                c = m.findClip(finishers[heroFin.which].victim);
                float k = std::min(1.f, heroFin.t / 0.2f); k = k * k * (3 - 2 * k);   // (it is snapped into place over the first moment)
                r.moved = true; r.pos = heroFin.vFrom + (heroFin.vPos - heroFin.vFrom) * k; r.yaw = heroFin.vYawFrom + std::remainder(heroFin.vYaw - heroFin.vYawFrom, 360.0) * k;
                if (c >= 0) pose = poseBetween(m, c, std::min(heroFin.t, std::max(0.01f, m.clips[c].length)));
            } else if (r.d.down > 0 && !r.lastPose.empty()) pose = r.lastPose;
            else {
                c = r.d.stunned > 0 ? m.findClip("enemy_stunned") : -1; if (c < 0) c = m.findClip("idle");
                if (c >= 0) { float L = std::max(0.01f, m.clips[c].length); pose = m.pose(c, std::fmod(r.t, L)); }
            }
            if (pose.empty()) pose = m.pose(-1, 0);
            if (r.cut.size() != m.parts.size()) r.cut.assign(m.parts.size(), 0);
            if (heroFin.victim == o.id && heroFin.which >= 0 && r.lastPose.size() == pose.size()) {   // the clip cuts a part off (its size keys drop to 0: the head) - it flies off on its own
                const FinisherDef& fd = finishers[heroFin.which];
                for (size_t pi = 0; pi < m.parts.size(); pi++) {
                    double before = std::min({ r.lastPose[pi * 9 + 6], r.lastPose[pi * 9 + 7], r.lastPose[pi * 9 + 8] }), now = std::min({ pose[pi * 9 + 6], pose[pi * 9 + 7], pose[pi * 9 + 8] });
                    if (r.cut[pi] || before < 0.9 || now >= 0.9) continue;
                    r.cut[pi] = 1;
                    std::string pn = "@part:" + o.model + ":" + m.parts[pi].name;
                    if (!meshModels.count(pn)) { MeshModel pm = partModel(m, (int)pi); pm.name = pn; meshModels[pn] = pm; }
                    GpuModel(pn);
                    WorldObject bodyAt = o; bodyAt.pos = r.pos; bodyAt.yaw = r.yaw; LoosePiece lp; lp.owner = o.id;
                    if (!placePart(m, r.lastPose, bodyAt, (int)pi, meshModels[pn], lp.at)) continue;
                    V3 fw{ std::sin(heroFin.yaw), 0, std::cos(heroFin.yaw) }, rt{ fw.z, 0, -fw.x }; double pxb = HeroBodyScale() / 16.0;   // (Lorey's numbers are in the hero's frame: +x his right, -z ahead)
                    V3 cv = fd.cutVel, cs = fd.cutSpin; if (length(cv) < 1e-6) cv = { 0, 20, -10 };
                    lp.vel = (rt * cv.x + V3{ 0, cv.y, 0 } + fw * -cv.z) * pxb; lp.spin = rt * cs.x + V3{ 0, cs.y, 0 } + fw * -cs.z;
                    looseParts.push_back(lp);
                }
            }
            if (heroFin.victim == o.id && heroFin.which >= 0) { WorldObject bodyAt = o; bodyAt.pos = r.pos; bodyAt.yaw = r.yaw; FinisherBlood(finishers[heroFin.which], m, pose, bodyAt, heroFin); }
            for (size_t pi = 0; pi < r.cut.size(); pi++) if (r.cut[pi]) pose[pi * 9 + 6] = pose[pi * 9 + 7] = pose[pi * 9 + 8] = 0;   // (cut off: gone from the body at once, never shrinking)
            r.lastPose = pose;
            UploadMeshVerts(r.gpu, m, m.posedFrom(pose)); r.gpu.mesh = true; r.gpu.tex = GpuModel(o.model).tex; r.posed = true;
        }
        for (auto it = dummyRt.begin(); it != dummyRt.end();) it = seen.count(it->first) ? std::next(it) : dummyRt.erase(it);
        {   // the cut-off parts fly, fall (gravity in his pixels: about 9.8 m/s2) and bounce
            auto solid = [&](V3 p) { return SolidAt((int)std::floor(p.x), (int)std::floor(p.y), (int)std::floor(p.z)); };
            double fx = dt * (heroFin.which >= 0 ? heroFin.rate : 1.0), g = 175 * HeroBodyScale() / 16.0;   // (slow motion and hit stops slow them too)
            for (LoosePiece& lp : looseParts) if (auto pm = meshModels.find(lp.at.model); pm != meshModels.end()) loosePieceStep(lp, pm->second, fx, g, solid);
            for (BloodDrop& b : blood) {   // (blood: flies, lands and stays a while, then fades)
                b.life -= (float)fx; if (b.stuck) continue;
                b.vel.y -= g * fx; V3 n = b.pos + b.vel * fx;
                if (solid(n)) { n = b.pos; if (solid(b.pos - V3{ 0, 0.02, 0 }) || b.vel.y < 0) { n.y = std::floor(b.pos.y - 0.02) + 1.005; b.stuck = true; b.life = std::min(b.life, 6.f); } b.vel = { 0, 0, 0 }; }
                b.pos = n;
            }
            blood.erase(std::remove_if(blood.begin(), blood.end(), [](const BloodDrop& b) { return b.life <= 0; }), blood.end());
            looseParts.erase(std::remove_if(looseParts.begin(), looseParts.end(), [&](const LoosePiece& lp) { return !dummyRt.count(lp.owner); }), looseParts.end());
        }
        NpcHits(); EnemyHits();
        bladePrev[0] = bladeNow[0]; bladePrev[1] = bladeNow[1]; bladePrevHas = bladeHas;
        for (SwingPt& t : swingTrail) t.age += (float)dt;
        swingTrail.erase(std::remove_if(swingTrail.begin(), swingTrail.end(), [](const SwingPt& t) { return t.age > 0.16f; }), swingTrail.end());
        if (bladeHas && heroCombat.move != Move::None && heroCombat.move != Move::Bash && heroCombat.piece == Piece::Strike) swingTrail.push_back({ bladeNow[0], bladeNow[1], 0, heroCombat.swing });
    }

void App::DrawDummy(const WorldObject& o, int pass) {
        auto it = dummyRt.find(o.id); if (it == dummyRt.end() || !it->second.posed) { DrawObject(o, pass); return; }
        const DummyRt& r = it->second; WorldObject at = o;
        if (r.moved) { at.pos = r.pos; at.yaw = r.yaw; }
        double a = (r.d.wobYaw - at.yaw) * 3.14159265358979 / 180;   // (it rocks back the way the hit went)
        at.pitch -= r.d.wob * std::cos(a); at.roll += r.d.wob * std::sin(a);
        if (r.d.down > 0 && heroFin.victim != o.id && !r.moved) { float k = std::min(1.f, (4 - r.d.down) / 0.35f); at.pitch += 85 * k; if (FrameRef f = ModelOf(o)) at.pos.y -= f->sy * o.scale * 0.42 * k; }   // (knocked out: it tips over)
        DrawObject(at, pass, camPos, &r.gpu);
        for (const LoosePiece& lp : looseParts) if (lp.owner == o.id) DrawObject(lp.at, pass);   // (its head, cut off)
    }

bool App::StartFinisher() {   // Finisher (F) next to a stunned training dummy, facing it: the paired clips play
        if (!finishersLoaded) LoadFinisherData();
        auto bm = meshModels.find(game.player.bodyModel); if (bm == meshModels.end() || heroCombat.busy || !player.onGround) return false;
        // (when it can't start, say why: a silent F looks broken)
        auto sw = std::find_if(game.weapons.begin(), game.weapons.end(), [&](const WeaponDef& w) { return w.name == HeroSword() && w.kind == WeaponKind::Sword; });
        if (HeroSword().empty() || sw == game.weapons.end()) { Toast("A finisher needs a sword: wear a sword item that has a model (Item maker)"); return false; }
        if (!HeroArmed(WeaponKind::Sword)) { heroDraw.draw(); heroDrawIdle = 0; Toast("Drawing the sword - press " + KeyLabel(settings.keys.key[(int)Act::Finisher][0]) + " again"); return false; }
        const WorldObject* best = nullptr; double bestD = 1e9;
        V3 fw{ std::sin(heroYaw), 0, std::cos(heroYaw) };
        for (const WorldObject& o : objects) {
            if (!FoeFinishable(o)) continue;
            V3 d = FoePos(o) - player.feet; d.y = 0; double L = length(d);
            if (L < 3.0 * HeroBodyScale() + 0.5 && L < bestD && (L < 0.3 || dot(d * (1 / L), fw) > 0.2)) { best = &o; bestD = L; }
        }
        if (!best) {
            bool dummyNear = false; for (const WorldObject& o : objects) if (o.kind == ObjKind::Dummy && !Gone(o) && length(V3{ o.pos.x - player.feet.x, 0, o.pos.z - player.feet.z }) < 4) dummyNear = true;
            if (length(sw->bladeTip - sw->bladeBase) < 1e-6) Toast("The sword has no blade line yet, so it can't hit (Item maker > the sword > Blade: along its length)");
            else if (dummyNear) Toast("Stun it first: hit it until its yellow stun bar is full, then press " + KeyLabel(settings.keys.key[(int)Act::Finisher][0]) + " facing it");
            else Toast("No stunned enemy close by");
            return false;
        }
        return BeginFinisher(*best);
    }
int App::ChooseFinisher(V3 vAt, const std::vector<int>& fits) {   // one that fits the place, each in its turn
        static std::mt19937 dice{ std::random_device{}() }; const V3 d{ vAt.x - player.feet.x, 0, vAt.z - player.feet.z }; const double toward = length(d) > 1e-6 ? std::atan2(d.x, d.z) : heroYaw;
        const std::vector<Box3> keep = world->objectSolids;   // (the victim's own body is no obstacle: a training dummy is solid)
        world->objectSolids.erase(std::remove_if(world->objectSolids.begin(), world->objectSolids.end(), [&](const Box3& b) { return vAt.x > b.lo.x - 0.05 && vAt.x < b.hi.x + 0.05 && vAt.z > b.lo.z - 0.05 && vAt.z < b.hi.z + 0.05 && b.hi.y > vAt.y + 0.3 && b.lo.y < vAt.y + 2.6 && b.hi.x - b.lo.x < 3 && b.hi.z - b.lo.z < 3; }), world->objectSolids.end());
        std::vector<double> room; for (int i : fits) room.push_back(finisherRoom(*world, player.feet, toward, finishers[i])); world->objectSolids = keep;
        const int w = finisherPick(fits, room, finisherUsed, dice()); std::string s; for (size_t i = 0; i < fits.size(); i++) s += " " + finishers[fits[i]].name + " " + std::to_string((int)(room[i] * 100)) + "%"; Log("finisher: room for" + s + (w >= 0 ? "; plays " + finishers[w].name : "")); return w;
    }
bool App::BeginFinisher(const WorldObject& who) {   // on this one, whatever he holds
        const WorldObject* best = &who; const bool foe = best->kind == ObjKind::Enemy; auto bm = meshModels.find(game.player.bodyModel); if (bm == meshModels.end()) return false;
        std::vector<int> fits = FinishersFor(best->kind == ObjKind::Enemy ? enemyBook.find(best->enemy.type)->model : best->model);
        if (fits.empty()) { Toast("No finisher fits this one: the hero needs the fin_ clips (body_animations v38 or newer) and the enemy its own (skeleton_rigged_v3 or newer)"); return false; }
        if (finishersFile.empty()) LoadFinisherData();   // (put there since: found)
        if (finishersFile.empty() && !finisherNoDataSaid) { finisherNoDataSaid = true; Toast("The finisher file (finishers_v38.json) is missing in the project: no camera, blood or slow motion. Player > Body and movement > Pick the finisher data file"); }
        V3 vAt = FoePos(*best);
        const int which = ChooseFinisher(vAt, fits); if (which < 0) return false; if ((int)finisherUsed.size() <= which) finisherUsed.resize(which + 1, 0); finisherUsed[which]++;
        heroFin = FinisherRun{}; heroFin.which = which; heroFin.victim = best->id;
        const FinisherDef& fd = finishers[heroFin.which]; int hc = bm->second.findClip(fd.hero);
        heroFin.L = std::max(0.1f, bm->second.clips[hc].length); heroFin.feet = player.feet;
        V3 d = vAt - player.feet; d.y = 0; heroFin.yaw = length(d) > 1e-6 ? std::atan2(d.x, d.z) : heroYaw;
        V3 fw2{ std::sin(heroFin.yaw), 0, std::cos(heroFin.yaw) };
        heroFin.vPos = player.feet + fw2 * (fd.offPx * HeroBodyScale() / 16.0); heroFin.vPos.y = vAt.y;   // (in front of him by the clip's distance, turned to face him)
        heroFin.vFrom = vAt; heroFin.vYawFrom = best->yaw; if (foe) heroFin.vYawFrom = enemyRt[best->id].heading + 180; else if (dummyRt[best->id].moved) heroFin.vYawFrom = dummyRt[best->id].yaw;
        heroFin.vYaw = (heroFin.yaw + 3.14159265358979) * 180 / 3.14159265358979 + (foe ? 180.0 : (double)game.player.bodyTurn);
        if (foe) { EnemyRt& r = enemyRt[best->id]; r.run.st = EnemyState::Finished; r.run.t = 0; r.run.active = false; r.run.clip = fd.victim; r.run.ct = 0; r.run.cut = true; r.shove = { 0, 0, 0 }; r.off = 0; heroFin.vPos.y = r.pos.y; if (heroLockId == best->id) heroLockId = 0; }
        heroYaw = heroFin.yaw; combatCancel(heroCombat);
        return true;
    }

void App::DummyHud(ImDrawList* dl) {   // over the view: each dummy's health and stun bars, damage numbers, the finisher prompt
        DrawArrows(dl);
        const float ui = settings.uiScale;
        for (const WorldObject& o : objects) {
            if (o.kind != ObjKind::Dummy || Gone(o)) continue; auto it = dummyRt.find(o.id); if (it == dummyRt.end()) continue;
            const DummyRt& r = it->second; FrameRef f = ModelOf(o); if (!f) continue;
            V3 at = r.moved ? r.pos : o.pos; Box3 b = objectBounds(o, *f); V3 top{ at.x, at.y + (b.hi.y - o.pos.y) + 0.25, at.z };
            ImVec2 sp; bool vis = Project(top, sp);
            for (const TrainingDummy::Pop& pp : r.d.pops) {   // damage numbers float up and fade
                ImVec2 q; if (!Project(pp.at + V3{ 0, 0.3 + pp.age * 0.8, 0 }, q)) continue;
                char t[16]; snprintf(t, sizeof t, "%.0f", pp.dmg); int al = (int)(255 * std::clamp(1.2f - pp.age, 0.f, 1.f));
                dl->AddText(ImGui::GetFont(), 22 * ui, ImVec2(q.x + 1, q.y + 1), IM_COL32(0, 0, 0, al), t); dl->AddText(ImGui::GetFont(), 22 * ui, q, IM_COL32(255, 230, 120, al), t);
            }
            (void)vis; (void)sp;   // (its bars, STUNNED and the finisher prompt: the HUD, app_hud.cpp)
        }
    }

int App::HeroLook(const MeshModel& m) const {
        if (m.looks.empty()) return 0;
        if (Dressed()) if (const ItemDef* d = items.find(bag.eq[EquipSlot::Helmet])) { (void)d; return 0; }   // (a helmet on: no hair - its mask doesn't cover the hair)
        int k = Dressed() && !KeeperNow().style.empty() ? m.findLook(KeeperNow().style) : 0;   // (the journey's own)
        if (!k && !game.player.hairStyle.empty()) k = m.findLook(game.player.hairStyle);
        return k ? k : m.lookOn;
    }
double App::HeroStepLimit(double want) const {
        if (want == 0) return 0;
        const V3 fw{ std::sin(heroYaw), 0, std::cos(heroYaw) }; const double px = HeroBodyScale() / 16.0;
        if (want > 0) for (const WorldObject& o : objects) {   // a target in the way: up to sword range (Lorey's test: 22 px ahead), not into it
            if (!FoeUp(o)) continue;
            V3 d = FoePos(o) - player.feet; if (std::fabs(d.y) > 1.5) continue;
            double ahead = d.x * fw.x + d.z * fw.z, side = std::fabs(d.x * fw.z - d.z * fw.x);
            if (ahead > 0 && side < 0.8) want = std::min(want, std::max(0.0, ahead - 20 * px));
        }
        V3 at = player.feet + fw * (want + (want > 0 ? 1 : -1) * player.halfW);   // an edge: he stays on it (a step down is fine)
        if (want != 0 && world && !world->groundBelow(at, player.halfW * 0.5, 0.62)) return 0;
        return want;
    }
bool App::HeroArmed(WeaponKind k) const {   // he carries that kind of weapon, and it is in his hand
        const std::string& nm = k == WeaponKind::Shield ? HeroShield() : HeroSword(); if (nm.empty() || heroDraw.stage != WeaponDraw::Out) return false;
        auto wd = std::find_if(game.weapons.begin(), game.weapons.end(), [&](const WeaponDef& w) { return w.name == nm; });
        return wd != game.weapons.end() && wd->kind == k;
    }

void App::DrawBody(int pass, V3 cam, bool cameraView) {   // (cameraView: the camera's own picture, else a shadow or a mirror - all of him either way)
        (void)cameraView; if (titleWorldOn && titleKeeperOk) DrawObject(titleKeeperAt, pass, cam, &titleKeeperGpu); DrawFoes(pass, cam); if (mechOn && playMode) { MechDrawPicture(mechPic, pass, cam, !(cameraView && mechCockpit)); return; } if (!bodyReady || !playMode) return;
        DrawObject(bodyAt, pass, cam, &bodyFull);
        for (const WorldObject& w : heroWeapons) DrawObject(w, pass, cam);
        for (const DeathArm& a : deathArms) DrawObject(a.at, pass, cam);
        if (heroLanternOn) DrawObject(heroLantern, pass, cam);
        if (!blood.empty() && meshModels.count("@part:blood")) for (const BloodDrop& b : blood) {   // (blood drops: tiny dark red cubes, shrinking as they fade)
            WorldObject d; d.model = "@part:blood"; d.pos = b.pos; d.scale = b.size * std::min(1.f, b.life / 1.5f) * 16; d.yaw = (double)((size_t)&b % 90);
            if (d.scale > 1e-4) DrawObject(d, pass, cam);
        }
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
                if (o.phys.mode == 1 || Gone(o) || o.collide == Collide::None || isZoneKind(o.kind) || o.kind == ObjKind::Enemy || o.kind == ObjKind::Dummy) continue;
                if (o.kind == ObjKind::Door && !DoorNow(o).blocks()) continue;
                FrameRef f = ModelOf(o); if (!f) continue; WorldObject wo = PlacedNow(o);
                if (!BoxesTouch(objectBounds(wo, *f), area)) continue;
                for (const Box3& b : o.kind == ObjKind::Contraption ? turnBoxes(o, *f, GpuModel(o.model).boxes, TurnedNow(o), (area.lo + area.hi) * 0.5) : objectBoxes(wo, *f, GpuModel(o.model).boxes)) w.boxes.push_back(b);
            }
        }
        if (!player.flying && !play.dead()) {   // Samus herself: they don't go into her (a crate tipping toward her, one falling on her)
            if (HeroStretched() && !heroBoxes.empty()) { for (const BodyBox& b : heroBoxes) w.boxes.push_back(bodyBoxBounds(b)); }   // (swimming, lying: his body as it lies)
            else { Box3 pb = PlayerBox(); pb.lo.y += 0.06; w.boxes.push_back(pb); }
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
            WorldObject wo = PlacedNow(o);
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
    std::vector<WorldObject> v = objects; v.erase(std::remove_if(v.begin(), v.end(), [](const WorldObject& o) { return isShifter(o.id) || isPackFoe(o.id); }), v.end());   // (the Shifter is only there while playing)
    for (WorldObject& o : v) { auto h = physHome.find(o.id); if (h != physHome.end()) { o.pos = h->second.pos; o.yaw = h->second.yaw; o.pitch = h->second.pitch; o.roll = h->second.roll; } }   // (physics moved it: saved where it was put)
    return v;
}

bool App::SolidAt(int x, int y, int z) const {
        if (!world->loaded(x, y, z)) return true;   // (not there yet: a wall, so nothing falls out of the world)
        BlockId v = world->get(x, y, z); if (v == AIR) return false;
        const BlockDef& d = reg.get(v); return d.solid && !d.liquid;
    }
