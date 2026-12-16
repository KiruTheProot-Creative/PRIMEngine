// app_crafting.cpp : part of App (app.h) - crafting: the recipes (the project's crafting.txt, the Crafting window) and the menu's Crafting
// tab (Lorey's Crafting.dc.html): ON THE ROAD (ready / what is missing), AT A STATION (greyed, with the station), the chosen recipe with
// what one batch needs, the batches and CRAFT (F; holding F makes the most you can).
#include "app.h"
#include "uikit.h"
#include <sstream>
using namespace uik;

void App::LoadRecipes() { recipes = RecipeBook{}; if (projectDir.empty() || !recipes.load(projectDir + "/crafting.txt")) recipes = RecipeBook::examples(); }
void App::SaveRecipes() { if (!projectDir.empty() && !recipes.save(projectDir + "/crafting.txt")) Toast("Couldn't save crafting.txt"); }
std::vector<int> App::MenuRecipeOrder() const {   // on the road first, then at a station
        std::vector<int> v; for (int pass = 0; pass < 2; pass++) for (int i = 0; i < (int)recipes.recipes.size(); i++) if (recipes.recipes[i].station.empty() == (pass == 0)) v.push_back(i);
        return v;
    }
void App::CraftNow(bool most) {
        std::vector<int> order = MenuRecipeOrder(); if (order.empty()) return;
        const Recipe& r = recipes.recipes[order[std::clamp(menuRecipe, 0, (int)order.size() - 1)]];
        int can = craftMost(recipes, r, items, bag), n = most ? can : std::min(menuBatches, can);
        std::string why; const ItemDef* d = items.find(r.makes);
        if (!r.station.empty()) { Toast("Needs a " + r.station); UiSnd(&PlayerSounds::pauseBack, &PlayerSounds::uiBack); return; }
        if (n <= 0) { Toast(bag.craftSkill < r.skill ? "Needs crafting " + std::to_string(r.skill) : "Not enough to make it"); UiSnd(&PlayerSounds::pauseBack, &PlayerSounds::uiBack); return; }
        if (craft(r, n, items, bag, why)) { Toast("Made " + std::to_string(n * r.count) + " " + (d ? d->name : r.makes)); UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick); menuBatches = 1; }
        else { Toast(why); UiSnd(&PlayerSounds::pauseBack, &PlayerSounds::uiBack); }
    }

