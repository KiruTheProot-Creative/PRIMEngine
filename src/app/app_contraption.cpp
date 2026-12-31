// app_contraption.cpp : part of App (app.h) - contraptions (contraption.h): blocks picked one by one, grouped into one thing that turns around
// a pivot block. The tool (slot 11), what they do in play (turning, carrying whoever stands on them, levers and events), the Inspector.
#include "app.h"

bool App::ContraptionOn(const WorldObject& o) const {   // running, or open: as set, turned over by a lever or an event
        if (!playMode && previewPlatforms && (o.turn.how == 1 || o.turn.how == 4)) { double T = turnTime(o.turn) + 1.2; return (std::fmod(animTime, 2 * T) < T) != o.turn.on; }   // (trying it in the editor: open, shut, open ...)
        return o.turn.on != (evHeld.count(o.id) > 0);
    }
double App::TurnedNow(const WorldObject& o) const { if (o.kind != ObjKind::Contraption || !PlatformsMoving()) return 0; auto it = turnRun.find(o.id); return it == turnRun.end() ? 0 : it->second.a; }
WorldObject App::PlacedNow(const WorldObject& o) {   // where a moving thing is right now (a platform: its first one)
        if (o.kind == ObjKind::Platform) { WorldObject at = o; auto v = PlatformOffsets(o); if (!v.empty()) at.pos = o.pos + v[0]; return at; }
        const double a = TurnedNow(o); if (a == 0) return o;
        FrameRef f = ModelOf(o); return f ? turnedObject(o, *f, a) : o;
    }
std::vector<Box3> App::ContraptionBoxes(const WorldObject& o) {
        FrameRef f = ModelOf(o); if (!f) return {};
        return turnBoxes(o, *f, GpuModel(o.model).boxes, TurnedNow(o), player.feet + V3{ 0, 0.8, 0 });
    }

// ---------------------------------------------------------------- places: where each is sent, by whom
int App::PlaceWanted(const WorldObject& o) const {   // turns to places: which one it is to be at (0 ...)
        const int n = turnPlaces(o.turn); if (!playMode && previewPlatforms) { double T = turnTime(o.turn) + 1.2; return (o.turn.startAt + (int)(animTime / T)) % n; }   // (trying it in the editor: one after the other)
        auto it = turnPlace.find(o.id); return std::clamp(it == turnPlace.end() ? o.turn.startAt : it->second, 0, n - 1);
    }
int App::ThingPlace(const WorldObject& o) const {   // for event cards: 1 ..., 0 while it moves
        if (o.kind == ObjKind::Contraption) { auto r = turnRun.find(o.id); if (o.turn.how != 0 && o.turn.how != 2 && r != turnRun.end() && r->second.moving) return 0; return o.turn.how == 3 ? PlaceWanted(o) + 1 : ContraptionOn(o) ? 2 : 1; }
        if (o.kind == ObjKind::Plate) return plateDown.count(o.id) || inv.has(o.id) ? 2 : 1;
        if (o.kind == ObjKind::Lever || o.kind == ObjKind::Button || o.kind == ObjKind::Chest || o.kind == ObjKind::Beacon) return inv.has(o.id) ? 2 : 1;
        if (o.kind == ObjKind::Door) { auto it = doorRt.find(o.id); return it != doorRt.end() && it->second.state == DoorRuntime::Open ? 2 : 1; }
        return 1;
    }
void App::SendTo(const WorldObject& o, int to) {   // to: 0 the next (or the other way), -1 the one before, 1 ... that place
        if (o.turn.how == 3) turnPlace[o.id] = turnOther(o.turn, PlaceWanted(o), to);
        else { const bool on = to > 0 ? to >= 2 : !ContraptionOn(o); if (on != o.turn.on) evHeld.insert(o.id); else evHeld.erase(o.id); }
        turnWait.erase(o.id);
    }
void App::SendHome(const WorldObject& o) { turnPlace.erase(o.id); evHeld.erase(o.id); turnWait.erase(o.id); }
void App::WorkThings(const WorldObject& by, int how, bool quiet) {   // a lever, a button, a plate works what is set. how: 1 pulled or stepped on, 0 put back or let go, 2 pressed. quiet: only what opens and turns
        std::vector<UseLink> links; if (!by.use.opens.empty()) links.push_back({ by.use.opens, by.use.opensPlace }); for (const UseLink& k : by.use.also) if (!k.name.empty()) links.push_back(k);
        const uint32_t self = by.id; const bool plate = by.kind == ObjKind::Plate;
        for (const UseLink& k : links) {
            bool other = false;   // (two plates for one door: it shuts when both are free)
            if (plate && how == 0) for (const WorldObject& p : objects) if (p.id != self && p.kind == ObjKind::Plate && p.use.hold && plateDown.count(p.id)) { other |= p.use.opens == k.name; for (const UseLink& a : p.use.also) other |= a.name == k.name; }
            if (other) continue;
            for (size_t q = 0; q < objects.size(); q++) {
                const WorldObject& o = objects[q]; if (o.name != k.name || o.id == self) continue; const uint32_t id = o.id;
                if (o.kind == ObjKind::Door) {
                    const bool on = how == 2 ? !evHeld.count(id) : how == 1;
                    if (on) { evHeld.insert(id); doorRt[id].open(); } else { evHeld.erase(id); DoorRuntime& r = doorRt[id]; if (r.state == DoorRuntime::Open || r.state == DoorRuntime::Opening) { r.state = DoorRuntime::Closing; r.t = 0; } }
                } else if (o.kind == ObjKind::Contraption) {
                    if (how == 0 && (plate || k.place > 0 || o.turn.how != 3)) SendHome(o);
                    else if (how == 1 && k.place == 0 && o.turn.how != 3) { evHeld.insert(id); turnWait.erase(id); }
                    else SendTo(o, k.place);
                } else if (quiet) continue;
                else if (o.kind == ObjKind::Platform) evKick.insert(id);
                else { if (evOff.count(id)) evOff.erase(id); else evOff.insert(id); }   // (a light, a fire: on and off)
            }
        }
    }
