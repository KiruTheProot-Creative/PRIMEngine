// app_boss.cpp : part of App (app.h) - bosses: what their clips can't hold (EnemyMoves, from a .json in the project), the shadow step's smoke,
// the big health bar, their music, trying out how much health is right while playing, and the end: he burns up, only his sword stays.
#include "app.h"

void App::LoadEnemyMoves() {   // every .json with "forward_px" in the project's folder (or models and the like inside it): found by its clips' prefix
        enemyMoves.clear(); cutscenes.clear(); if (projectDir.empty()) return;
        std::function<void(const std::string&, int)> look = [&](const std::string& dir, int deep) {
            for (const VfsEntry& ve : vfsList(dir)) {
                const std::string n = fs::u8path(ve.name).filename().u8string(), l = Lower(n); if (n.empty() || n == "." || n == "..") continue;
                if (ve.dir) { if (deep < 2 && l != "worlds" && l != "saves" && l != "textures" && l != "sounds" && l[0] != '_') look(dir + "/" + n, deep + 1); continue; }
                if (l.size() < 6 || l.substr(l.size() - 5) != ".json") continue; std::string text; EnemyMoves m; Cutscene q; if (!vfsRead(dir + "/" + n, text)) continue; if (m.load(text)) enemyMoves[m.prefix] = m; else if (q.load(text)) cutscenes[q.prefix] = q;   // (or the scene before his fight)
            }
        };
        look(projectDir, 0);
    }
const EnemyMoves* App::MovesOf(const EnemyDef& d) const { auto it = enemyMoves.find(d.prefix); return it == enemyMoves.end() ? nullptr : &it->second; }

bool App::EnemyWeapon(const EnemyDef& d, const MeshModel& m, WeaponDef& w) const {   // what he holds and how: a sword of the project, or any model ("model:" and its name)
        if (d.weapon.empty()) return false; const EnemyMoves* mv = MovesOf(d); bool grip = false; for (const MeshPart& p : m.parts) grip |= p.name == "l_grip";
        const bool plain = d.weapon.rfind("model:", 0) == 0; if (!plain) { bool any = false; for (const WeaponDef& x : game.weapons) if (x.name == d.weapon) { w = x; any = true; } if (!any) return false; } else { w = WeaponDef{}; w.name = d.weapon; w.model = d.weapon.substr(6); }
        auto wm = meshModels.find(w.model); if (wm == meshModels.end()) return false; const MeshModel& s = wm->second;
        if (plain || (mv && mv->hasGrip && grip)) {   // on l_grip, the blade (standing upright in its file) along the hand's -z, its edge leading
            const V3 g = mv && mv->hasGrip ? mv->grip : V3{ 0, 5.5, 0 }; const double u = s.unitScale * 16; w.hand = WeaponMount{}; w.hand.bone = grip ? "l_grip" : "l_hand"; w.hand.rot = { -90, 0, 90 }; w.grip = { (g.x - s.lo.x) * u, (g.y - s.lo.y) * u, (g.z - s.lo.z) * u };
            if (length(w.bladeTip - w.bladeBase) < 1e-6) { w.bladeBase = w.grip + V3{ 0, 2.6, 0 }; w.bladeTip = { w.grip.x, s.sy * 16.0, w.grip.z }; }
        }
        return true;
    }

// ---------------------------------------------------------------- his cape
const CapeShape* App::CapeOf(const std::string& model) {   // the cape a model is (nullptr: it isn't one)
        if (model.empty()) return nullptr; auto mi = meshModels.find(model); if (mi == meshModels.end() || !mi->second.clips.empty() || mi->second.raw.size() > 20000) return nullptr;
        auto it = capeShapes.find(model); if (it == capeShapes.end()) { CapeShape s; s.from(mi->second); it = capeShapes.emplace(model, s).first; } return it->second.cols ? &it->second : nullptr;
    }
