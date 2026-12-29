// app_twin.cpp : part of App (app.h) - the finished Shifter's own mouse and keyboard in play (twin.h): what it sees of the hero, what it has
// learned about him, its body by the hero's rules, and what its shield, its parry and its rolls do to his blows.
#include "app.h"

HeroSeen App::HeroAsSeen() const {   // what can be seen of him (never his keys, nor what he has left of his breath)
        HeroSeen h; h.pos = player.feet; h.vel = player.vel; h.yaw = heroYaw; h.move = heroCombat.move; h.piece = heroCombat.piece; h.t = heroCombat.t; h.swing = heroCombat.swing;
        h.rolling = heroSt.rolling; h.rollDir = heroSt.rollDir; h.rollWay = heroRollDir; h.blocking = heroCombat.guard == CombatState::Block || heroCombat.guard == CombatState::BlockHit; h.parrying = heroCombat.guard == CombatState::Parry; h.parryOver = heroCombat.guard == CombatState::ParryRecover;
        h.drinking = heroSt.over >= 0 && heroSt.overDrink; h.aiming = heroBow.aiming() || heroCast.busy(); h.helpless = heroSt.shot == HeroShot::Stagger || heroSt.shot == HeroShot::Knockdown || heroSt.shot == HeroShot::Lying || heroSt.shot == HeroShot::GetUp; return h;
    }
TwinRules App::TwinsRules(double px) const {
        const PlayerRules& p = playRules; TwinRules r; r.walk = p.walkSpeed; r.sprint = p.sprintSpeed; r.target = p.targetSpeed; r.stamina = p.maxStamina; r.regen = p.staminaRegen; r.delay = p.staminaDelay; r.roll = p.costRoll; r.backstep = p.costBackstep; r.light = p.costLight; r.heavy = p.costHeavy; r.bash = p.costBash; r.run = p.costSprint;
        r.limits = true; r.two = HeroTwoHanded(); r.shield = !r.two && !HeroShield().empty(); r.pxBlocks = px; return r;
    }
bool App::TwinOn(const WorldObject& o, EnemyRt& r, const MeshModel& m) {   // it plays by its own hand now (not lying, not staggered, not in a finisher)
        const EnemyState st = r.run.st; bool on = isShifter(o.id) && shiftForm >= 3 && shiftSet.wits > 0 && r.run.set && (st == EnemyState::Idle || st == EnemyState::Notice || st == EnemyState::Chase || st == EnemyState::Guard || st == EnemyState::Attack || st == EnemyState::Home);
        auto h = meshModels.find(game.player.bodyModel); on = on && h != meshModels.end() && h->second.parts.size() == m.parts.size() && twinFits(h->second);
        if (!on) { if (!r.own.empty()) { r.own.clear(); r.run.active = false; if (r.twin) r.twin->stop(); } return false; }
        if (r.own.empty()) { r.run.cut = true; r.twinAt = r.pos; } return true;
    }
void App::TwinsWatch(double dt) {   // once a frame: what he just began, and at what moment: they all learn from it. From his other fights too: it has always watched him
        if (play.dead() || player.flying) { heroWatch = ActWatch{}; return; } const WorldObject* foe = nullptr; const EnemyRt* by = nullptr; double best = 1e9; bool own = false;
        for (const WorldObject& o : objects) {   // whom he fights: one of them before all others, else the nearest who is at him
            if (o.kind != ObjKind::Enemy) continue; auto it = enemyRt.find(o.id); if (it == enemyRt.end() || !it->second.run.set || ShifterWatches(o)) continue; const EnemyRt& r = it->second; const bool mine = r.twin && !r.own.empty(); const double d = length(r.pos - player.feet);
            if (!mine && (!r.run.awake() || r.run.hidden || d > 9)) continue; if (own && !mine) continue; if (mine == own && d >= best) continue; own = mine; best = d; foe = &o; by = &r;
        }
        const bool stands = shiftRun.st == ShifterRun::Watch && enemyRt.count(kShifterId) > 0; if (!by && stands) { by = &enemyRt[kShifterId]; best = length(by->pos - player.feet); }   // (nobody to fight: it sees how he moves, all the same)
        if (!by) { heroWatch = ActWatch{}; return; } Deed a; if (!heroWatch.step(HeroAsSeen(), by->pos, dt, a)) return;
        const EnemyDef* d = foe ? enemyBook.find(foe->enemy.type) : nullptr; const float w = own || (foe && isShifter(foe->id)) ? 1.f : stands ? kSeenWatching : kSeenElsewhere;
        habits.saw(own ? by->twin->moment(best) : d ? enemyMoment(*d, by->run, best) : Moment::Far, a, w); if (heroWatch.waited >= 0 && foe) habits.rhythm(heroWatch.waited, w);
    }
