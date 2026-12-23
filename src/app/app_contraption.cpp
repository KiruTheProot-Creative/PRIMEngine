// app_contraption.cpp : part of App (app.h) - contraptions (contraption.h): blocks picked one by one, grouped into one thing that turns around
// a pivot block. The tool (slot 11), what they do in play (turning, carrying whoever stands on them, levers and events), the Inspector.
#include "app.h"

bool App::ContraptionOn(const WorldObject& o) const {   // running, or open: as set, turned over by a lever or an event
        if (!playMode && previewPlatforms && o.turn.how == 1) { double T = turnTime(o.turn) + 1.2; return (std::fmod(animTime, 2 * T) < T) != o.turn.on; }   // (trying it in the editor: open, shut, open ...)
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

void App::ContraptionSounds(const WorldObject& o, const TurnRun& r) {
        FrameRef f = ModelOf(o); if (!f) return; V3 at = turnPivot(o, *f); TurnSound& s = turnSounds[o.id];
        if (r.arrived && !o.turn.stopSound.empty()) PlaySoundIn(SND_WORLD, o.turn.stopSound, 1, &at);
        if (!r.moving || o.turn.moveSound.empty()) { if (s.v) { StopVoice(s.v); s.v = nullptr; } return; }
        double d = length(at - (player.feet + V3{ 0, player.height * 0.5, 0 })); float vol = (float)std::clamp(1.0 - d / 40.0, 0.0, 1.0);
        if (!s.v && vol > 0.01f) { s.use = o.turn.moveSound; s.v = PlaySoundIn(SND_WORLD, s.use, vol, nullptr, TAG_LIFT, true); }
        if (s.v) s.v->SetVolume(s.use.volume * vol * CatVolume(SND_WORLD));
    }
void App::ContraptionsStop() { for (auto& kv : turnSounds) if (kv.second.v) StopVoice(kv.second.v); turnSounds.clear(); turnRun.clear(); }

void App::UpdateContraptions(double dt) {
        if (!PlatformsMoving()) { if (!turnRun.empty()) { ContraptionsStop(); RebuildSolids(); } return; }
        bool again = false; const double hw = player.halfW;
        auto over = [&](const Box3& b, V3 p) { return p.x + hw > b.lo.x && p.x - hw < b.hi.x && p.z + hw > b.lo.z && p.z - hw < b.hi.z && p.y < b.hi.y - 1e-4 && p.y + player.height > b.lo.y; };
        for (WorldObject& o : objects) {
            if (o.kind != ObjKind::Contraption) continue;
            if (evKick.erase(o.id)) { if (evHeld.count(o.id)) evHeld.erase(o.id); else evHeld.insert(o.id); }   // ("move the platform": the other way now)
            FrameRef f = ModelOf(o); if (!f || Gone(o)) continue;
            TurnRun& r = turnRun[o.id]; const TurnRun was = r; const bool fresh = !r.set;
            turnStep(o.turn, r, ContraptionOn(o), dt); if (playMode) ContraptionSounds(o, r);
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
        for (auto it = turnRun.begin(); it != turnRun.end();) { bool there = false; for (const WorldObject& o : objects) there |= o.id == it->first && o.kind == ObjKind::Contraption && !Gone(o); if (there) { ++it; continue; } auto s = turnSounds.find(it->first); if (s != turnSounds.end()) { if (s->second.v) StopVoice(s->second.v); turnSounds.erase(s); } it = turnRun.erase(it); again = true; }
    }

// ---------------------------------------------------------------- the tool: pick blocks, one of them the pivot
void App::TurnToolClick(bool L, bool R, bool pressedL) {
        if (!toolValid) return; const std::array<int, 3> c{ toolHit.x, toolHit.y, toolHit.z };
        if (R) { turnPick.erase(c); return; }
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
        if (turnPick.empty()) { Toast("Pick some blocks first"); return; } if (!turnPivotOn) { Toast("Set the pivot first: look at a block and press P"); return; }
        I3 corner{ 0, 0, 0 }; BlockModel m = modelFromBlocks(*world, turnPick, UniqueModelName(turnName.empty() ? "Contraption" : turnName), &corner);
        if (!m.blockCount()) { Toast("Those blocks are gone"); turnPick.clear(); return; }
        models.store(m); ModelChanged(m.name);
        WorldObject o; o.id = nextObjId++; o.kind = ObjKind::Contraption; o.name = UniqueObjectName(m.name); o.model = m.name; o.folder = "Contraptions"; o.turn = turnTool;
        o.pos = { corner.x + m.pivot.x, (double)corner.y, corner.z + m.pivot.z }; o.turn.pivot = { turnPivotAt[0] + 0.5 - corner.x, turnPivotAt[1] + 0.5 - corner.y, turnPivotAt[2] + 0.5 - corner.z };
        for (const auto& c : turnPick) world->set(c[0], c[1], c[2], AIR);
        objects.push_back(o); turnPick.clear(); turnPivotOn = turnLastOn = turnOwn = false; turnName.clear();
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
            Line3D(dl, c - k * 2.5, c + k * 2.5, gold); (void)end; V3 r = p0 - c; r = r - k * dot(r, k); if (length(r) < 0.3) return;
            const double a0 = t.how == 2 ? -std::fabs(t.angle) : 0, a1 = t.how == 0 ? 330 * (t.speed < 0 ? -1 : 1) : t.how == 2 ? std::fabs(t.angle) : t.angle; V3 last{ 0, 0, 0 }, prev{ 0, 0, 0 };
            for (int i = 0; i <= 36; i++) { double a = (a0 + (a1 - a0) * i / 36) * 3.14159265358979 / 180; V3 q = c + r * std::cos(a) + cross(k, r) * std::sin(a); if (i) Line3D(dl, last, q, gold); prev = last; last = q; }
            V3 d = normalize(last - prev), s = normalize(r) * 0.3; Line3D(dl, last, last - d * 0.45 + s, gold); Line3D(dl, last, last - d * 0.45 - s, gold);
        };
        if (sel == Sel::Object && selIndex >= 0 && selIndex < (int)objects.size() && objects[selIndex].kind == ObjKind::Contraption) if (FrameRef f = ModelOf(objects[selIndex])) {
            const WorldObject& o = objects[selIndex]; V3 c = turnPivot(o, *f), k = turnAxis(o), best = c; double bd = -1;
            for (int i = 0; i < 8; i++) { V3 p = objectPoint(o, *f, { (i & 1) ? f->sx : 0, (i & 2) ? f->sy : 0, (i & 4) ? f->sz : 0 }), r = p - c; r = r - k * dot(r, k); if (length(r) > bd + 1e-6) { bd = length(r); best = p; } }
            DrawBox3(dl, c - V3{ 0.52, 0.52, 0.52 }, c + V3{ 0.52, 0.52, 0.52 }, gold); arc(c, k, best, o.turn, best);
        }
        if (!toolMode || toolSel != 10) return;
        static const int D[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } }; int lines = 0;
        for (const auto& b : turnPick) for (int f = 0; f < 6 && lines < 6000; f++) {   // the outline only: no lines between blocks side by side
            auto has = [&](int x, int y, int z) { return turnPick.count({ b[0] + x, b[1] + y, b[2] + z }) > 0; }; const int* n = D[f]; if (has(n[0], n[1], n[2])) continue;
            for (int e = 0; e < 6; e++) { const int* t = D[e]; if (e / 2 == f / 2) continue; if (has(t[0], t[1], t[2]) && !has(t[0] + n[0], t[1] + n[1], t[2] + n[2])) continue;
                V3 m{ b[0] + 0.5 + (n[0] + t[0]) * 0.505, b[1] + 0.5 + (n[1] + t[1]) * 0.505, b[2] + 0.5 + (n[2] + t[2]) * 0.505 }, u = cross({ (double)n[0], (double)n[1], (double)n[2] }, { (double)t[0], (double)t[1], (double)t[2] }) * 0.505; Line3D(dl, m - u, m + u, pick); lines++; }
        }
        if (toolValid) DrawBox3(dl, { toolHit.x - 0.01, toolHit.y - 0.01, toolHit.z - 0.01 }, { toolHit.x + 1.01, toolHit.y + 1.01, toolHit.z + 1.01 }, IM_COL32(255, 255, 255, 150));
        if (turnPivotOn) {
            V3 c{ turnPivotAt[0] + 0.5, turnPivotAt[1] + 0.5, turnPivotAt[2] + 0.5 }, k{ turnTool.axis == 0 ? 1.0 : 0, turnTool.axis == 1 ? 1.0 : 0, turnTool.axis == 2 ? 1.0 : 0 }, best = c; double bd = 0.3;
            for (const auto& b : turnPick) { V3 r{ b[0] + 0.5 - c.x, b[1] + 0.5 - c.y, b[2] + 0.5 - c.z }; r = r - k * dot(r, k); if (length(r) > bd) { bd = length(r); best = c + r; } }
            for (double g : { 0.53, 0.56 }) DrawBox3(dl, c - V3{ g, g, g }, c + V3{ g, g, g }, gold);
            arc(c, k, best, turnTool, best); ImVec2 sp; if (Project(c + V3{ 0, 0.9, 0 }, sp)) dl->AddText(ImVec2(sp.x - 18, sp.y - 14), gold, "Pivot");
        }
    }