void App::PlatesStep(double dt) {   // floor plates: the hero on them, or something loose lying there; and the buttons coming out again
        for (auto it = pressT.begin(); it != pressT.end();) { it->second -= (float)dt; if (it->second <= 0) it = pressT.erase(it); else ++it; }
        const bool fresh = platesFresh; platesFresh = false; std::vector<std::pair<uint32_t, bool>> news;
        for (const WorldObject& o : objects) {
            if (o.kind != ObjKind::Plate) continue; FrameRef f = ModelOf(o); if (!f || Gone(o)) { if (plateDown.count(o.id)) news.push_back({ o.id, false }); continue; }
            const Box3 b = objectBounds(o, *f); const double w = player.halfW * 0.6;
            bool on = !player.flying && !play.dead() && player.feet.x + w > b.lo.x && player.feet.x - w < b.hi.x && player.feet.z + w > b.lo.z && player.feet.z - w < b.hi.z && player.feet.y > b.lo.y - 0.15 && player.feet.y < b.hi.y + 0.12;
            for (const WorldObject& p : objects) { if (on) break; if (p.phys.mode != 1 || p.id == o.id || Gone(p) || length(p.pos - o.pos) > 8) continue; FrameRef pf = ModelOf(p); if (!pf) continue; const Box3 q = objectBounds(p, *pf); on = q.hi.x > b.lo.x && q.lo.x < b.hi.x && q.hi.z > b.lo.z && q.lo.z < b.hi.z && q.lo.y < b.hi.y + 0.15 && q.hi.y > b.lo.y; }
            auto it = plateDown.find(o.id);
            if (on) { if (it == plateDown.end() && fresh && !o.use.hold) plateDown[o.id] = 0.15f;   // (he was standing there when he came back: not a new step)
                      else if (it == plateDown.end()) news.push_back({ o.id, true }); else it->second = 0.15f; }
            else if (it != plateDown.end() && (it->second -= (float)dt) <= 0) news.push_back({ o.id, false });
            else if (fresh && o.use.hold) WorkThings(o, 0, true);   // (back in this world, nobody on it: what it held open shuts)
        }
        for (auto& n : news) for (size_t i = 0; i < objects.size(); i++) if (objects[i].id == n.first) {
            const WorldObject o = objects[i]; if (n.second) plateDown[o.id] = 0.15f; else plateDown.erase(o.id);
            if (inv.has(o.id)) break;   // (down for good)
            if (n.second && !o.use.key.empty() && !inv.keys.count(o.use.key)) break;
            const V3 at = o.pos; if (n.second) { if (!o.use.sound.empty()) PlaySoundIn(SND_WORLD, o.use.sound, 1, &at); else if (!playerSounds.leverPull.empty()) PlaySoundIn(SND_WORLD, playerSounds.leverPull, 1, &at); }
            if (n.second && o.use.stays) inv.taken[o.id] = -1;
            if (n.second) WorkThings(o, o.use.hold && !o.use.stays ? 1 : 2); else if (o.use.hold) WorkThings(o, 0);
            Signal(n.second ? When::Pressed : When::Released, o.name); break;
        }
    }

void App::ContraptionSounds(const WorldObject& o, const TurnRun& r) {
        FrameRef f = ModelOf(o); if (!f) return; V3 at = turnPivot(o, *f); TurnSound& s = turnSounds[o.id];
        if (r.arrived && !o.turn.stopSound.empty()) PlaySoundIn(SND_WORLD, o.turn.stopSound, 1, &at);
        if (!r.moving || o.turn.moveSound.empty()) { if (s.v) { StopVoice(s.v); s.v = nullptr; } return; }
        double d = length(at - (player.feet + V3{ 0, player.height * 0.5, 0 })); float vol = (float)std::clamp(1.0 - d / 40.0, 0.0, 1.0);
        if (!s.v && vol > 0.01f) { s.use = o.turn.moveSound; s.v = PlaySoundIn(SND_WORLD, s.use, vol, nullptr, TAG_LIFT, true); }
        if (s.v) s.v->SetVolume(s.use.volume * vol * CatVolume(SND_WORLD));
    }
