// app_world.cpp : part of App (app.h)
#include "app.h"

void App::AddBuiltins() { for (const std::string& n : builtinShapeNames()) { MeshModel m; if (builtinShape(n, m)) meshModels[n] = m; } MeshModel st; if (builtinShape("@visor-strut", st)) meshModels["@visor-strut"] = st; MeshModel ac; if (builtinShape("@arm-cannon", ac)) meshModels["@arm-cannon"] = ac; MeshModel mb; if (builtinShape("@morph-ball", mb)) meshModels["@morph-ball"] = mb; MeshModel ms; if (builtinShape("@missile", ms)) meshModels["@missile"] = ms; }

void App::MakeBeacon(WorldObject& o) {   // its fire and its light, above its middle (the built-in one: in the bowl)
        o.kind = ObjKind::Beacon; o.folder = "Beacons"; o.use = UseSettings{}; o.particles = particlePreset("Fire"); o.particles.light = false; o.particles.color0 = 0xFFF6DC; o.particles.color1 = 0xFFB040; o.particles.rate *= 1.6f; o.particles.size0 *= 1.7f; o.particles.size1 *= 1.7f;
        o.lit = true; o.light = LightSettings{}; o.light.color = 0xFFDC9A; o.light.range = 26; o.light.intensity = 5; o.light.shadows = true; FrameRef f = ModelOf(o); o.litAt = { 0, f ? f->sy * o.scale * 0.5 + (o.model == "@beacon" ? 0.3 : 0.4) : 1.0, 0 };
    }

void App::ApplyPreset(WorldObject& o) {
        const std::string& m = o.model;
        if (m == "@health" || m == "@key" || m == "@gem") {
            o.kind = ObjKind::Pickup; o.collide = Collide::None; o.folder = "Pickups";
            o.pickup.type = m == "@health" ? PickupType::Health : m == "@key" ? PickupType::Key : PickupType::Collectible;
            o.pickup.name = m == "@key" ? "Red key" : "Gem";
        } else if (m == "@checkpoint") MakeShrine(o);
        else if (m == "@chest" || ChestModel(m)) { o.kind = ObjKind::Chest; o.folder = "Chests"; o.use = UseSettings{}; if (auto it = meshModels.find(m); it != meshModels.end()) o.use.faceYaw = it->second.lidFront(); if (const ItemDef* d = items.find("health_draught")) o.use.items.push_back({ 0, d->id, 1 }); }
        else if (m == "@lever") { o.kind = ObjKind::Lever; o.folder = "Levers"; o.use = UseSettings{}; }
        else if (m == "@button" || m == "@button-wall") { o.kind = ObjKind::Button; o.folder = "Buttons"; o.use = UseSettings{}; }
        else if (m == "@sign") { o.kind = ObjKind::Sign; o.folder = "Signs"; o.use = UseSettings{}; o.use.says = "What is written here"; }
        else if (m == "@plate") { o.kind = ObjKind::Plate; o.folder = "Buttons"; o.use = UseSettings{}; }
        else if (m == "@beacon") MakeBeacon(o);
        else if (m == "@teleporter") { o.kind = ObjKind::Teleporter; o.folder = "Teleporters"; }
        else if (m == "@dummy") {   // a training dummy: his own body (so his finishers can be done on it)
            o.kind = ObjKind::Dummy; o.folder = "Training"; o.collide = Collide::None;
            if (!game.player.bodyModel.empty() && meshModels.count(game.player.bodyModel)) o.model = game.player.bodyModel;
            else Toast("A training dummy uses the hero's body model: pick it first (Player > Body and movement).");
        }
        else if (m == "@zone") { o.kind = ObjKind::Trigger; o.collide = Collide::None; o.folder = "Trigger zones"; o.size = { 3, 3, 3 }; }
        else if (m == "@loadzone") { o.kind = ObjKind::LoadZone; o.collide = Collide::None; o.folder = "Loading zones"; o.size = { 3, 4, 3 }; }
        else if (m == "@light") { MakeLight(o); o.folder = "Lights"; }
        else if (m == "@emitter") { MakeEmitter(o); o.folder = "Particles"; o.particles = particlePreset("Fire"); }
        else if (m == "@ambient") { o.kind = ObjKind::Ambient; o.collide = Collide::None; o.folder = "Lights"; o.ambient = ambientPreset(0); }
    }

std::string App::PresetName(const WorldObject& o) const {
        switch (o.kind) {
        case ObjKind::Pickup: return o.pickup.type == PickupType::Health ? "Health" : o.pickup.name;
        case ObjKind::Checkpoint: return "Shrine"; case ObjKind::Teleporter: return "Teleporter"; case ObjKind::Trigger: return "Zone"; case ObjKind::Light: return "Light"; case ObjKind::Particles: return "Particles"; case ObjKind::Ambient: return "Ambient light"; case ObjKind::Dummy: return "Training dummy";
        case ObjKind::Spot: return "NPC spot"; case ObjKind::Chest: return "Chest"; case ObjKind::Lever: return "Lever"; case ObjKind::Sign: return "Sign"; case ObjKind::Button: return "Button"; case ObjKind::Plate: return "Floor plate"; case ObjKind::LoadZone: return "Loading zone"; case ObjKind::Contraption: return "Contraption"; case ObjKind::Enemy: return "Enemy"; case ObjKind::Beacon: return "Beacon";
        default: return o.model;
        }
    }

bool App::Overlaps(const Box3& b, V3 f, double hw, double H, double grow) {
        return f.x + hw > b.lo.x - grow && f.x - hw < b.hi.x + grow && f.z + hw > b.lo.z - grow && f.z - hw < b.hi.z + grow && f.y + H > b.lo.y - grow && f.y < b.hi.y + grow;
    }

void App::Signal(When k, const std::string& subject, const std::string& also, float number) {
        if (!playMode || events.empty()) return;
        EvHost h(*this); evRun.signal(events, { k, subject, also, number }, h); NoteFired();
    }

WorldMemory App::CaptureMemory() const {
        WorldMemory m;
        for (const Broken& b : broken) m.broken.push_back({ b.x, b.y, b.z, (int)b.was });
        const auto& fired = evRun.firedCounts(); const auto& counted = evRun.countersDone();
        for (int i = 0; i < (int)events.size(); i++) {
            auto f = fired.find(i); int n = f == fired.end() ? 0 : f->second; bool c = counted.count(i) > 0;
            if (n > 0 || c) m.fired.push_back({ i, events[i].name, n, c });
        }
        m.hidden = evHidden; m.off = evOff; m.locked = evLocked; m.held = evHeld; m.kicked = evKick; m.triggered = firedOnce; m.slain = evSlain; m.places = turnPlace;
        return m;
    }

void App::EvStart(bool keepFlags) {
        std::set<std::string> fl = evRun.flags;
        evHidden.clear(); evOff.clear(); evLocked.clear(); evHeld.clear(); evKick.clear(); evSlain.clear(); touchNow.clear(); evSeen.clear(); evFlash.clear(); firedOnce.clear(); beaconLit.clear(); turnPlace.clear(); turnWait.clear(); pressT.clear(); plateDown.clear(); platesFresh = true;
        EvHost h(*this);
        auto mi = playMode ? worldMem.find(CurrentWorld()) : worldMem.end();
        if (mi != worldMem.end()) {   // been here before: what ran stays done, what was switched stays switched, broken walls stay broken
            const WorldMemory& m = mi->second; std::map<int, int> fired; std::set<int> counted;
            for (const auto& q : m.fired) if (q.card >= 0 && q.card < (int)events.size() && events[q.card].name == q.name) { if (q.count > 0) fired[q.card] = q.count; if (q.counted) counted.insert(q.card); }
            evRun.start(events, h, fired, counted);
            evHidden = m.hidden; evOff = m.off; evLocked = m.locked; evHeld = m.held; evKick = m.kicked; firedOnce = m.triggered; evSlain = m.slain; turnPlace = m.places;
            for (const auto& b : m.broken) if (world) { world->loadChunk(chunkOf(b[0], b[1], b[2])); if (world->get(b[0], b[1], b[2]) == (BlockId)b[3]) { broken.push_back({ b[0], b[1], b[2], (BlockId)b[3] }); world->set(b[0], b[1], b[2], AIR); } }   // (its chunk read in first: far away it isn't loaded yet)
            for (uint32_t id : m.held) doorRt[id].open();   // (doors events opened: open)
        } else evRun.start(events, h);
        if (keepFlags) evRun.flags.insert(fl.begin(), fl.end());
        NoteFired(); evSolids = true;
    }

void App::RunAction(const EventDo& d) {
        auto each = [&](auto fn) { for (WorldObject& o : objects) if (!d.target.empty() && o.name == d.target) fn(o); };
        const std::string nm = d.text.empty() ? d.target : d.text;
        switch (d.kind) {
        case Do::Message: Message(d.text); bigMsgT = d.number > 0 ? d.number : 3.5f; break;
        case Do::TurnTo: each([&](WorldObject& o) { if (o.kind == ObjKind::Contraption) SendTo(o, (int)std::lround(d.number)); }); break;
        case Do::OpenDoor: each([&](WorldObject& o) { if (o.kind == ObjKind::Contraption) evHeld.insert(o.id); if (o.kind != ObjKind::Door) return; evHeld.insert(o.id); doorRt[o.id].open(); }); break;
        case Do::CloseDoor: each([&](WorldObject& o) {
            if (o.kind == ObjKind::Contraption) evHeld.erase(o.id); if (o.kind != ObjKind::Door) return; evHeld.erase(o.id); DoorRuntime& r = doorRt[o.id];
            if (r.state == DoorRuntime::Open || r.state == DoorRuntime::Opening || r.state == DoorRuntime::Dissolving) { r.state = DoorRuntime::Closing; r.t = 0; } }); break;
        case Do::LockDoor: each([&](WorldObject& o) { evLocked.insert(o.id); }); break;
        case Do::UnlockDoor: each([&](WorldObject& o) { evLocked.erase(o.id); }); break;
        case Do::MovePlatform: each([&](WorldObject& o) { evKick.insert(o.id); }); break;
        case Do::Show: each([&](WorldObject& o) { evHidden.erase(o.id); }); evSolids = true; break;
        case Do::Hide: each([&](WorldObject& o) { evHidden.insert(o.id); }); evSolids = true; break;
        case Do::LightOn: each([&](WorldObject& o) { evOff.erase(o.id); }); break;
        case Do::LightOff: each([&](WorldObject& o) { evOff.insert(o.id); }); break;
        case Do::Particles: each([&](WorldObject& o) {
            FrameRef f = ModelOf(o); V3 at = o.pos; if (f) { Box3 b = objectBounds(o, *f); at = (b.lo + b.hi) * 0.5; }
            ParticleSettings p = particlePreset(d.text.empty() ? "Sparks" : d.text); p.burst = std::max(p.burst, 30); SpawnFx(p, at, { 0, 1, 0 }); }); break;
        case Do::Teleport: { std::string t = d.target; pending = [this, t] { TravelTo("", t); }; break; }
        case Do::Heal: play.health = std::min(playRules.maxHealth, play.health + d.number); Toast("+" + std::to_string((int)d.number) + " health"); break;
        case Do::Hurt: if (!play.dead()) { float dmg = HeroBlock(d.number, player.feet, false); play.health -= dmg * playRules.damageTaken; play.hurtFlash = 0.4; GameSnd(&PlayerSounds::hurt, SND_MOVEMENT); if (play.health <= 0) { play.health = 0; play.cause = "got hurt too much"; } else HeroHitReact(dmg * playRules.damageTaken, player.feet, false); } break;
        case Do::Kill: if (!play.dead()) { play.health = 0; play.cause = "were killed"; } break;
        case Do::Checkpoint: playSpawn = player.feet; playYaw = player.yaw; if (journeySlot >= 0) SaveJourney("Checkpoint - saved"); else Toast("Checkpoint"); break;
        case Do::GiveKey: if (!nm.empty()) { inv.keys.insert(nm); Toast("You got the " + nm); } break;
        case Do::TakeKey: inv.keys.erase(nm); break;
        case Do::AddCount: if (!nm.empty()) inv.counts[nm] += (int)std::lround(d.number); break;
        case Do::Win: {   // the game is finished: which ending goes into the file (its card shows "CLEARED" and the ending), saved at once
            for (auto f = evRun.flags.begin(); f != evRun.flags.end();) f = f->rfind("ending:", 0) == 0 ? evRun.flags.erase(f) : std::next(f);
            evRun.flags.insert("ending:" + (d.target.empty() ? std::string("Cleared") : d.target));
            Message(d.text.empty() ? "You win!" : d.text); bigMsgT = 10;
            Toast("You won! F5: back to the editor");
            break; }
        case Do::Shake: camShake = std::max(camShake, std::max(0.f, d.number)); break;
        case Do::Countdown: countdownT = countdownMax = std::max(0.1f, d.number); countdownLabel = d.text; break;
        case Do::StopCountdown: countdownT = -1; break;
        case Do::PlayMusic: { SoundUse u; u.file = d.text; PlayMusic(u, 1.f); break; }
        case Do::StopMusic: StopMusic(1.5f); break;
        case Do::SetQuest: QuestStartBy(d.target, d.text); break;
        case Do::QuestMarker: if (QuestState* q = questLog.find(questLog.tracked)) q->marker = d.target; QuestSync(); break;
        case Do::QuestDone: {
            std::string id = d.target.empty() ? questLog.tracked : questIdOf(questBook, d.target);
            if (questLog.finish(id)) { const QuestDef* qd = questBook.find(id); const QuestState* q = questLog.find(id); Toast("Quest done: " + (q ? questLog.title(questBook, *q) : id)); if (qd) QuestReward(*qd); }
            QuestSync(); break; }
        case Do::QuestNext: QuestNextBy(d.target.empty() ? questLog.tracked : questIdOf(questBook, d.target)); break;
        case Do::GiveItem: if (const ItemDef* it = [&]() -> const ItemDef* { if (const ItemDef* x = items.find(nm)) return x; for (const ItemDef& x : items.defs) if (Lower(x.name) == Lower(nm)) return &x; return nullptr; }()) { int n = std::max(1, (int)std::lround(d.number)), left = bag.pack.add(items, it->id, n); Toast(left == n ? "No room in the pack for " + it->name : "You got " + (n - left > 1 ? std::to_string(n - left) + " x " : std::string()) + it->name); } else if (!nm.empty()) Toast("There is no item " + nm); break;
        case Do::GiveGold: { int g = (int)std::lround(d.number); bag.gold = std::max(0, bag.gold + g); if (g) Toast((g > 0 ? "+" : "") + std::to_string(g) + " gold"); break; }
        default: break;
        }
    }

void App::UpdateHelpers(double dt) {
        animTime += dt;
        if (!playMode) { FoesEditor(); if (!brkGone.empty() || !breakRt.empty()) { brkGone.clear(); breakRt.clear(); } npcRt.clear(); npcFlames.clear(); ShifterTake(false); PacksClear(); enemyRt.clear(); enemyEyesFx.clear(); lumenLights.clear(); lumenFx.ps.clear(); return; }
        { SlowTimer st{ this, "breakable blocks" }; UpdateBreakables(dt); }
        { SlowTimer st{ this, "the hero's body (UpdateBody)" }; if (mechOn) { bodyReady = false; MechPose(mech, mechDef, mechRig, mechPic); } else UpdateBody(dt); }
        { SlowTimer st{ this, "NPCs (NpcsStep)" }; NpcsStep(dt); TalkStep(dt); }
        CpuMark("game: enemies");
        { SlowTimer st{ this, "enemies (EnemiesStep)" }; ShifterStep(dt); PacksStep(dt); EnemiesStep(dt); } CodexStep(dt); SignStep(dt); CpuMark("game: objects touched");
        inv.tick((float)dt); bigMsgT = std::max(0.f, bigMsgT - (float)dt);
        camShake = std::max(0.f, camShake - (float)dt * 1.4f);
        if (countdownT > 0) { countdownT -= (float)dt; if (countdownT <= 0) { countdownT = -1; Signal(When::CountdownOver, ""); } }
        std::set<uint32_t> now;
        std::string travelWorld, travelTarget; bool travel = false; uint32_t from = 0;
        for (WorldObject& o : objects) {
            if (o.kind != ObjKind::Pickup && o.kind != ObjKind::Checkpoint && o.kind != ObjKind::Teleporter && o.kind != ObjKind::Trigger) continue;
            if (Gone(o) || (o.kind == ObjKind::Pickup && o.pickup.byHand)) continue;   // (taken by hand: app_use.cpp)
            FrameRef f = ModelOf(o); if (!f) continue;
            Box3 b = objectBounds(o, *f);
            if (!HeroTouches(b, (o.kind == ObjKind::Trigger ? 0.0 : 0.15) + (insideNow.count(o.id) ? 0.2 : 0))) continue;   // (once in, a swinging arm doesn't take him out again)
            now.insert(o.id); bool entered = !insideNow.count(o.id);
            switch (o.kind) {
            case ObjKind::Pickup: { SlowTimer st{ this, "picking up " + (o.pickup.name.empty() ? std::string("a pickup") : o.pickup.name) + " (all of it)" }; std::string said; bool took = !play.dead() && inv.collect(o, play.health, playRules.maxHealth, said, &bag, &items);
                if (!took && entered && o.pickup.type == PickupType::Item && !said.empty()) Toast(said);   // ("No room in the pack")
                if (took) {
                if (o.pickup.type == PickupType::Health) { Toast(said); GameSnd(&PlayerSounds::pickHealth, SND_WORLD); }
                else { Toast(said); GameSnd(&PlayerSounds::pickHealth, SND_WORLD); }
                { SlowTimer s3{ this, "picking up: its events (Signal)" }; Signal(When::Pickup, o.name, o.pickup.type == PickupType::Health ? "Health" : o.pickup.name); } } break; }
            case ObjKind::Checkpoint:
                if (auto hm = meshModels.find(game.player.bodyModel); hm != meshModels.end() && hm->second.findClip(heroClips.restLoop) >= 0) break;   // (he can kneel: only a rest counts)
                if (entered) { playSpawn = { o.pos.x, b.hi.y + 0.01, o.pos.z }; playYaw = player.yaw; ShrineRested(o); if (journeySlot >= 0) SaveJourney(nullptr); }
                break;
            case ObjKind::Teleporter:
                if (teleportLock != o.id && !travel) { travel = true; travelWorld = o.teleport.world; travelTarget = o.teleport.target; from = o.id; }
                break;
            case ObjKind::Trigger:
                if (entered && !o.name.empty() && o.name[0] != '_') placesFound.insert(CurrentWorld() + "|" + o.name);   // (a place found: named on the map)
                if (entered) Signal(When::EnterZone, o.name);
                if (!entered || (o.trigger.once && firedOnce.count(o.id))) break;
                firedOnce.insert(o.id);
                switch (o.trigger.action) {
                case TriggerAction::Message: if (!o.trigger.text.empty()) Message(o.trigger.text); break;   // empty: the event cards do the talking
                case TriggerAction::Kill: if (!play.dead()) { play.health = 0; play.cause = "walked into a trap"; if (!o.trigger.text.empty()) Message(o.trigger.text); } break;
                case TriggerAction::Heal: play.health = std::min(playRules.maxHealth, play.health + o.trigger.amount); Toast("+" + std::to_string((int)o.trigger.amount) + " health"); break;
                case TriggerAction::Checkpoint: playSpawn = player.feet; playYaw = player.yaw; if (journeySlot >= 0) SaveJourney("Checkpoint - saved"); else Toast("Checkpoint"); break;
                case TriggerAction::RoomEdge: break;   // (only rooms see it)
                }
                break;
            default: break;
            }
        }
        if (teleportLock && !now.count(teleportLock)) teleportLock = 0;   // stepped off the pad you arrived on
        for (uint32_t id : insideNow) if (!now.count(id)) for (const WorldObject& o : objects) if (o.id == id && o.kind == ObjKind::Trigger) Signal(When::LeaveZone, o.name);
        insideNow = now;
        {   // touching named objects (standing on one counts)
            std::set<uint32_t> touching;
            for (const WorldObject& o : objects) {
                if (o.name.empty() || Gone(o) || isZoneKind(o.kind) || o.kind == ObjKind::Pickup || o.kind == ObjKind::Light || o.kind == ObjKind::Particles) continue;
                FrameRef f = ModelOf(o); if (!f) continue;
                WorldObject at = PlacedNow(o);
                if (!HeroTouches(objectBounds(at, *f), touchNow.count(o.id) ? 0.28 : 0.08)) continue;
                touching.insert(o.id); if (!touchNow.count(o.id)) Signal(When::Touch, o.name);
            }
            touchNow = touching;
        }
        CpuMark("game: events"); { EvHost h(*this); evRun.tick(events, dt, h); NoteFired(); }
        CpuMark("game: solid objects rebuilt"); if (evSolids) { evSolids = false; RebuildSolids(); }
        CpuMark("game: objects touched, helpers (rest)");
        if (travel) { (void)from; pending = [this, travelWorld, travelTarget] { TravelTo(travelWorld, travelTarget); }; }
    }

