// app_forest.cpp : part of App (app.h) - the forest tool (tool slot 10, key 0): paint trees onto the land
#include "app.h"

void App::LoadForestPresets() {
        if (forestFor == projectDir) return;
        forestFor = projectDir; forestPresets.clear();
        if (!projectDir.empty() && fs::exists(fs::u8path(ForestsPath()))) loadForests(ForestsPath(), forestPresets);
        if (forestPresets.empty()) forestPresets = builtinForests();   // (a new project: the ready-made ones)
    }

void App::SaveForestPresets() {
        if (projectDir.empty()) { Toast("Open a project first: presets are kept with the project"); return; }
        if (!saveForests(ForestsPath(), forestPresets)) Toast("Couldn't save the forest presets");
    }

void App::ForestToolClick(double dt, bool L, bool R) {
        bool remove = R || (L && Down(VK_SHIFT));   // right click (or Shift + click): take trees away
        if (!stroking && ((L && !lPrev) || (R && !rPrev)) && toolValid) { stroking = true; forestRemoving = remove; dabCool = 0; strokeSeed = forestSeed; }
        lPrev = L; rPrev = R;
        if (!stroking || !toolValid || !world) return;
        if ((dabCool -= dt) > 0) return;
        dabCool = 0.12;
        I3 c{ toolHit.x, toolHit.y, toolHit.z };
        if (forestRemoving) stroke.apply(*world, clearTreesEdits(*world, forest, c));
        else stroke.apply(*world, forestEdits(*world, forest, planForest(*world, forest, c, strokeSeed)));
        forestPlanAge = 99;   // (the preview: look again)
    }

void App::DrawForestPreview(ImDrawList* dl) {
        if (!toolMode || toolSel != 9 || !toolValid || playMode || !world) return;
        bool remove = stroking ? forestRemoving : Down(VK_SHIFT);
        ImU32 ring = remove ? IM_COL32(255, 110, 90, 230) : IM_COL32(120, 230, 120, 230);
        double cy = toolHit.y + 1.02, R = std::max(0.5, (double)forest.radius);
        V3 prev{ toolHit.x + 0.5 + R, cy, toolHit.z + 0.5 };
        for (int k = 1; k <= 48; k++) { double a = k * 6.28318530718 / 48; V3 p{ toolHit.x + 0.5 + std::cos(a) * R, cy, toolHit.z + 0.5 + std::sin(a) * R }; Line3D(dl, prev, p, ring); prev = p; }
        if (remove) return;
        I3 c{ toolHit.x, toolHit.y, toolHit.z };
        uint32_t seed = stroking ? strokeSeed : forestSeed;
        forestPlanAge += 1.0 / std::max(1.0, fps);
        if (c.x != forestPlanAt.x || c.y != forestPlanAt.y || c.z != forestPlanAt.z || seed != forestPlanSeed || forestPlanAge > 0.3) {
            forestPlan = planForest(*world, forest, c, seed); forestPlanAt = c; forestPlanSeed = seed; forestPlanAge = 0;
        }
        for (const TreeSpot& t : forestPlan) {   // each tree: its trunk, and a ring as wide as its leaves at about their height
            V3 b{ t.base.x + 0.5, (double)t.base.y, t.base.z + 0.5 };
            double top = t.kind == TreeKind::Bush ? 1.5 : t.height + 0.5, cr = treeCrown(t.kind, t.height) + 0.5, ry = t.kind == TreeKind::Bush ? b.y + 0.8 : b.y + t.height * 0.8;
            ImU32 col = t.kind == TreeKind::Dead ? IM_COL32(190, 150, 110, 210) : IM_COL32(150, 255, 150, 200);
            Line3D(dl, b, { b.x, b.y + top, b.z }, IM_COL32(200, 160, 110, 230));
            V3 p0{ b.x + cr, ry, b.z };
            for (int k = 1; k <= 16; k++) { double a = k * 6.28318530718 / 16; V3 p{ b.x + std::cos(a) * cr, ry, b.z + std::sin(a) * cr }; Line3D(dl, p0, p, col); p0 = p; }
        }
    }

