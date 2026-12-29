// app_hud.cpp : part of App (app.h)
#include "app.h"
















void App::MakeTarget(HudTarget& t, int w, int h, ComPtr<ID3D11DepthStencilView>* dsvOut, bool mips) {
        if (t.w == w && t.h == h && t.rtv) return;
        if (t.srv) retired.push_back(t.srv);
        D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)w; d.Height = (UINT)h; d.MipLevels = mips ? 0 : 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        if (mips) d.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;   // smaller and smaller copies: the plane's glow is made from them
        t.tex.Reset(); t.rtv.Reset(); t.srv.Reset(); HR(dev->CreateTexture2D(&d, nullptr, &t.tex));
        D3D11_RENDER_TARGET_VIEW_DESC rd{}; rd.Format = d.Format; rd.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D; rd.Texture2D.MipSlice = 0;
        HR(dev->CreateRenderTargetView(t.tex.Get(), &rd, &t.rtv)); HR(dev->CreateShaderResourceView(t.tex.Get(), nullptr, &t.srv));
        d.MipLevels = 1; d.MiscFlags = 0;
        t.w = w; t.h = h;
        if (dsvOut) { d.Format = DXGI_FORMAT_D32_FLOAT; d.BindFlags = D3D11_BIND_DEPTH_STENCIL; ComPtr<ID3D11Texture2D> dt; HR(dev->CreateTexture2D(&d, nullptr, &dt)); dsvOut->Reset(); HR(dev->CreateDepthStencilView(dt.Get(), nullptr, dsvOut->GetAddressOf())); }
    }
















bool App::DragV3(const char* label, V3& v, float speed, const char* fmt) {
        float f[3] = { (float)v.x, (float)v.y, (float)v.z }; Prop(label);
        if (ImGui::DragFloat3((std::string("##") + label).c_str(), f, speed, 0, 0, fmt)) { v = { f[0], f[1], f[2] }; return true; } return false;
    }




