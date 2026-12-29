// app_use.cpp : part of App (app.h) - the hero's hands on things (interact.h): chests, levers, things to pick up, heavy doors. Use (E): he
// walks up to the right place, turns to it, the clip plays and the thing happens on its frame. A hit breaks it off (what hadn't happened yet
// doesn't). Without a body model, or without the clip, it simply happens. What he got shows on a plate for a moment.
#include "app.h"
#include "uikit.h"
using namespace uik;

int App::UseInReach(const char** label) const {   // the chest, lever or thing on the ground he reaches and faces best (its object id), or -1
        if (!playMode || zoneRun.stage || SceneOn() || heroUse.kind || heroLedge || heroSwim || heroResting || talk.on || !player.onGround || player.flying || play.dead() || heroSt.locked || heroCombat.busy || heroFin.which >= 0 || heroRollOn) return -1;
        V3 fwd{ std::sin(heroYaw), 0, std::cos(heroYaw) }; int best = -1; double bs = -1;
        for (const WorldObject& o : objects) {
            const bool chest = o.kind == ObjKind::Chest, lever = o.kind == ObjKind::Lever, pick = o.kind == ObjKind::Pickup && o.pickup.byHand, beacon = o.kind == ObjKind::Beacon, button = o.kind == ObjKind::Button, sign = o.kind == ObjKind::Sign && !o.use.says.empty(); if (!chest && !lever && !pick && !beacon && !button && !sign) continue; if (sign && HeroInFight()) continue; if (button && pressT.count(o.id)) continue;
            const double away = std::max({ std::fabs(o.pos.x - player.feet.x), std::fabs(o.pos.y - player.feet.y), std::fabs(o.pos.z - player.feet.z) }); if (away > (beacon ? 24 : 6) || Gone(o)) continue;
            if (inv.has(o.id) && (!lever || o.use.stays)) continue;   // (empty, taken, pulled for good)
            FrameRef f = ModelOf(o); if (!f) continue; Box3 b = objectBounds(o, *f);
            if (player.feet.y > b.hi.y + 0.3 || player.feet.y < b.lo.y - 1.4) continue;
            V3 c = useMiddle(o, *f); if (!pick && !beacon && !useInFront(o, *f, player.feet)) continue;
            V3 rel = player.feet - c; rel.y = 0; const double reach = pick ? 1.7 : 1.3 + (beacon ? 0.5 + useHalf(o, *f, rel * (1 / std::max(0.05, length(rel)))) : useHalf(o, *f, useFront(o))); double s = doorReachScore(rel, fwd, reach);
            if (s < 0 && pick && length(rel) < 0.8) s = 0.4;   // (standing on it)
            if (s > bs) { bs = s; best = (int)o.id; if (label) *label = chest ? "Open" : lever ? "Pull" : beacon ? "Light the beacon" : button ? "Press" : sign ? o.id == signId ? "Done" : "Read" : "Pick up"; }
        }
        if (best < 0) if (const int b = BossSwordInReach(); b >= 0) { best = b; if (label) *label = "PULL IT OUT"; }
        return best;
    }

static const char* useClip(int kind) { return kind == 6 ? "lever_pull" : kind == 1 ? "chest_open" : kind == 2 ? "lever_pull" : kind == 3 ? "pick_up" : kind == 5 ? "beacon_light" : "door_push"; }

