// app_use.cpp : part of App (app.h) - the hero's hands on things (interact.h): chests, levers, things to pick up, heavy doors. Use (E): he
// walks up to the right place, turns to it, the clip plays and the thing happens on its frame. A hit breaks it off (what hadn't happened yet
// doesn't). Without a body model, or without the clip, it simply happens. What he got shows on a plate for a moment.
#include "app.h"
#include "uikit.h"
using namespace uik;

int App::UseInReach(const char** label) const {   // the chest, lever or thing on the ground he reaches and faces best (its object id), or -1
        if (!playMode || zoneRun.stage || bossEnd.on || heroUse.kind || heroLedge || heroSwim || heroResting || talk.on || !player.onGround || player.flying || play.dead() || heroSt.locked || heroCombat.busy || heroFin.which >= 0 || heroRollOn) return -1;
        V3 fwd{ std::sin(heroYaw), 0, std::cos(heroYaw) }; int best = -1; double bs = -1;
        for (const WorldObject& o : objects) {
            const bool chest = o.kind == ObjKind::Chest, lever = o.kind == ObjKind::Lever, pick = o.kind == ObjKind::Pickup && o.pickup.byHand, beacon = o.kind == ObjKind::Beacon; if (!chest && !lever && !pick && !beacon) continue;
            const double away = std::max({ std::fabs(o.pos.x - player.feet.x), std::fabs(o.pos.y - player.feet.y), std::fabs(o.pos.z - player.feet.z) }); if (away > (beacon ? 24 : 6) || Gone(o)) continue;
            if (inv.has(o.id) && (!lever || o.use.stays)) continue;   // (empty, taken, pulled for good)
            FrameRef f = ModelOf(o); if (!f) continue; Box3 b = objectBounds(o, *f);
            if (player.feet.y > b.hi.y + 0.3 || player.feet.y < b.lo.y - 1.4) continue;
            V3 c = useMiddle(o, *f); if (!pick && !beacon && !useInFront(o, *f, player.feet)) continue;
            V3 rel = player.feet - c; rel.y = 0; const double reach = pick ? 1.7 : 1.3 + (beacon ? 0.5 + useHalf(o, *f, rel * (1 / std::max(0.05, length(rel)))) : useHalf(o, *f, useFront(o))); double s = doorReachScore(rel, fwd, reach);
            if (s < 0 && pick && length(rel) < 0.8) s = 0.4;   // (standing on it)
            if (s > bs) { bs = s; best = (int)o.id; if (label) *label = chest ? "OPEN" : lever ? "PULL" : beacon ? "LIGHT THE BEACON" : "PICK UP"; }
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
                if (!o.use.opens.empty()) for (size_t q = 0; q < objects.size(); q++) {
                    if (objects[q].name != o.use.opens || objects[q].id == o.id) continue; const ObjKind k = objects[q].kind; const uint32_t qid = objects[q].id;
                    if (k == ObjKind::Door) { if (on) { evHeld.insert(qid); doorRt[qid].open(); } else { evHeld.erase(qid); DoorRuntime& r = doorRt[qid]; if (r.state == DoorRuntime::Open || r.state == DoorRuntime::Opening) { r.state = DoorRuntime::Closing; r.t = 0; } } }
                    else if (k == ObjKind::Contraption) { if (on) evHeld.insert(qid); else evHeld.erase(qid); }
                    else if (k == ObjKind::Platform) evKick.insert(qid);
                    else { if (evOff.count(qid)) evOff.erase(qid); else evOff.insert(qid); }   // (a light, a fire: on and off)
                }
                Signal(on ? When::LeverPulled : When::LeverBack, o.name);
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

void App::DoorOpens(const WorldObject& o) {   // by his hand: which side he opened it from; one-sided: open to both from now on; "stays open": for good
        FrameRef f = ModelOf(o); if (!f) return; Box3 b = objectBounds(o, *f); V3 c = (b.lo + b.hi) * 0.5;
        int s = doorSide(player.feet - c, doorNormal(o)); doorOpenerSide[o.id] = s ? s : 1; doorRt[o.id].open();
        if (o.door.hand) inv.taken[o.id] = -1;
        if (o.door.keep) evHeld.insert(o.id);
    }

void App::UpdateUsables(double dt) {   // chests and levers where their "open" clip has them now
        foundT = std::max(0.f, foundT - (float)dt); if (foundT <= 0) found.clear();
        for (const WorldObject& o : objects) {
            if (o.kind != ObjKind::Chest && o.kind != ObjKind::Lever && o.kind != ObjKind::Beacon) continue;
            bool on = inv.has(o.id); if (heroUse.kind && heroUse.id == o.id && heroUse.began && !heroUse.did) on = !on;   // (his hands are on it)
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
void App::HudFound(ImDrawList* dl) {   // what he got: a dark plate a thing, above the prompt - its picture, its name, how many
        if (found.empty() || foundT <= 0 || menuOn) return;
        const float s = rh / 1080.f, A = std::min(1.f, foundT / 0.6f), h = 62 * s, gap = 8 * s; float y = vy + 800 * s - (float)found.size() * (h + gap);
        for (const Found& f : found) {
            const std::string n = f.count > 1 || f.what == 2 ? "x " + std::to_string(f.count) : ""; const float tw = SpacedWidth(24 * s, f.name.c_str(), 0.03f), cw2 = n.empty() ? 0 : SpacedWidth(20 * s, n.c_str(), 0.02f) + 22 * s;
            const float w = std::max(360 * s, 40 * s + 52 * s + 18 * s + tw + cw2 + 48 * s), x = std::round(vx + (rw - w) * 0.5f), e = w * 0.16f, cy = y + h * 0.5f; const ImU32 dk = col(0x0C0C0C, 0.86f * A), z = col(0x0C0C0C, 0);
            dl->AddRectFilledMultiColor(ImVec2(x, y), ImVec2(x + e, y + h), z, dk, dk, z); dl->AddRectFilled(ImVec2(x + e, y), ImVec2(x + w - e, y + h), dk); dl->AddRectFilledMultiColor(ImVec2(x + w - e, y), ImVec2(x + w, y + h), dk, z, z, dk);
            for (float ly : { y, y + h }) { dl->AddRectFilledMultiColor(ImVec2(x, ly), ImVec2(x + w * 0.5f, ly + 1), col(pal::line, 0), col(pal::line, 0.55f * A), col(pal::line, 0.55f * A), col(pal::line, 0)); dl->AddRectFilledMultiColor(ImVec2(x + w * 0.5f, ly), ImVec2(x + w, ly + 1), col(pal::line, 0.55f * A), col(pal::line, 0), col(pal::line, 0), col(pal::line, 0.55f * A)); }
            const float all = 52 * s + 18 * s + tw + cw2; float px = x + (w - all) * 0.5f; const ImVec2 ia(px, cy - 24 * s), ib(px + 48 * s, cy + 24 * s);
            const ItemDef* d = f.item.empty() ? nullptr : items.find(f.item);
            if (d) MenuItemIcon(dl, *d, ia, ib, A);
            else if (f.what == 2) { ImVec2 c((ia.x + ib.x) * 0.5f, cy); dl->AddCircle(c, 15 * s, col(0xD8BE74, A), 28, 3 * s); dl->AddCircleFilled(c, 5 * s, col(0xD8BE74, A)); }
            else { ItemDef k; k.icon = f.what == 1 ? ItemIcon::Key : ItemIcon::Gem; k.tint = f.what == 1 ? 0xC9A24E : 0x7FA6D6; MenuItemIcon(dl, k, ia, ib, A); }
            px += 52 * s + 18 * s; SpacedText(dl, 24 * s, ImVec2(px, cy), col(pal::textBright, A), f.name.c_str(), 0.03f, 0);
            if (!n.empty()) SpacedText(dl, 20 * s, ImVec2(px + tw + 22 * s, cy), col(pal::textMuted, A), n.c_str(), 0.02f, 0);
            y += h + gap;
        }
    }

// ---------------------------------------------------------------- the Inspector
void App::UseInspector(WorldObject& o) {
        const bool chest = o.kind == ObjKind::Chest; UseSettings& u = o.use;
        if (o.kind == ObjKind::Beacon) {
            ImGui::SeparatorText("Beacon"); Hint("Use (E) beside it: he lights it, for good. Its fire and its light (below) start, and every dark zone tied to it lifts, from the beacon outward.");
            int n = 0; for (EnvZone& z : info.zones) if (z.dark) { bool on = z.beacon == o.id; ImGui::PushID(n++); if (ImGui::Checkbox(z.name.empty() ? "(a dark zone)" : z.name.c_str(), &on)) { z.beacon = on ? o.id : 0; ZonesSave(); } ImGui::PopID(); }
            if (!n) ImGui::TextDisabled("No dark zone in this world yet"); if (ImGui::Button("Draw one in the Map editor")) { mapEdWin = true; mapEdTool = 4; mapEdDraft.clear(); }
            Prop("Needs key"); NamePick("##usekey", u.key, 'k', "no key needed"); Prop("Its sound"); SoundEdit("usesnd", u.sound, true); return;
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
            Prop("Works"); ObjectPick("##useopens", u.opens, "", true);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("By its name: a door opens (put back: it shuts), a platform sets off, a contraption turns (a windmill stops), a light or a fire goes on or off.\nMore than that: an event card, \"a lever is pulled\".");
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
        if (o.kind == ObjKind::Chest || o.kind == ObjKind::Lever) { UseSpot s = o.kind == ObjKind::Chest ? chestSpot(o, *f, px) : leverSpot(o, *f, px); s.feet.y = o.pos.y; DrawFigure(dl, s.feet, s.yaw * 180 / 3.14159265358979, false, cl); }
        else if (o.kind == ObjKind::Door && (o.door.hand == 1 || o.door.hand == 2)) { V3 n = doorNormal(o) * (o.door.hand == 1 ? 1.0 : -1.0); UseSpot s = pushSpot(o, *f, useMiddle(o, *f) + n, px); s.feet.y = o.pos.y; DrawFigure(dl, s.feet, s.yaw * 180 / 3.14159265358979, false, cl); }
    }
