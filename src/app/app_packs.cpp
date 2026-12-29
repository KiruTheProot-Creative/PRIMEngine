// app_packs.cpp : enemies that turn up by themselves (packs.h): the rules of this world, a place out of his sight, the howl, the hunt, gone again
#include "app.h"

static const V3 kUp{ 0, 1, 0 };

bool App::PackIn(const std::string& where, V3 p) const {   // is this place in a rule's area
        if (where.empty()) return true;
        if (where.rfind("a:", 0) == 0) { const int id = std::atoi(where.c_str() + 2); for (const MapArea& a : mapNotes.areas) if (a.id == id) return areaContains(a, p.x, p.z); return false; }
        if (where.rfind("z:", 0) == 0) for (const EnvZone& z : info.zones) if (where.compare(2, std::string::npos, z.name) == 0 && !z.gone() && z.contains(p + V3{ 0, 0.9, 0 })) return true;
        return false;
    }
std::string App::PackWhere(const std::string& where) const {
        if (where.empty()) return "The whole world (but its dark zones)";
        if (where.rfind("a:", 0) == 0) { const int id = std::atoi(where.c_str() + 2); for (const MapArea& a : mapNotes.areas) if (a.id == id) return "Area: " + (a.name.empty() ? "(no name)" : a.name); return "(this area is gone)"; }
        for (const EnvZone& z : info.zones) if (where.compare(2, std::string::npos, z.name) == 0) return "Zone: " + z.name; return "(this zone is gone)";
    }
bool App::PackSees(V3 p) const { return NpcSeen(p) && (SeesFrom(camPos, p + kUp * 1.1) || SeesFrom(camPos, p + kUp * 0.3)); }   // could he see one of them standing there now
bool App::PackCalm() const {   // nothing else is going on, and nobody near who would mind
        if (play.dead() || player.flying || talk.on || zoneRun.stage || FinisherOn() || deathFin.which >= 0 || heroSwim || heroLedge || heroResting || SceneOn() || enemyPack.fighting > 0 || shiftRun.st == ShifterRun::Fighting) return false;
        for (const NpcRt& r : npcRt) if (r.placed && length(r.at.pos - player.feet) < 30) return false;
        for (const WorldObject& o : objects) if ((o.kind == ObjKind::Checkpoint || (o.kind == ObjKind::Beacon && inv.has(o.id))) && length(o.pos - player.feet) < 24) return false;   // (a shrine, a white light)
        return true;
    }
void App::PackSound(const EnemyDef& d, V3 at) {   // heard from far off, from their side
        const V3 e = player.eye(), v = at - e; const double l = length(v); if (l > 15) at = e + v * (15 / l);
        for (int k : { (int)EnemyDef::Howl, (int)EnemyDef::Notice }) { if (!d.sounds[k].empty()) { PlaySoundIn(SND_ENEMIES, d.sounds[k], 1, &at); return; } if (EnemySlotSound(d, k, at)) return; }
    }
void App::PackGone(uint32_t id) {   // one of them is out of the world
        for (size_t i = objects.size(); i-- > 0;) if (objects[i].id == id) objects.erase(objects.begin() + i);
        evSlain.erase(id); packHunt.erase(id); enemyEyesFx.erase(id); enemyRt.erase(id); if (heroLockId == id) heroLockId = 0;
    }
void App::PacksClear() {   // all of them (a rest, his death, another world, the end of play)
        if (packHunt.empty() && packRun.st == PackRun::Waiting) return;
        while (!packHunt.empty()) PackGone(packHunt.begin()->first); const double rest = std::max(packRun.rest, 60.0); const uint32_t rng = packRun.rng; packRun = PackRun{}; packRun.rng = rng; packRun.rest = rest; packWay = NpcWay{}; packTries = 0;
    }
bool App::PackComes(const PackRule& q) {   // there they stand. False: not a good moment for it, he would see them
        std::vector<const EnemyDef*> kinds; for (const std::string& k : q.kinds) if (const EnemyDef* d = enemyBook.find(k); d && !d->boss && meshModels.count(d->model)) kinds.push_back(d); if (kinds.empty()) return false;
        const std::vector<V3> at = packPlaces(*world, packRun.at, player.feet, packSize(packRun, q), [&](V3 p) { return PackSees(p) || !PackIn(q.where, p); }); if (at.empty()) return false;
        if (objects.capacity() < objects.size() + at.size() + 2) objects.reserve(objects.size() + 64);
        for (const V3& p : at) {
            const EnemyDef* d = kinds[std::min(kinds.size() - 1, (size_t)(packRun.rnd() * kinds.size()))]; const uint32_t id = kPackId + (uint32_t)(packNext++ % kPackIds); PackGone(id);
            WorldObject n; n.id = id; n.kind = ObjKind::Enemy; n.name = d->name; n.model = d->model; n.enemy.type = d->id; n.collide = Collide::None; n.scale = HeroBodyScale() * d->size; n.pos = p; n.yaw = std::atan2(player.feet.x - p.x, player.feet.z - p.z) * 180 / 3.14159265358979 + 180; objects.push_back(n); packHunt[id] = PackHunt{};
        }
        LogI("A pack of " + std::to_string(at.size()) + " turns up, " + std::to_string((int)length(packRun.at - player.feet)) + " blocks away"); return true;
    }
