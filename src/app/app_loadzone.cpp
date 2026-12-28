// app_loadzone.cpp : part of App (app.h) - loading zones (loadzone.h): a doorway of black to another map. He runs in, the camera stays behind,
// black, the loading screen, and he walks out of the zone on the other side. The black itself is drawn in the final picture (loadZones, block.hlsl).
#include "app.h"

bool App::ZoneLeads(const WorldObject& o) const {   // it goes somewhere
        if (o.teleport.world.empty() || o.teleport.world == CurrentWorld()) return !o.teleport.target.empty();
        return std::find(worldList.begin(), worldList.end(), o.teleport.world) != worldList.end();
    }

void App::ZoneStep(double dt) {
        ZoneRun& r = zoneRun;
        if (!playMode) { r = ZoneRun{}; zoneTold = 0; return; }
        if (paused) return;
        ShrineStep(dt);
        if (r.stage == ZoneRun::None) {
            if (Frozen() || play.dead() || player.flying || !world || pending) return;
            bool in = false;
            for (const WorldObject& o : objects) {
                if (o.kind != ObjKind::LoadZone || Gone(o) || !zoneEntered(o, player.feet)) continue;
                in = true;
                if (!ZoneLeads(o)) { if (zoneTold != o.id) { zoneTold = o.id; Toast("This loading zone doesn't lead anywhere yet"); } break; }
                r = ZoneRun{}; r.stage = ZoneRun::In; r.id = o.id; r.world = o.teleport.world; r.target = o.teleport.target; r.fromWorld = CurrentWorld(); r.fromName = o.name;
                r.way = zoneWayIn(o, player.feet); r.walk = true; r.fast = std::hypot(player.vel.x, player.vel.z) > playRules.walkSpeed * 1.2;
                zoneEye = heroCamSet ? heroCamEye : camPos;
                if (talk.on) TalkEnd(); if (menuOn) CloseGameMenu();
                heroUse = HeroUseRun{}; combatCancel(heroCombat); bowCancel(heroBow); castCancel(heroCast); heroTargetOn = false; heroCrouchOn = false; if (heroDraw.stage != WeaponDraw::Away) heroDraw.putAway();
                Signal(When::EnterZone, o.name);
                break;
            }
            if (!in) zoneTold = 0;
            return;
        }
        if (r.stage == ZoneRun::In) {
            if (play.dead()) { r.stage = ZoneRun::Out; r.t = 0; r.blackFrom = r.black; r.walk = false; return; }   // (hit on the way in: he stays here)
            for (const WorldObject& o : objects) if (o.id == r.id && zoneDeep(o, player.feet, r.way)) r.walk = false;   // (far enough: he waits in the dark)
        }
        if (r.stage == ZoneRun::Out && r.walk) { V3 d = r.to - player.feet; if (d.x * r.way.x + d.z * r.way.z < 0.1) r.walk = false; }
        const int was = r.stage; r.step(dt, loadingOn);
        if (was == ZoneRun::In && r.stage == ZoneRun::Away) pending = [this] { TravelTo(zoneRun.world, zoneRun.target); zoneRun.arrived = true; };
        if (was == ZoneRun::Out && r.stage == ZoneRun::None && journeySlot >= 0) SaveJourney(nullptr);   // (a new map: the journey saved on its doorstep)
    }

bool App::ZoneArriveNow(const std::string& worldName, const std::string& target, V3& to, double& yaw) {   // (from TravelTo) out of the zone on this side
        ZoneRun& r = zoneRun; if (r.stage != ZoneRun::Away) return false; if (r.shrine) return ShrineArrive(to, yaw);
        const bool same = worldName.empty() || worldName == r.fromWorld;
        int i = zoneArrive(objects, target, r.fromWorld, r.fromName, same ? r.id : 0); r.walk = false;
        if (same) BeginLoading();   // (another place on this map: what is around it loads behind the black too)
        if (i < 0 || objects[i].kind != ObjKind::LoadZone) return false;
        const WorldObject& o = objects[i]; to = zoneDoorstep(o); r.to = zoneOut(o); r.way = zoneFront(o); r.walk = true; r.fast = false;
        yaw = o.yaw * 3.14159265358979 / 180;
        return true;
    }