void App::CapeStep(EnemyRt& r, const EnemyDef& d, const MeshModel& m, double dt) {
        r.capeOn = false; const CapeShape* s = CapeOf(d.cape); if (!s || r.lastPose.size() != m.parts.size() * 9) return; int torso = -1; for (int i = 0; i < (int)m.parts.size(); i++) if (m.parts[i].name == "torso") torso = i; if (torso < 0) return;
        if (r.capeOf != d.cape || r.capeQ != settings.capePhysics) { r.cape.make(*s, settings.capePhysics); r.capeOf = d.cape; r.capeQ = settings.capePhysics; r.capeMesh = MeshModel{}; r.capeGpu = ModelGpu{}; }
        if (r.run.hidden) { r.cape.hung = false; return; }
        std::vector<V3> hang = m.partCarry(r.lastPose, torso, r.cape.rest); for (V3& q : hang) q = objectPoint(r.at, m.frame(), { (q.x - m.lo.x) * m.unitScale, (q.y - m.lo.y) * m.unitScale, (q.z - m.lo.z) * m.unitScale });
        const double h = (r.at.yaw) * 3.14159265358979 / 180, px = m.unitScale * r.scale; const V3 back = r.cape.backOf(hang, V3{ std::sin(h), 0, std::cos(h) }); const double away = length(r.pos - player.feet);
        capeWind += dt; const bool still = heroDarkIn > 0.5f; const V3 wind = still ? V3{ 0, 0, 0 } : V3{ std::sin(capeWind * 0.7) * 5 + std::sin(capeWind * 1.9) * 3, 0, std::cos(capeWind * 0.53) * 4 } * px;   // (a light wind; none in the dark zones)
        if (away > 40) { r.cape.p = r.cape.was = hang; r.cape.hung = false; } else r.cape.step(dt, CapeCloth{}, hang, back, r.body, r.pos.y, wind, px);
        const MeshModel& cm = meshModels[d.cape]; r.capeAt = WorldObject{}; r.capeAt.model = d.cape; r.capeAt.kind = ObjKind::Prop; r.capeAt.pos = r.pos - V3{ 8, 8, 8 }; r.capeAt.scale = 1; r.capeMesh.unitScale = 1;
        std::vector<MeshVert> v; r.cape.mesh(r.body, back, px, r.capeAt.pos - cm.frame().pivot, v, r.capeMesh.idx); UploadMeshVerts(r.capeGpu, r.capeMesh, v); r.capeGpu.mesh = true; r.capeGpu.tex = GpuModel(d.cape).tex; r.capeOn = !v.empty();
    }

// ---------------------------------------------------------------- his sword, standing in the floor
int App::BossSwordInReach(V3* out) const {
        int best = -1; double bd = 1.7;
        for (const WorldObject& o : objects) {
            if (o.kind != ObjKind::Enemy || inv.has(o.id) || Gone(o)) continue; const EnemyDef* d = enemyBook.find(o.enemy.type); auto it = enemyRt.find(o.id); if (!d || !d->boss || d->leaves.empty() || it == enemyRt.end()) continue; const EnemyRt& r = it->second;
            if (!r.run.dead || !r.sword || r.run.st != EnemyState::Pile || !r.bladeOn) continue; V3 at = (r.blade1[0] + r.blade1[1]) * 0.5; at.y = r.pos.y; V3 rel = at - player.feet; if (std::fabs(rel.y) > 1.5) continue; rel.y = 0; const double l = length(rel); if (l >= bd || (l > 0.4 && (rel.x * std::sin(heroYaw) + rel.z * std::cos(heroYaw)) / l < 0.3)) continue; bd = l; best = (int)o.id; if (out) *out = at;
        }
        return best;
    }
void App::BossSwordTake(uint32_t id) {
        for (const WorldObject& o : objects) if (o.id == id) { const EnemyDef* d = enemyBook.find(o.enemy.type); if (!d || inv.has(id)) return; const ItemDef* it = items.find(d->leaves); if (!it) { Toast("His item is missing (Enemies > Leaves behind)"); return; }
            WorldObject p; p.id = id; p.kind = ObjKind::Pickup; p.name = it->name; p.pickup.type = PickupType::Item; p.pickup.name = it->id; p.pickup.amount = 1; std::string said; if (!inv.collect(p, play.health, playRules.maxHealth, said, &bag, &items)) { Toast(said.empty() ? "He leaves it there" : said); return; }
            inv.taken[id] = -1; FoundShow({ { it->id, it->name, 1, 0 } }); if (playerSounds.itemTaken.empty()) GameSnd(&PlayerSounds::pickHealth, SND_WORLD); Signal(When::Pickup, o.name, it->id); return; }
    }
