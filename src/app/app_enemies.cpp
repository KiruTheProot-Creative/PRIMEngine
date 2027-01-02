// app_enemies.cpp : part of App (app.h) - enemies (enemy.h): the ones placed on the map live here in play (seeing, walking, fighting, dying,
// what they leave), foes in general (a training dummy or an enemy: what a blade, an arrow, a spell or the lock-on finds), the Enemies window.
#include "app.h"

void App::LoadEnemies() { enemyBook = EnemyBook{}; if (!projectDir.empty()) enemyBook.load(projectDir + "/enemies.txt"); enemySel = enemyBook.list.empty() ? -1 : 0; ShifterLoad(); LoadEnemyMoves(); }
void App::EnemiesSave() { if (!projectDir.empty()) enemyBook.save(projectDir + "/enemies.txt"); }

// ---------------------------------------------------------------- foes: training dummies and enemies alike
bool App::IsFoe(const WorldObject& o) const {   // can be fought now
        if (Gone(o)) return false;
        if (o.kind == ObjKind::Dummy) return true;
        if (o.kind != ObjKind::Enemy) return false; auto it = enemyRt.find(o.id); return it != enemyRt.end() && it->second.run.fair() && !SceneWaits(o.id);
    }
V3 App::FoePos(const WorldObject& o) const {
        if (o.kind == ObjKind::Enemy) { auto it = enemyRt.find(o.id); return it != enemyRt.end() ? it->second.run.hidden ? it->second.leftAt : it->second.pos : o.pos; }   // (in the shadows: where he was last seen)
        auto it = dummyRt.find(o.id); return it != dummyRt.end() && it->second.moved ? it->second.pos : o.pos;
    }
bool App::FoeUp(const WorldObject& o) const { if (!IsFoe(o)) return false; if (o.kind != ObjKind::Dummy) return true; auto it = dummyRt.find(o.id); return it != dummyRt.end() && it->second.d.down <= 0; }   // (a dummy: not lying down)
void App::FoeHit(const WorldObject& o, float dmg, float stun, V3 at, V3 from) {   // an arrow, a spell
        if (o.kind == ObjKind::Enemy) { if (auto it = enemyRt.find(o.id); it != enemyRt.end() && !TwinTakes(it->second, Move::None, dmg, stun, from)) return; EnemyHurt(o, dmg, stun, at, from); return; }
        auto it = dummyRt.find(o.id); if (it != dummyRt.end()) { V3 p = FoePos(o); it->second.d.hitBy(dmg, stun, at, std::atan2(p.x - from.x, p.z - from.z) * 180 / 3.14159265358979); }
    }

bool App::FoeFinishable(const WorldObject& o) const {   // stunned: a finisher is possible now
        if (Gone(o)) return false;
        if (o.kind == ObjKind::Dummy) { auto it = dummyRt.find(o.id); return it != dummyRt.end() && it->second.d.canFinish(); }
        if (o.kind != ObjKind::Enemy) return false; auto it = enemyRt.find(o.id); const EnemyDef* d = enemyBook.find(o.enemy.type); if (it == enemyRt.end() || !d) return false; auto m = meshModels.find(d->model);
        return m != meshModels.end() && enemyFinishable(*d, m->second, it->second.run);
    }
std::vector<int> App::FinishersFor(const std::string& victimModel) {   // those whose clips both of them have
        if (!finishersLoaded) LoadFinisherData(); std::vector<int> v; auto h = meshModels.find(game.player.bodyModel), m = meshModels.find(victimModel); if (h == meshModels.end() || m == meshModels.end()) return v;
        for (int i = 0; i < (int)finishers.size(); i++) if (h->second.findClip(finishers[i].hero) >= 0 && m->second.findClip(finishers[i].victim) >= 0) {
            const FinisherDef& f = finishers[i]; if (f.split || (f.weapon == "greatsword") != HeroTwoHanded() || (f.needsShield && (HeroTwoHanded() || !HeroArmed(WeaponKind::Shield)))) continue;   // (one that needs the body cut in two: not yet)
            if (skillWeb.on()) { static const std::map<std::string, const char*> learn = { { "fin_pass_hero", "fin_pass" }, { "fin_plunge_hero", "fin_plunge" }, { "fin_shieldblade_hero", "fin_shieldblade" }, { "fin_headsman_hero", "gs_finisher" } }; auto l = learn.find(f.hero); if (l != learn.end() && !Learned(l->second)) continue; }
            v.push_back(i); } return v;
    }
void App::EnemyFinished(uint32_t id) {   // the finisher is over: he lies there for good, whatever else his kind does (no rising)
        auto it = enemyRt.find(id); if (it == enemyRt.end()) return; EnemyRt& r = it->second; r.run.hp = 0; r.run.eyes = 0; r.run.dead = true; r.run.risesLeft = 0; r.run.ct = 1e6;
        for (size_t i = 0; i < objects.size(); i++) if (objects[i].id == id) { if (const EnemyDef* d = enemyBook.find(objects[i].enemy.type)) { const EnemyDef dd = *d; const WorldObject oo = objects[i]; EnemyDied(oo, dd); } break; }
    }

// ---------------------------------------------------------------- being hit, dying
float App::EnemyHurt(const WorldObject& o, float dmg, float stagger, V3 at, V3 from, bool breaks) {
        if (!ShifterMayHit(o)) return -1;   // (it was only watching: gone, or it fights now)
        auto it = enemyRt.find(o.id); const EnemyDef* d = enemyBook.find(o.enemy.type); if (it == enemyRt.end() || !d || SceneWaits(o.id)) return -1; EnemyRt& r = it->second; if (r.markT > 0) dmg *= 1 + SkillFx("mark_damage") / 100;
        V3 to{ from.x - r.pos.x, 0, from.z - r.pos.z }; const double l = std::max(1e-6, std::hypot(to.x, to.z)), h = r.heading * 3.14159265358979 / 180;
        const double fw = (to.x * std::sin(h) + to.z * std::cos(h)) / l, rt = (to.x * std::cos(h) - to.z * std::sin(h)) / l;
        const unsigned keep = r.run.sounds; const EnemyState was = r.run.st; const float took = enemyHit(*d, r.run, dmg, stagger, std::fabs(fw) >= std::fabs(rt) ? (fw >= 0 ? 0 : 1) : (rt > 0 ? 3 : 2), breaks); if (took < 0) return -1; CodexMeet(*d);
        if (took == 0 && dmg > 0 && r.run.st == EnemyState::Block) {   // on his shield: sparks, and it pushes him
            r.shove = to * (-(r.run.part == 4 ? 2.8 : 1.5) / l); ParticleSettings sp; sp.rate = 0; sp.burst = r.run.part == 4 ? 34 : 16; sp.life = 0.3f; sp.spread = 90; sp.speed = 4; sp.gravity = -8; sp.size0 = 0.05f; sp.size1 = 0.01f; sp.glow = 4; sp.shape = PShape::Spark; SpawnFx(sp, at, normalize(V3{ to.x, l * 0.4, to.z }), 0xFFD890);
            for (int k = 0; k < EnemyDef::SOUNDS; k++) if (r.run.sounds & (1u << k)) EnemySound(*d, r, k); r.run.sounds = 0; return 0;
        }
        if (was != EnemyState::Stagger && r.run.st == EnemyState::Stagger) r.run.kneelMul = 1 + SkillFx("stun_time") / 100;
        r.run.sounds |= keep; r.pops.push_back({ took, 0, at }); r.shove = to * (-(r.run.st == EnemyState::Hit || r.run.st == EnemyState::Stagger ? 2.6 : 1.0) / l);
        if (d->blood) SpawnBlood(at, normalize(V3{ -to.x, l * 0.7, -to.z }) * 1.7, r.run.down() ? 40 : 18, 0.9);
        ParticleSettings ps; ps.rate = 0; ps.burst = d->blood ? 0 : r.run.down() ? 26 : 12; ps.life = 0.45f; ps.spread = 75; ps.speed = 2.6f; ps.gravity = -9; ps.size0 = 0.07f; ps.size1 = 0.02f; ps.additive = false; ps.glow = 0; SpawnFx(ps, at, normalize(V3{ -to.x, l * 0.6, -to.z }), 0xCFC4A6);   // (chips of bone)
        for (int k = 0; k < EnemyDef::SOUNDS; k++) if (r.run.sounds & (1u << k)) EnemySound(*d, r, k); r.run.sounds = 0;
        if (r.run.died) { r.run.died = false; EnemyDied(o, *d); }
        return took;
    }