bool App::UseGo(int id) {   // Use on it: off he goes
        for (const WorldObject& o : objects) {
            if ((int)o.id != id) continue; FrameRef f = ModelOf(o); if (!f) return false;
            if (o.kind == ObjKind::Enemy) {   // a boss's sword, standing in the floor
                V3 at; if (BossSwordInReach(&at) != id) return false; heroUse = HeroUseRun{}; heroUse.kind = 6; heroUse.id = o.id; auto hm = meshModels.find(game.player.bodyModel); if (hm == meshModels.end() || !heroAnimOn || hm->second.findClip(useClip(6)) < 0) { UseDo(); heroUse = HeroUseRun{}; return true; }
                const double px = HeroBodyScale() / 16.0; V3 to = at - player.feet; to.y = 0; const double l = length(to); to = l > 0.05 ? to * (1 / l) : V3{ std::sin(heroYaw), 0, std::cos(heroYaw) }; heroUse.to.yaw = std::atan2(to.x, to.z); heroUse.to.feet = at - to * (13 * px); heroUse.to.feet.y = player.feet.y;
                combatCancel(heroCombat); bowCancel(heroBow); castCancel(heroCast); heroTargetOn = false; heroCrouchOn = false; if (heroDraw.stage != WeaponDraw::Away) heroDraw.putAway(); return true;
            }
            if (o.kind == ObjKind::Sign) { signId = signId == o.id ? 0 : o.id; if (signId && !o.use.sound.empty()) { const V3 at = o.pos; PlaySoundIn(SND_WORLD, o.use.sound, 1, &at); } return true; }   // (he only looks: nothing stops)
            if (o.kind == ObjKind::Button) {   // a button: a press, at once
                if (!o.use.key.empty() && !inv.keys.count(o.use.key)) { Toast("Locked: it needs the " + o.use.key); GameSnd(&PlayerSounds::doorLocked, SND_WORLD); return false; }
                heroUse = HeroUseRun{}; heroUse.id = o.id; UseDo(); heroUse = HeroUseRun{}; return true;
            }
            const int kind = o.kind == ObjKind::Chest ? 1 : o.kind == ObjKind::Lever ? 2 : o.kind == ObjKind::Pickup ? 3 : o.kind == ObjKind::Beacon ? 5 : 4;
            if ((kind <= 2 || kind == 5) && !o.use.key.empty() && !inv.keys.count(o.use.key)) { Toast("Locked: it needs the " + o.use.key); GameSnd(&PlayerSounds::doorLocked, SND_WORLD); return false; }
            heroUse = HeroUseRun{}; heroUse.kind = kind; heroUse.id = o.id;
            auto mi = meshModels.find(game.player.bodyModel);
            if (mi == meshModels.end() || !heroAnimOn || mi->second.findClip(useClip(kind)) < 0) { UseDo(); heroUse = HeroUseRun{}; return true; }   // (no such clip: it just happens)
            const double px = HeroBodyScale() / 16.0;
            heroUse.to = kind == 1 ? chestSpot(o, *f, px) : kind == 2 ? leverSpot(o, *f, px) : kind == 3 ? pickSpot(useMiddle(o, *f), player.feet, heroYaw, px) : kind == 5 ? beaconSpot(o, *f, player.feet, px) : pushSpot(o, *f, player.feet, px);
            heroUse.to.feet.y = player.feet.y;
            combatCancel(heroCombat); bowCancel(heroBow); castCancel(heroCast); heroTargetOn = false; heroCrouchOn = false; if (heroDraw.stage != WeaponDraw::Away) heroDraw.putAway();
            return true;
        }
        return false;
    }