void App::ContraptionsStop() { for (auto& kv : turnSounds) if (kv.second.v) StopVoice(kv.second.v); turnSounds.clear(); turnRun.clear(); turnWait.clear(); }

void App::UpdateContraptions(double dt) {
        if (!PlatformsMoving()) { if (!turnRun.empty()) { ContraptionsStop(); RebuildSolids(); } return; }
        bool again = false; const double hw = player.halfW; std::vector<std::pair<std::string, int>> there_, home;
        auto over = [&](const Box3& b, V3 p) { return p.x + hw > b.lo.x && p.x - hw < b.hi.x && p.z + hw > b.lo.z && p.z - hw < b.hi.z && p.y < b.hi.y - 1e-4 && p.y + player.height > b.lo.y; };
        for (WorldObject& o : objects) {
            if (o.kind != ObjKind::Contraption) continue;
            if (evKick.erase(o.id)) SendTo(o, 0);   // ("move the platform": the other way now)
            FrameRef f = ModelOf(o); if (!f || Gone(o)) continue;
            TurnRun& r = turnRun[o.id]; const TurnRun was = r; const bool fresh = !r.set;
            turnStep(o.turn, r, ContraptionOn(o), dt, o.turn.how == 3 ? PlaceWanted(o) : 0); if (playMode) ContraptionSounds(o, r);
            if (playMode && r.arrived) there_.push_back({ o.name, ThingPlace(o) });
            if (playMode && o.turn.back > 0) {   // back by itself: counted once it is there (what runs: from the start), not while a plate holds it
                const bool away = o.turn.how == 3 ? PlaceWanted(o) != o.turn.startAt : evHeld.count(o.id) > 0; bool held = false;
                if (away) for (const WorldObject& p : objects) if (p.kind == ObjKind::Plate && p.use.hold && plateDown.count(p.id)) { held |= p.use.opens == o.name; for (const UseLink& a : p.use.also) held |= a.name == o.name; }
                if (!away || held || (r.moving && o.turn.how != 0 && o.turn.how != 2)) turnWait.erase(o.id); else if ((turnWait[o.id] += dt) >= o.turn.back) { SendHome(o); home.push_back({ o.name, 0 }); }
            }
            if (r.a == was.a) { again |= fresh; continue; }
            again = true; if (fresh || !playMode || player.flying || o.collide == Collide::None) continue;
            const std::vector<Box3>& mb = GpuModel(o.model).boxes; const V3 at = player.feet + V3{ 0, 0.8, 0 };
            bool on = false, in = false, hit = false;
            for (const Box3& b : turnBoxes(o, *f, mb, was.a, at, 3.5)) { on |= standsOn(b, player.feet, hw) && player.vel.y <= 0.01; in |= over(b, player.feet); }
            const std::vector<Box3> now = turnBoxes(o, *f, mb, r.a, at, 3.5); for (const Box3& b : now) hit |= over(b, player.feet);
            if (!on && !(hit && !in)) continue;
            // he rides on it, or it pushes him: the way it turns there, on top of it if his feet are near its top; no room for him: it waits
            V3 to = turnCarry(o, *f, was.a, r.a, player.feet); double top = to.y; bool lifted = false;
            for (const Box3& b : now) if (over(b, to) && b.hi.y - to.y < 0.75) { top = std::max(top, b.hi.y + 0.001); lifted = true; }
            RebuildSolids(); V3 up = to; if (lifted) up.y = top; bool done = false;
            for (V3 q : { up, to, V3{ up.x, up.y + 0.05, up.z }, V3{ player.feet.x, up.y, player.feet.z }, player.feet }) if (world->boxFree(q, hw, player.height)) { player.feet = q; if (lifted && on) player.vel.y = std::max(0.0, player.vel.y); done = true; break; }
            if (!done && !in) { r.a = was.a; r.v = o.turn.how == 1 ? 0 : was.v; r.phase = was.phase; }   // (something is behind him)
        }
        if (again) RebuildSolids();
        for (auto& h : home) for (const WorldObject& p : objects) if (p.kind == ObjKind::Lever && !p.use.stays) { bool its = p.use.opens == h.first; for (const UseLink& a : p.use.also) its |= a.name == h.first; if (its) inv.taken.erase(p.id); }   // (its lever swings back with it)
        for (auto& h : there_) Signal(When::GetsTo, h.first, "", (float)h.second);
        for (auto it = turnRun.begin(); it != turnRun.end();) { bool there = false; for (const WorldObject& o : objects) there |= o.id == it->first && o.kind == ObjKind::Contraption && !Gone(o); if (there) { ++it; continue; } auto s = turnSounds.find(it->first); if (s != turnSounds.end()) { if (s->second.v) StopVoice(s->second.v); turnSounds.erase(s); } it = turnRun.erase(it); again = true; }
    }