void App::EnemyDied(const WorldObject& o, const EnemyDef& d, bool now) {   // for good (until he rests): his Lumen, the events
        if (auto ar = enemyRt.find(o.id); ar != enemyRt.end() && !ar->second.arrows.empty()) { int back = 0; for (const std::string& id : ar->second.arrows) if (std::rand() % 100 < (int)SkillFx("arrow_recover")) back += bag.pack.add(items, id, 1) == 0; ar->second.arrows.clear(); if (back) Toast(back == 1 ? "An arrow pulled out" : std::to_string(back) + " arrows pulled out"); }
        evSlain.insert(o.id); if (heroLockId == o.id) heroLockId = 0; if (!now && BossFalls(o, d)) return;   // (a boss: his last scene first)
        if (d.boss) evHeld.insert(o.id);   // (a boss stays beaten, also after a rest)
        { LumenLight l; l.lumen = d.lumen; if (LumenTurns(o.id, d) && enemyRt.count(o.id)) lumenLights[o.id] = l; else LumenPay(l); }   // (his light brings them; a boss, the Shifter: at once)
        codexHas.beat(CodexKeyOf(d)); Signal(When::Defeated, o.name, d.name);
        for (const WorldObject& z : objects) {   // (a zone whose last enemy this was)
            if (z.kind != ObjKind::Trigger || isPackFoe(o.id)) continue; FrameRef f = ModelOf(z); if (!f) continue; const Box3 b = objectBounds(z, *f); bool mine = false, left = false;
            for (const WorldObject& e : objects) if (e.kind == ObjKind::Enemy && !Gone(e) && !isPackFoe(e.id) && e.pos.x >= b.lo.x && e.pos.x <= b.hi.x && e.pos.y >= b.lo.y - 0.5 && e.pos.y <= b.hi.y && e.pos.z >= b.lo.z && e.pos.z <= b.hi.z) { mine |= e.id == o.id; left |= !evSlain.count(e.id); }
            if (mine && !left) Signal(When::ZoneCleared, z.name);
        }
    }
// ---------------------------------------------------------------- the fallen turn into light (lumenlight.h)
void App::LumenPay(LumenLight& l) { if (l.paid) return; l.paid = true; if (l.lumen > 0) { bag.gold += l.lumen; Toast("+" + std::to_string(l.lumen) + " Lumen"); } }
int App::LumenOwed() const { int n = 0; for (const auto& kv : lumenLights) if (!kv.second.paid) n += kv.second.lumen; return n; }
void App::LumenSettle(bool drop) { for (auto& kv : lumenLights) LumenPay(kv.second); if (drop) { lumenLights.clear(); lumenFx.ps.clear(); } }   // (saving, another world, a rest: what is still in the air is his)
std::vector<V3> App::BodyPoints(const EnemyRt& r, const MeshModel& m, size_t want, uint32_t seed) const {   // places all over him, as he is posed now
        std::vector<V3> from; if (r.lastPose.size() != m.parts.size() * 9) return from; const std::vector<MeshVert> v = m.posedFrom(r.lastPose); const size_t tris = m.idx.size() / 3; uint32_t q = seed * 2654435761u | 1; auto rnd = [&] { q = q * 1664525u + 1013904223u; return (q >> 8) / 16777216.0; };
        std::vector<double> area(tris); double all = 0; for (size_t t = 0; t < tris; t++) { const V3 a = m.blockPos(v[m.idx[t * 3]]), b = m.blockPos(v[m.idx[t * 3 + 1]]), c = m.blockPos(v[m.idx[t * 3 + 2]]); all += length(cross(b - a, c - a)); area[t] = all; }
        for (size_t k = 0; k < want && all > 0; k++) { const size_t t = std::min(tris - 1, (size_t)(std::lower_bound(area.begin(), area.end(), rnd() * all) - area.begin())); double u = rnd(), w = rnd(); if (u + w > 1) { u = 1 - u; w = 1 - w; } const V3 a = m.blockPos(v[m.idx[t * 3]]), b = m.blockPos(v[m.idx[t * 3 + 1]]), c = m.blockPos(v[m.idx[t * 3 + 2]]); from.push_back(objectPoint(r.at, m.frame(), a + (b - a) * u + (c - a) * w)); }
        return from;
    }
void App::LumenStep(double dt) {
        const V3 chest = player.feet + V3{ 0, player.height * 0.62, 0 };
        for (auto it = lumenLights.begin(); it != lumenLights.end();) {
            LumenLight& l = it->second; auto e = enemyRt.find(it->first); if (e == enemyRt.end()) { LumenPay(l); it = lumenLights.erase(it); continue; } EnemyRt& r = e->second;
            auto mi = meshModels.find(r.at.model); const V3 mid = r.pos + V3{ 0, 0.35, 0 };
            if (!l.on) {   // he falls first (a finisher has ended already)
                const int c = mi == meshModels.end() ? -1 : mi->second.findClip(r.run.clip);
                if (heroFin.which < 0 && (r.run.st == EnemyState::Pile || r.run.st == EnemyState::Finished || c < 0 || r.run.ct >= mi->second.clips[c].length * 0.65 || l.waited > 6)) { l.on = true; r.run.eyes = 0; PlaySoundIn(SND_ENEMIES, playerSounds.lumenGlow, 1, &mid); }
            }
            const int did = l.step(dt, chest);
            if (did & LumenLight::Melt) {   // his motes: from all over him, as he lies there
                std::vector<V3> from; if (mi != meshModels.end()) from = BodyPoints(r, mi->second, std::min<size_t>(400, mi->second.idx.size() / 3 * 4), it->first);
                l.fill(from, mid, it->first);
            }
            if (did & LumenLight::Arrive) { l.paid = false; LumenPay(l); GameSnd(&PlayerSounds::lumenTaken, SND_MOVEMENT); }
            if (l.body() >= 2) { r.gone = true; r.body.clear(); }
            if (did & LumenLight::Over) it = lumenLights.erase(it); else ++it;
        }
        ParticleEmitter& em = lumenFx; em.ps.clear(); em.s.additive = true; em.s.shape = PShape::Dot; em.s.color0 = 0xFFFFFF; em.s.color1 = 0xFFA526; em.s.alpha0 = em.s.alpha1 = 1; em.s.size0 = em.s.size1 = 0.13f; em.s.glow = 1.5f; em.s.light = false; em.s.spin = 0;
        auto draw = [&](const LumenLight& of) { for (const LumenMote& m : of.motes) {   // white as they leave him, gold on their way, a short tail behind the fast ones
            if (m.taken || m.age <= 0) continue; const double v = length(m.vel); const int tail = std::min(4, (int)(v * 0.6));
            for (int k = 0; k <= tail; k++) { Particle p; p.pos = m.pos - m.vel * (0.012 * k); p.life = 1; p.age = (float)std::clamp(0.1 + m.age * 0.9, 0.1, 0.98); p.size = m.size * (float)std::min(1.0, m.age / 0.12) * (1 - 0.18f * k); em.ps.push_back(p); }
        } };
        for (const auto& kv : lumenLights) draw(kv.second); if (deathLight.on) draw(deathLight);   // (the hero's own light, on its way to his killer)
    }
void App::EnemiesReturn() {   // he rested, or came back to life: they all stand again
        LumenSettle(true); PacksClear();
        for (auto& kv : worldMem) kv.second.slain.clear(); evSlain.clear(); enemyRt.clear(); enemyEyesFx.clear(); if (heroLockId) heroLockId = 0;
    }
bool App::EnemySlotSound(const EnemyDef& d, int k, V3 at) {   // no sound of his own set: the timing file's for his model (its name, or how it begins), all of them at once
        const std::map<std::string, std::vector<std::string>>* m = nullptr; size_t n = 0; for (const auto& kv : clipSounds.enemySlots) if (kv.first.size() > n && d.model.rfind(kv.first, 0) == 0) { m = &kv.second; n = kv.first.size(); }
        if (k == EnemyDef::Block || k == EnemyDef::GuardBreak) if (const ClipSoundKind* q = clipSounds.find(k == EnemyDef::Block ? "shield_block" : "shield_bash_hit")) { PlaySoundIn(SND_ENEMIES, q->sounds, 1, &at); return true; }   // (a shield is a shield)
        if (!m) return false; auto i = m->find(enemySoundName(k)); if (i == m->end()) return false; bool any = false;
        for (const std::string& set : i->second) { if (k == EnemyDef::Hurt && set.rfind("sword_hit", 0) == 0) continue; if (const ClipSoundKind* q = clipSounds.find(set)) { PlaySoundIn(SND_ENEMIES, q->sounds, 1, &at); any = true; } } return any;   // (the blade's own sound is played by the blade)
    }
void App::EnemySound(const EnemyDef& d, const EnemyRt& r, int k) { const SoundSet& s = d.sounds[k]; V3 at = r.pos + V3{ 0, 1, 0 }; if (s.empty()) { if (EnemySlotSound(d, k, at)) return; if (k == EnemyDef::Step) NpcStepSound(r.pos); return; } PlaySoundIn(SND_ENEMIES, s, 1, &at); }