void App::MenuCrafting(ImDrawList* dl, const MenuSpace& m, ImVec2 mouse, bool& click) {
        const float s = m.s; std::vector<int> order = MenuRecipeOrder();
        menuRecipe = order.empty() ? 0 : std::clamp(menuRecipe, 0, (int)order.size() - 1);
        auto nameOf = [&](const std::string& id) { const ItemDef* d = items.find(id); return d ? d->name : id; };
        auto titleOf = [&](const Recipe& r) { std::string n = nameOf(r.makes); if (r.count > 1) { if (!n.empty() && n.back() != 's') n += 's'; n += " x" + std::to_string(r.count); } return n; };   // ("Bandages x2")
        // ---- the list
        UiPanel(dl, m.P(72, 148), m.P(632, 1008), s);
        float y = 174; int row = 0;
        for (int pass = 0; pass < 2; pass++) {
            if (pass == 1) y += 30;
            UiPlate(dl, m.P(102, y + 20), pass == 0 ? "ON THE ROAD" : "AT A STATION", s); y += 40;
            SpacedText(dl, 18 * s, m.P(102, y + 6 + 11), col(pal::textMuted), pass == 0 ? "Simple things you can make anywhere." : "Known recipes that need a forge, workbench or alchemy table.", 0.01f, 0); y += 6 + 22 + 12;
            for (; row < (int)order.size() && recipes.recipes[order[row]].station.empty() == (pass == 0); row++) {
                const Recipe& r = recipes.recipes[order[row]]; bool sel = row == menuRecipe; const float h = 54;
                if (inRectM(mouse, 72, y, 560, h) && menuMouse && click) { if (menuRecipe != row) menuBatches = 1; menuRecipe = row; click = false; UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); }
                dl->AddLine(m.P(72, y), m.P(632, y), col(0xA9A9A9, 0.1f), 1);
                if (sel) { dl->AddRectFilled(m.P(72, y), m.P(632, y + h), col(0xA9A9A9, 0.13f)); dl->AddRectFilled(m.P(72, y), m.P(75, y + h), col(pal::textBright)); }
                std::string t = titleOf(r);
                if (pass == 0) {
                    int can = craftMost(recipes, r, items, bag); std::string note = "ready"; bool ready = can > 0;
                    if (!ready) { note = bag.craftSkill < r.skill ? "needs crafting " + std::to_string(r.skill) : "needs"; if (bag.craftSkill >= r.skill) for (auto& n : r.needs) if (bag.pack.countOf(n.first) < n.second) { note = "needs " + nameOf(n.first); break; } }
                    if (ready) UiDiamond(dl, m.P(107, y + h * 0.5f), 7 * s, col(pal::line)); else UiDiamond(dl, m.P(107, y + h * 0.5f), 7 * s, 0, col(0xA9A9A9, 0.5f), 1.f * s);
                    SpacedText(dl, 22 * s, m.P(126, y + h * 0.5f), col(pal::textBright), t.c_str(), 0.01f, 0);
                    SpacedText(dl, 18 * s, m.P(602, y + h * 0.5f), col(ready ? pal::better : pal::worse), note.c_str(), 0.01f, 1);
                } else {
                    SpacedText(dl, 22 * s, m.P(102, y + h * 0.5f), col(pal::textMuted), t.c_str(), 0.01f, 0);
                    float tw = SpacedWidth(18 * s, r.station.c_str(), 0.01f) / s; ImVec2 ic = m.P(602 - tw - 8 - 16, y + h * 0.5f - 8);   // (Lorey's little station: a house)
                    auto P = [&](float x, float yy) { return ImVec2(ic.x + x * s, ic.y + yy * s); }; ImU32 mc = col(pal::textMuted);
                    dl->AddLine(P(2, 14), P(14, 14), mc, 1.4f * s); ImVec2 hs[4] = { P(4, 14), P(4, 8), P(12, 8), P(12, 14) }; dl->AddPolyline(hs, 4, mc, 0, 1.4f * s); ImVec2 rf[3] = { P(3, 8), P(8, 3), P(13, 8) }; dl->AddPolyline(rf, 3, mc, 0, 1.4f * s);
                    SpacedText(dl, 18 * s, m.P(602, y + h * 0.5f), col(pal::textMuted), r.station.c_str(), 0.01f, 1);
                }
                y += h;
            }
            if (pass == 0 && row == 0) { SpacedText(dl, 19 * s, m.P(102, y + 20), col(pal::textMuted), "None known yet", 0.02f, 0); y += 44; }
        }
        // ---- the chosen recipe
        UiPanel(dl, m.P(672, 148), m.P(1848, 1008), s);
        if (order.empty()) return;
        const Recipe& r = recipes.recipes[order[menuRecipe]]; const ItemDef* d = items.find(r.makes); bool road = r.station.empty();
        int can = craftMost(recipes, r, items, bag); menuBatches = std::clamp(menuBatches, 1, std::max(1, can));
        const float bx = 728, by = 188;
        dl->AddRectFilled(m.P(bx, by), m.P(bx + 220, by + 300), col(0x1F1F1F, 0.85f)); dl->AddRect(m.P(bx, by), m.P(bx + 220, by + 300), col(0xA9A9A9, 0.5f), 0.f, 0, 1.f);
        if (d) MenuItemIcon(dl, *d, m.P(bx + 30, by + 20), m.P(bx + 190, by + 280));
        if (r.count > 1) { std::string c = "x" + std::to_string(r.count); SpacedText(dl, 24 * s, m.P(bx + 208, by + 300 - 22), col(pal::text), c.c_str(), 0.02f, 1); }
        const float tx = bx + 220 + 48; float ty = by + 8;
        std::string kind = std::string(d ? itemKindLabel(d->kind) : "Nothing") + "  -  " + (road ? "ON THE ROAD" : "AT A " + r.station); for (char& c : kind) c = (char)std::toupper((unsigned char)c);
        if (d && d->kind == ItemKind::Ammo) { kind = "AMMUNITION  -  " + kind.substr(kind.find("  -  ") + 5); }
        SpacedText(dl, 14 * s, m.P(tx, ty), col(pal::textMuted), kind.c_str(), 0.22f, 0); ty += 8 + 32;
        SpacedText(dl, 40 * s, m.P(tx, ty), col(pal::textBright), d ? d->name.c_str() : r.makes.c_str(), 0.02f, 0); ty += 24 + 12 + 14;
        {   std::string line = !r.line.empty() ? r.line : d ? d->flavour : ""; std::istringstream ws(line); std::string w, l;
            auto flush = [&]() { SpacedText(dl, 22 * s, m.P(tx, ty), col(pal::text), l.c_str(), 0.01f, 0); ty += 31; l.clear(); };
            while (ws >> w) { std::string t = l.empty() ? w : l + " " + w; if (SpacedWidth(22 * s, t.c_str(), 0.01f) / s > 640 && !l.empty()) { flush(); l = w; } else l = t; }
            if (!l.empty()) flush();
        }
        if (d) { ty += 12 - 14 + 10; std::string t = "You carry " + std::to_string(bag.pack.countOf(d->id)) + "  -  takes " + std::to_string(d->w) + " x " + std::to_string(d->h) + " spaces in the pack"; SpacedText(dl, 19 * s, m.P(tx, ty), col(pal::textMuted), t.c_str(), 0.01f, 0); }
        float y2 = by + 300 + 36; dl->AddLine(m.P(728, y2), m.P(1792, y2), col(0xA9A9A9, 0.2f), 1); y2 += 24 + 7;
        SpacedText(dl, 14 * s, m.P(728, y2), col(pal::textMuted), "NEEDS, FOR ONE BATCH", 0.22f, 0); y2 += 7 + 16;
        const float gw = (1064 - 36) / 3.f;
        for (int i = 0; i < (int)r.needs.size(); i++) {
            float gx = 728 + (i % 3) * (gw + 18), gy = y2 + (i / 3) * (78 + 18); const ItemDef* nd = items.find(r.needs[i].first); int have = bag.pack.countOf(r.needs[i].first), need = r.needs[i].second;
            dl->AddRectFilled(m.P(gx, gy), m.P(gx + gw, gy + 78), col(0x181818, 0.8f)); dl->AddRect(m.P(gx, gy), m.P(gx + gw, gy + 78), col(0xA9A9A9, 0.25f), 0.f, 0, 1.f);
            if (nd) MenuItemIcon(dl, *nd, m.P(gx + 18, gy + 17), m.P(gx + 62, gy + 61));
            SpacedText(dl, 21 * s, m.P(gx + 78, gy + 27), col(pal::text), nd ? nd->name.c_str() : r.needs[i].first.c_str(), 0.01f, 0);
            std::string t = std::to_string(std::min(have, need)) + " of " + std::to_string(need) + "  -  you have " + std::to_string(have);
            SpacedText(dl, 19 * s, m.P(gx + 78, gy + 53), col(have >= need ? pal::better : pal::worse), t.c_str(), 0.01f, 0);
        }
        y2 += ((int)r.needs.size() + 2) / 3 * (78 + 18) - 18 + 44;
        // the batches and CRAFT
        float cy = y2 + 20, x = 728;
        SpacedText(dl, 22 * s, m.P(x, cy), col(pal::textMuted), "Batches", 0.01f, 0); x += SpacedWidth(22 * s, "Batches", 0.01f) / s + 18;
        auto box = [&](const char* t, int d2) {
            bool ov = inRectM(mouse, x, cy - 20, 40, 40) && menuMouse;
            dl->AddRect(m.P(x, cy - 20), m.P(x + 40, cy + 20), col(0xA9A9A9, ov ? 0.9f : 0.5f), 0.f, 0, 1.f); SpacedText(dl, 22 * s, m.P(x + 20, cy), col(pal::text), t, 0);
            if (ov && click) { menuBatches = std::clamp(menuBatches + d2, 1, std::max(1, can)); click = false; UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); }
            x += 40 + 18;
        };
        box("-", -1);
        { char n[8]; std::snprintf(n, sizeof n, "%d", menuBatches); SpacedText(dl, 28 * s, m.P(x + 20, cy), col(pal::textBright), n, 0); x += 40 + 18; }
        box("+", 1);
        {   std::string res = d ? d->name : r.makes; for (char& c : res) c = (char)std::tolower((unsigned char)c);
            std::string t = "= " + std::to_string(menuBatches * r.count) + " " + res + "  -  most you can make: " + std::to_string(can); if (!road) t = "Made at a " + r.station;
            SpacedText(dl, 22 * s, m.P(x, cy), col(pal::textMuted), t.c_str(), 0.01f, 0);
        }
        {   const float bw2 = 30 + 26 + 14 + SpacedWidth(20 * s, "CRAFT", 0.16f) / s + 30, bx2 = 1792 - bw2; bool ok = road && can > 0, ov = inRectM(mouse, bx2, cy - 27, bw2, 54) && menuMouse;
            dl->AddRectFilled(m.P(bx2, cy - 27), m.P(bx2 + bw2, cy + 27), col(0xA9A9A9, (ok ? 0.14f : 0.05f) + (ov && ok ? 0.08f : 0)));
            dl->AddRect(m.P(bx2, cy - 27), m.P(bx2 + bw2, cy + 27), ok ? col(pal::textBright) : col(0xA9A9A9, 0.35f), 0.f, 0, 1.f);
            float kw = UiKeyCap(dl, m.P(bx2 + 30, cy), "F", s, 14) / s; SpacedText(dl, 20 * s, m.P(bx2 + 30 + kw + 14, cy), col(ok ? pal::textBright : pal::textMuted), "CRAFT", 0.16f, 0);
            if (ov && click) { CraftNow(false); click = false; }
        }
        SpacedText(dl, 19 * s, m.P(728, cy + 27 + 26 + 12), col(pal::textMuted), road ? "Each craft raises your crafting skill and gives a little XP. Higher crafting skill unlocks better recipes and finer results." : "This one needs a station: find one, and craft it there.", 0.01f, 0);
    }