void App::TravelTo(const std::string& worldName, const std::string& target) {
        if (!playMode || !world) return;
        if (!worldName.empty() && worldName != CurrentWorld()) {
            if (std::find(worldList.begin(), worldList.end(), worldName) == worldList.end()) { Toast("There is no world called " + worldName); return; }
            takenByWorld[CurrentWorld()] = inv.taken; worldMem[CurrentWorld()] = CaptureMemory();
            RestoreBroken();
            const bool flew = player.flying; travelling = true; SaveWorld(); OpenWorld(worldName); travelling = false;
            editCam = player;   // this world's own editor camera stays as it was
            player.flying = flew; player.crouched = false; player.pitch = 0;   // (that camera may have been flying: he isn't)
            heroLedge = 0;
            inv.taken = takenByWorld[worldName]; doorRt.clear(); doorGpu.clear(); useAnim.clear(); heroUse = HeroUseRun{}; doorWalk = DoorWalk{}; doorWalkNext = 0; platRun.clear(); ContraptionsStop(); insideNow.clear(); breakRt.clear(); brkGone.clear(); physRt.clear(); physHome.clear();
            if (!shotDir.size()) captureNext = true;
            EvStart(true);
            BeginLoading();   // (another world: the loading screen)
        }
        V3 to = info.hasSpawn ? info.spawn : player.feet; double yaw = info.hasSpawn ? info.spawnYaw : player.yaw; teleportLock = 0;
        if (ZoneArriveNow(worldName, target, to, yaw)) {}   // (through a loading zone: out of the one on this side)
        else if (!target.empty()) {
            bool found = false;
            for (const WorldObject& o : objects) if (o.name == target) {
                FrameRef f = ModelOf(o); if (!f) continue; Box3 b = objectBounds(o, *f);
                if (o.kind == ObjKind::LoadZone) { to = zoneOut(o); yaw = o.yaw * 3.14159265358979 / 180; found = true; break; }
                to = { o.pos.x, o.kind == ObjKind::Trigger ? b.lo.y : b.hi.y + 0.01, o.pos.z }; yaw = o.yaw * 3.14159265358979 / 180; teleportLock = o.id; found = true; break;
            }
            if (!found) Toast("Nothing called \"" + target + "\" there, so: the spawn point");
        }
        player.feet = to; player.vel = { 0, 0, 0 }; player.yaw = yaw; playSpawn = zoneRun.stage == ZoneRun::Away && zoneRun.walk ? zoneRun.to : to; playYaw = yaw;
        heroYaw = yaw; heroYawSet = true; heroCamSet = false;   // (he faces that way, the camera behind him at once)
        RebuildSolids();
        Message(worldName.empty() || worldName == CurrentWorld() ? std::string() : info.name); if (bigMsg.empty()) bigMsgT = 0;
    }

void App::HelperGuides(ImDrawList* dl) {   // editor: zones are boxes, helpers say what they do
        if (playMode) return;
        for (int i = 0; i < (int)objects.size(); i++) {
            const WorldObject& o = objects[i]; FrameRef f = ModelOf(o); if (!f) continue;
            Box3 b = objectBounds(o, *f); std::string label; ImU32 col = IM_COL32(255, 255, 255, 200);
            if (o.lit && o.kind != ObjKind::Light && o.kind != ObjKind::Particles && sel == Sel::Object && selIndex == i) {   // a lit object: where it shines from, how far
                V3 c = LightAt(o); double r = o.light.range; DrawBox3(dl, c - V3{ 0.06, 0.06, 0.06 }, c + V3{ 0.06, 0.06, 0.06 }, IM_COL32(255, 235, 150, 255));
                for (int k = 0; k < 48; k++) { double a0 = k * 6.2832 / 48, a1 = (k + 1) * 6.2832 / 48; Line3D(dl, { c.x + std::cos(a0) * r, c.y, c.z + std::sin(a0) * r }, { c.x + std::cos(a1) * r, c.y, c.z + std::sin(a1) * r }, IM_COL32(255, 235, 150, 110)); }
            }
            switch (o.kind) {
            case ObjKind::Trigger: col = o.trigger.action == TriggerAction::RoomEdge ? IM_COL32(90, 220, 255, 230) : IM_COL32(255, 160, 60, 230); DrawBox3(dl, b.lo, b.hi, col);
                if (o.trigger.action == TriggerAction::RoomEdge) { label = "Room edge"; break; }
                label = std::string("Zone: ") + triggerName(o.trigger.action) + (o.trigger.action == TriggerAction::Message ? " \"" + o.trigger.text + "\"" : ""); break;
            case ObjKind::LoadZone: ZoneGuide(dl, o, sel == Sel::Object && selIndex == i); label = ZoneLeads(o) ? "To " + (o.teleport.world.empty() ? o.teleport.target : o.teleport.world) : std::string("Loading zone: leads nowhere yet"); break;
            case ObjKind::Teleporter: col = IM_COL32(200, 140, 255, 230); label = "To " + (o.teleport.world.empty() ? std::string("here") : o.teleport.world) + (o.teleport.target.empty() ? "" : ": " + o.teleport.target); break;
            case ObjKind::Beacon: { col = IM_COL32(255, 220, 140, 230); std::string zs; for (const EnvZone& z : info.zones) if (z.beacon == o.id) zs += (zs.empty() ? "" : ", ") + z.name; label = "Beacon: " + (zs.empty() ? std::string("no dark zone yet") : zs); break; }
            case ObjKind::Checkpoint: col = IM_COL32(110, 240, 255, 230); label = "Shrine"; break;
            case ObjKind::Pickup: col = IM_COL32(255, 230, 120, 230); label = o.pickup.type == PickupType::Health ? "+" + std::to_string((int)o.pickup.amount) + " health" : o.pickup.name; break;
            case ObjKind::Door: if (!o.door.key.empty()) { col = IM_COL32(255, 210, 80, 230); label = "Needs: " + o.door.key; } break;
            case ObjKind::Light: {
                col = IM_COL32(255, 235, 150, 230); label = o.light.type == LightType::Spot ? "Spot light" : o.light.type == LightType::Strip ? "Light strip" : "Light";
                if (sel == Sel::Object && selIndex == i) {
                    V3 c{ o.pos.x, o.pos.y + 0.3, o.pos.z }; double r = o.light.range;
                    if (o.light.type == LightType::Strip) {   // the tube itself
                        double a = o.yaw * 3.14159265358979 / 180, t = o.light.tilt * 3.14159265358979 / 180;
                        V3 d{ std::sin(a) * std::cos(t), -std::sin(t), std::cos(a) * std::cos(t) }; d = d * (double)(o.light.length * 0.5f);
                        Line3D(dl, c - d, c + d, IM_COL32(255, 235, 150, 230));
                    }
                    if (o.light.type != LightType::Spot) for (int k = 0; k < 48; k++) { double a0 = k * 6.2832 / 48, a1 = (k + 1) * 6.2832 / 48; Line3D(dl, { c.x + std::cos(a0) * r, c.y, c.z + std::sin(a0) * r }, { c.x + std::cos(a1) * r, c.y, c.z + std::sin(a1) * r }, IM_COL32(255, 235, 150, 110)); }
                    else {
                        double a = o.yaw * 3.14159265358979 / 180, t = o.light.tilt * 3.14159265358979 / 180, cn = o.light.cone * 3.14159265358979 / 180;
                        V3 d{ std::sin(a) * std::cos(t), -std::sin(t), std::cos(a) * std::cos(t) }, up = std::fabs(d.y) < 0.9 ? V3{ 0, 1, 0 } : V3{ 1, 0, 0 };
                        V3 u{ up.y * d.z - up.z * d.y, up.z * d.x - up.x * d.z, up.x * d.y - up.y * d.x }; double ul = std::sqrt(u.x * u.x + u.y * u.y + u.z * u.z); u = u * (1 / ul);
                        V3 w{ d.y * u.z - d.z * u.y, d.z * u.x - d.x * u.z, d.x * u.y - d.y * u.x };
                        for (int k = 0; k < 8; k++) { double ph = k * 6.2832 / 8; V3 e = (d * std::cos(cn) + (u * std::cos(ph) + w * std::sin(ph)) * std::sin(cn)) * r; Line3D(dl, c, c + e, IM_COL32(255, 235, 150, 110)); }
                    }
                }
                break; }
            case ObjKind::Particles: col = IM_COL32(255, 160, 100, 230); label = "Particles"; break;
            default: break;
            }
            if (label.empty()) continue;
            { V3 d = (b.lo + b.hi) * 0.5 - camPos; bool picked = sel == Sel::Object && selIndex == i;   // labels only nearby (or when picked), so the view stays clear
              if (!picked && d.x * d.x + d.y * d.y + d.z * d.z > 14 * 14) continue; }
            ImVec2 sp; if (Project({ (b.lo.x + b.hi.x) * 0.5, b.hi.y + 0.35, (b.lo.z + b.hi.z) * 0.5 }, sp)) {
                ImVec2 ts = ImGui::CalcTextSize(label.c_str()); dl->AddRectFilled(ImVec2(sp.x - ts.x * 0.5f - 4, sp.y - 2), ImVec2(sp.x + ts.x * 0.5f + 4, sp.y + ts.y + 2), IM_COL32(0, 0, 0, 120), 3.f);
                dl->AddText(ImVec2(sp.x - ts.x * 0.5f, sp.y), col, label.c_str());
            }
        }
    }

void App::HelperInspector(WorldObject& o) {
        switch (o.kind) {
        case ObjKind::Pickup: {
            ImGui::SeparatorText("Pickup");
            int t = (int)o.pickup.type; const char* tn[] = { pickupName(PickupType::Health), pickupName(PickupType::Key), pickupName(PickupType::Collectible), pickupName(PickupType::Item) };
            Prop("Gives"); if (ImGui::Combo("##ptype", &t, tn, 4)) { o.pickup.type = (PickupType)t; if (o.pickup.type == PickupType::Item) { o.pickup.byHand = true; if (!items.find(o.pickup.name) && !items.defs.empty()) o.pickup.name = items.defs[0].id; o.pickup.amount = 1; } }
            if (o.pickup.type == PickupType::Health) { Prop("Health"); ImGui::SliderFloat("##pamt", &o.pickup.amount, 1, 200, "+%.0f"); }
            else if (o.pickup.type == PickupType::Item) {
                const ItemDef* cur = items.find(o.pickup.name);
                Prop("Item"); if (ImGui::BeginCombo("##pitem", cur ? cur->name.c_str() : "(pick one)")) { for (const ItemDef& d : items.defs) if (ImGui::Selectable(d.name.c_str(), &d == cur)) o.pickup.name = d.id; ImGui::EndCombo(); }
                int n = std::max(1, (int)std::lround(o.pickup.amount)); Prop("How many"); if (ImGui::SliderInt("##pitemn", &n, 1, 99)) o.pickup.amount = (float)n;
                Hint("Items are made in Game > Items. Picked up, it goes into the pack (not when there is no room).");
            }
            else {
                Prop(o.pickup.type == PickupType::Key ? "Key name" : "Counted as"); ImGui::InputText("##pname", &o.pickup.name);
            }
            Prop("Picked up"); { int bh = o.pickup.byHand; const char* hn[] = { "By walking into it (it turns in the air)", "By hand (E: he bends down for it)" }; if (ImGui::Combo("##pbyhand", &bh, hn, 2)) o.pickup.byHand = bh != 0; }
            if (o.pickup.type == PickupType::Key) Hint("Doors that need \"%s\" open once you have it (Door > Needs key).", o.pickup.name.c_str());
            Prop("Comes back after"); ImGui::SliderFloat("##presp", &o.pickup.respawn, 0, 120, o.pickup.respawn <= 0 ? "never" : "%.0f s");
            break; }
        case ObjKind::Chest: case ObjKind::Lever: case ObjKind::Beacon: case ObjKind::Button: case ObjKind::Plate: case ObjKind::Sign: UseInspector(o); break;
        case ObjKind::LoadZone: ZoneInspector(o); break;
        case ObjKind::Contraption: ContraptionInspector(o); break;
        case ObjKind::Enemy: EnemyInspector(o); break;
        case ObjKind::Mech: MechInspector(o); break;
        case ObjKind::Dummy: ImGui::SeparatorText("Training dummy"); Hint("In Play mode: hit it with the sword or the shield bash. It wobbles, shows the damage and fills its stun meter;\nstunned, walk up to it and press Finisher (F). At 0 health it falls over and stands up again.\nIts model should be the hero's own body, so his finishers can be played on it."); break;
        case ObjKind::Checkpoint: ImGui::SeparatorText("Shrine"); Hint("E near it: he kneels and rests. Health, stamina and mana are full again, the journey is saved, and he comes back here when he falls. The first rest discovers it: from then on he can travel to it from any other shrine (E again while he kneels). Every enemy stands again, only beaten bosses don't.\nAny model can be one. Touching it alone does nothing."); if (!o.lit && ImGui::Button("Let it shine")) { const Collide c = o.collide; MakeShrine(o); o.collide = c; } break;
        case ObjKind::Bed: {
            ImGui::SeparatorText("Bed");
            Hint("Where its sleeper lies: the stick figure in the world. A house (Map editor) holds as many NPCs as it has beds.");
            Prop("Lies at"); ImGui::DragScalarN("##lie", ImGuiDataType_Double, &o.bed.lie.x, 3, 0.01f, nullptr, nullptr, "%.2f");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Right, up and forward from the bed's pivot (blocks), turned with the bed.");
            Prop("Head points"); ImGui::SliderFloat("##lieyaw", &o.bed.lieYaw, -180, 180, "%.0f deg");
            std::string who; for (const NpcDef& n : npcs.npcs) if (n.bedId == o.id) who += (who.empty() ? "" : ", ") + n.name;
            Prop("Sleeps here"); ImGui::TextDisabled("%s", who.empty() ? "nobody yet (NPCs window)" : who.c_str());
            break; }
        case ObjKind::Spot: {
            ImGui::SeparatorText("NPC spot");
            Hint("\"Stand here and do this\": an NPC's day can send them here (NPCs window > Day). Only seen in the editor.");
            int a = o.spot.act; const char* acts[(int)NpcActivity::COUNT]; for (int i = 0; i < (int)NpcActivity::COUNT; i++) acts[i] = npcActivityName((NpcActivity)i);
            Prop("What they do"); if (ImGui::Combo("##spact", &a, acts, (int)NpcActivity::COUNT)) { o.spot.act = a; }
            Prop("Facing"); ImGui::SliderFloat("##spface", &o.spot.faceYaw, -180, 180, "%.0f deg");
            std::string who; for (const NpcDef& n : npcs.npcs) for (const NpcRoutineEntry& e : n.routine) if (e.place.spotId == o.id) { who += (who.empty() ? "" : ", ") + n.name; break; }
            Prop("Used by"); ImGui::TextDisabled("%s", who.empty() ? "nobody yet" : who.c_str());
            break; }
        case ObjKind::Teleporter: {
            ImGui::SeparatorText("Teleporter");
            Prop("Goes to world");
            if (ImGui::BeginCombo("##tw", o.teleport.world.empty() ? "(this world)" : o.teleport.world.c_str())) {
                if (ImGui::Selectable("(this world)", o.teleport.world.empty())) o.teleport.world.clear();
                for (auto& w : worldList) if (w != CurrentWorld() && ImGui::Selectable(w.c_str(), w == o.teleport.world)) o.teleport.world = w;
                ImGui::EndCombo();
            }
            Prop("Arrives at");
            float bw = ImGui::GetFrameHeight(); ImGui::SetNextItemWidth(std::max(30.f, ImGui::GetContentRegionAvail().x - bw - 2)); ImGui::InputTextWithHint("##tt", "the spawn point", &o.teleport.target);
            ImGui::SameLine(0, 2);
            if (ImGui::BeginCombo("##tpick", nullptr, ImGuiComboFlags_NoPreview | ImGuiComboFlags_PopupAlignLeft)) {   // objects of this world (another world: type the name)
                if (o.teleport.world.empty() || o.teleport.world == CurrentWorld()) for (auto& x : objects) if (x.id != o.id && ImGui::Selectable(x.name.c_str(), x.name == o.teleport.target)) o.teleport.target = x.name;
                if (ImGui::Selectable("(the spawn point)", o.teleport.target.empty())) o.teleport.target.clear();
                ImGui::EndCombo();
            }
            Hint("Arrives at an object of that name (another teleporter is nice: put two pads in two worlds and point them at each other).");
            break; }
        case ObjKind::Trigger: {
            ImGui::SeparatorText("Trigger zone");
            Prop("Size (blocks)"); if (ImGui::InputScalarN("##zsize", ImGuiDataType_Double, &o.size.x, 3, nullptr, nullptr, "%.1f")) { o.size.x = std::max(0.25, o.size.x); o.size.y = std::max(0.25, o.size.y); o.size.z = std::max(0.25, o.size.z); }
            int a = (int)o.trigger.action; const char* an[] = { triggerName(TriggerAction::Message), triggerName(TriggerAction::Kill), triggerName(TriggerAction::Heal), triggerName(TriggerAction::Checkpoint), triggerName(TriggerAction::RoomEdge) };
            Prop("When you walk in"); if (ImGui::Combo("##zact", &a, an, 5)) o.trigger.action = (TriggerAction)a;
            if (o.trigger.action == TriggerAction::RoomEdge) Hint("A room edge: nothing happens in the game (you, light and shots go right through). Only the Room Manager sees it - as a wall. Put it across an open side (the sea, a canyon's mouth, the void) to close an open room there.");
            if (o.trigger.action == TriggerAction::Message || o.trigger.action == TriggerAction::Kill) { Prop("Message"); ImGui::InputText("##ztext", &o.trigger.text); }
            if (o.trigger.action == TriggerAction::Heal) { Prop("Health"); ImGui::SliderFloat("##zamt", &o.trigger.amount, 1, 500, "+%.0f"); }
            Prop("Only once"); ImGui::Checkbox("##zonce", &o.trigger.once);
            Hint("Invisible in the game. For more than one thing, leave the message empty and use event cards (Events panel): \"when the player walks into %s\".", o.name.c_str());
            if (FlowButton("Make an event card for it")) { EventCard c; c.name = o.name + ": walked in"; c.when = { When::EnterZone, o.name }; c.dos = { { Do::Message, "", "Hello!", 3 } }; events.push_back(c); focusEvents = true; }
            break; }
        default: break;
        }
    }

void App::MakePlatform(WorldObject& o) {
        o.kind = ObjKind::Platform; if (o.folder == "Props" || o.folder == "Doors") o.folder = "Platforms";
        if (o.platform.points.empty()) o.platform.points = { { 0, 0, 0 } };
    }

std::vector<V3> App::PlatformOffsets(const WorldObject& o) {
        if (o.kind != ObjKind::Platform) return { { 0, 0, 0 } };
        if (!PlatformsMoving()) return { { 0, 0, 0 } };
        auto it = platRun.find(o.id); if (it == platRun.end()) { platRun[o.id].reset(o.platform); it = platRun.find(o.id); }
        return it->second.offsets(o.platform);
    }

WorldObject* App::LiftUnderYou() { if (!liftOn || !playMode) return nullptr; for (WorldObject& o : objects) if (o.id == liftOn && o.kind == ObjKind::Platform && o.platform.pressE) return &o; return nullptr; }

std::vector<int> App::LiftChoices(const WorldObject& o, int here) {   // the levels it can go to, the highest first (not the one it is at)
        std::vector<int> st = elevatorStops(o.platform), r; for (int k : st) if (k != here) r.push_back(k);
        std::stable_sort(r.begin(), r.end(), [&](int a, int b) { return o.platform.points[a].y > o.platform.points[b].y; });
        return r;
    }

void App::LiftGo() {
        WorldObject* o = LiftUnderYou(); if (!o) return; int here = LiftHere(*o); if (here < 0) return;
        std::vector<int> ch = LiftChoices(*o, here); if (ch.empty()) return;
        int to = ch.size() == 1 ? ch[0] : (std::find(ch.begin(), ch.end(), liftPick) != ch.end() ? liftPick : ch[0]);
        auto it = platRun.find(o->id); if (it != platRun.end() && it->second.sendTo(o->platform, 0, to)) { liftPick = -1; PlayUi(1); }
    }

void App::LiftEvents(WorldObject& o, PlatformRun& run, const std::vector<bool>& was, const std::vector<bool>& on) {   // set off / moving / got there: sounds, the level's name
        const PlatformSettings& P = o.platform; LiftSound& ls = liftSounds[o.id]; ls.touched = true;
        bool moving = !run.movers.empty() && run.movers[0].moving, before = !was.empty() && was[0];
        V3 at = o.pos + (run.movers.empty() ? V3{ 0, 0, 0 } : run.offsets(P)[0]);
        if (moving && !before) { if (!P.startSound.empty()) PlaySoundIn(SND_WORLD, P.startSound, 1, &at); }
        if (!moving && before) {
            if (ls.v) { StopVoice(ls.v); ls.v = nullptr; }
            if (!P.stopSound.empty()) PlaySoundIn(SND_WORLD, P.stopSound, 1, &at);
            int k = run.stopHere(P, 0);
            if (k >= 0 && P.announce && !on.empty() && on[0] && k < (int)P.levels.size() && !P.levels[k].empty()) Toast(P.levels[k]);   // (named levels only)
        }
        if (moving && !P.moveSound.empty()) {   // the hum while it moves: louder the nearer you are
            double d = length(at - (player.feet + V3{ 0, player.height * 0.5, 0 })); float vol = (float)std::clamp(1.0 - d / 40.0, 0.0, 1.0);
            if (!ls.v && vol > 0.01f) { ls.use = P.moveSound; ls.v = PlaySoundIn(SND_WORLD, ls.use, vol, nullptr, TAG_LIFT, true); }
            if (ls.v) ls.v->SetVolume(ls.use.volume * vol * CatVolume(SND_WORLD));
        }
        else if (ls.v) { StopVoice(ls.v); ls.v = nullptr; }
    }