void App::PlayerEditor() {   // the Player window: the hero's body and moves, his sounds, the soundtrack, what blocks sound like
        if (!playerEdOpen) return;
        const ImGuiViewport* mv = ImGui::GetMainViewport();
        ImGui::SetNextWindowSize(ImVec2(mv->WorkSize.x * 0.6f, mv->WorkSize.y * 0.8f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImVec2(mv->WorkPos.x + mv->WorkSize.x * 0.5f, mv->WorkPos.y + mv->WorkSize.y * 0.5f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
        if (focusPlayerEd) { ImGui::SetNextWindowFocus(); focusPlayerEd = false; }
        if (!ImGui::Begin("Player", &playerEdOpen)) { ImGui::End(); return; }
        if (ImGui::BeginTabBar("##player", ImGuiTabBarFlags_TabListPopupButton | ImGuiTabBarFlags_FittingPolicyScroll)) {
            auto want = [&](const char* t) { if (playerTabWant != t) return (ImGuiTabItemFlags)ImGuiTabItemFlags_None; playerTabWant.clear(); return (ImGuiTabItemFlags)ImGuiTabItemFlags_SetSelected; };   // (opened from the Game menu; the little arrow at the left lists every tab)
            if (ImGui::BeginTabItem("Body and movement")) { ImGui::BeginChild("body"); BodyTab(); ImGui::EndChild(); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Weapons")) { ImGui::BeginChild("weapons"); WeaponsTab(); ImGui::EndChild(); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Playtest gear")) { PlayGearTab(); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Sounds")) { SoundsTab(); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Animation sounds", nullptr, want("Animation sounds"))) { ClipSoundsTab(); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Echo", nullptr, want("Echo"))) { RoomTab(); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Soundtrack")) { SoundtrackTab(); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Surfaces")) { SurfacesTab(); ImGui::EndTabItem(); }
            ImGui::EndTabBar();
        }
        ImGui::End();
    }

void App::BodyTab() {
        PlayerRules& r = game.player; bool ch = false;
        auto sl = [&](const char* l, float* v, float a, float b, const char* f) { Prop(l); ImGui::PushID(l); ch |= ImGui::SliderFloat("##v", v, a, b, f); ImGui::PopID(); };
        ImGui::SeparatorText("Body");
        float hb = r.height; sl("Height", &r.height, 0.3f, 6, "%.2f blocks");
        if (r.height != hb && hb > 0) r.eyeHeight = std::min(r.height - 0.05f, r.eyeHeight * r.height / hb);   // the eyes stay at the same place on the body
        sl("Width", &r.width, 0.2f, 4, "%.2f blocks");
        sl("Eye height", &r.eyeHeight, 0.1f, std::max(0.15f, r.height - 0.02f), "%.2f blocks");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Where his head is: the camera looks at it from behind and above.");
        sl("Steps up by itself", &r.stepHeight, 0, 2, "%.2f blocks");
        Hint("Fits through gaps at least %.2f wide and %.2f tall.", r.width, r.height);
        ImGui::SeparatorText("Moving");
        sl("Walk speed", &r.walkSpeed, 1, 15, "%.1f blocks/s");
        Prop("Can sprint (Ctrl)"); ch |= ImGui::Checkbox("##sprint", &r.canSprint);
        if (r.canSprint) sl("Sprint speed", &r.sprintSpeed, 1, 25, "%.1f blocks/s");
        sl("Gets up to speed in", &r.accelTime, 0, 1, "%.2f s");
        sl("Stops in", &r.stopTime, 0, 1, "%.2f s");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("How long the hero takes to stop when you let go (0: at once). A little makes him feel heavy and smooth.");
        sl("Steering in the air", &r.airControl, 0, 1, "%.2f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("1: steer and stop in the air as on the ground. Lower: jumps keep their momentum.");
        sl("Jump height", &r.jumpHeight, 0.3f, 8, "%.2f blocks");
        sl("Crouched: height", &r.crouchHeight, 0.3f, 1, "%.2f of his height");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("How tall he is crouched (his collision): Lorey's crouch clips are about 0.83.\nUnder a ceiling lower than his height he stays crouched until there is room.");
        sl("Targeting: speed", &r.targetSpeed, 0.1f, 6, "%.2f blocks/s");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("With the target button held (Zelda style, right mouse button by default) he faces where the camera looks:\nsideways keys strafe, back walks backwards, and Dodge rolls to the side. This is how fast he moves then.\nThe clips' own speeds at 1.8 blocks tall: strafe 0.59, walk_back 0.84 (the feet keep up at any speed).");
        sl("Crouched: speed", &r.crouchSpeed, 0.1f, 5, "%.2f blocks/s");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("0.64: the crouch_walk clip's own speed at 1.8 blocks tall (11.3 px/s).");
        ImGui::SeparatorText("Stamina and mana (the HUD's bars)");
        sl("Stamina", &r.maxStamina, 10, 500, "%.0f");
        sl("Comes back", &r.staminaRegen, 1, 200, "%.0f a second");
        sl("... after a pause of", &r.staminaDelay, 0, 3, "%.2f s");
        Prop("Out of stamina: no actions"); ch |= ImGui::Checkbox("##stlim", &r.staminaLimits);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("With none left: no rolls, attacks or jumps, and no sprinting until a fifth is back (the Souls way).\nOff: the bar is only shown.");
        if (ImGui::TreeNode("What each action costs")) {
            sl("Roll", &r.costRoll, 0, 100, "%.0f"); sl("Backstep", &r.costBackstep, 0, 100, "%.0f");
            sl("Light attack", &r.costLight, 0, 100, "%.0f"); sl("Heavy attack", &r.costHeavy, 0, 100, "%.0f"); sl("Shield bash", &r.costBash, 0, 100, "%.0f");
            sl("Jump", &r.costJump, 0, 100, "%.0f"); sl("Sprinting", &r.costSprint, 0, 100, "%.0f a second");
            Hint("Blocking slows it coming back (40%%).");
            ImGui::TreePop();
        }
        sl("Mana", &r.maxMana, 0, 500, "%.0f");
        Hint("Nothing spends mana yet: its bar shows it full until there is magic.");
        sl("Gravity", &r.gravity, 4, 80, "%.0f");
        ImGui::SeparatorText("His body model");
        Prop("Model"); if (ImGui::BeginCombo("##bdm", r.bodyModel.empty() ? "(none)" : r.bodyModel.c_str())) {
            if (ImGui::Selectable("(none)", r.bodyModel.empty())) { r.bodyModel.clear(); ch = true; }
            for (auto& kv : meshModels) if (!IsBuiltin(kv.first) && !kv.second.parts.empty() && ImGui::Selectable(kv.first.c_str(), r.bodyModel == kv.first)) { r.bodyModel = kv.first; ch = true; }
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("An imported model with bones (a Blockbench .bbmodel or an FBX): the hero animator plays its clips by what he does.");
        if (!r.bodyModel.empty() && meshModels.count(r.bodyModel)) {
            if (ImGui::Button("Import a newer version...")) ReimportModel(r.bodyModel);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Lorey's next file (a new .bbmodel or .fbx) for this same body: it keeps its name, so the\nweapons, training dummies and settings stay as they are.");
        }
        if (!r.bodyModel.empty()) LanternUI(ch);
        if (!r.bodyModel.empty()) {
            GpuModel(r.bodyModel); auto mi = meshModels.find(r.bodyModel);
            sl("Size", &r.bodyScale, 0, 3, r.bodyScale <= 0 ? "as tall as the hero" : "%.2f");
            sl("Faces", &r.bodyTurn, -180, 180, "%.0f degrees");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("180 for a model whose front is its own -z (as most imported characters).");
            sl("Head follows", &r.headFollow, 0, 1, r.headFollow <= 0 ? "not at all" : "%.2f");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("How much his head turns to where the camera looks. Locked on he always watches the enemy.");
            if (mi != meshModels.end() && !mi->second.looks.empty()) {   // Lorey's hair styles (hair_<style>_... cubes in the head)
                const MeshModel& hm = mi->second; std::string own = hm.lookOn ? hm.looks[hm.lookOn - 1] : "none";
                Prop("Hair"); if (ImGui::BeginCombo("##hair", r.hairStyle.empty() ? ("as the file shows it (" + own + ")").c_str() : r.hairStyle.c_str())) {
                    if (ImGui::Selectable(("as the file shows it (" + own + ")").c_str(), r.hairStyle.empty())) { r.hairStyle.clear(); ch = true; }
                    for (const std::string& s : hm.looks) if (ImGui::Selectable(s.c_str(), r.hairStyle == s)) { r.hairStyle = s; ch = true; }
                    ImGui::EndCombo();
                }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("His hair style: the model's hair_<style>_... cubes. A helmet hides it in the game.");
            }
            if (mi != meshModels.end() && ImGui::TreeNode("The clips the hero animator looks for")) {   // which of them the model has
                const HeroClips& hc = heroClips; const MeshModel& m = mi->second;
                const std::pair<const char*, const std::string*> want[] = { { "Standing", &hc.idle }, { "Walking", &hc.walk }, { "Running", &hc.run }, { "Sprinting (Sprint held)", &hc.sprint }, { "Walking back (locked on)", &hc.walkBack },
                    { "Strafing left", &hc.strafeLeft }, { "Strafing right", &hc.strafeRight }, { "Crouching", &hc.crouchIdle }, { "Crouch walking", &hc.crouchWalk }, { "Crouching down", &hc.crouchEnter }, { "Standing up", &hc.crouchExit },
                    { "Jump: wind-up", &hc.jumpStart }, { "Jump: rising", &hc.jumpRise }, { "Jump: falling", &hc.jumpFall }, { "Jump: landing", &hc.jumpLand },
                    { "Roll forward", &hc.rollForward }, { "Roll left", &hc.rollLeft }, { "Roll right", &hc.rollRight }, { "Backstep (Dodge + Back, targeting)", &hc.dodgeBack }, { "Ledge: grab", &hc.ledgeGrab }, { "Ledge: hang", &hc.ledgeHang }, { "Ledge: climb up", &hc.ledgeClimb } };
                int have = 0; for (auto& w : want) have += m.findClip(*w.second) >= 0;
                ImGui::TextDisabled("%d of %d found in the model", have, (int)(sizeof want / sizeof want[0]));
                for (auto& w : want) { bool ok = m.findClip(*w.second) >= 0; ImGui::TextColored(ok ? ImVec4(0.5f, 0.9f, 0.55f, 1) : ImVec4(0.95f, 0.5f, 0.4f, 1), "%s  %s", ok ? "ok" : "--", w.first); ImGui::SameLine(); ImGui::TextDisabled("\"%s\"", w.second->c_str()); }
                Hint("A missing one: that move plays the nearest clip it has (or the plain pose). Name them like this in Blockbench.");
                ImGui::SeparatorText("Moving with weapons drawn");   // (Lorey's v26: ss_ and sw_ + each base name, and walk_guard)
                for (const char* pre : { "ss_", "sw_", "gs_", "st_", "wd_", "bow_" }) {
                    int n = 0, total = 0; std::string missing;
                    for (auto& w : want) { if (w.second->rfind("ledge", 0) == 0) continue; total++; if (m.findClip(pre + *w.second) >= 0) n++; else if (missing.size() < 80) missing += (missing.empty() ? "" : ", ") + std::string(pre) + *w.second; }
                    total++; if (m.findClip(std::string(pre) + "walk_guard") >= 0) n++; else if (missing.size() < 80) missing += (missing.empty() ? "" : ", ") + std::string(pre) + "walk_guard";
                    bool used = heroHasWeaponMoves(m, pre);
                    ImGui::TextColored(used ? ImVec4(0.5f, 0.9f, 0.55f, 1) : ImVec4(0.95f, 0.5f, 0.4f, 1), "%s  %s: %d of %d%s", used ? "ok" : "--", std::strcmp(pre, "ss_") == 0 ? "Sword and shield (ss_)" : std::strcmp(pre, "sw_") == 0 ? "Sword alone (sw_)" : std::strcmp(pre, "gs_") == 0 ? "Greatsword (gs_)" : std::strcmp(pre, "st_") == 0 ? "Staff (st_)" : std::strcmp(pre, "wd_") == 0 ? "Wand (wd_)" : "Bow (bow_)", n, total, used ? "" : " - the base clips play");
                    if (!missing.empty() && n > 0) { ImGui::SameLine(); ImGui::TextDisabled("missing: %s", missing.c_str()); }
                }
                Hint("With the weapons drawn each move plays its ss_ / sw_ clip (Lorey's v26). Not locked on he carries them relaxed (ss_idle); locked on: ss_guard, ss_walk_guard, ss_walk_back, ss_strafe_*.");
                ImGui::SeparatorText("Sword and shield, finishers");   // (Lorey's ss_* and fin_* clips: missing ones mean that move can't play)
                std::vector<std::pair<std::string, std::string>> fight = { { "Guard stance", combatClips.guard }, { "Block", combatClips.block }, { "Block: hit", combatClips.blockHit }, { "Parry", combatClips.parry }, { "Parry: recover", combatClips.parryRecover } };
                for (int k = 1; k < (int)Move::COUNT; k++) { const MoveClips& mc2 = combatClips.move[k]; for (const std::string* n : { &mc2.windup, &mc2.strike, &mc2.recover }) fight.push_back({ moveName((Move)k), *n }); }
                fight.push_back({ "Stunned (the victim, before a finisher)", "enemy_stunned" });
                if (!finishersLoaded) LoadFinisherData();
                for (const FinisherDef& fd : finishers) { fight.push_back({ std::string("Finisher: ") + fd.name + " (hero)", fd.hero }); fight.push_back({ std::string("Finisher: ") + fd.name + " (victim)", fd.victim }); }
                int fh = 0; for (auto& f : fight) fh += m.findClip(f.second) >= 0;
                ImGui::TextDisabled("%d of %d found in the model", fh, (int)fight.size());
                for (auto& f : fight) { bool ok = m.findClip(f.second) >= 0; ImGui::TextColored(ok ? ImVec4(0.5f, 0.9f, 0.55f, 1) : ImVec4(0.95f, 0.5f, 0.4f, 1), "%s  %s  (%s)", ok ? "ok" : "--", f.first.c_str(), f.second.c_str()); }
                if (!finishersFile.empty()) { int cams = 0; for (const FinisherDef& fd : finishers) cams += !fd.camera.empty(); ImGui::TextColored(ImVec4(0.5f, 0.9f, 0.55f, 1), "ok  Finisher data: %s (%d with their own camera, timing and blood)", finishersFile.c_str(), cams); }
                else ImGui::TextColored(ImVec4(0.95f, 0.5f, 0.4f, 1), "--  Finisher data: put Lorey's newest finishers json (finishers_v38.json) into the project folder%s%s", finishersError.empty() ? "" : " - ", finishersError.c_str());
                if (ImGui::SmallButton("Pick the finisher data file...")) PickFinisherData();
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Lorey's finishers_v22.json: its camera, hit stops, slow motion, shakes, flashes and blood.\nIt is copied into the project folder, where the game reads it.");
                ImGui::SameLine(); if (ImGui::SmallButton("Read it again")) LoadFinisherData();
                Hint("The finisher clips come with Lorey's body_animations_v22 or newer. The training dummy uses this same model, so it has the victim clips when the hero has his.");
                ImGui::TreePop();
            }
        }
        ImGui::SeparatorText("Health and dying");
        sl("Health", &r.maxHealth, 1, 500, "%.0f");
        sl("Lava damage", &r.lavaDamage, 0, 200, "%.0f per second");
        sl("Fall damage", &r.fallDamage, 0, 50, r.fallDamage <= 0 ? "off" : "%.0f per block (after 4)");
        sl("Death below height", &r.voidDepth, -512, 0, "y = %.0f");
        sl("Respawn after", &r.respawnDelay, 0, 10, "%.1f s");
        ImGui::Spacing();
        if (ImGui::Button("Reset all of this")) { r = PlayerRules{}; ch = true; }
        if (ch) game.save(gamePath);
        Hint("Saved by itself. Press F5 to try it.");
    }












































void App::WeaponsTab() {   // (moved: a weapon or shield is made in the Item maker now, its model and where it sits with the item's numbers)
        Hint("Weapons, shields and bows are made in the Item maker now: each weapon or shield item has its own model, where it sits in his hand and put away, its grip and blade, and its numbers.");
        if (ImGui::Button("Open the Item maker")) { itemsWin = true; itemsFilter = 1; }
        Hint("What he wears and carries in a play test is in the Playtest gear tab.");
    }

void App::PlayGearTab() {   // what he wears when you press Play in the editor: every slot, and a picture of him in it
        const float ui = settings.uiScale; PlayGear& g = game.playGear; bool ch = false; static const char* const names[(int)EquipSlot::Count] = { "Helmet", "Chest", "Hands", "Legs", "Feet", "Ring 1", "Ring 2", "Ring 3", "Weapon", "Shield or focus" };
        const float picW = std::clamp(ImGui::GetContentRegionAvail().x * 0.38f, 180 * ui, 420 * ui); ImGui::BeginChild("##pgl", ImVec2(ImGui::GetContentRegionAvail().x - picW - 8 * ui, 0));
        int how = g.on ? 1 : 0; if (ImGui::RadioButton("Start like a new game", &how, 0)) { g.on = false; ch = true; } ImGui::SameLine(); if (ImGui::RadioButton("Wear what is picked here", &how, 1)) { g.on = true; ch = true; }
        Hint("For play tests from the editor only. A new game and a saved one keep their own gear, and so does the finished game.");
        if (skillWeb.on()) { if (ImGui::Checkbox("All finished skills lit (no vows)", &g.skills)) ch = true; if (ImGui::IsItemHovered()) ImGui::SetTooltip("Off: he starts at the Swordsman's beginning with 5000 Lumen, and lights them anywhere in the menu's Skills tab.\nIn a real journey he needs a shrine or a lit beacon for that."); }
        auto fits = [&](int s) { std::vector<const ItemDef*> v; for (const ItemDef& d : items.defs) if (slotTakes((EquipSlot)s, d.kind)) v.push_back(&d); return v; };
        auto line = [](const ItemDef& d) { char b[96] = ""; if (d.st.damage > 0) snprintf(b, sizeof b, "damage %.0f", d.st.damage); else if (d.st.block > 0) snprintf(b, sizeof b, "blocks %.0f %%", d.st.block); else if (d.st.armor > 0) snprintf(b, sizeof b, "armor %.0f", d.st.armor); return std::string(b); };
        // a whole set at once: the pieces that share a picture
        std::map<std::string, std::vector<const ItemDef*>> sets; for (const ItemDef& d : items.defs) if (!d.skin.empty()) for (int s = 0; s < 5; s++) if (slotTakes((EquipSlot)s, d.kind)) sets[d.skin].push_back(&d);
        Prop("A whole set"); if (ImGui::BeginCombo("##pgset", "pick a set ...")) {
            if (ImGui::Selectable("(no armor)")) { for (int s = 0; s < 5; s++) g.eq.slot[s].clear(); g.on = ch = true; }
            for (const auto& kv : sets) { std::string nm = kv.first; if (const size_t dot = nm.find_last_of('.'); dot != std::string::npos) nm.resize(dot); nm += "  (" + std::to_string(kv.second.size()) + (kv.second.size() == 1 ? " piece)" : " pieces)"); ImGui::PushID(kv.first.c_str());
                if (ImGui::Selectable(nm.c_str())) { for (int s = 0; s < 5; s++) { g.eq.slot[s].clear(); for (const ItemDef* d : kv.second) if (g.eq.slot[s].empty() && slotTakes((EquipSlot)s, d->kind)) g.eq.slot[s] = d->id; } g.on = ch = true; } ImGui::PopID(); }
            ImGui::EndCombo();
        }
        auto row = [&](int s) {
            const ItemDef* now = items.find(g.eq.slot[s]); if (now && !slotTakes((EquipSlot)s, now->kind)) now = nullptr; const std::vector<const ItemDef*> v = fits(s); ImGui::PushID(s); Prop(names[s]);
            const float h = ImGui::GetFrameHeight(); const ImVec2 p = ImGui::GetCursorScreenPos(); ImDrawList* dl = ImGui::GetWindowDrawList(); dl->AddRectFilled(p, ImVec2(p.x + h * 1.5f, p.y + h * 1.5f), IM_COL32(0, 0, 0, 90)); if (now) MenuItemIcon(dl, *now, ImVec2(p.x + 3, p.y + 3), ImVec2(p.x + h * 1.5f - 3, p.y + h * 1.5f - 3)); ImGui::Dummy(ImVec2(h * 1.5f, h * 1.5f)); ImGui::SameLine();
            ImGui::BeginGroup(); ImGui::SetNextItemWidth(-1);
            if (v.empty()) { if (ImGui::Button("None yet: open the Item maker")) itemsWin = true; }
            else if (ImGui::BeginCombo("##it", now ? now->name.c_str() : "(nothing)")) {
                if (ImGui::Selectable("(nothing)", !now)) { g.eq.slot[s].clear(); g.on = ch = true; }
                for (const ItemDef* d : v) { ImGui::PushID(d->id.c_str()); const std::string more = line(*d); if (ImGui::Selectable((d->name + (more.empty() ? "" : "   (" + more + ")")).c_str(), d == now)) { g.eq.slot[s] = d->id; g.on = ch = true; } ImGui::PopID(); }
                ImGui::EndCombo();
            }
            if (now) ImGui::TextDisabled("%s", line(*now).c_str()); ImGui::EndGroup(); ImGui::PopID();
        };
        ImGui::SeparatorText("In his hands"); row((int)EquipSlot::Weapon); row((int)EquipSlot::Support);
        ImGui::SeparatorText("Armor"); for (int s = 0; s < 5; s++) row(s);
        ImGui::SeparatorText("Rings"); for (int s = 5; s < 8; s++) row(s);
        ImGui::SeparatorText("So you can try it"); if (ImGui::Checkbox("Strong enough to use and carry all of it", &g.strong)) ch = true; if (ImGui::IsItemHovered()) ImGui::SetTooltip("Raises his attributes to what the gear needs, for the play test only.\nOff: he is as weak as a new keeper."); if (ImGui::Checkbox("Arrows with a bow", &g.arrows)) ch = true;
        ImGui::SeparatorText("Weapon models without an item");
        auto pick = [&](const char* label, std::string& e, bool shield) {
            Prop(label);
            if (ImGui::BeginCombo((std::string("##") + label).c_str(), e.empty() ? "(none)" : e.c_str())) {
                if (ImGui::Selectable("(none)", e.empty())) { e.clear(); ch = true; }
                for (const WeaponDef& w : game.weapons) if ((w.kind == WeaponKind::Shield) == shield && ImGui::Selectable(w.name.c_str(), w.name == e)) { e = w.name; ch = true; }
                ImGui::EndCombo();
            }
        };
        pick("Weapon he carries", game.equipSword, false); pick("Shield he carries", game.equipShield, true);
        Hint("Used only while the Weapon (or Shield) above is \"(nothing)\", or its item has no model.");
        ImGui::EndChild(); ImGui::SameLine();
        if (ch) { game.save(gamePath); if (playMode && GearTest()) bag.wear(items, g, false); }   // (playing: at once)
        // him in it; drag to turn him
        ImGui::BeginChild("##pgr", ImVec2(0, 0), true, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse); const ImVec2 sz(std::max(16.f, ImGui::GetContentRegionAvail().x), std::max(16.f, ImGui::GetContentRegionAvail().y)), at = ImGui::GetCursorScreenPos();
        if (!playMode) {
            auto mi = meshModels.find(game.player.bodyModel);
            if (mi == meshModels.end()) Hint("No hero model yet (Body and movement).");
            else {
                bag.startWith(items); if (g.on) bag.wear(items, g, false); gearShow = true; menuHeroOn = true; menuHeroFree = true; menuHeroWant = sz; const double tall = HeroBodyScale() * mi->second.sy; menuHeroCam = heroPictureCamera(tall, std::min(0.8, 1.35 * (double)sz.x / sz.y));
                ImGui::InvisibleButton("##turn", sz); if (ImGui::IsItemActive()) menuHeroYaw = std::remainder(menuHeroYaw - ImGui::GetIO().MouseDelta.x * 0.012f, 6.2831853f);
                if (menuHeroSRV) ImGui::GetWindowDrawList()->AddImage((ImTextureID)(intptr_t)menuHeroSRV.Get(), at, ImVec2(at.x + sz.x, at.y + sz.y));
            }
        } else Hint("Playing: what you pick is on him at once.");
        ImGui::EndChild();
    }