void App::PacksStep(double dt) {
        if (!playMode || !world) { PacksClear(); return; }
        if (packWorld != CurrentWorld()) { PacksClear(); packWorld = CurrentWorld(); packRun.rng ^= GetTickCount() | 1; }
        if (info.packs.empty() && packHunt.empty()) return;
        // the ones that are out
        PackNow n; std::vector<uint32_t> away;
        for (auto& kv : packHunt) {
            auto it = enemyRt.find(kv.first); WorldObject* o = nullptr; for (WorldObject& q : objects) if (q.id == kv.first) o = &q; if (!o) { away.push_back(kv.first); continue; } n.there++;
            if (it == enemyRt.end() || !it->second.run.set) { n.alive++; continue; } EnemyRt& r = it->second; const bool busy = heroFin.victim == kv.first || deathFin.victim == kv.first; const double dist = length(r.pos - player.feet);
            if (r.run.dead) { if (r.gone || (!busy && dist > 30 && !PackSees(r.pos))) away.push_back(kv.first); continue; }
            n.alive++; o->pos = r.pos;   // (where it is counts as its place: the ground there is loaded, not where it came from)
            const PackRule* q = packRun.rule >= 0 && packRun.rule < (int)info.packs.size() ? &info.packs[packRun.rule] : nullptr; const bool was = kv.second.off;
            if (packHunts(kv.second, dist, r.sees, !play.dead(), q && PackIn(q->where, player.feet), dt)) { r.home = r.pos; r.homeHeading = r.heading; if (r.run.unseen > 3) r.run.unseen = 3; }   // (its nose: it doesn't lose him behind the next tree)
            else { if (!was) { r.home = packRun.at; r.run.unseen = 99; } if (!busy && dist > 18 && !PackSees(r.pos)) away.push_back(kv.first); }   // (off it trots, and once nobody looks it is gone)
        }
        for (uint32_t id : away) { PackGone(id); }
        const double hour = std::fmod(std::fmod((double)settings.timeOfDay, 24.0) + 24.0, 24.0); bool dark = false; for (const EnvZone& z : info.zones) dark = dark || (z.dark && !z.gone() && z.contains(player.feet + V3{ 0, 0.9, 0 }));
        n.rule = packRuleAt(info.packs, hour, dark, [&](const std::string& w) { return PackIn(w, player.feet); });
        if (n.rule >= 0 && info.packs[n.rule].where.empty()) { Hit h; if (world->raycast(player.eye(), kUp, 14, h)) n.rule = packRun.st == PackRun::Called ? packRun.rule : n.rule; if (world->raycast(player.eye(), kUp, 5, h)) n.calm = false; }   // (the whole world: not while he is in a house or a cave)
        n.calm = n.calm && PackCalm();
        const PackDo w = packStep(packRun, info.packs, n, dt); if (w == PackDo::None) return; const PackRule& q = info.packs[packRun.rule];
        if (w == PackDo::Come) { packCame(packRun, PackComes(q)); if (packRun.st == PackRun::Looking) { packTries = 0; packWay = NpcWay{}; } return; }
        // a place for them: a few tries each frame, then whether they can get to him from there
        if (packWay.state() == NpcWay::Looking) { packWay.step([&](int x, int y, int z) { return enemyCell(*world, x, y, z); }, 60); if (packWay.state() == NpcWay::Looking && packWay.looked < 5000) return; }
        if (packWay.state() == NpcWay::Found) {
            packWay = NpcWay{}; packTries = 0; const bool first = !packRun.heard; packFound(packRun, &packLook);
            if (first && q.call) { for (const std::string& k : q.kinds) if (const EnemyDef* d = enemyBook.find(k)) { PackSound(*d, packLook + kUp); break; } } else if (first) packRun.t = 9; return;
        }
        packWay = NpcWay{}; if (packTries > 240) { packTries = 0; packFound(packRun, nullptr); return; }
        for (int k = 0; k < 2; k++, packTries++) if (packSpot(*world, player.feet, packRun, [&](V3 p) { return PackSees(p); }, [&](V3 p) { return PackIn(q.where, p); }, packLook)) { packTries += 12; packWay.start(packLook, player.feet, 2.5); break; }
    }