void App::UpdatePlatforms(double dt) {
        liftOn = 0;
        for (auto& kv : liftSounds) kv.second.touched = false;
        if (!PlatformsMoving()) { if (!platRun.empty()) { platRun.clear(); RebuildSolids(); } if (!liftSounds.empty()) StopLiftSounds(); return; }
        bool any = false; double hw = player.halfW;
        V3 carry{ 0, 0, 0 }; bool carried = false;
        for (WorldObject& o : objects) {
            if (o.kind != ObjKind::Platform) continue;
            FrameRef f = ModelOf(o); if (!f) continue; any = true;
            auto it = platRun.find(o.id); if (it == platRun.end()) { platRun[o.id].reset(o.platform); it = platRun.find(o.id); }
            PlatformRun& run = it->second;
            std::vector<V3> before = run.offsets(o.platform);
            std::vector<bool> on(before.size(), false), hit(before.size(), false);
            const std::vector<Box3>& mb = GpuModel(o.model).boxes;
            for (size_t k = 0; k < before.size(); k++) {   // who stands on which copy (and which copies were shot)
                WorldObject at = o; at.pos = o.pos + before[k];
                for (const Box3& b : objectBoxes(at, *f, mb)) { if (standsOn(b, player.feet, hw) && player.vel.y <= 0.01) on[k] = true; }
            }
            if (o.platform.trigger == PathTrigger::Event) for (size_t k = 0; k < hit.size(); k++) hit[k] = evKick.count(o.id) > 0;
            evKick.erase(o.id);
            if (Gone(o)) std::fill(on.begin(), on.end(), false);
            std::vector<bool> was; for (const Mover& m : run.movers) was.push_back(m.moving);
            if (o.platform.pressE && o.platform.trigger == PathTrigger::StandOn && !on.empty() && on[0] && playMode) liftOn = o.id;
            run.tick(o.platform, dt, on, hit);
            if (playMode) LiftEvents(o, run, was, on);
            std::vector<V3> after = run.offsets(o.platform);
            for (size_t k = 0; k < on.size() && k < after.size() && k < before.size(); k++) if (on[k] && !carried) { carry = after[k] - before[k]; carried = true; }
        }
        for (auto it = liftSounds.begin(); it != liftSounds.end();) { if (!it->second.touched) { if (it->second.v) StopVoice(it->second.v); it = liftSounds.erase(it); } else ++it; }   // (gone elevators: quiet)
        if (!liftOn) liftPick = -1;
        if (!any) return;
        RebuildSolids();
        if (carried && !player.flying) {   // ride along (up, down, sideways)
            V3 to = player.feet + carry;
            if (world->boxFree(to, player.halfW, player.height)) player.feet = to;
            else { V3 up = to; up.y += 0.02; if (world->boxFree(up, player.halfW, player.height)) player.feet = up; }
        }
        if (!player.flying && !world->boxFree(player.feet, player.halfW, player.height)) {   // a platform moved into you: you end up on top of it
            for (const Box3& b : world->objectSolids) {
                if (player.feet.x + hw > b.lo.x && player.feet.x - hw < b.hi.x && player.feet.z + hw > b.lo.z && player.feet.z - hw < b.hi.z && player.feet.y < b.hi.y && player.feet.y + player.height > b.lo.y && b.hi.y - player.feet.y < 0.9) {
                    V3 up = player.feet; up.y = b.hi.y + 0.001; if (world->boxFree(up, player.halfW, player.height)) { player.feet = up; player.vel.y = std::max(0.0, player.vel.y); }
                }
            }
        }
    }

void App::PathToolClick(bool left, bool right) {
        if (left) {
            int i = ObjectUnderCrosshair(toolValid ? toolHit.t + 0.01 : 160);
            bool selPlat = sel == Sel::Object && selIndex >= 0 && selIndex < (int)objects.size() && objects[selIndex].kind == ObjKind::Platform;
            if (i >= 0 && (!selPlat || i != selIndex) ) { sel = Sel::Object; selIndex = i; if (objects[i].kind != ObjKind::Platform) { MakePlatform(objects[i]); Toast(objects[i].name + " is a platform now: click where it should go"); } return; }
            if (selPlat && toolValid) {
                WorldObject& o = objects[selIndex];
                V3 at{ toolHit.x + toolHit.nx + 0.5, (double)(toolHit.y + toolHit.ny), toolHit.z + toolHit.nz + 0.5 }, d = at - o.pos;
                V3 off{ std::round(d.x), std::round(d.y), std::round(d.z) };
                if (o.platform.points.empty()) o.platform.points.push_back({ 0, 0, 0 });
                o.platform.points.push_back(off); platRun.erase(o.id);
                Toast("Point " + std::to_string(o.platform.points.size()) + " added");
            }
        }
        if (right && sel == Sel::Object && selIndex >= 0 && selIndex < (int)objects.size() && objects[selIndex].kind == ObjKind::Platform) {
            auto& pts = objects[selIndex].platform.points; if (pts.size() > 1) { pts.pop_back(); platRun.erase(objects[selIndex].id); Toast("Removed the last point"); }
        }
    }

void App::DrawPaths(ImDrawList* dl) {   // editor: the paths, their points, and where the platform will be at each point
        if (playMode) return;
        bool tool = toolMode && toolSel == 3;
        for (int i = 0; i < (int)objects.size(); i++) {
            const WorldObject& o = objects[i]; if (o.kind != ObjKind::Platform) continue;
            bool selected = sel == Sel::Object && selIndex == i;
            if (!selected && !tool) continue;
            FrameRef f = ModelOf(o); if (!f) continue;
            ImU32 col = selected ? IM_COL32(120, 255, 220, 255) : IM_COL32(120, 255, 220, 110);
            const auto& P = o.platform.points; V3 lift{ 0, 0.05, 0 };
            std::vector<V3> pts; for (const V3& p : P) pts.push_back(o.pos + p + lift); if (pts.empty()) pts.push_back(o.pos + lift);
            for (size_t k = 1; k < pts.size(); k++) Line3D(dl, pts[k - 1], pts[k], col);
            if (o.platform.mode == PathMode::Loop && pts.size() > 2) Line3D(dl, pts.back(), pts.front(), col);
            for (size_t k = 0; k < pts.size(); k++) {
                WorldObject at = o; at.pos = o.pos + (k < P.size() ? P[k] : V3{ 0, 0, 0 });
                if (k > 0 && selected) { Box3 b = objectBounds(at, *f); DrawBox3(dl, b.lo, b.hi, IM_COL32(120, 255, 220, 70)); }
                ImVec2 sp; if (Project(pts[k], sp)) { dl->AddCircleFilled(sp, 5, col); char n[8]; snprintf(n, sizeof n, "%d", (int)k + 1); dl->AddText(ImVec2(sp.x + 7, sp.y - 7), col, n); }
            }
            if (selected && tool && toolValid && !pts.empty()) {   // where the next point would go
                V3 nx{ toolHit.x + toolHit.nx + 0.5, (double)(toolHit.y + toolHit.ny) + 0.05, toolHit.z + toolHit.nz + 0.5 };
                Line3D(dl, pts.back(), nx, IM_COL32(255, 255, 255, 120));
            }
        }
    }

void App::PlatformInspector(WorldObject& o, bool& ch_) {
        PlatformSettings& p = o.platform; bool reset = false;
        ImGui::SeparatorText("Platform");
        int m = (int)p.mode; const char* mn[] = { pathModeName(PathMode::PingPong), pathModeName(PathMode::Loop), pathModeName(PathMode::Once) };
        Prop("Path"); if (ImGui::Combo("##pmode", &m, mn, 3)) { p.mode = (PathMode)m; reset = true; }
        int t = (int)p.trigger; const char* tn[] = { pathTriggerName(PathTrigger::Always), pathTriggerName(PathTrigger::StandOn), pathTriggerName(PathTrigger::Shot), pathTriggerName(PathTrigger::Event) };
        Prop("Starts"); if (ImGui::Combo("##ptrig", &t, tn, 4)) { p.trigger = (PathTrigger)t; reset = true; }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Switches, buttons and other events come with the game logic (G3).");
        Prop("Speed"); ImGui::SliderFloat("##pspeed", &p.speed, 0.2f, 20, "%.1f blocks/s");
        Prop("Waits at stops"); ImGui::SliderFloat("##pwait", &p.wait, 0, 10, "%.1f s");
        Prop("Stops at every point"); reset |= ImGui::Checkbox("##pstop", &p.stopEvery);
        if (p.trigger != PathTrigger::Always) { Prop("Comes back after"); ImGui::SliderFloat("##pback", &p.comeBack, 0, 30, p.comeBack <= 0 ? "never" : "%.0f s empty"); }
        if (p.trigger != PathTrigger::Always && !p.spawner) {   // elevators: E to ride, level names, sounds
            ImGui::SeparatorText("Elevator");
            if (p.trigger == PathTrigger::StandOn) {
                Prop("Ride with E"); ImGui::Checkbox("##pE", &p.pressE);
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Standing on it does nothing by itself: a prompt says where E takes you.\nMore than two levels: the prompt lists them, the mouse wheel or the arrow keys pick one.");
            }
            std::vector<int> st = elevatorStops(p);
            if (st.size() >= 2) {
                if (p.levels.size() < p.points.size()) p.levels.resize(p.points.size());
                for (int k : st) {
                    ImGui::PushID(1000 + k); char lab[40]; snprintf(lab, sizeof lab, "Level at point %d", k + 1);
                    Prop(lab); ImGui::SetNextItemWidth(-1); ImGui::InputTextWithHint("##lvl", levelName(p, k).c_str(), &p.levels[k]);
                    ImGui::PopID();
                }
                while (!p.levels.empty() && p.levels.back().empty()) p.levels.pop_back();   // (no names: nothing saved)
            }
            Prop("Says the level"); ImGui::Checkbox("##pann", &p.announce);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("When it gets there with you on it, the level's name slides in (named levels only).\nIn the DS render mode it shows on the bottom screen's text pop-ups.");
            Prop("Sets off"); SoundEdit("##psst", p.startSound, false);
            Prop("While moving"); SoundEdit("##psmv", p.moveSound, false);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Plays over and over while it moves (louder the nearer you are).");
            Prop("Gets there"); SoundEdit("##psar", p.stopSound, false);
            Hint(p.stopEvery ? "Every point is a level." : "It goes between its two ends. For more levels: turn on \"Stops at every point\" - each point becomes a level.");
        }
        if (p.trigger == PathTrigger::Always) {
            Prop("Spawner"); reset |= ImGui::Checkbox("##pspawn", &p.spawner);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("A new one starts at the beginning every few seconds\nand is gone at the end (conveyor belts, falling blocks ...).");
            if (p.spawner) { Prop("A new one every"); reset |= ImGui::SliderFloat("##pevery", &p.every, 0.3f, 20, "%.1f s"); }
            else { Prop("Copies on the path"); reset |= ImGui::SliderInt("##pcopies", &p.copies, 1, 16); }
        }
        ImGui::SeparatorText("Points");
        if (p.points.empty()) p.points.push_back({ 0, 0, 0 });
        int del = -1;
        for (int k = 1; k < (int)p.points.size(); k++) {
            ImGui::PushID(k); char lab[24]; snprintf(lab, sizeof lab, "Point %d", k + 1);
            Prop(lab); ImGui::SetNextItemWidth(std::max(40.f, ImGui::GetContentRegionAvail().x - ImGui::GetFrameHeight() - 4));
            if (ImGui::InputScalarN("##pt", ImGuiDataType_Double, &p.points[k].x, 3, nullptr, nullptr, "%.1f")) reset = true;
            ImGui::SameLine(0, 4); if (ImGui::Button("x", ImVec2(ImGui::GetFrameHeight(), 0))) del = k;
            ImGui::PopID();
        }
        if (del > 0) { p.points.erase(p.points.begin() + del); if (del < (int)p.levels.size()) p.levels.erase(p.levels.begin() + del); reset = true; }
        Hint(p.points.size() < 2 ? "No path yet. Take the Platform path tool (T, then slot 4) and click where it should go." : "Point 1 is where it stands. Numbers are blocks from there.");
        if (ImGui::Button("Draw its path")) { toolMode = true; toolSel = 3; }
        if (p.points.size() > 1 && FlowButton("Clear the path")) { p.points.resize(1); reset = true; }
        ImGui::Checkbox("Try it here (move in the editor)", &previewPlatforms);
        if (reset) platRun.erase(o.id);
        (void)ch_;
    }











Box3 App::OpeningOf(const std::string& model) {   // where the forcefield goes (model space)
        auto it = meshModels.find(model); if (it != meshModels.end()) return doorOpening(it->second);
        FrameRef f = ModelNamed(model); return { { f->sx * 0.15, 0, 0 }, { f->sx * 0.85, f->sy * 0.85, f->sz } };
    }

int App::ClipOf(const std::string& model, int which) {   // 0 open, 1 close -> the model's animation (or -1)
        auto it = meshModels.find(model); if (it == meshModels.end()) return -1;
        int c = it->second.openingClip(which == 1);
        if (c < 0 && which == 0 && !it->second.clips.empty()) c = 0;   // no "open": the first animation is the opening
        return c;
    }

float App::ClipLen(const std::string& model, int which) {
        int c = ClipOf(model, which); if (c < 0 && which == 1 && CloseIsReversed(model)) c = ClipOf(model, 0);
        return c < 0 ? 0.f : meshModels[model].clips[c].length / ClipSpeed(model, c);   // seconds, at its own speed
    }

void App::MakeDoor(WorldObject& o) {
        o.kind = ObjKind::Door; if (o.folder == "Props") o.folder = "Doors";
        if (o.door.w <= 0) o.door.w = 2; if (o.door.h <= 0) o.door.h = 3;
    }

int App::HeroDoorInReach() const {   // the closed door in front of him (within 2 blocks, faced), the one he faces most
        if (!playMode || heroLedge || heroSwim) return -1;
        V3 fwd{ std::sin(heroYaw), 0, std::cos(heroYaw) }; int best = -1; double bs = -1;
        for (const WorldObject& o : objects) {
            if (o.kind != ObjKind::Door) continue;
            auto rt = doorRt.find(o.id); if (rt != doorRt.end() && rt->second.state != DoorRuntime::Closed) continue;
            FrameRef f = ModelOf(o); if (!f) continue;
            Box3 b = objectBounds(o, *f); if (player.feet.y > b.hi.y || player.feet.y < b.lo.y - 1) continue;
            V3 c = (b.lo + b.hi) * 0.5; double s = doorReachSpan(player.feet - c, doorNormal(o), o.door.w * 0.5, fwd);   // (anywhere along a wide gate)
            if (s > bs) { bs = s; best = o.id; }
        }
        return best;
    }
bool App::HeroOpenDoor(int id) {
        for (const WorldObject& o : objects) if (o.id == id && o.kind == ObjKind::Door) {
            auto no = [&](const char* why) { Toast(why); GameSnd(&PlayerSounds::doorLocked, SND_WORLD); return false; };
            if (evLocked.count(id)) return no("Locked");
            if (!o.door.key.empty() && !inv.keys.count(o.door.key)) return no("Locked");
            FrameRef f = ModelOf(o); if (!f) return false;
            if (!doorOpensHere(o.door, doorSide(player.feet - useMiddle(o, *f), doorNormal(o)), inv.has(o.id))) return no(o.door.hand == 3 ? "It won't open by hand" : "It doesn't open from this side");
            if (o.door.heavy) return UseGo(id);   // (with both hands)
            DoorOpens(o); return true;
        }
        return false;
    }
void App::UpdateDoors(double dt) {
        if (!playMode) { doorRt.clear(); doorGpu.clear(); doorBlend.clear(); doorOpenerSide.clear(); return; }
        bool changed = false;
        for (WorldObject& o : objects) {
            if (o.kind != ObjKind::Door) continue;
            FrameRef f = ModelOf(o); if (!f) continue;
            DoorRuntime& r = doorRt[o.id]; bool before = r.blocks();
            Box3 b = objectBounds(o, *f); V3 c = (b.lo + b.hi) * 0.5, d = player.feet - c;
            // Use opens a door (HeroOpenDoor); it stays open while he is in the doorway or hasn't gone through yet (and is near),
            // and shuts soon after he has gone through to the other side
            V3 n = doorNormal(o); bool level = player.feet.y < b.hi.y && player.feet.y > b.lo.y - 1;
            auto os = doorOpenerSide.find(o.id); int opener = os != doorOpenerSide.end() ? os->second : 0;
            bool inWay = level && doorInDoorway(d, n, o.door.w * 0.5), through = opener != 0 && doorPassedThrough(opener, d, n);
            bool hold = inWay || (opener != 0 && !through && level && std::sqrt(d.x * d.x + d.z * d.z) < std::max(o.door.w, o.door.h) * 0.5 + 2.5);
            DoorRuntime::State was = r.state; const float slow = o.door.heavy && ClipLen(o.model, 0) > 0.01f ? std::max(1.f, (kPushDone - kPushOpens) / ClipLen(o.model, 0)) : 1.f;   // (a heavy one: as slowly as he pushes)
            r.tick((float)dt, hold || evHeld.count(o.id) || npcDoorHold.count(o.id), ClipLen(o.model, 0) * slow, ClipLen(o.model, 1), through && !inWay ? 0.25f : o.door.stayOpen);
            if (r.state == DoorRuntime::Closing && was != DoorRuntime::Closing) doorOpenerSide.erase(o.id);
            if (r.state != was) {   // its sounds, from where the door is: opening, closing
                if (r.state == DoorRuntime::Opening) { if (!o.door.openSound.empty()) PlaySoundIn(SND_WORLD, o.door.openSound, 1, &c); else PlaySoundIn(SND_WORLD, playerSounds.doorOpen, 1, &c); }
                if (r.state == DoorRuntime::Closing) { if (!o.door.closeSound.empty()) PlaySoundIn(SND_WORLD, o.door.closeSound, 1, &c); else PlaySoundIn(SND_WORLD, playerSounds.doorClose, 1, &c); }
            }
            changed |= before != r.blocks();
            if (before && !r.blocks()) Signal(When::DoorOpens, o.name); else if (!before && r.blocks()) Signal(When::DoorCloses, o.name);
            // the halves where the animation has them
            auto mi = meshModels.find(o.model);
            if (mi != meshModels.end() && !mi->second.parts.empty()) {   // blended smoothly when opening turns into closing (or the other way)
                int clip = -1; float t = 0;
                if (r.clip >= 0) {
                    clip = ClipOf(o.model, r.clip); t = r.clipTime / (r.clip == 0 ? slow : 1.f);
                    if (r.clip == 1 && clip < 0 && CloseIsReversed(o.model)) { clip = ClipOf(o.model, 0); t = std::max(0.f, ClipLen(o.model, 0) - r.clipTime); }
                    t *= ClipSpeed(o.model, clip);   // real seconds -> the clip's own time
                }
                auto idle = doorBlend.find(o.id);
                if (r.clip < 0 && idle != doorBlend.end() && !idle->second.busy() && !doorGpu.count(o.id)) continue;   // (shut and still: nothing to work out)
                PoseBlender& pb = doorBlend[o.id];
                const PartPose& p = pb.update(mi->second.pose(clip, t), r.clip, (float)dt, animBlends.of(o.model));
                if (r.clip >= 0 || pb.busy()) { ModelGpu& g = doorGpu[o.id]; UploadMeshVerts(g, mi->second, mi->second.posedFrom(p)); g.mesh = true; g.tex = GpuModel(o.model).tex; }
                else doorGpu.erase(o.id);
            } else doorGpu.erase(o.id);
        }
        if (changed) RebuildSolids();
    }


void App::DoorInspector(WorldObject& o, bool& ch_) {
        ImGui::SeparatorText("Door");
        double w = o.door.w, h = o.door.h;
        Prop("Width (blocks)"); if (ImGui::InputDouble("##dw", &w, 0.5, 1, "%.1f") && w >= 0.5 && w <= 64) { o.door.w = w; ch_ = true; }
        Prop("Height (blocks)"); if (ImGui::InputDouble("##dh", &h, 0.5, 1, "%.1f") && h >= 0.5 && h <= 64) { o.door.h = h; ch_ = true; }
        Hint("The model is stretched to fill this. It opens when the hero walks up to it (a locked one: with its key).");
        Prop("Stays open (s)"); ImGui::SliderFloat("##stay", &o.door.stayOpen, 0.5f, 15, "%.1f s");
        Prop("Opening sound"); ch_ |= SoundEdit("dso", o.door.openSound, true);
        Prop("Closing sound"); ch_ |= SoundEdit("dsc", o.door.closeSound, true);
        Hint("None: the game's door sounds (Player > Sounds > Doors). They come from where the door is.");
        { const char* hn[] = { "From both sides", "Only from its front", "Only from its back", "Not at all (a lever, an event)" }; Prop("Opened by hand"); ImGui::Combo("##dhand", &o.door.hand, hn, 4);
          if (ImGui::IsItemHovered()) ImGui::SetTooltip("Only from one side: a shortcut. Once he has opened it from there, it opens from both sides.\nThe stick figure stands on the side that opens."); }
        Prop("Heavy"); if (ImGui::Checkbox("##dheavy", &o.door.heavy) && o.door.heavy) o.door.keep = true;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("He pushes it open with both hands and walks with it.");
        Prop("Stays open for good"); ImGui::Checkbox("##dkeep", &o.door.keep);
        Prop("Runs through"); ImGui::Checkbox("##dwalk", &o.door.walk);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Once he has opened it by hand he runs through by himself.\nPulling back stops him; he never runs over an edge behind it.");
        Prop("Needs key"); ImGui::InputTextWithHint("##dkey", "no key needed", &o.door.key);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("The name of a key pickup, like \"Red key\".");
        int op = ClipOf(o.model, 0), cl = ClipOf(o.model, 1);
        if (op >= 0 || cl >= 0) Hint("Its animations: %s%s. They play when it opens and closes.", op >= 0 ? "open" : "", cl >= 0 ? (op >= 0 ? ", close" : "close") : "");
        else Hint("This model has no \"open\" / \"close\" animations, so it only stops blocking the way. Name them like that in Blockbench or Blender to have the door move.");
    }

