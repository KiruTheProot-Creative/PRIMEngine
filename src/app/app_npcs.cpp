// app_npcs.cpp : part of App (app.h) - the project's NPCs (npcs.h): the NPCs window (look, home and bed, the day, lines, the swallowed
// pose), their outfit textures, and in play: each NPC where their day puts them, posed with the hero's animator and drawn like a dummy.
#include "app.h"
#include "uikit.h"
#include <filesystem>

void App::LoadNpcs() { npcs = NpcBook{}; if (!projectDir.empty()) npcs.load(projectDir + "/npcs.txt"); npcSel = npcs.npcs.empty() ? -1 : 0; }
void App::NpcsSave() { if (!projectDir.empty()) npcs.save(projectDir + "/npcs.txt"); }

// ---------------------------------------------------------------- an NPC's outfit, through the masks (the one picture on all five parts)
static int64_t npcFileStamp(const std::string& path) { std::error_code ec; auto t = std::filesystem::last_write_time(std::filesystem::u8path(path), ec); return ec ? 0 : (int64_t)t.time_since_epoch().count(); }
static ArmorPicture npcPicture(const std::string& path) { ArmorPicture p; if (!readImage(path, p.w, p.h, p.rgba)) p = ArmorPicture{}; return p; }
ComPtr<ID3D11ShaderResourceView> App::NpcSkin(const NpcDef& n) {
        if (n.outfit.empty() || n.bodyModel.empty()) return {};
        std::string file = ArmorDir() + "/" + n.outfit;
        std::string key = n.bodyModel + "|" + n.outfit + "|" + std::to_string(npcFileStamp(file));
        for (int p = 0; p < ArmorParts; p++) key += "|" + std::to_string(npcFileStamp(ArmorDir() + "/" + armorMaskFile(p)));
        auto c = npcSkins.find(key); if (c != npcSkins.end()) return c->second;
        ComPtr<ID3D11ShaderResourceView> srv;
        auto mi = meshModels.find(n.bodyModel);
        if (mi != meshModels.end()) {
            const MeshModel& m = mi->second; ArmorPicture body; body.w = m.tw; body.h = m.th; body.rgba = m.tex;
            std::array<ArmorPicture, ArmorParts> masks; for (int p = 0; p < ArmorParts; p++) masks[p] = npcPicture(ArmorDir() + "/" + armorMaskFile(p));
            ArmorPicture set = npcPicture(file); std::array<const ArmorPicture*, ArmorParts> use{};
            if (body.ok() && set.ok()) for (int p = 0; p < ArmorParts; p++) use[p] = &set;
            ArmorPicture out;
            if (body.ok() && set.ok() && composeArmor(body, masks, use, out) > 0) {
                D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)out.w; d.Height = (UINT)out.h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                D3D11_SUBRESOURCE_DATA sd{ out.rgba.data(), (UINT)out.w * 4, 0 };
                ComPtr<ID3D11Texture2D> t; if (SUCCEEDED(dev->CreateTexture2D(&d, &sd, &t))) dev->CreateShaderResourceView(t.Get(), nullptr, &srv);
            }
        }
        npcSkins[key] = srv;   // (a failed one is remembered too: not tried again every frame)
        return srv;
    }
int App::NpcLook(const NpcDef& n, const MeshModel& m) const {   // which hair style shows (none under a hood or helmet)
        if (n.hairHidden || n.hairStyle == "none") return 0;
        int k = n.hairStyle.empty() ? 0 : m.findLook(n.hairStyle);
        return k ? k : m.lookOn;
    }
std::string App::NpcProblem(const NpcDef& n) const {   // what is missing (shown as a red dot), or ""
        if (n.bodyModel.empty() || !meshModels.count(n.bodyModel)) return "no body model";
        if (!n.outfit.empty() && !std::filesystem::exists(std::filesystem::u8path(ArmorDir() + "/" + n.outfit))) return "the outfit picture is missing";
        if (!n.hairStyle.empty() && n.hairStyle != "none") { auto mi = meshModels.find(n.bodyModel); if (mi != meshModels.end() && !mi->second.findLook(n.hairStyle)) return "their hair style (" + n.hairStyle + ") is gone from the body model"; }
        if (!n.world.empty() && n.world != CurrentWorld()) return "";   // (their places are in another world: checked there)
        auto area = [&](int id) { for (const MapArea& a : mapNotes.areas) if (a.id == id) return true; return false; };
        auto obj = [&](uint32_t id, ObjKind k) { for (const WorldObject& o : objects) if (o.id == id && o.kind == k) return true; return false; };
        if (n.homeArea && !area(n.homeArea)) return "their home is gone (Map editor)";
        if (n.bedId && !obj(n.bedId, ObjKind::Bed)) return "their bed is gone";
        for (const NpcRoutineEntry& e : n.routine) {
            if (e.place.areaId && !area(e.place.areaId)) return "a place in their day is gone (Map editor)";
            if (e.place.spotId && !obj(e.place.spotId, ObjKind::Spot)) return "a spot in their day is gone";
        }
        return "";
    }