// ---------------------------------------------------------------- the Crafting window (Game > Crafting)
void App::CraftingWindow() {
        if (!craftWin) return;
        const ImGuiViewport* mv = ImGui::GetMainViewport();
        ImGui::SetNextWindowSize(ImVec2(mv->WorkSize.x * 0.5f, mv->WorkSize.y * 0.6f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImVec2(mv->WorkPos.x + mv->WorkSize.x * 0.5f, mv->WorkPos.y + mv->WorkSize.y * 0.5f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
        if (!ImGui::Begin("Crafting", &craftWin)) { ImGui::End(); return; }
        bool ch = false; float ui = settings.uiScale;
        auto itemCombo = [&](const char* id, std::string& v) { const ItemDef* it = items.find(v); bool c = false; if (ImGui::BeginCombo(id, it ? it->name.c_str() : "(pick an item)")) { for (const ItemDef& x : items.defs) if (ImGui::Selectable(x.name.c_str(), &x == it)) { v = x.id; c = true; } ImGui::EndCombo(); } return c; };
        ImGui::BeginChild("##rlist", ImVec2(230 * ui, 0), ImGuiChildFlags_Borders);
        if (ImGui::Button("New recipe") && !items.defs.empty()) { Recipe r; r.makes = items.defs[0].id; r.id = recipes.uniqueId(r.makes); recipes.recipes.push_back(r); craftSel = (int)recipes.recipes.size() - 1; ch = true; }
        ImGui::SameLine(); ImGui::BeginDisabled(craftSel < 0 || craftSel >= (int)recipes.recipes.size());
        if (ImGui::Button("Delete")) { recipes.recipes.erase(recipes.recipes.begin() + craftSel); craftSel = std::min(craftSel, (int)recipes.recipes.size() - 1); ch = true; }
        ImGui::EndDisabled(); ImGui::Separator();
        for (int i = 0; i < (int)recipes.recipes.size(); i++) { const Recipe& r = recipes.recipes[i]; const ItemDef* d = items.find(r.makes); std::string l = (d ? d->name : r.makes) + (r.count > 1 ? " x" + std::to_string(r.count) : "") + (r.station.empty() ? "" : "  (" + r.station + ")"); ImGui::PushID(i); if (ImGui::Selectable(l.c_str(), i == craftSel)) craftSel = i; ImGui::PopID(); }
        ImGui::EndChild(); ImGui::SameLine();
        ImGui::BeginChild("##redit", ImVec2(0, 0));
        if (craftSel >= 0 && craftSel < (int)recipes.recipes.size()) {
            Recipe& r = recipes.recipes[craftSel];
            auto prop = [&](const char* l) { ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(l); ImGui::SameLine(150 * ui); ImGui::SetNextItemWidth(-1); };
            prop("Makes"); ch |= itemCombo("##rmakes", r.makes);
            prop("How many a batch"); if (ImGui::SliderInt("##rcount", &r.count, 1, 50)) ch = true;
            prop("Where"); if (ImGui::BeginCombo("##rst", r.station.empty() ? "Anywhere (on the road)" : r.station.c_str())) { if (ImGui::Selectable("Anywhere (on the road)", r.station.empty())) { r.station.clear(); ch = true; } for (const char* st : kStations) if (ImGui::Selectable(st, r.station == st)) { r.station = st; ch = true; } ImGui::EndCombo(); }
            prop("Crafting skill needed"); if (ImGui::SliderInt("##rskill", &r.skill, 0, 100)) ch = true;
            prop("A line about it"); ch |= ImGui::InputTextWithHint("##rline", "(else the item's flavour text)", &r.line);
            ImGui::SeparatorText("One batch needs");
            int drop = -1;
            for (int i = 0; i < (int)r.needs.size(); i++) { ImGui::PushID(100 + i); ImGui::SetNextItemWidth(220 * ui); ch |= itemCombo("##nid", r.needs[i].first); ImGui::SameLine(); ImGui::SetNextItemWidth(100 * ui); if (ImGui::InputInt("##nn", &r.needs[i].second)) { r.needs[i].second = std::clamp(r.needs[i].second, 1, 99); ch = true; } ImGui::SameLine(); if (ImGui::SmallButton("x")) drop = i; ImGui::PopID(); }
            if (drop >= 0) { r.needs.erase(r.needs.begin() + drop); ch = true; }
            if (ImGui::Button("Add an ingredient") && !items.defs.empty()) { r.needs.push_back({ items.defs[0].id, 1 }); ch = true; }
            ImGui::TextDisabled("Station recipes show greyed in the Crafting tab; the station screens come later.");
        }
        ImGui::EndChild();
        if (ch) SaveRecipes();
        ImGui::End();
    }
