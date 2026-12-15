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
        if (ImGui::BeginTabBar("##player")) {
            if (ImGui::BeginTabItem("Body and movement")) { ImGui::BeginChild("body"); BodyTab(); ImGui::EndChild(); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Weapons")) { ImGui::BeginChild("weapons"); WeaponsTab(); ImGui::EndChild(); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Sounds")) { SoundsTab(); ImGui::EndTabItem(); }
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
        if (!r.bodyModel.empty()) {
            GpuModel(r.bodyModel); auto mi = meshModels.find(r.bodyModel);
            sl("Size", &r.bodyScale, 0, 3, r.bodyScale <= 0 ? "as tall as the hero" : "%.2f");
            sl("Faces", &r.bodyTurn, -180, 180, "%.0f degrees");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("180 for a model whose front is its own -z (as most imported characters).");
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
                for (const char* pre : { "ss_", "sw_" }) {
                    int n = 0, total = 0; std::string missing;
                    for (auto& w : want) { if (w.second->rfind("ledge", 0) == 0) continue; total++; if (m.findClip(pre + *w.second) >= 0) n++; else if (missing.size() < 80) missing += (missing.empty() ? "" : ", ") + std::string(pre) + *w.second; }
                    total++; if (m.findClip(std::string(pre) + "walk_guard") >= 0) n++; else if (missing.size() < 80) missing += (missing.empty() ? "" : ", ") + std::string(pre) + "walk_guard";
                    bool used = heroHasWeaponMoves(m, pre);
                    ImGui::TextColored(used ? ImVec4(0.5f, 0.9f, 0.55f, 1) : ImVec4(0.95f, 0.5f, 0.4f, 1), "%s  %s: %d of %d%s", used ? "ok" : "--", std::strcmp(pre, "ss_") == 0 ? "Sword and shield (ss_)" : "Sword alone (sw_)", n, total, used ? "" : " - the base clips play");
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
                else ImGui::TextColored(ImVec4(0.95f, 0.5f, 0.4f, 1), "--  Finisher data: put Lorey's finishers_v22.json into the project folder%s%s", finishersError.empty() ? "" : " - ", finishersError.c_str());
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












































void App::WeaponsTab() {   // ZS-Engine: swords, shields and bows - which model, where it sits in his hand and put away, its grip and blade
        bool ch = false; auto& ws = game.weapons; const PlayerRules& r = game.player;
        auto body = meshModels.find(r.bodyModel);
        if (r.bodyModel.empty() || body == meshModels.end()) Hint("Pick his body model first (Body and movement > His body model): weapons hang on its bones.");
        ImGui::SeparatorText("Weapons");
        if (ImGui::BeginListBox("##wl", ImVec2(-FLT_MIN, 6 * ImGui::GetTextLineHeightWithSpacing()))) {
            for (int i = 0; i < (int)ws.size(); i++) {
                std::string lab = ws[i].name + "  (" + weaponKindName(ws[i].kind) + (ws[i].name == game.equipSword || ws[i].name == game.equipShield ? ", carried" : "") + ")";
                ImGui::PushID(i); if (ImGui::Selectable(lab.c_str(), weaponSel == i)) weaponSel = i; ImGui::PopID();
            }
            ImGui::EndListBox();
        }
        for (int k = 0; k < (int)WeaponKind::COUNT; k++) {
            if (k) ImGui::SameLine();
            if (ImGui::Button((std::string("New ") + weaponKindName((WeaponKind)k)).c_str())) {
                std::string nm = std::string("New ") + weaponKindName((WeaponKind)k); for (int n = 2; std::any_of(ws.begin(), ws.end(), [&](const WeaponDef& w) { return w.name == nm; }); n++) nm = std::string("New ") + weaponKindName((WeaponKind)k) + " " + std::to_string(n);
                ws.push_back(defaultWeapon((WeaponKind)k, nm, "")); weaponSel = (int)ws.size() - 1; ch = true;
            }
        }
        Prop("Puts them away after"); ch |= ImGui::SliderFloat("##sheathe", &game.sheatheAfter, 0, 30, game.sheatheAfter <= 0 ? "never" : "%.0f s");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("In play, Attack (left mouse) or the target button draws his weapons: his hand reaches back for the grip and pulls it out.\nWith nothing to fight for this long, he puts them away the same way.");
        if (weaponSel >= (int)ws.size()) weaponSel = -1;
        if (weaponSel >= 0) {
            ImGui::SameLine(); if (ImGui::Button("Copy")) { WeaponDef c = ws[weaponSel]; c.name += " copy"; ws.push_back(c); weaponSel = (int)ws.size() - 1; ch = true; }
            ImGui::SameLine(); if (ImGui::Button("Delete")) { ws.erase(ws.begin() + weaponSel); weaponSel = -1; ch = true; }
        }
        if (weaponSel >= 0) {
            WeaponDef& w = ws[weaponSel]; std::string oldName = w.name;
            ImGui::SeparatorText(w.name.c_str());
            char nb[128]; snprintf(nb, sizeof nb, "%s", w.name.c_str()); Prop("Name");
            if (ImGui::InputText("##wn", nb, sizeof nb) && nb[0]) { w.name = nb; if (game.equipSword == oldName) game.equipSword = w.name; if (game.equipShield == oldName) game.equipShield = w.name; ch = true; }
            Prop("Model");
            if (ImGui::BeginCombo("##wm", w.model.empty() ? "(pick an imported model)" : w.model.c_str())) {
                for (auto& kv : meshModels) if (!IsBuiltin(kv.first) && kv.first != r.bodyModel && ImGui::Selectable(kv.first.c_str(), w.model == kv.first)) { w.model = kv.first; ch = true; }
                ImGui::EndCombo();
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Import the sword (or shield) like any model: Assets > Import. Made in Blockbench at the hero's pixel size, it fits at size 1.");
            int kd = (int)w.kind; const char* kinds[] = { "Sword", "Shield", "Bow" }; Prop("Kind");
            if (ImGui::Combo("##wk", &kd, kinds, 3)) { w.kind = (WeaponKind)kd; ch = true; }
            bool carried = w.kind == WeaponKind::Shield ? game.equipShield == w.name : game.equipSword == w.name;
            Prop(w.kind == WeaponKind::Shield ? "He carries this shield" : "He carries this weapon");
            if (ImGui::Checkbox("##carry", &carried)) { std::string& e = w.kind == WeaponKind::Shield ? game.equipShield : game.equipSword; e = carried ? w.name : ""; ch = true; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("One sword (or bow) and one shield at a time. In play he carries them put away, for now (drawing comes next).");

            ImGui::SeparatorText("Where it sits");
            if (ImGui::RadioButton("In his hand", !weaponSheathEdit)) weaponSheathEdit = false;
            ImGui::SameLine(); if (ImGui::RadioButton("Put away", weaponSheathEdit)) weaponSheathEdit = true;
            WeaponMount& mt = weaponSheathEdit ? w.sheath : w.hand;
            Prop("On the bone");
            if (ImGui::BeginCombo("##wb", mt.bone.empty() ? "(none)" : mt.bone.c_str())) {
                if (body != meshModels.end()) for (const MeshPart& pt : body->second.parts) if (ImGui::Selectable(pt.name.c_str(), mt.bone == pt.name)) { mt.bone = pt.name; ch = true; }
                ImGui::EndCombo();
            }
            if (body != meshModels.end() && !mt.bone.empty() && std::none_of(body->second.parts.begin(), body->second.parts.end(), [&](const MeshPart& p) { return p.name == mt.bone; }))
                ImGui::TextColored(ImVec4(1, 0.6f, 0.4f, 1), "His body model has no bone \"%s\": pick one.", mt.bone.c_str());
            ch |= DragV3("Moved (pixels)", mt.pos, 0.05f, "%.2f");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("From the bone's turning point, along the body's own axes (x: his right, y: up, z: behind him). 16 pixels = 1 block of the model.");
            ch |= DragV3("Turned (degrees)", mt.rot, 0.5f, "%.1f");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("About x, then y, then z, around the grip.");
            Prop("Size"); ch |= ImGui::SliderFloat("##ws", &mt.scale, 0.1f, 4, "%.2f", ImGuiSliderFlags_Logarithmic);
            if (ImGui::Button("Same as the other one")) { WeaponMount& o = weaponSheathEdit ? w.hand : w.sheath; std::string b = mt.bone; mt = o; if (!weaponSheathEdit) mt.bone = b.empty() ? o.bone : b; ch = true; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Copies the turn, move and size from the other place (keeps this bone).");

            ImGui::SeparatorText("The weapon itself");
            ch |= DragV3("Grip (its pixels)", w.grip, 0.05f, "%.2f");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The point his hand holds - the yellow dot in the 3D viewer. Both places put this point on their bone.\nLater his hand reaches for it to draw the weapon.");
            if (w.kind == WeaponKind::Sword) {
                ch |= DragV3("Blade from", w.bladeBase, 0.05f, "%.2f");
                ch |= DragV3("Blade to (tip)", w.bladeTip, 0.05f, "%.2f");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("The red line in the 3D viewer: what hits, and where the swing trail is drawn.");
            }
            if (auto wm = meshModels.find(w.model); wm != meshModels.end()) {
                const MeshModel& m = wm->second; Hint("%s is %.1f x %.1f x %.1f pixels (its own pixels run from 0 to those).", m.name.c_str(), m.sx * 16, m.sy * 16, m.sz * 16);
                if (ImGui::Button("Grip: middle of the bottom")) { w.grip = { m.sx * 8, 0, m.sz * 8 }; ch = true; }
                ImGui::SameLine(); if (w.kind == WeaponKind::Sword && ImGui::Button("Blade: along its length")) {   // its longest side, from the grip's end
                    double L[3] = { m.sx, m.sy, m.sz }; int a = L[1] >= L[0] && L[1] >= L[2] ? 1 : L[0] >= L[2] ? 0 : 2; V3 c{ m.sx * 8, m.sy * 8, m.sz * 8 };
                    V3 lo = c, hi = c; (&lo.x)[a] = 0; (&hi.x)[a] = L[a] * 16;
                    bool gripLow = (&w.grip.x)[a] < L[a] * 8; w.bladeBase = gripLow ? lo : hi; w.bladeTip = gripLow ? hi : lo;
                    (&w.bladeBase.x)[a] = (&w.grip.x)[a] + (gripLow ? 1 : -1) * L[a] * 16 * 0.2; ch = true;
                }
            }
            ImGui::SeparatorText("See it");
            bool on = viewerWeaponOn && viewerOpen && viewerModel == r.bodyModel;
            if (ImGui::Button(on ? "Showing in the 3D viewer" : "Show on him in the 3D viewer") && body != meshModels.end()) {
                viewerModel = r.bodyModel; viewerOpen = true; viewerFit = true; viewerWeaponOn = true; viewerPause = false;
                const MeshModel& bm = body->second; int c = bm.findClip(w.kind == WeaponKind::Bow ? "bow_idle" : weaponSheathEdit ? "idle" : "ss_guard"); viewerClip = c; viewerTime = 0; viewerLoop = true; viewerPlayId++;
            }
            ImGui::SameLine();
            if (ImGui::Button("Watch him draw it") && body != meshModels.end()) {   // his hand reaches back for the grip, pulls it out; then puts it away again
                viewerModel = r.bodyModel; viewerOpen = true; viewerWeaponOn = true; viewerDrawDemo = true; viewerDraw = WeaponDraw{}; viewerDraw.draw(); viewerDrawHold = 0;
                if (viewerClip < 0) { viewerClip = body->second.findClip("idle"); viewerTime = 0; viewerLoop = true; viewerPlayId++; }
                viewerPause = false;
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("His hand reaches for the grip where it is put away, takes it and pulls it into his hand - then puts it away again.\nIn play: Attack (left mouse) or the target button draws.");
            Hint("In the 3D viewer pick any animation (a strike, a roll), pause it and slide through it: the weapon should sit right in every pose.");
        }
        if (ch) game.save(gamePath);
    }