void App::ZoneControls(Controls& c, V3& keys, V3 camFwd, V3 camRight) {   // the zone moves him, not the keys
        if (zoneRun.stage == ZoneRun::None) return;
        c = Controls{}; keys = { 0, 0, 0 }; heroMoveHeld = false;
        if (!zoneRun.walk || zoneRun.stage == ZoneRun::Away) return;
        keys = zoneRun.way; heroMoveHeld = true; const double k = zoneRun.stage == ZoneRun::Out ? 0.6 : 1;
        c.stick = true; c.stickX = (float)(dot(keys, camRight) * k); c.stickY = (float)(dot(keys, camFwd) * k); c.sprint = zoneRun.fast;
    }

double App::ZoneCamera(V3 from, V3 dir, double len) const {   // the camera stays out of the black
        for (const WorldObject& o : objects) if (o.kind == ObjKind::LoadZone && !Gone(o)) { double t = zoneSight(o, from, dir, len); if (t < len) len = std::max(0.3, t - 0.12); }
        return len;
    }

void App::ZoneCover(ImDrawList* dl) {   // the picture's own black, over everything; the loading screen comes out of it and goes back into it
        if (!playMode || zoneRun.stage == ZoneRun::None) return;
        float a = zoneRun.black;
        if (zoneRun.stage == ZoneRun::Away && zoneRun.arrived && loadingOn) a = std::clamp((float)std::max(1 - loadT / 0.5, loadStep >= 5 ? loadStepT / 0.6 : 0.0), 0.f, 1.f);
        if (a > 0.002f) dl->AddRectFilled(ImVec2(vx - 1, vy - 1), ImVec2(vx + rw + 1, vy + rh + 1), IM_COL32(0, 0, 0, (int)std::lround(a * 255)));
    }