void App::ForestBody() {   // the forest tool's options (Q menu and Inspector)
        LoadForestPresets();
        ImGui::SeparatorText("Preset");
        Prop("Preset");
        if (ImGui::BeginCombo("##fpre", forest.name.c_str())) {
            for (size_t i = 0; i < forestPresets.size(); i++) {
                ImGui::PushID((int)i);
                if (ImGui::Selectable(forestPresets[i].name.c_str(), forestPresets[i].name == forest.name)) { forest = forestPresets[i]; forestPlanAge = 99; }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        Prop("Save as"); ImGui::InputTextWithHint("##fnew", "a name for these settings", &forestNewName);
        if (FlowButton("Save preset", true)) {
            std::string n = forestNewName.empty() ? forest.name : forestNewName;
            if (n.empty()) Toast("Give the preset a name");
            else {
                forest.name = n; bool found = false;
                for (auto& p : forestPresets) if (p.name == n) { p = forest; found = true; }
                if (!found) forestPresets.push_back(forest);
                SaveForestPresets(); forestNewName.clear(); Toast("Forest preset \"" + n + "\" saved");
            }
        }
        if (FlowButton("Delete preset", true)) {
            auto it = std::find_if(forestPresets.begin(), forestPresets.end(), [&](const ForestSettings& p) { return p.name == forest.name; });
            if (it != forestPresets.end() && forestPresets.size() > 1) { forestPresets.erase(it); SaveForestPresets(); Toast("Preset \"" + forest.name + "\" deleted"); }
        }
        if (FlowButton("Bring back the ready-made ones", true)) {
            for (const ForestSettings& b : builtinForests()) { bool have = false; for (auto& p : forestPresets) if (p.name == b.name) have = true; if (!have) forestPresets.push_back(b); }
            SaveForestPresets();
        }

        ImGui::SeparatorText("Blocks");
        { BlockId b = forest.logBlock.empty() ? 0 : reg.find(forest.logBlock); Prop("Trunk"); BlockPicker("flog", b, "(no trunk)"); forest.logBlock = b ? reg.get(b).name : ""; }
        { BlockId b = forest.leavesBlock.empty() ? 0 : reg.find(forest.leavesBlock); Prop("Leaves"); BlockPicker("fleaf", b, "(no leaves)"); forest.leavesBlock = b ? reg.get(b).name : ""; }

        ImGui::SeparatorText("Tree kinds (they mix)");
        for (int k = 0; k < (int)TreeKind::COUNT; k++) {
            bool on = forest.has((TreeKind)k);
            if (k % 2) ImGui::SameLine(Cols(2) + ImGui::GetStyle().ItemSpacing.x + ImGui::GetCursorStartPos().x);
            if (ImGui::Checkbox(treeKindInfo((TreeKind)k).name, &on)) { forest.kinds = on ? forest.kinds | (1u << k) : forest.kinds & ~(1u << k); forestPlanAge = 99; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", treeKindInfo((TreeKind)k).help);
        }
        if (!forest.kinds) Hint("None ticked: round trees.");

        ImGui::SeparatorText("Trees");
        Prop("Smallest"); if (ImGui::SliderInt("##fmin", &forest.minHeight, 1, 40, "%d blocks tall")) forest.maxHeight = std::max(forest.maxHeight, forest.minHeight);
        Prop("Biggest"); if (ImGui::SliderInt("##fmax", &forest.maxHeight, 1, 40, "%d blocks tall")) forest.minHeight = std::min(forest.minHeight, forest.maxHeight);
        { float pct = forest.density * 100; Prop("Density"); if (ImGui::SliderFloat("##fden", &pct, 5, 100, "%.0f%%")) forest.density = pct / 100; }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("How many of the spots get a tree. 100%%: as many as the spacing allows (a thick forest).");
        Prop("Spacing"); ImGui::SliderInt("##fsp", &forest.spacing, 1, 16, forest.spacing == 1 ? "trunks may touch" : "%d blocks apart");
        Prop("Leaf fullness"); ImGui::SliderFloat("##ffull", &forest.fullness, 0.2f, 1, "%.2f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Less: ragged crowns with gaps. 1: full, round crowns.");
        Prop("Undergrowth"); ImGui::SliderFloat("##fund", &forest.undergrowth, 0, 1, forest.undergrowth <= 0.005f ? "none" : "%.2f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Small bushes between the trees.");

        ImGui::SeparatorText("Where");
        Prop("Brush size"); ImGui::SliderInt("##frad", &forest.radius, 0, 32, forest.radius ? "%d blocks" : "one tree");
        Prop("Steepest ground"); ImGui::SliderFloat("##fslope", &forest.maxSlope, 0, 80, "%.0f degrees");
        Prop("Grows on");
        if (forest.ground.empty()) ImGui::TextDisabled("anything solid");
        for (size_t i = 0; i < forest.ground.size(); i++) {
            std::string lbl = forest.ground[i] + "  x##fg" + std::to_string(i);
            if (FlowButton(lbl.c_str(), true)) { forest.ground.erase(forest.ground.begin() + i); break; }
        }
        { BlockId add = 0; Prop(""); BlockPicker("fadd", add, "add a block...");
          if (add) { std::string n = reg.get(add).name; if (std::find(forest.ground.begin(), forest.ground.end(), n) == forest.ground.end()) forest.ground.push_back(n); } }
        if (toolValid && FlowButton("The block I am looking at", true)) {
            std::string n = reg.get(world->get(toolHit.x, toolHit.y, toolHit.z)).name;
            if (std::find(forest.ground.begin(), forest.ground.end(), n) == forest.ground.end()) forest.ground.push_back(n);
        }
        ImGui::Spacing();
        Hint("Left click: plant (hold and sweep to paint a forest). Right click or Shift + click: take trees away (only this trunk and leaves block, never "
             "anything else). The outlines show where the next click plants and how big each tree gets. Trees never overwrite what's built. "
             "Shift + wheel or + / - : brush size. Ctrl+Z undoes a whole stroke.");
    }