// ---------------------------------------------------------------- the tool: pick blocks, one of them the pivot
void App::TurnToolClick(bool L, bool R, bool pressedL) {
        if (!toolValid) return; const std::array<int, 3> c{ toolHit.x, toolHit.y, toolHit.z };
        if (pressedL && turnPivotNext) { turnPivotNext = false; TurnToolPivot(); return; }   // ("Choose the pivot block" in the panel: this click is it)
        if (R) { turnPivotNext = false; turnPick.erase(c); return; }
        if (!L) return;
        if (pressedL) sel = Sel::Tool;   // (the tool's own page)
        if (pressedL && Down(VK_SHIFT)) { BlockSet s = connectedBlocks(*world, { c[0], c[1], c[2] }); turnPick.insert(s.begin(), s.end()); if (s.size() >= 4000) Toast("That is a lot of blocks: only the first 4000 were taken"); }
        else if (pressedL && Down(VK_CONTROL) && turnLastOn) {   // a box from the last block clicked to this one (its blocks, not the air)
            for (int x = std::min(turnLast[0], c[0]); x <= std::max(turnLast[0], c[0]); x++) for (int y = std::min(turnLast[1], c[1]); y <= std::max(turnLast[1], c[1]); y++) for (int z = std::min(turnLast[2], c[2]); z <= std::max(turnLast[2], c[2]); z++)
                if (turnPick.size() < 4000 && world->get(x, y, z) != AIR) turnPick.insert({ x, y, z });
        }
        else if (turnPick.size() < 4000) turnPick.insert(c);
        if (pressedL) { turnLast = c; turnLastOn = true; }
        if (turnPivotOn && !turnOwn) turnTool = turnGuess(turnPick, turnPivotAt);
    }
void App::TurnToolPivot() {
        if (!toolValid) { Toast("Look at the block it should turn around"); return; }
        turnPivotAt = { toolHit.x, toolHit.y, toolHit.z }; turnPivotOn = true; if (!turnOwn) turnTool = turnGuess(turnPick, turnPivotAt);
        Toast(turnPick.count(turnPivotAt) ? "Pivot set: it turns around this block" : "Pivot set: this block isn't part of the group, so it stays where it is");
    }
void App::MakeContraption() {
        if (turnPick.empty()) { Toast("Pick some blocks first"); return; } if (!turnPivotOn && turnTool.how == 4) { turnPivotAt = *turnPick.begin(); turnPivotOn = true; }   // (sliding needs none)
        const bool middle = !turnPivotOn && turnTool.how != 4;
        if (!turnPivotOn) {   // none chosen: round its middle (it used to refuse, greyed out and without a word)
            std::array<int, 3> lo = *turnPick.begin(), hi = lo; for (const auto& b : turnPick) for (int k = 0; k < 3; k++) { lo[k] = std::min(lo[k], b[k]); hi[k] = std::max(hi[k], b[k]); }
            for (int k = 0; k < 3; k++) turnPivotAt[k] = lo[k] + (hi[k] - lo[k]) / 2; turnPivotOn = true; if (!turnOwn) turnTool = turnGuess(turnPick, turnPivotAt);
        }
        I3 corner{ 0, 0, 0 }; BlockModel m = modelFromBlocks(*world, turnPick, UniqueModelName(turnName.empty() ? "Contraption" : turnName), &corner);
        if (!m.blockCount()) { Toast("Those blocks are gone"); turnPick.clear(); return; }
        models.store(m); ModelChanged(m.name);
        WorldObject o; o.id = nextObjId++; o.kind = ObjKind::Contraption; o.name = UniqueObjectName(m.name); o.model = m.name; o.folder = "Contraptions"; o.turn = turnTool;
        o.pos = { corner.x + m.pivot.x, (double)corner.y, corner.z + m.pivot.z }; o.turn.pivot = { turnPivotAt[0] + 0.5 - corner.x, turnPivotAt[1] + 0.5 - corner.y, turnPivotAt[2] + 0.5 - corner.z }; if (middle) o.turn.pivot = V3{ m.sx * 0.5, m.sy * 0.5, m.sz * 0.5 };   // (its very middle, between two blocks too)
        for (const auto& c : turnPick) world->set(c[0], c[1], c[2], AIR);
        objects.push_back(o); turnPick.clear(); turnPivotOn = turnLastOn = turnOwn = turnPivotNext = false; turnName.clear();
        RebuildSolids(); sel = Sel::Object; selIndex = (int)objects.size() - 1; Toast(o.name + " is ready: tick \"Try it here\" to see it move");
    }