void App::ZoneCB(LookCB& lc) {   // the four nearest, for the final picture
        std::vector<std::pair<double, const WorldObject*>> zs;
        for (const WorldObject& o : objects) if (o.kind == ObjKind::LoadZone && !Gone(o)) { V3 d = o.pos - camPos; double q = dot(d, d); if (q < 400.0 * 400) zs.push_back({ q, &o }); }
        std::sort(zs.begin(), zs.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        const int n = (int)std::min<size_t>(4, zs.size()); const bool hero = playMode && !player.flying;
        const float want = zoneRun.stage == ZoneRun::In ? 0.f : 1.f; zoneNear += (want - zoneNear) * std::min(1.f, ImGui::GetIO().DeltaTime * 8);   // (running in: all of the black counts)
        V3 h = player.feet + V3{ 0, player.eyeH * 0.7, 0 } - camPos;
        lc.lz0[0] = (float)n; lc.lz0[1] = (float)std::fmod(animTime, 3600.0); lc.lz0[2] = hero ? (float)length(h) : 1.5f; lc.lz0[3] = hero ? zoneNear : 1;
        for (int i = 0; i < n; i++) {
            const WorldObject& o = *zs[i].second; V3 d = o.pos - camPos, f = zoneFront(o);
            lc.lzPos[i][0] = (float)d.x; lc.lzPos[i][1] = (float)d.y; lc.lzPos[i][2] = (float)d.z; lc.lzPos[i][3] = std::max(0.05f, o.spill);
            lc.lzSize[i][0] = (float)(o.size.x * 0.5); lc.lzSize[i][1] = (float)o.size.y; lc.lzSize[i][2] = (float)(o.size.z * 0.5); lc.lzSize[i][3] = 0;
            lc.lzTurn[i][0] = (float)f.x; lc.lzTurn[i][1] = (float)f.z; lc.lzTurn[i][2] = lc.lzTurn[i][3] = 0;
        }
    }

const std::vector<WorldObject>& App::ZoneObjectsOf(const std::string& w) {   // another map's objects, read again now and then
        if (w.empty() || w == CurrentWorld()) return objects;
        if (zonePeekWorld != w || uiClock - zonePeekAt > 3 || uiClock < zonePeekAt) { zonePeek.clear(); loadObjects(WorldsDir() + "/" + w + "/objects.txt", zonePeek); zonePeekWorld = w; zonePeekAt = uiClock; }
        return zonePeek;
    }

void App::ZoneInspector(WorldObject& o) {
        ImGui::SeparatorText("Loading zone");
        Prop("Size (blocks)"); if (ImGui::InputScalarN("##lzsize", ImGuiDataType_Double, &o.size.x, 3, nullptr, nullptr, "%.1f")) { o.size.x = std::max(1.0, o.size.x); o.size.y = std::max(1.0, o.size.y); o.size.z = std::max(1.0, o.size.z); }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Wide, tall, deep. As wide and tall as the doorway, 3 deep is good.\nPut its front level with the wall, so the black spills out of the doorway and not inside it.");
        Prop("Spills out"); ImGui::SliderFloat("##lzspill", &o.spill, 0, 8, "%.1f blocks");
        const std::string cur = CurrentWorld();
        Prop("Goes to map");
        if (ImGui::BeginCombo("##lzw", o.teleport.world.empty() ? "(this map)" : o.teleport.world.c_str())) {
            if (ImGui::Selectable("(this map)", o.teleport.world.empty())) { o.teleport.world.clear(); o.teleport.target.clear(); }
            for (auto& w : worldList) if (w != cur && ImGui::Selectable(w.c_str(), w == o.teleport.world)) { o.teleport.world = w; o.teleport.target.clear(); }
            ImGui::EndCombo();
        }
        const bool same = o.teleport.world.empty() || o.teleport.world == cur; const std::vector<WorldObject>& there = ZoneObjectsOf(o.teleport.world);
        Prop("Comes out of");
        if (ImGui::BeginCombo("##lzt", o.teleport.target.empty() ? (same ? "(pick one)" : "(the one that leads back here)") : o.teleport.target.c_str())) {
            if (!same && ImGui::Selectable("(the one that leads back here)", o.teleport.target.empty())) o.teleport.target.clear();
            int k = 0; for (const WorldObject& q : there) if (q.kind == ObjKind::LoadZone && !(same && q.id == o.id) && !q.name.empty()) { ImGui::PushID(k++); if (ImGui::Selectable(q.name.c_str(), q.name == o.teleport.target)) o.teleport.target = q.name; ImGui::PopID(); }
            ImGui::EndCombo();
        }
        if (!ZoneLeads(o)) Hint("It doesn't lead anywhere yet: pick a map (or another loading zone on this one).");
        else {
            const int i = zoneArrive(there, o.teleport.target, cur, o.name, same ? o.id : 0);
            if (i >= 0) Hint("He comes out of \"%s\"%s%s.", there[i].name.c_str(), same ? "" : " in ", same ? "" : o.teleport.world.c_str());
            else ImGui::TextWrapped("There is no loading zone in %s that leads back here yet, so he would arrive at its spawn point. Put one there and point it at %s.", o.teleport.world.c_str(), cur.c_str());
            if (!same) { std::string w = o.teleport.world; if (ImGui::Button("Open that map")) pending = [this, w] { SaveWorld(); OpenWorld(w); }; }
        }
        Hint("The arrow shows its front: the black spills out there, he runs in there and comes out there. R turns it while placing. In the game he runs in by himself, it goes black, the map loads, and he walks out.");
    }

void App::ZoneGuide(ImDrawList* dl, const WorldObject& o, bool picked) {   // editor: its box, and an arrow out of its front
        const V3 f = zoneFront(o), s{ f.z, 0, -f.x }; const ImU32 col = picked ? IM_COL32(255, 255, 255, 240) : IM_COL32(170, 170, 185, 200); V3 c[8];
        for (int i = 0; i < 8; i++) c[i] = o.pos + s * ((i & 1) ? o.size.x * 0.5 : -o.size.x * 0.5) + V3{ 0, (i & 2) ? o.size.y : 0.02, 0 } + f * ((i & 4) ? o.size.z * 0.5 : -o.size.z * 0.5);
        const int e[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
        for (auto& k : e) Line3D(dl, c[k[0]], c[k[1]], col);
        V3 a = o.pos + f * (o.size.z * 0.5) + V3{ 0, 0.1, 0 }, b = zoneOut(o) + V3{ 0, 0.1, 0 };
        Line3D(dl, a, b, col); Line3D(dl, b, b - f * 0.5 + s * 0.35, col); Line3D(dl, b, b - f * 0.5 - s * 0.35, col);
    }