void App::UseStep(Controls& c, V3 camFwd, V3 camRight, double dt) {
        if (!heroUse.kind) return;
        HeroUseRun& u = heroUse; auto mi = meshModels.find(game.player.bodyModel);
        if (mi == meshModels.end() || play.dead() || heroLedge || heroSwim || talk.on || heroSt.shot == HeroShot::Stagger || heroSt.shot == HeroShot::Knockdown || heroSt.shot == HeroShot::Lying) { u = HeroUseRun{}; return; }
        c = Controls{}; u.t += dt; heroDrawIdle = 0;
        V3 d = u.to.feet - player.feet; d.y = 0; const double l = length(d);
        auto slide = [&](V3 to) { if (dt < 1e-6) return; V3 v = to - player.feet; v.y = 0; v = v * (1 / dt); bool og = player.onGround; player.feet = world->moveBox(player.feet, v, player.halfW, player.height, dt, og, 0.5, 0.6); };
        if (u.stage == 0) {   // walking up to it
            if (l > 0.22 && u.t < 1.6) { V3 n = d * (1 / l); c.stick = true; const double k = l > 0.6 ? 0.6 : 0.4; c.stickX = (float)(dot(n, camRight) * k); c.stickY = (float)(dot(n, camFwd) * k); return; }
            if (l > 0.7) { u = HeroUseRun{}; return; }   // (something is in the way: he can't get there)
            u.stage = 1; u.t = 0; u.from = player.feet; u.yawFrom = heroYaw;
        }
        player.vel.x = player.vel.z = 0;
        if (u.stage == 1) {   // the last bit, turning to it, his weapons away
            double k = std::min(1.0, u.t / 0.22); k = k * k * (3 - 2 * k);
            slide(u.from + (u.to.feet - u.from) * k); heroYaw = u.yawFrom + std::remainder(u.to.yaw - u.yawFrom, 2 * 3.14159265358979) * k; heroYawSet = true;
            if (k < 1 || (heroDraw.stage != WeaponDraw::Away && u.t < 1.2)) return;
            const float leave = u.kind == 1 ? kChestLeave : u.kind == 2 || u.kind == 6 ? kLeverLeave : u.kind == 3 ? kPickLeave : u.kind == 5 ? kBeaconLeave : kPushLeave;
            if (!heroUseClip(mi->second, heroSt, useClip(u.kind), leave)) { if (u.t > 1.6) u = HeroUseRun{}; return; }
            u.stage = 2; u.t = 0; return;
        }
        if (heroSt.shot != HeroShot::Use) { if (u.t > 0.1) u = HeroUseRun{}; return; }   // (the clip is over)
        const float t = heroSt.shotT;
        if (!u.began && t >= (u.kind == 1 ? kChestLid : u.kind == 2 || u.kind == 6 ? kLeverMoves : u.kind == 3 ? kPickHand : u.kind == 5 ? kBeaconLit : kPushOpens)) {   // it starts to move: its sound
            u.began = true;
            for (const WorldObject& o : objects) if (o.id == u.id && (u.kind == 1 || u.kind == 2)) {
                V3 at = o.pos + V3{ 0, 0.5, 0 }; const SoundSet& s = u.kind == 1 ? playerSounds.chestOpen : playerSounds.leverPull;
                if (!o.use.sound.empty()) PlaySoundIn(SND_WORLD, o.use.sound, 1, &at); else PlaySoundIn(SND_WORLD, s.empty() ? playerSounds.doorOpen : s, 1, &at);
            }
        }
        if (!u.did && t >= (u.kind == 1 ? kChestGive : u.kind == 2 || u.kind == 6 ? kLeverDone : u.kind == 3 ? kPickHand : u.kind == 5 ? kBeaconLit : kPushOpens)) { UseDo(); if (!heroUse.kind) return; u.did = true; }
        if (u.kind == 4) { double w = pushTravel(t) * HeroBodyScale() / 16.0, step = w - u.went; u.went = w; if (step > 0) slide(player.feet + V3{ std::sin(u.to.yaw), 0, std::cos(u.to.yaw) } * step); }   // (walking with the door)
    }

void App::UseDo() {   // what it does
        for (size_t i = 0; i < objects.size(); i++) {
            if (objects[i].id != heroUse.id) continue; const WorldObject o = objects[i];   // (a copy: an event may change the objects)
            if (o.kind == ObjKind::Enemy) BossSwordTake(o.id);
            else if (o.kind == ObjKind::Chest) {
                inv.taken[o.id] = -1; std::vector<Found> got = chestGive(o.use, inv, bag, items); FoundShow(got); if (got.empty()) Toast("Empty");
                if (!bag.owed.empty()) Toast("Not all of it fits: the rest goes into the pack when there is room");
                Signal(When::ChestOpened, o.name);
            } else if (o.kind == ObjKind::Lever) {
                const bool on = !inv.has(o.id); if (on) inv.taken[o.id] = -1; else inv.taken.erase(o.id);
                WorkThings(o, on ? 1 : 0);
                Signal(on ? When::LeverPulled : When::LeverBack, o.name);
            } else if (o.kind == ObjKind::Button) {
                pressT[o.id] = 0.45f; if (o.use.stays) inv.taken[o.id] = -1; const V3 at = o.pos; if (!o.use.sound.empty()) PlaySoundIn(SND_WORLD, o.use.sound, 1, &at); else if (!playerSounds.leverPull.empty()) PlaySoundIn(SND_WORLD, playerSounds.leverPull, 1, &at);
                WorkThings(o, 2); Signal(When::Pressed, o.name);
            } else if (o.kind == ObjKind::Beacon) {   // lit, for good: its fire, and the dark zones tied to it lift (BeaconsStep)
                if (inv.has(o.id)) return; inv.taken[o.id] = -1; beaconLit[o.id] = 0; const V3 at = LightAt(o); flashes.push_back({ at, 0, V3{ 1.0, 0.9, 0.7 } * 9.0, 26 });
                SoundSet& s = playerSounds.leverPull; if (!o.use.sound.empty()) PlaySoundIn(SND_WORLD, o.use.sound, 1, &at); else if (!s.empty()) PlaySoundIn(SND_WORLD, s, 1, &at);
                Signal(When::BeaconLit, o.name);
            } else if (o.kind == ObjKind::Pickup) {
                std::string said; if (inv.has(o.id)) return;
                if (!inv.collect(o, play.health, playRules.maxHealth, said, &bag, &items)) { Toast(said.empty() ? o.pickup.type == PickupType::Health ? "Your health is full" : "He leaves it there" : said); return; }
                const ItemDef* d = o.pickup.type == PickupType::Item ? items.find(o.pickup.name) : nullptr;
                if (d) FoundShow({ { d->id, d->name, std::max(1, (int)std::lround(o.pickup.amount)), 0 } }); else if (o.pickup.type == PickupType::Health) Toast(said); else FoundShow({ { "", o.pickup.name, 1, o.pickup.type == PickupType::Key ? 1 : 3 } });
                if (playerSounds.itemTaken.empty()) GameSnd(&PlayerSounds::pickHealth, SND_WORLD);
                Signal(When::Pickup, o.name, o.pickup.type == PickupType::Health ? "Health" : o.pickup.name);
            } else if (o.kind == ObjKind::Door) DoorOpens(o);
            return;
        }
        heroUse = HeroUseRun{};   // (gone in the meantime)
    }