ModelGpu& App::GpuModel(const std::string& name) {   // the model's meshes, made the first time they are needed
        auto it = modelGpu.find(name); if (it != modelGpu.end()) return it->second;
        ModelGpu& g = modelGpu[name];
        { auto mi = meshModels.find(name); if (mi != meshModels.end()) { BuildMeshGpu(g, mi->second); return g; } }
        const BlockModel* m = models.find(name); if (!m) return g;
        g.boxes = modelBoxes(*m, reg); g.boxesStill = g.boxes;
        for (int cy = 0; cy * CS < m->sy; cy++) for (int cz = 0; cz * CS < m->sz; cz++) for (int cx = 0; cx * CS < m->sx; cx++) {
            MeshInput in; in.pos = { cx, cy, cz }; in.blocks.assign(PAD * PAD * PAD, AIR);
            for (int y = -1; y <= CS; y++) for (int z = -1; z <= CS; z++) for (int x = -1; x <= CS; x++) {
                BlockId v = m->at(cx * CS + x, cy * CS + y, cz * CS + z); if (v != AIR && !reg.has(v)) v = AIR;
                in.blocks[padIdx(x, y, z)] = v;
            }
            ChunkMesh cm; buildMesh(reg, in, cm);
            GpuChunk gc; Upload(cm.opaque, gc.vbO, gc.ibO, gc.nO); Upload(cm.cutout, gc.vbC, gc.ibC, gc.nC); Upload(cm.water, gc.vbW, gc.ibW, gc.nW);
            if (gc.nO || gc.nC || gc.nW) g.parts.push_back({ { cx, cy, cz }, std::move(gc) });
        }
        return g;
    }

void App::RebuildSolids() {   // the collision boxes the player bumps into
        if (!world) return;
        world->objectSolids.clear(); world->sightBlockers.clear();
        for (size_t i = 0; i < objects.size(); i++) {
            if ((int)i == movingObj || Gone(objects[i])) continue;
            if (objects[i].kind == ObjKind::Enemy || objects[i].kind == ObjKind::Mech || objects[i].kind == ObjKind::Dummy) continue;   // (they move and fall: a box where they were put would stay behind; whatever their Collision says)
            if (objects[i].kind == ObjKind::Door) {   // a shut door is a wall for light and for the map (editing: always shut)
                FrameRef dm = ModelOf(objects[i]);
                if (dm && (!playMode || DoorNow(objects[i]).blocks())) world->sightBlockers.push_back(objectBounds(objects[i], *dm));
            }
            if (!playMode && objects[i].kind == ObjKind::Door) continue;   // editing: doors cannot be opened, so you go through them
            FrameRef m = ModelOf(objects[i]); if (!m) continue;
            const WorldObject& o = objects[i];
            if (o.kind == ObjKind::Door) {   // a door: its frame always; its halves and its forcefield only while it is shut
                DoorRuntime r = DoorNow(o); ModelGpu& g = GpuModel(o.model);
                auto b = objectBoxes(o, *m, r.blocks() ? g.boxes : g.boxesStill);
                world->objectSolids.insert(world->objectSolids.end(), b.begin(), b.end());
                if (r.blocks() && o.door.field) world->objectSolids.push_back(fieldBox(o, *m, OpeningOf(o.model)));
                continue;
            }
            if (o.kind == ObjKind::Contraption) { auto b = ContraptionBoxes(o); world->objectSolids.insert(world->objectSolids.end(), b.begin(), b.end()); continue; }   // (as it is turned now)
            for (const V3& off : PlatformOffsets(o)) {   // a platform: wherever it (and each copy) is now
                WorldObject at = o; at.pos = o.pos + off;
                auto b = objectBoxes(at, *m, GpuModel(o.model).boxes);
                world->objectSolids.insert(world->objectSolids.end(), b.begin(), b.end());
            }
        }
    }

void App::DrawObject(const WorldObject& o, int pass, V3 cam, const ModelGpu* use) {
        FrameRef m = ModelOf(o); if (!m) return;
        auto dg = use ? doorGpu.end() : doorGpu.find(o.id);
        const ModelGpu& g = use ? *use : dg != doorGpu.end() ? dg->second : GpuModel(o.model);
        BindModelTex(g, o.model, ObjGlow(o));   // the imported model's own picture, and the model's material (its glow animation now)
        ID3D11RasterizerState* rsWas = nullptr; bool twoSided = o.kind == ObjKind::Door && g.mesh;   // imported door halves are often one-sided: seen from behind they had holes
        if (twoSided) { ctx->RSGetState(&rsWas); if (rsWas == rsCull.Get() || rsWas == rsCullFront.Get() || (rsCullFrontCut && rsWas == rsCullFrontCut.Get())) ctx->RSSetState(rsNoCull.Get()); }   // (shadow passes keep theirs)
        struct RsBack { ID3D11DeviceContext* c; ID3D11RasterizerState*& s; bool on; ~RsBack() { if (on) { c->RSSetState(s); if (s) s->Release(); } } } rsBack{ ctx.Get(), rsWas, twoSided };
        V3 k = objectStretch(o, *m);   // doors: stretched to Width x Height
        V3 ax, ay, az; turnAxes(o.yaw, o.pitch, o.roll, ax, ay, az); ax = ax * k.x; ay = ay * k.y; az = az * k.z;   // (tilted and rolled only by a cutscene)
        for (auto& part : g.parts) {
            const GpuChunk& gc = part.second; const bool light = drawLumen != 0 && pass == 1 && gc.nO; if (drawLumen != 0 && pass == 0) continue;   // (turning into light: all of him with the see-through things, his pixels go one by one)
            const UINT n = light || pass == 0 ? gc.nO : pass == 1 ? gc.nC : gc.nW; if (!n) continue;
            V3 l{ part.first.x * (double)CS - m->pivot.x, part.first.y * (double)CS - m->pivot.y, part.first.z * (double)CS - m->pivot.z };
            V3 org = o.pos - cam + ax * l.x + ay * l.y + az * l.z;
            if (cullOn) {   // culling: a part (16 x 16 x 16 of the model) outside this view, or past the fog, is not drawn
                V3 cs[8]; boxCorners(org, ax * (double)CS, ay * (double)CS, az * (double)CS, cs);
                V3 mid = org + (ax + ay + az) * (CS * 0.5); double r = length(ax + ay + az) * CS * 0.5;
                if ((cullFar > 0 && !drawAlways && length(mid) - r > cullFar) || !cornersVisible(cullVP, cs)
                    || (cullCave && !drawAlways && o.kind != ObjKind::Door && !CaveSeen(mid + cam - V3{ r, r, r }, mid + cam + V3{ r, r, r }))
                    || (cullCave && !drawAlways && settings.hideHidden && hizHave && !cookBake.on && !HizVisible(mid + cam - V3{ r, r, r }, mid + cam + V3{ r, r, r }))) { if (cullCount) partsCulled++; continue; }   // (behind walls: the hidden-things check, as for chunks)   // (and inside rock / behind walls; not doors: they sit in walls)
                if (cullCount) partsDrawn++;
            }
            ChunkCB cc{ { (float)org.x, (float)org.y, (float)org.z, 0 }, { (float)ax.x, (float)ax.y, (float)ax.z, drawAlways ? 1.f : 0.f }, { (float)ay.x, (float)ay.y, (float)ay.z, 0 }, { (float)az.x, (float)az.y, (float)az.z, 0 } };
            ctx->UpdateSubresource(cbChunk.Get(), 0, nullptr, &cc, 0, 0);
            UINT stride = sizeof(Vtx), off = 0;
            ctx->IASetVertexBuffers(0, 1, light || pass == 0 ? gc.vbO.GetAddressOf() : pass == 1 ? gc.vbC.GetAddressOf() : gc.vbW.GetAddressOf(), &stride, &off);
            ctx->IASetIndexBuffer(light || pass == 0 ? gc.ibO.Get() : pass == 1 ? gc.ibC.Get() : gc.ibW.Get(), DXGI_FORMAT_R32_UINT, 0);
            ctx->DrawIndexed(n, 0, 0);
        }
    }

void App::LoadWorldObjects() {
        objects.clear(); loadObjects(worldDir + "/objects.txt", objects); debris.clear();
        for (WorldObject& o : objects) if (o.kind == ObjKind::Enemy) if (const EnemyDef* d = enemyBook.find(o.enemy.type); d && !d->model.empty() && meshModels.count(d->model)) o.model = d->model;   // (his kind has a newer model since)
        mapNotes.load(worldDir + "/mapnotes.txt"); mapEdSel = -1; mapEdSelKind = 0; mapEdDraft.clear(); mapEdQueued = 0; mapEdQueue.clear();   // (the map editor's notes: with the world)
        loadEvents(worldDir + "/events.txt", events); loadBreakables(worldDir + "/breakable.txt", breakables); loadFlickers(worldDir + "/flicker.txt", flickers); loadCables(worldDir + "/cables.txt", cables); cableSim.clear(); cableGpu.clear(); cableDirty.clear(); cableDraft.clear(); cableSel = 0;
        nextObjId = 1; for (auto& o : objects) nextObjId = std::max(nextObjId, o.id + 1);
        movingObj = -1; placing.clear(); RebuildSolids();
    }

std::string App::UniqueObjectName(const std::string& base) const {
        for (int k = 1;; k++) { std::string n = base + " " + std::to_string(k); bool used = false; for (auto& o : objects) used |= o.name == n; if (!used) return n; }
    }

bool App::PlacePose(WorldObject& o) {
        FrameRef m = ModelNamed(placing); if (!m || !toolValid) return false;
        o.model = placing; o.yaw = placeYaw;
        if (placingDummy && movingObj < 0 && dupFrom < 0) { o.kind = ObjKind::Dummy; o.folder = "Training"; o.collide = Collide::None; o.scale = HeroBodyScale(); }   // (his size, so the finishers line up)   // (his own body, animated: not a door)
        if (!placingEnemy.empty() && movingObj < 0 && dupFrom < 0) if (const EnemyDef* ed = enemyBook.find(placingEnemy)) { o.kind = ObjKind::Enemy; o.enemy.type = placingEnemy; o.folder = "Enemies"; o.collide = Collide::None; o.scale = HeroBodyScale() * ed->size; o.name = ed->name + " " + std::to_string(o.id); }
        if (!placingMech.empty() && movingObj < 0 && dupFrom < 0) if (const MechDef* md = mechBook.find(placingMech)) { o.kind = ObjKind::Mech; o.mech.mech = placingMech; o.folder = "Mechs"; o.collide = Collide::None; o.scale = md->scale; o.name = md->name + " " + std::to_string(o.id); }
        if (ClipOf(placing, 0) >= 0 && o.kind == ObjKind::Prop && movingObj < 0 && dupFrom < 0) MakeDoor(o);
        if ((IsBuiltin(placing) || ChestModel(placing)) && movingObj < 0 && dupFrom < 0) ApplyPreset(o);
        if (placingSpot && movingObj < 0 && dupFrom < 0) { o.kind = ObjKind::Spot; o.folder = "NPC spots"; o.collide = Collide::None; o.name = "Spot " + std::to_string(o.id); }   // (after the preset: the spot's marker is the zone model, whose preset makes a trigger zone)
        if (movingObj >= 0 && movingObj < (int)objects.size()) { o.enemy = objects[movingObj].enemy; o.mech = objects[movingObj].mech; o.kind = objects[movingObj].kind; o.door = objects[movingObj].door; o.size = objects[movingObj].size; }
        if (dupFrom >= 0 && dupFrom < (int)objects.size()) { o.enemy = objects[dupFrom].enemy; o.mech = objects[dupFrom].mech; if (objects[dupFrom].kind == ObjKind::Enemy || objects[dupFrom].kind == ObjKind::Mech) o.collide = Collide::None; o.kind = objects[dupFrom].kind; o.door = objects[dupFrom].door; o.size = objects[dupFrom].size; }
        if (Down(VK_MENU)) { o.pos = { toolHit.px, toolHit.py, toolHit.pz }; return true; }
        I3 a{ toolHit.x + toolHit.nx, toolHit.y + toolHit.ny, toolHit.z + toolHit.nz };
        bool side = std::fmod(std::fabs(placeYaw) + 0.001, 180.0) > 45 && std::fmod(std::fabs(placeYaw) + 0.001, 180.0) < 135;
        auto half = [&](double w) { double ws = w * o.scale; long r = std::lround(ws); return std::fabs(ws - r) < 1e-6 && (r % 2) == 0 ? 0.0 : std::fabs(ws - r) < 1e-6 ? 0.5 : 0.5; };
        if (o.kind == ObjKind::Door) { auto hw = [](double w) { long r = std::lround(w); return std::fabs(w - r) < 1e-6 && (r % 2) == 0 ? 0.0 : 0.5; }; o.pos = { a.x + (side ? 0.5 : hw(o.door.w)), (double)a.y, a.z + (side ? hw(o.door.w) : 0.5) }; return true; }
        o.pos = { a.x + half(side ? m->sz : m->sx), (double)a.y, a.z + half(side ? m->sx : m->sz) };
        return true;
    }

void App::StartPlacing(const std::string& model) {
        placingPrefab.clear(); placingMech.clear(); placingDummy = false; placingSpot = false; placingEnemy.clear();
        if (model == "@spot") {   // an NPC spot ("stand here and work"): the zone's little marker, only seen in the editor
            placing = "@zone"; placingSpot = true; placeYaw = 0; placeScale = 1; movingObj = -1; dupFrom = -1; toolMode = true; toolSel = 2; sel = Sel::Tool;
            Toast("Placing an NPC spot: click to put it down, R turns it, right click stops"); return;
        }
        if (model.rfind("@enemy", 0) == 0) {   // the quick button: one of the project's enemies
            if (enemyBook.list.empty()) { enemyWin = true; Toast("Make an enemy first (the Enemies window, on the left)"); return; }
            PlaceEnemy(enemyBook.list[std::clamp(enemySel, 0, (int)enemyBook.list.size() - 1)].id); return;
        }
        if (model == "@dummy") {   // a training dummy: the hero's own body model, so his finishers play on it
            if (game.player.bodyModel.empty() || !meshModels.count(game.player.bodyModel)) { Toast("A training dummy uses the hero's body model: pick it first (Player > Body and movement)."); return; }
            placing = game.player.bodyModel; placingDummy = true; placeYaw = 0; placeScale = 1; movingObj = -1; dupFrom = -1; toolMode = true; toolSel = 2; sel = Sel::Tool;
            Toast("Placing a training dummy: click to put it down, R turns it, right click stops"); return;
        }
        placing = model; placeYaw = 0; placeScale = 1; movingObj = -1; dupFrom = -1; toolMode = true; toolSel = 2; sel = Sel::Tool;
        Toast("Placing " + model + ": click to put it down, R turns it, right click stops");
    }

void App::PickUpObject(int i) {   // move: the object follows the crosshair until you click again
        if (i < 0 || i >= (int)objects.size()) return;
        placingPrefab.clear();
        placing = objects[i].model; placeYaw = objects[i].yaw; placeScale = objects[i].scale; movingObj = i; toolMode = true; toolSel = 2;
        RebuildSolids(); Toast("Moving " + objects[i].name + ": click to put it down, right click puts it back");
    }

void App::DeleteObject(int i) {
        if (i < 0 || i >= (int)objects.size()) return;
        Toast("Deleted " + objects[i].name); objects.erase(objects.begin() + i);
        if (sel == Sel::Object) sel = Sel::None; movingObj = -1; RebuildSolids();
    }

void App::DuplicateObject(int i) {
        if (i < 0 || i >= (int)objects.size()) return;
        placingPrefab.clear();
        placing = objects[i].model; placeYaw = objects[i].yaw; placeScale = objects[i].scale; movingObj = -1; dupFrom = i; toolMode = true; toolSel = 2;
        Toast("Placing a copy: click to put it down");
    }

int App::ObjectUnderCrosshair(double maxT) const {   // the nearest object the view ray hits (if nearer than the blocks)
        int best = -1; double bt = maxT;
        for (size_t i = 0; i < objects.size(); i++) {
            FrameRef m = ModelOf(objects[i]); if (!m || (int)i == movingObj) continue;
            double t; if (rayBox(player.eye(), player.forward(), objectBounds(objects[i], *m), t) && t < bt) { bt = t; best = (int)i; }
        }
        return best;
    }

void App::ApplyEdits(std::vector<Edit>&& e, const std::string& what) {
        if (e.empty()) { Toast("Nothing to change"); return; }
        for (auto& x : e) world->set(x.x, x.y, x.z, x.after);
        size_t n = e.size(); history.push(std::move(e)); Toast(what + ": " + std::to_string(n) + " blocks (Ctrl+Z undoes it)");
    }

void App::SelCopy() { if (selStage != 2) return; clipboard = modelFromWorld(*world, SelLo(), SelHi(), "copy", false); hasClip = true; Toast("Copied " + std::to_string(clipboard.sx) + " x " + std::to_string(clipboard.sy) + " x " + std::to_string(clipboard.sz)); }

void App::SelPaste() {
        if (!hasClip || !toolValid) return;
        I3 at{ toolHit.x + toolHit.nx, toolHit.y + toolHit.ny, toolHit.z + toolHit.nz };
        ApplyEdits(pasteEdits(*world, clipboard, at), "Pasted");
        selA = at; selB = { at.x + clipboard.sx - 1, at.y + clipboard.sy - 1, at.z + clipboard.sz - 1 }; selStage = 2;
    }

void App::MakeIntoObject(const std::string& wanted, bool replace) {
        if (selStage != 2) return;
        I3 corner; BlockModel m = modelFromWorld(*world, SelLo(), SelHi(), UniqueModelName(wanted.empty() ? "Model" : wanted), true, &corner);
        if (!m.blockCount()) { Toast("There are no blocks in the box"); return; }
        models.store(m); ModelChanged(m.name);
        WorldObject o; o.id = nextObjId++; o.name = UniqueObjectName(m.name); o.model = m.name;
        o.pos = { corner.x + m.pivot.x, (double)corner.y, corner.z + m.pivot.z };
        if (replace) {   // the blocks become the object (not an undo step: undoing would leave both)
            for (auto& e : fillEdits(*world, corner, { corner.x + m.sx - 1, corner.y + m.sy - 1, corner.z + m.sz - 1 }, AIR)) world->set(e.x, e.y, e.z, AIR);
            objects.push_back(o); Toast("Turned " + std::to_string(m.blockCount()) + " blocks into the object " + o.name);
        }
        else { o.pos.x += m.sx + 1; objects.push_back(o); Toast("Made the model " + m.name); }
        RebuildSolids(); sel = Sel::Object; selIndex = (int)objects.size() - 1; selStage = 0;
    }

void App::ObjectToolClick(bool left, bool right) {
        if (!placing.empty()) {
            if (right) {   // stop placing (a moved object goes back where it was)
                if (movingObj >= 0) { int i = movingObj; movingObj = -1; sel = Sel::Object; selIndex = i; }
                placing.clear(); dupFrom = -1; placingPrefab.clear(); RebuildSolids(); return;
            }
            WorldObject o; if (!left || !PlacePose(o)) return;
            o.scale = placeScale;
            PlacePose(o);
            if (movingObj >= 0) { WorldObject& t = objects[movingObj]; t.pos = o.pos; t.yaw = o.yaw; sel = Sel::Object; selIndex = movingObj; movingObj = -1; placing.clear(); }
            else if (!placingPrefab.empty()) {   // a prefab: copies of all its objects, turned as the preview
                const Prefab* pf = PrefabNamed(placingPrefab);
                if (pf) {
                    std::set<std::string> taken;
                    auto fresh = [&](const std::string& n0) { std::string r = uniqueAssetName(n0.empty() ? "Object" : n0, [&](const std::string& x) { if (taken.count(x)) return true; for (const WorldObject& ob : objects) if (ob.name == x) return true; return false; }); taken.insert(r); return r; };
                    double dy = pf->objects.empty() ? 0 : o.yaw - pf->objects[0].yaw;
                    for (WorldObject& n : placePrefab(*pf, o.pos, dy, nextObjId, fresh)) objects.push_back(n);
                    sel = Sel::Object; selIndex = (int)objects.size() - 1;
                }
            }
            else {
                bool dup = dupFrom >= 0 && dupFrom < (int)objects.size();
                WorldObject n = dup ? objects[dupFrom] : o;
                n.id = nextObjId++; n.model = o.model; n.pos = o.pos; n.yaw = o.yaw; n.scale = o.scale; n.kind = o.kind; n.door = o.door; if (n.kind == ObjKind::Door && !dup) n.folder = "Doors";
                n.name = UniqueObjectName(dup ? PresetName(n) : IsBuiltin(o.model) ? PresetName(o) : o.model);
                objects.push_back(n); sel = Sel::Object; selIndex = (int)objects.size() - 1;
                if (dupFrom >= 0) { placing.clear(); dupFrom = -1; }
            }
            RebuildSolids(); return;
        }
        if (left) { int i = ObjectUnderCrosshair(toolValid ? toolHit.t + 0.01 : 160); if (i >= 0) { sel = Sel::Object; selIndex = i; } else if (sel == Sel::Object) sel = Sel::Tool; }
    }