void App::EnemyHits() {   // his blade (swept since the last frame) or his shield bash against them, once a swing
        if (heroCombat.move == Move::Charge && (heroCombat.piece == Piece::Hold || heroCombat.piece == Piece::Windup) && shieldHas) for (const WorldObject& o : objects) if (IsFoe(o)) { const V3 p = FoePos(o); if (sphereHits(shieldNow, 0.55 * HeroBodyScale(), p, 1.8, 0.35)) heroCombat.touched = true; }   // (running him down)
        const bool impact = heroCombat.move == Move::RiseSlam && heroCombat.piece == Piece::Strike && heroCombat.t >= (heroCombatClips.move[(int)Move::RiseSlam].activeTo - 1) / 24.f; if (impact && heroSlamSeen != heroCombat.swing) { heroSlamSeen = heroCombat.swing; if (settings.screenShake > 0) camShake = std::max(camShake, 0.45f); if (bladeHas) { ParticleSettings ps; ps.rate = 0; ps.burst = 40; ps.life = 0.6f; ps.spread = 85; ps.speed = 3.5f; ps.gravity = -7; ps.size0 = 0.16f; ps.size1 = 0.05f; ps.additive = false; ps.glow = 0; SpawnFx(ps, bladeNow[1], { 0, 1, 0 }, 0x9A8B74); } }
        if (!heroCombat.active || heroCombat.move == Move::None || FinisherOn()) return;
        for (const WorldObject& o : objects) {
            if (o.kind != ObjKind::Enemy || !IsFoe(o)) continue; EnemyRt& r = enemyRt[o.id]; if (r.swingBy == heroCombat.swing) continue;
            V3 d = r.pos - player.feet; if (d.x * d.x + d.z * d.z > 25) continue; const double rad = 0.3; V3 where = r.pos + V3{ 0, r.tall * 0.6, 0 };
            const bool near_ = impact && bladeHas && std::hypot(bladeNow[1].x - r.pos.x, bladeNow[1].z - r.pos.z) < 1.15;   // (the slam: a ring round where the blade strikes the ground)
            const bool hit = near_ || (isShieldMove(heroCombat.move) ? shieldHas && sphereHits(shieldNow, 0.4 * HeroBodyScale(), r.pos, r.tall, rad) : bladeHas && bladePrevHas && (bladeHitsBody(r.body, bladePrev[0], bladePrev[1], bladeNow[0], bladeNow[1], 0.05, &where) || bladeHits(bladePrev[0], bladePrev[1], bladeNow[0], bladeNow[1], r.pos, r.tall, rad, &where)));   // (his bones as they are now, or the middle of him)
            if (!hit) continue; r.swingBy = heroCombat.swing;
            const V3 th{ player.feet.x - r.pos.x, 0, player.feet.z - r.pos.z }; const double hh = r.heading * 3.14159265358979 / 180; const bool behind = (th.x * std::sin(hh) + th.z * std::cos(hh)) / std::max(1e-6, length(th)) < -0.35, parried = r.run.st == EnemyState::Stagger && r.run.byParry;
            float dm = 1, sm = 1; std::string use; HeroHitNumbers(heroCombat.move, dm, sm, use, behind, r.run.st == EnemyState::Stagger || r.run.st == EnemyState::Down);
            const EnemyDef* ed = enemyBook.find(o.enemy.type); const bool breaks = isShieldMove(heroCombat.move) || HeroTwoHanded() || moveFactor((int)heroCombat.move) > 1.45f; const bool caught = enemyShielded(r.run) && !behind && !breaks; if (!caught) BladeSound(isShieldMove(heroCombat.move), !ed || ed->blood, where); float hurt = moveDamage(heroCombat.move) * dm, stag = moveStun(heroCombat.move) * sm; const Move by = heroCombat.move; if (!TwinTakes(r, by, hurt, stag, player.feet)) { if (heroCombat.move != by) return; continue; } if (EnemyHurt(o, hurt, stag, where, player.feet, breaks) == 0 && r.run.st == EnemyState::Block) continue; SkillUse(use); HeroHitLands(by, &o, where);
            if (parried && isShieldMove(by) && ed && Learned("bash_knockdown")) if (auto em = meshModels.find(ed->model); em != meshModels.end() && enemyKnock(*ed, em->second, r.run)) { r.heading = std::atan2(th.x, th.z) * 180 / 3.14159265358979; r.shove = { 0, 0, 0 }; }   // (Counterweight: over he goes)
            if (by == Move::Spin && HeroTwoHanded() && ed && !ed->boss) r.shove = r.shove * 2.4;
        }
    }

bool App::HeroCutBy(const V3 a[2], const V3 b[2]) const {   // the blade touches him as he is posed now
        if (heroBoxes.empty() || !heroAnimOn) return false; const V3 mv = player.feet - heroBoxesFeet; return bladeHitsBody(heroBoxes, a[0] - mv, a[1] - mv, b[0] - mv, b[1] - mv, 0.03);
    }
void App::EnemyStrike(const WorldObject& o, EnemyRt& r, const EnemyDef& d) {   // his blade is on the hero: rolled through, parried, blocked, or it cuts
        if (heroSt.invulnerable || playerInvuln > 0) return;   // (the same swing may still catch him after)
        CodexMeet(d); r.struck = r.run.swing; const EnemyAttack& a = d.attacks[std::clamp(r.run.atk, 0, (int)d.attacks.size() - 1)];
        V3 to{ r.pos.x - player.feet.x, 0, r.pos.z - player.feet.z }; const double l = std::max(1e-6, std::hypot(to.x, to.z)); const bool ahead = (to.x * std::sin(heroYaw) + to.z * std::cos(heroYaw)) / l > 0.2;
        if (heroCombat.parryWindow && ahead) {
            enemyParried(r.run); r.run.kneelMul = (1 + (SkillFx("parry_stun") + SkillFx("stun_time")) / 100) * (Learned("vow_cold_steel") ? 2.f : 1.f); combatParried(heroCombat); webParryMet = true; afterParryT = 4; r.shove = to * (2.2 / l); V3 at = player.feet + to * (0.5 / l) + V3{ 0, 1.2, 0 };
            ParticleSettings ps; ps.rate = 0; ps.burst = 34; ps.life = 0.35f; ps.spread = 180; ps.speed = 5; ps.gravity = -8; ps.size0 = 0.06f; ps.size1 = 0.01f; ps.glow = 4; ps.shape = PShape::Spark; SpawnFx(ps, at, { 0, 1, 0 }, 0xFFD890);
            EnemySound(d, r, EnemyDef::Stagger); ClipEvent("parry_works", at); SkillUse("shield"); return;
        }
        HurtPlayer(!r.own.empty() && r.twin ? shiftSet.trueDamage * twinDamage(r.twin->cut.move) : r.run.part > 0 && a.later > 0 ? a.later : a.damage, r.pos, d.name, o.id, a.feel);
        if (a.bodyAll) if (const ClipSoundKind* q = clipSounds.find("wolf_bite")) { const V3 at = player.feet + V3{ 0, 1, 0 }; PlaySoundIn(SND_ENEMIES, q->sounds, 1, &at); }
    }