void App::DoorWalkControls(Controls& c, V3& keys, V3 camFwd, V3 camRight, double dt) {   // through the door he opened, by himself (DoorWalk); pulling back stops it
        if (doorWalkNext && !heroUse.kind) {
            const uint32_t id = doorWalkNext; doorWalkNext = 0;
            if (!heroSt.locked && !zoneRun.stage && !SceneOn()) for (const WorldObject& o : objects) if (o.id == id) if (FrameRef f = ModelOf(o)) { doorWalk.begin(o, *f, player.feet); doorWalkT = 0; }
        }
        if (!doorWalk.on) return;
        if (zoneRun.stage || SceneOn() || play.dead() || player.flying || heroLedge || heroSwim || heroSt.locked || heroUse.kind || heroRollOn || talk.on || heroResting || heroFin.which >= 0) { doorWalk = DoorWalk{}; return; }
        const V3 way = doorWalk.way(); doorWalkT += (float)dt; if (doorWalkT > 0.35f && dot(keys, way) < -0.5) { doorWalk = DoorWalk{}; return; }
        bool there = false, open = false;
        for (const WorldObject& o : objects) if (o.id == doorWalk.id) {
            there = true; auto it = doorRt.find(o.id); if (it == doorRt.end() || it->second.blocks()) break;
            const DoorRuntime& r = it->second; const float len = ClipLen(o.model, 0) * (o.door.heavy && ClipLen(o.model, 0) > 0.01f ? std::max(1.f, (kPushDone - kPushOpens) / ClipLen(o.model, 0)) : 1.f);
            open = r.state == DoorRuntime::Open || r.clipTime >= len * 0.55f; break;   // (its halves are more than half out of the way)
        }
        if (!there) { doorWalk = DoorWalk{}; return; }
        const bool ground = !player.onGround || world->groundBelow(player.feet + way * 0.8, 0.15, 1.3); const bool sprint = c.sprint;
        const V3 go = doorWalk.step(dt, player.feet, open, ground ? 0 : 9); if (!doorWalk.on) return;   // (through: the keys are his again)
        c = Controls{}; keys = go; const double l = std::hypot(go.x, go.z); heroMoveHeld = l > 0; heroDrawIdle = 0; if (l > 0) { keys = go * (1 / l); c.stick = true; c.stickX = (float)dot(go, camRight); c.stickY = (float)dot(go, camFwd); c.sprint = sprint && open; }
    }