void App::ObjectIcon(ImDrawList* dl, const BlockModel& m, ImVec2 c, float s) {   // its most used block, as a stand-in picture
        std::map<BlockId, int> n; for (BlockId v : m.cells) if (v != AIR) n[typeOf(v)]++;
        BlockId best = AIR; int bc = 0; for (auto& k : n) if (k.second > bc) { bc = k.second; best = k.first; }
        if (best) { BlockIcon(dl, best, ImVec2(c.x - s * 0.12f, c.y + s * 0.08f), s * 0.62f); BlockIcon(dl, best, ImVec2(c.x + s * 0.16f, c.y - s * 0.14f), s * 0.42f); }
    }

void App::DrawBox3(ImDrawList* dl, V3 lo, V3 hi, ImU32 col) {
        V3 q[8]; for (int i = 0; i < 8; i++) q[i] = { (i & 1) ? hi.x : lo.x, (i & 2) ? hi.y : lo.y, (i & 4) ? hi.z : lo.z };
        const int e[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
        for (auto& k : e) Line3D(dl, q[k[0]], q[k[1]], col);
    }

void App::DrawFigure(ImDrawList* dl, V3 base, double yawDeg, bool lying, ImU32 col) {   // (lying: base is the hips, the head toward yaw; standing: base is the feet, facing yaw)
        double a = yawDeg * 3.14159265358979 / 180; V3 f{ std::sin(a), 0, std::cos(a) }, r{ f.z, 0, -f.x }, up{ 0, 1, 0 };
        double h = std::max(0.5f, game.player.height);
        V3 feet = lying ? base - f * (h * 0.5) : base, head = lying ? base + f * (h * 0.42) : base + up * (h * 0.82), hip = lying ? base : base + up * (h * 0.5);
        V3 along = lying ? f : up, sh = hip + along * (h * 0.32);
        auto line = [&](V3 p, V3 q) { ImVec2 sp, sq; if (Project(p, sp) && Project(q, sq)) dl->AddLine(sp, sq, col, 2.5f); };
        line(feet + r * 0.15, hip); line(feet - r * 0.15, hip); line(hip, sh); line(sh + r * 0.35 - along * 0.3, sh); line(sh - r * 0.35 - along * 0.3, sh); line(sh, head - along * 0.12);
        ImVec2 hs; if (Project(head, hs)) dl->AddCircle(hs, 6, col, 12, 2.5f);
        if (!lying) { V3 tip = base + f * 0.9 + up * 0.05; line(base + up * 0.05, tip); line(tip, tip - f * 0.25 + r * 0.15); line(tip, tip - f * 0.25 - r * 0.15); }   // (which way they face)
    }
void App::DrawObjectGuides(ImDrawList* dl) {   // selection box, object outlines (editor only)
        if (playMode) return;
        ContraptionGuides(dl);
        if (toolMode && toolSel == 1 && (selStage == 1 || selStage == 2)) {
            I3 b = selStage == 1 && toolValid ? I3{ toolHit.x, toolHit.y, toolHit.z } : selB;
            I3 lo{ std::min(selA.x, b.x), std::min(selA.y, b.y), std::min(selA.z, b.z) }, hi{ std::max(selA.x, b.x), std::max(selA.y, b.y), std::max(selA.z, b.z) };
            DrawBox3(dl, { (double)lo.x, (double)lo.y, (double)lo.z }, { hi.x + 1.0, hi.y + 1.0, hi.z + 1.0 }, IM_COL32(90, 220, 255, 255));
            ImVec2 sp; if (Project({ hi.x + 1.0, hi.y + 1.2, hi.z + 1.0 }, sp)) {
                std::string t = std::to_string(hi.x - lo.x + 1) + " x " + std::to_string(hi.y - lo.y + 1) + " x " + std::to_string(hi.z - lo.z + 1);
                dl->AddText(sp, IM_COL32(150, 235, 255, 255), t.c_str());
            }
        }
        if (toolMode && toolSel == 1 && selStage == 0 && toolValid)
            DrawBox3(dl, { (double)toolHit.x, (double)toolHit.y, (double)toolHit.z }, { toolHit.x + 1.0, toolHit.y + 1.0, toolHit.z + 1.0 }, IM_COL32(90, 220, 255, 160));
        if (sel == Sel::Object && selIndex >= 0 && selIndex < (int)objects.size() && selIndex != movingObj)
            if (FrameRef m = ModelOf(objects[selIndex])) { Box3 b = objectBounds(objects[selIndex], *m); DrawBox3(dl, b.lo, b.hi, IM_COL32(255, 220, 90, 255)); }
        if (toolMode && toolSel == 2 && placing.empty()) {
            int h = ObjectUnderCrosshair(toolValid ? toolHit.t + 0.01 : 160);
            if (h >= 0 && !(sel == Sel::Object && selIndex == h)) if (FrameRef m = ModelOf(objects[h])) { Box3 b = objectBounds(objects[h], *m); DrawBox3(dl, b.lo, b.hi, IM_COL32(255, 255, 255, 140)); }
        }
        for (const WorldObject& o : objects) {   // beds: where their sleeper lies; NPC spots: who stands there, and which way
            if (o.kind == ObjKind::Bed) DrawFigure(dl, bedLieWorld(o), bedLieYawDeg(o), true, IM_COL32(200, 170, 255, 220));
            if (sel == Sel::Object && selIndex >= 0 && selIndex < (int)objects.size() && objects[selIndex].id == o.id) UseGuide(dl, o);   // (where he stands to use it)
            if (o.kind == ObjKind::Spot) DrawFigure(dl, o.pos, o.yaw + o.spot.faceYaw, false, IM_COL32(255, 200, 120, 220));
        }
        if (toolMode && toolSel == 2 && !placing.empty()) {
            WorldObject o; o.scale = placeScale;
            if (PlacePose(o)) if (FrameRef m = ModelNamed(placing)) { Box3 b = objectBounds(o, *m); DrawBox3(dl, b.lo, b.hi, IM_COL32(120, 255, 150, 220)); }
        }
    }

void App::ObjectInspector() {
        if (selIndex < 0 || selIndex >= (int)objects.size()) { Hint("Pick an object in the Outliner, or click one with the Objects tool."); return; }
        WorldObject& o = objects[selIndex]; FrameRef m = ModelOf(o); bool ch_ = false;
        ImGui::SeparatorText("Object");
        Prop("Name"); ImGui::InputText("##name", &o.name);
        Prop("Folder"); ImGui::InputText("##folder", &o.folder);
        Prop("Model");
        if (ImGui::BeginCombo("##model", o.model.c_str())) { for (auto& n : AllModelNames()) if (ImGui::Selectable(n.c_str(), n == o.model)) { o.model = n; ch_ = true; } ImGui::EndCombo(); }
        { std::string f; if (AcceptAsset(AssetType::Model, f)) { o.model = f; ch_ = true; } }
        ModelMaterialUI(o.model);
        if (!o.model.empty() && o.model[0] != '@' && o.kind != ObjKind::Light) {   // its own glow animation (one console blinks, another flickers)
            TexMaterial mm = materials.of(ModelMatKey(o.model));
            if (mm.glow > 0 || ModelEmitOf(o.model).on) {
                Prop("Its own glow animation"); ImGui::Checkbox("##ownglow", &o.ownGlow);
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Off: it glows like its model says (the model's material).\nOn: this object its own way.");
                if (o.ownGlow) GlowAnimUI("oga", o.glowAnim);
            }
        }
        if (ImGui::SmallButton("Save as a prefab")) MakePrefab({ o }, !assetDir.empty() && assetDir[0] == '\t' ? "" : assetDir);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Into the Assets (the folder open there), with all its settings, to place again anywhere.\nOr drag it (or a whole folder of objects) from the Outliner into the Assets.");
        {   // (the kinds in the order shown; their saved numbers skip what were the Metroid kinds)
          static const ObjKind kinds[] = { ObjKind::Prop, ObjKind::Door, ObjKind::Platform, ObjKind::Pickup, ObjKind::Checkpoint, ObjKind::Teleporter, ObjKind::Trigger, ObjKind::Light, ObjKind::Particles, ObjKind::Ambient, ObjKind::Dummy, ObjKind::Bed, ObjKind::Spot, ObjKind::Chest, ObjKind::Lever, ObjKind::LoadZone, ObjKind::Contraption, ObjKind::Enemy, ObjKind::Beacon, ObjKind::Button, ObjKind::Plate, ObjKind::Sign, ObjKind::Mech };
          const char* kn[] = { "Prop (it just stands there)", "Door (E opens it)", "Platform (moves along a path)", "Pickup", "Shrine (E: rest there, save)", "Teleporter (to a place or another world)", "Trigger zone (invisible)", "Light", "Particles", "Ambient light (fills its room)", "Training dummy (hit it in play)", "Bed (an NPC sleeps in it)", "NPC spot (stand here and work)", "Chest (E opens it)", "Lever (E pulls it)", "Loading zone (a doorway of black to another map)", "Contraption (turns or slides)", "Enemy (the Enemies window)", "Beacon (E lights it: a dark zone lifts)", "Button (E presses it)", "Floor plate (stepped on)", "Sign (E reads it)", "Mech (stands there, fights back once hit)" };
          int k = 0; for (int i = 0; i < 23; i++) if (kinds[i] == o.kind) k = i;
          Prop("Kind");
          if (ImGui::Combo("##kind", &k, kn, 23)) { ObjKind nk = kinds[k]; if (nk == ObjKind::Door) MakeDoor(o); else if (nk == ObjKind::Platform) MakePlatform(o); else if (nk == ObjKind::Beacon) MakeBeacon(o); else if (nk == ObjKind::Checkpoint) MakeShrine(o); else { o.kind = nk; if (auto it = meshModels.find(o.model); nk == ObjKind::Chest && it != meshModels.end()) o.use.faceYaw = it->second.lidFront(); if (nk == ObjKind::Pickup || isZoneKind(nk) || nk == ObjKind::Light || nk == ObjKind::Particles || nk == ObjKind::Ambient) o.collide = Collide::None; } platRun.erase(o.id); ch_ = true; } }
        Prop("Position"); ch_ |= ImGui::InputScalarN("##pos", ImGuiDataType_Double, &o.pos.x, 3, nullptr, nullptr, "%.2f");
        { float r3[3] = { (float)o.yaw, (float)o.pitch, (float)o.roll }; Prop("Turn"); if (ImGui::DragFloat3("##yaw", r3, 0.5f, -180, 180, "%.0f deg")) { o.yaw = r3[0]; o.pitch = r3[1]; o.roll = r3[2]; ch_ = true; }
          if (ImGui::IsItemHovered()) ImGui::SetTooltip("Round (yaw), tilt (nose up) and roll (right side down), in degrees.\nOr with the rings around a selected object in the world.");
          if (ImGui::SmallButton("-90")) { o.yaw = std::fmod(o.yaw - 90 + 540, 360) - 180; ch_ = true; } if (FlowButton("+90", true)) { o.yaw = std::fmod(o.yaw + 90 + 540, 360) - 180; ch_ = true; } }
        if (o.kind == ObjKind::Platform) PlatformInspector(o, ch_);
        HelperInspector(o);
        GivesLightInspector(o);
        if (o.kind == ObjKind::Light) LightInspector(o);
        if (o.kind == ObjKind::Particles || o.kind == ObjKind::Beacon) ParticleInspector(o);
        if (o.kind == ObjKind::Ambient) AmbientInspector(o);
        if (o.kind == ObjKind::Prop || o.kind == ObjKind::Platform || o.kind == ObjKind::Pickup) BreakableInspector(o, ch_);
        if (o.kind == ObjKind::Prop) PhysicsInspector(o, ch_);
        if (o.kind == ObjKind::Door) DoorInspector(o, ch_);
        else if (!isZoneKind(o.kind)) { float sc = (float)o.scale; Prop("Size"); if (ImGui::SliderFloat("##scale", &sc, 0.1f, 8, "x %.2f", ImGuiSliderFlags_Logarithmic)) { o.scale = sc; ch_ = true; } }
        if (m && o.kind != ObjKind::Door && !isZoneKind(o.kind)) {
            double h = m->sy * o.scale; Prop("Height (blocks)");
            if (ImGui::InputDouble("##height", &h, 0.5, 1, "%.2f") && h > 0.05) { o.scale = h / m->sy; ch_ = true; }
            Hint("%.2f wide, %.2f tall, %.2f deep (blocks). The player is 1.8 tall, the morph ball 1.", m->sx * o.scale, m->sy * o.scale, m->sz * o.scale);
        }
        int cm = (int)o.collide; const char* cn[] = { collideName(Collide::Exact), collideName(Collide::OneBox), collideName(Collide::None) };
        if (o.kind != ObjKind::Enemy && o.kind != ObjKind::Mech && o.kind != ObjKind::Dummy) Prop("Collision"); if (o.kind != ObjKind::Enemy && o.kind != ObjKind::Mech && o.kind != ObjKind::Dummy && ImGui::Combo("##coll", &cm, cn, 3)) { o.collide = (Collide)cm; ch_ = true; }
        if (m) Hint("Made from its blocks by itself: %d boxes.", (int)objectBoxes(o, *m, GpuModel(o.model).boxes).size());
        if (ch_) RebuildSolids();
        ImGui::Spacing();
        if (ImGui::Button("Move (G)")) PickUpObject(selIndex);
        if (FlowButton("Copy (Ctrl+D)")) DuplicateObject(selIndex);
        if (FlowButton("3D viewer")) { viewerModel = o.model; viewerLook = -1; viewerSkinModel.clear(); viewerOpen = true; viewerFit = true; viewerClip = -1; }
        if (FlowButton("Go there")) { player.feet = { o.pos.x, o.pos.y + (m ? m->sy * o.scale : 1) + 1, o.pos.z - 4 }; player.flying = true; player.yaw = 0; player.pitch = -0.4; }
        if (FlowButton("Delete (Del)")) { DeleteObject(selIndex); return; }
    }

void App::SelectionInspector() {
        ImGui::SeparatorText("Selection box");
        if (selStage != 2) { Hint(selStage == 1 ? "Now click the other corner." : "Click one corner of a box of blocks, then the other corner. Right click clears it."); }
        else {
            I3 lo = SelLo(), hi = SelHi();
            Hint("%d x %d x %d blocks, from %d %d %d to %d %d %d", hi.x - lo.x + 1, hi.y - lo.y + 1, hi.z - lo.z + 1, lo.x, lo.y, lo.z, hi.x, hi.y, hi.z);
            float bw = Cols(2);
            if (ImGui::Button("Copy (Ctrl+C)", ImVec2(bw, 0))) SelCopy();
            ImGui::SameLine(); ImGui::BeginDisabled(!hasClip); if (ImGui::Button("Paste (Ctrl+V)", ImVec2(bw, 0))) SelPaste(); ImGui::EndDisabled();
            BlockId held = typeOf(hotbar[hotSel]);
            if (ImGui::Button("Fill (F)", ImVec2(bw, 0))) SelFill(reg.has(held) ? hotbar[hotSel] : reg.find("stone"));
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("With the block in your hand: %s", reg.has(held) ? reg.get(held).name.c_str() : "stone");
            ImGui::SameLine(); if (ImGui::Button("Delete (Del)", ImVec2(bw, 0))) SelFill(AIR);
            ImGui::SeparatorText("Breakable");
            Prop("Breaks with"); BreakerCombo("##sbt", breakTool);
            if (ImGui::Button("Mark the box", ImVec2(bw, 0))) { int n = 0; for (int x = lo.x; x <= hi.x; x++) for (int y = lo.y; y <= hi.y; y++) for (int z = lo.z; z <= hi.z; z++) if (world->get(x, y, z) != AIR) { breakables.mark(x, y, z, breakTool); n++; } Toast(std::to_string(n) + " blocks marked breakable"); }
            ImGui::SameLine(); if (ImGui::Button("Unmark the box", ImVec2(bw, 0))) { for (int x = lo.x; x <= hi.x; x++) for (int y = lo.y; y <= hi.y; y++) for (int z = lo.z; z <= hi.z; z++) breakables.unmark(x, y, z); }
            ImGui::SeparatorText("Make into object");
            Prop("Name"); ImGui::InputTextWithHint("##mname", "Model name", &newModelName);
            Prop("Replace the blocks"); ImGui::Checkbox("##repl", &replaceWithObject);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The blocks become the object, right where they are.\nOff: the blocks stay, the object is put next to them.");
            if (ImGui::Button("Make into object", ImVec2(-FLT_MIN, 0))) MakeIntoObject(newModelName, replaceWithObject);
            Hint("The new model shows up in Assets > Models, ready to place again and again.");
        }
        if (hasClip) Hint("Copied: %d x %d x %d. Ctrl+V pastes it where you look.", clipboard.sx, clipboard.sy, clipboard.sz);
    }

void App::ModelInspector() {
        FrameRef f = ModelNamed(selModel); if (!f) { Hint("Pick a model in the Assets."); return; }
        const BlockModel* m = models.find(selModel); auto mm = meshModels.find(selModel);
        ImGui::SeparatorText("Model");
        float s = std::min(ImGui::GetContentRegionAvail().x, 140 * settings.uiScale); ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + s, p.y + s), IM_COL32(30, 32, 38, 255), 4.f);
        ModelIcon(ImGui::GetWindowDrawList(), selModel, ImVec2(p.x + s * 0.5f, p.y + s * 0.5f), s * 0.8f); ImGui::Dummy(ImVec2(s, s));
        ModelMaterialUI(selModel, true);   // shiny, metal, its emission map ... (everywhere it is used)
        ImGui::Text("%s", selModel.c_str());
        int used = 0; for (auto& o : objects) used += o.model == selModel;
        if (m) Hint("Block model: %d x %d x %d blocks, %d blocks in it. Used %d times in this world.", m->sx, m->sy, m->sz, m->blockCount(), used);
        else Hint("Imported from %s: %d triangles, %.2f x %.2f x %.2f blocks. Used %d times in this world.", mm->second.source.c_str(), (int)mm->second.triangles(), f->sx, f->sy, f->sz, used);
        if (ImGui::Button("Place it")) StartPlacing(selModel);
        if (FlowButton("3D viewer")) { viewerModel = selModel; viewerLook = -1; viewerSkinModel.clear(); viewerOpen = true; viewerFit = true; viewerClip = -1; }
        if (m && FlowButton("Unpack as blocks")) { if (toolValid) { BlockModel c = *m; I3 at{ toolHit.x + toolHit.nx, toolHit.y + toolHit.ny, toolHit.z + toolHit.nz }; ApplyEdits(pasteEdits(*world, c, at), "Unpacked"); } else Toast("Look at where the blocks should go"); }
        if (m && ImGui::IsItemHovered()) ImGui::SetTooltip("Puts its blocks where you look, so you can change them\nand make a new object from them.");
        ImGui::BeginDisabled(used > 0 || IsBuiltin(selModel));
        if (FlowButton("Delete model")) {
            std::string n = selModel;
            if (m) models.remove(n); else { std::error_code ec; fs::remove(fs::u8path(MeshPath(n)), ec); meshModels.erase(n); }
            modelGpu.erase(n); selModel.clear(); sel = Sel::None; if (viewerModel == n) viewerOpen = false;
        }
        ImGui::EndDisabled();
        if (used > 0 && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Delete the objects that use it first.");
    }

void App::ModelIcon(ImDrawList* dl, const std::string& name, ImVec2 c, float s) {
        if (const BlockModel* m = models.find(name)) { ObjectIcon(dl, *m, c, s); return; }
        auto it = meshModels.find(name); if (it == meshModels.end()) return;
        const MeshModel& m = it->second;   // an imported model: a little cube in its average colour, marked 3D
        double r = 0, g = 0, b = 0, n = 0; for (size_t i = 0; i + 3 < m.tex.size(); i += 4) if (m.tex[i + 3] > 128) { r += m.tex[i]; g += m.tex[i + 1]; b += m.tex[i + 2]; n++; }
        if (n) { r /= n; g /= n; b /= n; } else r = g = b = 200;
        float h = s * 0.3f; ImVec2 t(c.x, c.y - h * 0.9f);
        auto col = [&](double k) { return IM_COL32((int)std::min(255.0, r * k), (int)std::min(255.0, g * k), (int)std::min(255.0, b * k), 255); };
        dl->AddQuadFilled(ImVec2(c.x, c.y - h * 1.3f), ImVec2(c.x + h, c.y - h * 0.7f), ImVec2(c.x, c.y - h * 0.1f), ImVec2(c.x - h, c.y - h * 0.7f), col(1.15));
        dl->AddQuadFilled(ImVec2(c.x - h, c.y - h * 0.7f), ImVec2(c.x, c.y - h * 0.1f), ImVec2(c.x, c.y + h), ImVec2(c.x - h, c.y + h * 0.4f), col(0.8));
        dl->AddQuadFilled(ImVec2(c.x, c.y - h * 0.1f), ImVec2(c.x + h, c.y - h * 0.7f), ImVec2(c.x + h, c.y + h * 0.4f), ImVec2(c.x, c.y + h), col(0.6));
        dl->AddText(ImVec2(c.x + h * 0.55f, c.y + h * 0.5f), IM_COL32(255, 255, 255, 230), "3D"); (void)t;
    }

void App::EndStroke() {
        if (!stroking) return;
        stroking = false; auto g = stroke.finish();
        if (!g.empty()) { size_t n = g.size(); history.push(std::move(g)); Toast(std::to_string(n) + " blocks changed (Ctrl+Z undoes it)"); }
    }

void App::ToolInteract(double dt) {
        hoverValid = false;
        bool L = Down(VK_LBUTTON), R = Down(VK_RBUTTON);
        if (!L && !R) { if (stroking && toolSel == 9) forestSeed = forestSeed * 1664525u + 1013904223u; EndStroke(); lPrev = rPrev = false; return; }   // (the forest: the next stroke plants differently)
        if (toolSel == 9) { ForestToolClick(dt, L, R); return; }
        if (toolSel == 1) {   // selection box: first click one corner, then the other; right click clears
            if (L && !lPrev && toolValid) {
                I3 h{ toolHit.x, toolHit.y, toolHit.z };
                if (selStage == 1) { selB = h; selStage = 2; sel = Sel::Selection; } else { selA = selB = h; selStage = 1; sel = Sel::Selection; }
            }
            if (R && !rPrev) { selStage = 0; }
            lPrev = L; rPrev = R; return;
        }
        if (toolSel == 2) { ObjectToolClick(L && !lPrev, R && !rPrev); lPrev = L; rPrev = R; return; }
        if (toolSel == 3) { PathToolClick(L && !lPrev, R && !rPrev); lPrev = L; rPrev = R; return; }
        if (toolSel == 4) { BreakToolClick(L, R); lPrev = L; rPrev = R; return; }
        if (toolSel == 5) { FillToolClick(L && !lPrev, R && !rPrev); lPrev = L; rPrev = R; return; }
        if (toolSel == 6) { FlickToolClick(L, R); lPrev = L; rPrev = R; return; }
        if (toolSel == 7) { CableToolClick(L && !lPrev, R && !rPrev); lPrev = L; rPrev = R; return; }
        if (toolSel == 8) { LooseToolClick(L && !lPrev, R && !rPrev); lPrev = L; rPrev = R; return; }
        if (toolSel == 10) { TurnToolClick(L, R, L && !lPrev); lPrev = L; rPrev = R; return; }
        if (toolSel != 0) { lPrev = L; rPrev = R; return; }   // more tools come later
        if (!stroking && ((L && !lPrev) || (R && !rPrev)) && toolValid) {
            stroking = true; strokeOp = L ? brush.op : opposite(brush.op); strokeY = toolHit.y; dabCool = 0; strokeSeed = (uint32_t)GetTickCount();
        }
        lPrev = L; rPrev = R;
        if (!stroking || !toolValid) return;
        if ((dabCool -= dt) > 0) return;
        bool slow = strokeOp == BrushOp::Raise || strokeOp == BrushOp::Lower || strokeOp == BrushOp::Smooth || strokeOp == BrushOp::Roughen;
        dabCool = slow ? 0.15 : 0.1;
        BrushSettings b = brush; b.op = strokeOp;
        I3 c{ toolHit.x, toolHit.y, toolHit.z };
        if (strokeOp == BrushOp::Add) c = { toolHit.x + toolHit.nx, toolHit.y + toolHit.ny, toolHit.z + toolHit.nz };   // grows out of the surface
        stroke.apply(*world, brushEdits(*world, b, c, BrushMaterial(), strokeY, strokeSeed));
    }

std::string App::ToolName() const { return toolSel == 0 ? BrushLabel() : toolSel == 1 ? "Selection box" : toolSel == 2 ? (placing.empty() ? "Objects" : "Objects: placing " + placing) : toolSel == 3 ? "Platform path" : toolSel == 4 ? "Breakable blocks: " + BreakerLabel(breakTool) : toolSel == 5 ? std::string(fillKind == 2 ? "Fill with lava" : "Fill with water") : toolSel == 6 ? std::string("Flicker: ") + lampFlickerName(flickTool.style) : toolSel == 7 ? std::string("Cables") : toolSel == 8 ? std::string("Loose cables") : toolSel == 9 ? "Forest: " + forest.name : toolSel == 10 ? std::string("Contraption") : "(empty tool slot)"; }

std::string App::ToolLabel() const {
        switch (toolSel) {
        case 0: return BrushLabel() + "   (Q: brush options, T: back to blocks)";
        case 1: return selStage == 0 ? "Selection box: click a corner" : selStage == 1 ? "Click the other corner (right click: start over)"
                     : "Ctrl+C copy, Ctrl+V paste, F fill, Del delete";
        case 2: return !placing.empty() ? "Click: put down   R: turn   Alt: off the grid   Right click: stop"
                     : "Click an object   G move, R turn, Del delete";
        case 3: return "Platform path: click an object to pick it, then click where it should go.   Right click: remove the last point";
        case 8: return "Loose cables: click where it hangs from (click a cable to change it, right click one to take it down)   Ctrl: snap";
        case 7: return cableDraft.empty() ? "Cables: click a wall where it starts (click a cable to change it, right click one to take it down)" : "Click where it goes next (more nodes: more clicks)   Right click: hang it   Ctrl: snap";
        case 10: return "Contraption: " + std::to_string(turnPick.size()) + " blocks   Click: add, right click: take out   P: the pivot" + (turnPick.empty() ? "" : "   Enter: make it");
        case 9: return "Forest (" + forest.name + ", size " + std::to_string(forest.radius) + "): click or hold to plant, right click / Shift: take trees away   Q: options";
        default: return "(more tools are coming here)   T: back to blocks";
        }
    }

std::string App::BrushLabel() const {
        return std::string("Terrain brush: ") + shapeInfo(brush.shape).name + ", " + opInfo(brush.op).name + ", size " + std::to_string(brush.radius);
    }

void App::ToolIcon(ImDrawList* dl, int tool, ImVec2 c, float s) {
        if (tool == 10) {   // contraptions: a gear, turning
            float h = s * 0.42f, a0 = (float)animTime * 0.7f; ImU32 cg = IM_COL32(222, 170, 80, 255);
            for (int k = 0; k < 8; k++) { float a = a0 + k * 0.7854f, w = 0.2f; ImVec2 q[4]; const float rr[4] = { 0.6f, 1.f, 1.f, 0.6f }, an[4] = { -w, -w * 0.7f, w * 0.7f, w }; for (int i = 0; i < 4; i++) q[i] = ImVec2(c.x + std::cos(a + an[i]) * h * rr[i], c.y + std::sin(a + an[i]) * h * rr[i]); dl->AddQuadFilled(q[0], q[1], q[2], q[3], cg); }
            dl->AddCircle(c, h * 0.55f, cg, 24, h * 0.34f); dl->AddCircleFilled(c, h * 0.14f, IM_COL32(120, 235, 255, 255), 12);
            return;
        }
        if (tool == 9) {   // the forest: two little trees, a round one and a pine
            float h = s * 0.42f;
            dl->AddRectFilled(ImVec2(c.x - h * 0.55f, c.y + h * 0.05f), ImVec2(c.x - h * 0.35f, c.y + h * 0.9f), IM_COL32(140, 95, 55, 255));
            dl->AddCircleFilled(ImVec2(c.x - h * 0.45f, c.y - h * 0.15f), h * 0.5f, IM_COL32(80, 175, 80, 255), 14);
            dl->AddRectFilled(ImVec2(c.x + h * 0.4f, c.y + h * 0.5f), ImVec2(c.x + h * 0.58f, c.y + h * 0.9f), IM_COL32(140, 95, 55, 255));
            dl->AddTriangleFilled(ImVec2(c.x + h * 0.49f, c.y - h * 0.9f), ImVec2(c.x + h * 0.05f, c.y + h * 0.55f), ImVec2(c.x + h * 0.93f, c.y + h * 0.55f), IM_COL32(50, 135, 75, 255));
            return;
        }
        if (tool == 8) {   // loose cables: one hanging from a pin, sparking at its end
            float h = s * 0.42f, sw = 0.25f * std::sin((float)animTime * 2.6f); ImU32 col = IM_COL32(200, 205, 215, 255);
            ImVec2 a(c.x - h * 0.2f, c.y - h * 0.85f), prev = a, tip = a;
            for (int k = 1; k <= 10; k++) { float t2 = k / 10.f; tip = ImVec2(a.x + sw * h * t2 * t2, a.y + h * 1.45f * t2); dl->AddLine(prev, tip, col, 2.5f); prev = tip; }
            dl->AddCircleFilled(a, 3.5f, IM_COL32(255, 200, 90, 255));
            if (std::fmod((float)animTime, 1.3f) < 0.25f) for (int k = 0; k < 5; k++) { float an = k * 1.25f + (float)animTime * 7; dl->AddLine(tip, ImVec2(tip.x + std::cos(an) * h * 0.35f, tip.y + std::sin(an) * h * 0.35f), IM_COL32(255, 240, 160, 255), 1.5f); }
            return;
        }
        if (tool == 7) {   // cables: one hanging between two pins, swaying a little
            float h = s * 0.42f; ImU32 col = IM_COL32(200, 205, 215, 255), pin = IM_COL32(255, 200, 90, 255); float sw = 0.12f * std::sin((float)animTime * 2.2f);
            ImVec2 a(c.x - h, c.y - h * 0.45f), b(c.x + h, c.y - h * 0.6f); ImVec2 prev = a;
            for (int k = 1; k <= 12; k++) { float t = k / 12.f; ImVec2 p(a.x + (b.x - a.x) * t + sw * h * 4 * t * (1 - t), a.y + (b.y - a.y) * t + h * 1.5f * 4 * t * (1 - t)); dl->AddLine(prev, p, col, 2.5f); prev = p; }
            dl->AddCircleFilled(a, 3.5f, pin); dl->AddCircleFilled(b, 3.5f, pin);
            return;
        }
        if (tool == 6) {   // flicker: a light bulb, its rays broken
            float h = s * 0.42f; bool on = std::fmod(animTime * 3.1, 1.0) < 0.7 || std::fmod(animTime * 7.3, 1.0) < 0.5; ImU32 col = on ? IM_COL32(255, 220, 110, 255) : IM_COL32(150, 120, 70, 255);
            dl->AddCircle(ImVec2(c.x, c.y - h * 0.2f), h * 0.5f, col, 16, 2); dl->AddRectFilled(ImVec2(c.x - h * 0.22f, c.y + h * 0.3f), ImVec2(c.x + h * 0.22f, c.y + h * 0.55f), col, 1.5f);
            if (on) for (int k = 0; k < 5; k++) { float a = -2.6f + k * 0.65f; ImVec2 d(std::cos(a), std::sin(a)); dl->AddLine(ImVec2(c.x + d.x * h * 0.7f, c.y - h * 0.2f + d.y * h * 0.7f), ImVec2(c.x + d.x * h * (k % 2 ? 0.85f : 1.f), c.y - h * 0.2f + d.y * h * (k % 2 ? 0.85f : 1.f)), col, 2); }
            return;
        }
        if (tool == 4) {   // breakable blocks: a cracked block
            float h = s * 0.4f; ImU32 col = IM_COL32(255, 170, 60, 255);
            dl->AddRect(ImVec2(c.x - h, c.y - h), ImVec2(c.x + h, c.y + h), col, 2.0f, 2.0f, 0);
            dl->AddLine(ImVec2(c.x - h * 0.2f, c.y - h), ImVec2(c.x + h * 0.1f, c.y - h * 0.2f), col, 2); dl->AddLine(ImVec2(c.x + h * 0.1f, c.y - h * 0.2f), ImVec2(c.x - h * 0.3f, c.y + h * 0.3f), col, 2);
            dl->AddLine(ImVec2(c.x - h * 0.3f, c.y + h * 0.3f), ImVec2(c.x + h * 0.2f, c.y + h), col, 2); dl->AddLine(ImVec2(c.x + h * 0.1f, c.y - h * 0.2f), ImVec2(c.x + h, c.y + h * 0.1f), col, 2);
            return;
        }
        if (tool == 1) {   // selection box: a dashed square
            float h = s * 0.42f; ImU32 col = IM_COL32(120, 220, 255, 255);
            for (int i = 0; i < 4; i++) { float t0 = -h + i * h * 0.5f + h * 0.06f, t1 = t0 + h * 0.3f;
                dl->AddLine(ImVec2(c.x + t0, c.y - h), ImVec2(c.x + t1, c.y - h), col, 2); dl->AddLine(ImVec2(c.x + t0, c.y + h), ImVec2(c.x + t1, c.y + h), col, 2);
                dl->AddLine(ImVec2(c.x - h, c.y + t0), ImVec2(c.x - h, c.y + t1), col, 2); dl->AddLine(ImVec2(c.x + h, c.y + t0), ImVec2(c.x + h, c.y + t1), col, 2); }
            return;
        }
        if (tool == 2) {   // objects: a little crate
            float h = s * 0.36f; ImVec2 a(c.x - h, c.y - h * 0.6f), b(c.x + h * 0.6f, c.y + h);
            dl->AddRectFilled(a, b, IM_COL32(170, 120, 70, 255), 2.f); dl->AddRect(a, b, IM_COL32(90, 60, 30, 255), 2.f, 2.f, 0);
            dl->AddLine(a, b, IM_COL32(90, 60, 30, 255), 2); dl->AddLine(ImVec2(a.x, b.y), ImVec2(b.x, a.y), IM_COL32(90, 60, 30, 255), 2);
            dl->AddQuadFilled(a, ImVec2(a.x + h * 0.4f, a.y - h * 0.4f), ImVec2(b.x + h * 0.4f, a.y - h * 0.4f), ImVec2(b.x, a.y), IM_COL32(200, 150, 95, 255));
            dl->AddQuadFilled(ImVec2(b.x, a.y), ImVec2(b.x + h * 0.4f, a.y - h * 0.4f), ImVec2(b.x + h * 0.4f, b.y - h * 0.4f), b, IM_COL32(130, 90, 50, 255));
            return;
        }
        if (tool == 3) {   // platform path: a dotted line with a little platform on it
            float h = s * 0.42f; ImU32 col = IM_COL32(120, 255, 220, 255);
            ImVec2 a(c.x - h, c.y + h * 0.6f), b(c.x - h * 0.1f, c.y - h * 0.2f), d(c.x + h, c.y - h * 0.5f);
            for (int k = 0; k < 6; k++) { float t0 = k / 6.f, t1 = (k + 0.5f) / 6.f; ImVec2 p0 = k < 3 ? ImVec2(a.x + (b.x - a.x) * t0 * 2, a.y + (b.y - a.y) * t0 * 2) : ImVec2(b.x + (d.x - b.x) * (t0 * 2 - 1), b.y + (d.y - b.y) * (t0 * 2 - 1));
                ImVec2 p1 = k < 3 ? ImVec2(a.x + (b.x - a.x) * t1 * 2, a.y + (b.y - a.y) * t1 * 2) : ImVec2(b.x + (d.x - b.x) * (t1 * 2 - 1), b.y + (d.y - b.y) * (t1 * 2 - 1)); dl->AddLine(p0, p1, col, 2); }
            dl->AddCircleFilled(a, 3, col); dl->AddCircleFilled(d, 3, col);
            dl->AddRectFilled(ImVec2(b.x - h * 0.45f, b.y - h * 0.2f), ImVec2(b.x + h * 0.45f, b.y + h * 0.05f), IM_COL32(180, 190, 200, 255), 2.f);
            return;
        }
        if (tool == 5) {   // fill with water / lava: a drop over a filled basin
            float h = s * 0.42f; bool lava = fillKind == 2;
            ImU32 liq = lava ? IM_COL32(255, 120, 40, 255) : IM_COL32(70, 160, 255, 255), rim = IM_COL32(170, 175, 185, 255);
            dl->AddRectFilled(ImVec2(c.x - h, c.y + h * 0.25f), ImVec2(c.x + h, c.y + h), liq, 2.f);   // the liquid in the basin
            dl->AddLine(ImVec2(c.x - h, c.y - h * 0.05f), ImVec2(c.x - h, c.y + h), rim, 2); dl->AddLine(ImVec2(c.x + h, c.y - h * 0.05f), ImVec2(c.x + h, c.y + h), rim, 2);
            dl->AddLine(ImVec2(c.x - h, c.y + h), ImVec2(c.x + h, c.y + h), rim, 2);
            ImVec2 d(c.x, c.y - h * 0.25f); float r = h * 0.32f;   // the drop: a round bottom with a point on top
            dl->AddCircleFilled(d, r, liq); dl->AddTriangleFilled(ImVec2(d.x - r * 0.95f, d.y - r * 0.3f), ImVec2(d.x, d.y - r * 2.4f), ImVec2(d.x + r * 0.95f, d.y - r * 0.3f), liq);
            dl->AddCircleFilled(ImVec2(d.x - r * 0.35f, d.y - r * 0.1f), r * 0.22f, IM_COL32(255, 255, 255, 170));
            return;
        }
        if (tool != 0) return;
        float h = s * 0.5f;   // terrain brush: a little mountain with a snowy top
        dl->AddTriangleFilled(ImVec2(c.x - h, c.y + h * 0.7f), ImVec2(c.x - h * 0.15f, c.y - h * 0.75f), ImVec2(c.x + h * 0.55f, c.y + h * 0.7f), IM_COL32(110, 120, 95, 255));
        dl->AddTriangleFilled(ImVec2(c.x - h * 0.1f, c.y + h * 0.7f), ImVec2(c.x + h * 0.45f, c.y - h * 0.25f), ImVec2(c.x + h, c.y + h * 0.7f), IM_COL32(85, 140, 70, 255));
        dl->AddTriangleFilled(ImVec2(c.x - h * 0.4f, c.y - h * 0.25f), ImVec2(c.x - h * 0.15f, c.y - h * 0.75f), ImVec2(c.x + h * 0.1f, c.y - h * 0.25f), IM_COL32(240, 245, 250, 255));
        dl->AddRectFilled(ImVec2(c.x - h, c.y + h * 0.7f), ImVec2(c.x + h, c.y + h * 0.85f), IM_COL32(120, 85, 55, 255));
    }

void App::BrushShapeIcon(ImDrawList* dl, BrushShape sh, ImVec2 c, float s, ImU32 col) {   // the shape's outline, seen from above at an angle
        BrushSettings b; b.shape = sh; b.radius = 3; b.height = 2; float k = s / 9.f;
        auto P = [&](V3 v) { return ImVec2(c.x + (float)(v.x - v.z) * 0.87f * k, c.y + (float)((v.x + v.z) * 0.45 - v.y) * k); };
        for (auto& l : brushOutline(b)) dl->AddLine(P(l.first), P(l.second), col, 1.5f);
    }

ImU32 App::OpColor(BrushOp o) const {
        switch (o) {
        case BrushOp::Add: case BrushOp::Raise: case BrushOp::Fill: return IM_COL32(110, 255, 140, 255);
        case BrushOp::Remove: case BrushOp::Lower: return IM_COL32(255, 110, 100, 255);
        case BrushOp::Paint: case BrushOp::Replace: return IM_COL32(120, 190, 255, 255);
        default: return IM_COL32(255, 220, 110, 255);
        }
    }

void App::BlockPicker(const char* id, BlockId& v, const char* none) {   // a button showing the block; click for a grid of all blocks
        float ui = settings.uiScale, s = 40 * ui;
        ImGui::PushID(id); ImVec2 p;
        if (Tile("pick", p, s)) ImGui::OpenPopup("grid");
        if (v) BlockIcon(ImGui::GetWindowDrawList(), v, ImVec2(p.x + s * 0.5f, p.y + s * 0.5f), s * 0.7f);
        ImGui::SameLine(); { const char* nm = v && reg.has(v) ? reg.get(v).name.c_str() : none; ImVec2 q = ImGui::GetCursorScreenPos(); float r = ImGui::GetCurrentWindow()->WorkRect.Max.x;
          ImGui::Dummy(ImVec2(std::max(1.f, r - q.x), s)); ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), ImVec2(q.x, q.y + (s - ImGui::GetTextLineHeight()) * 0.5f), ImVec2(r, q.y + s), r, nm, nullptr, nullptr); }
        if (ImGui::BeginPopup("grid")) {
            if (ImGui::Selectable(none, v == 0)) v = 0;
            float t = 44 * ui; int n = 0;
            ImGui::BeginChild("g", ImVec2(GridChildWidth(t, 8), (t + ImGui::GetStyle().ItemSpacing.y) * 4 + 12), ImGuiChildFlags_Borders);
            for (BlockId b = 1; b < reg.count(); b++) {
                if (!reg.has(b)) continue; ImGui::PushID((int)b); ImVec2 q;
                if (Tile("t", q, t, typeOf(v) == b)) { v = b; ImGui::CloseCurrentPopup(); }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", reg.get(b).name.c_str());
                BlockIcon(ImGui::GetWindowDrawList(), b, ImVec2(q.x + t * 0.5f, q.y + t * 0.5f), t * 0.7f);
                ImGui::PopID(); if (++n % 8) ImGui::SameLine();
            }
            ImGui::EndChild(); ImGui::EndPopup();
        }
        ImGui::PopID();
    }