bool App::ContraptionBack(int i) {   // the blocks again, where they were, still picked: to change it
        if (i < 0 || i >= (int)objects.size()) return false; const WorldObject o = objects[i]; const BlockModel* m = models.find(o.model); if (!m) return false;
        const V3 c = o.pos - V3(m->pivot); if (o.yaw != 0 || o.pitch != 0 || o.roll != 0 || o.scale != 1 || std::fabs(c.x - std::round(c.x)) + std::fabs(c.y - std::round(c.y)) + std::fabs(c.z - std::round(c.z)) > 1e-3) return false;
        const I3 at{ (int)std::lround(c.x), (int)std::lround(c.y), (int)std::lround(c.z) }; turnPick.clear();
        for (int y = 0; y < m->sy; y++) for (int z = 0; z < m->sz; z++) for (int x = 0; x < m->sx; x++) if (BlockId v = m->at(x, y, z)) { world->set(at.x + x, at.y + y, at.z + z, v); turnPick.insert({ at.x + x, at.y + y, at.z + z }); }
        turnPivotAt = { at.x + (int)std::floor(o.turn.pivot.x), at.y + (int)std::floor(o.turn.pivot.y), at.z + (int)std::floor(o.turn.pivot.z) }; turnPivotOn = true; turnTool = o.turn; turnOwn = true; turnName = o.name;
        objects.erase(objects.begin() + i); turnRun.erase(o.id); toolMode = true; toolSel = 10; sel = Sel::Tool; selIndex = -1;
        bool used = false; for (const WorldObject& q : objects) used |= q.model == o.model; if (!used) { models.remove(o.model); modelGpu.erase(o.model); if (viewerModel == o.model) viewerOpen = false; }
        RebuildSolids(); Toast("Blocks again: change them, then make it once more"); return true;
    }