void App::DoorOpens(const WorldObject& o) {   // by his hand: which side he opened it from; one-sided: open to both from now on; "stays open": for good
        FrameRef f = ModelOf(o); if (!f) return; Box3 b = objectBounds(o, *f); V3 c = (b.lo + b.hi) * 0.5;
        int s = doorSide(player.feet - c, doorNormal(o)); doorOpenerSide[o.id] = s ? s : 1; doorRt[o.id].open();
        if (o.door.hand) inv.taken[o.id] = -1;
        doorWalkNext = o.door.walk ? o.id : 0;
        if (o.door.keep) evHeld.insert(o.id);
    }

void App::UpdateUsables(double dt) {   // chests and levers where their "open" clip has them now
        foundT = std::max(0.f, foundT - (float)dt); if (foundT <= 0) found.clear();
        PlatesStep(dt);
        for (const WorldObject& o : objects) {
            if (o.kind != ObjKind::Chest && o.kind != ObjKind::Lever && o.kind != ObjKind::Beacon && o.kind != ObjKind::Button && o.kind != ObjKind::Plate) continue;
            bool on = inv.has(o.id) || pressT.count(o.id) || plateDown.count(o.id); if (heroUse.kind && heroUse.id == o.id && heroUse.began && !heroUse.did) on = !on;   // (his hands are on it)
            const float want = on ? 1.f : 0.f; auto it = useAnim.find(o.id); bool fresh = it == useAnim.end(); if (fresh) it = useAnim.emplace(o.id, want).first;
            const float was = it->second, len = std::max(0.05f, ClipLen(o.model, 0)); it->second = want > was ? std::min(want, was + (float)dt / len) : std::max(want, was - (float)dt / len);
            if (!fresh && it->second == was) continue;
            auto mi = meshModels.find(o.model); const int clip = ClipOf(o.model, 0);
            if (it->second <= 0 || mi == meshModels.end() || mi->second.parts.empty() || clip < 0) { doorGpu.erase(o.id); continue; }
            ModelGpu& g = doorGpu[o.id]; UploadMeshVerts(g, mi->second, mi->second.posed(clip, it->second * mi->second.clips[clip].length)); g.mesh = true; g.tex = GpuModel(o.model).tex;
        }
    }

void App::FoundShow(const std::vector<Found>& got) {
        if (got.empty()) return;
        if (foundT <= 0) found.clear();
        for (const Found& f : got) found.push_back(f);
        while (found.size() > 8) found.erase(found.begin());
        foundT = 4.5f + 0.5f * (float)found.size(); GameSnd(&PlayerSounds::itemTaken, SND_WORLD);
    }
void App::HudFound(ImDrawList* dl) {   // what he got: an iron plate a thing, above the prompt - its picture in a slot, its name, how many
        if (found.empty() || foundT <= 0 || menuOn) return;
        const float s = rh / 1080.f, A = std::min(1.f, foundT / 0.6f), h = 75 * s, gap = 9 * s; float y = vy + 846 * s - (float)found.size() * (h + gap); const ImU32 tint = col(0xFFFFFF, A);
        for (const Found& f : found) {
            const std::string n = f.count > 1 || f.what == 2 ? "x " + std::to_string(f.count) : ""; const float tw = SpacedWidth(27 * s, f.name.c_str(), 0), cw2 = n.empty() ? 0 : SpacedWidth(24 * s, n.c_str(), 0) + 21 * s;
            const float w = std::max(330 * s, 18 * s + 54 * s + 18 * s + tw + cw2 + 36 * s), x = std::round(vx + (rw - w) * 0.5f), cy = y + h * 0.5f; IronBox(dl, "button", ImVec2(x, y), ImVec2(x + w, y + h), s, tint);
            const ImVec2 ia(x + 18 * s, std::round(cy - 28 * s)), ib(ia.x + 54 * s, ia.y + 54 * s), pa(ia.x + 7 * s, ia.y + 7 * s), pb(ib.x - 7 * s, ib.y - 7 * s); IronBox(dl, "slot_full", ia, ib, s, tint);
            const ItemDef* d = f.item.empty() ? nullptr : items.find(f.item);
            if (d) MenuItemIcon(dl, *d, pa, pb, A);
            else if (f.what == 4) IronMark(dl, "mark_quest", ImVec2((ia.x + ib.x) * 0.5f, (ia.y + ib.y) * 0.5f), s, tint);   // (a page)
            else if (f.what == 2) IronMark(dl, "mark_light", ImVec2((ia.x + ib.x) * 0.5f, (ia.y + ib.y) * 0.5f), s, tint);
            else { ItemDef k; k.icon = f.what == 1 ? ItemIcon::Key : ItemIcon::Gem; k.tint = f.what == 1 ? 0xC9A24E : 0x7FA6D6; MenuItemIcon(dl, k, pa, pb, A); }
            const float tx = ib.x + 18 * s; SpacedText(dl, 27 * s, ImVec2(tx, cy - 2 * s), col(pal::textBright, A), f.name.c_str(), 0, 0); if (!n.empty()) SpacedText(dl, 24 * s, ImVec2(tx + tw + 21 * s, cy - 2 * s), col(pal::textMuted, A), n.c_str(), 0, 0);
            y += h + gap;
        }
    }