void App::BrushBody() {   // the terrain brush's options (Q menu and Inspector)
        float ui = settings.uiScale, s = std::min(58 * ui, Cols(3));
        ImGui::SeparatorText("Shape");
        for (int i = 0; i < (int)BrushShape::COUNT; i++) {
            ImGui::PushID(i); ImGui::BeginGroup(); ImVec2 p;
            if (Tile("sh", p, s, (int)brush.shape == i)) brush.shape = (BrushShape)i;
            BrushShapeIcon(ImGui::GetWindowDrawList(), (BrushShape)i, ImVec2(p.x + s * 0.5f, p.y + s * 0.52f), s, (int)brush.shape == i ? OpColor(brush.op) : IM_COL32(200, 200, 210, 255));
            ImGui::TextUnformatted(shapeInfo((BrushShape)i).name); ImGui::EndGroup();
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", shapeInfo((BrushShape)i).help);
            ImGui::PopID();
            if (i % 3 != 2 && i + 1 < (int)BrushShape::COUNT) ImGui::SameLine();
        }
        ImGui::SeparatorText("What it does");
        float bw = Cols(3);
        for (int i = 0; i < (int)BrushOp::COUNT; i++) {
            bool on = (int)brush.op == i;
            if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
            if (ImGui::Button(opInfo((BrushOp)i).name, ImVec2(bw, 0))) brush.op = (BrushOp)i;
            if (on) ImGui::PopStyleColor();
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", opInfo((BrushOp)i).help);
            if (i % 3 != 2 && i + 1 < (int)BrushOp::COUNT) ImGui::SameLine();
        }
        Hint("%s", opInfo(brush.op).help);
        ImGui::SeparatorText("Settings");
        BrushOp o = brush.op;
        Prop("Size"); ImGui::SliderInt("##Size", &brush.radius, 0, 32, brush.radius ? "%d blocks" : "1 block");
        if (brush.shape == BrushShape::Cylinder || brush.shape == BrushShape::Cube) { Prop("Height"); ImGui::SliderInt("##Height", &brush.height, 0, 32, "%d up and down"); }
        if (o == BrushOp::Smooth || o == BrushOp::Raise || o == BrushOp::Lower || o == BrushOp::Roughen) { Prop("Strength"); ImGui::SliderFloat("##Strength", &brush.strength, 0, 1, "%.2f"); }
        if (o == BrushOp::Paint) { Prop("Paint depth"); ImGui::SliderInt("##Paint depth", &brush.paintDepth, 1, 8, "%d blocks"); }
        if (o == BrushOp::Roughen) { Prop("Lump size"); ImGui::SliderFloat("##Lump size", &brush.noiseScale, 0.05f, 1, "%.2f"); }
        if (o == BrushOp::Remove || o == BrushOp::Smooth) { Prop("Water and lava too"); ImGui::Checkbox("##liq", &brush.liquidsToo); }
        if (o == BrushOp::Add || o == BrushOp::Paint || o == BrushOp::Replace || o == BrushOp::Flatten || o == BrushOp::Fill || o == BrushOp::Roughen) {
            Prop("Material"); BlockPicker("mat", brushMat, "The block in my hand");
        }
        if (o == BrushOp::Replace) {
            Prop("Only replace"); BlockPicker("from", brush.replaceFrom, "Anything");
            if (toolValid && FlowButton("The block I am looking at", true)) brush.replaceFrom = typeOf(world->get(toolHit.x, toolHit.y, toolHit.z));
        }
        ImGui::Spacing();
        Hint("Left click: %s. Right click: %s. Hold the button to keep going. Shift + wheel or + / - : size. Ctrl+Z undoes a whole stroke.",
            opInfo(brush.op).name, opInfo(opposite(brush.op)).name);
    }