bool App::PackFields(PackRule& r) {   // one rule's settings. True: something changed
        bool ch = false; ImGui::PushID(&r); Prop("Name"); ImGui::InputText("##pkn", &r.name); ch |= ImGui::IsItemDeactivatedAfterEdit();
        Prop("Where"); if (ImGui::BeginCombo("##pkw", PackWhere(r.where).c_str())) {
            auto pick = [&](const std::string& w) { ImGui::PushID(w.c_str()); if (ImGui::Selectable(PackWhere(w).c_str(), w == r.where)) { r.where = w; ch = true; } ImGui::PopID(); };
            pick(""); for (const MapArea& a : mapNotes.areas) pick("a:" + std::to_string(a.id)); for (const EnvZone& z : info.zones) if (!z.name.empty()) pick("z:" + z.name); ImGui::EndCombo(); }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Draw an area in the Map editor (its Area tool) or take a dark zone. An area or zone\nof its own goes before the whole world.");
        ImGui::SeparatorText("Who comes"); int n = 0; for (const EnemyDef& e : enemyBook.list) { if (e.boss) continue; n++; ImGui::PushID(e.id.c_str()); auto it = std::find(r.kinds.begin(), r.kinds.end(), e.id); bool on = it != r.kinds.end(); if (ImGui::Checkbox(e.name.empty() ? e.id.c_str() : e.name.c_str(), &on)) { if (on) r.kinds.push_back(e.id); else r.kinds.erase(it); ch = true; } ImGui::SameLine(); ImGui::TextDisabled("(%s)", e.model.c_str()); ImGui::PopID(); }
        if (!n) ImGui::TextDisabled("No enemies yet: make one on the left first."); else if (r.kinds.empty()) ImGui::TextColored(ImVec4(1, 0.6f, 0.4f, 1), "Tick at least one, else nobody comes.");
        Prop("How many"); ImGui::DragIntRange2("##pkc", &r.from, &r.to, 0.05f, 1, kPackMost, "from %d", "to %d"); ch |= ImGui::IsItemDeactivatedAfterEdit(); r.from = std::clamp(r.from, 1, kPackMost); r.to = std::clamp(r.to, r.from, kPackMost);
        Prop("How often"); ImGui::SliderFloat("##pkm", &r.minutes, 0.2f, 30, "about every %.1f minutes", ImGuiSliderFlags_Logarithmic); ch |= ImGui::IsItemDeactivatedAfterEdit(); r.minutes = std::clamp(r.minutes, 0.2f, 120.f);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("The first one comes a little sooner. Fights, talks and rests don't count.\nTo try it out: 0.2 minutes.");
        Prop("When"); const char* w[3] = { "Day and night", "Only at night (20 to 6)", "Only by day" }; ch |= ImGui::Combo("##pkt", &r.when, w, 3);
        Prop("Heard first"); ch |= ImGui::Checkbox("a howl from their side, then they come", &r.call); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Kinds without a howl: the sound they make when they notice him.");
        ImGui::PopID(); return ch;
    }
void App::PacksUI() {
        Hint("Enemies that turn up by themselves in this world. They start out of the hero's sight and hunt him; if he gets away they give up. Never during a fight, near NPCs, at shrines, or while he is in a house.");
        bool save = false; int kill = -1; for (int i = 0; i < (int)info.packs.size(); i++) { PackRule& r = info.packs[i]; ImGui::PushID(i); save |= ImGui::Checkbox("##pko", &r.on); if (ImGui::IsItemHovered()) ImGui::SetTooltip("On or off"); ImGui::SameLine(); const std::string t = (r.name.empty() ? "(no name)" : r.name) + "   -   " + PackWhere(r.where) + "###pk"; if (ImGui::CollapsingHeader(t.c_str(), i == packSel ? ImGuiTreeNodeFlags_DefaultOpen : 0)) { save |= PackFields(r); if (ImGui::Button("Delete this one")) kill = i; } ImGui::PopID(); }
        if (kill >= 0) { info.packs.erase(info.packs.begin() + kill); save = true; }
        if (ImGui::Button("+ Enemies turn up")) { PackAdd(""); save = true; } if (save) ZonesSave();
    }
void App::PackAdd(const std::string& where) {   // a new rule: wolves (a dark zone: bone wolves), if there are any
        PackRule r; r.where = where; bool dark = false; for (const EnvZone& z : info.zones) dark = dark || (z.dark && where == "z:" + z.name);
        for (int pass = 0; pass < 2 && r.kinds.empty(); pass++) for (const EnemyDef& e : enemyBook.list) if (e.prefix == "wolf_" && (pass || (e.eyes == dark))) { r.kinds.push_back(e.id); r.name = e.name + (e.name.empty() ? "" : " pack"); break; }
        if (r.name.empty()) r.name = "A pack"; info.packs.push_back(r); packSel = (int)info.packs.size() - 1; packRun.rule = -1;
    }
void App::PackLink(const std::string& where) {   // (the Map editor's side panel) what turns up here, and the way to its settings
        int k = -1; for (int i = 0; i < (int)info.packs.size(); i++) if (info.packs[i].where == where) k = i;
        if (k >= 0) { PackRule& r = info.packs[k]; if (ImGui::Checkbox("Enemies turn up here", &r.on)) ZonesSave(); ImGui::TextDisabled("%s, %d to %d", r.name.c_str(), r.from, r.to); if (ImGui::Button("Its settings...")) { packSel = k; enemySel = -3; enemyWin = true; } }
        else if (ImGui::Button("Enemies turn up here...")) { PackAdd(where); ZonesSave(); enemySel = -3; enemyWin = true; }
    }