// ---------------------------------------------------------------- the Inspector
std::string App::PlaceLabel(const WorldObject& o, int p) const {
        const bool three = o.turn.how == 3; if (p == 0) return three ? "the next place" : "the other way"; if (p < 0) return "the place before";
        if (three) { char b[64]; snprintf(b, sizeof b, "place %d%s", p, p > (int)o.turn.stops.size() ? " (it has none)" : (" (" + std::to_string((int)std::lround(o.turn.stops[p - 1])) + " deg)").c_str()); return b; }
        return o.turn.how == 0 || o.turn.how == 2 ? (p == 1 ? "standing still" : "moving") : p == 1 ? "as built" : o.turn.how == 4 ? "the other end" : "turned";
    }
void App::WorksUI(WorldObject& o) {   // what a lever, a button or a plate works: a line each, and where it sends it
        UseSettings& u = o.use; int gone = -2; const float bw = ImGui::GetFrameHeight();
        for (int i = -1; i < (int)u.also.size(); i++) {
            std::string& nm = i < 0 ? u.opens : u.also[i].name; int& pl = i < 0 ? u.opensPlace : u.also[i].place; ImGui::PushID(900 + i); Prop(i < 0 ? "Works" : "and");
            const WorldObject* t = nullptr; for (const WorldObject& q : objects) if (!nm.empty() && q.name == nm && q.kind == ObjKind::Contraption) { t = &q; break; }
            const float all = ImGui::GetContentRegionAvail().x - (i < 0 && u.also.empty() ? 0 : bw + 4); ImGui::SetNextItemWidth(t ? all * 0.5f - 2 : all); if (ObjectPick("##works", nm, "", true)) pl = 0;
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("By its name: a door opens, a platform sets off, a contraption turns or slides, a light or a fire goes on or off.\nMore than that: an event card, \"a button or plate is pressed\".");
            if (t) { ImGui::SameLine(0, 4); ImGui::SetNextItemWidth(all * 0.5f - 2); if (ImGui::BeginCombo("##where", PlaceLabel(*t, pl).c_str())) { for (int p = 0; p <= turnPlaces(t->turn); p++) if (ImGui::Selectable(PlaceLabel(*t, p).c_str(), p == pl)) pl = p; if (t->turn.how == 3 && ImGui::Selectable(PlaceLabel(*t, -1).c_str(), pl < 0)) pl = -1; ImGui::EndCombo(); } if (ImGui::IsItemHovered()) ImGui::SetTooltip("Where it sends it"); }
            if (i >= 0 || !u.also.empty()) { ImGui::SameLine(0, 4); if (ImGui::Button("x", ImVec2(bw, 0))) gone = i; }
            ImGui::PopID();
        }
        if (gone >= 0) u.also.erase(u.also.begin() + gone); else if (gone == -1) { u.opens = u.also[0].name; u.opensPlace = u.also[0].place; u.also.erase(u.also.begin()); }
        if (u.also.size() < 16 && ImGui::SmallButton("+ something else too")) u.also.push_back({});
    }