void App::ContraptionGuides(ImDrawList* dl) {   // editor: the picked blocks' outline, the pivot, the axle, the way it swings
        if (playMode) return;
        const ImU32 pick = IM_COL32(120, 235, 255, 255), gold = IM_COL32(255, 200, 70, 255);
        auto arc = [&](V3 c, V3 k, V3 end, const TurnSettings& t, V3 p0) {   // the axle, and the path of a point far out
            if (t.how == 4) return;
            Line3D(dl, c - k * 2.5, c + k * 2.5, gold); (void)end; if (t.how == 3) {   // its places: a line to each, with its number
                V3 r = p0 - c; r = r - k * dot(r, k); if (length(r) < 0.3) return; V3 last{ 0, 0, 0 };
                for (int i = 0; i <= 48; i++) { double a = i * 3.14159265358979 / 24; V3 q = c + r * std::cos(a) + cross(k, r) * std::sin(a); if (i) Line3D(dl, last, q, IM_COL32(255, 200, 70, 110)); last = q; }
                for (size_t i = 0; i < t.stops.size(); i++) { double a = t.stops[i] * 3.14159265358979 / 180; V3 q = c + r * std::cos(a) + cross(k, r) * std::sin(a); const ImU32 cl = (int)i == t.startAt ? IM_COL32(120, 255, 170, 255) : gold; Line3D(dl, c, q, cl); ImVec2 sp; if (Project(q + V3{ 0, 0.4, 0 }, sp)) { const std::string s = std::to_string(i + 1); dl->AddCircleFilled(sp, 11, IM_COL32(20, 20, 24, 210)); dl->AddText(ImVec2(sp.x - ImGui::CalcTextSize(s.c_str()).x * 0.5f, sp.y - ImGui::GetTextLineHeight() * 0.5f), cl, s.c_str()); } }
                return;
            }
            V3 r = p0 - c; r = r - k * dot(r, k); if (length(r) < 0.3) return;
            const double a0 = t.how == 2 ? -std::fabs(t.angle) : 0, a1 = t.how == 0 ? 330 * (t.speed < 0 ? -1 : 1) : t.how == 2 ? std::fabs(t.angle) : t.angle; V3 last{ 0, 0, 0 }, prev{ 0, 0, 0 };
            for (int i = 0; i <= 36; i++) { double a = (a0 + (a1 - a0) * i / 36) * 3.14159265358979 / 180; V3 q = c + r * std::cos(a) + cross(k, r) * std::sin(a); if (i) Line3D(dl, last, q, gold); prev = last; last = q; }
            V3 d = normalize(last - prev), s = normalize(r) * 0.3; Line3D(dl, last, last - d * 0.45 + s, gold); Line3D(dl, last, last - d * 0.45 - s, gold);
        };
        if (sel == Sel::Object && selIndex >= 0 && selIndex < (int)objects.size() && objects[selIndex].kind == ObjKind::Contraption) if (FrameRef f = ModelOf(objects[selIndex])) {
            const WorldObject& o = objects[selIndex]; V3 c = turnPivot(o, *f), k = turnAxis(o), best = c; double bd = -1;
            for (int i = 0; i < 8; i++) { V3 p = objectPoint(o, *f, { (i & 1) ? f->sx : 0, (i & 2) ? f->sy : 0, (i & 4) ? f->sz : 0 }), r = p - c; r = r - k * dot(r, k); if (length(r) > bd + 1e-6) { bd = length(r); best = p; } }
            if (o.turn.how == 4) { const V3 s = turnSlide(o); Box3 b = objectBounds(o, *f); DrawBox3(dl, b.lo + s, b.hi + s, gold); V3 m = (b.lo + b.hi) * 0.5; Line3D(dl, m, m + s, gold); }
            else { DrawBox3(dl, c - V3{ 0.52, 0.52, 0.52 }, c + V3{ 0.52, 0.52, 0.52 }, gold); arc(c, k, best, o.turn, best); }
        }
        if (!toolMode || toolSel != 10) return;
        static const int D[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } }; int lines = 0;
        for (const auto& b : turnPick) for (int f = 0; f < 6 && lines < 6000; f++) {   // the outline only: no lines between blocks side by side
            auto has = [&](int x, int y, int z) { return turnPick.count({ b[0] + x, b[1] + y, b[2] + z }) > 0; }; const int* n = D[f]; if (has(n[0], n[1], n[2])) continue;
            for (int e = 0; e < 6; e++) { const int* t = D[e]; if (e / 2 == f / 2) continue; if (has(t[0], t[1], t[2]) && !has(t[0] + n[0], t[1] + n[1], t[2] + n[2])) continue;
                V3 m{ b[0] + 0.5 + (n[0] + t[0]) * 0.505, b[1] + 0.5 + (n[1] + t[1]) * 0.505, b[2] + 0.5 + (n[2] + t[2]) * 0.505 }, u = cross({ (double)n[0], (double)n[1], (double)n[2] }, { (double)t[0], (double)t[1], (double)t[2] }) * 0.505; Line3D(dl, m - u, m + u, pick); lines++; }
        }
        if (toolValid) DrawBox3(dl, { toolHit.x - 0.01, toolHit.y - 0.01, toolHit.z - 0.01 }, { toolHit.x + 1.01, toolHit.y + 1.01, toolHit.z + 1.01 }, IM_COL32(255, 255, 255, 150));
        if (turnTool.how == 4 && !turnPick.empty()) {   // slides: where it ends up
            V3 lo{ 1e9, 1e9, 1e9 }, hi{ -1e9, -1e9, -1e9 }; for (const auto& b : turnPick) { lo = { std::min(lo.x, (double)b[0]), std::min(lo.y, (double)b[1]), std::min(lo.z, (double)b[2]) }; hi = { std::max(hi.x, b[0] + 1.0), std::max(hi.y, b[1] + 1.0), std::max(hi.z, b[2] + 1.0) }; }
            DrawBox3(dl, lo + turnTool.slide, hi + turnTool.slide, gold); const V3 m = (lo + hi) * 0.5; Line3D(dl, m, m + turnTool.slide, gold);
        }
        if (turnPivotOn && turnTool.how != 4) {
            V3 c{ turnPivotAt[0] + 0.5, turnPivotAt[1] + 0.5, turnPivotAt[2] + 0.5 }, k{ turnTool.axis == 0 ? 1.0 : 0, turnTool.axis == 1 ? 1.0 : 0, turnTool.axis == 2 ? 1.0 : 0 }, best = c; double bd = 0.3;
            for (const auto& b : turnPick) { V3 r{ b[0] + 0.5 - c.x, b[1] + 0.5 - c.y, b[2] + 0.5 - c.z }; r = r - k * dot(r, k); if (length(r) > bd) { bd = length(r); best = c + r; } }
            for (double g : { 0.53, 0.56 }) DrawBox3(dl, c - V3{ g, g, g }, c + V3{ g, g, g }, gold);
            arc(c, k, best, turnTool, best); ImVec2 sp; if (Project(c + V3{ 0, 0.9, 0 }, sp)) dl->AddText(ImVec2(sp.x - 18, sp.y - 14), gold, "Pivot");
        }
    }