void App::EnemiesStep(double dt) {
        if (!playMode) for (WorldObject& o : objects) if (o.kind == ObjKind::Enemy) if (const EnemyDef* d = enemyBook.find(o.enemy.type)) { o.scale = HeroBodyScale() * d->size; o.collide = Collide::None; }   // (on the map as big as he will be)
        if (!playMode) { if (!enemyRt.empty()) enemyRt.clear(); enemyEyesFx.clear(); lumenLights.clear(); lumenFx.ps.clear(); BossStep(dt); return; }
        if (enemyWorld != CurrentWorld()) { LumenSettle(true); enemyRt.clear(); enemyEyesFx.clear(); enemyWorld = CurrentWorld(); }
        const double PI = 3.14159265358979, D = PI / 180; enemyLookBudget = 1.0;
        const bool cutting = heroCombat.move != Move::None && heroCombat.move != Move::Bash, began = cutting && heroCombat.piece == Piece::Windup && (heroCombat.move != heroCutSeen || heroCombat.t < heroCutT); heroCutSeen = cutting ? heroCombat.move : Move::None; heroCutT = heroCombat.t;   // (he begins a cut)
        const double pxb = HeroBodyScale() / 16.0; std::set<uint32_t> seen;
        TwinsWatch(dt);
        // those who fight him together share one mind (enemypack.h): who goes where round him, who strikes when
        std::vector<PackFoe> foes; for (const WorldObject& o : objects) { if (o.kind != ObjKind::Enemy || Gone(o)) continue; auto it = enemyRt.find(o.id); const EnemyDef* d = enemyBook.find(o.enemy.type); if (it == enemyRt.end() || !d || !it->second.run.set) continue; foes.push_back({ o.id, it->second.pos, !it->second.own.empty() && it->second.twin && it->second.twin->cut.move != Move::None ? EnemyState::Attack : it->second.run.st, d->atOnce, enemyRing(*d, pxb * d->size), d->call }); }
        const V3 lk = player.forward(); const bool open = (heroSt.over >= 0 && heroSt.overDrink) || !stam.can(1, playRules.staminaLimits);
        std::map<uint32_t, PackOrder> orders = enemyPack.step(foes, player.feet, std::atan2(lk.x, lk.z), open, [&](V3 a, V3 b) { return SeesFrom(a + V3{ 0, 1.4, 0 }, b + V3{ 0, 1.4, 0 }); }, [&](V3 a, V3 b) { return enemyStraight(*world, a, b); }, dt * difficulty(journeyHard).speed);
        for (WorldObject& o : objects) {
            if (o.kind != ObjKind::Enemy || Gone(o)) continue; const EnemyDef* d = enemyBook.find(o.enemy.type); if (!d) continue;
            auto mi = meshModels.find(d->model); if (mi == meshModels.end() || !world->loaded(ifloor(o.pos.x), ifloor(o.pos.y), ifloor(o.pos.z))) continue; const MeshModel& m = mi->second;
            seen.insert(o.id); EnemyRt& r = enemyRt[o.id]; r.markT = std::max(0.f, r.markT - (float)dt); r.spellT = std::max(0.f, r.spellT - (float)dt); const double k = HeroBodyScale() * d->size, px = pxb * d->size;
            if (!r.run.set) {
                enemyStart(*d, r.run, o.enemy.heap, evSlain.count(o.id) > 0 || (d->boss && BossBeaten(o.id)), o.id); r.pos = o.pos; r.home = o.pos; r.heading = r.homeHeading = o.yaw - 180; r.gone = r.run.dead && LumenTurns(o.id, *d);   // (beaten before he left: nothing lies there any more)
                auto e = enemyEyesOf.find(d->model); if (e == enemyEyesOf.end()) enemyEyesOf[d->model] = mc::enemyEyes(m);
            }
            if (r.gone) { enemyEyesFx.erase(o.id); continue; }
            enemyLevel(r.run, difficulty(journeyHard).health, difficulty(journeyHard).poise);
            r.scale = k; r.tall = std::max(0.8, m.sy * k * 0.92);
            if (ShifterWatches(o)) { r.run.st = EnemyState::Idle; r.run.clip = shiftClip; r.run.ct = shiftPoseAt + (o.id - kShifterId) * 0.9; EnemyPose(o, r, *d, m, dt); continue; }   // (the Shifter: not a move while it watches)
            if (const Cutscene* sc = SceneOf(*d); sc && SceneWaits(o.id)) { ScenePose(o, r, *d, *sc, m, dt); continue; }   // (before his fight: the scene has him)
            if (deathFin.which >= 0 && deathFin.victim == o.id) {   // he finishes the hero: to his mark, his clip
                double q = std::min(1.0, deathFin.t / 0.2); q = q * q * (3 - 2 * q); r.pos = deathFin.vFrom + (deathFin.feet - deathFin.vFrom) * q; r.heading = deathFin.vYawFrom + std::remainder(deathFin.yaw / D - deathFin.vYawFrom, 360.0) * q; r.off = 0;
                r.run.st = EnemyState::Idle; r.run.active = false; r.run.clip = deathFoeClip; r.run.ct = deathFin.t; r.own.clear(); r.pops.clear(); EnemyPose(o, r, *d, m, dt); continue;
            }
            if (r.run.st == EnemyState::Finished) {   // a finisher on him: where and how its clip has him
                if (heroFin.victim == o.id && heroFin.which >= 0 && heroFin.which < (int)finishers.size()) {
                    const FinisherDef& fd = finishers[heroFin.which]; double q = std::min(1.0, heroFin.t / 0.2); q = q * q * (3 - 2 * q); r.pos = heroFin.vFrom + (heroFin.vPos - heroFin.vFrom) * q; r.heading = heroFin.vYawFrom + std::remainder(heroFin.vYaw - heroFin.vYawFrom, 360.0) * q - 180; r.run.ct = heroFin.t;
                    const double f = heroFin.t * 24, a = fd.eyesOut.first, b = fd.eyesOut.second; if (a >= 0) r.run.eyes = f < a ? 1.f : f < b ? (std::fmod(f, 3.0) < 1.5 ? 0.85f : 0.15f) : 0.f;
                    if (!clipSounds.finishers.count(fd.hero)) for (const auto& mk : fd.marks) if (heroFin.prevT * 24 < mk.first && f >= mk.first) { const std::string& w = mk.second; const int k = w == "break_apart" || w == "lands" || w == "skull_lands" || w == "victim_lands" ? EnemyDef::Fall : w == "leap" || w == "bite" || w == "snaps" ? EnemyDef::Swing : w == "pommel" || w == "boot" ? EnemyDef::Hurt : w == "limp" ? EnemyDef::Stagger : w == "chop" || w == "stab" || w == "cut" || w == "plunge" || w == "skull_kicked" || w == "shield_contact" || w == "kick_contact" ? EnemyDef::Hurt : -1; if (k >= 0) EnemySound(*d, r, k); }
                }
                for (auto& p : r.pops) p.age += (float)dt; r.pops.erase(std::remove_if(r.pops.begin(), r.pops.end(), [](const TrainingDummy::Pop& p) { return p.age > 1.2f; }), r.pops.end());
                EnemyPose(o, r, *d, m, dt); if (d->blood && heroFin.victim == o.id && heroFin.which >= 0 && heroFin.which < (int)finishers.size()) FinisherBlood(finishers[heroFin.which], m, r.lastPose, r.at, heroFin); continue;
            }
            V3 th = player.feet - r.pos; const double away = std::hypot(th.x, th.z); if (away > 72 && r.posed && r.run.st != EnemyState::Collapse) continue;   // (far away: he waits)
            EnemySenses s; s.dist = away; s.up = th.y; s.angle = std::remainder(std::atan2(th.x, th.z) / D - r.heading, 360.0); s.heroAlive = !play.dead() && deathFin.which < 0; s.bodyR = player.halfW;
            if ((r.lookT -= dt) <= 0) { r.lookT = 0.12; r.sees = away < std::max(d->sight, d->lose) + 4 && SeesFrom(r.pos + V3{ 0, r.run.down() ? 0.5 : r.tall * 0.9, 0 }, player.feet + V3{ 0, player.height * 0.7, 0 }); }
            s.sees = r.sees && !player.flying && !talk.on && !zoneRun.stage && !scene.on; s.mayAttack = !talk.on && !FinisherOn(); s.home = std::hypot(r.home.x - r.pos.x, r.home.z - r.pos.z); s.homeTurn = std::remainder(r.homeHeading - r.heading, 360.0); s.stuck = r.noWay; s.noise = std::max(0.f, 1 + SkillFx("noise") / 100); s.swung = began; s.moves = MovesOf(*d); s.mayAttack = s.mayAttack && !SceneOn();
            V3 goal = player.feet; if (auto w = orders.find(o.id); w != orders.end()) { const PackOrder& q = w->second; goal = q.goal; s.mayAttack = s.mayAttack && q.may; s.start = q.start; s.together = q.together; s.called = q.called && !player.flying; s.arc = q.arc; s.ring = enemyRing(*d, px); s.drift = q.drift; s.mood = q.mood; s.open = open; if (q.warn) EnemySound(*d, r, EnemyDef::Notice); }
            if (auto h = packHunt.find(o.id); h != packHunt.end() && !h->second.off && s.heroAlive && !player.flying) s.called = true;   // (one of a pack: it came for him)
            const EnemyState stWas = r.run.st; const double edt = dt * (stWas == EnemyState::Stagger || stWas == EnemyState::Collapse || stWas == EnemyState::Pile || stWas == EnemyState::Rise || stWas == EnemyState::Down ? 1.0 : (double)difficulty(journeyHard).speed);   // (faster or slower altogether; down on his knee: always as long)
            double angle = s.angle; const bool twin = TwinOn(o, r, m); if (twin) TwinStep(o, r, *d, s, goal, angle, px, edt); else enemyStep(*d, m, r.run, s, px, edt);
            for (int q = 0; q < EnemyDef::SOUNDS; q++) if (r.run.sounds & (1u << q)) EnemySound(*d, r, q); r.run.sounds = 0;
            if (r.run.leap) BossLeaps(r, *d, px); if (r.run.back) BossSmoke(r.pos, r.tall, true);
            enemyWalk(*world, r, r.run, r.run.st == EnemyState::Home ? r.home : goal, angle, s.homeTurn, r.tall, px, edt, enemyLookBudget);
            if (r.run.st == EnemyState::Home && r.noWay > 4 && !NpcSeen(r.pos) && !NpcSeen(r.home)) { r.pos = r.home; r.heading = r.homeHeading; r.noWay = 0; }   // (no way back: put there once nobody looks)
            if (r.pos.y < -64) { evSlain.insert(o.id); r.run.dead = true; r.run.hp = 0; r.run.st = EnemyState::Pile; r.pos = r.home; }
            // in each other: they make room
            if (!r.run.down() && !r.run.hidden) {
                auto shift = [&](V3& at, V3 by, double w, double h) { V3 v = by, b0 = at; bool g = true; at = world->moveBox(at, v, w, h, 1, g, 0, 0); at.y = b0.y; }; V3 a, b;
                if (!heroSwim && !heroLedge && !player.flying && bodiesApart(r.pos, d->boss ? 0.42 * d->size : m.sz > m.sy * 1.2 ? 0.5 : 0.3, player.feet, std::max(0.2, (double)player.halfW), 1.5, 0.5, a, b)) { shift(r.pos, a, 0.28, 1.7); shift(player.feet, b, player.halfW, player.height); }
                for (auto& kv : enemyRt) if (kv.first != o.id && !kv.second.run.down() && bodiesApart(r.pos, 0.42, kv.second.pos, 0.42, 1.5, 0.5, a, b)) { shift(r.pos, a, 0.28, 1.7); shift(kv.second.pos, b, 0.28, 1.7); }
            }
            for (auto& p : r.pops) p.age += (float)dt; r.pops.erase(std::remove_if(r.pops.begin(), r.pops.end(), [](const TrainingDummy::Pop& p) { return p.age > 1.2f; }), r.pops.end());
            EnemyPose(o, r, *d, m, dt);
            // his blade against the hero
            if (twin && r.twin->cut.move == Move::Bash) { if (r.run.active && r.struck != r.run.swing && !play.dead() && !FinisherOn()) TwinBash(r); continue; }
            const bool bodyHits = r.run.active && r.run.atk >= 0 && r.run.atk < (int)d->attacks.size() && d->attacks[r.run.atk].bodyHit(r.run.part);   // (with his shoulder, his shield arm, his teeth)
            if (bodyHits && r.struck != r.run.swing && !play.dead() && !FinisherOn()) { if (BodyHitsHero(r, m, d->attacks[r.run.atk].body)) EnemyStrike(o, r, *d); }
            else if (r.run.active && !bodyHits && r.struck != r.run.swing && r.bladeOn && r.bladeWas && !play.dead() && !FinisherOn() && (bladeHits(r.blade0[0], r.blade0[1], r.blade1[0], r.blade1[1], player.feet, player.height, player.halfW) || HeroCutBy(r.blade0, r.blade1))) EnemyStrike(o, r, *d);
        }
        for (auto it = enemyRt.begin(); it != enemyRt.end();) { if (seen.count(it->first)) { ++it; continue; } enemyEyesFx.erase(it->first); it = enemyRt.erase(it); }
        LumenStep(dt); BossStep(dt);
    }