void App::UseInspector(WorldObject& o) {
        const bool chest = o.kind == ObjKind::Chest; UseSettings& u = o.use;
        if (o.kind == ObjKind::Sign) {
            ImGui::SeparatorText("Sign"); Hint("Use (E) in front of it: what is written here shows big on a board, while the game goes on. Best under 120 letters.");
            ImGui::InputTextMultiline("##signsays", &u.says, ImVec2(-1, ImGui::GetTextLineHeight() * 5)); ImGui::TextDisabled("%d letters", (int)u.says.size());
            Prop("Its front"); ImGui::SliderFloat("##useface", &u.faceYaw, -180, 180, "%.0f deg"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("The stick figure in the world: where the hero stands, reading it."); Prop("Its sound"); SoundEdit("usesnd", u.sound, true); return;
        }
        if (o.kind == ObjKind::Beacon) {
            ImGui::SeparatorText("Beacon"); Hint("Use (E) beside it: he lights it, for good. Its fire and its light (below) start, and every dark zone tied to it lifts, from the beacon outward.");
            int n = 0; for (EnvZone& z : info.zones) if (z.dark) { bool on = z.beacon == o.id; ImGui::PushID(n++); if (ImGui::Checkbox(z.name.empty() ? "(a dark zone)" : z.name.c_str(), &on)) { z.beacon = on ? o.id : 0; ZonesSave(); } ImGui::PopID(); }
            if (!n) ImGui::TextDisabled("No dark zone in this world yet"); if (ImGui::Button("Draw one in the Map editor")) { mapEdWin = true; mapEdTool = 4; mapEdDraft.clear(); }
            Prop("Needs key"); NamePick("##usekey", u.key, 'k', "no key needed"); Prop("Its sound"); SoundEdit("usesnd", u.sound, true); return;
        }
        if (o.kind == ObjKind::Button || o.kind == ObjKind::Plate) {
            const bool plate = o.kind == ObjKind::Plate; ImGui::SeparatorText(plate ? "Floor plate" : "Button");
            Hint(plate ? "He steps on it, or something loose is pushed onto it (Physics: dynamic)." : "Use (E) in front of it: he presses it. Every press counts.");
            WorksUI(o);
            if (plate) { Prop("Works"); int h = u.hold ? 0 : 1; const char* hs[] = { "While something stands on it", "Each step onto it" }; if (ImGui::Combo("##plhold", &h, hs, 2)) u.hold = h == 0; }
            if (!plate || !u.hold) { Prop("Only once"); ImGui::Checkbox("##usestays", &u.stays); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Pressed once, it stays in"); } else u.stays = false;
            Prop("Needs key"); NamePick("##usekey", u.key, 'k', "no key needed");
            if (!plate) { Prop("Its front"); ImGui::SliderFloat("##useface", &u.faceYaw, -180, 180, "%.0f deg"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("The stick figure in the world: where the hero stands, looking at it."); }
            Prop("Its sound"); SoundEdit("usesnd", u.sound, true); Hint("Your own model works too: with a clip called \"open\" it moves when pressed."); return;
        }
        ImGui::SeparatorText(chest ? "Chest" : "Lever");
        Hint(chest ? "Use (E) in front of it: he opens it with both hands. What is inside is his, and it stays open." : "Use (E) in front of it: he pulls it. Again: he puts it back.");
        if (chest) {
            for (size_t i = 0; i < u.items.size(); i++) {
                ChestItem& c = u.items[i]; ImGui::PushID((int)i);
                ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.3f); const char* wn[] = { "Item", "Key", "Gold", "Counted" };
                if (ImGui::Combo("##what", &c.what, wn, 4)) { c.name.clear(); if (c.what == 0 && !items.defs.empty()) c.name = items.defs[0].id; if (c.what == 1) c.name = "Red key"; if (c.what == 3) c.name = "Gem"; if (c.what == 2) c.amount = std::max(c.amount, 10); }
                ImGui::SameLine(0, 4); const float bw = ImGui::GetFrameHeight(), nw = c.what == 1 ? 0 : 64 * settings.uiScale;
                const float mid = std::max(40.f, ImGui::GetContentRegionAvail().x - nw - bw - 8);
                if (c.what == 0) { const ItemDef* cur = items.find(c.name); ImGui::SetNextItemWidth(mid); if (ImGui::BeginCombo("##item", cur ? cur->name.c_str() : "(pick one)")) { for (const ItemDef& d : items.defs) { ImGui::PushID(d.id.c_str()); if (ImGui::Selectable(d.name.c_str(), &d == cur)) c.name = d.id; ImGui::PopID(); } ImGui::EndCombo(); } }
                else if (c.what == 2) { ImGui::AlignTextToFramePadding(); ImGui::SetNextItemWidth(mid); ImGui::Dummy(ImVec2(mid, bw)); }
                else { ImGui::SetNextItemWidth(mid); ImGui::InputText("##name", &c.name); }
                if (nw > 0) { ImGui::SameLine(0, 4); ImGui::SetNextItemWidth(nw); if (ImGui::DragInt("##many", &c.amount, 0.2f, 1, 9999)) c.amount = std::max(1, c.amount); }
                ImGui::SameLine(0, 4); const bool gone = ImGui::Button("x", ImVec2(bw, 0)); ImGui::PopID();
                if (gone) { u.items.erase(u.items.begin() + i); i--; }
            }
            if (u.items.empty()) ImGui::TextDisabled("Nothing inside yet");
            if (ImGui::Button("Put something in") && u.items.size() < 32) { ChestItem c; if (!items.defs.empty()) c.name = items.defs[0].id; else c.what = 2; u.items.push_back(c); }
        } else {
            WorksUI(o);
            Hint("A door only this lever can open: the door > Opened by hand > Not at all.");
            Prop("Stays pulled"); ImGui::Checkbox("##usestays", &u.stays);
        }
        Prop("Needs key"); NamePick("##usekey", u.key, 'k', "no key needed");
        Prop("Its front"); ImGui::SliderFloat("##useface", &u.faceYaw, -180, 180, "%.0f deg");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("The stick figure in the world: where the hero stands, looking at it.");
        for (int k = 0; k < 4; k++) { const char* l[] = { "0", "90", "180", "-90" }; const float v[] = { 0, 90, 180, -90 }; if (k) ImGui::SameLine(); if (ImGui::SmallButton(l[k])) u.faceYaw = v[k]; }
        Prop("Its sound"); SoundEdit("usesnd", u.sound, true);
        const int op = ClipOf(o.model, 0); if (op >= 0) Hint("Its animation \"%s\" plays when he uses it.", meshModels[o.model].clips[op].name.c_str()); else Hint("This model has no \"open\" animation: nothing on it moves. A Blockbench model with a clip called \"open\" does.");
    }
void App::UseGuide(ImDrawList* dl, const WorldObject& o) {   // (the editor, picked) where he stands for it
        FrameRef f = ModelOf(o); if (!f) return; const double px = HeroBodyScale() / 16.0; const ImU32 cl = IM_COL32(120, 255, 170, 230);
        if (o.kind == ObjKind::Lever || o.kind == ObjKind::Button || o.kind == ObjKind::Plate) {   // a line to each thing it works
            const Box3 b = objectBounds(o, *f); const V3 from = (b.lo + b.hi) * 0.5; std::vector<UseLink> ls = o.use.also; ls.push_back({ o.use.opens, o.use.opensPlace });
            for (const UseLink& k : ls) if (!k.name.empty()) for (const WorldObject& q : objects) if (q.name == k.name && q.id != o.id) if (FrameRef g = ModelOf(q)) { const Box3 c = objectBounds(q, *g); const V3 to = (c.lo + c.hi) * 0.5; Line3D(dl, from, to, cl); ImVec2 sp; if (Project(from + (to - from) * 0.75, sp)) { const std::string t = q.name + (q.kind == ObjKind::Contraption ? ": " + PlaceLabel(q, k.place) : ""); dl->AddText(ImVec2(sp.x + 6, sp.y), cl, t.c_str()); } }
        }
        if (o.kind == ObjKind::Chest || o.kind == ObjKind::Lever || o.kind == ObjKind::Button || o.kind == ObjKind::Sign) { UseSpot s = o.kind == ObjKind::Chest ? chestSpot(o, *f, px) : leverSpot(o, *f, px); s.feet.y = o.pos.y; DrawFigure(dl, s.feet, s.yaw * 180 / 3.14159265358979, false, cl); }
        else if (o.kind == ObjKind::Door && (o.door.hand == 1 || o.door.hand == 2)) { V3 n = doorNormal(o) * (o.door.hand == 1 ? 1.0 : -1.0); UseSpot s = pushSpot(o, *f, useMiddle(o, *f) + n, px); s.feet.y = o.pos.y; DrawFigure(dl, s.feet, s.yaw * 180 / 3.14159265358979, false, cl); }
    }