void App::BrushMenu() {
        float W = 440 * settings.uiScale; Center(ImVec2(W, 0)); ImGui::SetNextWindowSizeConstraints(ImVec2(W, 0), ImVec2(W, FLT_MAX));
        ImGui::Begin(toolSel == 9 ? "Forest###brushmenu" : "Terrain brush###brushmenu", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize);
        if (toolSel == 9) ForestBody(); else BrushBody();
        if (ImGui::Button("Done (Q)", ImVec2(-1, 0))) { brushMenu = false; Capture(true); }
        ImGui::End();
    }

void App::SetBuildMode(BuildMode m) {
        if (m == bmode) return;
        bmode = m; bStage = 0; bGhost.clear(); bKey.clear();
        Toast(m == BuildMode::Normal ? std::string("Build mode: Normal (one block)") : std::string("Build mode: ") + buildModeName(m) + "   (right click: build, left click: break, Esc: cancel)");
    }

bool App::RayLine(V3 e, V3 d, V3 p0, V3 dir, double& u, double& dist) {
        V3 w0 = p0 - e; double b = dot(dir, d), dd = dot(dir, w0), ee = dot(d, w0), den = 1 - b * b;
        if (den < 1e-6) return false;
        u = (b * ee - dd) / den; double s = (ee - b * dd) / den; if (s < 0) return false;
        V3 q = p0 + dir * u, r = e + d * s; dist = length(q - r); return true;
    }

void App::UpdateBuildPoints() {
        V3 e = player.eye(), d = player.forward();
        if (bStage == 1) {
            if (bmode == BuildMode::Line) {   // the axis line through the start nearest to where you look
                V3 c{ bA.x + 0.5, bA.y + 0.5, bA.z + 0.5 }; double best = 1e30; I3 nb = bB;
                const V3 ax[3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
                for (int k = 0; k < 3; k++) { double u, dist; if (!RayLine(e, d, c, ax[k], u, dist) || dist >= best) continue; best = dist; int n = (int)std::lround(std::clamp(u, -255.0, 255.0)); nb = { bA.x + (k == 0 ? n : 0), bA.y + (k == 1 ? n : 0), bA.z + (k == 2 ? n : 0) }; }
                bB = nb;
            } else {   // on the start's level
                double py = bA.y + 0.5; if (std::fabs(d.y) < 1e-4) return;
                double t = (py - e.y) / d.y; if (t < 0 || t > 400) return;
                V3 p = e + d * t; bB = { std::clamp(ifloor(p.x), bA.x - 255, bA.x + 255), bA.y, std::clamp(ifloor(p.z), bA.z - 255, bA.z + 255) };
            }
        } else if (bStage == 2) {   // the height: along the line straight up from the corner
            I3 s = buildSnap(bmode, bA, bB); double u, dist;
            if (RayLine(e, d, { s.x + 0.5, bA.y + 0.5, s.z + 0.5 }, { 0, 1, 0 }, u, dist)) bH = std::clamp(bA.y + (int)std::lround(u), bA.y - 255, bA.y + 255);
        }
    }

BlockId App::BuildValue() const {   // the held block, turned as at the start (a slope: up the ramp)
        if (bmode != BuildMode::Slope || manualRot || !reg.has(bBlock)) return bBlock;
        I3 s = buildSnap(bmode, bA, bB); bool up = bH >= bA.y; int face;
        if (std::abs(s.x - bA.x) >= std::abs(s.z - bA.z)) face = ((s.x > bA.x) == up) ? F_PX : F_NX; else face = ((s.z > bA.z) == up) ? F_PZ : F_NZ;
        int shape = resolveShape(bBlock, reg.get(bBlock));
        return makeBlock(typeOf(bBlock), shapeOf(bBlock), Shapes::placeRot(Shapes::get().info(shape).place, F_PY, face, false));
    }

bool App::BuildCellOk(I3 p, BlockId v) const {   // can this cell take the block (or be broken)?
        if (!world->loaded(p.x, p.y, p.z)) return false;
        BlockId there = world->get(p.x, p.y, p.z);
        if (bBreak) return there != AIR;
        if (there == v) return false;
        if (!bReplace && there != AIR && !reg.get(there).liquid) return false;
        if (reg.get(v).solid) {   // never inside yourself
            const Player& q = player;
            if (p.x + 1 > q.feet.x - q.halfW && p.x < q.feet.x + q.halfW && p.z + 1 > q.feet.z - q.halfW && p.z < q.feet.z + q.halfW && p.y + 1 > q.feet.y && p.y < q.feet.y + q.height) return false;
        }
        return true;
    }

void App::UpdateBuildPreview() {
        BlockId v = BuildValue();
        std::string key = std::to_string((int)bmode) + "," + std::to_string(bFill[(int)bmode]) + "," + (bCentre ? "c" : "-") + (bReplace ? "r" : "-") + (bBreak ? "b" : "-") + "," + std::to_string(bStage)
            + "," + std::to_string(bA.x) + "," + std::to_string(bA.y) + "," + std::to_string(bA.z) + "," + std::to_string(bB.x) + "," + std::to_string(bB.y) + "," + std::to_string(bB.z) + "," + std::to_string(bH) + "," + std::to_string(v);
        if (key == bKey) return;
        bKey = key;
        int h = bStage >= 2 ? bH : bA.y;
        std::vector<I3> all = buildShape(bmode, bFill[(int)bmode], bCentre, bA, bB, h, 50000, &bCapped);
        bCells.clear(); bCells.reserve(all.size());
        for (const I3& p : all) if (BuildCellOk(p, v)) bCells.push_back(p);
        // the see-through preview: the shape's blocks meshed chunk by chunk (faces between them hidden)
        bGhost.clear();
        std::unordered_map<I3, MeshInput, I3Hash> per; std::unordered_set<I3, I3Hash> real;
        for (const I3& p : bCells) {
            BlockId val = bBreak ? world->get(p.x, p.y, p.z) : v; I3 c = chunkOf(p.x, p.y, p.z); real.insert(c);
            for (int dy = -1; dy <= 1; dy++) for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
                I3 cc{ c.x + dx, c.y + dy, c.z + dz }; int lx = p.x - cc.x * CS, ly = p.y - cc.y * CS, lz = p.z - cc.z * CS;
                if (lx < -1 || lx > CS || ly < -1 || ly > CS || lz < -1 || lz > CS) continue;
                MeshInput& in = per[cc]; if (in.blocks.empty()) { in.pos = cc; in.blocks.assign(PAD * PAD * PAD, AIR); }
                in.blocks[padIdx(lx, ly, lz)] = val;
            }
        }
        for (auto& kv : per) {
            if (!real.count(kv.first)) continue;
            ChunkMesh cm; buildMesh(reg, kv.second, cm);
            MeshData all2 = cm.opaque; uint32_t base = (uint32_t)all2.v.size();
            all2.v.insert(all2.v.end(), cm.cutout.v.begin(), cm.cutout.v.end()); for (uint32_t i : cm.cutout.i) all2.i.push_back(base + i);
            base = (uint32_t)all2.v.size(); all2.v.insert(all2.v.end(), cm.water.v.begin(), cm.water.v.end()); for (uint32_t i : cm.water.i) all2.i.push_back(base + i);
            if (all2.i.empty()) continue;
            GhostChunk g; g.c = kv.first; Upload(all2, g.vb, g.ib, g.n); bGhost.push_back(std::move(g));
        }
    }

void App::CommitBuild() {
        UpdateBuildPreview();
        BlockId v = BuildValue(); std::vector<Edit> ed; ed.reserve(bCells.size());
        for (const I3& p : bCells) {
            if (!BuildCellOk(p, v)) continue;
            BlockId was = world->get(p.x, p.y, p.z), now = bBreak ? AIR : v;
            world->set(p.x, p.y, p.z, now); ed.push_back({ p.x, p.y, p.z, was, now });
        }
        size_t n = ed.size();
        if (n) history.push(std::move(ed));
        Toast(n ? std::to_string(n) + (bBreak ? " blocks broken" : " blocks placed") + (bCapped ? " (stopped at 50000)" : "") + "   (Ctrl+Z undoes it)" : std::string("Nothing to change there"));
        bStage = 0; bGhost.clear(); bKey.clear(); bCells.clear();
    }

void App::BuildModeInteract(bool L, bool R) {
        bool lE = L && !lPrev, rE = R && !rPrev;
        if (bStage == 0) {
            if (rE && targetValid) { bBreak = false; bA = { tx, ty, tz }; bBlock = targetValue; }
            else if (lE && hoverValid) { bBreak = true; bA = { hover.x, hover.y, hover.z }; bBlock = hotbar[hotSel]; }
            else return;
            bB = bA; bH = bA.y; bStage = 1; bKey.clear(); UpdateBuildPreview(); return;
        }
        bool go = bBreak ? lE : rE, other = bBreak ? rE : lE;
        if (other) { bStage = 0; bGhost.clear(); Toast("Shape cancelled"); return; }
        UpdateBuildPoints(); UpdateBuildPreview();
        if (!go) return;
        if (bStage == 1 && buildSteps(bmode) >= 3) { bStage = 2; bH = bA.y; bKey.clear(); UpdateBuildPreview(); return; }
        CommitBuild();
    }

void App::UpdateRadial() {
        bool want = !playMode && !toolMode && Playing() && world && Down(VK_TAB) && GetForegroundWindow() == hwnd && !ImGui::GetIO().WantTextInput;
        if (want && !radialOpen) { radialOpen = true; radialCur = ImVec2(0, 0); radialClickPrev = Down(VK_LBUTTON); if (bStage > 0) { bStage = 0; bGhost.clear(); Toast("Shape cancelled"); } }
        if (!radialOpen) return;
        float ui = settings.uiScale, maxR = 200 * ui;
        radialCur.x += (float)mouseDX * 0.8f; radialCur.y += (float)mouseDY * 0.8f; mouseDX = mouseDY = 0;
        float l = std::sqrt(radialCur.x * radialCur.x + radialCur.y * radialCur.y); if (l > maxR) { radialCur.x *= maxR / l; radialCur.y *= maxR / l; l = maxR; }
        radialHover = -1; radialOpt = -1;
        if (l >= 80 * ui) { float a = std::atan2(radialCur.x, -radialCur.y); if (a < 0) a += 6.2831853f; radialHover = (int)std::floor(a / (6.2831853f / RADIAL_N) + 0.5f) % RADIAL_N; }
        else for (int i = 0; i < 3; i++) { ImVec2 c = RadialOptPos(i); float dx = radialCur.x - c.x, dy = radialCur.y - c.y; if (dx * dx + dy * dy < 24 * ui * 24 * ui) radialOpt = i; }
        bool click = Down(VK_LBUTTON); bool clicked = click && !radialClickPrev; radialClickPrev = click;
        if (clicked) {
            if (radialHover >= 0) SetBuildMode((BuildMode)radialHover);
            else if (radialOpt == 0) { std::vector<int> f = buildFills(bmode); if (!f.empty()) { int& cur = bFill[(int)bmode]; size_t i = 0; while (i < f.size() && f[i] != cur) i++; cur = f[(i + 1) % f.size()]; Toast(std::string("Fill: ") + buildFillName(bmode, cur)); } }
            else if (radialOpt == 1 && buildHasCentre(bmode)) { bCentre = !bCentre; Toast(bCentre ? "Start from the middle" : "Start from a corner"); }
            else if (radialOpt == 2) { bReplace = !bReplace; Toast(bReplace ? "Replace: builds over blocks that are there" : "Replace off: only fills air (and water)"); }
        }
        if (!want) {   // Tab let go: the mode under the pointer
            if (radialHover >= 0) SetBuildMode((BuildMode)radialHover);
            radialOpen = false; lPrev = Down(VK_LBUTTON); rPrev = Down(VK_RBUTTON);
        }
    }

void App::DrawModeIcon(ImDrawList* dl, BuildMode m, ImVec2 c, float s, ImU32 col) {
        float h = s * 0.5f, t = std::max(1.5f, s * 0.07f);
        auto P = [&](float x, float y) { return ImVec2(c.x + x * h, c.y + y * h); };
        switch (m) {
        case BuildMode::Normal: dl->AddRect(P(-0.4f, -0.4f), P(0.4f, 0.4f), col, 0, t, 0); break;
        case BuildMode::Line: for (int i = 0; i < 4; i++) dl->AddRectFilled(P(-0.95f + i * 0.5f, -0.2f), P(-0.6f + i * 0.5f, 0.2f), col); break;
        case BuildMode::DiagLine: for (int i = 0; i < 4; i++) dl->AddRectFilled(P(-0.95f + i * 0.5f, 0.6f - i * 0.45f), P(-0.6f + i * 0.5f, 0.95f - i * 0.45f), col); break;
        case BuildMode::Wall: dl->AddRect(P(-0.9f, -0.7f), P(0.9f, 0.7f), col, 0, t, 0); dl->AddLine(P(-0.9f, 0), P(0.9f, 0), col, t * 0.6f); dl->AddLine(P(-0.3f, -0.7f), P(-0.3f, 0), col, t * 0.6f); dl->AddLine(P(0.3f, 0), P(0.3f, 0.7f), col, t * 0.6f); break;
        case BuildMode::Floor: dl->AddQuad(P(-0.5f, -0.45f), P(0.95f, -0.45f), P(0.5f, 0.45f), P(-0.95f, 0.45f), col, t); break;
        case BuildMode::Cube: dl->AddRect(P(-0.8f, -0.4f), P(0.4f, 0.8f), col, 0, t, 0); dl->AddLine(P(-0.8f, -0.4f), P(-0.4f, -0.8f), col, t); dl->AddLine(P(0.4f, -0.4f), P(0.8f, -0.8f), col, t); dl->AddLine(P(0.4f, 0.8f), P(0.8f, 0.4f), col, t); dl->AddLine(P(-0.4f, -0.8f), P(0.8f, -0.8f), col, t); dl->AddLine(P(0.8f, -0.8f), P(0.8f, 0.4f), col, t); break;
        case BuildMode::DiagWall: dl->AddQuad(P(-0.9f, -0.2f), P(0.9f, -0.85f), P(0.9f, 0.3f), P(-0.9f, 0.9f), col, t); break;
        case BuildMode::Slope: dl->AddTriangle(P(-0.9f, 0.7f), P(0.9f, 0.7f), P(0.9f, -0.7f), col, t); break;
        case BuildMode::Circle: dl->AddCircle(c, h * 0.8f, col, 0, t); break;
        case BuildMode::Cylinder: dl->AddEllipse(P(0, -0.6f), ImVec2(h * 0.7f, h * 0.25f), col, 0, 0, t); dl->AddLine(P(-0.7f, -0.6f), P(-0.7f, 0.6f), col, t); dl->AddLine(P(0.7f, -0.6f), P(0.7f, 0.6f), col, t); dl->PathArcTo(P(0, 0.6f), h * 0.7f, 0, 3.14159f); dl->PathStroke(col, 0, t); break;
        case BuildMode::Sphere: dl->AddCircle(c, h * 0.8f, col, 0, t); dl->AddEllipse(c, ImVec2(h * 0.8f, h * 0.28f), col, 0, 0, t * 0.6f); break;
        case BuildMode::Pyramid: dl->AddTriangle(P(0, -0.85f), P(-0.9f, 0.7f), P(0.9f, 0.7f), col, t); dl->AddLine(P(0, -0.85f), P(0.15f, 0.7f), col, t * 0.6f); break;
        case BuildMode::Cone: dl->AddLine(P(0, -0.85f), P(-0.8f, 0.55f), col, t); dl->AddLine(P(0, -0.85f), P(0.8f, 0.55f), col, t); dl->AddEllipse(P(0, 0.55f), ImVec2(h * 0.8f, h * 0.25f), col, 0, 0, t); break;
        case BuildMode::Dome: dl->PathArcTo(P(0, 0.5f), h * 0.85f, 3.14159f, 6.28318f); dl->PathStroke(col, 0, t); dl->AddLine(P(-0.85f, 0.5f), P(0.85f, 0.5f), col, t); break;
        default: break;
        }
    }

