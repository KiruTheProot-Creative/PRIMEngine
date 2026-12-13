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
        sl("Gravity", &r.gravity, 4, 80, "%.0f");
        ImGui::SeparatorText("His body model");
        Prop("Model"); if (ImGui::BeginCombo("##bdm", r.bodyModel.empty() ? "(none)" : r.bodyModel.c_str())) {
            if (ImGui::Selectable("(none)", r.bodyModel.empty())) { r.bodyModel.clear(); ch = true; }
            for (auto& kv : meshModels) if (!IsBuiltin(kv.first) && !kv.second.parts.empty() && ImGui::Selectable(kv.first.c_str(), r.bodyModel == kv.first)) { r.bodyModel = kv.first; ch = true; }
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("An imported model with bones (a Blockbench .bbmodel or an FBX): the hero animator plays its clips by what he does.");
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
                    { "Roll forward", &hc.rollForward }, { "Roll left", &hc.rollLeft }, { "Roll right", &hc.rollRight }, { "Ledge: grab", &hc.ledgeGrab }, { "Ledge: hang", &hc.ledgeHang }, { "Ledge: climb up", &hc.ledgeClimb } };
                int have = 0; for (auto& w : want) have += m.findClip(*w.second) >= 0;
                ImGui::TextDisabled("%d of %d found in the model", have, (int)(sizeof want / sizeof want[0]));
                for (auto& w : want) { bool ok = m.findClip(*w.second) >= 0; ImGui::TextColored(ok ? ImVec4(0.5f, 0.9f, 0.55f, 1) : ImVec4(0.95f, 0.5f, 0.4f, 1), "%s  %s", ok ? "ok" : "--", w.first); ImGui::SameLine(); ImGui::TextDisabled("\"%s\"", w.second->c_str()); }
                Hint("A missing one: that move plays the nearest clip it has (or the plain pose). Name them like this in Blockbench.");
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











































