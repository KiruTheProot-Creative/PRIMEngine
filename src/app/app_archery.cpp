// app_archery.cpp : part of App (app.h) - the bow in play: which arrows he has, loosing one (from the bow toward where the crosshair
// points), arrows flying, dropping, hitting training dummies and sticking in the world (walk over one to pick it up), drawn over the view.
#include "app.h"
#include "uikit.h"
using namespace uik;

bool App::HeroBowWeapon() const {   // his weapon is a bow (the worn item's, else the Player window's)
        const std::string& nm = HeroSword(); if (nm.empty()) return false;
        for (const WeaponDef& w : game.weapons) if (w.name == nm) return w.kind == WeaponKind::Bow;
        return false;
    }
std::string App::HeroAmmo() const {   // the first arrows in the pack (any Ammo item)
        for (const PackItem& it : bag.pack.items) if (const ItemDef* d = items.find(it.id)) if (d->kind == ItemKind::Ammo && it.count > 0) return it.id;
        return "";
    }

void App::ShootArrow(float power) {
        std::string ammo = HeroAmmo(); if (ammo.empty()) return;
        bag.pack.take(ammo, 1);
        const ItemDef* bow = items.find(bag.eq[EquipSlot::Weapon]); const ItemDef* am = items.find(ammo);
        V3 from = bowHas ? bowGripNow : player.feet + V3{ 0, playRules.height * 0.8, 0 };
        // where the crosshair points: along the view from the camera, the first solid thing (or far away)
        V3 eye = camPos, dir = camFwdNow; double L = 90; Hit h; if (world && world->raycast(eye, dir, L, h)) L = std::max(1.0, h.t);
        for (const WorldObject& o : objects) {   // (a training dummy in the way is a target too)
            if (!IsFoe(o)) continue; V3 p = FoePos(o);
            V3 lo = p + V3{ 0, 0.3, 0 }, hi = p + V3{ 0, 1.7, 0 }; V3 on; double d = segmentDistance(eye, eye + dir * L, lo, hi, &on); if (d < 0.45) L = std::min(L, length(on - eye));
        }
        V3 target = eye + dir * L, aim = target - from; double al = length(aim); aim = al > 1e-6 ? aim * (1 / al) : dir;
        Arrow a; a.pos = from + aim * 0.3; a.vel = aim * (double)(arrowSpeed(power) * (1 + SkillFx("arrow_speed") / 100)); a.ammo = ammo;
        float base = bow && bow->kind == ItemKind::Weapon ? bag.weaponDamage(items, *bow) : 15.f;
        a.dmg = (base * power + (am ? am->st.damage : 0)) * (1 + SkillFx("damage_bow") / 100);
        a.stun = (bow && bow->st.stagger > 0 ? bow->st.stagger : 6) * power * 1.5f * (1 + SkillFx("stagger") / 100);
        a.full = power >= 0.99f; if (Learned("charged_arrow")) a.spell = spellsKnown.readied; if (afterSwapT > 0) { if (Learned("skirmisher")) a.dmg *= 1.15f; afterSwapT = 0; }
        arrows.push_back(a); if (arrows.size() > 80) arrows.erase(arrows.begin());
        SkillUse("bow"); GameSnd(&PlayerSounds::jump, SND_MOVEMENT);
    }