void App::BossItem(EnemyDef& d) {   // his sword as an item the hero can wear: held like the project's other swords, by its own grip
        auto mi = meshModels.find(d.model); WeaponDef own; if (mi == meshModels.end() || !EnemyWeapon(d, mi->second, own)) { Toast("Pick his sword first"); return; } std::string nm = own.model; if (!nm.empty()) nm[0] = (char)std::toupper((unsigned char)nm[0]); for (size_t i = 1; i < nm.size(); i++) if (nm[i - 1] == ' ') nm[i] = (char)std::toupper((unsigned char)nm[i]);
        const WeaponDef* have = nullptr; const WeaponDef* like = nullptr; for (const WeaponDef& w : game.weapons) if (w.kind == WeaponKind::Sword) { if (w.model == own.model) have = &w; if (!like && !w.model.empty()) like = &w; }
        std::string wname; if (have) wname = have->name; else { WeaponDef w = like ? *like : defaultWeapon(WeaponKind::Sword, nm, own.model); w.name = nm; w.model = own.model; w.grip = own.grip; w.bladeBase = own.bladeBase; w.bladeTip = own.bladeTip; if (!like) w.hand = own.hand; game.weapons.push_back(w); wname = nm; game.save(gamePath); }
        ItemDef it; const ItemDef* base = nullptr; for (const ItemDef& q : items.defs) if (q.kind == ItemKind::Weapon && q.icon == ItemIcon::Sword && (!base || q.value > base->value)) base = &q; if (base) it = *base;   // (its numbers: like the best sword there is; to be changed in the Item maker)
        it.name = nm; it.id = items.uniqueId(nm); it.kind = ItemKind::Weapon; it.icon = ItemIcon::Sword; it.line = "Long sword"; it.flavour.clear(); it.picture.clear(); it.weapon = wname; it.w = 1; it.h = std::max(3, it.h); items.defs.push_back(it); items.save(projectDir + "/items.txt"); d.leaves = it.id; Toast(nm + " is an item now: its numbers are in the Item maker");
    }

// ---------------------------------------------------------------- the shadow step
void App::BossSmoke(V3 feet, double tall, bool back) {   // black smoke with a dark red light in it
        for (int k = 0; k < 2; k++) {
            ParticleSettings p; p.rate = 0; p.burst = k ? 46 : 110; p.life = k ? 0.6f : 1.2f; p.lifeVar = 0.4f; p.spread = 180; p.speed = (k ? 1.8f : 1.0f) * (back ? 1.5f : 1.f); p.speedVar = 0.5f; p.gravity = 0.6f; p.drag = 1.6f; p.area = PArea::Box; p.areaSize = { 0.32, tall * 0.42, 0.32 }; p.shape = k ? PShape::Dot : PShape::Smoke;
            p.size0 = k ? 0.09f : 0.5f; p.size1 = k ? 0.02f : 0.9f; p.additive = k > 0; p.glow = k ? 2.6f : 0.f; p.color0 = k ? 0xFF3A1C : 0x120406; p.color1 = k ? 0x780A08 : 0x000000; p.alpha0 = k ? 0.95f : 0.88f; p.alpha1 = 0; SpawnFx(p, feet + V3{ 0, tall * 0.5, 0 }, { 0, 1, 0 });
        }
    }
void App::BossLeaps(EnemyRt& r, const EnemyDef& d, double px) {   // gone: somewhere else in the room, facing him
        BossSmoke(r.pos, r.tall, false); r.leftAt = r.pos; V3 to;
        if (enemyBlinkSpot(*world, r.pos, r.home, std::min(18.0, (double)d.lose), player.feet, player.yaw, px, r.run.rng, to)) { r.pos = to; r.off = 0; r.vy = 0; r.shove = { 0, 0, 0 }; r.way = NpcWay{}; r.wayT = 0; r.noWay = 0; }
        const V3 th = player.feet - r.pos; r.heading = std::atan2(th.x, th.z) * 180 / 3.14159265358979; r.swingBy = heroCombat.swing;
    }

