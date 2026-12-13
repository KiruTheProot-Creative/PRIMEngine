// app_screens_editor.cpp : part of App (app.h)
#include "app.h"












































void App::PhysicsInspector(WorldObject& o, bool& ch_) {
        PhysSettings& P = o.phys;
        ImGui::SeparatorText("Physics");
        { const char* md[] = { "Static (stays where it is put)", "Dynamic (falls, tips over, gets pushed)" }; Prop("Physics"); ch_ |= ImGui::Combo("##phm", &P.mode, md, 2); }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Dynamic: it has weight. It falls, tips over, rolls, bounces, stacks and slides; shots knock it, bombs throw it,\nSamus pushes it by walking (or rolling) into it. In Play only - back where you put it afterwards.");
        if (P.mode != 1) return;
        Prop("Weight"); ch_ |= ImGui::SliderFloat("##phw", &P.mass, 0.1f, 50, "%.1f", ImGuiSliderFlags_Logarithmic);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("1: a crate Samus pushes easily. 10: heavy - shots barely move it, a Power Bomb does.");
        Prop("Bounciness"); ch_ |= ImGui::SliderFloat("##phb", &P.bounce, 0, 0.9f, "%.2f");
        Prop("Friction"); ch_ |= ImGui::SliderFloat("##phf", &P.friction, 0, 1.5f, P.friction < 0.05f ? "ice" : "%.2f");
        { const char* wt[] = { "Sinks", "Floats" }; Prop("In water"); ch_ |= ImGui::Combo("##phwt", &P.water, wt, 2); }
        Prop("Hit sound"); ch_ |= SoundEdit("##phs", P.hitSound, false);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("When it lands or hits something - louder the harder.");
        if (o.brk.on) { Prop("Breaks when it hits"); ch_ |= ImGui::SliderFloat("##phbr", &P.breakSpeed, 0, 30, P.breakSpeed <= 0 ? "never" : "this hard (%.0f blocks/s)");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("It is breakable: a hit this hard breaks it too (dropped from high up, thrown by a bomb ...). About 8: a fall of 2 blocks; 14: 5 blocks."); }
        Hint("Its shape: its model's own collision boxes (Collision above). Placed objects it can land on, and other dynamic ones it stacks on.");
    }