bool App::BodyHitsHero(const EnemyRt& r, const MeshModel& m, const std::string& bones) const {   // one of these bones (head+jaw) touches him
        for (size_t a = 0; a < bones.size();) { size_t b = bones.find('+', a); if (b == std::string::npos) b = bones.size(); const std::string n = bones.substr(a, b - a); a = b + 1;
            for (const BodyBox& x : r.body) if (x.part >= 0 && x.part < (int)m.parts.size() && m.parts[x.part].name == n && sphereHits(x.c, 0.15 + std::max({ length(x.x), length(x.y), length(x.z) }), player.feet, player.height, player.halfW)) return true; }
        return false;
    }
ComPtr<ID3D11ShaderResourceView> App::EnemyFur(const EnemyDef& d, uint32_t id) {   // the picture this one wears (the project's enemies folder); none: his model's own
        if (d.furs.empty()) return {}; const std::string& f = d.furs[(id * 2654435761u >> 8) % d.furs.size()]; auto it = enemyFurs.find(projectDir + f); if (it != enemyFurs.end()) return it->second;
        ComPtr<ID3D11ShaderResourceView>& v = enemyFurs[projectDir + f]; int w = 0, h = 0; std::vector<uint8_t> px; if (!readImage(projectDir + "/enemies/" + f, w, h, px) || w <= 0 || h <= 0) { LogW("An enemy's picture is missing: enemies/" + f); return {}; }
        D3D11_TEXTURE2D_DESC t{}; t.Width = (UINT)w; t.Height = (UINT)h; t.MipLevels = 1; t.ArraySize = 1; t.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; t.SampleDesc.Count = 1; t.BindFlags = D3D11_BIND_SHADER_RESOURCE;   // (like the model's own)
        D3D11_SUBRESOURCE_DATA sd{ px.data(), (UINT)w * 4, 0 }; ComPtr<ID3D11Texture2D> tx; if (SUCCEEDED(dev->CreateTexture2D(&t, &sd, &tx))) dev->CreateShaderResourceView(tx.Get(), nullptr, &v); return v;
    }
void App::EnemyPose(const WorldObject& o, EnemyRt& r, const EnemyDef& d, const MeshModel& m, double dt) {   // his body as it is now, his sword, his eyes
        const int c = m.findClip(r.run.clip); std::vector<double> pose = m.pose(c, 0);
        if (c >= 0) { const double L = std::max(0.02, (double)m.clips[c].length); const EnemyState st = r.run.st; const bool loop = st == EnemyState::Idle ? r.run.clip != d.prefix + "idle_skull" : st == EnemyState::Chase || st == EnemyState::Guard || st == EnemyState::Pile || st == EnemyState::Home || (st == EnemyState::Down && r.run.part == 1) || (st == EnemyState::Stagger && r.run.clip == d.prefix + "stunned");
            if (st == EnemyState::Finished || (deathFin.which >= 0 && deathFin.victim == o.id)) pose = poseBetween(m, c, (float)std::clamp(r.run.ct, 0.0, L)); else pose = m.pose(c, (float)(loop ? std::fmod(std::max(0.0, r.run.ct), L) : std::clamp(r.run.ct, 0.0, L))); }
        if (r.run.st != EnemyState::Guard) r.own.clear(); if (r.own.size() == pose.size()) pose = r.own;   // (its own hand)
        if (r.run.cut && r.lastPose.size() == pose.size()) { r.fromPose = r.lastPose; r.fade = 1; } r.run.cut = false;
        if (r.fade > 0 && r.fromPose.size() == pose.size()) { const double k = r.fade * r.fade * (3 - 2 * r.fade); for (size_t i = 0; i < m.parts.size() && i * 9 + 8 < pose.size(); i++) partMix(&pose[i * 9], &r.fromPose[i * 9], k, m.parts[i].order); r.fade = std::max(0.0, r.fade - dt / (r.run.st == EnemyState::Hit || r.run.st == EnemyState::Collapse || r.run.st == EnemyState::Stagger ? 0.07 : 0.16)); }
        r.lastPose = pose; r.at = WorldObject{}; r.at.id = o.id; r.at.model = d.model; r.at.kind = ObjKind::Prop; r.at.pos = r.pos + V3{ 0, r.off, 0 }; r.at.yaw = r.heading + 180; r.at.scale = r.scale; if (isShifter(o.id)) { const ShiftStand& t = shiftStand[o.id - kShifterId]; r.at.pos = r.at.pos + t.spot.side * (t.spot.shift * t.out); r.at.roll = ShifterRoll(r.at.yaw, o.id); }   // (leaning out from behind its cover)
        if (m.sz > m.sy * 1.2 && length(r.pos - player.feet) < 30) {   // on four legs: along the slope he stands on
            double want = 0, ya, yb; const double h = r.heading * 3.14159265358979 / 180, u = m.sz * r.scale * 0.3; const V3 f{ std::sin(h) * u, 0, std::cos(h) * u };
            if (r.ground && enemyFloor(*world, r.pos + f, 0.9, 1.1, ya) && enemyFloor(*world, r.pos - f, 0.9, 1.1, yb)) want = std::clamp(std::atan2(ya - yb, 2 * u) * 57.29578, -32.0, 32.0);
            r.slope += (want - r.slope) * std::min(1.0, dt * 9); r.at.pitch = -r.slope;
        }
        auto W = [&](V3 q) { return objectPoint(r.at, m.frame(), { (q.x - m.lo.x) * m.unitScale, (q.y - m.lo.y) * m.unitScale, (q.z - m.lo.z) * m.unitScale }); };
        // the sword in his hand, and its blade's line (no sword picked, or no line on it: as long as Lorey's starter sword)
        r.blade0[0] = r.blade1[0]; r.blade0[1] = r.blade1[1]; r.bladeWas = r.bladeOn; r.bladeOn = false; r.sword = false;
        int grip = -1; for (int i = 0; i < (int)m.parts.size(); i++) if (m.parts[i].name == "l_grip") grip = i;
        WeaponDef own; const WeaponDef* wd = EnemyWeapon(d, m, own) ? &own : nullptr; auto wm = wd ? meshModels.find(wd->model) : meshModels.end();
        if (wm != meshModels.end() && placeWeapon(m, pose, r.at, wd->hand, wm->second, wd->grip, r.swordAt)) { r.sword = true; if (length(wd->bladeTip - wd->bladeBase) > 1e-6) { r.blade1[0] = weaponPoint(wm->second, r.swordAt, wd->bladeBase); r.blade1[1] = weaponPoint(wm->second, r.swordAt, wd->bladeTip); r.bladeOn = true; } }
        r.shield = false; if (isShifter(o.id) && shiftForm >= 3 && !HeroTwoHanded() && !HeroShield().empty()) for (const WeaponDef& w : game.weapons) if (w.name == HeroShield()) if (auto sm = meshModels.find(w.model); sm != meshModels.end()) r.shield = placeWeapon(m, pose, r.at, w.hand, sm->second, w.grip, r.shieldAt);   // (his shield, too)
        auto shm = d.shield.empty() ? meshModels.end() : meshModels.find(d.shield); WeaponMount sha; V3 shg{ 0, 0, 0 };
        if (shm != meshModels.end()) {   // on his right forearm, its face outward (Lorey's place for it, 2026-12-29)
            const MeshModel& q = shm->second; const double u = q.unitScale * 16; sha.bone = "r_lower_arm"; sha.pos = { -3.4, -3.8, 0 }; sha.rot = { 0, 90, 0 }; shg = { q.sx * 8, q.sy * 8, std::clamp(-q.lo.z * u, 0.0, q.sz * 16) }; r.shield = placeWeapon(m, pose, r.at, sha, q, shg, r.shieldAt);
        }
        // falling apart, he lets go of them: they lie where they fall, and come back to him if he rises
        if (r.run.st == EnemyState::Collapse && !r.dropped && r.run.ct * 24 >= 7 && !d.boss && !isShifter(o.id) && d.prefix.rfind("skel", 0) == 0) {
            r.dropped = true; r.loose.clear(); r.looseAcc = 0; const double h = r.heading * 3.14159265358979 / 180; const V3 f{ std::sin(h), 0, std::cos(h) }, sd{ f.z, 0, -f.x }; DeathArm a;
            if (r.sword && ArmFrom(r.swordAt, sd * -0.8 + f * 0.3 + V3{ 0, 0.8, 0 }, f * 2.0 + V3{ 0, 1.3, 0 }, a)) r.loose.push_back(a); if (r.shield && ArmFrom(r.shieldAt, sd * 0.9 + V3{ 0, 0.8, 0 }, f * -2.4, a)) r.loose.push_back(a);
        }
        if (r.dropped) {
            if (r.run.st == EnemyState::Rise && r.run.ct < 1.7) {   // (drawn back into his hands)
                const double k0 = std::clamp((r.run.ct - 0.5) / 1.2, 0.0, 1.0), k = k0 * k0 * (3 - 2 * k0);
                for (const DeathArm& a : r.loose) { if (r.sword && wm != meshModels.end() && a.at.model == r.swordAt.model) r.swordAt = blendWeapon(wm->second, a.at, r.swordAt, wd->grip, k); else if (r.shield && shm != meshModels.end() && a.at.model == r.shieldAt.model) r.shieldAt = blendWeapon(shm->second, a.at, r.shieldAt, shg, k); }
            } else if (r.run.down()) { ArmsFall(r.loose, r.looseAcc, dt); for (const DeathArm& a : r.loose) { if (r.sword && a.at.model == r.swordAt.model) r.swordAt = a.at; else if (r.shield && a.at.model == r.shieldAt.model) r.shieldAt = a.at; } r.bladeOn = false; }
            else { r.dropped = false; r.loose.clear(); }
        }
        if (!r.bladeOn && grip >= 0) { const V3 j = m.jointRest(grip); const std::vector<V3> q = m.partCarry(pose, grip, { j, j + V3{ 0, 0, -21.3 } * (1 / (16 * m.unitScale)) }); r.blade1[0] = W(q[0]); r.blade1[1] = W(q[1]); r.bladeOn = true; }
        if (NpcSeen(r.pos) || !r.posed || scene.on || length(r.pos - player.feet) < 12) { UploadMeshVerts(r.gpu, m, m.posedFrom(pose), isShifter(o.id) ? shiftHair : -1); r.gpu.mesh = true; auto fur = EnemyFur(d, o.id); if (isShifter(o.id)) r.gpu.tex = shiftSkin; else if (fur) r.gpu.tex = fur; else r.gpu.tex = GpuModel(d.model).tex; r.posed = true; }
        if (length(r.pos - player.feet) < 8 || !d.cape.empty()) r.body = bodyBoxes(m, pose, nullptr, nullptr, r.at); else r.body.clear();   // his bones, for blades
        CapeStep(r, d, m, dt);
        // the eyes: a small steady glow in front of each
        const EnemyEyes& e = enemyEyesOf[d.model]; if (!d.eyes || r.run.eyes <= 0.01f || e.at.empty()) { enemyEyesFx.erase(o.id); return; }
        std::vector<V3> pts; for (const V3& q : e.at) pts.push_back(q + e.out * (0.35 / (16 * m.unitScale))); const std::vector<V3> now = m.partCarry(pose, e.part, pts);
        auto f = enemyEyesFx.find(o.id); if (f == enemyEyesFx.end()) f = enemyEyesFx.emplace(o.id, ParticleEmitter{}).first; ParticleEmitter& em = f->second; em.ps.clear();
        em.s.additive = true; em.s.shape = PShape::Dot; em.s.color0 = em.s.color1 = d.eyeColor; em.s.alpha0 = em.s.alpha1 = r.run.eyes; em.s.size0 = em.s.size1 = (float)(3.4 * r.scale / 16); em.s.glow = 3.2f; em.s.light = false; em.s.spin = 0; em.lastOrigin = r.pos;
        for (const V3& q : now) { Particle p; p.pos = W(q); p.life = 1; p.age = 0.01f; em.ps.push_back(p); }
    }