void App::UpdateArrows(double dt) {
        if (arrows.empty()) return;
        const float g = 12;   // (blocks a second, a second: a little drop over a long shot)
        auto solid = [&](V3 f, V3 t, V3& hit) { V3 d = t - f; double L = length(d); if (L < 1e-9 || !world) return false; Hit h; if (world->raycast(f, d * (1 / L), L, h)) { hit = f + d * (h.t / L); return true; } return false; };
        for (size_t i = 0; i < arrows.size();) {
            Arrow& a = arrows[i]; bool gone = false;
            if (!a.stuck) {
                V3 before = a.pos; arrowStep(a, (float)dt, g, solid); if (a.stuck) ClipEvent("arrow_sticks", a.pos);
                for (const WorldObject& o : objects) {   // a training dummy on the way: hit (the arrow is gone)
                    if (!FoeUp(o)) continue;
                    V3 p = FoePos(o); V3 on; double d = segmentDistance(before, a.pos, p + V3{ 0, 0.3, 0 }, p + V3{ 0, 1.7, 0 }, &on);
                    if (d < 0.4) {
                        if (on.y > p.y + 1.45 && o.kind == ObjKind::Enemy) a.dmg *= 1 + SkillFx("damage_weak_spot") / 100;   // (his head)
                        if (auto er = enemyRt.find(o.id); er != enemyRt.end() && er->second.spellT > 0) a.dmg *= 1 + SkillFx("damage_bow_afflicted") / 100;   // (a spell hit him a moment ago)
                        FoeHit(o, a.dmg, a.stun, on, p - a.vel); if (a.full) mana = std::min(playRules.maxMana, mana + SkillFx("mana_on_full_draw")); if (auto er = enemyRt.find(o.id); er != enemyRt.end()) { er->second.markT = 5; if (!a.ammo.empty()) er->second.arrows.push_back(a.ammo); }
                        if (!a.spell.empty()) if (const SpellDef* sd = spellBook.find(a.spell); sd && sd->effect == SpellEffect::Bolt && FoeUp(o)) SpellTouch(*sd, o, on);
                        { const EnemyDef* ed = o.kind == ObjKind::Enemy ? enemyBook.find(o.enemy.type) : nullptr; ClipEvent(!ed || ed->blood ? "sword_on_flesh" : "sword_on_bone", on, 0.7f); }
                        ParticleSettings ps; ps.rate = 0; ps.burst = 14; ps.life = 0.35f; ps.spread = 70; ps.speed = 3; ps.size0 = 0.07f; ps.size1 = 0.01f; SpawnFx(ps, on, normalize(a.vel) * -1.0, 0xC9B79A);
                        gone = true; break;
                    }
                }
                for (size_t q = 0; !gone && q < npcRt.size(); q++) if (npcRt[q].placed && npcRt[q].posed && !npcRt[q].at.lying) {   // an NPC on the way: a flinch (no damage)
                    V3 p = npcRt[q].pos, on; if (segmentDistance(before, a.pos, p + V3{ 0, 0.3, 0 }, p + V3{ 0, npcRt[q].tall * 0.95, 0 }, &on) < 0.35) { NpcHitBy((int)q, a.pos - a.vel); gone = true; }
                }
                if (a.age > 8 || a.pos.y < -64) gone = true;
            } else {
                a.age += (float)dt;
                V3 d = a.pos - (player.feet + V3{ 0, 0.5, 0 });   // (walked over: back into the pack)
                if (playMode && a.age > 0.6f && std::fabs(d.y) < 1.6 && d.x * d.x + d.z * d.z < 1.3 * 1.3 && !a.ammo.empty()) { if (bag.pack.add(items, a.ammo, 1) == 0) { gone = true; Toast("Arrow picked up"); } }
                if (a.age > 180) gone = true;
            }
            if (gone) arrows.erase(arrows.begin() + i); else i++;
        }
    }

void App::DrawArrows(ImDrawList* dl) {   // a shaft along the way it flew (or stuck), its fletching at the back
        for (const Arrow& a : arrows) {
            V3 v = a.vel; double l = length(v); if (l < 1e-6) continue; v = v * (1 / l);
            V3 tip = a.pos, tail = a.pos - v * 0.75; V3 up = std::fabs(v.y) > 0.9 ? V3{ 1, 0, 0 } : V3{ 0, 1, 0 }; V3 s1 = normalize(cross(v, up)) * 0.05, s2 = normalize(cross(v, s1)) * 0.05;
            Line3D(dl, tail, tip, IM_COL32(150, 112, 70, 255));
            Line3D(dl, tip, tip - v * 0.08 + s1, IM_COL32(170, 170, 176, 255)); Line3D(dl, tip, tip - v * 0.08 - s1, IM_COL32(170, 170, 176, 255));
            for (V3 s : { s1, s1 * -1.0, s2, s2 * -1.0 }) Line3D(dl, tail + v * 0.14, tail + s, IM_COL32(220, 220, 214, 230));
        }
    }

void App::BowCrosshair(ImDrawList* dl) {   // aiming the bow: a small diamond where the arrow goes, and how many he has left
        if (!HeroBowWeapon() || aimZoom < 0.05f) return;
        const float s = rh / 1080.f, A = std::min(1.f, aimZoom * 1.4f); ImVec2 c(vx + rw * 0.5f, vy + rh * 0.5f);
        float k = heroBow.stage == BowState::Aim ? std::clamp(heroBow.held / std::max(0.05f, bowClips.fullDraw), 0.f, 1.f) : 0.f;   // (closes in as the draw reaches full power)
        float r = (14 - 8 * k) * s;
        UiDiamond(dl, c, 2.5f * s, col(pal::pale, A));
        for (int q = 0; q < 4; q++) { float an = q * 1.5707963f; ImVec2 d(std::cos(an), std::sin(an)); dl->AddLine(ImVec2(c.x + d.x * r, c.y + d.y * r), ImVec2(c.x + d.x * (r + 7 * s), c.y + d.y * (r + 7 * s)), col(pal::pale, A * 0.85f), 1.5f * s); }
        int n = 0; for (const PackItem& it : bag.pack.items) if (const ItemDef* d = items.find(it.id)) if (d->kind == ItemKind::Ammo) n += it.count;
        char t[24]; std::snprintf(t, sizeof t, "%d", n); SpacedText(dl, 16 * s, ImVec2(c.x + 30 * s, c.y + 22 * s), col(n > 0 ? pal::text : pal::worse, A), t, 0.02f, 0);
    }