// ---------------------------------------------------------------- his end
float App::BossFire(const EnemyRt& r, const EnemyDef& d) const {   // how far he is in burning up, as the shader takes it: 0 .. -1 glowing, .. -2 burnt away
        const EnemyMoves* mv = d.boss ? MovesOf(d) : nullptr; if (!mv || !mv->burns() || !r.run.dead) return 0; if (r.run.st == EnemyState::Pile) return -2; if (r.run.st != EnemyState::Collapse) return 0;
        const double f = r.run.ct * 24; const float b = EnemyMoves::curve(mv->burnt, f); return -(b > 0 ? 1 + b : EnemyMoves::curve(mv->glow, f));
    }
bool App::BossFalls(const WorldObject& o, const EnemyDef& d) {   // the last blow: a short scene, his control off. What he leaves comes at its end
        const EnemyMoves* mv = MovesOf(d); auto it = enemyRt.find(o.id); if (!d.boss || !mv || !mv->burns() || it == enemyRt.end()) return false;
        const EnemyRt& r = it->second; bossEnd = BossEnd{}; bossEnd.id = o.id; bossEnd.on = true; bossEnd.at = r.pos; bossEnd.scale = r.scale; bossEnd.yaw = r.heading * 3.14159265358979 / 180;
        const V3 f{ std::sin(bossEnd.yaw), 0, std::cos(bossEnd.yaw) }, rt{ f.z, 0, -f.x }; const double u = r.scale / 16; double room[2]; for (int k = 0; k < 2; k++) { const V3 from = r.pos + V3{ 0, 1.2, 0 }, dir = normalize(rt * (k ? -1.0 : 1.0) * 46 + V3{ 0, 4, 0 }); Hit h; room[k] = world->raycast(from, dir, 46 * u, h) ? h.t : 99; }
        bossEnd.side = room[1] > room[0] ? -1 : 1; player.vel = { 0, 0, 0 }; return true;
    }
void App::BossStep(double dt) {
        SceneStep(dt);
        // who fights: his music, his bar
        uint32_t who = 0; const EnemyDef* wd = nullptr;
        if (playMode) for (const WorldObject& o : objects) { if (o.kind != ObjKind::Enemy) continue; auto it = enemyRt.find(o.id); const EnemyDef* d = enemyBook.find(o.enemy.type); if (it != enemyRt.end() && d && d->boss && it->second.run.set && it->second.run.awake() && !evSlain.count(o.id)) { who = o.id; wd = d; } }
        if (who != bossId) { if (who) { bossLag = 1; bossIn = 0; } bossId = who; }
        bossIn = std::clamp(bossIn + (float)dt * (who ? 1.6f : -2.f), 0.f, 1.f);
        const bool fights = wd && !wd->music.empty(), plays = fights || scene.on; if (fights && !bossMusic) { bossMusic = true; bossMusicWas = musicUse; PlayMusic(wd->music, 0.4f); } else if (!plays && bossMusic) { bossMusic = false; if (playMode && !bossMusicWas.empty()) PlayMusic(bossMusicWas, 2.5f); else StopMusic(bossEnd.on ? 2.5f : 1.2f); bossMusicWas = SoundUse{}; }
        if (!bossEnd.on) return;
        // the end
        auto it = enemyRt.find(bossEnd.id); const WorldObject* o = nullptr; for (const WorldObject& x : objects) if (x.id == bossEnd.id) o = &x; const EnemyDef* d = o ? enemyBook.find(o->enemy.type) : nullptr;
        if (!playMode) { bossEnd = BossEnd{}; return; } if (it == enemyRt.end() || !d) { bossEnd.on = false; return; }
        EnemyRt& r = it->second; const double was = bossEnd.t * 24; bossEnd.t += dt; const double f = bossEnd.t * 24; player.vel.x = player.vel.z = 0; auto passed = [&](double k) { return was < k && f >= k; };
        if (passed(88)) { EnemySound(*d, r, EnemyDef::Burn); if (settings.screenShake > 0) camShake = std::max(camShake, 0.5f); }
        const float fire = -BossFire(r, *d);
        if (fire > 0.3f && fire < 2 && (bossEnd.spark -= dt) <= 0) {   // embers off him, more and more
            bossEnd.spark = 0.045; auto mi = meshModels.find(r.at.model);
            if (mi != meshModels.end()) for (const V3& p : BodyPoints(r, mi->second, fire > 1 ? 7 : 2, (uint32_t)(bossEnd.t * 1e4) + 3)) { ParticleSettings e; e.rate = 0; e.burst = fire > 1 ? 3 : 1; e.life = 1.5f; e.lifeVar = 0.5f; e.spread = 60; e.speed = fire > 1 ? 1.1f : 0.5f; e.speedVar = 0.6f; e.gravity = 1.1f; e.drag = 0.9f; e.size0 = 0.055f; e.size1 = 0.012f; e.glow = 3.2f; e.shape = PShape::Dot; e.color0 = 0xFFD27A; e.color1 = 0xE0300C; e.alpha0 = 1; e.alpha1 = 0; SpawnFx(e, p, { 0, 1, 0 }); }
        }
        if (f >= 150 + 26) { bossEnd.on = false; const WorldObject oo = *o; const EnemyDef dd = *d; EnemyDied(oo, dd, true); }
    }