void App::TwinStep(const WorldObject& o, EnemyRt& r, const EnemyDef& d, const EnemySenses& s, V3& goal, double& angle, double px, double dt) {
        const MeshModel& hm = meshModels.at(game.player.bodyModel); const TwinRules R = TwinsRules(px); const CombatClips great = R.two ? greatswordClips(&hm) : CombatClips{}; static const double LATE[kDifficulties] = { 0.34, 0.28, 0.22, 0.19, 0.16, 0.13 }, WITS[kDifficulties] = { 0.5, 0.7, 0.9, 1, 1, 1 }; const int lv = std::clamp(journeyHard, 0, kDifficulties - 1);
        if (!r.twin) { r.twin = std::make_shared<Twin>(); r.twin->start(hm, heroClips, R.two ? great : combatClips, R, o.id * 31 + (uint32_t)(shiftRun.rnd() * 65536)); } Twin& t = *r.twin;
        EnemyRun& q = r.run; q.t += dt; q.sinceHit += dt; q.calm = std::max(0.0, q.calm - dt); if (q.calm <= 0 && q.sinceHit > 2.5) q.flinches = 0; if (q.sinceHit > 3) q.poise = std::max(0.f, q.poise - (float)dt * enemyPoise(d, q) * 0.25f);   // (as enemyStep does)
        q.sounds = 0; q.died = q.leap = q.back = false; q.st = EnemyState::Guard; q.clip = d.prefix + "guard"; q.atk = 0; q.part = 0;
        TwinSenses e; e.me = r.pos; e.vel = dt > 1e-5 ? (r.pos - r.twinAt) * (1 / dt) : V3{ 0, 0, 0 }; if (length(e.vel) > 20) e.vel = { 0, 0, 0 }; r.twinAt = r.pos; e.heading = r.heading; e.hero = HeroAsSeen(); e.sees = s.sees; e.alive = s.heroAlive; e.may = s.mayAttack; e.start = !s.together || s.start; e.together = s.together; e.goal = goal; e.ring = s.ring; e.arc = s.arc; e.drift = s.drift; e.late = LATE[lv]; e.wits = shiftSet.wits * WITS[lv];
        const int was = t.cut.swing; t.mind(hm, R, e, habits, dt); r.own = t.move(hm, heroClips, R, e, q, dt); if (t.cut.swing != was) { q.swing++; q.sounds |= 1u << EnemyDef::Swing; }
        if (t.flee) { V3 away{ r.pos.x - player.feet.x, 0, r.pos.z - player.feet.z }; const double l = std::max(1e-6, std::hypot(away.x, away.z)); const V3 to = r.pos + away * (3 / l); goal = enemyStraight(*world, r.pos, to) ? to : r.pos + V3{ away.z, 0, -away.x } * (3 * t.strafe / l); }
        if (q.face) angle = std::remainder(angle + t.aim, 360.0);
        if (!q.face && q.ahead > 0) { const double ph = q.ct; q.ct += dt; if (std::floor(ph / 0.36) != std::floor(q.ct / 0.36)) q.sounds |= 1u << EnemyDef::Step; }
    }
bool App::TwinTakes(EnemyRt& r, Move by, float& dmg, float& stagger, V3 from) {   // false: his blow (Move::None: an arrow, a spell) comes to nothing
        if (r.own.empty() || !r.twin) return true; Twin& t = *r.twin; if (t.body.invulnerable) return false;
        V3 to{ from.x - r.pos.x, 0, from.z - r.pos.z }; const double l = std::max(1e-6, std::hypot(to.x, to.z)), h = r.heading * 3.14159265358979 / 180; const bool ahead = (to.x * std::sin(h) + to.z * std::cos(h)) / l > 0.2; const V3 at = r.pos + to * (0.5 / l) + V3{ 0, 1.2, 0 };
        auto sparks = [&](int n, uint32_t col) { ParticleSettings ps; ps.rate = 0; ps.burst = n; ps.life = 0.35f; ps.spread = 180; ps.speed = 5; ps.gravity = -8; ps.size0 = 0.06f; ps.size1 = 0.01f; ps.glow = 4; ps.shape = PShape::Spark; SpawnFx(ps, at, { 0, 1, 0 }, col); };
        if (t.cut.parryWindow && ahead && by != Move::None && !isShieldMove(by)) { sparks(34, 0xB08CFF); ClipEvent("parry_works", at); HeroHitReact(std::max(1.f, playRules.maxHealth) * 0.2f, r.pos, true); twinParries++; return false; }   // (his blade knocked away: he staggers, as it would)
        if (!t.cut.blocking || !ahead) return true;
        if (by == Move::RiseSlam || by == Move::Counter || by == Move::Charge) { sparks(26, 0xFFD890); t.stam.spend(t.stam.value * 0.6f); combatCancel(t.cut); t.cut.guard = CombatState::Off; t.blockT = 0; t.plan = Twin::Look; return true; }   // (no guard stops these)
        const float cost = by == Move::Bash ? 45.f : stagger * 0.55f + 6; sparks(12, 0xFFD890); twinBlocks++;
        if (by == Move::Bash || t.stam.value < cost) { t.stam.spend(std::min(cost, t.stam.value)); if (t.stam.value <= 0.5f) { enemyParried(r.run); return false; } combatCancel(t.cut); t.cut.guard = CombatState::Off; t.blockT = 0; t.plan = Twin::Look; dmg *= 0.5f; return true; }   // (pushed aside; out of breath: down on its knee)
        t.stam.spend(cost); combatBlockHit(t.cut); return false;
    }
void App::TwinBash(EnemyRt& r) {   // its shield into him: his own shield is pushed aside
        if (heroSt.invulnerable || playerInvuln > 0) return; const V3 d{ player.feet.x - r.pos.x, 0, player.feet.z - r.pos.z }; const double l = std::max(1e-6, std::hypot(d.x, d.z)), h = r.heading * 3.14159265358979 / 180; if (l > 1.55 || std::fabs(player.feet.y - r.pos.y) > 1.2 || (d.x * std::sin(h) + d.z * std::cos(h)) / l < 0.6) return;
        r.struck = r.run.swing; if (heroCombat.blocking) { stam.spend(30); combatCancel(heroCombat); heroCombat.guard = CombatState::Off; heroCombat.wBlock = 0; } HurtPlayer(shiftSet.trueDamage * twinDamage(Move::Bash), r.pos, "something with your face");
    }