bool App::TurnUI(TurnSettings& t, V3 size) {   // what it does (size: its own, blocks)
        bool ch_ = false; const char* hows[] = { "Turns round and round", "Opens and shuts", "Sways back and forth", "Turns to places (stairs)", "Slides (gates, walls)" }; int h = t.how;
        Prop("What it does"); if (ImGui::Combo("##trhow", &h, hows, 5)) { if (h == 3 && t.how != 3) t.axis = 1; if (h == 4 && t.how != 4) t.slide = { 0, std::max(1.0, std::round(size.y)), 0 }; t.how = h; t.on = h == 0 || h == 2; ch_ = true; }
        if (t.how == 4) {   // slides
            float s3[3] = { (float)t.slide.x, (float)t.slide.y, (float)t.slide.z }; Prop("Slides by"); if (ImGui::DragFloat3("##trsl", s3, 0.05f, -64, 64, "%.1f")) { t.slide = { s3[0], s3[1], s3[2] }; ch_ = true; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Blocks: right, up, front. The gold box shows where it ends up.\nAll three together: it goes slanting.");
            const struct { const char* n; V3 d; } ways[] = { { "Up", { 0, 1, 0 } }, { "Down", { 0, -1, 0 } }, { "Right", { 1, 0, 0 } }, { "Left", { -1, 0, 0 } }, { "Front", { 0, 0, 1 } }, { "Back", { 0, 0, -1 } } };
            for (int i = 0; i < 6; i++) { if (i) ImGui::SameLine(0, 4); if (ImGui::SmallButton(ways[i].n)) { const V3 d = ways[i].d; t.slide = { d.x * std::max(1.0, std::round(size.x)), d.y * std::max(1.0, std::round(size.y)), d.z * std::max(1.0, std::round(size.z)) }; ch_ = true; } if (ImGui::IsItemHovered()) ImGui::SetTooltip("That way, by its own size: out of the way"); }
            Prop("Speed"); ch_ |= ImGui::SliderFloat("##trss", &t.slideSpeed, 0.1f, 20, "%.1f blocks/s", ImGuiSliderFlags_Logarithmic); Prop("Takes"); ImGui::TextDisabled("%.1f seconds", turnTime(t));
            Prop("Speeding up"); ch_ |= ImGui::SliderFloat("##trease", &t.ease, 0.05f, 5, "%.1f s");
            Prop("At the start"); int on = t.on; const char* s1[] = { "As built", "At the other end" }; if (ImGui::Combo("##tron", &on, s1, 2)) { t.on = on != 0; ch_ = true; }
            Prop("Comes back"); ch_ |= ImGui::SliderFloat("##trback", &t.back, 0, 60, t.back <= 0 ? "never by itself" : "after %.0f s"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Counted from when it gets there: hurry!\nWhile a floor plate holds it, it stays.");
            return ch_;
        }
        const char* ax[] = { "Left-right (X)", "Upright (Y)", "Front-back (Z)" }; Prop("Its axle"); ch_ |= ImGui::Combo("##trax", &t.axis, ax, 3);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("The gold line through the pivot. A windmill: the way its middle points.\nA drawbridge: along its hinge.");
        if (t.how == 3) {   // its places
            int gone = -1; for (int i = 0; i < (int)t.stops.size(); i++) { ImGui::PushID(700 + i); Prop(("Place " + std::to_string(i + 1)).c_str()); const float bw = ImGui::GetFrameHeight(); ImGui::SetNextItemWidth(std::max(40.f, ImGui::GetContentRegionAvail().x - bw - 4)); ch_ |= ImGui::DragFloat("##st", &t.stops[i], 1, -360, 360, "%.0f deg"); ImGui::SameLine(0, 4); ImGui::BeginDisabled(t.stops.size() < 2); if (ImGui::Button("x", ImVec2(bw, 0))) gone = i; ImGui::EndDisabled(); ImGui::PopID(); }
            if (gone >= 0) { t.stops.erase(t.stops.begin() + gone); t.startAt = std::min(t.startAt, (int)t.stops.size() - 1); ch_ = true; }
            if (ImGui::SmallButton("+ a place") && t.stops.size() < 32) { t.stops.push_back(t.stops.empty() ? 0 : std::fmod(t.stops.back() + 90, 360.f)); ch_ = true; }
            for (int n : { 2, 4, 8 }) { ImGui::SameLine(0, 4); ImGui::PushID(n); if (ImGui::SmallButton((std::to_string(n) + " ways").c_str())) { t.stops.clear(); for (int i = 0; i < n; i++) t.stops.push_back(i * 360.f / n); t.startAt = 0; ch_ = true; } ImGui::PopID(); }
            Hint("0 deg is how you built it. The numbers stand in the world, green is where it starts. A button, a lever or a plate sends it to one of them, or to the next.");
            Prop("Starts at"); std::string cur = "Place " + std::to_string(t.startAt + 1); if (ImGui::BeginCombo("##trsa", cur.c_str())) { for (int i = 0; i < (int)t.stops.size(); i++) if (ImGui::Selectable(("Place " + std::to_string(i + 1)).c_str(), i == t.startAt)) { t.startAt = i; ch_ = true; } ImGui::EndCombo(); }
            const char* ws[] = { "The short way", "Always forwards", "Always backwards" }; Prop("Which way round"); ch_ |= ImGui::Combo("##trway", &t.way, ws, 3);
        }
        if (t.how == 1 || t.how == 2) { Prop(t.how == 1 ? "Turns by" : "To each side"); ch_ |= ImGui::SliderFloat("##trang", &t.angle, t.how == 1 ? -360.f : 1.f, t.how == 1 ? 360.f : 180.f, "%.0f deg"); if (t.how == 2) t.angle = std::max(1.f, std::fabs(t.angle)); }
        float sp = t.how == 0 ? t.speed : std::fabs(t.speed); Prop("Speed"); if (ImGui::SliderFloat("##trsp", &sp, t.how == 0 ? -360.f : 2.f, 360.f, "%.0f deg/s")) { t.speed = sp; ch_ = true; }
        if (t.how == 1) { Prop("Takes"); ImGui::TextDisabled("%.1f seconds", turnTime(t)); }
        Prop("Speeding up"); ch_ |= ImGui::SliderFloat("##trease", &t.ease, 0.05f, 5, "%.1f s"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Longer: heavier. Short: snappy.");
        if (t.how < 2 && ImGui::Button("The other way round")) { if (t.how == 0) t.speed = -t.speed; else t.angle = -t.angle; ch_ = true; }
        Prop("Comes back"); ch_ |= ImGui::SliderFloat("##trback", &t.back, 0, 60, t.back <= 0 ? "never by itself" : "after %.0f s"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Back to how it starts, counted from when it gets there: hurry!\nWhile a floor plate holds it, it stays.");
        if (t.how == 3) return ch_;
        Prop("At the start"); int on = t.on; const char* s1[] = { "As built", "Turned" }; const char* s0[] = { "Standing still", "Moving" }; if (ImGui::Combo("##tron", &on, t.how == 1 ? s1 : s0, 2)) { t.on = on != 0; ch_ = true; }
        return ch_;
    }
void App::TurnToolInspector() {
        ImGui::Text("%d blocks picked", (int)turnPick.size()); if (!turnPick.empty()) { ImGui::SameLine(); if (ImGui::SmallButton("Clear")) { turnPick.clear(); turnPivotOn = turnLastOn = turnOwn = turnPivotNext = false; } }
        Hint("Left click adds a block (hold and sweep for more), right click takes one out.\nShift+click: every block of that kind that hangs together. Ctrl+click: a box from the last block you clicked.");
        if (turnPivotOn) ImGui::Text("Pivot: %s%s", reg.has(typeOf(world->get(turnPivotAt[0], turnPivotAt[1], turnPivotAt[2]))) ? reg.get(typeOf(world->get(turnPivotAt[0], turnPivotAt[1], turnPivotAt[2]))).name.c_str() : "a place", turnPick.count(turnPivotAt) ? "" : " (not in the group: stays still)");
        else if (turnTool.how != 4) ImGui::TextUnformatted("No pivot chosen: it turns around its middle");
        if (turnTool.how != 4) { if (ImGui::Button(turnPivotNext ? "Now click that block...###trpn" : "Choose the pivot block###trpn")) { turnPivotNext = !turnPivotNext; if (turnPivotNext) Toast("Click the block it should turn around"); } Hint("The block it turns around: the hinge of a bridge, the middle of a wheel. Or look at it and press P."); }
        ImGui::SeparatorText("How it moves"); { V3 lo{ 1e9, 1e9, 1e9 }, hi{ -1e9, -1e9, -1e9 }; for (const auto& b : turnPick) { lo = { std::min(lo.x, (double)b[0]), std::min(lo.y, (double)b[1]), std::min(lo.z, (double)b[2]) }; hi = { std::max(hi.x, b[0] + 1.0), std::max(hi.y, b[1] + 1.0), std::max(hi.z, b[2] + 1.0) }; } if (TurnUI(turnTool, turnPick.empty() ? V3{ 3, 3, 3 } : hi - lo)) turnOwn = true; }
        ImGui::SeparatorText("Make it"); Prop("Name"); ImGui::InputTextWithHint("##trname", "Drawbridge", &turnName);
        if (ImGui::Button("Make the contraption", ImVec2(-FLT_MIN, 0))) MakeContraption();
        if (turnPick.empty()) Hint("Pick its blocks first: click them in the world.");
    }
void App::ContraptionInspector(WorldObject& o) {
        ImGui::SeparatorText("Contraption"); FrameRef mf = ModelOf(o); bool ch_ = TurnUI(o.turn, mf ? V3{ (double)mf->sx, (double)mf->sy, (double)mf->sz } : V3{ 3, 3, 3 });
        Prop("Pivot"); ch_ |= ImGui::DragScalarN("##trpv", ImGuiDataType_Double, &o.turn.pivot.x, 3, 0.05f, nullptr, nullptr, "%.2f"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("From its lowest corner (blocks). The middle of a block ends in .50");
        Prop("While it moves"); SoundEdit("##trmv", o.turn.moveSound, false); Prop("Gets there"); SoundEdit("##trst", o.turn.stopSound, false);
        ImGui::Checkbox("Try it here (move in the editor)", &previewPlatforms);
        if (ch_) { turnRun.erase(o.id); RebuildSolids(); }
        if (o.turn.how >= 3) Hint("A button, a floor plate or a lever works it: put \"%s\" under its Works, and pick where it sends it. An event card can too (\"send the contraption to its place\").", o.name.c_str());
        else Hint(o.turn.how == 1 ? "A lever, a button or a floor plate works it: put \"%s\" under its Works. Pulled: it turns; put back: it comes back. An event card can too (\"move the platform\")." : "A lever, a button or a floor plate starts and stops it: put \"%s\" under its Works. An event card can too (\"move the platform\").", o.name.c_str());
        if (models.find(o.model) && ImGui::Button("Back into blocks (to change it)")) { const int i = selIndex; pending = [this, i] { if (!ContraptionBack(i)) Toast("Only when it isn't turned, resized or off the grid"); }; }
    }