void App::BreakableInspector(WorldObject& o, bool& ch_) {   // crates, rocks ...: what breaks it, how it breaks, what is in it, whether it comes back
        BreakSettings& B = o.brk; float ui = settings.uiScale;
        ImGui::SeparatorText("Breakable");
        Prop("Breakable"); if (ImGui::Checkbox("##brk", &B.on)) { ch_ = true; if (B.on && B.drops.empty() && B.hides.empty() && B.by.empty() && B.health == 0) {} }
        ImGui::SameLine(); if (ImGui::SmallButton("Crate")) { std::string h = B.hides; B = breakPreset("Crate"); B.hides = h; B.drops.erase(std::remove_if(B.drops.begin(), B.drops.end(), [](const BreakDrop& d) { return d.what != "Energy"; }), B.drops.end()); ch_ = true; }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Any shot breaks it into splinters; energy or missiles may fall out; it is back once you have left the room.");
        ImGui::SameLine(); if (ImGui::SmallButton("Rock")) { std::string h = B.hides; B = breakPreset("Rock"); B.hides = h; ch_ = true; }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Only a missile breaks it: big chunks, dust, a little shake; gone for good.");
        if (!B.on) return;
        Prop("Breaks with"); ch_ |= BreakerCombo("##brkby", B.by);
        Prop("Tough"); ch_ |= ImGui::SliderFloat("##brkhp", &B.health, 0, 300, B.health <= 0 ? "one hit" : "%.0f damage");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("One hit: the first hit that can break it does. Else hits wear it down by their damage (a beam shot about 10, a missile 30, a bomb 15) - it shakes at each.");
        { const char* pc[] = { "None (only the burst)", "A few big chunks", "Little cubes" }; Prop("Pieces"); ch_ |= ImGui::Combo("##brkpc", &B.pieces, pc, 3); }
        Prop("Burst"); if (ImGui::BeginCombo("##brklk", breakLookName(B.look))) { for (int k = 0; k < (int)BreakLook::COUNT; k++) if (ImGui::Selectable(breakLookName((BreakLook)k), (int)B.look == k)) { B.look = (BreakLook)k; ch_ = true; } ImGui::EndCombo(); }
        { bool own = B.color != 0; Prop("Own colour"); if (ImGui::Checkbox("##brkoc", &own)) { B.color = own ? 0xB0A898 : 0; ch_ = true; } if (own) { ImGui::SameLine(); ch_ |= ColorU32("##brkc", B.color); } }
        Prop("Screen shake"); ch_ |= ImGui::SliderFloat("##brksh", &B.shake, 0, 1, B.shake <= 0.001f ? "none" : "%.2f");
        Prop("Hit sound"); ch_ |= SoundEdit("##brkhs", B.hitSound, false);
        Prop("Break sound"); ch_ |= SoundEdit("##brkbs", B.breakSound, false);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("None: the game's crumble sound.");
        ImGui::SeparatorText("In it");
        int del = -1;
        for (int i = 0; i < (int)B.drops.size(); i++) {
            BreakDrop& d = B.drops[i]; ImGui::PushID(3000 + i);
            ImGui::SetNextItemWidth(110 * ui); if (ImGui::BeginCombo("##bdw", d.what.c_str())) {
                std::vector<std::string> opts{ "Energy" };   // (health; the hero's own things to find come later)
                for (const std::string& w : opts) if (ImGui::Selectable(w.c_str(), d.what == w)) { d.what = w; ch_ = true; }
                ImGui::EndCombo();
            }
            ImGui::SameLine(); ImGui::SetNextItemWidth(70 * ui); ch_ |= ImGui::DragInt("##bda", &d.amount, 0.2f, 1, 999, "%d");
            ImGui::SameLine(); ImGui::SetNextItemWidth(90 * ui); { float pc = d.chance * 100; if (ImGui::SliderFloat("##bdc", &pc, 1, 100, "%.0f%%")) { d.chance = pc / 100; ch_ = true; } }
            ImGui::SameLine(); if (ImGui::SmallButton("x")) del = i;
            ImGui::PopID();
        }
        if (del >= 0) { B.drops.erase(B.drops.begin() + del); ch_ = true; }
        if (ImGui::SmallButton("+ Something that may fall out")) { BreakDrop d; B.drops.push_back(d); ch_ = true; }
        Hint("Energy, missiles, Power Bombs - each by its chance. Nothing the player can't use yet (no missiles before the launcher).");
        Prop("Hides"); if (ImGui::BeginCombo("##brkhd", B.hides.empty() ? "(nothing)" : B.hides.c_str())) {
            if (ImGui::Selectable("(nothing)", B.hides.empty())) { B.hides.clear(); ch_ = true; }
            std::vector<std::string> names; for (const WorldObject& q : objects) if (!q.name.empty() && q.id != o.id && q.kind != ObjKind::Trigger && std::find(names.begin(), names.end(), q.name) == names.end()) names.push_back(q.name);
            std::sort(names.begin(), names.end());
            for (const std::string& n : names) if (ImGui::Selectable(n.c_str(), B.hides == n)) { B.hides = n; ch_ = true; }
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("An object (by its name) that isn't there until this breaks: an expansion inside a rock, an enemy in a crate...\nPut it inside (or where it should appear).");
        Prop("Comes back"); if (ImGui::BeginCombo("##brkbk", breakBackName(B.back))) { for (int k = 0; k < (int)BreakBack::COUNT; k++) if (ImGui::Selectable(breakBackName((BreakBack)k), (int)B.back == k)) { B.back = (BreakBack)k; ch_ = true; } ImGui::EndCombo(); }
        if (B.back == BreakBack::After) { Prop("After"); ch_ |= ImGui::SliderFloat("##brkba", &B.backAfter, 1, 600, "%.0f s", ImGuiSliderFlags_Logarithmic); }
        if (B.back == BreakBack::LeaveRoom) Hint("Its room: the room it is in (found by itself). In no room: once you are far away.");
        if (!B.hides.empty() && B.back != BreakBack::Never) Hint("It hides something: \"Never\" is safer - else what it hides goes back inside when it comes back (if not taken).");
        Hint("Event cards: \"When something breaks\" - name it to use it there.");
    }


bool App::ColorU32(const char* id, uint32_t& v) {
        float c[3] = { ((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f };
        if (!ImGui::ColorEdit3(id, c)) return false;
        v = ((uint32_t)(c[0] * 255 + 0.5f) << 16) | ((uint32_t)(c[1] * 255 + 0.5f) << 8) | (uint32_t)(c[2] * 255 + 0.5f); return true;
    }