void App::BossCamera(V3& eye, V3& target, float& fov) const {   // beside them at first, then closer to him; back again when he burns (his own frame: right, up, ahead; model pixels)
        struct Key { double f; V3 e, t; float v; }; static const Key K[] = { { 0, { 52, 24, 16 }, { 0, 18, 10 }, 48 }, { 31, { 46, 20, -2 }, { 0, 17, -12 }, 46 }, { 60, { 24, 18, 6 }, { 0, 21, -25 }, 42 }, { 88, { 15, 13, 6 }, { 0, 22, -25 }, 44 }, { 108, { 34, 18, 20 }, { 0, 20, -22 }, 50 }, { 176, { 44, 22, 32 }, { 0, 13, -10 }, 50 } };
        const double f = bossEnd.t * 24; int i = 0; const int n = (int)(sizeof K / sizeof K[0]); while (i + 2 < n && f > K[i + 1].f) i++; double k = std::clamp((f - K[i].f) / (K[i + 1].f - K[i].f), 0.0, 1.0); k = k * k * (3 - 2 * k);
        const V3 fw{ std::sin(bossEnd.yaw), 0, std::cos(bossEnd.yaw) }, rt{ fw.z, 0, -fw.x }; const double u = bossEnd.scale / 16.0; auto W = [&](V3 h) { return bossEnd.at + (rt * (h.x * bossEnd.side) + V3{ 0, h.y, 0 } + fw * h.z) * u; };
        eye = W(K[i].e + (K[i + 1].e - K[i].e) * k); target = W(K[i].t + (K[i + 1].t - K[i].t) * k); fov = (float)(K[i].v + (K[i + 1].v - K[i].v) * k);
    }

// ---------------------------------------------------------------- the bar, and trying out his health
void App::BossBar(ImDrawList* dl) {
        if (bossIn <= 0 || SceneOn() || menuOn) return; const WorldObject* o = nullptr; for (const WorldObject& x : objects) if (x.id == bossId) o = &x; auto it = enemyRt.find(bossId); const EnemyDef* d = o ? enemyBook.find(o->enemy.type) : nullptr; if (!d || it == enemyRt.end()) return;
        const EnemyRun& r = it->second.run; const float s = rh / 1080.f, w = 820 * s, h = 13 * s, x0 = std::round(vx + ((float)rw - w) * 0.5f), y = std::round(vy + 968 * s), a = bossIn, hp = std::clamp(r.hp / enemyHealth(*d, r), 0.f, 1.f);
        bossLag = std::max(hp, bossLag - (float)std::min(0.1, frameDt) * (r.sinceHit > 0.7 ? 0.45f : 0.f)); auto col = [&](int R, int G, int B, float al) { return IM_COL32(R, G, B, (int)(255 * std::clamp(al * a, 0.f, 1.f))); };
        SpacedText(dl, 25 * s, ImVec2(vx + (float)rw * 0.5f + 1.5f * s, y - 36 * s + 1.5f * s), col(0, 0, 0, 0.8f), d->name.c_str(), 0.16f); SpacedText(dl, 25 * s, ImVec2(vx + (float)rw * 0.5f, y - 36 * s), col(236, 230, 218, 1), d->name.c_str(), 0.16f);
        dl->AddRectFilled(ImVec2(x0 - 3 * s, y - 3 * s), ImVec2(x0 + w + 3 * s, y + h + 3 * s), col(8, 6, 6, 0.86f)); dl->AddRect(ImVec2(x0 - 3 * s, y - 3 * s), ImVec2(x0 + w + 3 * s, y + h + 3 * s), col(122, 104, 78, 0.9f), 0.f, 0, std::max(1.f, s));
        const float wl = w * bossLag * std::min(1.f, a * 1.2f), wh = w * hp * std::min(1.f, a * 1.2f); dl->AddRectFilled(ImVec2(x0, y), ImVec2(x0 + wl, y + h), col(214, 176, 96, 0.85f)); dl->AddRectFilledMultiColor(ImVec2(x0, y), ImVec2(x0 + wh, y + h), col(150, 22, 22, 1), col(178, 30, 26, 1), col(92, 10, 12, 1), col(74, 8, 10, 1));
        const bool kneels = r.st == EnemyState::Stagger; auto mi = meshModels.find(d->model); const float st = kneels && mi != meshModels.end() ? (float)std::max(0.0, 1 - r.t / enemyKneels(*d, mi->second)) : std::clamp(r.poise / enemyPoise(*d, r), 0.f, 1.f);
        if (st > 0.004f) dl->AddRectFilled(ImVec2(vx + ((float)rw - w * st) * 0.5f, y + h + 6 * s), ImVec2(vx + ((float)rw + w * st) * 0.5f, y + h + 10 * s), kneels ? col(255, 214, 120, 1) : col(214, 206, 190, 0.6f));
        if (bossTellT > 0) { bossTellT -= (float)frameDt; char t[96]; snprintf(t, sizeof t, "%.0f / %.0f", r.hp, enemyHealth(*d, r)); SpacedText(dl, 18 * s, ImVec2(x0 + w - 60 * s, y - 28 * s), col(236, 230, 218, 0.9f), t, 0.04f); }
    }