void App::DrawEnemies(int pass, V3 cam) {
        if (!playMode) return;
        for (const auto& kv : enemyRt) { const EnemyRt& r = kv.second; if (!r.posed || r.gone) continue; auto lu = lumenLights.find(kv.first); drawLumen = lu == lumenLights.end() ? 0.f : lu->second.body(); if (r.run.hidden) { drawLumen = 0; continue; } bool burns = false; if (r.run.dead) for (const WorldObject& o : objects) if (o.id == kv.first) if (const EnemyDef* d = enemyBook.find(o.enemy.type)) if (const float f = BossFire(r, *d); f < 0) { drawLumen = f; burns = true; }
            if (drawLumen > -2) { DrawObject(r.at, pass, cam, &r.gpu); if (r.capeOn) DrawObject(r.capeAt, pass, cam, &r.capeGpu); } if (burns) drawLumen = 0; if (r.run.dead && inv.has(kv.first)) { drawLumen = 0; continue; }   // (pulled out: his)
              // (a boss burns; his sword doesn't)
            if (r.shield) DrawObject(r.shieldAt, pass, cam); if (r.sword && (!isShifter(kv.first) || shiftSwordShows)) DrawObject(r.swordAt, pass, cam, isShifter(kv.first) && shiftDark && shiftSwordOf == r.swordAt.model ? &shiftSword : nullptr); drawLumen = 0; }
    }

void App::EnemyHud(ImDrawList* dl) {   // over their heads: health and stagger, damage numbers
        const float ui = settings.uiScale;
        for (const WorldObject& o : objects) {
            if (o.kind != ObjKind::Enemy) continue; auto it = enemyRt.find(o.id); const EnemyDef* d = enemyBook.find(o.enemy.type); if (it == enemyRt.end() || !d) continue; const EnemyRt& r = it->second;
            for (const TrainingDummy::Pop& pp : r.pops) {
                ImVec2 q; if (!Project(pp.at + V3{ 0, 0.3 + pp.age * 0.8, 0 }, q)) continue; char t[16]; snprintf(t, sizeof t, "%.0f", pp.dmg); const int al = (int)(255 * std::clamp(1.2f - pp.age, 0.f, 1.f));
                dl->AddText(ImGui::GetFont(), 22 * ui, ImVec2(q.x + 1, q.y + 1), IM_COL32(0, 0, 0, al), t); dl->AddText(ImGui::GetFont(), 22 * ui, q, IM_COL32(255, 230, 120, al), t);
            }
            const bool kneels = r.run.st == EnemyState::Stagger; if (d->boss || !r.run.fair() || !(o.id == heroLockId || r.run.sinceHit < 6 || kneels)) continue;
            auto mi = meshModels.find(d->model); const double stand = mi == meshModels.end() ? 2.5 : enemyKneels(*d, mi->second);
            if (kneels && !FinisherOn() && length(V3{ r.pos.x - player.feet.x, 0, r.pos.z - player.feet.z }) < 3.0 * HeroBodyScale() + 0.5 && FoeFinishable(o) && !FinishersFor(d->model).empty()) hudFinisherNow = true;
            ImVec2 sp; if (!Project(r.pos + V3{ 0, r.tall + 0.4, 0 }, sp)) continue;
            HudTargetBar(dl, sp, r.run.hp / enemyHealth(*d, r.run), kneels ? (float)std::max(0.0, 1 - r.run.t / stand) : r.run.poise / enemyPoise(*d, r.run), kneels);
        }
    }

// ---------------------------------------------------------------- the editor
void App::PlaceEnemy(const std::string& type) {
        const EnemyDef* d = enemyBook.find(type); if (!d) return; auto mi = meshModels.find(d->model); if (mi == meshModels.end()) { Toast("Pick its model first"); return; }
        placingPrefab.clear(); placingDummy = false; placingSpot = false; placingMech.clear(); placingEnemy = type; placing = d->model; placeYaw = 0; placeScale = 1; movingObj = -1; dupFrom = -1; toolMode = true; toolSel = 2; sel = Sel::Tool;
        Toast("Placing " + d->name + ": click to put it down, R turns it, right click stops");
    }
void App::EnemyInspector(WorldObject& o) {
        ImGui::SeparatorText("Enemy"); const EnemyDef* d = enemyBook.find(o.enemy.type); Prop("Kind");
        if (ImGui::BeginCombo("##enk", d ? d->name.c_str() : "(none)")) { for (const EnemyDef& e : enemyBook.list) { ImGui::PushID(e.id.c_str()); if (ImGui::Selectable(e.name.c_str(), e.id == o.enemy.type)) { o.enemy.type = e.id; o.model = e.model; o.scale = HeroBodyScale() * e.size; } ImGui::PopID(); } ImGui::EndCombo(); }
        int h = o.enemy.heap; const char* hs[] = { "Standing there", "A heap of bones (rises when he comes near)" }; Prop("At the start"); if (ImGui::Combo("##enh", &h, hs, 2)) o.enemy.heap = h != 0;
        if (ImGui::Button("Open the Enemies window")) { enemyWin = true; for (int i = 0; i < (int)enemyBook.list.size(); i++) if (enemyBook.list[i].id == o.enemy.type) enemySel = i; }
        Hint("He fights in Play mode. Beaten, he stays a heap until the hero rests at a checkpoint or comes back to life. Event cards: \"is defeated\" (this one), or a zone whose enemies are all beaten.");
    }