void App::NpcShowInViewer(const NpcDef& n, bool fearPose) {
        if (!meshModels.count(n.bodyModel)) { Toast("Pick a body model first"); return; }
        viewerModel = n.bodyModel; viewerOpen = true; viewerFit = true; viewerWeaponOn = false;
        viewerSkinSRV = NpcSkin(n); viewerSkinModel = viewerSkinSRV ? n.bodyModel : ""; viewerSkinFor = n.outfit;
        viewerLook = NpcLook(n, meshModels.at(n.bodyModel));
        viewerClip = -1; viewerPause = false;
        if (fearPose) { int c = meshModels.at(n.bodyModel).findClip(n.fearClip); if (c >= 0) { viewerClip = c; viewerTime = n.fearAt; viewerPause = true; viewerLoop = false; } }
    }

// ---------------------------------------------------------------- the window
void App::NpcsWindow() {
        if (!npcWin) return;
        const float ui = settings.uiScale;
        ImGui::SetNextWindowSize(ImVec2(940 * ui, 680 * ui), ImGuiCond_FirstUseEver);
        if (!ImGui::Begin("NPCs", &npcWin)) { ImGui::End(); return; }
        bool save = false;
        auto done = [&]() { if (ImGui::IsItemDeactivatedAfterEdit()) save = true; };   // (text and sliders: saved once the edit is finished)
        // ---- the list
        ImGui::BeginChild("##npclist", ImVec2(230 * ui, 0), ImGuiChildFlags_Borders);
        if (ImGui::Button("New")) { NpcDef n = npcNewVillager("New villager"); n.id = npcs.newId(n.name); n.bodyModel = game.player.bodyModel; npcs.npcs.push_back(n); npcSel = (int)npcs.npcs.size() - 1; save = true; }
        ImGui::SameLine(); if (ImGui::Button("Duplicate") && npcSel >= 0 && npcSel < (int)npcs.npcs.size()) { NpcDef n = npcs.npcs[npcSel]; n.name += " (copy)"; n.id = npcs.newId(n.name); n.bedId = 0; npcs.npcs.push_back(n); npcSel = (int)npcs.npcs.size() - 1; save = true; }
        ImGui::SameLine(); if (ImGui::Button("Delete") && npcSel >= 0) ImGui::OpenPopup("##npcdel");
        if (ImGui::BeginPopup("##npcdel")) {
            ImGui::Text("Delete %s?", npcSel >= 0 && npcSel < (int)npcs.npcs.size() ? npcs.npcs[npcSel].name.c_str() : "");
            if (ImGui::Button("Delete")) { npcs.npcs.erase(npcs.npcs.begin() + npcSel); npcSel = std::min(npcSel, (int)npcs.npcs.size() - 1); save = true; ImGui::CloseCurrentPopup(); }
            ImGui::SameLine(); if (ImGui::Button("Keep")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        std::vector<int> order(npcs.npcs.size()); for (size_t i = 0; i < order.size(); i++) order[i] = (int)i;
        std::sort(order.begin(), order.end(), [&](int a, int b) { return Lower(npcs.npcs[a].name) < Lower(npcs.npcs[b].name); });
        for (int i : order) {
            const NpcDef& n = npcs.npcs[i]; std::string why = NpcProblem(n);
            ImGui::PushID(i);
            if (!why.empty()) { ImGui::TextColored(ImVec4(1, 0.35f, 0.3f, 1), "*"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", why.c_str()); ImGui::SameLine(); }
            if (ImGui::Selectable(n.name.c_str(), npcSel == i)) npcSel = i;
            ImGui::PopID();
        }
        if (npcs.npcs.empty()) ImGui::TextDisabled("No NPCs yet: New makes one.");
        ImGui::EndChild();
        ImGui::SameLine();
        // ---- the picked one
        ImGui::BeginChild("##npcone", ImVec2(0, 0));
        if (npcSel >= 0 && npcSel < (int)npcs.npcs.size()) {
            NpcDef& n = npcs.npcs[npcSel];
            Prop("Name"); ImGui::InputText("##nname", &n.name); done();
            ImGui::TextDisabled("id: %s", n.id.c_str());
            { std::string why = NpcProblem(n); if (!why.empty()) ImGui::TextColored(ImVec4(1, 0.45f, 0.35f, 1), "Missing: %s", why.c_str()); }
            // look
            ImGui::SeparatorText("Look");
            Prop("Body model");
            if (ImGui::BeginCombo("##nbody", n.bodyModel.empty() ? "(none)" : n.bodyModel.c_str())) {
                for (auto& kv : meshModels) if (!kv.second.parts.empty() && !IsBuiltin(kv.first) && ImGui::Selectable(kv.first.c_str(), kv.first == n.bodyModel)) { n.bodyModel = kv.first; save = true; }
                ImGui::EndCombo();
            }
            auto bm = meshModels.find(n.bodyModel);
            Prop("Hair");
            {   std::string own = bm != meshModels.end() && bm->second.lookOn ? bm->second.looks[bm->second.lookOn - 1] : "none";
                std::string shown = n.hairStyle.empty() ? "as the model shows it (" + own + ")" : n.hairStyle;
                if (ImGui::BeginCombo("##nhair", shown.c_str())) {
                    if (ImGui::Selectable(("as the model shows it (" + own + ")").c_str(), n.hairStyle.empty())) { n.hairStyle.clear(); save = true; }
                    if (ImGui::Selectable("none", n.hairStyle == "none")) { n.hairStyle = "none"; save = true; }
                    if (bm != meshModels.end()) for (const std::string& s : bm->second.looks) if (ImGui::Selectable(s.c_str(), s == n.hairStyle)) { n.hairStyle = s; save = true; }
                    ImGui::EndCombo();
                } }
            ImGui::SameLine(); if (ImGui::Checkbox("hidden (a hood or helmet)", &n.hairHidden)) save = true;
            Prop("Outfit");
            if (ImGui::BeginCombo("##nout", n.outfit.empty() ? "(none: the bare body)" : n.outfit.c_str())) {
                if (ImGui::Selectable("(none: the bare body)", n.outfit.empty())) { n.outfit.clear(); save = true; }
                std::error_code ec;
                for (auto& e : std::filesystem::directory_iterator(std::filesystem::u8path(ArmorDir()), ec)) {
                    std::string f = e.path().filename().u8string(), lo = Lower(f);
                    if (e.is_regular_file() && lo.size() > 4 && lo.substr(lo.size() - 4) == ".png" && lo.rfind("mask_", 0) != 0 && ImGui::Selectable(f.c_str(), f == n.outfit)) { n.outfit = f; save = true; }
                }
                ImGui::EndCombo();
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("A 64 x 64 set picture from the armor folder (as painted for the hero's sets), put on through the masks.");
            if (ImGui::Button("Show in the viewer")) NpcShowInViewer(n, false);
            // home
            ImGui::SeparatorText("Home");
            bool away = !n.world.empty() && n.world != CurrentWorld();   // (their home is in another world: its areas and beds aren't this one's)
            const MapArea* home = nullptr; if (!away) for (const MapArea& a : mapNotes.areas) if (a.id == n.homeArea) home = &a;
            if (away) Hint("They live in the world \"%s\": open it to change their home, bed and places (or pick a home here to move them).", n.world.c_str());
            Prop("Lives in");
            if (ImGui::BeginCombo("##nhome", away ? ("in " + n.world).c_str() : home ? home->name.c_str() : "(nowhere)")) {
                if (ImGui::Selectable("(nowhere)", !home)) { n.homeArea = 0; n.bedId = 0; n.world.clear(); save = true; }
                for (const MapArea& a : mapNotes.areas) if ((a.kind == AreaKind::House || a.kind == AreaKind::Shop || a.kind == AreaKind::Inn) && ImGui::Selectable((a.name + "##" + std::to_string(a.id)).c_str(), a.id == n.homeArea)) { n.homeArea = a.id; n.bedId = 0; n.world = CurrentWorld(); assignBeds(npcs, mapNotes, objects, CurrentWorld()); save = true; }
                ImGui::EndCombo();
            }
            if (mapNotes.areas.empty()) ImGui::TextDisabled("Mark houses in the Map editor first (Area, kind House, Shop or Inn).");
            if (home) {
                std::vector<uint32_t> beds = bedsInArea(*home, objects);
                Prop("Bed");
                std::string cur = n.bedId && n.bedPicked ? "Bed " + std::to_string(n.bedId) : n.bedId ? "(the first free one): Bed " + std::to_string(n.bedId) : "(the first free one)";
                long pick = -1;   // (a bed picked: applied after the list, which moves them in the book)
                if (ImGui::BeginCombo("##nbed", cur.c_str())) {
                    if (ImGui::Selectable("(the first free one)", !n.bedPicked)) pick = 0;
                    for (uint32_t b : beds) {
                        std::string who; for (const NpcDef& o : npcs.npcs) if (&o != &n && o.bedId == b) who = o.name;
                        if (ImGui::Selectable(("Bed " + std::to_string(b) + (who.empty() ? "" : " (" + who + ")")).c_str(), n.bedPicked && n.bedId == b)) pick = (long)b;
                    }
                    ImGui::EndCombo();
                }
                if (pick == 0) { n.bedPicked = false; assignBeds(npcs, mapNotes, objects, CurrentWorld()); save = true; }
                else if (pick > 0) {
                    for (NpcDef& o : npcs.npcs) if (&o != &n && o.bedId == (uint32_t)pick) { o.bedId = 0; o.bedPicked = false; }   // (taken from whoever had it: they get the next free one)
                    n.bedId = (uint32_t)pick; n.bedPicked = true;   // (picked beds are kept first: assignBeds)
                    assignBeds(npcs, mapNotes, objects, CurrentWorld()); save = true;
                }
                if (npcSel >= (int)npcs.npcs.size()) npcSel = 0;
                int living = 0; for (const NpcDef& o : npcs.npcs) if (o.homeArea == home->id) living++;
                BedReport r = assignBeds(npcs, mapNotes, objects, CurrentWorld()); std::string homeless;
                for (const std::string& id : r.homeless) for (const NpcDef& o : npcs.npcs) if (o.id == id && o.homeArea == home->id) homeless += (homeless.empty() ? "" : ", ") + o.name;
                ImGui::TextDisabled("%d beds, %d living here%s%s", (int)beds.size(), living, homeless.empty() ? "" : ". No free bed: ", homeless.c_str());
            }
            NpcDef& m = npcs.npcs[npcSel];   // (the bed choice may have moved it in the book)
            // the day
            ImGui::SeparatorText("Their day");
            bool awayDay = !m.world.empty() && m.world != CurrentWorld();   // (their places are another world's: shown by number)
            auto placeName = [&](const NpcPlace& p) -> std::string {
                if (awayDay && p.spotId) return "spot " + std::to_string(p.spotId);
                if (awayDay && p.areaId) return "area " + std::to_string(p.areaId);
                if (p.spotId) { for (const WorldObject& o : objects) if (o.id == p.spotId) return "Spot: " + (o.name.empty() ? std::to_string(o.id) : o.name); return "(a spot that is gone)"; }
                if (p.areaId) { for (const MapArea& a : mapNotes.areas) if (a.id == p.areaId) return a.name; return "(a place that is gone)"; }
                return "Home";
            };
            int del = -1; bool resort = false;
            for (size_t i = 0; i < m.routine.size(); i++) {
                NpcRoutineEntry& e = m.routine[i]; ImGui::PushID((int)i);
                int hm[2] = { e.minute / 60, e.minute % 60 }; ImGui::SetNextItemWidth(90 * ui);
                if (ImGui::DragInt2("##t", hm, 0.2f, 0, 59, "%02d")) { hm[0] = std::clamp(hm[0], 0, 23); hm[1] = std::clamp(hm[1], 0, 59); e.minute = hm[0] * 60 + hm[1]; }
                if (ImGui::IsItemDeactivatedAfterEdit()) { save = true; resort = true; }
                ImGui::SameLine(); ImGui::SetNextItemWidth(200 * ui);
                if (ImGui::BeginCombo("##p", placeName(e.place).c_str())) {
                    if (ImGui::Selectable("Home", !e.place.areaId && !e.place.spotId)) { e.place = {}; save = true; }
                    for (const MapArea& a : mapNotes.areas) if (ImGui::Selectable((a.name + " (" + areaKindName(a.kind) + ")##a" + std::to_string(a.id)).c_str(), e.place.areaId == a.id)) { e.place = { a.id, 0 }; save = true; }
                    for (const WorldObject& o : objects) if (o.kind == ObjKind::Spot && ImGui::Selectable(("Spot: " + (o.name.empty() ? std::to_string(o.id) : o.name) + "##s" + std::to_string(o.id)).c_str(), e.place.spotId == o.id)) { e.place = { 0, o.id }; e.act = (NpcActivity)std::clamp(o.spot.act, 0, (int)NpcActivity::COUNT - 1); save = true; }
                    ImGui::EndCombo();
                }
                ImGui::SameLine(); ImGui::SetNextItemWidth(110 * ui);
                int a = (int)e.act; const char* acts[(int)NpcActivity::COUNT]; for (int k = 0; k < (int)NpcActivity::COUNT; k++) acts[k] = npcActivityName((NpcActivity)k);
                if (ImGui::Combo("##a", &a, acts, (int)NpcActivity::COUNT)) { e.act = (NpcActivity)a; save = true; }
                ImGui::SameLine(); if (ImGui::SmallButton("x")) del = (int)i;
                ImGui::PopID();
            }
            if (del >= 0) { m.routine.erase(m.routine.begin() + del); save = true; }
            if (ImGui::Button("+ Add a time")) { NpcRoutineEntry e; e.minute = m.routine.empty() ? 8 * 60 : (m.routine.back().minute + 60) % 1440; m.routine.push_back(e); resort = true; save = true; }
            if (resort) std::stable_sort(m.routine.begin(), m.routine.end(), [](const NpcRoutineEntry& a, const NpcRoutineEntry& b) { return a.minute < b.minute; });
            ImGui::TextDisabled("Each lasts until the next time (past midnight too). Sleep at home: in their bed.");
            // lines
            ImGui::SeparatorText("What they say");
            auto questName = [&](const std::string& id) { const QuestDef* q = questBook.find(id); return q ? q->name : id; };
            auto stepLabel = [&](const std::string& quest, int st) -> std::string {   // (a step: how many objectives are done - "on objective N+1: ...")
                if (st == kQuestAnyStep) return "any step"; if (st == kQuestNotStarted) return "not started"; if (st == kQuestDone) return "done";
                const QuestDef* q = questBook.find(quest); std::string t = "on objective " + std::to_string(st + 1);
                if (q && st >= 0 && st < (int)q->objectives.size() && !q->objectives[st].text.empty()) t += ": " + q->objectives[st].text;
                return t;
            };
            auto stepCombo = [&](const char* id, const std::string& quest, int& st, bool named) {   // named: any step / not started / done too
                bool ch = false; const QuestDef* q = questBook.find(quest); int n = q ? (int)q->objectives.size() : 0;
                if (ImGui::BeginCombo(id, stepLabel(quest, st).c_str())) {
                    if (named) for (int v : { kQuestAnyStep, kQuestNotStarted, kQuestDone }) if (ImGui::Selectable(stepLabel(quest, v).c_str(), st == v)) { st = v; ch = true; }
                    for (int v = 0; v < std::max(n, 1); v++) if (ImGui::Selectable(stepLabel(quest, v).c_str(), st == v)) { st = v; ch = true; }
                    ImGui::EndCombo();
                }
                return ch;
            };
            auto questCombo = [&](const char* id, std::string& quest, const char* none) {
                bool ch = false;
                if (ImGui::BeginCombo(id, quest.empty() ? none : questName(quest).c_str())) {
                    if (ImGui::Selectable(none, quest.empty())) { quest.clear(); ch = true; }
                    for (const QuestDef& q : questBook.defs) if (ImGui::Selectable(q.name.c_str(), q.id == quest)) { quest = q.id; ch = true; }
                    ImGui::EndCombo();
                }
                return ch;
            };
            del = -1;
            for (size_t i = 0; i < m.lines.size(); i++) {
                NpcLine& l = m.lines[i]; ImGui::PushID(1000 + (int)i);
                ImGui::InputTextMultiline("##lt", &l.text, ImVec2(-40 * ui, 46 * ui)); done();
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("*Words between stars* show bright and bold (places, names, items).");
                ImGui::SameLine(); if (ImGui::SmallButton("x")) del = (int)i;
                int boxes = (int)talkLayout(l.text, [this](const std::string& t, bool k) { return TalkTextWidth(t, k); }, 1260.f - 2 * 84.f).size();
                if (boxes > 1) { ImGui::SameLine(); ImGui::TextDisabled("%d boxes", boxes); }
                int fr[2] = { l.fromMinute / 60, l.toMinute / 60 }; ImGui::SetNextItemWidth(130 * ui);
                if (ImGui::DragInt2("##when", fr, 0.1f, 0, 24, "%d:00")) { l.fromMinute = std::clamp(fr[0], 0, 24) * 60; l.toMinute = std::clamp(fr[1], 0, 24) * 60; } done();
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("From and until which hour they say it (0:00 - 24:00: any time; 22 - 4: through the night).");
                ImGui::SameLine(); ImGui::SetNextItemWidth(160 * ui);
                if (questCombo("##q", l.quest, "(no quest)")) { l.questStep = kQuestAnyStep; save = true; }
                if (!l.quest.empty()) { ImGui::SameLine(); ImGui::SetNextItemWidth(170 * ui); if (stepCombo("##qs", l.quest, l.questStep, true)) save = true; if (ImGui::IsItemHovered()) ImGui::SetTooltip("Said only while the quest is at this point."); }
                ImGui::SameLine(); if (ImGui::Checkbox("first meeting", &l.firstMeeting)) save = true;
                // the answers (up to 4): picked after the line; each can start a quest or tick off an objective, and has a reply
                int adel = -1;
                for (size_t k = 0; k < l.answers.size(); k++) {
                    NpcAnswer& a = l.answers[k]; ImGui::PushID(2000 + (int)k);
                    ImGui::Indent(18 * ui);
                    ImGui::TextDisabled("Answer %d", (int)k + 1); ImGui::SameLine(); ImGui::SetNextItemWidth(-40 * ui); ImGui::InputText("##at", &a.text); done();
                    if (TalkTextWidth(a.text, true) * 0.75f > 500.f - 2 * 34.f) { ImGui::SameLine(); ImGui::TextColored(ImVec4(1, 0.55f, 0.4f, 1), "too long"); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Longer than its plate in the game: the end is cut off."); }
                    ImGui::SameLine(); if (ImGui::SmallButton("x")) adel = (int)k;
                    ImGui::InputTextMultiline("##ar", &a.reply, ImVec2(-40 * ui, 34 * ui)); done(); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Their reply (empty: the talk ends).");
                    static const char* acts[] = { "Nothing else", "Starts a quest", "Ticks off" };
                    int ac = (int)a.act; ImGui::SetNextItemWidth(130 * ui);
                    if (ImGui::Combo("##aa", &ac, acts, 3)) { a.act = (NpcAnswerDo)ac; if (a.act != NpcAnswerDo::None && a.quest.empty()) { a.quest = l.quest; a.step = l.questStep >= 0 ? l.questStep : 0; } save = true; }
                    if (a.act != NpcAnswerDo::None) {
                        ImGui::SameLine(); ImGui::SetNextItemWidth(160 * ui); if (questCombo("##aq", a.quest, "(pick a quest)")) save = true;
                        if (a.act == NpcAnswerDo::NextStep && !a.quest.empty()) { ImGui::SameLine(); ImGui::SetNextItemWidth(170 * ui); if (stepCombo("##as", a.quest, a.step, false)) save = true;
                            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Ticks off this objective (shown only while the quest is on it)."); }
                        if (a.act == NpcAnswerDo::StartQuest && ImGui::IsItemHovered()) ImGui::SetTooltip("Shown only until the quest has started.");
                    }
                    ImGui::Unindent(18 * ui); ImGui::PopID();
                }
                if (adel >= 0) { l.answers.erase(l.answers.begin() + adel); save = true; }
                if (l.answers.size() < 4) { ImGui::Indent(18 * ui); if (ImGui::SmallButton("+ Add an answer")) { NpcAnswer a; a.quest = l.quest; a.step = l.questStep >= 0 ? l.questStep : 0; l.answers.push_back(a); save = true; } ImGui::Unindent(18 * ui); }
                ImGui::Separator();
                ImGui::PopID();
            }
            if (del >= 0) { m.lines.erase(m.lines.begin() + del); save = true; }
            if (ImGui::Button("+ Add a line")) { m.lines.push_back(NpcLine{}); save = true; }
            // swallowed
            ImGui::SeparatorText("Swallowed");
            int f = (int)m.fear; const char* fears[(int)NpcFear::COUNT]; for (int k = 0; k < (int)NpcFear::COUNT; k++) fears[k] = npcFearName((NpcFear)k);
            Prop("Caught"); if (ImGui::Combo("##fear", &f, fears, (int)NpcFear::COUNT)) { m.fear = (NpcFear)f; save = true; }
            if (bm != meshModels.end() && m.fear != NpcFear::Own) {
                Prop("Held from");
                if (ImGui::BeginCombo("##fclip", m.fearClip.empty() ? "(the default for it)" : m.fearClip.c_str())) {
                    if (ImGui::Selectable("(the default for it)", m.fearClip.empty())) { m.fearClip.clear(); save = true; }
                    for (const AnimClip& c : bm->second.clips) if (ImGui::Selectable(c.name.c_str(), c.name == m.fearClip)) { m.fearClip = c.name; m.fearAt = std::min(m.fearAt, c.length); save = true; }
                    ImGui::EndCombo();
                }
                int ci = bm->second.findClip(m.fearClip);
                if (ci >= 0) { Prop("At"); ImGui::SliderFloat("##fat", &m.fearAt, 0, bm->second.clips[ci].length, "%.2f s"); done(); ImGui::SameLine(); if (ImGui::SmallButton("Show the pose")) NpcShowInViewer(m, true); }
            }
            ImGui::TextDisabled("When the dark takes their place they freeze like this. Twitching, moving while\nunseen and the flames come with the swallowed step.");
        } else ImGui::TextDisabled("Pick an NPC on the left, or make one with New.");
        ImGui::EndChild();
        ImGui::End();
        if (save) NpcsSave();
    }

// ---------------------------------------------------------------- in play: each NPC at their place (a jump when their day moves on: walking comes later)
void App::NpcsStep(double dt) {
        if (!playMode) { npcRt.clear(); return; }
        bool same = npcRtWorld == CurrentWorld() && npcRt.size() == npcs.npcs.size();
        for (size_t i = 0; same && i < npcRt.size(); i++) same = npcRt[i].id == npcs.npcs[i].id;
        if (!same) { npcRt.clear(); npcRt.resize(npcs.npcs.size()); for (size_t i = 0; i < npcRt.size(); i++) npcRt[i].id = npcs.npcs[i].id; npcRtWorld = CurrentWorld(); assignBeds(npcs, mapNotes, objects, CurrentWorld()); }   // (one sleeper a bed, as the window shows it)
        npcTick++; int minute = NpcMinuteNow();
        double reach = std::max(48.0, (double)settings.renderDistance * CS);   // (posed within the view distance; farther ones keep their last pose)
        const PlayerRules& pr = game.player;
        std::map<int, int> inArea; bool doorsFound = false; std::vector<Box3> doorBoxes;   // (doors: found once a frame, when someone wanders)   // (how many NPCs this hour sends to each area so far: each gets their own place there)
        for (size_t i = 0; i < npcRt.size(); i++) {
            const NpcDef& n = npcs.npcs[i]; NpcRt& r = npcRt[i];
            if (!n.world.empty() && n.world != CurrentWorld()) { r.placed = false; continue; }   // (they live in another world)
            std::string bm = meshModels.count(n.bodyModel) ? n.bodyModel : game.player.bodyModel;   // (their body model gone: the hero's, so they still appear)
            auto mi = meshModels.find(bm); if (mi == meshModels.end()) { r.placed = false; continue; }
            if (r.model != bm) { r.model = bm; r.placed = false; r.tryIn = 0; }
            const MeshModel& m = mi->second;
            const NpcRoutineEntry* e = routineAt(n, minute);
            int area = e && e->place.areaId && !e->place.spotId ? e->place.areaId : (!e || (!e->place.areaId && !e->place.spotId)) ? n.homeArea : 0;
            int slot = area ? inArea[area]++ : 0;
            bool talking = talk.on && talk.npc == (int)i;
            if (talking && r.placed && !r.at.lying && (r.at.act == NpcActivity::Stand || r.at.act == NpcActivity::Wander)) {   // talking: they turn to face him (sitting and working ones stay at their spot)
                double want = std::atan2(player.feet.x - r.pos.x, player.feet.z - r.pos.z) * 180 / 3.14159265358979 + pr.bodyTurn;
                double d = std::fmod(want - r.yaw + 540.0, 360.0) - 180, stepDeg = 270 * dt; r.yaw += std::clamp(d, -stepDeg, stepDeg);
            }
            if (r.tryIn > 0 && e == r.entry && r.model == bm) r.tryIn -= dt;
            else if ((!r.placed || e != r.entry) && !(talking && r.placed)) {   // (their day moved on, or not placed yet: to the new place; not while talking)
                r.entry = e; r.at = npcPlaceAt(n, minute, mapNotes, objects, slot); r.placed = false; r.tryIn = 0.5;   // (no place, or its floor not loaded yet: tried again twice a second - it looks at files and beds)
                r.skin = NpcSkin(n); r.sleepClip = r.at.lying ? m.findClip("sleep_loop") : -1;   // (looked up here, not every frame: the files' times)
                if (!r.at.ok) continue;
                r.scale = pr.bodyScale > 0 ? pr.bodyScale : std::max(0.3f, pr.height) / std::max(0.05, m.sy);
                V3 p = r.at.pos;
                if (std::isnan(p.y)) {   // an area: the floor there nearest its beds' height (a house's floor, not its roof), else the hero's (not loaded yet: tried again soon)
                    double ref = player.feet.y;
                    for (const MapArea& a : mapNotes.areas) if (a.id == area) { std::vector<uint32_t> bs = bedsInArea(a, objects); for (const WorldObject& o : objects) if (!bs.empty() && o.id == bs[0]) ref = o.pos.y + 0.5; }
                    double fy = 0;
                    if (!npcFloorNear((int)std::floor(p.x), (int)std::floor(p.z), ref, [&](int x, int y, int z) { return SolidAt(x, y, z); }, 48, fy)) continue;
                    p.y = fy;
                }
                double bt = pr.bodyTurn; r.pitch = r.roll = 0;
                if (r.at.lying && r.sleepClip >= 0) r.yaw = r.at.yawDeg + bt;   // (Lorey's sleep clip lies down itself: its root on the lie point)
                else if (r.at.lying) {   // on their back, the head toward the bed's facing: hips on the lie point (as the bed's ghost figure shows)
                    double a = r.at.yawDeg * 3.14159265358979 / 180, h = m.sy * r.scale; V3 f{ std::sin(a), 0, std::cos(a) };
                    r.yaw = r.at.yawDeg + 180 + bt;
                    double c = std::cos(bt * 3.14159265358979 / 180), s = std::sin(bt * 3.14159265358979 / 180);
                    if (std::fabs(c) >= std::fabs(s)) r.pitch = c > 0 ? 90 : -90; else r.roll = s > 0 ? 90 : -90;   // (the model's front turned up, whichever way it was made)
                    p = p - f * (h * 0.5); p.y += 0.12;   // (the body's middle on the line, not its back)
                } else r.yaw = r.at.yawDeg + bt;
                r.pos = p; r.placed = true; r.tryIn = 0; r.anim = HeroState{};
                r.walking = false; r.waitT = 1.0 + (double)(i % 4); r.seed = (uint32_t)(i * 7919 + 1); r.floorY = (int)std::floor(p.y + 0.01); r.wanderArea = r.at.lying ? 0 : area;
            }
            if (!r.placed) continue;
            V3 d = r.pos - player.feet; if (r.posed && d.x * d.x + d.z * d.z > reach * reach) continue;
            if (r.at.act == NpcActivity::Wander && r.wanderArea && !talking) {   // wandering: straight strolls to spots inside their area, on their floor, waiting 2 - 6 s between
                const MapArea* wa = nullptr; for (const MapArea& a : mapNotes.areas) if (a.id == r.wanderArea) wa = &a;
                if (wa) {
                    if (!doorsFound) { doorsFound = true; for (const WorldObject& o : objects) if (o.kind == ObjKind::Door) if (FrameRef f = ModelOf(o)) doorBoxes.push_back(objectBounds(o, *f)); }
                    auto solidW = [&](int x, int y, int z) {   // (blocks, and doors: they don't open them yet)
                        if (SolidAt(x, y, z)) return true;
                        for (const Box3& b : doorBoxes) if (x + 1 > b.lo.x && x < b.hi.x && y + 1 > b.lo.y && y < b.hi.y && z + 1 > b.lo.z && z < b.hi.z) return true;
                        return false;
                    };
                    auto rest = [&]() { r.walking = false; uint32_t h = ++r.seed * 2654435761u; r.waitT = 2.0 + 4.0 * ((h >> 8) & 0xFFFF) / 65535.0; };
                    if (!r.walking) { r.waitT -= dt; if (r.waitT <= 0) { r.target = npcWanderTarget(*wa, ++r.seed); r.walking = true; } }
                    else {
                        double dx = r.target.x - r.pos.x, dz = r.target.z - r.pos.z, dist = std::sqrt(dx * dx + dz * dz);
                        if (dist < 0.3) rest();
                        else {
                            double want = std::atan2(dx, dz) * 180 / 3.14159265358979 + pr.bodyTurn, dd = std::fmod(want - r.yaw + 540.0, 360.0) - 180, stepDeg = 270 * dt;
                            r.yaw += std::clamp(dd, -stepDeg, stepDeg);
                            if (std::fabs(dd) < 60) {   // (facing about the right way: step along where they face)
                                double f = (r.yaw - pr.bodyTurn) * 3.14159265358979 / 180, fx = std::sin(f), fz = std::cos(f), st = std::min(1.4 * dt, dist);
                                double nx = r.pos.x + fx * st, nz = r.pos.z + fz * st, hh = std::max(1.0, m.sy * r.scale);   // (their body: the hero's half width, their height; furniture counts)
                                if (!npcStepOk(*wa, r.pos.x + fx * 0.4, r.pos.z + fz * 0.4, r.floorY, solidW, 0.3) || !npcStepOk(*wa, nx, nz, r.floorY, solidW, 0.3) || !world->boxFree(V3{ nx, (double)r.floorY, nz }, 0.3, hh)) rest();
                                else { r.pos.x = nx; r.pos.z = nz; }
                            }
                        }
                    }
                }
            }
            // the pose: idle from the hero's animator; asleep: the model's sleep_loop when it has one, else the idle pose (laid down by the drawing)
            // (near and in view every frame; farther away, or behind the camera, less often - with the time since then)
            r.owed += dt; { V3 cd = r.pos - camPos; double away = std::sqrt(dot(cd, cd)); int every = away > 8 && dot(cd, camFwdNow) < 0 ? 12 : away > 96 ? 6 : away > 40 ? 3 : 1;
                if (r.posed && every > 1 && (npcTick + (int)i) % every != 0) continue; }
            const double pdt = std::min(r.owed, 0.25); r.owed = 0;
            std::vector<double> pose; int sc = r.sleepClip;
            if (sc >= 0) { float L = std::max(0.01f, m.clips[sc].length); pose = m.pose(sc, std::fmod((float)animTime + (float)i * 0.37f, L)); }
            else { HeroInput hi; hi.onGround = true; hi.dt = (float)pdt; hi.pxBlocks = r.scale / 16.0; if (r.walking && !talking) { hi.fwd = 1.4; hi.moveInput = true; } pose = heroPose(m, heroClips, r.anim, hi); }
            if (pose.empty()) pose = m.pose(-1, 0);
            UploadMeshVerts(r.gpu, m, m.posedFrom(pose), NpcLook(n, m)); r.gpu.mesh = true;
            r.gpu.tex = r.skin ? r.skin : GpuModel(r.model).tex;
            r.posed = true;
        }
    }
int App::NpcMinuteNow() const { return (int)std::floor(std::fmod(std::fmod((double)settings.timeOfDay, 24.0) + 24.0, 24.0) * 60); }
void App::DrawNpcs(int pass, V3 cam) {
        if (!playMode) return;
        for (size_t i = 0; i < npcRt.size() && i < npcs.npcs.size(); i++) {
            const NpcRt& r = npcRt[i]; if (!r.placed || !r.posed) continue;
            WorldObject at; at.model = r.model; at.kind = ObjKind::Prop; at.pos = r.pos; at.yaw = r.yaw; at.pitch = r.pitch; at.roll = r.roll; at.scale = r.scale;
            DrawObject(at, pass, cam, &r.gpu);
        }
    }