std::string App::BossCuts(const EnemyDef& d) const {   // how long that takes with the sword he has now
        float sum = 0; for (Move mv : { Move::Light1, Move::Light2, Move::Light3, Move::Light4, Move::Light5 }) { float dm = 1, sm = 1; std::string use; HeroHitNumbers(mv, dm, sm, use); sum += moveDamage(mv) * dm; }
        const float hp = d.health * difficulty(journeyHard).health; char t[128]; snprintf(t, sizeof t, "about %.0f cuts (%.0f full combos) with this sword", std::ceil(hp / std::max(0.1f, sum / 5)), std::ceil(hp / std::max(0.1f, sum))); return t;
    }
bool App::BossHealthKey(WPARAM k) {   // in play from the editor: Page up / Page down change the boss's health at once (with Shift: more at a time)
        if (gameOnly || !playMode || paused || menuOn || (k != VK_PRIOR && k != VK_NEXT && k != VK_HOME)) return false; EnemyDef* d = nullptr; uint32_t id = bossId; double best = 40;
        for (const WorldObject& o : objects) { if (o.kind != ObjKind::Enemy) continue; EnemyDef* q = enemyBook.find(o.enemy.type); if (!q || !q->boss) continue; const double l = length(FoePos(o) - player.feet); if (o.id == bossId || (!bossId && l < best)) { d = q; best = l; id = o.id; } }
        if (!d) return false;
        if (k == VK_HOME) { if (bossEnd.on) return true; for (const WorldObject& o : objects) if (o.id == id) { evSlain.erase(id); evHeld.erase(id); inv.taken.erase(id); enemyRt.erase(id); play.health = playRules.maxHealth; Toast(d->name + " stands again"); } return true; }   // (Home: the fight once more)
        const float was = d->health, by = (Down(VK_SHIFT) ? 250.f : 50.f) * (k == VK_PRIOR ? 1 : -1); d->health = std::clamp(std::round((was + by) / 10) * 10, 50.f, 20000.f);
        for (const WorldObject& o : objects) if (o.kind == ObjKind::Enemy && enemyBook.find(o.enemy.type) == d) if (auto it = enemyRt.find(o.id); it != enemyRt.end() && it->second.run.set) it->second.run.hp *= d->health / std::max(1.f, was);   // (he keeps his share)
        EnemiesSave(); bossTellT = 6; char t[256]; snprintf(t, sizeof t, "%s: %.0f health, %s", d->name.c_str(), d->health, BossCuts(*d).c_str()); Toast(t); return true;
    }