void App::EnemiesWindow() {
        if (!enemyWin) return; const float ui = settings.uiScale; ImGui::SetNextWindowSize(ImVec2(760 * ui, 640 * ui), ImGuiCond_FirstUseEver);
        if (!ImGui::Begin("Enemies", &enemyWin)) { ImGui::End(); return; } bool save = false; auto done = [&]() { if (ImGui::IsItemDeactivatedAfterEdit()) save = true; };
        ImGui::BeginChild("##enl", ImVec2(200 * ui, 0), true);
        for (int i = 0; i < (int)enemyBook.list.size(); i++) { ImGui::PushID(i); if (ImGui::Selectable(enemyBook.list[i].name.empty() ? "(no name)" : enemyBook.list[i].name.c_str(), i == enemySel)) enemySel = i; ImGui::PopID(); }
        ImGui::Separator(); if (ImGui::Selectable("The Shifter", enemySel == -2)) enemySel = -2; if (ImGui::IsItemHovered()) ImGui::SetTooltip("The creature of the dark zones that turns into the hero.");
        if (ImGui::Selectable("They turn up by themselves", enemySel == -3)) enemySel = -3; if (ImGui::IsItemHovered()) ImGui::SetTooltip("Wolf packs and others that come on their own: where, which ones, how often.");
        ImGui::Separator(); bool any = false;
        for (const auto& kv : meshModels) {   // models made for it: one click
            if (kv.first.empty() || kv.first[0] == '@' || !looksLikeEnemy(kv.second)) continue; bool used = false; for (const EnemyDef& e : enemyBook.list) used |= e.model == kv.first; if (used) continue; any = true;
            ImGui::PushID(kv.first.c_str()); if (ImGui::Button(("Make one from\n" + kv.first).c_str(), ImVec2(-FLT_MIN, 0))) {
                std::string nm = Lower(kv.first).find("skelet") != std::string::npos ? "Skeleton" : kv.first; { std::string px; looksLikeEnemy(kv.second, &px); if (px == "skelshield_") nm = "Shield skeleton"; else if (px == "skelgreat_") nm = "Greatsword skeleton"; else if (px == "wolf_") nm = kv.second.findClip("wolf_rise") >= 0 ? "Bone wolf" : "Wolf"; } EnemyDef d = enemyFromModel(kv.second, nm); d.model = kv.first; d.id = enemyBook.freeId(nm);
                for (const WeaponDef& w : game.weapons) if (w.kind == WeaponKind::Sword && d.weapon.empty() && Lower(w.name).find("great") == std::string::npos) d.weapon = w.name; for (const WeaponDef& w : game.weapons) if (w.kind == WeaponKind::Sword && Lower(w.name).find("basic") != std::string::npos) d.weapon = w.name; if (d.boss) for (const auto& q : meshModels) if (q.second.clips.empty() && Lower(q.first).find("blade") != std::string::npos) d.weapon = "model:" + q.first; LoadEnemyMoves();
                if (d.prefix == "skelgreat_") for (const WeaponDef& w : game.weapons) if (w.kind == WeaponKind::Sword && Lower(w.name).find("great") != std::string::npos) { d.weapon = w.name; if (Lower(w.name).find("iron") != std::string::npos) break; } if (d.prefix == "wolf_") d.weapon.clear();
                if (d.prefix == "skelshield_") for (const auto& q : meshModels) if (q.second.clips.empty() && Lower(q.first).find("shield") != std::string::npos && (d.shield.empty() || Lower(q.first).find("round") != std::string::npos)) d.shield = q.first;
                enemyBook.list.push_back(d); enemySel = (int)enemyBook.list.size() - 1; save = true; }
            ImGui::PopID();
        }
        if (!any && enemyBook.list.empty()) Hint("Import an enemy's model first (Assets > Import): one with idle, run, guard and attack clips, like Lorey's skeleton. Then it shows up here.");
        ImGui::EndChild(); ImGui::SameLine(); ImGui::BeginChild("##enr", ImVec2(0, 0)); if (enemySel == -2) ShifterUI(); if (enemySel == -3) PacksUI();
        if (enemySel >= 0 && enemySel < (int)enemyBook.list.size()) {
            EnemyDef& d = enemyBook.list[enemySel]; auto mi = meshModels.find(d.model); const MeshModel* m = mi == meshModels.end() ? nullptr : &mi->second;
            if (const char* pr = d.problem(m); *pr) ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "Not ready: %s", pr);
            if (ImGui::Button("Place one on the map")) PlaceEnemy(d.id); ImGui::SameLine(); if (ImGui::Button("Delete this kind")) ImGui::OpenPopup("##endel");
            bool gone = false; if (ImGui::BeginPopup("##endel")) { ImGui::TextUnformatted("The ones on the maps stop working."); if (ImGui::Button("Delete it")) { gone = true; ImGui::CloseCurrentPopup(); } ImGui::EndPopup(); }
            Prop("Name"); ImGui::InputText("##enn", &d.name); done();
            Prop("Model"); if (ImGui::BeginCombo("##enm", d.model.empty() ? "(none)" : d.model.c_str())) { for (const auto& kv : meshModels) if (!kv.second.clips.empty() && ImGui::Selectable(kv.first.c_str(), kv.first == d.model)) { d.model = kv.first; looksLikeEnemy(kv.second, &d.prefix); if (d.attacks.empty()) d.attacks = enemyFromModel(kv.second, d.name).attacks; for (WorldObject& o : objects) if (o.kind == ObjKind::Enemy && o.enemy.type == d.id) o.model = d.model; save = true; } ImGui::EndCombo(); }
            Prop("Sword"); if (ImGui::BeginCombo("##enw", d.weapon.empty() ? "(none: he still cuts)" : d.weapon.c_str())) { if (ImGui::Selectable("(none)", d.weapon.empty())) { d.weapon.clear(); save = true; } for (const WeaponDef& w : game.weapons) if (w.kind == WeaponKind::Sword && ImGui::Selectable(w.name.c_str(), w.name == d.weapon)) { d.weapon = w.name; save = true; } ImGui::SeparatorText("Any model, as his own sword"); for (const auto& kv : meshModels) if (kv.second.clips.empty() && kv.second.sy > 0.8 && kv.second.sx < kv.second.sy && ImGui::Selectable((kv.first + "##m").c_str(), "model:" + kv.first == d.weapon)) { d.weapon = "model:" + kv.first; save = true; } ImGui::EndCombo(); }
            CodexLoad(); if (codexBook.on()) { const int pg = codexBook.find(d.codex), by = codexBook.pageOf("", d.name, d.model, d.id); auto nm = [&](int q) { return q < 0 ? std::string("none") : codexBook.pages[q].name.empty() ? codexBook.pages[q].key : codexBook.pages[q].name; }; Prop("Codex page"); if (ImGui::BeginCombo("##encx", (d.codex == "none" ? std::string("(none)") : pg >= 0 ? nm(pg) : "By its name: " + nm(by)).c_str())) { if (ImGui::Selectable("By its name", d.codex.empty())) { d.codex.clear(); save = true; } if (ImGui::Selectable("(none)", d.codex == "none")) { d.codex = "none"; save = true; } for (int q = 0; q < (int)codexBook.pages.size(); q++) if (ImGui::Selectable(nm(q).c_str(), pg == q)) { d.codex = codexBook.pages[q].key; save = true; } ImGui::EndCombo(); } }
            if (m && m->findClip(d.prefix + "block") >= 0) { Prop("Shield"); if (ImGui::BeginCombo("##ensh", d.shield.empty() ? "(none)" : d.shield.c_str())) { if (ImGui::Selectable("(none)", d.shield.empty())) { d.shield.clear(); save = true; } for (const auto& kv : meshModels) if (!kv.first.empty() && kv.first[0] != '@' && kv.second.clips.empty() && Lower(kv.first).find("shield") != std::string::npos && ImGui::Selectable(kv.first.c_str(), kv.first == d.shield)) { d.shield = kv.first; save = true; } ImGui::EndCombo(); } if (ImGui::IsItemHovered()) ImGui::SetTooltip("On his right forearm. He raises it when you swing: light blows are caught, a heavy one, a greatsword\nor a shield bash breaks his guard, from the side or behind it doesn't help him."); }
            if (!d.boss) { Prop("Furs"); if (ImGui::BeginCombo("##enfu", d.furs.empty() ? "(his model's own picture)" : (std::to_string(d.furs.size()) + " pictures").c_str())) { std::vector<std::string> fs_; for (const VfsEntry& e : vfsList(projectDir + "/enemies")) if (!e.dir && Lower(e.name).size() > 4 && Lower(e.name).substr(e.name.size() - 4) == ".png") fs_.push_back(e.name); if (fs_.empty()) ImGui::TextDisabled("Put pictures for his model into the project's enemies folder"); for (const std::string& f : fs_) { auto at = std::find(d.furs.begin(), d.furs.end(), f); bool on = at != d.furs.end(); if (ImGui::Checkbox(f.c_str(), &on)) { if (on) d.furs.push_back(f); else d.furs.erase(at); save = true; } } ImGui::EndCombo(); } if (ImGui::IsItemHovered()) ImGui::SetTooltip("Each one you place wears one of these, at random but always the same one."); }
            if (m && m->findClip(d.prefix + "howl") >= 0) { Prop("Howls"); if (ImGui::Checkbox("##enho", &d.howls)) save = true; }
            Prop("Cape"); if (ImGui::BeginCombo("##encp", d.cape.empty() ? "(none)" : d.cape.c_str())) { if (ImGui::Selectable("(none)", d.cape.empty())) { d.cape.clear(); save = true; } for (const auto& kv : meshModels) if (CapeOf(kv.first) && ImGui::Selectable(kv.first.c_str(), kv.first == d.cape)) { d.cape = kv.first; save = true; } ImGui::EndCombo(); } if (ImGui::IsItemHovered()) ImGui::SetTooltip("A cape model: a grid hanging down, its outside in the left half of its picture, its inside in the right half.\nIt moves by itself (Options > World > Cape physics).");
            if (d.boss) { const ItemDef* it = items.find(d.leaves); Prop("Leaves behind"); if (ImGui::BeginCombo("##enlv", it ? it->name.c_str() : d.leaves.empty() ? "(nothing)" : d.leaves.c_str())) { if (ImGui::Selectable("(nothing)", d.leaves.empty())) { d.leaves.clear(); save = true; } for (const ItemDef& q : items.defs) if (q.kind == ItemKind::Weapon) { ImGui::PushID(q.id.c_str()); if (ImGui::Selectable(q.name.c_str(), q.id == d.leaves)) { d.leaves = q.id; save = true; } ImGui::PopID(); } ImGui::EndCombo(); } if (ImGui::IsItemHovered()) ImGui::SetTooltip("After his end his sword stands in the floor; the hero pulls it out and gets this item."); if (!it && !d.weapon.empty() && ImGui::Button("Make his sword an item")) { BossItem(d); save = true; } }
            if (d.weapon.empty()) Hint("Pick your Basic Sword here so it shows in his hand (the swords come from the Item maker).");
            auto sl = [&](const char* label, const char* id, float* v, float a, float b, const char* fmt) { Prop(label); ImGui::SliderFloat(id, v, a, b, fmt); done(); };
            ImGui::SeparatorText("Body"); Prop("Health"); ImGui::SliderFloat("##enhp", &d.health, 5, d.boss ? 5000.f : 1000.f, "%.0f", d.boss ? ImGuiSliderFlags_Logarithmic : 0); done(); if (d.boss) { ImGui::TextDisabled("%s", BossCuts(d).c_str()); Hint("To try it out: play, stand near him and press Page up / Page down (with Shift: 250 at a time). It is kept."); } sl("Poise", "##enpo", &d.poise, 10, 500, "%.0f"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("This much stagger brings him to his knee. A light cut gives about 20, a heavy one 45, the bash 60.");
            sl("On his knee: x", "##enop", &d.openDamage, 1, 4, "%.2f damage"); sl("Size", "##ensz", &d.size, 0.5f, 3, "%.2f"); Prop("Lumen"); ImGui::InputInt("##enlu", &d.lumen); d.lumen = std::max(0, d.lumen); done(); Prop("Boss"); if (ImGui::Checkbox("##enbo", &d.boss)) save = true; if (ImGui::IsItemHovered()) ImGui::SetTooltip("No finisher works on him (parried, he only kneels), hits don't stop his attacks, and his health bar is the big one at the bottom.\nThe others turn into white-gold light when they fall for good, and it brings the hero their Lumen.\nA boss does not: he burns up if his .json says so, else he stays lying there."); if (d.boss) { Prop("His music"); if (MusicEdit("enmus", d.music)) save = true; if (const Cutscene* sc = SceneOf(d)) { Prop("While he talks"); if (MusicEdit("entmu", d.talkMusic)) save = true; Hint("His scene before the fight was found (%d lines, %.0f seconds and as long as the lines are read). It starts when the hero comes near and sees him; he looks the way he is turned on the map, so turn him toward the entrance. His own music starts where he drives the sword into the floor, at its loop's start.", (int)sc->lines.size(), sc->end / 24); } if (!MovesOf(d)) ImGui::TextColored(ImVec4(1, 0.7f, 0.35f, 1), "His .json (with forward_px) is missing in the project: he slides, and doesn't burn."); } Prop("Rises again"); ImGui::SliderInt("##enri", &d.rises, 0, 3, d.rises ? "%d times" : "never"); done();
            sl("Kneels for", "##enkn", &d.kneel, 0, 8, "%.1f s"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Poise broken: this long on his knee. Finisher (F) works in this time.");
            if (m) { const double tall = m->sy * HeroBodyScale() * d.size; ImGui::TextDisabled("%.2f blocks tall", tall); float need = 0; int n = 0; for (int i : FinishersFor(d.model)) { need = finishers[i].victimPx; n++; }
                if (n && std::fabs(need - d.size) > 0.03f) { ImGui::TextColored(ImVec4(1, 0.7f, 0.35f, 1), "His %d finishers are made for size %.2f: blade and boot miss him at this one.", n, need); if (ImGui::Button("Make him that size")) { d.size = need; save = true; } } else if (n) ImGui::TextColored(ImVec4(0.5f, 0.9f, 0.55f, 1), "ok  %d finishers fit him", n); else Hint("No finishers for him: his model needs the fin_ clips (skeleton_rigged_v3), the hero's too (body_animations v38)."); }
            ImGui::SeparatorText("Mind"); sl("Sees ahead", "##ensi", &d.sight, 2, 40, "%.0f blocks"); sl("Hears", "##enhe", &d.hearing, 0, 20, "%.1f blocks"); sl("Follows up to", "##enlo", &d.lose, 5, 80, "%.0f blocks"); sl("Speed", "##ensp", &d.speed, 0.5f, 2.5f, "x %.2f");
            Prop("Between attacks"); ImGui::DragFloatRange2("##enpa", &d.pause0, &d.pause1, 0.02f, 0, 8, "%.1f s", "%.1f s"); done();
            if (ImGui::Checkbox("Bleeds##enbl", &d.blood)) save = true; if (ImGui::IsItemHovered()) ImGui::SetTooltip("Blood when he is hit and in finishers. Off: splinters of bone, and no blood at all.");
            ImGui::SeparatorText("In a group"); Prop("How mean"); { const char* n[] = { "Duel: one by one", "Souls-like: now and then two", "Brutal: three together" }; int k = std::clamp(d.atOnce, 1, 3) - 1; if (ImGui::Combo("##engr", &k, n, 3)) { d.atOnce = k + 1; save = true; } } if (ImGui::IsItemHovered()) ImGui::SetTooltip("Two or more who fight you spread out round you and take turns. This is how many of them attack at the same time.");
            sl("Wakes friends", "##enca", &d.call, 0, 30, d.call <= 0 ? "never" : "within %.0f blocks");
            ImGui::SeparatorText("Attacks");
            for (size_t i = 0; i < d.attacks.size(); i++) { EnemyAttack& a = d.attacks[i]; ImGui::PushID((int)i); ImGui::Text("%s", a.clip.c_str()); Prop("Damage"); ImGui::SliderFloat("##ad", &a.damage, 0, 100, "%.0f"); done(); if (a.later > 0) { Prop("... its next hits"); ImGui::SliderFloat("##ad2", &a.later, 1, 100, "%.0f"); done(); } Prop("How often"); ImGui::SliderFloat("##aw", &a.weight, 0, 5, a.weight <= 0 ? "never" : "%.1f"); done(); ImGui::PopID(); }
            ImGui::SeparatorText("Eyes"); if (ImGui::Checkbox("Glow##ene", &d.eyes)) save = true; float ec[3] = { ((d.eyeColor >> 16) & 255) / 255.f, ((d.eyeColor >> 8) & 255) / 255.f, (d.eyeColor & 255) / 255.f }; ImGui::SameLine(); if (ImGui::ColorEdit3("##enec", ec, ImGuiColorEditFlags_NoInputs)) d.eyeColor = ((uint32_t)std::lround(ec[0] * 255) << 16) | ((uint32_t)std::lround(ec[1] * 255) << 8) | (uint32_t)std::lround(ec[2] * 255); done();
            ImGui::SeparatorText("Sounds"); for (int k = 0; k < EnemyDef::SOUNDS; k++) { ImGui::TextDisabled("%s", enemySoundName(k)); if (SoundSetEdit(("##ens" + std::to_string(k)).c_str(), d.sounds[k])) save = true; }
            if (gone) { enemyBook.list.erase(enemyBook.list.begin() + enemySel); enemySel = std::min(enemySel, (int)enemyBook.list.size() - 1); save = true; }
        } else ImGui::TextDisabled("Make an enemy on the left.");
        ImGui::EndChild(); ImGui::End(); if (save) EnemiesSave();
    }