bool App::TurnUI(TurnSettings& t) {   // what it does
        bool ch_ = false; const char* hows[] = { "Turns round and round", "Opens and shuts", "Sways back and forth" }; int h = t.how;
        Prop("What it does"); if (ImGui::Combo("##trhow", &h, hows, 3)) { t.how = h; t.on = h != 1; ch_ = true; }
        const char* ax[] = { "Left-right (X)", "Upright (Y)", "Front-back (Z)" }; Prop("Its axle"); ch_ |= ImGui::Combo("##trax", &t.axis, ax, 3);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("The gold line through the pivot. A windmill: the way its middle points.\nA drawbridge: along its hinge.");
        if (t.how != 0) { Prop(t.how == 1 ? "Turns by" : "To each side"); ch_ |= ImGui::SliderFloat("##trang", &t.angle, t.how == 1 ? -360.f : 1.f, t.how == 1 ? 360.f : 180.f, "%.0f deg"); if (t.how == 2) t.angle = std::max(1.f, std::fabs(t.angle)); }
        float sp = t.how == 0 ? t.speed : std::fabs(t.speed); Prop("Speed"); if (ImGui::SliderFloat("##trsp", &sp, t.how == 0 ? -360.f : 2.f, 360.f, "%.0f deg/s")) { t.speed = sp; ch_ = true; }
        if (t.how == 1) { Prop("Takes"); ImGui::TextDisabled("%.1f seconds", turnTime(t)); }
        Prop("Speeding up"); ch_ |= ImGui::SliderFloat("##trease", &t.ease, 0.05f, 5, "%.1f s"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Longer: heavier. Short: snappy.");
        if (t.how != 2 && ImGui::Button("The other way round")) { if (t.how == 0) t.speed = -t.speed; else t.angle = -t.angle; ch_ = true; }
        Prop("At the start"); int on = t.on; const char* s1[] = { "As built", "Turned" }; const char* s0[] = { "Standing still", "Moving" }; if (ImGui::Combo("##tron", &on, t.how == 1 ? s1 : s0, 2)) { t.on = on != 0; ch_ = true; }
        return ch_;
    }
void App::TurnToolInspector() {
        ImGui::Text("%d blocks picked", (int)turnPick.size()); if (!turnPick.empty()) { ImGui::SameLine(); if (ImGui::SmallButton("Clear")) { turnPick.clear(); turnPivotOn = turnLastOn = turnOwn = false; } }
        Hint("Left click adds a block (hold and sweep for more), right click takes one out.\nShift+click: every block of that kind that hangs together. Ctrl+click: a box from the last block you clicked.");
        if (turnPivotOn) ImGui::Text("Pivot: %s%s", reg.has(typeOf(world->get(turnPivotAt[0], turnPivotAt[1], turnPivotAt[2]))) ? reg.get(typeOf(world->get(turnPivotAt[0], turnPivotAt[1], turnPivotAt[2]))).name.c_str() : "a place", turnPick.count(turnPivotAt) ? "" : " (not in the group: stays still)");
        else ImGui::TextUnformatted("No pivot yet");
        Hint("Look at a block and press P: the group turns around it.");
        ImGui::SeparatorText("How it moves"); if (TurnUI(turnTool)) turnOwn = true;
        ImGui::SeparatorText("Make it"); Prop("Name"); ImGui::InputTextWithHint("##trname", "Drawbridge", &turnName);
        ImGui::BeginDisabled(turnPick.empty() || !turnPivotOn); if (ImGui::Button("Make the contraption", ImVec2(-FLT_MIN, 0))) MakeContraption(); ImGui::EndDisabled();
    }
void App::ContraptionInspector(WorldObject& o) {
        ImGui::SeparatorText("Contraption"); bool ch_ = TurnUI(o.turn);
        Prop("Pivot"); ch_ |= ImGui::DragScalarN("##trpv", ImGuiDataType_Double, &o.turn.pivot.x, 3, 0.05f, nullptr, nullptr, "%.2f"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("From its lowest corner (blocks). The middle of a block ends in .50");
        Prop("While it moves"); SoundEdit("##trmv", o.turn.moveSound, false); Prop("Gets there"); SoundEdit("##trst", o.turn.stopSound, false);
        ImGui::Checkbox("Try it here (move in the editor)", &previewPlatforms);
        if (ch_) { turnRun.erase(o.id); RebuildSolids(); }
        Hint(o.turn.how == 1 ? "A lever works it: put \"%s\" under the lever's Works. Pulled: it turns; put back: it comes back. An event card can too (\"move the platform\")." : "A lever starts and stops it: put \"%s\" under the lever's Works. An event card can too (\"move the platform\").", o.name.c_str());
        if (models.find(o.model) && ImGui::Button("Back into blocks (to change it)")) { const int i = selIndex; pending = [this, i] { if (!ContraptionBack(i)) Toast("Only when it isn't turned, resized or off the grid"); }; }
    }