void App::DrawBuildHud(ImDrawList* dl, ImVec2 m, ImVec2 hotbarPos, float s) {
        float ui = settings.uiScale;
        if (!toolMode) {   // which mode, next to the hotbar
            ImVec2 a(hotbarPos.x - s - 14, hotbarPos.y), b(a.x + s, a.y + s);
            bool on = bmode != BuildMode::Normal;
            dl->AddRectFilled(ImVec2(a.x - 3, a.y - 3), ImVec2(b.x + 3, b.y + 3), on ? IM_COL32(20, 50, 70, 190) : IM_COL32(0, 0, 0, 120), 4);
            DrawModeIcon(dl, bmode, ImVec2(a.x + s * 0.5f, a.y + s * 0.5f), s * 0.62f, on ? IM_COL32(120, 220, 255, 255) : IM_COL32(200, 200, 200, 160));
            const char* t = "Tab"; ImVec2 ts = ImGui::CalcTextSize(t); dl->AddText(ImVec2(a.x + (s - ts.x) * 0.5f, a.y - ts.y - 4), IM_COL32(220, 220, 220, 170), t);
        }
        if (bStage > 0 && !bCells.empty()) {   // the shape's box and its size
            I3 lo = bCells[0], hi = bCells[0];
            for (const I3& p : bCells) { lo.x = std::min(lo.x, p.x); lo.y = std::min(lo.y, p.y); lo.z = std::min(lo.z, p.z); hi.x = std::max(hi.x, p.x); hi.y = std::max(hi.y, p.y); hi.z = std::max(hi.z, p.z); }
            V3 c[8]; for (int i = 0; i < 8; i++) c[i] = { (double)((i & 1) ? hi.x + 1 : lo.x), (double)((i & 2) ? hi.y + 1 : lo.y), (double)((i & 4) ? hi.z + 1 : lo.z) };
            const int e[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
            ImU32 bc = bBreak ? IM_COL32(255, 90, 70, 200) : IM_COL32(120, 220, 255, 200);
            for (auto& k : e) Line3D(dl, c[k[0]], c[k[1]], bc);
        }
        if (bStage > 0) {
            I3 sz = buildBoxSize(bCells);
            std::string l1 = std::string(buildModeName(bmode)) + (buildFills(bmode).empty() ? "" : std::string(" - ") + buildFillName(bmode, bFill[(int)bmode])) + (bBreak ? "  (breaking)" : "");
            char b2[128]; snprintf(b2, sizeof b2, "%d x %d x %d = %zu blocks%s", sz.x, sz.y, sz.z, bCells.size(), bCapped ? " (limit)" : "");
            const char* l3 = bStage == 1 ? (buildSteps(bmode) >= 3 ? (bBreak ? "left click: the corner" : "right click: the corner") : (bBreak ? "left click: break it" : "right click: build it")) : (bBreak ? "look up / down, left click: the height" : "look up / down, right click: the height");
            ImVec2 p(m.x + 22 * ui, m.y + 16 * ui); float lh = ImGui::GetTextLineHeight();
            ImVec2 w1 = ImGui::CalcTextSize(l1.c_str()), w2 = ImGui::CalcTextSize(b2), w3 = ImGui::CalcTextSize(l3); float w = std::max({ w1.x, w2.x, w3.x });
            dl->AddRectFilled(ImVec2(p.x - 6, p.y - 4), ImVec2(p.x + w + 6, p.y + lh * 3 + 8), IM_COL32(0, 0, 0, 150), 4);
            dl->AddText(p, IM_COL32(150, 225, 255, 255), l1.c_str()); dl->AddText(ImVec2(p.x, p.y + lh + 2), IM_COL32(255, 255, 255, 240), b2); dl->AddText(ImVec2(p.x, p.y + 2 * lh + 4), IM_COL32(200, 200, 200, 200), l3);
        }
        if (!radialOpen) return;
        // the radial menu
        float r0 = 80 * ui, r1 = 190 * ui, slice = 6.2831853f / RADIAL_N;
        dl->AddCircleFilled(m, r1 + 6 * ui, IM_COL32(8, 14, 22, 170), 96);
        for (int i = 0; i < RADIAL_N; i++) {
            float a0 = -1.5707963f + (i - 0.5f) * slice + 0.012f, a1 = a0 + slice - 0.024f;
            bool hov = i == radialHover, cur = i == (int)bmode;
            dl->PathArcTo(m, r1, a0, a1, 10); dl->PathArcTo(m, r0, a1, a0, 6);
            dl->PathFillConvex(hov ? IM_COL32(60, 150, 210, 230) : cur ? IM_COL32(30, 80, 115, 220) : IM_COL32(25, 35, 48, 210));
            float am = -1.5707963f + i * slice, rm = (r0 + r1) * 0.5f;
            ImVec2 ic(m.x + std::cos(am) * rm, m.y + std::sin(am) * rm - 7 * ui);
            DrawModeIcon(dl, (BuildMode)i, ic, 34 * ui, hov || cur ? IM_COL32(255, 255, 255, 255) : IM_COL32(170, 200, 225, 230));
            const char* nm = buildModeName((BuildMode)i); ImVec2 ts = ImGui::CalcTextSize(nm); float k = std::min(1.f, 60 * ui / std::max(1.f, ts.x));
            dl->AddText(ImGui::GetFont(), ImGui::GetFontSize() * k, ImVec2(ic.x - ts.x * k * 0.5f, ic.y + 19 * ui), hov ? IM_COL32(255, 255, 255, 255) : IM_COL32(190, 210, 230, 220), nm);
        }
        // the options in the middle (for the chosen mode)
        dl->AddCircleFilled(m, r0 - 6 * ui, IM_COL32(14, 22, 32, 235), 48);
        std::vector<int> fills = buildFills(bmode);
        const char* lab[3] = { fills.empty() ? "-" : buildFillName(bmode, bFill[(int)bmode]), bCentre ? "Middle" : "Corner", bReplace ? "Replace" : "Air only" };
        bool can[3] = { !fills.empty(), buildHasCentre(bmode), true };
        for (int i = 0; i < 3; i++) {
            ImVec2 c(m.x + RadialOptPos(i).x, m.y + RadialOptPos(i).y);
            dl->AddCircleFilled(c, 24 * ui, !can[i] ? IM_COL32(30, 34, 40, 200) : radialOpt == i ? IM_COL32(70, 160, 220, 240) : IM_COL32(40, 60, 80, 230), 32);
            float k = 0.78f; ImVec2 ts = ImGui::CalcTextSize(lab[i]); k = std::min(k, 44 * ui / std::max(1.f, ts.x));
            dl->AddText(ImGui::GetFont(), ImGui::GetFontSize() * k, ImVec2(c.x - ts.x * k * 0.5f, c.y - ts.y * k * 0.5f), can[i] ? IM_COL32(255, 255, 255, 240) : IM_COL32(120, 120, 120, 200), lab[i]);
        }
        { const char* t = radialHover >= 0 ? buildModeName((BuildMode)radialHover) : "click: pick / change"; ImVec2 ts = ImGui::CalcTextSize(t); dl->AddText(ImVec2(m.x - ts.x * 0.5f, m.y + r1 + 12 * ui), IM_COL32(255, 255, 255, 230), t); }
        dl->AddCircleFilled(ImVec2(m.x + radialCur.x, m.y + radialCur.y), 5 * ui, IM_COL32(255, 255, 255, 255)); dl->AddCircle(ImVec2(m.x + radialCur.x, m.y + radialCur.y), 7 * ui, IM_COL32(0, 0, 0, 200), 0, 1.5f);
    }

void App::Interact(double dt) {
        bool shaping = bmode != BuildMode::Normal;
        hoverValid = world->raycast(player.eye(), player.forward(), shaping ? 48.0 : 6.0, hover);   // build modes reach further
        bool L = Down(VK_LBUTTON), R = Down(VK_RBUTTON), M = Down(VK_MBUTTON);
        breakCool -= dt; placeCool -= dt;
        if (radialOpen) { UpdateTarget(); lPrev = L; rPrev = R; mPrev = M; return; }
        if (shaping) { UpdateTarget(); BuildModeInteract(L, R); L = R = false; }   // (the middle click still picks blocks)
        if (L && (!lPrev || breakCool <= 0) && hoverValid) {
            BlockId was = world->get(hover.x, hover.y, hover.z);
            world->set(hover.x, hover.y, hover.z, AIR); history.push({ { hover.x, hover.y, hover.z, was, AIR } }); breakCool = 0.25;
        }
        UpdateTarget();
        if (R && (!rPrev || placeCool <= 0) && targetValid) {
            world->set(tx, ty, tz, targetValue); history.push({ { tx, ty, tz, AIR, targetValue } });
            placeCool = 0.25;
        }
        if (M && !mPrev && hoverValid && reg.has(world->get(hover.x, hover.y, hover.z))) {
            // pick the block and its shape; with Ctrl also its rotation (like "copy shape and rotation")
            BlockId v = world->get(hover.x, hover.y, hover.z), want = makeBlock(typeOf(v), shapeOf(v)); int found = -1;
            for (int i = 0; i < 9; i++) if (hotbar[i] == want) found = i;
            if (found >= 0) hotSel = found; else hotbar[hotSel] = want;
            if (Down(VK_CONTROL)) { manualRot = true; manRot = rotOf(v); Toast("Copied shape and rotation (G: automatic again)"); }
        }
        if (!L) breakCool = 0;
        if (!R) placeCool = 0;
        if (shaping) { L = Down(VK_LBUTTON); R = Down(VK_RBUTTON); }
        lPrev = L; rPrev = R; mPrev = M;
    }

void App::UpdateTarget() {
        targetValid = false;
        BlockId held = hotbar[hotSel];
        if (!hoverValid || !reg.has(held)) return;
        int x = hover.x + hover.nx, y = hover.y + hover.ny, z = hover.z + hover.nz;
        if (!world->loaded(x, y, z)) return;
        { BlockId there = world->get(x, y, z); if (there != AIR && !reg.get(there).liquid) return; }   // you can build into water and lava
        const BlockDef& bd = reg.get(held); int shape = resolveShape(held, bd);
        int n = hover.nx > 0 ? F_PX : hover.nx < 0 ? F_NX : hover.ny > 0 ? F_PY : hover.ny < 0 ? F_NY : hover.nz > 0 ? F_PZ : F_NZ;
        int r = manualRot ? manRot : Shapes::placeRot(Shapes::get().info(shape).place, n, LookFace(), hover.py - hover.y > 0.5);
        BlockId v = makeBlock(typeOf(held), shapeOf(held), r);
        if (bd.solid) {   // never place a block inside yourself
            const Player& p = player;
            for (const SBox& b : Shapes::get().variant(shape, r).boxes)
                if (x + b.hi[0] > p.feet.x - p.halfW && x + b.lo[0] < p.feet.x + p.halfW && z + b.hi[2] > p.feet.z - p.halfW && z + b.lo[2] < p.feet.z + p.halfW && y + b.hi[1] > p.feet.y && y + b.lo[1] < p.feet.y + p.height) return;
        }
        targetValid = true; tx = x; ty = y; tz = z; targetValue = v;
    }

void App::ScheduleMeshing(I3 pc) {
        for (auto it = farDirty.begin(); it != farDirty.end();) { if (!world->chunk(*it)) it = farDirty.erase(it); else if (!FarChunk(*it, pc)) { world->dirty.insert(*it); it = farDirty.erase(it); } else ++it; }   // (near now: it needs a real mesh)
        if (world->dirty.empty()) return;
        {   // far off: no mesh; what was changed there goes into the far copies at once (shot to pieces at any distance)
            std::vector<I3> far1; for (const I3& c : world->dirty) if (FarChunk(c, pc)) far1.push_back(c); const auto tf = std::chrono::steady_clock::now();
            for (const I3& c : far1) { const Chunk* ch = world->chunk(c); if (ch && lodK && (ch->modified || ch->version)) { if (std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tf).count() > (loadingOn ? 30 : 1.5)) continue; LodSetSummary(c, lodSummarize(reg, *ch)); } world->dirty.erase(c); if (ch && !chunkMeshed.count(c)) farDirty.insert(c); }
            if (world->dirty.empty()) return;
        }
        std::vector<std::pair<int, I3>> todo; todo.reserve(world->dirty.size());
        for (auto& c : world->dirty) { int dx = c.x - pc.x, dy = c.y - pc.y, dz = c.z - pc.z; todo.push_back({ dx * dx + dy * dy + dz * dz, c }); }
        std::sort(todo.begin(), todo.end(), [](auto& a, auto& b) { return a.first < b.first; });
        int budget = 160; auto t0 = std::chrono::steady_clock::now(); double lim = loadingOn ? 30.0 : BgLimit(1.5);   // (copying a chunk and its sides out costs: by the clock too - it was up to 11 ms)
        for (auto& t : todo) {
            if (budget-- <= 0) break;
            if ((budget & 7) == 0 && std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() > lim) break;
            world->dirty.erase(t.second);
            MeshInput in; if (!gatherInput(*world, t.second, in)) continue;
            in.seq = ++seqCounter; latestSeq[t.second] = in.seq; workers->submit(std::move(in));
        }
        BgSpent(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    }

double App::BgLimit(double own) const { return std::max(0.25, std::min(own, bgLeft)); }   // (each job: its own limit, or what is left of the frame's share - a little at least, so all move on)

void App::UploadInto(ComPtr<ID3D11Buffer>& b, UINT bind, const void* data, UINT bytes) {   // (a chunk built again: into its old buffer when it fits - no new buffer each time)
        if (b) {
            D3D11_BUFFER_DESC od; b->GetDesc(&od);
            if (od.Usage == D3D11_USAGE_DEFAULT && od.BindFlags == bind && od.ByteWidth >= bytes && od.ByteWidth <= bytes * 4 + 65536) {
                D3D11_BOX box{ 0, 0, 0, bytes, 1, 1 }; ctx->UpdateSubresource(b.Get(), 0, &box, data, 0, 0); return;
            }
        }
        b.Reset();
        D3D11_BUFFER_DESC d{}; d.Usage = D3D11_USAGE_DEFAULT; d.ByteWidth = ((bytes + bytes / 4) + 255) & ~255u; d.BindFlags = bind;   // (a quarter more: room to grow)
        HR(dev->CreateBuffer(&d, nullptr, &b));
        D3D11_BOX box{ 0, 0, 0, bytes, 1, 1 }; ctx->UpdateSubresource(b.Get(), 0, &box, data, 0, 0);
    }

void App::Upload(const MeshData& m, ComPtr<ID3D11Buffer>& vb, ComPtr<ID3D11Buffer>& ib, UINT& n) {
        n = (UINT)m.i.size(); if (!n) { vb.Reset(); ib.Reset(); return; }
        UploadInto(vb, D3D11_BIND_VERTEX_BUFFER, m.v.data(), (UINT)(m.v.size() * sizeof(Vtx)));
        UploadInto(ib, D3D11_BIND_INDEX_BUFFER, m.i.data(), (UINT)(m.i.size() * 4));
    }

void App::UploadBlocks(const MeshData& m, const FaceSort& s, ComPtr<ID3D11Buffer>& vb, ComPtr<ID3D11Buffer>& ib, UINT& n, DXGI_FORMAT& ix) {
        n = s.on ? s.all() : (UINT)m.i.size(); ix = DXGI_FORMAT_R32_UINT; if (!n) { vb.Reset(); ib.Reset(); return; }   // (sorted: the list goes on after n - the sides again, in another order)
        UploadInto(vb, D3D11_BIND_VERTEX_BUFFER, m.v.data(), (UINT)(m.v.size() * sizeof(Vtx)));
        if (!shortIndex || m.v.size() > 0xFFFF) { UploadInto(ib, D3D11_BIND_INDEX_BUFFER, m.i.data(), (UINT)(m.i.size() * 4)); return; }
        static std::vector<uint16_t> half; half.resize(m.i.size()); for (size_t k = 0; k < half.size(); k++) half[k] = (uint16_t)m.i[k];
        ix = DXGI_FORMAT_R16_UINT; UploadInto(ib, D3D11_BIND_INDEX_BUFFER, half.data(), (UINT)(half.size() * 2));
    }

void App::CollectMeshes() {
        { std::vector<ChunkMesh> got; workers->collect(got); for (auto& m : got) meshWait.push_back(std::move(m)); }
        auto t0 = std::chrono::steady_clock::now(); double lim = loadingOn ? 40.0 : BgLimit(2.0);   // (a lot finished at once: the rest next frame - it was up to 7 ms)
        while (!meshWait.empty()) {
            if (std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() > lim) break;
            ChunkMesh m = std::move(meshWait.front()); meshWait.pop_front();
            auto it = latestSeq.find(m.pos);
            if (it == latestSeq.end() || it->second != m.seq || !world->chunk(m.pos)) continue;   // outdated or unloaded meanwhile
            meshUpFrame++;
            if (m.see == SEE_ALL) chunkSee.erase(m.pos); else chunkSee[m.pos] = m.see;   // cave culling: its sides joined by air
            if (chunkMeshed.insert(m.pos).second) lodSelGen++;
            if (lodK) if (const Chunk* ch = world->chunk(m.pos)) LodSetSummary(m.pos, lodSummarize(reg, *ch));   // (changed blocks: the far copies again)
            const uint32_t ver = world->chunk(m.pos)->version;
            if (m.opaque.empty() && m.cutout.empty() && m.water.empty()) { auto e = gpu.find(m.pos); if (e != gpu.end()) { InstFree(e->second.inst); gpu.erase(e); if (meshesEdited.size() < 512) meshesEdited.push_back(m.pos); } continue; }   // (emptied: what it shadowed is gone)
            auto gi = gpu.try_emplace(m.pos); GpuChunk& g = gi.first->second;
            {   // the sun's kept maps: a new chunk, or one only lit anew / beside a neighbour that came (its faces only added), is drawn on top of them; one whose blocks
                // changed may have lost some - those maps are drawn whole again soon (every chunk loaded while flying drew the far maps whole: ~25 a second)
                bool edited = !gi.second && g.ver != ver; g.ver = ver;
                std::vector<I3>& to = edited ? meshesEdited : meshesAdded; if (to.size() < 512) to.push_back(m.pos);
            }
            if (gi.second) { chunkFadeNew.push_back(m.pos); g.inst = InstAlloc(); InstSet(g.inst, m.pos.x * (double)CS, m.pos.y * (double)CS, m.pos.z * (double)CS); } UploadBlocks(m.opaque, m.sortO, g.vbO, g.ibO, g.nO, g.ixO); UploadBlocks(m.cutout, m.sortC, g.vbC, g.ibC, g.nC, g.ixC); Upload(m.water, g.vbW, g.ibW, g.nW); g.grass = std::move(m.grass);
            g.sortO = m.sortO; g.sortC = m.sortC;
            if (meshesChanged.size() < 512) meshesChanged.push_back(V3{ (m.pos.x + 0.5) * CS, (m.pos.y + 0.5) * CS, (m.pos.z + 0.5) * CS });   // (lamps near it: their shadow maps again)
        }
        BgSpent(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        if (world->unloads == tidyUnloads) return;   // (nothing let go since the last tidy-up: no need to look through everything)
        tidyUnloads = world->unloads; lodSelForce = true;
        for (auto it = gpu.begin(); it != gpu.end();) { if (!world->chunk(it->first)) { latestSeq.erase(it->first); InstFree(it->second.inst); it = gpu.erase(it); } else ++it; }
        for (auto it = chunkSee.begin(); it != chunkSee.end();) { if (!world->chunk(it->first)) it = chunkSee.erase(it); else ++it; }
        for (auto it = chunkMeshed.begin(); it != chunkMeshed.end();) { if (!world->chunk(*it)) it = chunkMeshed.erase(it); else ++it; }
        for (auto it = lampCache.begin(); it != lampCache.end();) { if (!world->chunk(it->first)) it = lampCache.erase(it); else ++it; }
        for (auto it = lavaTops.begin(); it != lavaTops.end();) { if (!world->chunk(it->first)) it = lavaTops.erase(it); else ++it; }
        for (auto it = skyMasks.begin(); it != skyMasks.end();) { if (!world->chunk(it->first)) it = skyMasks.erase(it); else ++it; }
    }

bool App::CaveIn(I3 c) const {
        int dx = c.x - caveCam.x, dy = c.y - caveCam.y, dz = c.z - caveCam.z;
        if (dx < -caveR || dx > caveR || dy < -caveV || dy > caveV || dz < -caveR || dz > caveR) return true;
        return caveGrid[((size_t)(dy + caveV) * (2 * caveR + 1) + (dz + caveR)) * (2 * caveR + 1) + (dx + caveR)] != 0;
    }

void App::UpdateCaveCulling(const XMMATRIX& vp) {
        caveOn = settings.caveCulling && world; if (!caveOn) return;
        I3 cam = chunkOf(ifloor(camPos.x), ifloor(camPos.y), ifloor(camPos.z));
        auto see = [&](I3 c) -> uint16_t { auto it = chunkSee.find(c); return it == chunkSee.end() ? SEE_ALL : it->second; };
        auto inView = [&](I3 c) { return BoxVisible(vp, (float)(c.x * (double)CS - camPos.x), (float)(c.y * (double)CS - camPos.y), (float)(c.z * (double)CS - camPos.z), (float)CS); };
        caveCam = cam; caveR = settings.renderDistance + 1; caveV = settings.verticalDistance + 1;
        visibleChunks(cam, caveR, caveV, see, inView, caveList);
        caveGrid.assign((size_t)(2 * caveR + 1) * (2 * caveR + 1) * (2 * caveV + 1), 0);
        for (const I3& c : caveList) caveGrid[((size_t)(c.y - cam.y + caveV) * (2 * caveR + 1) + (c.z - cam.z + caveR)) * (2 * caveR + 1) + (c.x - cam.x + caveR)] = 1;
    }

bool App::CaveSeen(V3 lo, V3 hi) const {   // (world positions) is any chunk this box touches seen?
        if (!caveOn) return true;
        I3 a = chunkOf(ifloor(lo.x), ifloor(lo.y), ifloor(lo.z)), b = chunkOf(ifloor(hi.x), ifloor(hi.y), ifloor(hi.z));
        if ((b.x - a.x + 1) * (b.y - a.y + 1) * (b.z - a.z + 1) > 27) return true;   // (something huge: just draw it)
        for (int y = a.y; y <= b.y; y++) for (int z = a.z; z <= b.z; z++) for (int x = a.x; x <= b.x; x++) if (CaveIn({ x, y, z })) return true;
        return false;
    }
