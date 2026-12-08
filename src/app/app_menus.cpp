// app_menus.cpp : part of App (app.h)
#include "app.h"

const ScanLog& App::ShownScans() {   // in the editor's preview: every scan entry in the world, as if all were scanned
        if (playMode) return scanLog;
        static ScanLog sample; sample.clear();
        for (const ScanDef& d : scanLib.defs) if (ScanUses(d.id)) { std::string model; for (const WorldObject& o : objects) if (o.scan.on && o.scan.id == d.id) { model = o.model; break; } sample.add({ d.id, d.name, d.category.empty() ? "Research" : d.category, d.text, model, d.important }); }
        if (sample.entries.empty()) { sample.add({ 1, "Map Station", "Research", "A Chozo data terminal. It holds a map of the area around it.", "@map-station", false });
            sample.add({ 2, "Strange Door", "Research", "Its lock reacts to missiles.", "@door", true }); }
        return sample;
    }

std::string App::MenuValue(const std::string& n) {
        if (n == "game") return game.name; if (n == "world") return CurrentWorld();
        if (n == "energy") return std::to_string((int)std::lround(playMode ? play.health : game.player.maxHealth));
        if (n == "maxenergy") return std::to_string((int)std::lround(playMode ? playRules.maxHealth : game.player.maxHealth));
        if (n == "missiles") { auto it = inv.counts.find(weapons.missileCounter); return std::to_string(it == inv.counts.end() ? 0 : it->second); }
        if (n == "scans") return std::to_string(ShownScans().entries.size());
        if (n == "tip") return menuFill(pickedTip, [&](const std::string& m) { return m == "tip" ? std::string() : MenuValue(m); });
        if (n == "savefile") {   // the "Game Saved!" pop-up: which file, at which station
            const WorldObject* st = ObjById(saveStationId); std::string f = curSlot > 0 ? "FILE " + std::to_string(curSlot) : std::string("TEST FILE");
            return st && !st->name.empty() ? f + "  -  " + st->name : f;
        }
        if (n == "continue") {   // the newest file, in a line: "File 2 · 41% · 3:12"
            int k = NewestSlot(); auto it = slotInfo.find(k); if (!k || it == slotInfo.end()) return "";
            char b[96]; std::snprintf(b, sizeof b, "File %d  -  %d%%  -  %s", k, (int)std::lround(it->second.completion * 100), playTimeText(it->second.playTime).c_str()); return b;
        }
        if (n == "coordsite") return playMode ? coordSite : std::string("Lava Station - Core");
        if (n == "coordarea") return playMode ? coordArea : std::string("Lava area");
        if (n == "coordhow") return playMode ? coordHow : std::string("Decoded from a terminal");
        if (n == "savetitle" || n == "savetext") {   // the "Game Saved!" pop-up: the station's own words (in the editor: the first station's, or the automatic ones)
            const WorldObject* st = ObjById(saveStationId);
            if (!st) for (const WorldObject& o : objects) if (o.kind == ObjKind::SaveStation) { st = &o; break; }
            return n == "savetitle" ? SaveTitle(st) : SaveText(st);
        }
        if (n == "itemname" || n == "name" || n == "itemtitle" || n == "itemtext") {   // the item pop-up (in the editor: the Morph Ball, as an example)
            std::string nm = itemGetNow.name.empty() ? "Morph Ball" : itemGetNow.name;
            if (n == "itemname" || n == "name") return nm;
            GetPopup p = itemGetNow.name.empty() ? popupFor(items, nm, HINT_MORPH) : GetPopup{};
            const std::string& t = itemGetNow.name.empty() ? (n == "itemtitle" ? p.title : p.text) : (n == "itemtitle" ? itemGetNow.title : itemGetNow.text);
            return menuFill(t, [&](const std::string& m) { return m == "itemtitle" || m == "itemtext" ? std::string() : MenuValue(m); });
        }
        if (n == "file" || n == "FILE" || n == "fileaction" || n == "FILEACTION" || n == "fileinfo") {   // the picked file (in the editor: file 1)
            int k = fileMenuSlot > 0 ? fileMenuSlot : 1; auto it = slotInfo.find(k); bool used = it != slotInfo.end(); std::string r;
            if (n == "file" || n == "FILE") r = "File " + std::to_string(k);
            else if (n == "fileaction" || n == "FILEACTION") r = used ? "Continue" : "Start";
            else if (!used) r = "Empty\n\nA new game starts here.";
            else {
                const SaveGame& g = it->second; char b[256];
                std::snprintf(b, sizeof b, "%s%s\n\nTime  %s\nEnergy  %d / %d\nItems  %d%%\nScans  %d", g.world.c_str(), g.place.empty() ? "" : ("  -  " + g.place).c_str(), playTimeText(g.playTime).c_str(),
                              (int)std::lround(g.health), (int)std::lround(g.maxHealth), (int)std::lround(g.completion * 100), (int)g.scans.size());
                r = b;
                if (std::string e = endingOf(g); !e.empty()) r = "CLEARED  -  " + e + "\n" + r;   // (a finished file: its ending first)
            }
            if (n == "FILE" || n == "FILEACTION") for (char& c : r) c = (char)std::toupper((unsigned char)c);
            return r;
        }
        if (n == "start" || n == "START") { std::string k = KeyLabel(VK_RETURN); if (n == "START") for (char& c : k) c = (char)std::toupper((unsigned char)c); return k; }   // the key that starts: {start} "Enter", {START} "ENTER"
        if (n.rfind("key:", 0) == 0) {   // the key an action is on: {key:jump} {key:ball} ...
            std::string a = n.substr(4);
            for (int i = 0; i < (int)Act::COUNT; i++) if (a == actKey((Act)i)) { int vk = settings.keys.key[i][0] ? settings.keys.key[i][0] : settings.keys.key[i][1]; return vk ? KeyLabel(vk) : std::string("(no key)"); }
            return "?";
        }
        return "";
    }

MenuPane App::ScanResultPane() const {   // the text of what was just scanned
        MenuPane p; p.name = "Scan"; p.pos = { 0, -0.14, 0.82 }; p.width = 0.98f; p.height = 0.44f; p.bendX = 0.3f; p.bendY = 0.12f;
        p.color = scanShown.important ? visors.importantColor : 0x6CF0FF; p.backing = 0.7f;
        MenuItem t; t.kind = MenuKind::ScanText; t.x = 0.05f; t.y = 0.07f; t.w = 0.9f; t.h = 0.76f; t.textSize = 32; p.items.push_back(t);
        MenuItem h; h.kind = MenuKind::Text; h.text = "Wheel / W / S: scroll      Click, E or Enter: continue"; h.x = 0.05f; h.y = 0.86f; h.w = 0.9f; h.h = 0.08f; h.textSize = 24; h.alpha = 0.55f; h.align = 2; p.items.push_back(h);
        return p;
    }

void App::GoToPage(int pg, bool remember) {
        if (pg < 0 || pg >= (int)menu.pages.size() || pg == menuPage) return;
        std::vector<int> tabs = menu.tabs(); auto at = [&](int p) { auto it = std::find(tabs.begin(), tabs.end(), p); return it == tabs.end() ? 1000 + p : (int)(it - tabs.begin()); };
        menuSlideDir = at(pg) > at(menuPage) ? 1 : -1; menuSlideT = 0;
        if (remember) menuBack.push_back(menuPage);
        menuPage = pg; menuSel = -2;
    }

void App::MenuDo(const MenuHit& h) {
        if (ShipMenuDo(h.target)) return;   // the gunship's menu
        if (h.target == "save:yes") {
            bool ok = WriteSave(); if (ok) GameSnd(&PlayerSounds::saved); CloseSavePrompt();
            if (ok) if (const WorldObject* st = ObjById(saveStationId)) StartSaveAnim(*st);
            return;
        }   // the Save Station's question
        if (h.target == "save:no") { CloseSavePrompt(); return; }
        switch (h.kind) {
        case 1: GoToPage(h.arg); return;
        case 2: SwitchBeam(h.arg); return;
        case 3: SwitchMissile(h.arg, true); return;
        case 4: menuScan = h.arg; return;
        case 11: menuCat = h.arg; menuItemPick.clear(); return;   // a kind of items
        case 12: { std::vector<InvEntry> es = InventoryEntries(); if (h.arg >= 0 && h.arg < (int)es.size() && es[h.arg].have) menuItemPick = es[h.arg].name; return; }
        case 13: menuLogCat = h.arg; return;   // a log category
        default: break;
        }
        switch (h.act) {
        case MenuAct::Resume: paused = false; Capture(true); GameSnd(&PlayerSounds::menuClose); break;
        case MenuAct::Restart: play.start(player, playRules, playSpawn, playYaw); paused = false; Capture(true); break;
        case MenuAct::Map: OpenMap(); break;
        case MenuAct::Settings: { int op = menu.optionsPage(); if (op >= 0) GoToPage(op); else showSettings = true; break; }
        case MenuAct::Quit: if (menuSession) BackToMainMenu(); else StopPlay(); break;
        case MenuAct::GoTo: { int p = menu.findPage(h.target); if (p >= 0) GoToPage(p); else Toast("No page called " + h.target); break; }
        case MenuAct::Back: if (!menuBack.empty()) { int p = menuBack.back(); menuBack.pop_back(); GoToPage(p, false); } break;
        case MenuAct::QuickSave:
            if (!game.player.quickSave) { Toast("Save at a Save Station"); break; }
            if (play.dead()) break;
            saveStationId = 0; quickSaving = true; if (WriteSave()) { Toast("Saved"); GameSnd(&PlayerSounds::saved); } else Toast("Could not save"); quickSaving = false;
            break;
        default: break;
        }
    }

std::vector<App::InvEntry> App::InventoryEntries() const {
        std::vector<InvEntry> v;
        for (const Beam& b : weapons.beams) v.push_back({ b.name, "Beams", playMode ? OwnsBeam(b) : b.startsOwned, 1, HINT_BEAM });
        for (const MissileType& m : weapons.missileTypes) v.push_back({ m.name, "Beams", playMode ? OwnsMissile(m) : m.startsOwned, 1, HINT_MISSILE });
        if (game.player.morphBall) v.push_back({ "Morph Ball", "Morph Ball", playMode ? HasMorphBall() : game.player.morphBall == 1, 1, HINT_MORPH });
        if (game.player.morphBall && game.player.bombs) v.push_back({ "Bombs", "Morph Ball", playMode ? HasBombs() : game.player.bombs == 1, 1, HINT_BOMBS });
        for (const ItemDef& d : items.items) {
            if (!d.used) continue;
            int have = playMode ? ItemHave(d.name) + (d.startsOwned && !itemCounted(d.type) ? 1 : 0) : (d.startsOwned ? 1 : 0);
            v.push_back({ d.name, itemGroup(d.type), have > 0, have, HINT_NONE });
        }
        return v;
    }

std::vector<std::string> App::InventoryGroups() const { std::vector<std::string> g; for (const InvEntry& e : InventoryEntries()) if (std::find(g.begin(), g.end(), e.group) == g.end()) g.push_back(e.group); return g; }

std::string App::ItemModelFor(const std::string& n) const {   // what the item looks like: its pop-up's model, else its pickup's in this world
        GetPopup p = popupFor(items, n, HINT_NONE); if (!p.model.empty()) return p.model;
        for (const WorldObject& o : objects) if (o.kind == ObjKind::Pickup && o.pickup.name == n && !o.model.empty()) return o.model;
        return "@gem";
    }

void App::DrawMenuPane(ImDrawList* dl, const MenuPane& pn, int paneIdx) {
        float W = (float)MENU_PANE_W, H = (float)menuPaneHeight(pn); ImFont* font = ImGui::GetFont();
        auto C = [&](uint32_t c, float a) { return IM_COL32((c >> 16) & 255, (c >> 8) & 255, c & 255, (int)(std::clamp(a, 0.f, 1.f) * 255)); };
        // the sharp look: boxes with two corners cut off, thin bright frames, a bar on what is picked
        auto cutBox = [&](ImVec2 p0, ImVec2 p1, float cut, ImU32 fill, ImU32 line, float thick) {
            cut = std::min(cut, std::min(p1.x - p0.x, p1.y - p0.y) * 0.45f);
            ImVec2 pts[6] = { ImVec2(p0.x + cut, p0.y), ImVec2(p1.x, p0.y), ImVec2(p1.x, p1.y - cut), ImVec2(p1.x - cut, p1.y), ImVec2(p0.x, p1.y), ImVec2(p0.x, p0.y + cut) };
            if (fill) dl->AddConvexPolyFilled(pts, 6, fill);
            if (line) dl->AddPolyline(pts, 6, line, ImDrawFlags_Closed, thick);
        };
        {   // the pane: dark glass with cut corners, a thin frame, little corner marks
            float cut = std::min(46.f, H * 0.18f);
            if (pn.backing > 0.001f) cutBox(ImVec2(6, 6), ImVec2(W - 6, H - 6), cut, IM_COL32(3, 10, 18, (int)(std::clamp(pn.backing, 0.f, 1.f) * 255)), 0, 0);
            if (pn.frame) {
                cutBox(ImVec2(6, 6), ImVec2(W - 6, H - 6), cut, 0, C(pn.color, 0.7f), 3.f);
                dl->AddLine(ImVec2(6 + cut + 10, 16), ImVec2(6 + cut + 150, 16), C(pn.color, 1), 5);   // a bright mark along the top
                dl->AddLine(ImVec2(W - 16, H - 6 - cut - 10), ImVec2(W - 16, H - 6 - cut - 90), C(pn.color, 0.8f), 4);
            }
        }
        auto text = [&](const std::string& s, float size, ImVec2 a, ImVec2 b, int align, ImU32 col, bool wrap) {
            if (wrap) { dl->AddText(font, size, a, col, s.c_str(), nullptr, b.x - a.x); return; }
            ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0, s.c_str());
            float x = align == 0 ? a.x : align == 2 ? b.x - ts.x : (a.x + b.x - ts.x) * 0.5f; dl->AddText(font, size, ImVec2(x, (a.y + b.y - ts.y) * 0.5f), col, s.c_str());
        };
        auto hit = [&](ImVec4 r, int kind, int arg, MenuAct act = MenuAct::None, const std::string& tg = "") { menuHits.push_back({ paneIdx, r, kind, arg, act, tg }); return (int)menuHits.size() - 1 == menuSel; };
        auto row = [&](ImVec4 r, const std::string& label, float size, uint32_t c, float a, bool sel, bool on, bool enabled, uint32_t textCol = 0) {   // a pickable row
            if (sel) { cutBox(ImVec2(r.x, r.y), ImVec2(r.z, r.w), (r.w - r.y) * 0.3f, C(c, 0.2f * a), C(c, 0.85f * a), 2.f); dl->AddRectFilled(ImVec2(r.x, r.y + 5), ImVec2(r.x + 6, r.w - 5), IM_COL32(235, 252, 255, (int)(255 * a))); }
            else dl->AddLine(ImVec2(r.x + 14, r.w + 2), ImVec2(r.z, r.w + 2), C(c, 0.12f * a), 1.5f);
            ImU32 tc = !enabled ? C(c, 0.25f * a) : textCol ? C(textCol, a) : sel ? IM_COL32(235, 252, 255, (int)(255 * a)) : C(c, 0.85f * a);
            text(label, size, ImVec2(r.x + 44, r.y), ImVec2(r.z - 20, r.w), 0, tc, false);
            if (on) dl->AddCircleFilled(ImVec2(r.x + 30 + 8, (r.y + r.w) * 0.5f), 7, C(c, a));
        };
        for (int ii = 0; ii < (int)pn.items.size(); ii++) {
            const MenuItem& it = pn.items[ii];
            ImVec2 a(it.x * W, it.y * H), b((it.x + it.w) * W, (it.y + it.h) * H); uint32_t c = it.color; float al = it.alpha;
            switch (it.kind) {
            case MenuKind::Panel:
                if (it.filled) dl->AddRectFilled(a, b, C(c, al), it.rounding); else dl->AddRect(a, b, C(c, al), it.rounding, it.thickness, ImDrawFlags_None);
                break;
            case MenuKind::Text: {
                std::string s = menuFill(it.text, [&](const std::string& n) { return MenuValue(n); });
                bool multi = s.find('\n') != std::string::npos || font->CalcTextSizeA(it.textSize, FLT_MAX, 0, s.c_str()).x > b.x - a.x;
                if (multi) dl->AddText(font, it.textSize, a, C(c, al), s.c_str(), nullptr, b.x - a.x); else text(s, it.textSize, a, b, it.align, C(c, al), false);
                break; }
            case MenuKind::Image:
                if (ID3D11ShaderResourceView* im = HudImage(it.image)) dl->AddImage((ImTextureID)(intptr_t)im, a, b, ImVec2(0, 0), ImVec2(1, 1), C(0xFFFFFF, al));
                else dl->AddRect(a, b, C(c, 0.4f * al), 8, 2.f, ImDrawFlags_None);
                break;
            case MenuKind::Button: {
                ImVec4 r(a.x, a.y, b.x, b.y); bool sel = hit(r, 0, 0, it.act, it.target);
                bool off = it.act == MenuAct::QuickSave && !game.player.quickSave;   // (saving only at Save Stations)
                cutBox(a, b, (b.y - a.y) * 0.32f, C(c, (sel ? 0.22f : 0.05f) * al), C(c, (sel ? 0.95f : off ? 0.15f : 0.35f) * al), sel ? 2.5f : 1.5f);
                if (sel) dl->AddRectFilled(ImVec2(a.x + 4, a.y + 8), ImVec2(a.x + 10, b.y - 8), IM_COL32(235, 252, 255, (int)(255 * al)));
                text(menuFill(it.text, [&](const std::string& n) { return MenuValue(n); }), it.textSize, a, b, it.align, off ? C(c, 0.3f * al) : sel ? IM_COL32(235, 252, 255, (int)(255 * al)) : C(c, 0.85f * al), false);
                break; }
            case MenuKind::TabBar: {
                std::vector<int> tabs = menu.tabs(); if (tabs.empty()) break;
                int showPage = playMode ? menuPage : menuEdPage;
                float tw = (b.x - a.x) / tabs.size();
                for (int k = 0; k < (int)tabs.size(); k++) {
                    ImVec2 ta(a.x + tw * k + 8, a.y), tb(a.x + tw * (k + 1) - 8, b.y); bool cur = tabs[k] == showPage;
                    bool sel = hit(ImVec4(ta.x, ta.y, tb.x, tb.y), 1, tabs[k]);
                    float sl = (tb.y - ta.y) * 0.4f; ImVec2 q[4] = { ImVec2(ta.x + sl, ta.y), ImVec2(tb.x, ta.y), ImVec2(tb.x - sl, tb.y), ImVec2(ta.x, tb.y) };   // slanted
                    dl->AddConvexPolyFilled(q, 4, C(c, (cur ? 0.32f : sel ? 0.16f : 0.04f) * al));
                    dl->AddPolyline(q, 4, C(c, (cur || sel ? 0.95f : 0.35f) * al), ImDrawFlags_Closed, cur ? 2.5f : 1.5f);
                    if (cur) dl->AddRectFilled(ImVec2(ta.x + sl * 0.5f, tb.y + 4), ImVec2(tb.x - sl * 0.5f, tb.y + 9), C(c, al));
                    std::string up = menu.pages[tabs[k]].name; for (char& ch : up) ch = (char)std::toupper((unsigned char)ch);
                    text(up, it.textSize, ta, tb, 1, cur ? IM_COL32(235, 252, 255, (int)(255 * al)) : C(c, (sel ? 1.f : 0.7f) * al), false);
                }
                if (tabs.size() > 1) { text("Q", it.textSize * 0.6f, ImVec2(a.x - 40, a.y), ImVec2(a.x - 4, b.y), 1, C(c, 0.5f * al), false); text("E", it.textSize * 0.6f, ImVec2(b.x + 4, a.y), ImVec2(b.x + 40, b.y), 1, C(c, 0.5f * al), false); }
                break; }
            case MenuKind::ItemList: case MenuKind::BeamList: case MenuKind::ScanList: {   // lists: rows, headers, a scroll
                float rh = it.textSize * 1.55f; int key = paneIdx * 256 + ii; float& scroll = menuScroll[key];
                struct Row { std::string label; bool header = false, enabled = true, on = false; int kind = -1, arg = 0; uint32_t col = 0; };
                std::vector<Row> rows;
                if (it.kind == MenuKind::ItemList && it.text == "category") {   // the picked kind's items: picking one shows it in the Item detail
                    std::vector<std::string> gs = InventoryGroups(); std::string g = gs.empty() ? "" : gs[std::clamp(menuCat, 0, (int)gs.size() - 1)];
                    rows.push_back({ g, true });
                    int k = 0;
                    for (const InvEntry& e : InventoryEntries()) {
                        if (e.group != g) { k++; continue; }
                        Row r; r.label = e.have ? e.name : "??????"; r.enabled = e.have; r.kind = 12; r.arg = k++; r.on = e.have && e.name == menuItemPick;
                        if (e.have && e.count > 1) r.label += "  x" + std::to_string(e.count);
                        rows.push_back(r);
                    }
                    if (rows.size() <= 1) rows.push_back({ "Nothing of this kind", true });
                } else if (it.kind == MenuKind::ItemList) {
                    std::string group;
                    for (const ItemDef& d : items.items) {
                        if (!d.used) continue;
                        int have = playMode ? ItemHave(d.name) + (d.startsOwned && !itemCounted(d.type) ? 1 : 0) : (d.startsOwned ? 1 : 0);
                        if (itemGroup(d.type) != group) { group = itemGroup(d.type); rows.push_back({ group, true }); }
                        Row r; r.label = have > 0 ? d.name : "???"; r.enabled = have > 0; if (have > 1 && itemCounted(d.type)) r.label += "  x" + std::to_string(have); rows.push_back(r);
                    }
                    if (rows.empty()) rows.push_back({ "No items in this game yet", true });
                } else if (it.kind == MenuKind::BeamList) {
                    if (!weapons.beams.empty()) rows.push_back({ "Beams", true });
                    for (int i = 0; i < (int)weapons.beams.size(); i++) { bool own = OwnsBeam(weapons.beams[i]); Row r; r.label = own ? weapons.beams[i].name : "???"; r.enabled = own; r.on = weapState.current == i; r.kind = own ? 2 : -1; r.arg = i; rows.push_back(r); }
                    if (!weapons.missileTypes.empty()) rows.push_back({ "Missiles", true });
                    for (int i = 0; i < (int)weapons.missileTypes.size(); i++) { bool own = OwnsMissile(weapons.missileTypes[i]); Row r; r.label = own ? weapons.missileTypes[i].name : "???"; r.enabled = own; r.on = weapState.missile == i; r.kind = own ? 3 : -1; r.arg = i; rows.push_back(r); }
                    if (rows.empty()) rows.push_back({ "No weapons yet", true });
                } else {
                    const ScanLog& lg = ShownScans(); std::vector<std::string> cats = lg.categories();
                    std::string only = it.text == "category" && !cats.empty() ? cats[std::clamp(menuLogCat, 0, (int)cats.size() - 1)] : "";
                    for (const std::string& cat : cats) {
                        if (!only.empty() && cat != only) continue;
                        rows.push_back({ cat, true });
                        for (int i = 0; i < (int)lg.entries.size(); i++) if (lg.entries[i].category == cat) { Row r; r.label = lg.entries[i].name; r.on = i == menuScan; r.kind = 4; r.arg = i; if (lg.entries[i].important) r.col = visors.importantColor; rows.push_back(r); }
                    }
                    if (rows.empty()) rows.push_back({ "Nothing scanned yet", true });
                }
                float total = 0; for (const Row& r : rows) total += r.header ? rh * 0.85f : rh;
                scroll = std::clamp(scroll, 0.f, std::max(0.f, total - (b.y - a.y)));
                dl->PushClipRect(a, b, true);
                float y = a.y - scroll;
                for (const Row& r : rows) {
                    float h = r.header ? rh * 0.85f : rh;
                    if (y + h > a.y - 1 && y < b.y + 1) {
                        if (r.header) {
                            ImVec2 ts = font->CalcTextSizeA(it.textSize * 0.8f, FLT_MAX, 0, r.label.c_str()); float my = y + h * 0.55f;
                            dl->AddText(font, it.textSize * 0.8f, ImVec2(a.x + 8, my - ts.y * 0.5f), C(c, 0.65f * al), r.label.c_str());
                            dl->AddLine(ImVec2(a.x + 20 + ts.x, my), ImVec2(b.x - 8, my), C(c, 0.3f * al), 2);
                        } else {
                            ImVec4 rr(a.x, y + 3, b.x, y + h - 3);
                            bool sel = r.kind >= 0 && y >= a.y - 2 && y + h <= b.y + 2 ? hit(rr, r.kind, r.arg) : false;
                            row(rr, r.label, it.textSize, c, al, sel, r.on, r.enabled, r.col);
                        }
                    }
                    y += h;
                }
                dl->PopClipRect();
                if (total > b.y - a.y) {   // a thin scroll bar
                    float k = (b.y - a.y) / total, y0 = a.y + (scroll / total) * (b.y - a.y);
                    dl->AddRectFilled(ImVec2(b.x - 6, y0), ImVec2(b.x - 1, y0 + (b.y - a.y) * k), C(c, 0.5f * al), 3);
                }
                break; }
            case MenuKind::Categories: {   // kinds to pick: the inventory's (Beams, Morph Ball, Suits...) or the log's (the scan categories)
                bool log = it.text == "log";
                std::vector<std::string> cs = log ? ShownScans().categories() : InventoryGroups();
                int& cur = log ? menuLogCat : menuCat; if (!cs.empty()) cur = std::clamp(cur, 0, (int)cs.size() - 1);
                float rh = it.textSize * 1.75f;
                if (cs.empty()) { text(log ? "Nothing scanned yet" : "Nothing in this game yet", it.textSize * 0.85f, a, ImVec2(b.x, a.y + rh), 0, C(c, 0.4f * al), false); break; }
                for (int k = 0; k < (int)cs.size(); k++) {
                    ImVec4 rr(a.x, a.y + k * rh + 3, b.x, a.y + (k + 1) * rh - 3); if (rr.w > b.y) break;
                    bool sel = hit(rr, log ? 13 : 11, k);
                    bool here = k == cur;
                    if (here && !sel) cutBox(ImVec2(rr.x, rr.y), ImVec2(rr.z, rr.w), (rr.w - rr.y) * 0.3f, C(c, 0.12f * al), C(c, 0.5f * al), 1.5f);
                    row(rr, cs[k], it.textSize, c, al, sel, here, true);
                }
                break; }
            case MenuKind::ItemDetail: {   // the picked item, big: its model turning, its name, what it does (its pop-up text)
                std::vector<InvEntry> es = InventoryEntries(); const InvEntry* e = nullptr;
                for (const InvEntry& x : es) if (x.name == menuItemPick && x.have) e = &x;
                if (!e) { text("Pick something on the right", it.textSize, a, b, 1, C(c, 0.4f * al), false); break; }
                float mh = (b.y - a.y) * 0.46f; ImVec2 m0(a.x + (b.x - a.x) * 0.25f, a.y), m1(b.x - (b.x - a.x) * 0.25f, a.y + mh);
                float cx = (m0.x + m1.x) * 0.5f, by = m1.y - mh * 0.06f, rx = (m1.x - m0.x) * 0.4f;
                for (int k = 0; k < 3; k++) dl->AddEllipse(ImVec2(cx, by), ImVec2(rx * (1 - k * 0.22f), rx * 0.16f * (1 - k * 0.22f)), C(c, (0.45f - k * 0.12f) * al), 0, 48, 2.f);   // a pedestal of light
                imModel = ItemModelFor(e->name); imWantW = std::max(16, (int)(m1.x - m0.x)); imWantH = std::max(16, (int)(m1.y - m0.y));
                if (itemModelView.srv && imDW == imWantW && imDH == imWantH) dl->AddImage((ImTextureID)(intptr_t)itemModelView.srv.Get(), m0, m1, ImVec2(0, 0), ImVec2(1, 1), C(0xFFFFFF, al));
                GetPopup p = popupFor(items, e->name, e->hint);
                std::string title = ItemFill(menuFill(p.title, [&](const std::string& n) { return n == "name" ? e->name : std::string(); }));
                if (title.empty() || title.find('{') != std::string::npos) title = e->name;
                float ty = a.y + mh + it.textSize * 0.4f, ts = it.textSize * 1.35f;
                text(title, ts, ImVec2(a.x, ty), ImVec2(b.x, ty + ts * 1.2f), 1, IM_COL32(235, 252, 255, (int)(255 * al)), false);
                ty += ts * 1.35f; dl->AddLine(ImVec2(a.x + (b.x - a.x) * 0.15f, ty), ImVec2(b.x - (b.x - a.x) * 0.15f, ty), C(c, 0.5f * al), 2.f);
                std::string body = ItemFill(p.text); if (body.empty()) body = e->count > 1 ? "You have " + std::to_string(e->count) + "." : "";
                float tsz = it.textSize; auto measure = [&](const char* q0, const char* q1) { return font->CalcTextSizeA(tsz, FLT_MAX, 0, q0, q1).x; };
                float y2 = ty + tsz * 0.6f;
                for (const TextLine& ln : wrapText(body, b.x - a.x - 20, measure)) {
                    if (y2 + tsz > b.y) break;
                    float lw = measure(body.data() + ln.start, body.data() + ln.end);
                    dl->AddText(font, tsz, ImVec2((a.x + b.x - lw) * 0.5f, y2), C(0xE8F8FF, 0.9f * al), body.data() + ln.start, body.data() + ln.end); y2 += tsz * 1.3f;
                }
                break; }
            case MenuKind::ScanText: {
                const ScanLog& lg = ShownScans(); const ScanEntry* e = scanOpen ? &scanShown : (menuScan >= 0 && menuScan < (int)lg.entries.size() ? &lg.entries[menuScan] : nullptr);
                if (!e) { text("Pick an entry", it.textSize, a, b, 1, C(c, 0.4f * al), false); break; }
                uint32_t hc = e->important ? visors.importantColor : c;
                float ts = it.textSize * 1.5f; dl->AddText(font, ts, a, C(hc, al), e->name.c_str());
                dl->AddText(font, it.textSize * 0.8f, ImVec2(a.x, a.y + ts * 1.15f), C(c, 0.55f * al), (e->category + (e->important ? "   -   important" : "")).c_str());
                float ty = a.y + ts * 1.15f + it.textSize * 1.3f; dl->AddLine(ImVec2(a.x, ty - it.textSize * 0.3f), ImVec2(b.x, ty - it.textSize * 0.3f), C(hc, 0.35f * al), 2);
                {   // the text: scrolls (wheel, W / S) when it is longer than the room it has
                    const char* body = e->text.empty() ? "(no text)" : e->text.c_str(); float wrapW = b.x - a.x - 18;
                    float textH = font->CalcTextSizeA(it.textSize, FLT_MAX, wrapW, body).y + it.textSize * 0.5f, room = b.y - ty;
                    int key = paneIdx * 256 + ii; float& scroll = menuScroll[key];
                    if (menuScrollWho[key] != e->id) { menuScrollWho[key] = e->id; scroll = 0; }   // a new entry starts at its top
                    float most = std::max(0.f, textH - room); scroll = std::clamp(scroll, 0.f, most);
                    dl->PushClipRect(ImVec2(a.x, ty), b, true);
                    dl->AddText(font, it.textSize, ImVec2(a.x, ty - scroll), C(0xE8F8FF, 0.92f * al), body, nullptr, wrapW);
                    dl->PopClipRect();
                    if (most > 0) {
                        float k = room / textH, y0 = ty + (scroll / textH) * room;   // a scroll bar
                        dl->AddRectFilled(ImVec2(b.x - 7, ty), ImVec2(b.x - 2, b.y), C(c, 0.15f * al), 3);
                        dl->AddRectFilled(ImVec2(b.x - 7, y0), ImVec2(b.x - 2, y0 + room * k), C(hc, 0.7f * al), 3);
                        if (scroll < most - 1) {   // more below: a soft fade and a little arrow
                            for (int f = 0; f < 6; f++) dl->AddRectFilled(ImVec2(a.x, b.y - (6 - f) * it.textSize * 0.12f), ImVec2(b.x - 10, b.y - (5 - f) * it.textSize * 0.12f), IM_COL32(3, 10, 18, (int)(pn.backing * 255 * f / 6.f)));
                            float cx = (a.x + b.x) * 0.5f; dl->AddTriangleFilled(ImVec2(cx - 12, b.y - 16), ImVec2(cx + 12, b.y - 16), ImVec2(cx, b.y - 4), C(hc, 0.85f * al));
                        }
                    }
                }
                break; }
            case MenuKind::Options: {   // the player's options: Sound, Graphics, Controls (its own tabs unless it shows one group)
                OptColors oc{ c, it.ownColors ? it.c2 : c, it.ownColors ? it.c3 : 0xEBFCFFu, it.ownColors ? it.c4 : c, al };
                optColSel = &menuSel; DrawOptionsBlock(dl, a, b, it.textSize, oc, it.text, paneIdx * 256 + ii, menuHits, menuSel, paneIdx, true);
                break; }
            case MenuKind::ScanModel: {
                const ScanLog& lg = ShownScans(); const ScanEntry* e = scanOpen ? &scanShown : (menuScan >= 0 && menuScan < (int)lg.entries.size() ? &lg.entries[menuScan] : nullptr);
                float cx = (a.x + b.x) * 0.5f, by = b.y - (b.y - a.y) * 0.08f, rx = (b.x - a.x) * 0.36f;
                for (int k = 0; k < 3; k++) dl->AddEllipse(ImVec2(cx, by), ImVec2(rx * (1 - k * 0.22f), rx * 0.16f * (1 - k * 0.22f)), C(c, (0.5f - k * 0.12f) * al), 0, 48, 2.f);   // a little pedestal of light
                if (!e || e->model.empty()) break;
                smModel = e->model; smWantW = std::clamp((int)(b.x - a.x), 16, 1024); smWantH = std::clamp((int)(b.y - a.y), 16, 1024);
                if (scanModelView.srv && smDW == smWantW && smDH == smWantH) dl->AddImage((ImTextureID)(intptr_t)scanModelView.srv.Get(), a, b, ImVec2(0, 0), ImVec2(1, 1), C(0xFFFFFF, al));
                break; }
            default: break;
            }
        }
    }

void App::StyledText(ImDrawList* dl, ImFont* font, float size, ImVec2 at, ImU32 col, const char* b, const char* e, const TextLook& lk) {
        float bw = std::max(0.f, lk.weight) * size * 0.045f, ow = std::max(0.f, lk.outline) * size * 0.14f;
        float alpha = ((col >> IM_COL32_A_SHIFT) & 255) / 255.f; if (alpha <= 0.002f) return;
        auto stampAlpha = [&](int n) { return n <= 1 ? alpha : 1.f - std::pow(1.f - std::min(alpha, 0.999f), 1.f / std::max(1.f, n * 0.35f)); };   // many stamps add up to about one
        if (ow > 0.2f) {   // the outline: rings out to the letters' thickness + the outline's width
            float R = bw + ow; int rings = std::max(1, (int)std::ceil(R / 1.25f)), dirs = std::clamp((int)(R * 4), 8, 32);
            ImU32 oc = (lk.outlineColor & 0xFF) << 16 | (lk.outlineColor & 0xFF00) | (lk.outlineColor >> 16 & 0xFF); float oa = stampAlpha(rings * dirs / 4);
            ImU32 c = oc | ((ImU32)std::clamp((int)(oa * 255), 0, 255) << IM_COL32_A_SHIFT);
            for (int r = 1; r <= rings; r++) { float rad = R * r / rings; for (int d = 0; d < dirs; d++) { float an = 6.2831853f * (d + 0.5f * (r & 1)) / dirs; dl->AddText(font, size, ImVec2(at.x + std::cos(an) * rad, at.y + std::sin(an) * rad), c, b, e); } }
        }
        if (bw > 0.15f) {   // thicker: the letter a little around itself
            int dirs = std::clamp((int)(bw * 6), 8, 24); float sa = stampAlpha(dirs / 2 + 1); ImU32 c = (col & ~IM_COL32_A_MASK) | ((ImU32)std::clamp((int)(sa * 255), 0, 255) << IM_COL32_A_SHIFT);
            for (float rad : { bw, bw * 0.5f }) for (int d = 0; d < dirs; d++) { float an = 6.2831853f * d / dirs; dl->AddText(font, size, ImVec2(at.x + std::cos(an) * rad, at.y + std::sin(an) * rad), c, b, e); }
            dl->AddText(font, size, at, c, b, e);
        } else dl->AddText(font, size, at, col, b, e);
    }

void App::TextInStyled(ImDrawList* dl, ImFont* font, const std::string& s, float size, ImVec2 a, ImVec2 b, int align, ImU32 col, const TextLook& lk) {
        if (lk.weight <= 0 && lk.outline <= 0) { TextIn(dl, font, s, size, a, b, align, col); return; }
        ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0, s.c_str());
        float x = align == 0 ? a.x : align == 2 ? b.x - ts.x : (a.x + b.x - ts.x) * 0.5f; StyledText(dl, font, size, ImVec2(x, (a.y + b.y - ts.y) * 0.5f), col, s.c_str(), s.c_str() + s.size(), lk);
    }

void App::TextIn(ImDrawList* dl, ImFont* font, const std::string& s, float size, ImVec2 a, ImVec2 b, int align, ImU32 col) {
        ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0, s.c_str());
        float x = align == 0 ? a.x : align == 2 ? b.x - ts.x : (a.x + b.x - ts.x) * 0.5f; dl->AddText(font, size, ImVec2(x, (a.y + b.y - ts.y) * 0.5f), col, s.c_str());
    }

void App::DrawOptionsColumns(ImDrawList* dl, ImVec2 a, ImVec2 b, float ts, const OptColors& oc, int scrollKey, std::vector<MenuHit>& hits, int sel, int pane, bool pages, int part) {   // part: 0 the categories, 1 the list, 2 the picked one, 3 all three side by side
        float al = oc.alpha; uint32_t c = oc.accent; ImFont* font = ImGui::GetFont();
        auto C = [&](uint32_t col, float aa) { return IM_COL32((col >> 16) & 255, (col >> 8) & 255, col & 255, (int)(std::clamp(aa, 0.f, 1.f) * 255)); };
        auto fit = [&](const std::string& s0, float size, ImVec2 p0, ImVec2 p1, int align, ImU32 col) {
            float room = std::max(4.f, p1.x - p0.x); std::string t = s0; float sz = size;
            float w = font->CalcTextSizeA(sz, FLT_MAX, 0, t.c_str()).x;
            if (w > room) { sz = size * std::max(0.78f, room / w); w = font->CalcTextSizeA(sz, FLT_MAX, 0, t.c_str()).x; }
            if (w > room) { while (!t.empty() && font->CalcTextSizeA(sz, FLT_MAX, 0, (t + "...").c_str()).x > room) { t.pop_back(); while (!t.empty() && (t.back() & 0xC0) == 0x80) t.pop_back(); } t += "..."; }
            TextIn(dl, font, t, sz, p0, p1, align, col);
        };
        auto cutBox = [&](ImVec2 p0, ImVec2 p1, float cut, ImU32 fill, ImU32 line, float thick) {
            cut = std::min(cut, std::min(p1.x - p0.x, p1.y - p0.y) * 0.45f);
            ImVec2 pts[6] = { ImVec2(p0.x + cut, p0.y), ImVec2(p1.x, p0.y), ImVec2(p1.x, p1.y - cut), ImVec2(p1.x - cut, p1.y), ImVec2(p0.x, p1.y), ImVec2(p0.x, p0.y + cut) };
            if (fill) dl->AddConvexPolyFilled(pts, 6, fill);
            if (line) dl->AddPolyline(pts, 6, line, ImDrawFlags_Closed, thick);
        };
        auto upper = [](std::string t) { for (char& ch : t) ch = (char)std::toupper((unsigned char)ch); return t; };
        auto hit = [&](ImVec4 r, int kind, int arg) { MenuHit h{ pane, r, kind, arg, MenuAct::None, "" }; hits.push_back(h); return (int)hits.size() - 1 == sel; };
        const auto& defs = optionDefs(); const auto& groups = optionGroups();
        int g = std::clamp(menuOptGroup, 0, (int)groups.size() - 1);
        if (part == 0) ts = std::max(ts, (b.x - a.x) / 13.f); else if (part == 1) ts = std::max(ts, (b.x - a.x) / 18.f);   // (a side pane: the text as big as its width allows)
        float W = b.x - a.x, gap = ts * 0.7f, hintH = ts * 1.6f, bottom = part == 0 || part == 1 ? b.y : b.y - hintH;
        float lx0 = a.x, lx1 = a.x + W * 0.2f, rx1 = b.x, rx0 = b.x - W * 0.36f, cx0 = lx1 + gap, cx1 = rx0 - gap;
        if (part == 0) { lx0 = a.x; lx1 = b.x; } else if (part == 1) { rx0 = a.x + ts * 0.3f; rx1 = b.x; } else if (part == 2) { cx0 = a.x; cx1 = b.x; }
        optColHits = &hits; optColAt = uiClock;
        // ---- left: the categories, one under the other (the open one filled)
        if (part == 3 || part == 0) {
            optColGroupHit = -1; bool anyCat = false;
            int ng = (int)groups.size(); float bh = std::min(ts * 2.3f, (bottom - a.y) / std::max(1, ng) - ts * 0.3f), y = a.y;
            for (int k = 0; k < ng; k++) {
                ImVec2 p0(lx0, y), p1(lx1, y + bh); bool cur = k == g;
                if (cur) optColGroupHit = (int)hits.size();
                bool picked = hit(ImVec4(p0.x, p0.y, p1.x, p1.y), 6, k); anyCat |= picked;
                if (picked && k != g) { menuOptGroup = k; optSelTab = k; }   // (pointing at a category opens it, like Metroid Prime)
                cutBox(p0, p1, ts * 0.55f, C(c, (cur ? 0.3f : picked ? 0.16f : 0.05f) * al), C(c, (cur || picked ? 0.95f : 0.35f) * al), picked ? 2.5f : 1.5f);
                if (cur) dl->AddRectFilled(ImVec2(p1.x + 3, p0.y + bh * 0.25f), ImVec2(p1.x + 7, p1.y - bh * 0.25f), C(oc.picked, al));   // (a notch toward its options)
                fit(upper(groups[k]), ts * 0.95f, ImVec2(p0.x + ts * 0.8f, p0.y), ImVec2(p1.x - ts * 0.5f, p1.y), 0, cur || picked ? C(oc.picked, al) : C(c, 0.7f * al));
                y += bh + ts * 0.3f;
            }
            optColOnCat = anyCat;
        }
        // ---- right: the open category's options (sections as small headings), each with its value, small
        struct Row { int def; std::string head; };
        std::vector<Row> rows; std::string sec = "\x01";
        for (int i = 0; i < (int)defs.size(); i++) {
            const OptionDef& d = defs[i]; if (d.group != groups[g] || !optionShown(settings, d, true)) continue;
            if (d.section != sec) { sec = d.section; if (!sec.empty()) rows.push_back({ -1, sec }); }
            rows.push_back({ i, "" });
        }
        int selDef = -1;
        if (part == 3 || part == 1) {
        optColFirstRow = -1;
        float rh = ts * 1.75f, headH = rh * 0.85f, top = a.y, total = 0; for (const Row& r : rows) total += r.def < 0 ? headH : rh;
        float& scroll = menuScroll[scrollKey]; float room = bottom - top; scroll = std::clamp(scroll, 0.f, std::max(0.f, total - room));
        float want = scroll;
        if (part == 3) cutBox(ImVec2(rx0 - ts * 0.3f, top - ts * 0.3f), ImVec2(rx1, bottom), ts * 0.8f, C(oc.dim, 0.05f * al), C(c, 0.25f * al), 1.f);
        dl->PushClipRect(ImVec2(rx0, top), ImVec2(rx1, bottom), true);
        float y = top - scroll;
        for (const Row& r : rows) {
            float h = r.def < 0 ? headH : rh; bool vis = y + h > top - 1 && y < bottom + 1;
            if (r.def < 0) {
                if (vis) { std::string up = upper(r.head); float hs = ts * 0.7f, my = y + h * 0.6f; ImVec2 tsz = font->CalcTextSizeA(hs, FLT_MAX, 0, up.c_str());
                    dl->AddRectFilled(ImVec2(rx0 + 6, my - hs * 0.2f), ImVec2(rx0 + 6 + hs * 0.4f, my + hs * 0.2f), C(c, 0.9f * al));
                    dl->AddText(font, hs, ImVec2(rx0 + 10 + hs * 0.6f, my - tsz.y * 0.5f), C(c, 0.8f * al), up.c_str());
                    dl->AddLine(ImVec2(rx0 + 18 + hs * 0.6f + tsz.x, my), ImVec2(rx1 - 10, my), C(c, 0.2f * al), 1.f); }
                y += h; continue;
            }
            const OptionDef& d = defs[r.def];
            ImVec4 rr(rx0, y + 2, rx1 - 10, y + h - 2); bool inView = y >= top - 2 && y + h <= bottom + 2;
            if (optColFirstRow < 0) optColFirstRow = (int)hits.size();
            bool picked = hit(rr, d.type == OptType::Key ? 7 : 5, r.def); MenuHit& mh = hits.back(); mh.hidden = !inView;
            float valX = rr.z - (rr.z - rr.x) * 0.42f; mh.vx0 = valX; mh.vx1 = rr.z - 6;
            if (picked) { selDef = r.def; if (!inView) want = y < top ? scroll - (top - y) : scroll + (y + h - bottom); }
            bool lit = picked;
            if (vis) {
                if (picked) { cutBox(ImVec2(rr.x, rr.y), ImVec2(rr.z, rr.w), ts * 0.45f, C(c, 0.18f * al), C(c, 0.8f * al), 1.5f); dl->AddRectFilled(ImVec2(rr.x, rr.y + 3), ImVec2(rr.x + 4, rr.w - 3), C(oc.picked, al)); }
                else dl->AddLine(ImVec2(rr.x + 10, rr.w + 1), ImVec2(rr.z, rr.w + 1), C(c, 0.1f * al), 1.f);
                ImU32 lc = picked || lit ? C(oc.picked, al) : C(oc.text, 0.9f * al);
                fit(d.label, ts * 0.9f, ImVec2(rr.x + 14, rr.y), ImVec2(d.type == OptType::Reset ? rr.z - 8 : valX - 8, rr.w), 0, d.type == OptType::Reset && !picked ? C(oc.dim, 0.6f * al) : lc);
                if (d.type == OptType::Key) {
                    int k0 = settings.keys.key[d.act][0], k1 = settings.keys.key[d.act][1];
                    fit(std::string(k0 ? KeyLabel(k0) : "-") + (k1 ? "  /  " + std::string(KeyLabel(k1)) : ""), ts * 0.8f, ImVec2(valX, rr.y), ImVec2(rr.z - 8, rr.w), 2, C(c, 0.85f * al));
                } else if (d.type != OptType::Reset) fit(optionText(settings, d), ts * 0.8f, ImVec2(valX, rr.y), ImVec2(rr.z - 8, rr.w), 2, C(c, (picked ? 1.f : 0.75f) * al));
            }
            y += h;
        }
        dl->PopClipRect();
        if (want != scroll) scroll = std::clamp(want, 0.f, std::max(0.f, total - room));
        if (total > room) { float k = room / total, y0 = top + (scroll / total) * room; dl->AddRectFilled(ImVec2(rx1 - 5, top), ImVec2(rx1 - 3, bottom), C(c, 0.12f * al)); dl->AddRectFilled(ImVec2(rx1 - 6, y0), ImVec2(rx1 - 2, y0 + room * k), C(c, 0.75f * al)); }
        if (selDef >= 0) optColDef = selDef;
        optColPicked = selDef;
        }
        if (part == 0 || part == 1) return;
        if (part == 2) selDef = optColPicked;   // (the list is on another pane: what it had picked)
        bool onCat = part == 2 ? optColOnCat : sel >= 0 && sel < (int)hits.size() && hits[sel].kind == 6;
        int showDef = selDef >= 0 ? selDef : (!onCat && optColDef >= 0 && optColDef < (int)defs.size() && defs[optColDef].group == groups[g]) ? optColDef : -1;
        // ---- the middle: the category's name on top; the picked option big - its value to change (the mouse can use it), what it does
        {
            MenuHit none{ pane, ImVec4(0, 0, 0, 0), 5, -1, MenuAct::None, "" }; none.noKeys = true; size_t bigAt = hits.size(); hits.push_back(none);   // (always one: the hits after it keep their places)
            ImVec2 p0(cx0, a.y), p1(cx1, bottom); float pad = ts * 0.8f;
            cutBox(p0, p1, ts * 1.2f, C(oc.dim, 0.08f * al), C(c, 0.4f * al), 1.5f);
            fit(upper(groups[g]), ts * 1.35f, ImVec2(p0.x + pad, p0.y + pad * 0.4f), ImVec2(p1.x - pad, p0.y + pad * 0.4f + ts * 1.7f), 1, C(c, al));
            float ly = p0.y + pad * 0.4f + ts * 1.9f; dl->AddLine(ImVec2(p0.x + pad * 2, ly), ImVec2(p1.x - pad * 2, ly), C(c, 0.45f * al), 1.f);
            float yy = ly + ts * 0.9f;
            if (showDef < 0) {
                fit(onCat ? "Its options are on the right" : "Pick an option on the right", ts * 0.85f, ImVec2(p0.x + pad, yy), ImVec2(p1.x - pad, yy + ts * 1.3f), 1, C(oc.text, 0.6f * al));
            } else {
                const OptionDef& d = defs[showDef];
                fit(d.label, ts * 1.25f, ImVec2(p0.x + pad, yy), ImVec2(p1.x - pad, yy + ts * 1.7f), 1, C(oc.picked, al)); yy += ts * 2.2f;
                float vh = ts * 2.0f, vx0 = p0.x + pad * 1.5f, vx1 = p1.x - pad * 1.5f, my = yy + vh * 0.5f;
                if (d.type != OptType::Reset) {
                    MenuHit big{ pane, ImVec4(vx0, yy, vx1, yy + vh), d.type == OptType::Key ? 7 : 5, showDef, MenuAct::None, "" }; big.noKeys = true; big.vx0 = vx0; big.vx1 = vx1;
                    float v = optionGet(settings, d); bool keyed = selDef >= 0;
                    switch (d.type) {
                    case OptType::Slider: {
                        float numW = ts * 4.2f, bx1 = vx1 - numW, k = std::clamp((v - d.lo) / std::max(1e-6f, d.hi - d.lo), 0.f, 1.f); big.vx1 = bx1;
                        int segs = std::max(10, std::min(28, (int)((bx1 - vx0) / (ts * 0.6f)))); float sw = (bx1 - vx0) / segs;
                        for (int s2 = 0; s2 < segs; s2++) { bool on = (s2 + 0.5f) / segs <= k; dl->AddRectFilled(ImVec2(vx0 + s2 * sw + 1, my - ts * 0.42f), ImVec2(vx0 + (s2 + 1) * sw - 1, my + ts * 0.42f), C(c, (on ? 0.9f : 0.14f) * al)); }
                        fit(optionText(settings, d), ts * 1.05f, ImVec2(bx1 + 8, yy), ImVec2(vx1, yy + vh), 2, C(oc.picked, al));
                        break; }
                    case OptType::Toggle: {
                        bool on = v > 0.5f; float hw = std::min((vx1 - vx0) * 0.3f, ts * 5.f), x0 = (vx0 + vx1) * 0.5f - hw, hh = ts * 0.75f;
                        big.r = ImVec4(x0, my - hh, x0 + hw * 2, my + hh); big.vx0 = x0; big.vx1 = x0 + hw * 2;
                        for (int s2 = 0; s2 < 2; s2++) {
                            bool here = (s2 == 1) == on; ImVec2 q0(x0 + s2 * hw, my - hh), q1(x0 + (s2 + 1) * hw - (s2 == 0 ? 3 : 0), my + hh); uint32_t fc2 = s2 == 0 ? oc.dim : c;
                            dl->AddRectFilled(q0, q1, C(fc2, (here ? (s2 == 0 ? 0.55f : 0.85f) : 0.06f) * al)); dl->AddRect(q0, q1, C(fc2, (here ? 0.95f : 0.3f) * al), 0, 1.5f, ImDrawFlags_None);
                            TextIn(dl, font, s2 == 0 ? "OFF" : "ON", ts * 0.95f, q0, q1, 1, here ? C(s2 == 0 ? oc.text : 0x041018, al) : C(oc.dim, 0.6f * al));
                        }
                        break; }
                    case OptType::Choice: case OptType::Preset: {
                        int ci = (int)std::lround(v); int nC = d.type == OptType::Preset ? (int)presets.size() : (int)d.choices.size();
                        bool canL = d.type == OptType::Preset ? (ci != 0 && nC > 0) : ci > 0, canR = d.type == OptType::Preset ? (ci < nC - 1 && nC > 0) : ci < nC - 1; float aw = ts * 0.45f;
                        ImVec2 q0(vx0, my - ts * 0.85f), q1(vx1, my + ts * 0.85f);
                        cutBox(q0, q1, ts * 0.45f, C(c, 0.12f * al), C(c, 0.75f * al), 1.5f);
                        dl->AddTriangleFilled(ImVec2(q0.x + aw * 0.8f, my), ImVec2(q0.x + aw * 2.2f, my - aw), ImVec2(q0.x + aw * 2.2f, my + aw), canL ? C(c, al) : C(c, 0.15f * al));
                        dl->AddTriangleFilled(ImVec2(q1.x - aw * 0.8f, my), ImVec2(q1.x - aw * 2.2f, my - aw), ImVec2(q1.x - aw * 2.2f, my + aw), canR ? C(c, al) : C(c, 0.15f * al));
                        fit(optionText(settings, d), ts * 1.05f, ImVec2(q0.x + aw * 3, yy), ImVec2(q1.x - aw * 3, yy + vh), 1, C(oc.picked, al));
                        break; }
                    case OptType::Key: {
                        float bw = (vx1 - vx0 - 10) * 0.5f;
                        for (int s2 = 0; s2 < 2; s2++) {
                            ImVec2 q0(vx0 + s2 * (bw + 10), yy + 3), q1(q0.x + bw, yy + vh - 3);
                            bool cap = bindCapture == d.act * 2 + s2, here = keyed && menuBindSlot == s2; int vk = settings.keys.key[d.act][s2];
                            float pulse = cap ? 0.5f + 0.5f * std::sin((float)uiClock * 8) : 0;
                            cutBox(q0, q1, ts * 0.35f, C(c, (cap ? 0.25f + 0.25f * pulse : here ? 0.3f : 0.06f) * al), C(c, (here || cap ? 0.95f : 0.35f) * al), here || cap ? 2.f : 1.f);
                            fit(cap ? "press a key" : vk ? KeyLabel(vk) : "-", ts * 0.95f, ImVec2(q0.x + 4, q0.y), ImVec2(q1.x - 4, q1.y), 1, cap || here ? C(oc.picked, al) : vk ? C(c, 0.9f * al) : C(oc.dim, 0.6f * al));
                        }
                        break; }
                    default: break;
                    }
                    hits[bigAt] = big;   // (the keys never land on it, the mouse can)
                    yy += vh + ts * 0.9f;
                }
                dl->AddLine(ImVec2(p0.x + pad * 2, yy - ts * 0.3f), ImVec2(p1.x - pad * 2, yy - ts * 0.3f), C(c, 0.2f * al), 1.f);
                std::string tip = d.type == OptType::Reset ? "Every option on this page goes back to how the game starts." : d.tip;
                if (!tip.empty()) {
                    float tsz = ts * 0.85f; auto measure = [&](const char* q0, const char* q1) { return font->CalcTextSizeA(tsz, FLT_MAX, 0, q0, q1).x; };
                    for (const TextLine& ln : wrapText(tip, p1.x - p0.x - pad * 2, measure)) {
                        if (yy + tsz > p1.y - pad * 0.5f) break;
                        float lw = font->CalcTextSizeA(tsz, FLT_MAX, 0, tip.data() + ln.start, tip.data() + ln.end).x;
                        dl->AddText(font, tsz, ImVec2((p0.x + p1.x - lw) * 0.5f, yy), C(oc.text, 0.82f * al), tip.data() + ln.start, tip.data() + ln.end); yy += tsz * 1.35f;
                    }
                }
            }
        }
        // ---- the keys, in little boxes, in the middle at the bottom
        {
            const MenuHit* cur = part == 3 && sel >= 0 && sel < (int)hits.size() ? &hits[sel] : nullptr;
            MenuHit fake{}; if (part == 2) { fake.kind = onCat ? 6 : showDef >= 0 && defs[showDef].type == OptType::Key ? 7 : 5; fake.arg = std::max(0, showDef); cur = &fake; }
            std::vector<std::pair<std::string, std::string>> keys;
            if (bindCapture >= 0) keys = { { "any key", "set it" }, { "Esc", "never mind" } };
            else if (cur && cur->kind == 6) keys = { { "W/S", "category" }, { "D", "its options" }, { pages ? "Q/E" : "Esc", pages ? "pages" : "back" } };
            else if (cur && cur->kind == 7) keys = { { "W/S", "pick" }, { "A/D", "which key" }, { "Enter", "set it" }, { "Del", "none" }, { "Esc", "categories" } };
            else if (cur && cur->kind == 5 && defs[cur->arg].type == OptType::Reset) keys = { { "W/S", "pick" }, { "Enter", "back to the start values" }, { "Esc", "categories" } };
            else keys = { { "W/S", "pick" }, { "A/D", "change" }, { "Esc", "categories" } };
            float ks = ts * 0.72f, totalW = 0;
            for (auto& kk : keys) totalW += font->CalcTextSizeA(ks, FLT_MAX, 0, kk.second.c_str()).x + font->CalcTextSizeA(ks, FLT_MAX, 0, kk.first.c_str()).x + ks * 3.2f;
            float x = (a.x + b.x - totalW) * 0.5f, my = (bottom + b.y) * 0.5f;   // (part 2: a and b are the middle pane's)
            for (auto& kk : keys) {
                float kw = font->CalcTextSizeA(ks, FLT_MAX, 0, kk.first.c_str()).x + ks;
                ImVec2 k0(x, my - ks * 0.75f), k1(x + kw, my + ks * 0.75f);
                dl->AddRect(k0, k1, C(c, 0.7f * al), 0, 1.f, ImDrawFlags_None); TextIn(dl, font, kk.first, ks, k0, k1, 1, C(oc.picked, 0.9f * al));
                x += kw + ks * 0.4f; dl->AddText(font, ks, ImVec2(x, my - ks * 0.5f), C(c, 0.6f * al), kk.second.c_str());
                x += font->CalcTextSizeA(ks, FLT_MAX, 0, kk.second.c_str()).x + ks * 1.8f;
            }
        }
    }

void App::DrawOptionsBlock(ImDrawList* dl, ImVec2 a, ImVec2 b, float ts, const OptColors& oc, const std::string& group, int scrollKey, std::vector<MenuHit>& hits, int sel, int pane, bool pages) {
        float al = oc.alpha; uint32_t c = oc.accent; ImFont* font = ImGui::GetFont();
        auto C = [&](uint32_t col, float aa) { return IM_COL32((col >> 16) & 255, (col >> 8) & 255, col & 255, (int)(std::clamp(aa, 0.f, 1.f) * 255)); };
        // a text that always fits its box: a little smaller if it must, then cut off with "..."
        auto fit = [&](const std::string& s, float size, ImVec2 p0, ImVec2 p1, int align, ImU32 col) {
            float room = std::max(4.f, p1.x - p0.x); std::string t = s; float sz = size;
            float w = font->CalcTextSizeA(sz, FLT_MAX, 0, t.c_str()).x;
            if (w > room) { sz = size * std::max(0.78f, room / w); w = font->CalcTextSizeA(sz, FLT_MAX, 0, t.c_str()).x; }
            if (w > room) {
                while (!t.empty() && font->CalcTextSizeA(sz, FLT_MAX, 0, (t + "...").c_str()).x > room) { t.pop_back(); while (!t.empty() && (t.back() & 0xC0) == 0x80) t.pop_back(); }
                t += "...";
            }
            TextIn(dl, font, t, sz, p0, p1, align, col);
        };
        // a box with two corners cut off (top left, bottom right): the sharp look
        auto cutBox = [&](ImVec2 p0, ImVec2 p1, float cut, ImU32 fill, ImU32 line, float thick) {
            cut = std::min(cut, std::min(p1.x - p0.x, p1.y - p0.y) * 0.45f);
            ImVec2 pts[6] = { ImVec2(p0.x + cut, p0.y), ImVec2(p1.x, p0.y), ImVec2(p1.x, p1.y - cut), ImVec2(p1.x - cut, p1.y), ImVec2(p0.x, p1.y), ImVec2(p0.x, p0.y + cut) };
            if (fill) dl->AddConvexPolyFilled(pts, 6, fill);
            if (line) dl->AddPolyline(pts, 6, line, ImDrawFlags_Closed, thick);
        };
        auto hit = [&](ImVec4 r, int kind, int arg) { MenuHit h{ pane, r, kind, arg, MenuAct::None, "" }; hits.push_back(h); return (int)hits.size() - 1 == sel; };
        const auto& defs = optionDefs(); const auto& groups = optionGroups();
        int g = -1; for (int k = 0; k < (int)groups.size(); k++) if (groups[k] == group) g = k;
        {   // the options in columns: on one pane (when there is room), or each part on a pane of its own ("@categories", "@list", "@detail")
            int part = group == "@categories" ? 0 : group == "@list" ? 1 : group == "@detail" ? 2 : g < 0 && (b.x - a.x) > ts * 34 ? 3 : -1;
            if (part >= 0) { DrawOptionsColumns(dl, a, b, ts, oc, scrollKey, hits, sel, pane, pages, part); return; }
        }
        float top = a.y;
        if (g < 0) {   // the tabs: slanted, the open one filled with a bright line under it
            g = std::clamp(menuOptGroup, 0, (int)groups.size() - 1);
            float th = ts * 1.55f, gap = ts * 0.35f, tw = std::min((b.x - a.x - gap * (groups.size() - 1)) / groups.size(), ts * 9.f), sl = th * 0.35f;
            for (int k = 0; k < (int)groups.size(); k++) {
                ImVec2 ta(a.x + (tw + gap) * k, a.y), tb(ta.x + tw, a.y + th); bool cur = k == g;
                bool picked = hit(ImVec4(ta.x, ta.y, tb.x, tb.y), 6, k);
                ImVec2 q[4] = { ImVec2(ta.x + sl, ta.y), ImVec2(tb.x, ta.y), ImVec2(tb.x - sl, tb.y), ImVec2(ta.x, tb.y) };
                dl->AddConvexPolyFilled(q, 4, C(c, (cur ? 0.32f : picked ? 0.16f : 0.05f) * al));
                dl->AddPolyline(q, 4, C(c, (cur || picked ? 0.95f : 0.3f) * al), ImDrawFlags_Closed, picked ? 2.5f : 1.5f);
                std::string up = groups[k]; for (char& ch : up) ch = (char)std::toupper((unsigned char)ch);
                fit(up, ts * 0.95f, ImVec2(ta.x + sl, ta.y), ImVec2(tb.x - sl, tb.y), 1, cur || picked ? C(oc.picked, al) : C(c, 0.65f * al));
            }
            dl->AddLine(ImVec2(a.x, a.y + th + 3), ImVec2(b.x, a.y + th + 3), C(c, 0.35f * al), 1.5f);
            { ImVec2 ta(a.x + (tw + gap) * g, a.y); dl->AddRectFilled(ImVec2(ta.x, a.y + th + 1), ImVec2(ta.x + tw, a.y + th + 5), C(c, al)); }
            top = a.y + th + ts * 0.6f;
        }
        float hintH = ts * 1.3f, bottom = b.y - hintH, rh = ts * 1.7f;
        // the description panel: to the right when there is room, else a strip at the bottom
        bool side = (b.x - a.x) > ts * 30;
        float listR = side ? a.x + (b.x - a.x) * 0.63f : b.x, descH = side ? 0 : ts * 3.2f;
        float listBottom = bottom - descH;
        float& scroll = menuScroll[scrollKey];
        struct Row { int def; std::string head; };
        std::vector<Row> rows; std::string sec = "\x01";
        for (int i = 0; i < (int)defs.size(); i++) {
            const OptionDef& d = defs[i]; if (d.group != groups[g] || !optionShown(settings, d, true)) continue;
            if (d.section != sec) { sec = d.section; if (!sec.empty()) rows.push_back({ -1, sec }); }
            rows.push_back({ i, "" });
        }
        float headH = rh * 0.9f, total = 0; for (const Row& r : rows) total += r.def < 0 ? headH : rh;
        float room = listBottom - top; scroll = std::clamp(scroll, 0.f, std::max(0.f, total - room));
        float rowR = listR - 12, valW = std::clamp((rowR - a.x) * 0.44f, ts * 7.f, ts * 13.f), valX = rowR - valW - 8, want = scroll;
        int selDef = -1;
        dl->PushClipRect(ImVec2(a.x, top), ImVec2(listR, listBottom), true);
        float y = top - scroll;
        for (const Row& r : rows) {
            float h = r.def < 0 ? headH : rh;
            bool vis = y + h > top - 1 && y < listBottom + 1;
            if (r.def < 0) {   // a section: a small square, its name in capitals, a thin line
                if (vis) {
                    std::string up = r.head; for (char& ch : up) ch = (char)std::toupper((unsigned char)ch);
                    float hs = ts * 0.72f, my = y + h * 0.62f; ImVec2 tsz = font->CalcTextSizeA(hs, FLT_MAX, 0, up.c_str());
                    dl->AddRectFilled(ImVec2(a.x + 4, my - hs * 0.22f), ImVec2(a.x + 4 + hs * 0.44f, my + hs * 0.22f), C(c, 0.9f * al));
                    dl->AddText(font, hs, ImVec2(a.x + 8 + hs * 0.7f, my - tsz.y * 0.5f), C(c, 0.85f * al), up.c_str());
                    dl->AddLine(ImVec2(a.x + 18 + hs * 0.7f + tsz.x, my), ImVec2(rowR, my), C(c, 0.22f * al), 1.f);
                }
                y += h; continue;
            }
            const OptionDef& d = defs[r.def];
            ImVec4 rr(a.x, y + 2, rowR, y + h - 2); bool inView = y >= top - 2 && y + h <= listBottom + 2;
            bool picked = hit(rr, d.type == OptType::Key ? 7 : 5, r.def); MenuHit& mh = hits.back(); mh.hidden = !inView;
            if (picked) { selDef = r.def; if (!inView) want = y < top ? scroll - (top - y) : scroll + (y + h - listBottom); }
            float vx1 = rowR - 6; mh.vx0 = valX; mh.vx1 = vx1;
            if (vis) {
                float my = (rr.y + rr.w) * 0.5f;
                if (picked) { cutBox(ImVec2(rr.x, rr.y), ImVec2(rr.z, rr.w), ts * 0.45f, C(c, 0.16f * al), C(c, 0.75f * al), 1.5f); dl->AddRectFilled(ImVec2(rr.x, rr.y + 3), ImVec2(rr.x + 4, rr.w - 3), C(oc.picked, al)); }
                else dl->AddLine(ImVec2(rr.x + 10, rr.w + 1), ImVec2(rr.z, rr.w + 1), C(c, 0.1f * al), 1.f);
                ImU32 lc = picked ? C(oc.picked, al) : C(oc.text, 0.9f * al), dim = C(oc.dim, 0.6f * al);
                if (d.type == OptType::Reset) { fit(d.label, ts * 0.9f, ImVec2(rr.x + 16, rr.y), ImVec2(rr.z - 10, rr.w), 0, picked ? lc : dim); y += h; continue; }
                fit(d.label, ts * 0.92f, ImVec2(rr.x + 16, rr.y), ImVec2(valX - 12, rr.w), 0, lc);
                float v = optionGet(settings, d);
                switch (d.type) {
                case OptType::Slider: {   // a segmented bar, the number after it
                    float numW = ts * 3.4f, bx0 = valX, bx1 = vx1 - numW, k = std::clamp((v - d.lo) / std::max(1e-6f, d.hi - d.lo), 0.f, 1.f);
                    mh.vx0 = bx0; mh.vx1 = bx1;
                    int segs = std::max(8, std::min(20, (int)((bx1 - bx0) / (ts * 0.55f)))); float sw = (bx1 - bx0) / segs;
                    for (int s2 = 0; s2 < segs; s2++) {
                        bool on = (s2 + 0.5f) / segs <= k;
                        dl->AddRectFilled(ImVec2(bx0 + s2 * sw + 1, my - ts * 0.22f), ImVec2(bx0 + (s2 + 1) * sw - 1, my + ts * 0.22f), C(c, (on ? (picked ? 0.95f : 0.7f) : 0.14f) * al));
                    }
                    fit(optionText(settings, d), ts * 0.85f, ImVec2(bx1 + 6, rr.y), ImVec2(vx1, rr.w), 2, lc);
                    break; }
                case OptType::Toggle: {   // OFF | ON, the chosen half filled
                    bool on = v > 0.5f; float hw = std::min(valW * 0.5f, ts * 3.2f), x0 = vx1 - hw * 2, hh = ts * 0.5f;
                    for (int s2 = 0; s2 < 2; s2++) {
                        bool here = (s2 == 1) == on; ImVec2 p0(x0 + s2 * hw, my - hh), p1(x0 + (s2 + 1) * hw - (s2 == 0 ? 2 : 0), my + hh);
                        uint32_t fc2 = s2 == 0 ? oc.dim : c;
                        dl->AddRectFilled(p0, p1, C(fc2, (here ? (s2 == 0 ? 0.55f : 0.85f) : 0.06f) * al));
                        dl->AddRect(p0, p1, C(fc2, (here ? 0.9f : 0.3f) * al), 0, 1.f, ImDrawFlags_None);
                        TextIn(dl, font, s2 == 0 ? "OFF" : "ON", ts * 0.78f, p0, p1, 1, here ? C(s2 == 0 ? oc.text : 0x041018, al) : dim);
                    }
                    break; }
                case OptType::Choice: case OptType::Preset: {   // < value > in a sharp box (a preset: the game's presets, or Custom)
                    int ci = (int)std::lround(v); int nChoices = d.type == OptType::Preset ? (int)presets.size() : (int)d.choices.size();
                    bool canL = d.type == OptType::Preset ? (ci != 0 && nChoices > 0) : ci > 0, canR = d.type == OptType::Preset ? (ci < nChoices - 1 && nChoices > 0) : ci < nChoices - 1; float aw = ts * 0.3f;
                    ImVec2 p0(valX, my - ts * 0.55f), p1(vx1, my + ts * 0.55f);
                    cutBox(p0, p1, ts * 0.3f, C(c, (picked ? 0.14f : 0.05f) * al), C(c, (picked ? 0.7f : 0.25f) * al), 1.f);
                    dl->AddTriangleFilled(ImVec2(p0.x + aw * 0.8f, my), ImVec2(p0.x + aw * 2.2f, my - aw), ImVec2(p0.x + aw * 2.2f, my + aw), canL ? C(c, al) : C(c, 0.15f * al));
                    dl->AddTriangleFilled(ImVec2(p1.x - aw * 0.8f, my), ImVec2(p1.x - aw * 2.2f, my - aw), ImVec2(p1.x - aw * 2.2f, my + aw), canR ? C(c, al) : C(c, 0.15f * al));
                    fit(optionText(settings, d), ts * 0.85f, ImVec2(p0.x + aw * 3, rr.y), ImVec2(p1.x - aw * 3, rr.w), 1, lc);
                    break; }
                case OptType::Key: {   // two keys, each in a sharp box
                    float bw = (vx1 - valX - 8) * 0.5f;
                    for (int s2 = 0; s2 < 2; s2++) {
                        ImVec2 p0(valX + s2 * (bw + 8), rr.y + 5), p1(p0.x + bw, rr.w - 5);
                        bool cap = bindCapture == d.act * 2 + s2, here = picked && menuBindSlot == s2; int vk = settings.keys.key[d.act][s2];
                        float pulse = cap ? 0.5f + 0.5f * std::sin((float)uiClock * 8) : 0;
                        cutBox(p0, p1, ts * 0.25f, C(c, (cap ? 0.25f + 0.25f * pulse : here ? 0.3f : 0.06f) * al), C(c, (here || cap ? 0.95f : 0.35f) * al), here || cap ? 2.f : 1.f);
                        fit(cap ? "press a key" : vk ? KeyLabel(vk) : "-", ts * 0.8f, ImVec2(p0.x + 4, p0.y), ImVec2(p1.x - 4, p1.y), 1, cap || here ? C(oc.picked, al) : vk ? C(c, 0.9f * al) : dim);
                    }
                    break; }
                default: break;
                }
            }
            y += h;
        }
        dl->PopClipRect();
        if (want != scroll) scroll = std::clamp(want, 0.f, std::max(0.f, total - room));
        if (total > room) {   // a thin scroll bar
            float k = room / total, y0 = top + (scroll / total) * room;
            dl->AddRectFilled(ImVec2(listR - 5, top), ImVec2(listR - 3, listBottom), C(c, 0.12f * al));
            dl->AddRectFilled(ImVec2(listR - 6, y0), ImVec2(listR - 2, y0 + room * k), C(c, 0.75f * al));
        }
        {   // what the picked option does
            ImVec2 p0 = side ? ImVec2(listR + ts * 0.6f, top) : ImVec2(a.x, listBottom + ts * 0.3f), p1 = side ? ImVec2(b.x, bottom - ts * 0.3f) : ImVec2(b.x, bottom - ts * 0.2f);
            cutBox(p0, p1, ts * 0.8f, C(oc.dim, 0.08f * al), C(c, 0.35f * al), 1.f);
            if (selDef >= 0) {
                const OptionDef& d = defs[selDef]; float pad = ts * 0.6f;
                std::string tip = d.tip.empty() ? std::string() : d.tip;
                if (side) {
                    fit(d.label, ts * 1.05f, ImVec2(p0.x + pad, p0.y + pad * 0.5f), ImVec2(p1.x - pad, p0.y + pad * 0.5f + ts * 1.4f), 0, C(oc.picked, al));
                    float ly = p0.y + pad * 0.5f + ts * 1.6f; dl->AddLine(ImVec2(p0.x + pad, ly), ImVec2(p1.x - pad, ly), C(c, 0.4f * al), 1.f);
                    if (d.type != OptType::Key && d.type != OptType::Reset) fit(optionText(settings, d), ts * 0.85f, ImVec2(p0.x + pad, ly + ts * 0.3f), ImVec2(p1.x - pad, ly + ts * 1.4f), 0, C(c, al));
                    if (!tip.empty()) {
                        float tsz = ts * 0.8f; auto measure = [&](const char* q0, const char* q1) { return font->CalcTextSizeA(tsz, FLT_MAX, 0, q0, q1).x; };
                        float ty = ly + ts * 1.7f;
                        for (const TextLine& ln : wrapText(tip, p1.x - p0.x - pad * 2, measure)) {
                            if (ty + tsz > p1.y - pad * 0.5f) break;
                            dl->AddText(font, tsz, ImVec2(p0.x + pad, ty), C(oc.text, 0.8f * al), tip.data() + ln.start, tip.data() + ln.end); ty += tsz * 1.3f;
                        }
                    }
                } else {
                    fit(d.label + (tip.empty() ? "" : ":  " + tip), ts * 0.8f, ImVec2(p0.x + pad, p0.y), ImVec2(p1.x - pad, p1.y), 0, C(oc.text, 0.85f * al));
                }
            }
        }
        {   // the keys, in little boxes, at the bottom right
            const MenuHit* cur = sel >= 0 && sel < (int)hits.size() ? &hits[sel] : nullptr;
            std::vector<std::pair<std::string, std::string>> keys;
            if (bindCapture >= 0) keys = { { "any key", "set it" }, { "Esc", "never mind" } };
            else if (cur && cur->kind == 7) keys = { { "A/D", "which key" }, { "Enter", "set it" }, { "Del", "none" } };
            else if (cur && cur->kind == 5 && defs[cur->arg].type == OptType::Reset) keys = { { "Enter", "back to the start values" } };
            else if (cur && cur->kind == 6) keys = { { "A/D", "the other pages" } };
            else if (pages) keys = { { "W/S", "pick" }, { "A/D", "change" }, { "Q/E", "pages" } };
            else keys = { { "W/S", "pick" }, { "A/D", "change" }, { "Esc", "back" } };
            float ks = ts * 0.7f, x = b.x - 4, my = (bottom + b.y) * 0.5f;
            for (int k = (int)keys.size() - 1; k >= 0; k--) {
                float lw = font->CalcTextSizeA(ks, FLT_MAX, 0, keys[k].second.c_str()).x, kw = font->CalcTextSizeA(ks, FLT_MAX, 0, keys[k].first.c_str()).x + ks;
                x -= lw; dl->AddText(font, ks, ImVec2(x, my - ks * 0.5f), C(c, 0.6f * al), keys[k].second.c_str());
                x -= kw + ks * 0.4f; ImVec2 k0(x, my - ks * 0.75f), k1(x + kw, my + ks * 0.75f);
                dl->AddRect(k0, k1, C(c, 0.7f * al), 0, 1.f, ImDrawFlags_None); TextIn(dl, font, keys[k].first, ks, k0, k1, 1, C(oc.picked, 0.9f * al));
                x -= ks * 1.4f;
            }
        }
    }

void App::BuildMenuLists() {
        menuShown = false; menuHits.clear(); menuPanes.clear(); menuPaneIsPage.clear(); smModel.clear();
        bool inMenu = playMode && paused && !mapOpen && !showSettings && !scanOpen && !savePrompt && !shipMenu, inScan = playMode && scanOpen, inSave = playMode && (savePrompt || shipMenu);
        bool preview = menuPreview && playerEdOpen && !playMode;
        inMenu = inMenu && curScreen < 0;
        if (inMenu && !menuWasOpen) { menuPage = 0; menuBack.clear(); menuSel = -2; menuSlideT = 0; menuSlideDir = 0; }   // it opens on the first page
        menuWasOpen = inMenu;
        if (!(inMenu || inScan || inSave || preview)) return;
        if (menu.pages.empty() && !inScan && !inSave) return;
        menuShown = true;
        if (inSave) { menuPanes.push_back(shipMenu ? ShipMenuPane() : SavePromptPane()); menuPaneIsPage.push_back(false); }
        else if (inScan) { menuPanes.push_back(ScanResultPane()); menuPaneIsPage.push_back(true); }
        else {
            int pg = preview ? std::clamp(menuEdPage, 0, (int)menu.pages.size() - 1) : std::clamp(menuPage, 0, (int)menu.pages.size() - 1);
            for (const MenuPane& p : menu.always) { menuPanes.push_back(p); menuPaneIsPage.push_back(false); }
            for (const MenuPane& p : menu.pages[pg].panes) { menuPanes.push_back(p); menuPaneIsPage.push_back(true); }
        }
        if (menuLists.size() < menuPanes.size()) menuLists.resize(menuPanes.size());
        for (size_t i = 0; i < menuPanes.size(); i++) {
            if (!menuLists[i]) menuLists[i] = std::make_unique<ImDrawList>(ImGui::GetDrawListSharedData());
            ImDrawList* dl = menuLists[i].get(); dl->_ResetForNewFrame(); dl->_SetPixelDensity(1.0f);   // (a list of our own: its line width scale has to be set, else every line is 0 wide and dropped)
            dl->PushClipRect(ImVec2(0, 0), ImVec2((float)MENU_PANE_W, (float)menuPaneHeight(menuPanes[i]))); dl->PushTexture(ImGui::GetIO().Fonts->TexRef);
            DrawMenuPane(dl, menuPanes[i], (int)i);
            dl->PopTexture(); dl->PopClipRect();
        }
        if (optSelTab >= 0) { for (int i = 0; i < (int)menuHits.size(); i++) if (menuHits[i].kind == 6 && menuHits[i].arg == optSelTab) menuSel = i; optSelTab = -1; }   // (A / D on the options' tabs: stays on the tab)
        if (menuSel == -2 || menuSel >= (int)menuHits.size()) {   // nothing picked yet: the first button or row (not a tab)
            menuSel = -1; for (int i = 0; i < (int)menuHits.size(); i++) if (menuHits[i].kind != 1) { menuSel = i; break; }
        }
    }

void App::RenderScanModel() {   // the picked scan entry's model, turning (for a Scan model item)
        if (smModel.empty() || !menuShown) return;
        RenderModelSpin(scanModelView, scanModelDSV, smDW, smDH, smWantW, smWantH, smModel, 0, 0, 0, 0);
    }

void App::RenderModelSpin(HudTarget& tgt, ComPtr<ID3D11DepthStencilView>& dsvT, int& dw, int& dh, int w, int h, const std::string& model, float br, float bg, float bb2, float ba) {   // a model alone, turning
        FrameRef f = ModelNamed(model); if (!f || w < 8 || h < 8) return;
        if (w != dw || h != dh) { MakeTarget(tgt, w, h, &dsvT); dw = w; dh = h; }
        const float clear[4] = { br, bg, bb2, ba };
        ctx->OMSetRenderTargets(1, tgt.rtv.GetAddressOf(), dsvT.Get()); ctx->ClearRenderTargetView(tgt.rtv.Get(), clear); ctx->ClearDepthStencilView(dsvT.Get(), D3D11_CLEAR_DEPTH, 1, 0);
        D3D11_VIEWPORT v{ 0, 0, (float)w, (float)h, 0, 1 }; ctx->RSSetViewports(1, &v);
        WorldObject vo; vo.model = model; vo.yaw = (float)std::fmod(uiClock * 35.0, 360.0);
        Box3 bbx = objectBounds(vo, *f); V3 centre = (bbx.lo + bbx.hi) * 0.5, ext = (bbx.hi - bbx.lo) * 0.5;
        double rad = std::max(0.2, std::sqrt(ext.x * ext.x + ext.y * ext.y + ext.z * ext.z));
        double dist = rad / std::tan(XMConvertToRadians(18)) * std::max(1.0, (double)h / w), pitch = 0.22;
        V3 eye = centre + V3{ 0, std::sin(pitch), -std::cos(pitch) } * dist;
        XMVECTOR fwd = XMVector3Normalize(XMVectorSet((float)(centre.x - eye.x), (float)(centre.y - eye.y), (float)(centre.z - eye.z), 0));
        XMMATRIX vp = XMMatrixLookToLH(XMVectorZero(), fwd, XMVectorSet(0, 1, 0, 0)) * XMMatrixPerspectiveFovLH(XMConvertToRadians(36), (float)w / h, 0.02f, (float)(dist * 4 + 10));
        ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->RSSetState(rsNoCull.Get());
        PreviewCB pc{}; XMStoreFloat4x4((XMFLOAT4X4*)pc.vp, vp); pc.light[0] = -0.45f; pc.light[1] = 0.8f; pc.light[2] = -0.4f;
        ctx->UpdateSubresource(cbPreview.Get(), 0, nullptr, &pc, 0, 0);
        ctx->VSSetConstantBuffers(2, 1, cbPreview.GetAddressOf()); ctx->PSSetConstantBuffers(2, 1, cbPreview.GetAddressOf()); ctx->VSSetConstantBuffers(1, 1, cbChunk.GetAddressOf());
        ctx->IASetInputLayout(layout.Get()); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vsPreview.Get(), nullptr, 0); ctx->PSSetShader(psPreview.Get(), nullptr, 0);
        ctx->PSSetShaderResources(0, 1, texArray.GetAddressOf()); ctx->PSSetShaderResources(14, 1, emitArray.GetAddressOf()); ctx->PSSetSamplers(0, 1, sampBlocks.GetAddressOf());
        DrawObject(vo, 0, eye); DrawObject(vo, 1, eye);
        ID3D11ShaderResourceView* none[10] = {}; ctx->PSSetShaderResources(0, 10, none); ctx->RSSetState(rsCull.Get());
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
    }

void App::RenderMenuPanes() {
        if (!menuShown) return;
        if (menuTargets.size() < menuPanes.size()) menuTargets.resize(menuPanes.size());
        for (size_t i = 0; i < menuPanes.size(); i++) {
            int H = menuPaneHeight(menuPanes[i]); MakeTarget(menuTargets[i], MENU_PANE_W, H, nullptr, true);
            const float clear[4] = { 0, 0, 0, 0 };
            ctx->OMSetRenderTargets(1, menuTargets[i].rtv.GetAddressOf(), nullptr); ctx->ClearRenderTargetView(menuTargets[i].rtv.Get(), clear);
            ImDrawList* dl = menuLists[i].get();
            if (dl->CmdBuffer.Size && dl->VtxBuffer.Size) {
                ImDrawData dd; dd.Valid = true; dd.CmdLists.push_back(dl); dd.TotalVtxCount = dl->VtxBuffer.Size; dd.TotalIdxCount = dl->IdxBuffer.Size;
                dd.DisplayPos = ImVec2(0, 0); dd.DisplaySize = ImVec2((float)MENU_PANE_W, (float)H); dd.FramebufferScale = ImVec2(1, 1); dd.Textures = nullptr;
                ImGui_ImplDX11_RenderDrawData(&dd);
            }
            ctx->OMSetRenderTargets(0, nullptr, nullptr); ctx->GenerateMips(menuTargets[i].srv.Get());
        }
    }

HudPlane App::MenuPlaneNow(size_t i) const {
        HudPlane p = menuPanePlane(menuPanes[i]);
        if (menuPaneIsPage[i]) {
            double k = menu.slide > 0.001f ? std::clamp(menuSlideT / menu.slide, 0.0, 1.0) : 1.0, e = 1 - (1 - k) * (1 - k) * (1 - k);
            p.pos.x += menuSlideDir * (1 - e) * 0.35; p.opacity = (float)(0.15 + 0.85 * e);
        }
        return p;
    }

ImVec2 App::PlaneToScreen(const HudPlane& p, float u, float w) const {
        V3 q = hudSway.apply(planePoint(p, u, w), p.sway);
        XMVECTOR v = XMVector3TransformCoord(XMVectorSet((float)q.x, (float)q.y, (float)q.z, 1), HudProj((float)rw / std::max(1, rh)));
        return ImVec2((XMVectorGetX(v) * 0.5f + 0.5f) * rw, (0.5f - XMVectorGetY(v) * 0.5f) * rh);
    }

bool App::PlaneUV(const HudPlane& p, ImVec2 m, float& uo, float& vo) const {   // the mouse (pixels in the 3D view) -> where on the bent plane (0..1), if on it
        const int GX = 40, GY = 24; std::vector<ImVec2> sp((GX + 1) * (GY + 1));
        for (int y = 0; y <= GY; y++) for (int x = 0; x <= GX; x++) sp[y * (GX + 1) + x] = PlaneToScreen(p, (float)x / GX, (float)y / GY);
        auto tri = [&](ImVec2 a, ImVec2 b, ImVec2 c, ImVec2 ua, ImVec2 ub, ImVec2 uc) {
            float d = (b.y - c.y) * (a.x - c.x) + (c.x - b.x) * (a.y - c.y); if (std::fabs(d) < 1e-6f) return false;
            float l1 = ((b.y - c.y) * (m.x - c.x) + (c.x - b.x) * (m.y - c.y)) / d, l2 = ((c.y - a.y) * (m.x - c.x) + (a.x - c.x) * (m.y - c.y)) / d, l3 = 1 - l1 - l2;
            if (l1 < 0 || l2 < 0 || l3 < 0) return false;
            uo = ua.x * l1 + ub.x * l2 + uc.x * l3; vo = ua.y * l1 + ub.y * l2 + uc.y * l3; return true;
        };
        for (int y = 0; y < GY; y++) for (int x = 0; x < GX; x++) {
            ImVec2 a = sp[y * (GX + 1) + x], b = sp[y * (GX + 1) + x + 1], c = sp[(y + 1) * (GX + 1) + x + 1], d = sp[(y + 1) * (GX + 1) + x];
            ImVec2 ua((float)x / GX, (float)y / GY), ub((float)(x + 1) / GX, (float)y / GY), uc((float)(x + 1) / GX, (float)(y + 1) / GY), ud((float)x / GX, (float)(y + 1) / GY);
            if (tri(a, b, c, ua, ub, uc) || tri(a, c, d, ua, uc, ud)) return true;
        }
        return false;
    }

int App::MenuHitAt(ImVec2 m, int* paneOut, ImVec2* pxOut) const {   // which button / row / tab the mouse is over (-1: none); the nearest pane wins; pxOut: where on that pane's picture
        std::vector<size_t> order; for (size_t i = 0; i < menuPanes.size(); i++) order.push_back(i);
        std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return menuPanes[a].pos.z < menuPanes[b].pos.z; });
        for (size_t i : order) {
            float u, v; if (!PlaneUV(MenuPlaneNow(i), m, u, v)) continue;
            if (paneOut) *paneOut = (int)i;
            float px = u * MENU_PANE_W, py = v * menuPaneHeight(menuPanes[i]); if (pxOut) *pxOut = ImVec2(px, py);
            for (int h = 0; h < (int)menuHits.size(); h++) if (menuHits[h].pane == (int)i && !menuHits[h].hidden && px >= menuHits[h].r.x && px <= menuHits[h].r.z && py >= menuHits[h].r.y && py <= menuHits[h].r.w) return h;
            return -1;
        }
        return -1;
    }

void App::MenuMouseCheck(const char* what) {   // (screenshots) the middle of every button / row / tab, traced back from the screen, must find itself
        int good = 0, shown = 0; for (int h = 0; h < (int)menuHits.size(); h++) {
            const MenuHit& m = menuHits[h]; if (m.hidden) continue; shown++; int H = menuPaneHeight(menuPanes[m.pane]);
            ImVec2 c = PlaneToScreen(MenuPlaneNow(m.pane), (m.r.x + m.r.z) * 0.5f / MENU_PANE_W, (m.r.y + m.r.w) * 0.5f / H);
            if (MenuHitAt(c) == h) good++;
        }
        Log(std::string(what) + ": the mouse finds " + std::to_string(good) + " of " + std::to_string(shown) + " buttons/rows/tabs on the bent panes; a corner of the screen: " + std::to_string(MenuHitAt(ImVec2(3, 3))));
    }

void App::PauseMenu() {   // Esc while playing: picking in the menu (it is drawn by BuildMenuLists / DrawHudScene)
        if (!menuShown) return;
        int before = menuSel;
        MenuControl(menuHits, menuSel, [&](ImVec2 m, int* pane, ImVec2* px) { return MenuHitAt(m, pane, px); }, [&](const MenuHit& h) { PlayUi(h.act == MenuAct::Back ? 2 : 1); MenuDo(h); }, true);
        if (menuSel != before && before >= 0 && menuSel >= 0) PlayUi(0);
    }

void App::MenuControl(std::vector<MenuHit>& hits, int& sel, const std::function<int(ImVec2, int*, ImVec2*)>& hitAt, const std::function<void(const MenuHit&)>& doIt, bool pages) {
        auto& menuHits = hits; int& menuSel = sel;
        if (bindCapture >= 0) { PollBindCapture(); return; }   // setting a key: nothing else until it has one (Esc: never mind)
        int n = (int)menuHits.size();
        bool inCats = menuSel >= 0 && menuSel < n && menuHits[menuSel].kind == 6;   // (the options' categories: W / S stay among them, the options among themselves)
        auto step = [&](int d) { if (!n) return; int i = menuSel; for (int k = 0; k < n; k++) { i = ((i < 0 ? 0 : i) + d + n) % n; if (menuHits[i].kind != 1 && !menuHits[i].noKeys && (menuHits[i].kind == 6) == inCats) { menuSel = i; return; } } };
        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow) || ImGui::IsKeyPressed(ImGuiKey_W)) step(-1);
        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) || ImGui::IsKeyPressed(ImGuiKey_S)) step(1);
        if (pages && (ImGui::IsKeyPressed(ImGuiKey_PageDown) || ImGui::IsKeyPressed(ImGuiKey_PageUp))) { float d = ImGui::IsKeyPressed(ImGuiKey_PageDown) ? 300.f : -300.f; for (auto& kv : menuScrollWho) menuScroll[kv.first] += d; }   // long scan texts
        std::vector<int> tabs = pages ? menu.tabs() : std::vector<int>{};
        if (!tabs.empty() && (ImGui::IsKeyPressed(ImGuiKey_Q) || ImGui::IsKeyPressed(ImGuiKey_E))) {   // Q / E: the tab before / after
            auto it = std::find(tabs.begin(), tabs.end(), menuPage); int k = it == tabs.end() ? 0 : (int)(it - tabs.begin());
            k = (k + (ImGui::IsKeyPressed(ImGuiKey_E) ? 1 : -1) + (int)tabs.size()) % (int)tabs.size(); GoToPage(tabs[k], false);
        }
        bool enter = ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter) || ImGui::IsKeyPressed(ImGuiKey_Space);
        if (menuSel >= 0 && menuSel < n && menuHits[menuSel].kind >= 5) {   // on an option: A / D (or the arrows) change it, Enter flips / sets a key
            MenuHit mh = menuHits[menuSel]; int dir = (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) || ImGui::IsKeyPressed(ImGuiKey_A)) ? -1 : (ImGui::IsKeyPressed(ImGuiKey_RightArrow) || ImGui::IsKeyPressed(ImGuiKey_D)) ? 1 : 0;
            if (mh.kind == 10 && dir) { step(dir); return; }   // save files (cards side by side): A / D go to the next one
            if (mh.kind == 6 && optColHits == &menuHits && uiClock - optColAt < 0.25) {   // in columns: D / Enter go into the category's options
                if ((dir > 0 || enter) && optColFirstRow >= 0 && optColFirstRow < n) { menuSel = optColFirstRow; return; }
                if (dir || enter) return;
            }
            if (mh.kind == 6 && (dir || enter)) { if (dir) { int g = std::clamp(menuOptGroup + dir, 0, (int)optionGroups().size() - 1); if (g != menuOptGroup) { menuOptGroup = g; optSelTab = g; } } else menuOptGroup = mh.arg; return; }
            // (otherwise on to the mouse below: it used to stop here whenever the Sound / Graphics / Controls tabs were picked, which they are when the page opens)
            if (mh.kind == 7) {
                const OptionDef& d = optionDefs()[mh.arg];
                if (dir) menuBindSlot = dir < 0 ? 0 : 1;
                if (enter) StartBindCapture(d.act, menuBindSlot);
                if (ImGui::IsKeyPressed(ImGuiKey_Delete) || ImGui::IsKeyPressed(ImGuiKey_Backspace)) { settings.keys.set((Act)d.act, menuBindSlot, 0); OptionChanged(d); }
                if (dir || enter) return;
            }
            if (mh.kind == 5) {
                const OptionDef& d = optionDefs()[mh.arg];
                if (d.type == OptType::Reset) { if (enter) { optionReset(settings, d.group); OptionChanged(d); Toast(d.group + ": back to the start values"); } }
                else if (dir) { optionStep(settings, d, dir); OptionChanged(d); }
                else if (enter && d.type != OptType::Slider) { optionStep(settings, d, d.type == OptType::Choice && optionGet(settings, d) >= d.choices.size() - 1 ? -(int)d.choices.size() : d.type == OptType::Preset && optionGet(settings, d) >= (float)presets.size() - 1 ? -(int)presets.size() : 1); OptionChanged(d); }
                if (dir || enter) return;
            }
        }
        ImGuiIO& io = ImGui::GetIO();
        if (!io.WantCaptureMouse) {
            int pane = -1; ImVec2 px; int h = hitAt(ImVec2(io.MousePos.x - vx, io.MousePos.y - vy), &pane, &px);
            static ImVec2 lastMouse(-1, -1);
            if (h >= 0 && menuHits[h].kind >= 5 && menuHits[h].kind <= 7 && menuHits[h].arg < 0) h = -1;   // (an empty placeholder)
            if (h >= 0 && menuHits[h].kind != 1 && !menuHits[h].noKeys && (io.MousePos.x != lastMouse.x || io.MousePos.y != lastMouse.y) && optDrag < 0) menuSel = h;   // the mouse picks only when it moves
            lastMouse = io.MousePos;
            if (pane >= 0 && io.MouseWheel != 0) for (auto& kv : menuScroll) if (kv.first / 256 == pane) kv.second -= io.MouseWheel * 60;   // lists on that pane scroll
            if (optDrag >= 0) {   // dragging a slider: follows the mouse while the button is held
                if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) optDrag = -1;
                else if (h >= 0 && menuHits[h].kind == 5 && menuHits[h].arg == optDrag) {
                    const OptionDef& d = optionDefs()[optDrag]; const MenuHit& mh = menuHits[h];
                    float k = std::clamp((px.x - mh.vx0) / std::max(1.f, mh.vx1 - mh.vx0), 0.f, 1.f), v = d.lo + k * (d.hi - d.lo);
                    v = d.lo + std::round((v - d.lo) / d.step) * d.step;
                    if (std::fabs(v - optionGet(settings, d)) > 1e-5f) { optionSet(settings, d, v); OptionChanged(d); }
                }
                return;
            }
            if (h >= 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                MenuHit hh = menuHits[h]; if (hh.kind != 1 && !hh.noKeys) menuSel = h;
                if (hh.kind == 5) {   // an option: a slider goes where you click (and drags), a toggle flips, a choice steps toward the side you click
                    const OptionDef& d = optionDefs()[hh.arg];
                    if (d.type == OptType::Slider) { optDrag = hh.arg; if (px.x >= hh.vx0 - 20) { float k = std::clamp((px.x - hh.vx0) / std::max(1.f, hh.vx1 - hh.vx0), 0.f, 1.f), v = d.lo + k * (d.hi - d.lo); optionSet(settings, d, d.lo + std::round((v - d.lo) / d.step) * d.step); OptionChanged(d); } }
                    else if (d.type == OptType::Reset) { optionReset(settings, d.group); OptionChanged(d); Toast(d.group + ": back to the start values"); }
                    else if (d.type == OptType::Choice || d.type == OptType::Preset) { optionStep(settings, d, px.x < (hh.vx0 + hh.vx1) * 0.5f ? -1 : 1); OptionChanged(d); }
                    else { optionStep(settings, d, 1); OptionChanged(d); }
                    return;
                }
                if (hh.kind == 7) { menuBindSlot = px.x < (hh.vx0 + hh.vx1) * 0.5f ? 0 : 1; StartBindCapture(optionDefs()[hh.arg].act, menuBindSlot); return; }
                if (hh.kind == 6) { menuOptGroup = hh.arg; return; }
                doIt(hh); return;
            }
            if (h >= 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Right) && menuHits[h].kind == 7) {   // right click on a key: none
                const OptionDef& d = optionDefs()[menuHits[h].arg]; menuBindSlot = px.x < (menuHits[h].vx0 + menuHits[h].vx1) * 0.5f ? 0 : 1;
                settings.keys.set((Act)d.act, menuBindSlot, 0); OptionChanged(d); return;
            }
        }
        if (enter && menuSel >= 0 && menuSel < n) { MenuHit hh = menuHits[menuSel]; doIt(hh); }
    }

void App::LoadScreens() {
        screensPath = projectDir + "/screens.txt"; if (!loadScreens(screensPath, screens) || screens.screens.empty()) screens = defaultScreens();
        if (screens.byRole(ScreenRole::ItemGet) < 0) { screens.screens.push_back(presetScreen(ScreenRole::ItemGet)); SaveScreens(); }   // (older games: the item pop-up arrives)
        if (screens.byRole(ScreenRole::GameSaved) < 0) { screens.screens.push_back(presetScreen(ScreenRole::GameSaved)); SaveScreens(); }   // (... and the "Game Saved!" pop-up)
        if (screens.byRole(ScreenRole::Coordinates) < 0) { screens.screens.push_back(presetScreen(ScreenRole::Coordinates)); SaveScreens(); }   // (... and "Coordinates received")
    }

ID3D11ShaderResourceView* App::PictureAt(const std::string& file, double t, bool loop, int* w, int* h) {
        if (file.empty()) return nullptr;
        PicTex& p = pics[file];
        if (p.tex.empty() && p.failed && uiClock - p.failedAt > 3) p.failed = false;   // (missing: looked for again every few seconds - a picture put in the folder later shows up)
        if (p.tex.empty() && !p.failed) {
            std::string err; media::init();
            if (!media::loadPicture(ScreensDir() + "/" + file, p.f, err)) { if (!p.told) Toast(err); p.told = true; p.failed = true; p.failedAt = uiClock; return nullptr; }
            for (auto& fr : p.f.rgba) {
                D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)p.f.w; d.Height = (UINT)p.f.h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                D3D11_SUBRESOURCE_DATA sd{ fr.data(), (UINT)p.f.w * 4, 0 }; ComPtr<ID3D11Texture2D> tx; ComPtr<ID3D11ShaderResourceView> sv;
                if (FAILED(dev->CreateTexture2D(&d, &sd, &tx)) || FAILED(dev->CreateShaderResourceView(tx.Get(), nullptr, &sv))) break;
                p.tex.push_back(sv);
            }
            p.f.rgba.clear(); p.f.rgba.shrink_to_fit();   // (on the graphics card now)
            if (p.tex.empty()) { p.failed = true; return nullptr; }
        }
        if (p.tex.empty()) return nullptr;
        if (w) *w = p.f.w; if (h) *h = p.f.h;
        return p.tex[std::clamp(p.f.at(t, loop), 0, (int)p.tex.size() - 1)].Get();
    }

ID3D11ShaderResourceView* App::VideoAt(const std::string& file, double t, bool loop, int* w, int* h) {
        if (file.empty()) return nullptr;
        auto& up = vids[file]; if (!up) up = std::make_unique<VidTex>(); VidTex& v = *up;
        if (v.failed) return nullptr;
        if (v.srv && t < v.lastT - 0.25) { v.v.close(); v.tex.Reset(); v.srv.Reset(); }   // shown again from the start
        if (!v.srv) {
            std::string err; if (!v.v.open(ScreensDir() + "/" + file, err)) { v.failed = true; Toast(err); return nullptr; }
            D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)v.v.w; d.Height = (UINT)v.v.h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1;
            d.Usage = D3D11_USAGE_DYNAMIC; d.BindFlags = D3D11_BIND_SHADER_RESOURCE; d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            if (FAILED(dev->CreateTexture2D(&d, nullptr, &v.tex)) || FAILED(dev->CreateShaderResourceView(v.tex.Get(), nullptr, &v.srv))) { v.failed = true; return nullptr; }
            v.v.frameAt(0, loop);
        } else v.v.frameAt(t, loop);
        v.lastT = t;
        D3D11_MAPPED_SUBRESOURCE m;
        if (SUCCEEDED(ctx->Map(v.tex.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
            for (int y = 0; y < v.v.h; y++) std::memcpy((uint8_t*)m.pData + (size_t)y * m.RowPitch, &v.v.rgba[(size_t)y * v.v.w * 4], (size_t)v.v.w * 4);
            ctx->Unmap(v.tex.Get(), 0);
        }
        *w = v.v.w; *h = v.v.h; return v.srv.Get();
    }

void App::MakeCompRT(CompRT& r, int w, int h, DXGI_FORMAT f) {
        if (r.w == w && r.h == h && r.rtv) return;
        if (r.srv) retired.push_back(r.srv);
        D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)w; d.Height = (UINT)h; d.MipLevels = 1; d.ArraySize = 1; d.Format = f; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        r.t.Reset(); r.rtv.Reset(); r.srv.Reset(); HR(dev->CreateTexture2D(&d, nullptr, &r.t)); HR(dev->CreateRenderTargetView(r.t.Get(), nullptr, &r.rtv)); HR(dev->CreateShaderResourceView(r.t.Get(), nullptr, &r.srv));
        r.w = w; r.h = h;
    }

void App::InitCompositor() {
        if (cbComp || !psComp) return;   // (the shader is made with the others)
        D3D11_BUFFER_DESC d{}; d.ByteWidth = sizeof(CompCB); d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_CONSTANT_BUFFER; HR(dev->CreateBuffer(&d, nullptr, &cbComp));
        uint32_t zero = 0; D3D11_TEXTURE2D_DESC t{}; t.Width = t.Height = 1; t.MipLevels = 1; t.ArraySize = 1; t.Format = DXGI_FORMAT_R8G8B8A8_UNORM; t.SampleDesc.Count = 1; t.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA sd{ &zero, 4, 0 }; ComPtr<ID3D11Texture2D> tx; HR(dev->CreateTexture2D(&t, &sd, &tx)); HR(dev->CreateShaderResourceView(tx.Get(), nullptr, &blackSRV));
    }

void App::CompPass(ID3D11RenderTargetView* dst, int w, int h, int op, ID3D11ShaderResourceView* a, ID3D11ShaderResourceView* b, CompCB cb) {
        cb.p1[3] = (float)op;
        ctx->UpdateSubresource(cbComp.Get(), 0, nullptr, &cb, 0, 0);
        ID3D11ShaderResourceView* none2[2] = {}; ctx->PSSetShaderResources(12, 2, none2);
        ctx->OMSetRenderTargets(1, &dst, nullptr);
        D3D11_VIEWPORT v{ 0, 0, (float)w, (float)h, 0, 1 }; ctx->RSSetViewports(1, &v);
        ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->RSSetState(rsNoCull.Get());
        ctx->IASetInputLayout(nullptr); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vsBlit.Get(), nullptr, 0); ctx->PSSetShader(psComp.Get(), nullptr, 0);
        ctx->PSSetConstantBuffers(8, 1, cbComp.GetAddressOf());
        ID3D11SamplerState* sm[2] = { sampLinear.Get(), sampClamp.Get() }; ctx->PSSetSamplers(2, 2, sm);
        ID3D11ShaderResourceView* in[2] = { a ? a : blackSRV.Get(), b ? b : blackSRV.Get() }; ctx->PSSetShaderResources(12, 2, in);
        ctx->Draw(3, 0);
        ctx->PSSetShaderResources(12, 2, none2); ctx->OMSetRenderTargets(0, nullptr, nullptr);
    }

void App::FitRect(int iw, int ih, int W, int H, int fit, float* r) {
        r[0] = 0; r[1] = 0; r[2] = 1; r[3] = 1; if (fit == 2 || iw <= 0 || ih <= 0) return;
        float sa = (float)W / H, ia = (float)iw / ih; float sx = 1, sy = 1;
        if ((fit == 0) == (ia > sa)) sx = ia / sa; else sy = sa / ia;
        r[0] = 0.5f - sx * 0.5f; r[2] = 0.5f + sx * 0.5f; r[1] = 0.5f - sy * 0.5f; r[3] = 0.5f + sy * 0.5f;
    }

Planet App::PlanetFor(const std::string& name) const { int i = planets.find(name); return i >= 0 ? planets.planets[i] : name.empty() && !planets.planets.empty() ? planets.planets[0] : defaultPlanet(); }

void App::DrawPlanet(ID3D11RenderTargetView* dst, int W, int H, const Planet& pl, const ScreenBg& v, double t) {
        if (!psPlanet || W < 2 || H < 2) return;
        PlanetCB c = MakePlanetCB(pl, v, t, (float)W / H);
        ctx->UpdateSubresource(cbPlanet.Get(), 0, nullptr, &c, 0, 0);
        ctx->OMSetRenderTargets(1, &dst, nullptr);
        D3D11_VIEWPORT vp{ 0, 0, (float)W, (float)H, 0, 1 }; ctx->RSSetViewports(1, &vp);
        ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->RSSetState(rsNoCull.Get());
        ctx->IASetInputLayout(nullptr); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vsBlit.Get(), nullptr, 0); ctx->PSSetShader(psPlanet.Get(), nullptr, 0); ctx->PSSetConstantBuffers(3, 1, cbPlanet.GetAddressOf());
        ctx->Draw(3, 0); ctx->OMSetRenderTargets(0, nullptr, nullptr);
    }

void App::SetSpaceSky(const CutSpace& s, const FrameCB& fc) {
        ScreenBg v; v.spin = s.spin; v.axisTilt = s.axisTilt; v.stars = s.stars; v.nebula = s.nebula; v.nebulaColor = s.nebulaColor;
        PlanetCB c = MakePlanetCB(PlanetFor(s.planet), v, animTime, aspect);
        const double D = 3.14159265358979 / 180; double y = s.yaw * D, p = std::clamp((double)s.pitch, -89.9, 89.9) * D;
        V3 pc{ std::sin(y) * std::cos(p), std::sin(p), std::cos(y) * std::cos(p) };
        V3 right = normalize(cross(V3{ 0, 1, 0 }, pc)), up = cross(pc, right);   // (as the camera's: right, up across the view toward it)
        V3 L{ fc.sunDir[0], fc.sunDir[1], fc.sunDir[2] };
        c.sun[0] = (float)dot(L, right); c.sun[1] = (float)dot(L, up); c.sun[2] = (float)-dot(L, pc);   // (the sun as seen looking at it: x right, y up, z toward you)
        c.sp0[0] = (float)pc.x; c.sp0[1] = (float)pc.y; c.sp0[2] = (float)pc.z; c.sp0[3] = (float)std::sin(std::clamp((double)s.size, 0.2, 89.5) * D);
        c.sp1[0] = (float)right.x; c.sp1[1] = (float)right.y; c.sp1[2] = (float)right.z; c.sp1[3] = std::max(0.f, s.bright);
        c.sp2[0] = (float)up.x; c.sp2[1] = (float)up.y; c.sp2[2] = (float)up.z;
        ctx->UpdateSubresource(cbPlanet.Get(), 0, nullptr, &c, 0, 0);
        ctx->PSSetConstantBuffers(3, 1, cbPlanet.GetAddressOf());
    }

bool App::ImpactOnScreen(const mc::Screen& sc, double t, float aspect, float& x, float& y) {   // the shader's own turning, backwards: the globe's point -> the view -> the screen
        const ScreenBg& v = sc.bg; if (v.kind != BgKind::Space) return false;
        Planet pl = PlanetFor(v.planet); if (!pl.corrupt || pl.impact <= 0.001f) return false;
        const double D = 3.14159265358979 / 180, lat = pl.impactLat * D, lon = pl.impactLon * D;
        auto rot = [](V3 a, V3 ax, double ang) { double c = std::cos(ang), s = std::sin(ang); return a * c + cross(ax, a) * s + ax * (dot(ax, a) * (1 - c)); };
        V3 I{ std::cos(lat) * std::sin(lon), std::sin(lat), std::cos(lat) * std::cos(lon) }, up{ 0, 1, 0 };
        double spin = std::fmod(t * v.spin * D, 6.283185307 * 1000);
        V3 w = rot(I, up, spin);
        double at = v.axisTilt * D, lean = pl.ringTilt * D; V3 ax{ -std::sin(at) * std::cos(lean), std::cos(at) * std::cos(lean), std::sin(lean) };
        V3 k = cross(ax, up); double sn = length(k), c = dot(ax, up);
        V3 n = sn > 1e-4 ? rot(w, k * (1.0 / sn), -std::atan2(sn, c)) : w;
        if (n.z < 0.25) return false;   // (round the back, or right at the edge)
        float R = std::max(0.01f, v.planetSize);
        x = v.planetX + (float)n.x * R / aspect; y = v.planetYAt(t) - (float)n.y * R;
        return true;
    }

App::PlanetCB App::MakePlanetCB(const Planet& pl, const ScreenBg& v, double t, float aspectWH) {
        if (!cbPlanet) { D3D11_BUFFER_DESC d{}; d.ByteWidth = sizeof(PlanetCB); d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_CONSTANT_BUFFER; HR(dev->CreateBuffer(&d, nullptr, &cbPlanet)); }
        auto col = [](float* o, uint32_t c, float w) { o[0] = ((c >> 16) & 255) / 255.f; o[1] = ((c >> 8) & 255) / 255.f; o[2] = (c & 255) / 255.f; o[3] = w; };   // (screens are put together in display colours)
        const float D = 3.14159265f / 180; PlanetCB c{};
        float spin = (float)std::fmod(t * v.spin * D, 6.283185307 * 1000);
        c.a[0] = aspectWH; c.a[1] = (float)std::fmod(t, 3600.0); c.a[2] = (float)pl.pixels; c.a[3] = (float)(pl.seed % 9973) * 0.731f;
        c.pos[0] = v.planetX; c.pos[1] = v.planetYAt(t); c.pos[2] = std::max(0.01f, v.planetSize); c.pos[3] = spin;   // (it may be rising into place)
        float syd, spd; v.sunAt(t, syd, spd); float sy = syd * D, sp = spd * D; c.sun[0] = std::sin(sy) * std::cos(sp);   // (the light may be moving) c.sun[1] = std::sin(sp); c.sun[2] = std::cos(sy) * std::cos(sp); c.sun[3] = std::clamp(v.stars, 0.f, 1.f);
        float at = v.axisTilt * D, lean = pl.ringTilt * D; c.axis[0] = -std::sin(at) * std::cos(lean); c.axis[1] = std::cos(at) * std::cos(lean); c.axis[2] = std::sin(lean);
        col(c.neb, v.nebulaColor, v.nebula);
        col(c.ocean, pl.oceanColor, pl.ocean ? pl.seaLevel : -1.f); col(c.deep, pl.deepColor, pl.oceanShine);
        c.land[0] = pl.landScale; c.land[1] = pl.roughness; c.land[2] = (float)std::min<size_t>(pl.bands.size(), PLANET_BANDS);
        for (int b = 0; b < (int)std::min<size_t>(pl.bands.size(), PLANET_BANDS); b++) col(c.band[b], pl.bands[b].color, pl.bands[b].from);
        col(c.ice, pl.iceColor, pl.ice ? pl.iceCaps : 0.f); col(c.cloud, pl.cloudColor, pl.clouds ? pl.cloudCover : 0.f);
        c.cloud2[0] = pl.cloudPuff; c.cloud2[1] = spin * pl.cloudSpeed; c.cloud2[2] = pl.cloudShadows;
        col(c.atmo, pl.atmoColor, pl.atmo ? pl.atmoThick : 0.f); c.atmo2[0] = pl.atmoGlow;
        col(c.night, pl.nightColor, pl.night ? pl.nightAmount : 0.f);
        col(c.ring, pl.ringColor, pl.rings ? 1.f : 0.f); col(c.ring2, pl.ringColor2, 0); c.ring3[0] = pl.ringInner; c.ring3[1] = std::max(pl.ringInner + 0.05f, pl.ringOuter);
        col(c.cor, pl.corruptColor, pl.corrupt ? std::clamp(pl.corruptAmount, 0.f, 1.f) : 0.f); col(c.vein, pl.veinColor, pl.corrupt ? std::clamp(pl.veins, 0.f, 1.f) : 0.f); c.cor2[0] = pl.veinPulse;
        if (pl.corrupt && pl.impact > 0.001f) { c.cor2[1] = std::clamp(pl.impact, 0.02f, 1.f); c.cor2[2] = pl.impactLat * D; c.cor2[3] = pl.impactLon * D; }   // (the impact point: its reach, where)
        c.tend[0] = (float)pl.tendrilCount; c.tend[1] = pl.tendrilLength; c.tend[2] = pl.tendrilSpeed; c.tend[3] = pl.tendrils;
        c.sp1[3] = 1;
        return c;
    }

void App::RenderPlanetPreview() {
        if (!planetsEdOpen || planets.planets.empty()) return;
        planetSel = std::clamp(planetSel, 0, (int)planets.planets.size() - 1);
        MakeCompRT(planetPreview, 512, 512, DXGI_FORMAT_R8G8B8A8_UNORM);
        ScreenBg v; v.planetX = 0.5f; v.planetY = 0.5f; v.planetSize = planets.planets[planetSel].rings ? 0.2f : 0.36f; v.spin = planetPrevSpin; v.sunYaw = planetPrevSun; v.axisTilt = 15; v.stars = 0.4f; v.nebula = 0.2f;
        DrawPlanet(planetPreview.rtv.Get(), 512, 512, planets.planets[planetSel], v, uiClock);
    }

uint32_t App::BlockMapColor(BlockId v) const {
        const BlockDef& d = reg.get(v); int l = d.tex[2]; uint32_t c = l >= 0 && l < (int)layerAvg.size() ? layerAvg[l] : 0x808080;
        if (d.liquid == 1) c = 0x3A6EB0; else if (d.liquid == 2) c = 0xE0601C;
        return c;
    }

void App::BuildCookMap() {   // the map picture: every block column from above (or one height, with the rooms found)
        if (!world) return;
        cookMapDirty = false;
        std::vector<uint32_t> img((size_t)COOKMAP * COOKMAP, 0xFF181410);
        std::vector<int> top((size_t)COOKMAP * COOKMAP, INT_MIN);
        int cy0 = floorDiv(cookLayerView ? cookLayer : cookY0 - 64, CS), cy1 = floorDiv(cookLayerView ? cookLayer : cookY1 + 64, CS);
        for (int cz = floorDiv(cookMapZ0, CS); cz <= floorDiv(cookMapZ0 + COOKMAP - 1, CS); cz++)
            for (int cx = floorDiv(cookMapX0, CS); cx <= floorDiv(cookMapX0 + COOKMAP - 1, CS); cx++)
                for (int cy = cy1; cy >= cy0; cy--) {
                    const Chunk* ch = world->chunk({ cx, cy, cz }); if (!ch) continue;
                    for (int lz = 0; lz < CS; lz++) for (int lx = 0; lx < CS; lx++) {
                        int mx = cx * CS + lx - cookMapX0, mz = cz * CS + lz - cookMapZ0; if (mx < 0 || mz < 0 || mx >= COOKMAP || mz >= COOKMAP) continue;
                        size_t pi = (size_t)mz * COOKMAP + mx;
                        if (cookLayerView) {
                            int wy = cookLayer; if (floorDiv(wy, CS) != cy) continue;
                            BlockId v = ch->get(lx, floorMod(wy, CS), lz);
                            uint32_t c = v == AIR ? 0x101010 : (BlockMapColor(v) >> 1) & 0x7F7F7F;
                            if (cookHave) { int rid = cookRes.roomAt(cx * CS + lx, wy, cz * CS + lz); if (rid) c = RoomColor(rid, cookRes.rooms[rid - 1].outside); if (rid && cookRes.rooms[rid - 1].outside) c = (c >> 1) & 0x7F7F7F; }
                            img[pi] = 0xFF000000 | ((c & 0xFF) << 16) | (c & 0xFF00) | ((c >> 16) & 0xFF); continue;
                        }
                        if (top[pi] != INT_MIN) continue;
                        for (int ly = CS - 1; ly >= 0; ly--) {
                            BlockId v = ch->get(lx, ly, lz); if (v == AIR) continue;
                            int wy = cy * CS + ly; top[pi] = wy;
                            uint32_t c = BlockMapColor(v); float k = std::clamp(0.55f + (wy - cookY0) / std::max(1.f, (float)(cookY1 - cookY0)) * 0.6f, 0.35f, 1.15f);
                            int r = std::min(255, (int)(((c >> 16) & 255) * k)), g = std::min(255, (int)(((c >> 8) & 255) * k)), b = std::min(255, (int)((c & 255) * k));
                            img[pi] = 0xFF000000 | (b << 16) | (g << 8) | r; break;
                        }
                    }
                }
        if (!cookTex) {
            D3D11_TEXTURE2D_DESC d{}; d.Width = d.Height = COOKMAP; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            HR(dev->CreateTexture2D(&d, nullptr, &cookTex)); HR(dev->CreateShaderResourceView(cookTex.Get(), nullptr, &cookSRV));
        }
        ctx->UpdateSubresource(cookTex.Get(), 0, nullptr, img.data(), COOKMAP * 4, 0);
    }

std::vector<CookDoor> App::CookDoors() const {   // the doors' openings (blocks)
        std::vector<CookDoor> v;
        for (const WorldObject& o : objects) if (o.kind == ObjKind::Door) {
            double a = o.yaw * 3.14159265 / 180, c = std::fabs(std::cos(a)), sn = std::fabs(std::sin(a));
            double hx = c * o.door.w * 0.5 + sn * 0.5, hz = sn * o.door.w * 0.5 + c * 0.5;
            CookDoor d; d.name = o.name; d.obj = o.id;
            d.lo = { (int)std::floor(o.pos.x - hx + 0.01), (int)std::floor(o.pos.y + 0.01), (int)std::floor(o.pos.z - hz + 0.01) };
            d.hi = { (int)std::floor(o.pos.x + hx - 0.01), (int)std::floor(o.pos.y + o.door.h - 0.01), (int)std::floor(o.pos.z + hz - 0.01) };
            v.push_back(d);
        }
        return v;
    }

void App::TestCook() {
        if (!world || cookSel[2] < cookSel[0]) { cookMsg = "Pick the chunks to cook first (drag on the map)."; return; }
        FinishProbeBake(false);
        cookArea.cx0 = cookSel[0]; cookArea.cz0 = cookSel[1]; cookArea.cx1 = cookSel[2]; cookArea.cz1 = cookSel[3]; cookArea.y0 = cookY0; cookArea.y1 = cookY1;
        auto t0 = std::chrono::steady_clock::now();
        cookRes = findRooms(*world, cookArea, CookDoors(), info.zones);
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        if (cookRes.rooms.empty()) { cookMsg = "Too big to cook at once (or nothing there): pick fewer chunks or a smaller height range."; cookHave = false; cookUse = false; return; }
        cookHave = true; cookMapDirty = true; cookLayerView = true;
        int outsideN = 0, pockets = 0; for (const CookRoom& r : cookRes.rooms) { outsideN += r.outside; pockets += r.pocket(); }
        char b[256]; std::snprintf(b, sizeof b, "Found %d rooms%s, %d portals (doors / open zone edges), %d tiny gaps left out. (%.0f ms)", cookRes.count(false), outsideN ? " and the outside" : "", (int)cookRes.portals.size(), pockets, ms);
        cookMsg = b;
        if (!projectDir.empty()) { std::error_code ec; fs::create_directories(fs::u8path(projectDir + "/cook"), ec); saveCookRooms(projectDir + "/cook/rooms.txt", cookArea, cookRes); }
        cookChunkRooms = chunkRooms(cookRes);
        {   // the lamps' light, baked into the air
            auto t1 = std::chrono::steady_clock::now();
            std::vector<CookLamp> lamps;
            for (const LampProxy& lp : RealLampLights({ cookArea.cx0 - 2, floorDiv(cookArea.y0, CS) - 2, cookArea.cz0 - 2 }, { cookArea.cx1 + 2, floorDiv(cookArea.y1 - 1, CS) + 2, cookArea.cz1 + 2 }, false))
                lamps.push_back({ lp.p, lp.half, lp.range, lp.col });
            CookLit L = bakeLight(*world, cookArea, lamps, (int)std::max(1u, std::thread::hardware_concurrency()));
            UploadCookLight(L);
            double lms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count();
            char lb[160];
            if (cookLitHave) std::snprintf(lb, sizeof lb, "\nBaked the light of %zu lamps (%.0f ms).", lamps.size(), lms);
            else std::snprintf(lb, sizeof lb, "\nNo baked light: the area is too big for it (pick fewer chunks or heights).");
            cookMsg += lb;
        }
        cookUse = true;
        StartProbeBake();
    }

void App::HizBuild(const XMMATRIX& vp) {   // (right after the depth of everything solid; the depth must not be bound as a target)
        if (!psHiZ) return;
        if (!hizTex) {
            D3D11_TEXTURE2D_DESC d{}; d.Width = HIZW; d.Height = HIZH; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R32_FLOAT; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_RENDER_TARGET;
            HR(dev->CreateTexture2D(&d, nullptr, &hizTex)); HR(dev->CreateRenderTargetView(hizTex.Get(), nullptr, &hizRTV));
            d.BindFlags = 0; d.Usage = D3D11_USAGE_STAGING; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            for (int k = 0; k < 3; k++) HR(dev->CreateTexture2D(&d, nullptr, &hizStage[k]));
            hizCpu.assign(HIZW * HIZH, 1.f);
        }
        ctx->OMSetRenderTargets(1, hizRTV.GetAddressOf(), nullptr);
        D3D11_VIEWPORT hv{ 0, 0, (float)HIZW, (float)HIZH, 0, 1 }; ctx->RSSetViewports(1, &hv);
        ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->RSSetState(rsNoCull.Get()); ctx->IASetInputLayout(nullptr); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vsSky.Get(), nullptr, 0); ctx->PSSetShader(psHiZ.Get(), nullptr, 0);
        ctx->PSSetShaderResources(2, 1, depthSRV.GetAddressOf());
        ctx->Draw(3, 0);
        { ID3D11ShaderResourceView* n1 = nullptr; ctx->PSSetShaderResources(2, 1, &n1); }
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
        ctx->CopyResource(hizStage[hizCur].Get(), hizTex.Get());
        XMStoreFloat4x4(&hizMeta[hizCur].vp, vp); hizMeta[hizCur].cam = camPos; hizMeta[hizCur].live = true;
        hizCur = (hizCur + 1) % 3;
        HizMeta& old = hizMeta[hizCur];   // the oldest: ready by now, usually
        if (old.live) {
            D3D11_MAPPED_SUBRESOURCE m;
            if (ctx->Map(hizStage[hizCur].Get(), 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &m) == S_OK) {
                for (int y = 0; y < HIZH; y++) std::memcpy(&hizCpu[(size_t)y * HIZW], (const uint8_t*)m.pData + (size_t)y * m.RowPitch, HIZW * 4);
                ctx->Unmap(hizStage[hizCur].Get(), 0);
                hizVP = old.vp; hizCam = old.cam; hizHave = true; old.live = false;
            }
        }
    }

bool App::HizVisible(V3 lo, V3 hi) const {   // (world positions) could any of this box show?
        V3 mv = camPos - hizCam; double moved = std::sqrt(mv.x * mv.x + mv.y * mv.y + mv.z * mv.z);
        if (moved > 6) return true;   // (a jump: that depth says nothing about here)
        double g = moved * 1.5 + 0.5; lo = lo - V3{ g, g, g }; hi = hi + V3{ g, g, g };   // (what moving a little could have uncovered)
        if (hizCam.x > lo.x && hizCam.x < hi.x && hizCam.y > lo.y && hizCam.y < hi.y && hizCam.z > lo.z && hizCam.z < hi.z) return true;
        const float* M = &hizVP._11; float zmin = 1, x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        for (int k = 0; k < 8; k++) {
            float x = (float)((k & 1 ? hi.x : lo.x) - hizCam.x), y = (float)((k & 2 ? hi.y : lo.y) - hizCam.y), z = (float)((k & 4 ? hi.z : lo.z) - hizCam.z);
            float cx = x * M[0] + y * M[4] + z * M[8] + M[12], cy = x * M[1] + y * M[5] + z * M[9] + M[13], cz = x * M[2] + y * M[6] + z * M[10] + M[14], cw = x * M[3] + y * M[7] + z * M[11] + M[15];
            if (cw <= 0.05f) return true;
            float nx = cx / cw, ny = cy / cw; if (nx < -1 || nx > 1 || ny < -1 || ny > 1) return true;   // (partly off that frame's screen: it may be on this one's)
            zmin = std::min(zmin, cz / cw); x0 = std::min(x0, nx); x1 = std::max(x1, nx); y0 = std::min(y0, ny); y1 = std::max(y1, ny);
        }
        int tx0 = std::clamp((int)std::floor((x0 * 0.5f + 0.5f) * HIZW), 0, HIZW - 1), tx1 = std::clamp((int)std::floor((x1 * 0.5f + 0.5f) * HIZW), 0, HIZW - 1);
        int ty0 = std::clamp((int)std::floor((0.5f - y1 * 0.5f) * HIZH), 0, HIZH - 1), ty1 = std::clamp((int)std::floor((0.5f - y0 * 0.5f) * HIZH), 0, HIZH - 1);
        if ((tx1 - tx0 + 1) * (ty1 - ty0 + 1) > 4000) return true;
        for (int ty = ty0; ty <= ty1; ty++) for (int tx = tx0; tx <= tx1; tx++) if (hizCpu[(size_t)ty * HIZW + tx] >= zmin) return true;
        return false;
    }

void App::HizCull() {   // this frame: the chunks and far copies that are hidden
        hizHiddenChunks.clear(); hizHidden = 0;
        if (!settings.hideHidden || !hizHave || cookBake.on || !world) return;
        I3 cc = chunkOf(ifloor(camPos.x), ifloor(camPos.y), ifloor(camPos.z));
        for (auto& kv : gpu) {
            I3 c = kv.first; if (std::abs(c.x - cc.x) <= 1 && std::abs(c.y - cc.y) <= 1 && std::abs(c.z - cc.z) <= 1) continue;
            V3 lo{ c.x * (double)CS, c.y * (double)CS, c.z * (double)CS };
            if (!HizVisible(lo, lo + V3{ (double)CS, (double)CS, (double)CS })) { hizHiddenChunks.insert(c); hizHidden++; }
        }
        size_t before = lodDraw.size();
        lodDraw.erase(std::remove_if(lodDraw.begin(), lodDraw.end(), [&](const LodDraw& d) {
            double sz = (double)(CS << d.k); V3 lo{ d.g.x * sz, d.g.y * sz, d.g.z * sz }; return !HizVisible(lo, lo + V3{ sz, sz, sz }); }), lodDraw.end());
        hizHidden += (int)(before - lodDraw.size());
    }

void App::LodClear() {
        for (int k = 0; k < 4; k++) for (auto& kv : lodGroups[k]) InstFree(kv.second.inst);
        lodSum.clear(); lodGenMemo.clear(); for (int k = 0; k < 4; k++) { lodGroups[k].clear(); lodDirty[k].clear(); lodWaitOn[k].clear(); lodBuildBusy[k].clear(); } lodBuildScanAt = { INT_MIN, 0, 0 };
        lodEpoch++; lodSumBusy.clear(); lodResults.clear(); if (lodWorkers) lodWorkers->drop(); lodSelRun = false;   // (what the workers still finish is from before: dropped by its era)
        if (gpu.empty()) InstReset();   // (nothing left: start the list over)
        lodQueue.clear(); lodQueuePos = 0; lodQueueAt = { INT_MIN, 0, 0 }; lodQueueR = -1; lodDraw.clear(); lodCovered.clear(); lodCleanAt = { INT_MIN, 0, 0 }; lodRoundMoved = false; lodPending.clear(); lodCleaning = false; lodCleanBucket = 0; lodSelGen++; lodSelForce = true;
    }

void App::LodSetSummary(I3 c, std::shared_ptr<const LodSummary> sm) {
        auto it = lodSum.find(c);
        if (it != lodSum.end() && (it->second == sm || it->second->sameAs(*sm))) return;
        lodSum[c] = std::move(sm);
        for (int k = 1; k <= 3; k++)   // the groups it is in, and those whose border it is in
            for (int dy = -1; dy <= 1; dy++) for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++)
                lodDirty[k].insert({ floorDiv(c.x + dx, 1 << k), floorDiv(c.y + dy, 1 << k), floorDiv(c.z + dz, 1 << k) });
    }

void App::UpdateLod() {   // each frame: boil down far chunks and build far groups (a few milliseconds at most)
        int want = world ? std::clamp(settings.distantDetail, 0, 3) : 0;
        if (want != lodK) { LodClear(); lodK = want; }
        if (!lodK || !world) return;
        if (!lodTmp) lodTmp = std::make_unique<Chunk>();
        auto t0 = std::chrono::steady_clock::now();
        auto ms = [&]() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); };
        CamPose cutPose; const V3 eye = CutCamera(cutPose) ? cutPose.pos : player.eye();   // (where the camera is now - as RenderWorld will put it: camPos is only the last drawn frame's,
        I3 cc = chunkOf(ifloor(eye.x), ifloor(eye.y), ifloor(eye.z)); int R = LodReach(), V = LodVert();   //  stale on the loading screen after a jump)
        if (!lodWorkers) { lodWorkers = std::make_unique<LodWorkers>(reg); lodWorkers->start(std::clamp((int)std::thread::hardware_concurrency() / 4, 1, 3)); }
        CpuMark("far copies: taking in finished ones");
        {   // what the background finished: summaries in (marking their groups to build), far groups' meshes uploaded (a little each frame)
            lodWorkers->collect(lodResults);
            double takeMs = loadingOn ? 60 : std::min(1.5, BgLimit(3.0));
            size_t i = 0;
            for (; i < lodResults.size(); i++) {
                LodResult& r = lodResults[i];
                if (r.epoch != lodEpoch) continue;   // (from before a reset)
                if (r.type == 0) { if (lodSumBusy.erase(r.c)) LodSetSummary(r.c, std::make_shared<const LodSummary>(std::move(r.sum))); continue; }
                if (ms() >= takeMs) break;   // (uploading takes the time: the rest next frame)
                if (!lodBuildBusy[r.k].erase(r.c)) continue;
                auto li = lodGroups[r.k].try_emplace(r.c); LodGroup& lg = li.first->second;
                if (li.second) { lg.inst = InstAlloc(); double gs = (double)(CS << r.k); InstSet(lg.inst, r.c.x * gs, r.c.y * gs, r.c.z * gs); }
                Upload(r.mesh, lg.vb, lg.ib, lg.n); lg.built = true; lodSelGen++;
            }
            lodResults.erase(lodResults.begin(), lodResults.begin() + i);
        }
        CpuMark("far copies: what came into reach, forgetting what is far behind");
        if (lodQueueR != R) {   // the offsets around you, nearest first: made once (not again every time you move a chunk - that was a long stutter)
            lodQueue.clear(); lodQueueR = R; lodQueuePos = 0;
            for (int dz = -R - 1; dz <= R + 1; dz++) for (int dx = -R - 1; dx <= R + 1; dx++) {
                if (dx * dx + dz * dz > (R + 1) * (R + 1)) continue;
                for (int dy = -V; dy <= V; dy++) lodQueue.push_back({ dx, dy, dz });
            }
            std::sort(lodQueue.begin(), lodQueue.end(), [](const I3& a, const I3& b) { return a.x * a.x + a.z * a.z + a.y * a.y * 4 < b.x * b.x + b.z * b.z + b.y * b.y * 4; });
            lodSum.reserve((size_t)(3.2 * (R + 9) * (R + 9) * (2 * V + 9)));   // room for all it keeps (out to R + 8, V + 4) made now, once: the table growing on its own while you play was one 35-40 ms frame each time
        }
        if (!(cc == lodQueueAt)) {   // moved to another chunk
            I3 old = lodQueueAt; lodQueueAt = cc;
            bool shortHop = old.x != INT_MIN && std::abs(cc.x - old.x) <= 4 && std::abs(cc.z - old.z) <= 4 && std::abs(cc.y - old.y) <= 4;
            if (!shortHop) { lodRoundMoved = true; lodPending.clear(); }   // (a jump: the whole round again after this one)
            else {   // what the round has passed around you now but hadn't around where you were: pending (the new edge of the circle when the round is done).
                     // (A round going on while you moved started over every time: hundreds of thousands of lookups a frame, ~1 ms, the whole flight long)
                const bool done = lodQueuePos >= lodQueue.size(); const int R1 = R + 1;
                long long lim = 0; if (!done) { const I3& q = lodQueue[lodQueuePos]; lim = (long long)q.x * q.x + (long long)q.z * q.z + 4ll * q.y * q.y; }
                auto ymax = [&](long long h2, bool strict) -> int {   // the highest |dy| passed in a column this far out (-1: none)
                    if (h2 > (long long)R1 * R1) return -1;
                    if (done) return V;
                    long long rem = lim - h2; if (strict ? rem <= 0 : rem < 0) return -1;
                    int dy = (int)std::sqrt((double)rem / 4.0) + 1;
                    while (dy >= 0 && !(strict ? 4ll * dy * dy < rem : 4ll * dy * dy <= rem)) dy--;
                    return std::min(dy, V);
                };
                for (int dz = -R1; dz <= R1; dz++) {
                    int w = (int)std::floor(std::sqrt((double)(R1 * R1 - dz * dz))); int z = cc.z + dz;
                    for (int dx = -w; dx <= w; dx++) {
                        int x = cc.x + dx, ox = x - old.x, oz = z - old.z;
                        int a = ymax((long long)dx * dx + (long long)dz * dz, false); if (a < 0) continue;
                        int b = ymax((long long)ox * ox + (long long)oz * oz, true);
                        if (b == a && cc.y == old.y) continue;   // (passed the same way around both: nothing new)
                        for (int y = cc.y - a; y <= cc.y + a; y++) if (b < 0 || std::abs(y - old.y) > b) lodPending.push_back({ x, y, z });
                    }
                }
            }
        }
        if (lodQueuePos >= lodQueue.size() && lodRoundMoved) { lodQueuePos = 0; lodRoundMoved = false; }
        if (!lodCleaning && std::abs(cc.x - lodCleanAt.x) + std::abs(cc.z - lodCleanAt.z) + std::abs(cc.y - lodCleanAt.y) >= 6) { lodCleaning = true; lodCleanBucket = 0; lodCleanAt = cc; }
        if (lodCleaning) {   // forget what is far behind - a slice of the table each frame (all at once: up to 13 ms with 170 000 summaries)
            size_t nb = lodSum.bucket_count(), end = std::min(nb, lodCleanBucket + (loadingOn ? nb : (size_t)8192));
            static std::vector<I3> kill; kill.clear();
            for (size_t bk = lodCleanBucket; bk < end; bk++) for (auto it = lodSum.begin(bk); it != lodSum.end(bk); ++it) {
                int x = it->first.x - cc.x, z = it->first.z - cc.z, y = it->first.y - cc.y;
                if (x * x + z * z > (R + 8) * (R + 8) || std::abs(y) > V + 4) kill.push_back(it->first);
            }
            for (const I3& k : kill) lodSum.erase(k);
            lodCleanBucket = end;
            if (end >= nb) {   // (the table done: the groups too - far fewer of them)
                lodCleaning = false;
                for (int k = 1; k <= 3; k++) for (auto it = lodGroups[k].begin(); it != lodGroups[k].end();) {
                    int sz = 1 << k; double x = (it->first.x + 0.5) * sz - cc.x, z = (it->first.z + 0.5) * sz - cc.z;
                    double band = (k < lodK ? (double)(settings.renderDistance << k) : (double)R) + 4.0 * sz + 4;   // (well past where its level is shown)
                    bool gone = x * x + z * z > (R + 2.0 * sz + 8) * (R + 2.0 * sz + 8), unused = !gone && x * x + z * z > band * band;
                    if (gone || unused) { InstFree(it->second.inst); it = lodGroups[k].erase(it); lodSelForce = true; } else ++it;   // (unused: asked for again by the selection when it is needed)
                }
            }
        }
        CpuMark("far copies: handing out chunks to boil down");
        double sumMs = loadingOn ? 40 : std::min(1.0, BgLimit(3.0)), buildMs = loadingOn ? 80 : BgLimit(3.0);   // (flying around: a little each frame - the edge comes in a bit slower, no spikes)   // (the loading screen: as much as a frame can take)
        // boil down: never-edited land is made and boiled down by the background workers; an edited chunk is read here (from disk, or the
        // loaded one) and its copy boiled down there; flat / empty worlds share one summary per height (made here once)
        const size_t SUM_BUSY_MAX = loadingOn ? 4096 : 512;
        auto boil = [&](I3 c) {
            if (world->untouched(c) && !world->gen.uniform()) { LodJob j; j.type = 0; j.epoch = lodEpoch; j.c = c; j.gen = world->gen; lodWorkers->submit(std::move(j)); lodSumBusy.insert(c); return; }
            if (world->untouched(c)) {   // never changed: the generator's own, the same for every chunk at this height
                auto m = lodGenMemo.find(c.y);
                if (m == lodGenMemo.end()) { lodTmp->pos = c; world->gen.fill(*lodTmp); m = lodGenMemo.emplace(c.y, std::make_shared<const LodSummary>(lodSummarize(reg, *lodTmp))).first; }
                LodSetSummary(c, m->second); return;
            }
            LodJob j; j.type = 0; j.epoch = lodEpoch; j.c = c; j.copy = std::make_unique<Chunk>(); world->peekChunk(c, *j.copy); lodWorkers->submit(std::move(j)); lodSumBusy.insert(c);
        };
        for (int skips = 0; lodQueuePos < lodQueue.size();) {
            const I3& o = lodQueue[lodQueuePos]; I3 c{ cc.x + o.x, cc.y + o.y, cc.z + o.z };
            if (lodSum.count(c) || lodSumBusy.count(c)) { lodQueuePos++; if ((++skips & 1023) == 0 && ms() >= sumMs) break; continue; }
            if (ms() >= sumMs || lodSumBusy.size() >= SUM_BUSY_MAX) break;   // (the clock after every chunk handed out; and not too much waiting in the background)
            lodQueuePos++; boil(c);
        }
        for (int skips = 0; !lodPending.empty();) {   // the new edge (a ring of chunks per move - but a move up or down a chunk puts a whole layer of the circle here)
            if ((++skips & 1023) == 0 && ms() >= sumMs) break;   // (the clock on the ones skipped too: tens of thousands already boiled down, two table looks each, were one 40 ms frame)
            I3 c = lodPending.back();
            { int dx = c.x - cc.x, dz = c.z - cc.z; if (dx * dx + dz * dz > (R + 1) * (R + 1) || std::abs(c.y - cc.y) > V) { lodPending.pop_back(); continue; } }   // (out of reach again)
            if (lodSum.count(c) || lodSumBusy.count(c)) { lodPending.pop_back(); continue; }
            if (ms() >= sumMs || lodSumBusy.size() >= SUM_BUSY_MAX) break;
            lodPending.pop_back(); boil(c);
        }
        // build: only where each level is shown (level k up to about the render distance x 2^k, the coarsest out to the reach; a group a little
        // past its level's band too, for the moment you move), the nearest first across all levels. (Every level was built out to the reach,
        // the finest first: thousands of fine groups nobody sees - 6688 built for 97 shown - while the horizon's coarse groups waited.)
        CpuMark("far copies: handing out groups to build");
        const size_t BUILD_BUSY_MAX = loadingOn ? 2048 : 96;
        size_t buildBusy = 0; for (int k = 1; k <= 3; k++) buildBusy += lodBuildBusy[k].size();
        if (buildBusy >= BUILD_BUSY_MAX && cc == lodBuildScanAt) { lodMore = true; return; }   // (the background is full: nothing to hand out - no need to look through the list)
        lodBuildScanAt = cc;
        lodMore = false; lodWaiting = 0;
        struct Todo { double d; int k; I3 g; };
        std::vector<Todo> todo;
        for (int k = 1; k <= lodK; k++) {
            int sz = 1 << k; double band = (k < lodK ? (double)(settings.renderDistance << k) : (double)R) + 2.0 * sz;
            for (auto it = lodDirty[k].begin(); it != lodDirty[k].end();) {
                double x = (it->x + 0.5) * sz - cc.x, z = (it->z + 0.5) * sz - cc.z, y = (it->y + 0.5) * sz - cc.y;
                bool tooFar = x * x + z * z > (R + 2.0 * sz) * (R + 2.0 * sz) || std::abs(y) > V + sz;
                if (tooFar) { lodWaitOn[k].erase(*it); it = lodDirty[k].erase(it); continue; }
                if (x * x + z * z > band * band) {   // out of its band: off the list - the selection asks for it again when it is needed (kept waiting here,
                    auto gi = lodGroups[k].find(*it);  //  hundreds of thousands were looked through every frame at a long reach: 6 ms)
                    if (gi != lodGroups[k].end()) { InstFree(gi->second.inst); lodGroups[k].erase(gi); lodSelForce = true; }   // (built but changed since: built fresh then)
                    lodWaitOn[k].erase(*it); it = lodDirty[k].erase(it); continue;
                }
                todo.push_back({ x * x + z * z + y * y * 4, k, *it }); lodWaiting++;
                ++it;
            }
        }
        std::sort(todo.begin(), todo.end(), [](const Todo& a, const Todo& b) { return a.d < b.d; });
        auto sumAt = [&](I3 c, bool& missing) -> std::shared_ptr<const LodSummary> {   // (as `get`: past the reach, above / below - air; not boiled down yet: missing)
            int dx = c.x - cc.x, dz = c.z - cc.z;
            if (std::abs(c.y - cc.y) > V || dx * dx + dz * dz > (R + 1) * (R + 1)) return lodAirPtr;
            auto it = lodSum.find(c); if (it == lodSum.end()) { missing = true; return nullptr; }
            return it->second;
        };
        for (const Todo& td : todo) {   // hand the ready ones to the background (what they read: shared, never changed - an edit makes a new summary)
            const int k = td.k, sz = 1 << k; const I3 g = td.g;
            if (lodBuildBusy[k].count(g)) continue;   // (already being built: once it's done, it is built again if it changed meanwhile)
            if (ms() >= buildMs || buildBusy >= BUILD_BUSY_MAX) { lodMore = true; break; }
            {   // (still waiting for the chunk it waited for last time: one lookup, not hundreds)
                auto w = lodWaitOn[k].find(g);
                if (w != lodWaitOn[k].end()) { bool miss = false; sumAt(w->second, miss); if (miss) continue; lodWaitOn[k].erase(w); }
            }
            // ready when its chunks AND the ring around it are boiled down: built once, not again for every neighbour chunk that comes in
            // after it (its border shows its neighbours' faces - while flying, groups were built several times over: ~20 a frame)
            LodJob j; j.type = 1; j.epoch = lodEpoch; j.k = k; j.c = g; j.span = sz + 2; j.c0 = { g.x * sz - 1, g.y * sz - 1, g.z * sz - 1 };
            j.sums.resize((size_t)j.span * j.span * j.span);
            bool missing = false; I3 miss{};
            for (int y = 0; y < j.span && !missing; y++) for (int z = 0; z < j.span && !missing; z++) for (int x = 0; x < j.span && !missing; x++) {
                I3 c{ j.c0.x + x, j.c0.y + y, j.c0.z + z };
                j.sums[((size_t)y * j.span + z) * j.span + x] = sumAt(c, missing);
                if (missing) miss = c;
            }
            if (missing) { lodWaitOn[k][g] = miss; continue; }   // (its chunks or its ring aren't all boiled down yet)
            lodWorkers->submit(std::move(j)); lodBuildBusy[k].insert(g); buildBusy++;
            lodDirty[k].erase(g);
        }
        if (buildBusy > 0) lodMore = true;
    }

bool App::LodBuilt(int k, I3 g, I3 cc) const {   // (groups entirely above or below the far copies' heights count as built: nothing in them)
        int sz = 1 << k; if (g.y * sz > cc.y + LodVert() || (g.y + 1) * sz - 1 < cc.y - LodVert()) return true;
        auto it = lodGroups[k].find(g); return it != lodGroups[k].end() && it->second.built;
    }

void App::LodVisit(int k, I3 g, I3 cc) {
        int sz = 1 << k, R = settings.renderDistance, Vs = settings.verticalDistance;
        auto axisDist = [](int c, int lo, int hi) { return c < lo ? lo - c : c > hi ? c - hi : 0; };
        int hx = axisDist(cc.x, g.x * sz, g.x * sz + sz - 1), hz = axisDist(cc.z, g.z * sz, g.z * sz + sz - 1), vd = axisDist(cc.y, g.y * sz, g.y * sz + sz - 1);
        double hd = std::sqrt((double)hx * hx + (double)hz * hz);
        bool split = false;
        if (k == 1) {   // its chunks themselves: only when every one is loaded and built
            split = hd < R && vd <= Vs;
            for (int y = 0; y < 2 && split; y++) for (int z = 0; z < 2 && split; z++) for (int x = 0; x < 2 && split; x++) {
                I3 c{ g.x * 2 + x, g.y * 2 + y, g.z * 2 + z }; int dx = c.x - cc.x, dz = c.z - cc.z, dy = c.y - cc.y;
                if (std::abs(dy) > Vs) continue;   // (above / below the loaded chunks: nothing is drawn there anyway)
                split = dx * dx + dz * dz <= R * R + R && chunkMeshed.count(c);   // (meshed: it has its mesh - an older one while it is built again is fine; unloaded ones leave chunkMeshed)
            }
            if (split) return;   // (the chunks draw themselves)
        } else {
            split = hd < (R << (k - 1)) && vd <= LodVert();   // (a finer part not built yet falls back to what is under it)
            if (split) { for (int y = 0; y < 2; y++) for (int z = 0; z < 2; z++) for (int x = 0; x < 2; x++) LodVisit(k - 1, { g.x * 2 + x, g.y * 2 + y, g.z * 2 + z }, cc); return; }
        }
        auto it = lodGroups[k].find(g);
        if (it == lodGroups[k].end() || !it->second.built) {   // not built yet: asked for (UpdateLod builds it), and meanwhile its finer parts, if they are
            {   // (only inside where its level is shown - the same band UpdateLod builds in: a coarse group's finer fallbacks far out aren't asked for)
                double band = (k < lodK ? (double)(settings.renderDistance << k) : (double)LodReach()) + 2.0 * sz;
                if (hd + sz <= band && vd <= LodVert()) lodDirty[k].insert(g);   // (hd: its nearest edge; UpdateLod measures its centre - within a group of it)
            }
            if (k > 1) {   // (only where the finer level is ever built: past its band they never are, and going down to the bottom for every unbuilt far
                           //  group was ~73 lookups each - the 6-11 ms spikes while flying)
                double fineBand = (double)(settings.renderDistance << (k - 1)) + 2.0 * (sz / 2);
                if (hd <= fineBand) for (int y = 0; y < 2; y++) for (int z = 0; z < 2; z++) for (int x = 0; x < 2; x++) LodVisit(k - 1, { g.x * 2 + x, g.y * 2 + y, g.z * 2 + z }, cc);
            }
            return;
        }
        if (it->second.n) lodDraw.push_back({ k, g });
        if (hd > R + 2 || vd > Vs + 2) return;   // (no loaded chunk can be inside it: nothing to hide - this was thousands of set inserts a frame)
        int m = 1 << (k - 1);   // the level-1 groups it covers: their chunks are not drawn
        for (int y = 0; y < m; y++) for (int z = 0; z < m; z++) for (int x = 0; x < m; x++) lodCovered.insert({ g.x * m + x, g.y * m + y, g.z * m + z });
    }

void App::LodSelect() {   // which far groups this frame (the camera's own view)
        if (!lodK || !world) { if (!lodDraw.empty()) lodDrawGen++; lodDraw.clear(); lodCovered.clear(); lodDrawSel.clear(); lodSelDone = 0; lodSelRun = false; return; }
        I3 cc = chunkOf(ifloor(camPos.x), ifloor(camPos.y), ifloor(camPos.z));
        lodSelWait++;
        if (!lodSelRun) {
            bool same = cc == lodSelAt && lodSelKey[0] == lodK && lodSelKey[1] == settings.renderDistance && lodSelKey[2] == settings.verticalDistance && !lodSelForce;
            if (same && (lodSelDone == lodSelGen || lodSelWait < 8)) {   // (new far groups / chunks built: shown within 8 frames - it was a new choice nearly every frame while flying)
                lodDraw = lodDrawSel; return;   // (the same chunk, nothing built or meshed since: the same choice - this was ~1 ms every frame)
            }
            // a new choice: the coarsest groups out to the reach, gone through a slice each frame (all at once it was up to 25-33 ms in play:
            // a hitch every time you crossed into another chunk) - the choice before stays on screen until the new one is complete
            lodSelDone = lodSelGen; lodSelAt = cc; lodSelForce = false; lodSelWait = 0; lodSelKey[0] = lodK; lodSelKey[1] = settings.renderDistance; lodSelKey[2] = settings.verticalDistance;
            int K = lodK, sz = 1 << K, reach = LodReach(), V = LodVert();
            lodSelCC = cc; lodSelTodo.clear(); lodSelPos = 0; lodDrawNext.clear(); lodCoveredNext.clear();
            for (int gy = floorDiv(cc.y - V, sz); gy <= floorDiv(cc.y + V, sz); gy++)
                for (int gz = floorDiv(cc.z - reach, sz); gz <= floorDiv(cc.z + reach, sz); gz++)
                    for (int gx = floorDiv(cc.x - reach, sz); gx <= floorDiv(cc.x + reach, sz); gx++) {
                        double x = std::max({ 0, gx * sz - cc.x, cc.x - (gx * sz + sz - 1) }), z = std::max({ 0, gz * sz - cc.z, cc.z - (gz * sz + sz - 1) });
                        if (x * x + z * z > (double)reach * reach) continue;
                        lodSelTodo.push_back({ gx, gy, gz });
                    }
            std::sort(lodSelTodo.begin(), lodSelTodo.end(), [&](const I3& a, const I3& b) {   // (nearest first: they decide the most, and are what the slices start with)
                auto d = [&](const I3& g) { double x = (g.x + 0.5) * sz - cc.x, z = (g.z + 0.5) * sz - cc.z; return x * x + z * z; }; return d(a) < d(b); });
            lodSelRun = true;
        }
        const bool all = loadingOn || noFades || lodDrawSel.empty();   // (the loading screen, test pictures, the very first choice: at once)
        auto t0 = std::chrono::steady_clock::now();
        std::swap(lodDraw, lodDrawNext); std::swap(lodCovered, lodCoveredNext);   // (LodVisit fills lodDraw / lodCovered: the new choice's, meanwhile)
        while (lodSelPos < lodSelTodo.size()) {
            LodVisit(lodK, lodSelTodo[lodSelPos++], lodSelCC);
            if (!all && (lodSelPos & 7) == 0 && std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() > 1.5) break;
        }
        std::swap(lodDraw, lodDrawNext); std::swap(lodCovered, lodCoveredNext);
        if (lodSelPos < lodSelTodo.size()) { lodDraw = lodDrawSel; return; }   // (not done: the choice before, as it was)
        lodSelRun = false;
        lodDraw = std::move(lodDrawNext); lodCovered = std::move(lodCoveredNext); lodDrawNext.clear(); lodCoveredNext.clear();
        lodDrawSel = lodDraw; lodDrawGen++;
    }

void App::RenderFogGrid() {   // (the frame's constants, the sun's shadow and the lights are bound already)
        if (!psFogGrid) return;
        if (!fogSum) {
            D3D11_TEXTURE3D_DESC d{}; d.Width = FOGW; d.Height = FOGH; d.Depth = FOGD; d.MipLevels = 1; d.Format = DXGI_FORMAT_R16G16B16A16_FLOAT; d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
            for (int k = 0; k < 2; k++) { HR(dev->CreateTexture3D(&d, nullptr, &fogCell[k])); HR(dev->CreateUnorderedAccessView(fogCell[k].Get(), nullptr, &fogCellUAV[k])); HR(dev->CreateShaderResourceView(fogCell[k].Get(), nullptr, &fogCellSRV[k])); }
            HR(dev->CreateTexture3D(&d, nullptr, &fogSum)); HR(dev->CreateUnorderedAccessView(fogSum.Get(), nullptr, &fogSumUAV)); HR(dev->CreateShaderResourceView(fogSum.Get(), nullptr, &fogSumSRV));
            { const float clearAir[4] = { 0, 0, 0, 1 }; ctx->ClearUnorderedAccessViewFloat(fogSumUAV.Get(), clearAir); }   // (a new grid: clear air - nothing added, everything let through; not black)
            fogHistOk = false;
        }
        V3 moved = camPos - fogLastCam; bool jump = moved.x * moved.x + moved.y * moved.y + moved.z * moved.z > 16;   // (a teleport, a cut: start fresh)
        V3 fwNow = normalize(camFwdNow); if (dot(fwNow, fogLastFwd) < 0.8) jump = true;   // (a cut to another view: start fresh too)
        double spd = length(moved) / std::max(1e-3, frameDt); float keep = (float)std::clamp(1.0 - (spd - 6) / 40, 0.3, 1.0);   // a fast camera (a cutscene's, following the ship): less of the frames before
        fogLastFwd = fwNow;
        CookCB& c = cookCB; c.fogG[0] = FOGW; c.fogG[1] = FOGH; c.fogG[2] = FOGD; c.fogG[3] = 1;
        double fr = (double)(frameNo % 4096);
        c.fogR[0] = 192; c.fogR[1] = (float)std::fmod(fr * 0.6180339887, 1.0); c.fogR[2] = fogHistOk && !jump ? 0.85f * keep : 0.f; c.fogR[3] = 56;
        c.fogJ[0] = (float)std::fmod(0.5 + fr * 0.7548776662, 1.0); c.fogJ[1] = (float)std::fmod(0.5 + fr * 0.5698402910, 1.0);
        UploadCookCB();
        int nx = 1 - fogCur;
        { ID3D11ShaderResourceView* n2[2] = { nullptr, nullptr }; ctx->PSSetShaderResources(49, 2, n2); }
        ID3D11UnorderedAccessView* u[2] = { fogCellUAV[nx].Get(), fogSumUAV.Get() };
        ctx->OMSetRenderTargetsAndUnorderedAccessViews(0, nullptr, nullptr, 0, 2, u, nullptr);
        D3D11_VIEWPORT fv{ 0, 0, (float)FOGW, (float)FOGH, 0, 1 }; ctx->RSSetViewports(1, &fv);
        ctx->PSSetShaderResources(50, 1, fogCellSRV[fogCur].GetAddressOf());
        // its own drawing state: the full-screen triangle faces away, so whatever the pass before left (culling it) must not decide whether it runs -
        // in the editor that left the grid never drawn: black after opening, then whatever Play or another world last put in it, stuck on the screen
        ctx->RSSetState(rsNoCull.Get()); ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF);
        ctx->IASetInputLayout(nullptr); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vsSky.Get(), nullptr, 0); ctx->PSSetShader(psFogGrid.Get(), nullptr, 0);
        ctx->Draw(3, 0);
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
        { ID3D11ShaderResourceView* n1 = nullptr; ctx->PSSetShaderResources(50, 1, &n1); }
        ctx->PSSetShaderResources(49, 1, fogSumSRV.GetAddressOf());
        fogCur = nx; fogHistOk = true; fogLastCam = camPos;
    }

void App::UploadCookCB() {
        if (!cbCook) { D3D11_BUFFER_DESC d{}; d.ByteWidth = sizeof(CookCB); d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_CONSTANT_BUFFER; HR(dev->CreateBuffer(&d, nullptr, &cbCook)); }
        ctx->UpdateSubresource(cbCook.Get(), 0, nullptr, &cookCB, 0, 0); ctx->PSSetConstantBuffers(13, 1, cbCook.GetAddressOf());
    }

bool App::CookInArea(V3 p) const { return cookHave && p.x >= cookArea.cx0 * CS && p.x < (cookArea.cx1 + 1) * CS && p.z >= cookArea.cz0 * CS && p.z < (cookArea.cz1 + 1) * CS && p.y >= cookArea.y0 && p.y < cookArea.y1; }

void App::UploadCookLight(const CookLit& L) {
        cookLitTex.Reset(); cookDirTex.Reset(); cookLitSRV.Reset(); cookDirSRV.Reset(); cookLitHave = false;
        if (L.X <= 0 || L.X > 2048 || L.Y > 2048 || L.Z > 2048) return;
        size_t n = (size_t)L.X * L.Y * L.Z;
        // (the grid goes to the card as x, y, z = x, height, z: a 3D texture's depth is its third axis)
        std::vector<uint16_t> lit(n * 4); std::vector<int8_t> dir(n * 4);
        for (int y = 0; y < L.Y; y++) for (int z = 0; z < L.Z; z++) for (int x = 0; x < L.X; x++) {
            size_t i = L.at(x, y, z) * 3, o = (((size_t)z * L.Y + y) * L.X + x) * 4;
            for (int c = 0; c < 3; c++) { lit[o + c] = DirectX::PackedVector::XMConvertFloatToHalf(L.rgb[i + c]); dir[o + c] = (int8_t)std::lround(std::clamp(L.dir[i + c], -1.f, 1.f) * 127); }
            lit[o + 3] = DirectX::PackedVector::XMConvertFloatToHalf(1.f); dir[o + 3] = 0;
        }
        D3D11_TEXTURE3D_DESC d{}; d.Width = L.X; d.Height = L.Y; d.Depth = L.Z; d.MipLevels = 1; d.Usage = D3D11_USAGE_IMMUTABLE; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        d.Format = DXGI_FORMAT_R16G16B16A16_FLOAT; D3D11_SUBRESOURCE_DATA sd{ lit.data(), (UINT)(L.X * 8), (UINT)(L.X * L.Y * 8) };
        if (FAILED(dev->CreateTexture3D(&d, &sd, &cookLitTex))) return;
        d.Format = DXGI_FORMAT_R8G8B8A8_SNORM; D3D11_SUBRESOURCE_DATA sd2{ dir.data(), (UINT)(L.X * 4), (UINT)(L.X * L.Y * 4) };
        if (FAILED(dev->CreateTexture3D(&d, &sd2, &cookDirTex))) { cookLitTex.Reset(); return; }
        HR(dev->CreateShaderResourceView(cookLitTex.Get(), nullptr, &cookLitSRV)); HR(dev->CreateShaderResourceView(cookDirTex.Get(), nullptr, &cookDirSRV));
        cookLitLo = L.lo; cookLitN = { L.X, L.Y, L.Z }; cookLitHave = true;
    }

bool App::CookChunkSeen(I3 c) const {   // (chunks outside the cooked area, or only partly inside its heights: always)
        if (c.x < cookArea.cx0 || c.x > cookArea.cx1 || c.z < cookArea.cz0 || c.z > cookArea.cz1 || c.y * CS < cookArea.y0 || (c.y + 1) * CS > cookArea.y1) return true;
        auto it = cookChunkRooms.find(c); if (it == cookChunkRooms.end()) return false;
        for (uint16_t id : it->second) if (id < cookVis.size() && cookVis[id]) return true;
        return false;
    }

uint64_t App::AmbSig(const AmbRt& r) const {   // (the chunks it covers: when one changes, it fills again)
        if (!world || r.fill->hi.x < r.fill->lo.x) return 0x9E37;
        uint64_t h = 1469598103934665603ull;
        I3 a = chunkOf(r.fill->lo.x - 2, r.fill->lo.y - 2, r.fill->lo.z - 2), b = chunkOf(r.fill->hi.x + 2, r.fill->hi.y + 2, r.fill->hi.z + 2);
        for (int y = a.y; y <= b.y; y++) for (int z = a.z; z <= b.z; z++) for (int x = a.x; x <= b.x; x++) { const Chunk* c = world->chunk({ x, y, z }); h = (h ^ (c ? c->version : 0)) * 1099511628211ull; }
        return h;
    }

void App::UpdateAmbient(double dt) {
        ambOn = false; if (!world) return;
        std::vector<const WorldObject*> list; for (const WorldObject& o : objects) if (o.kind == ObjKind::Ambient) list.push_back(&o);
        if (list.size() > 200) list.resize(200);
        std::vector<const RoomDef*> rlist;   // rooms with their own ambient light (Room Manager)
        for (const RoomDef& r : rooms.list.rooms) if (r.ambOn) { const RoomSet::Live* L = rooms.liveOf(r.id); if (L && !L->shape.empty() && rlist.size() < 50) rlist.push_back(&r); }
        if (list.empty()) ambRt.clear();
        if (list.empty() && rlist.empty()) { ambOrder.clear(); return; }
        bool changed = false; std::vector<CookDoor> doors; bool doorsMade = false;
        if (rooms.generation != ambRoomGen) { ambRoomGen = rooms.generation; changed = true; }
        if (breakables.marks.size() != ambBreakN) { ambBreakN = breakables.marks.size(); for (auto& kv : ambRt) kv.second.sig ^= 1; for (auto& kv : ambRt) kv.second.age = 99; }   // (blocks marked or unmarked breakable: fill again)
        std::vector<uint32_t> order; for (const WorldObject* o : list) order.push_back(o->id);
        for (const RoomDef* r : rlist) order.push_back(r->id | 0x80000000u);   // (rooms: the top bit)
        if (order != ambOrder) { ambOrder = order; changed = true; for (auto it = ambRt.begin(); it != ambRt.end();) { if (std::find(order.begin(), order.end(), it->first) == order.end()) it = ambRt.erase(it); else ++it; } }
        if (ambBusy && ambFut.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {   // a fill is done
            AmbientFill f = ambFut.get(); ambBusy = false;
            auto it = ambRt.find(ambJobId); if (it != ambRt.end()) { it->second.fill = std::make_shared<const AmbientFill>(std::move(f)); it->second.sig = AmbSig(it->second); changed = true; }
        }
        for (const WorldObject* o : list) {
            AmbRt& rt = ambRt[o->id]; rt.age += dt;
            bool param = rt.pos.x != o->pos.x || rt.pos.y != o->pos.y || rt.pos.z != o->pos.z || rt.reach != o->ambient.reach || rt.blend != o->ambient.blend || rt.glass != (int)o->ambient.throughGlass;
            bool check = !playMode && rt.age > 1.0;   // (the editor: blocks around it may change - a look now and then; playing: it stays as it was filled at loading)
            if (!(param && rt.age > 0.1) && !check && rt.age < 50) continue;   // (dragging it around: a few times a second)
            rt.age = 0;
            if (!param && AmbSig(rt) == rt.sig) continue;
            if (ambBusy) { rt.age = 99; continue; }   // (one fill at a time: this one next)
            if (!doorsMade) { doors = CookDoors(); doorsMade = true; }
            {   // a copy of the chunks it can reach (and the breakable blocks there: it goes through them), filled on its own thread
                I3 lo, hi; ambientBox(o->pos, o->ambient.reach, o->ambient.blend, lo, hi);
                I3 k0 = chunkOf(lo.x, lo.y, lo.z), k1 = chunkOf(hi.x, hi.y, hi.z);
                {   // chunks that are not loaded: read from disk a few a frame first (all at once: a long stutter)
                    bool missing = false;
                    for (int y = k0.y; y <= k1.y && !missing; y++) for (int z = k0.z; z <= k1.z && !missing; z++) for (int x = k0.x; x <= k1.x && !missing; x++) {
                        I3 c{ x, y, z }; if (world->chunk(c) || roomPeek.count(c)) continue;
                        if (peekBudget <= 0) { missing = true; break; }
                        auto ch = std::make_unique<Chunk>(); world->peekChunk(c, *ch); roomPeek[c] = std::move(ch); peekBudget--;
                    }
                    if (missing) { rt.age = 99; continue; }   // (the rest next frame)
                }
                auto snap = std::make_shared<std::unordered_map<I3, std::unique_ptr<Chunk>, I3Hash>>();
                RoomWorld rw = RoomWorldNow();   // (chunks that are not loaded: read from disk - a light far from you still fills its whole room)
                for (int y = k0.y; y <= k1.y; y++) for (int z = k0.z; z <= k1.z; z++) for (int x = k0.x; x <= k1.x; x++) if (const Chunk* c = rw.chunkAt({ x, y, z })) (*snap)[I3{ x, y, z }] = std::make_unique<Chunk>(*c);
                auto marks = std::make_shared<std::unordered_set<I3, I3Hash>>();
                for (const auto& kv : breakables.marks) { I3 p{ kv.first[0], kv.first[1], kv.first[2] }; if (p.x >= lo.x && p.y >= lo.y && p.z >= lo.z && p.x <= hi.x && p.y <= hi.y && p.z <= hi.z) marks->insert(p); }
                V3 at = o->pos; float reach = o->ambient.reach; int blend = o->ambient.blend; bool glassWalls = !o->ambient.throughGlass; const BlockRegistry* rg = &reg; std::vector<CookDoor> dc = doors;
                ambFut = std::async(std::launch::async, [snap, marks, dc, at, reach, blend, rg, glassWalls]() {
                    AmbientFill f;
                    fillAmbient(*rg, [&](I3 c) -> const Chunk* { auto it = snap->find(c); return it == snap->end() ? nullptr : it->second.get(); }, at, reach, blend, dc, f, 400000,
                                [&](int x, int y, int z) { return marks->count(I3{ x, y, z }) > 0; }, glassWalls);
                    return f;
                });
                ambBusy = true; ambJobId = o->id;
            }
            rt.pos = o->pos; rt.reach = o->ambient.reach; rt.blend = o->ambient.blend; rt.glass = (int)o->ambient.throughGlass;
        }
        I3 cb{ ifloor(camPos.x), ifloor(camPos.y), ifloor(camPos.z) };
        I3 want{ floorDiv(cb.x - AMBX / 2, 16) * 16, floorDiv(cb.y - AMBY / 2, 16) * 16, floorDiv(cb.z - AMBZ / 2, 16) * 16 };
        if (!(want == ambOrigin)) { ambOrigin = want; changed = true; }
        if (changed) ambVolAgain = true;
        if (ambVolBusy && ambVolFut.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {   // the volume is ready: to the card
            ambVolCpu = ambVolFut.get(); ambVolBusy = false; ambVolOrigin = ambVolJobOrigin;
            if (!ambVolTex) {
                D3D11_TEXTURE3D_DESC d{}; d.Width = AMBX; d.Height = AMBY; d.Depth = AMBZ; d.MipLevels = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UINT; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                HR(dev->CreateTexture3D(&d, nullptr, &ambVolTex)); HR(dev->CreateShaderResourceView(ambVolTex.Get(), nullptr, &ambVolSRV));
            }
            ctx->UpdateSubresource(ambVolTex.Get(), 0, nullptr, ambVolCpu.data(), AMBX * 4, AMBX * AMBY * 4);
        }
        if (ambVolAgain && !ambVolBusy) {   // whose room each block near you is in (the two that reach it most): put together on its own thread
            ambVolAgain = false; I3 org = ambOrigin; ambVolJobOrigin = org;
            std::vector<std::shared_ptr<const AmbientFill>> fills; for (const WorldObject* o : list) fills.push_back(ambRt[o->id].fill);
            auto roomBits = std::make_shared<std::vector<std::pair<I3, RoomBits>>>(); std::vector<uint8_t> roomIdOf;   // (the rooms' blocks in the window: copied)
            for (size_t k = 0; k < rlist.size(); k++) {
                const RoomSet::Live* L = rooms.liveOf(rlist[k]->id); if (!L) continue;
                for (const auto& kv : L->shape.bits) {
                    int bx = kv.first.x * CS - org.x, by = kv.first.y * CS - org.y, bz = kv.first.z * CS - org.z;
                    if (bx + CS <= 0 || by + CS <= 0 || bz + CS <= 0 || bx >= AMBX || by >= AMBY || bz >= AMBZ) continue;
                    roomBits->push_back(kv); roomIdOf.push_back((uint8_t)(list.size() + k + 1));
                }
            }
            ambVolFut = std::async(std::launch::async, [fills, roomBits, roomIdOf, org]() {
                std::vector<uint8_t> vol((size_t)AMBX * AMBY * AMBZ * 4, 0);
                for (size_t k = 0; k < fills.size(); k++) {
                    for (const auto& c : fills[k]->cells) {
                        int x = c.first.x - org.x, y = c.first.y - org.y, z = c.first.z - org.z;
                        if (x < 0 || y < 0 || z < 0 || x >= AMBX || y >= AMBY || z >= AMBZ) continue;
                        uint8_t* v = &vol[(((size_t)z * AMBY + y) * AMBX + x) * 4]; uint8_t id = (uint8_t)(k + 1), w = c.second;
                        if (!v[0] || w > v[1]) { v[2] = v[0]; v[3] = v[1]; v[0] = id; v[1] = w; } else if (!v[2] || w > v[3]) { v[2] = id; v[3] = w; }
                    }
                }
                for (size_t r = 0; r < roomBits->size(); r++) {   // a room's own: all of its air, fully (its doors are where it stops)
                    const I3& cp = (*roomBits)[r].first; const RoomBits& bits = (*roomBits)[r].second; uint8_t id = roomIdOf[r];
                    int bx = cp.x * CS - org.x, by = cp.y * CS - org.y, bz = cp.z * CS - org.z;
                    for (int i = 0; i < CS3; i++) {
                        if (!bits.has(i)) continue;
                        int x = bx + i % CS, y = by + i / (CS * CS), z = bz + (i / CS) % CS;
                        if (x < 0 || y < 0 || z < 0 || x >= AMBX || y >= AMBY || z >= AMBZ) continue;
                        uint8_t* v = &vol[(((size_t)z * AMBY + y) * AMBX + x) * 4];
                        if (!v[0] || v[1] < 255) { v[2] = v[0]; v[3] = v[1]; v[0] = id; v[1] = 255; }   // (a room's own light wins over spills into it)
                    }
                }
                return vol;
            });
            ambVolBusy = true;
        }
        {   // each light's colours (every frame: editing shows at once)
            std::vector<AmbGpuC> g(list.size() + rlist.size());
            auto lin = [](uint32_t c, float k, float* o) { for (int i = 0; i < 3; i++) o[i] = std::pow(((c >> (16 - 8 * i)) & 255) / 255.f, 2.2f) * k; };
            for (size_t k = 0; k < g.size(); k++) {
                const AmbientSettings& A = AmbEff(k < list.size() ? list[k]->ambient : rlist[k - list.size()]->amb); float st = std::max(0.f, A.strength);
                const uint32_t dirs[6] = { A.east, A.west, A.up, A.down, A.south, A.north };
                for (int d = 0; d < 6; d++) { lin(dirs[d], st, g[k].c[d]); g[k].c[d][3] = 0; }
                g[k].c[0][3] = std::clamp(A.mix, 0.f, 1.f);
                lin(A.fog, 1.f, g[k].fog); g[k].fog[3] = std::clamp(A.fogAmount, 0.f, 1.f);
            }
            if (g.size() > ambObjCap) { ambObjCap = std::max<size_t>(g.size() * 2, 16); ambObjSRV.Reset(); ambObjBuf = MakeStructured((UINT)ambObjCap, sizeof(AmbGpuC), ambObjSRV); }
            Upload(ambObjBuf.Get(), g.data(), g.size() * sizeof(AmbGpuC));
        }
        ambOn = true;
    }

const AmbientSettings* App::AmbientAt(V3 p) const {   // whose ambient light this spot is mostly in (nullptr: none)
        if (!ambOn || ambVolCpu.empty()) return nullptr;
        int x = ifloor(p.x) - ambVolOrigin.x, y = ifloor(p.y) - ambVolOrigin.y, z = ifloor(p.z) - ambVolOrigin.z;
        if (x < 0 || y < 0 || z < 0 || x >= AMBX || y >= AMBY || z >= AMBZ) return nullptr;
        const uint8_t* v = &ambVolCpu[(((size_t)z * AMBY + y) * AMBX + x) * 4]; if (!v[0] || v[1] < 128 || v[0] > ambOrder.size()) return nullptr;
        uint32_t id = ambOrder[v[0] - 1];
        if (id & 0x80000000u) { const RoomDef* r = rooms.list.find(id & 0x7FFFFFFFu); return r && r->ambOn ? &AmbEff(r->amb) : nullptr; }
        for (const WorldObject& o : objects) if (o.id == id) return &AmbEff(o.ambient);
        return nullptr;
    }

RoomWorld App::RoomWorldNow() const {
        RoomWorld w; w.reg = &reg; World* wp = world.get(); auto* pk = &roomPeek; int* pb = &peekBudget;
        w.chunkAt = [wp, pk, pb](I3 c) -> const Chunk* {
            if (!wp) return nullptr;
            if (const Chunk* ch = wp->chunk(c)) return ch;
            auto it = pk->find(c); if (it != pk->end()) return it->second.get();
            auto ch = std::make_unique<Chunk>(); wp->peekChunk(c, *ch); const Chunk* r = ch.get(); (*pk)[c] = std::move(ch); (*pb)--; return r;
        };
        w.tired = [pb]() { return *pb <= 0; };
        w.doors = CookDoors();
        const Breakables* br = &breakables; if (!br->marks.empty()) w.through = [br](int x, int y, int z) { return br->marks.count({ x, y, z }) > 0; };
        const RoomList* rl = &rooms.list;
        for (const WorldObject& o : objects) if (o.kind == ObjKind::Trigger && o.trigger.action == TriggerAction::RoomEdge) {   // room edges: walls for rooms only
            Box3 zb = ZoneBox(o); w.edges.push_back({ { ifloor(zb.lo.x + 0.01), ifloor(zb.lo.y + 0.01), ifloor(zb.lo.z + 0.01) }, { ifloor(zb.hi.x - 0.01), ifloor(zb.hi.y - 0.01), ifloor(zb.hi.z - 0.01) } });
        }
        bool anyMarked = false; for (const RoomDef& r : rl->rooms) anyMarked |= r.marked();
        if (anyMarked) w.blocked = [rl](int x, int y, int z) { for (const RoomDef& r : rl->rooms) if (r.marked() && r.inBoxes(x, y, z)) return true; return false; };
        return w;
    }

uint32_t App::RoomHere() const { I3 c = RoomProbe(); uint32_t r = rooms.roomAt(c.x, c.y, c.z); if (!r && playMode && !cutRun.on) { V3 f = player.feet; r = rooms.roomAt(ifloor(f.x), ifloor(f.y + 0.2), ifloor(f.z)); }
        return r; }   // (rooms find themselves: from where you are - no map camera needed)

I3 App::CameraBlock(const WorldObject& o) const {   // the block of air it stands in (a block or two up if it sits in the floor)
        I3 b{ ifloor(o.pos.x), ifloor(o.pos.y + 0.3), ifloor(o.pos.z) };
        if (world) for (int k = 0; k < 3; k++) { BlockId v = world->get(b.x, b.y, b.z); if (v == AIR || !reg.get(v).solid) break; b.y++; }
        return b;
    }

bool App::CameraRoom(uint32_t id) const {   // a room a map camera stands in (with cameras off: every room)
        if (!id) return false;
        for (const WorldObject& o : objects) if (o.kind == ObjKind::MapCamera) { I3 b = CameraBlock(o); if (rooms.roomAt(b.x, b.y, b.z) == id) return true; }
        return false;
    }

const WorldObject* App::CameraOf(uint32_t id) const { for (const WorldObject& o : objects) if (o.kind == ObjKind::MapCamera) { I3 b = CameraBlock(o); if (rooms.roomAt(b.x, b.y, b.z) == id) return &o; } return nullptr; }

void App::UpdateRooms(double dt) {
        if (!world) return;
        peekBudget = loadingOn ? 400 : 6;
        if (history.undoCount() != roomHist) { roomHist = history.undoCount(); rooms.edited(); roomPeek.clear(); }
        if (roomPeek.size() > 6000 && !rooms.busy()) roomPeek.clear();   // (between searches only: a search may be looking at them)
        roomCheckT += dt; bool check = roomCheckT > 0.5; if (check) roomCheckT = 0;
        RoomWorld w = RoomWorldNow();
        // rooms come from map cameras only (and the rooms already in the list): searching around you and beside every door found hundreds
        // of rooms nobody wanted, and took ages. (The map needs no rooms: walking into chunks puts them on the map.)
        std::vector<I3> seeds = CameraSeeds();
        World* wp = world.get();
        rooms.maxMs = loadingOn ? 60.0 : BgLimit(1.0);   // (in play and in the editor: a millisecond a frame at most - it was up to 16)
        auto rt0 = std::chrono::steady_clock::now();
        rooms.tick(w, seeds, [wp](I3 c) -> uint32_t { const Chunk* ch = wp->chunk(c); return ch ? ch->version : 0; }, check, loadingOn ? 400000 : playMode ? 6000 : 10000);   // (a chunk as it was read: 0, loaded or not - flying around changes nothing)   // (about a millisecond a frame)
        BgSpent(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - rt0).count());
        if (rooms.listChanged && !playMode) { rooms.listChanged = false; SaveRooms(); }
        if (playMode) { RoomsInPlay(); UpdateSpawnFanfare(); }
    }

void App::QueueRoomReveal(uint32_t id, bool own) {
        const RoomSet::Live* L = rooms.liveOf(id); if (!L || L->shape.empty()) return;
        RoomReveal r; r.id = id; r.own = own; r.cells.reserve(L->shape.cells); L->shape.forEach([&](int x, int y, int z) { r.cells.push_back({ x, y, z }); });
        {   // a pulse from its camera: nearest first, as fast as the pulse travels
            const WorldObject* cam = CameraOf(id); r.from = cam ? cam->pos : player.feet; r.t0 = MapClock();
            auto d2 = [&](const I3& c) { double dx = c.x + 0.5 - r.from.x, dy = c.y + 0.5 - r.from.y, dz = c.z + 0.5 - r.from.z; return dx * dx + dy * dy + dz * dz; };
            std::sort(r.cells.begin(), r.cells.end(), [&](const I3& a, const I3& b) { return d2(a) < d2(b); });
            double farthest = r.cells.empty() ? 0 : std::sqrt(d2(r.cells.back()));
            pulseFrom = r.from; pulseT0 = r.t0; pulseEnd = r.t0 + farthest / PULSE_SPEED + 0.6;
        }
        SeenMap& m = Seen(); for (uint32_t d : L->shape.doorObjs) if (d) m.doors.insert(d);   // its doors show on the map too
        roomReveals.push_back(std::move(r));
    }

void App::UpdateRoomReveals() {   // the walls, floor and ceiling around a room's air go on the map (a bit each frame: no stutter)
        if (roomReveals.empty() || !world) return;
        SeenMap& m = Seen(); double now = MapClock(); size_t budget = 20000;
        while (!roomReveals.empty() && budget) {
            RoomReveal& r = roomReveals.front(); const RoomSet::Live* L = rooms.liveOf(r.id);
            double reach = r.t0 < 0 ? 1e30 : (now - r.t0) * PULSE_SPEED;   // (a pulse: only as far as it has travelled)
            for (; r.at < r.cells.size() && budget; r.at++, budget--) {
                I3 c = r.cells[r.at];
                if (r.t0 >= 0) { double dx = c.x + 0.5 - r.from.x, dy = c.y + 0.5 - r.from.y, dz = c.z + 0.5 - r.from.z; if (dx * dx + dy * dy + dz * dz > reach * reach) break; }
                for (const auto& d : { I3{ 1, 0, 0 }, I3{ -1, 0, 0 }, I3{ 0, 1, 0 }, I3{ 0, -1, 0 }, I3{ 0, 0, 1 }, I3{ 0, 0, -1 } }) {
                    int x = c.x + d.x, y = c.y + d.y, z = c.z + d.z;
                    if (L && L->shape.has(x, y, z)) continue;
                    BlockId v = world->get(x, y, z); if (v == AIR) continue;
                    const BlockDef& bd = reg.get(v); if (bd.liquid || !bd.solid) continue;
                    m.mark(x, y, z, now, r.own);
                }
            }
            if (r.at >= r.cells.size()) roomReveals.pop_front();
            else if (r.t0 >= 0) break;   // (the pulse goes on next frame)
        }
    }

void App::RoomsInPlay() {
        if (loadingOn || bootOn) return;   // (walking in: once you can move - its name and music after the boot-up)
        uint32_t r = play.dead() ? curRoom : RoomHere();
        if (r == curRoom) return;
        curRoom = r; if (!r) return;
        const RoomDef* d = rooms.list.find(r); if (!d) return;
        if (!RoomRevealed(r)) { evRun.flags.insert(RoomFlag("roomseen", r)); QueueRoomReveal(r, true); }   // the map: all of it, at once
        if (d->showName) { roomNameText = d->label(); roomNameAt = uiClock; }
        if (playerSounds.spawnWaits && uiClock < spawnUntil) { roomMusicLater = r; return; }   // (Samus' fanfare first)
        ApplyRoomMusic(d);
    }

void App::ApplyRoomMusic(const RoomDef* d) {
        if (!d || !bossSealed.empty()) return;   // (not during a boss fight: its own music)
        if (d->musicMode == 1 && !d->music.empty()) PlayMusic(d->music, d->musicFade);
        else if (d->musicMode == 2) StopMusic(d->musicFade);
    }

void App::SpawnFanfare() {
        if (loadingOn) { fanfareLater = true; return; }   // (after the loading screen, with the boot-up)
        roomMusicLater = 0; spawnUntil = -1;
        const SoundUse& s = playerSounds.spawnMusic; if (s.empty()) return;
        StopMusic(0.2f); StopSounds(TAG_SPAWNFAN);
        if (!PlaySoundIn(SND_MUSIC, s, 1, nullptr, TAG_SPAWNFAN, false)) return;
        float sec = SoundSeconds(s.file); if (s.length > 0) sec = std::min(sec, s.length);
        spawnUntil = uiClock + sec / std::max(0.1f, s.pitch);
    }

void App::BeginLoading(bool boot) {
        loadingOn = true; bootOn = false; loadBoot = boot && screens.bootOn; loadStep = 0; loadStable = 0; loadT = loadStepT = 0; loadLastLoaded = 0; loadFrac = loadShown = 0;
        for (LshSlot& sl : lshSlots) sl.staticOk = false;   // (every lamp's shadow baked fresh)
    }

void App::FinishLoading() {
        loadingOn = false;
        if (loadBoot && BootLen() > 0.05) { bootOn = true; bootT = 0; }
        if (fanfareLater) { fanfareLater = false; SpawnFanfare(); }
    }

void App::UpdateLoading(double dt) {
        if (!playMode && !bench.loading) { loadingOn = bootOn = false; return; }   // (the editor: only the benchmark loads)
        if (bootOn) { bootT += dt; if (bootT >= BootLen() + 0.2) bootOn = false; return; }
        if (!loadingOn) return;
        loadT += dt; loadStepT += dt;
        I3 pc = chunkOf(ifloor(player.feet.x), ifloor(player.feet.y), ifloor(player.feet.z));
        auto ease = [](double t) { return (float)(1 - std::exp(-t)); };
        switch (loadStep) {
        case 0: {   // the world around you: read, and built into meshes
            world->stream(pc, settings.renderDistance, settings.verticalDistance, 256);
            size_t n = world->loadedCount(); bool settled = n == loadLastLoaded && world->dirty.empty() && workers->pending() == 0 && meshWait.empty(); loadLastLoaded = n;
            loadStable = settled ? loadStable + 1 : 0;
            loadWhat = "Reading the world: " + std::to_string(n) + " chunks"; loadFrac = 0.02f + 0.3f * ease(loadStepT / 2);
            if (loadStable > 8 || loadStepT > 45) NextLoadStep();
            break; }
        case 1:   // the far copies
            if (settings.distantDetail <= 0) { NextLoadStep(); break; }
            loadWhat = "Distant detail"; loadFrac = 0.32f + 0.1f * ease(loadStepT);
            { size_t left = lodQueue.size() - std::min(lodQueuePos, lodQueue.size()) + lodSumBusy.size(), dirty = (size_t)std::max(0, lodWaiting);
              loadWhat = "Distant detail: " + std::to_string(left) + " chunks, " + std::to_string(dirty) + " groups to go";
              if (LodIdle()) loadStable++; else loadStable = 0; }
            if (loadStable > 5 || loadStepT > 60) NextLoadStep();
            break;
        case 2: {   // the rooms (all of them: the map, their lights and music)
            int n = 0; for (const RoomDef& d : rooms.list.rooms) { const RoomSet::Live* L = rooms.liveOf(d.id); if (L && !L->shape.empty()) n++; }
            loadWhat = "Finding the rooms: " + std::to_string(n); loadFrac = 0.42f + 0.13f * ease(loadStepT);
            loadStable = rooms.busy() ? 0 : loadStable + 1;
            if (loadStable > 30 || loadStepT > 30) NextLoadStep();
            break; }
        case 3: {   // the ambient lights fill their rooms
            int all = 0, done = 0;
            for (const WorldObject& o : objects) if (o.kind == ObjKind::Ambient) { all++; auto it = ambRt.find(o.id); if (it != ambRt.end() && it->second.pos.x == o.pos.x && it->second.pos.y == o.pos.y && it->second.pos.z == o.pos.z && !(ambBusy && ambJobId == o.id)) done++; }
            loadWhat = "Ambient lights: " + std::to_string(done) + " / " + std::to_string(all); loadFrac = 0.55f + 0.1f * (all ? (float)done / all : 1.f);
            loadStable = (done >= all && !ambBusy) ? loadStable + 1 : 0;
            if (loadStable > 3 || loadStepT > 30) NextLoadStep();
            break; }
        case 4: {   // every lamp's shadow, baked one after another
            int all = 0, ok = 0; lampShadowProgress(lshSlots, ok, all);
            loadLampsAll = all; loadLampsDone = ok;
            loadWhat = all ? "Baking lamp shadows: " + std::to_string(ok) + " / " + std::to_string(all) : "Lamp shadows"; loadFrac = 0.65f + 0.3f * (all ? (float)ok / all : 1.f);
            loadStable = (loadStepT > 0.4 && ok >= all) ? loadStable + 1 : 0;
            if (loadStable > 3 || loadStepT > 40) NextLoadStep();
            break; }
        default:   // the light settling in (probes, the fog), then in
            loadWhat = "Light"; loadFrac = 0.95f + 0.05f * (float)std::min(1.0, loadStepT / 0.8);
            if (loadStepT > 0.8) FinishLoading();
            break;
        }
    }

void App::DrawLoading(ImDrawList* dl, float vx, float vy, float cw, float ch) {   // the loading screen: black, LOADING, a bar, what is happening, a light for each lamp as its shadow bakes
        float ui = settings.uiScale; loadShown += (std::max(loadShown, loadFrac) - loadShown) * 0.25f;
        dl->AddRectFilled(ImVec2(vx, vy), ImVec2(vx + cw, vy + ch), IM_COL32(0, 0, 0, 255));
        ImFont* f = ImGui::GetFont(); ImVec2 c(vx + cw * 0.5f, vy + ch * 0.52f);
        const char* title = "L O A D I N G"; float ts = 30 * ui; ImVec2 tz = f->CalcTextSizeA(ts, FLT_MAX, 0, title);
        float pulse = 0.75f + 0.25f * (float)std::sin(uiClock * 3);
        dl->AddText(f, ts, ImVec2(c.x - tz.x * 0.5f, c.y - 70 * ui), IM_COL32(110, 220, 255, (int)(230 * pulse)), title);
        float bw = std::min(520 * ui, cw * 0.6f), bh = 6 * ui; ImVec2 b0(c.x - bw * 0.5f, c.y - 10 * ui), b1(c.x + bw * 0.5f, b0.y + bh);
        float fr = std::clamp(loadShown, 0.f, 1.f);
        dl->AddRect(ImVec2(b0.x - 3, b0.y - 3), ImVec2(b1.x + 3, b1.y + 3), IM_COL32(60, 150, 200, 160), 2, 1.2f * ui, 0);
        dl->AddRectFilled(ImVec2(b0.x, b0.y - 2 * ui), ImVec2(b0.x + bw * fr, b1.y + 2 * ui), IM_COL32(110, 220, 255, 40), 2);
        dl->AddRectFilled(b0, ImVec2(b0.x + bw * fr, b1.y), IM_COL32(110, 220, 255, 230), 1);
        ImVec2 wz = ImGui::CalcTextSize(loadWhat.c_str()); dl->AddText(ImVec2(c.x - wz.x * 0.5f, b1.y + 14 * ui), IM_COL32(170, 215, 240, 220), loadWhat.c_str());
        if (loadStep >= 4 && loadLampsAll > 0) {   // a little light for every lamp, coming on as its shadow is baked
            int per = std::min(loadLampsAll, 32); float s = 9 * ui, gap = 5 * ui, w = per * (s + gap) - gap;
            for (int i = 0; i < loadLampsAll; i++) {
                int r = i / per, k = i % per; ImVec2 p(c.x - w * 0.5f + k * (s + gap), b1.y + 44 * ui + r * (s + gap)); bool on = i < loadLampsDone;
                if (on) dl->AddRectFilled(ImVec2(p.x - 2, p.y - 2), ImVec2(p.x + s + 2, p.y + s + 2), IM_COL32(255, 220, 140, 60), 3);
                dl->AddRectFilled(p, ImVec2(p.x + s, p.y + s), on ? IM_COL32(255, 228, 160, 255) : IM_COL32(40, 50, 60, 255), 2);
            }
        }
    }

float App::BootPhase(int k) const {   // the boot-up: how far step k is (0 helmet, 1 outlines, 2 colour, 3 HUD): 0..1
        if (!bootOn) return 1;
        const float len[4] = { screens.bootHelmet, screens.bootWire, screens.bootColor, screens.bootHud }; double t = bootT;
        for (int i = 0; i < k; i++) t -= std::max(0.f, len[i]);
        return len[k] <= 0.01f ? (t >= 0 ? 1.f : 0.f) : (float)std::clamp(t / len[k], 0.0, 1.0);
    }

void App::UpdateSpawnFanfare() {
        if (roomMusicLater && uiClock >= spawnUntil) { uint32_t r = roomMusicLater; roomMusicLater = 0; if (r == curRoom) ApplyRoomMusic(rooms.list.find(r)); }
    }

void App::DrawRoomName(ImDrawList* dl, float vx, float vy, float cw) {   // a room's name as you walk in (like Prime: fades in, stays, fades out)
        double t = uiClock - roomNameAt; if (!playMode || t < 0 || t > 3.4 || roomNameText.empty()) return;
        float a = (float)std::min({ 1.0, t / 0.35, (3.4 - t) / 0.6 }); float ui = settings.uiScale;
        ImFont* f = ImGui::GetFont(); float size = 26 * ui; ImVec2 ts = f->CalcTextSizeA(size, FLT_MAX, 0, roomNameText.c_str());
        ImVec2 p(vx + (cw - ts.x) * 0.5f, vy + 96 * ui);
        dl->AddRectFilled(ImVec2(p.x - 18 * ui, p.y - 6 * ui), ImVec2(p.x + ts.x + 18 * ui, p.y + ts.y + 6 * ui), IM_COL32(0, 10, 18, (int)(120 * a)), 4 * ui);
        dl->AddLine(ImVec2(p.x - 18 * ui, p.y + ts.y + 6 * ui), ImVec2(p.x + ts.x + 18 * ui, p.y + ts.y + 6 * ui), IM_COL32(96, 200, 255, (int)(200 * a)), 1.5f * ui);
        dl->AddText(f, size, p, IM_COL32(210, 240, 255, (int)(240 * a)), roomNameText.c_str());
    }

void App::DrawRoomsInWorld(ImDrawList* dl) {   // the editor: each room's box and name, in its colour
        if (playMode || !roomsOpenW || !world) return;
        if (roomSel >= 0 && roomSel < (int)rooms.list.rooms.size()) { const RoomSet::Live* L = rooms.liveOf(rooms.list.rooms[roomSel].id); if (L && L->leak) DrawLeak(dl, L->leakPath, L->gaps, L->leakAt); }
        if (leakShow >= 0 && leakShow < (int)rooms.leaks.size()) { const RoomSet::Leak& lk = rooms.leaks[leakShow]; DrawLeak(dl, lk.path, lk.gaps, lk.at); }
        if (!showRooms) return;
        for (int i = 0; i < (int)rooms.list.rooms.size(); i++) {
            const RoomDef& d = rooms.list.rooms[i]; const RoomSet::Live* L = rooms.liveOf(d.id);
            ImU32 col = IM_COL32((d.color >> 16) & 255, (d.color >> 8) & 255, d.color & 255, i == roomSel ? 255 : 150);
            auto boxLines = [&](I3 lo, I3 hi) {
                V3 c[8]; for (int k = 0; k < 8; k++) c[k] = { (double)((k & 1) ? hi.x + 1 : lo.x), (double)((k & 2) ? hi.y + 1 : lo.y), (double)((k & 4) ? hi.z + 1 : lo.z) };
                const int e[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
                for (auto& k : e) Line3D(dl, c[k[0]], c[k[1]], col);
            };
            if (d.marked()) for (const auto& b : d.boxes) boxLines(b.first, b.second);
            else if (L && !L->shape.empty() && (i == roomSel || L->shape.cells < 400000)) boxLines(L->shape.lo, L->shape.hi);
            ImVec2 sp; V3 at{ d.anchor.x + 0.5, d.anchor.y + 1.5, d.anchor.z + 0.5 };
            if (L && !L->shape.empty() && !d.marked()) at = { (L->shape.lo.x + L->shape.hi.x + 1) * 0.5, L->shape.lo.y + 2.0, (L->shape.lo.z + L->shape.hi.z + 1) * 0.5 };
            V3 dc = at - camPos; if (dc.x * dc.x + dc.y * dc.y + dc.z * dc.z > 160 * 160) continue;
            if (Project(at, sp)) { std::string t = d.label(); ImVec2 ts = ImGui::CalcTextSize(t.c_str()); dl->AddRectFilled(ImVec2(sp.x - ts.x * 0.5f - 4, sp.y - 2), ImVec2(sp.x + ts.x * 0.5f + 4, sp.y + ts.y + 2), IM_COL32(0, 0, 0, 140), 3); dl->AddText(ImVec2(sp.x - ts.x * 0.5f, sp.y), col | IM_COL32(0, 0, 0, 255), t.c_str()); }
        }
    }

BlockId App::HoleFiller(I3 c) const {   // what to fill a hole with: the block most of its neighbours are made of (sides first)
        std::map<BlockId, int> n;
        for (const auto& d : { I3{ 1, 0, 0 }, I3{ -1, 0, 0 }, I3{ 0, 0, 1 }, I3{ 0, 0, -1 }, I3{ 0, 1, 0 }, I3{ 0, -1, 0 } }) {
            BlockId v = world->get(c.x + d.x, c.y + d.y, c.z + d.z); if (v == AIR) continue; const BlockDef& bd = reg.get(v); if (bd.liquid || !bd.solid) continue;
            n[v] += d.y == 0 ? 2 : 1;
        }
        BlockId best = AIR; int bn = 0; for (auto& kv : n) if (kv.second > bn) { bn = kv.second; best = kv.first; }
        return best;
    }

void App::FillHole(I3 c) {
        BlockId was = world->get(c.x, c.y, c.z), f = HoleFiller(c); if (f == AIR) { Toast("Nothing around it to fill it with"); return; }
        world->set(c.x, c.y, c.z, f); history.push({ { c.x, c.y, c.z, was, f } }); rooms.edited();
        Toast("Hole filled with " + reg.get(f).name + " (Ctrl+Z undoes it)");
    }

void App::LeakUI(const char* id, int leak, I3 at, const std::vector<I3>& gaps, bool roofless) {   // where a room's air gets out, its holes: go there, fill them
        ImGui::PushID(id);
        if (roofless) ImGui::TextWrapped("It has no roof: its air goes up into the sky at %d %d %d (the red line). If it should have a roof, look there.", at.x, at.y, at.z);
        else ImGui::TextWrapped("It is not closed: its air gets out %s at %d %d %d. The red line shows the way.", leak == 2 ? "(it is too big: more than a room)" : leak == 4 ? "(into chunks that are not loaded)" : "to the sky", at.x, at.y, at.z);
        if (ImGui::SmallButton("Go to where it gets out")) GoNear(at);
        for (size_t i = 0; i < gaps.size(); i++) {
            ImGui::PushID((int)i); const I3& g = gaps[i];
            ImGui::TextColored(ImVec4(1, 0.45f, 0.4f, 1), "A hole at %d %d %d", g.x, g.y, g.z);
            ImGui::SameLine(); if (ImGui::SmallButton("Go to it")) GoNear(g);
            ImGui::SameLine(); if (ImGui::SmallButton("Fill it")) FillHole(g);
            if (ImGui::IsItemHovered()) { BlockId f = HoleFiller(g); ImGui::SetTooltip("Puts %s there (what is around it)", f ? reg.get(f).name.c_str() : "nothing"); }
            ImGui::PopID();
        }
        if (gaps.empty() && !roofless) ImGui::TextDisabled("(no single-block hole on the way: a bigger opening, or the room is open on purpose)");
        ImGui::PopID();
    }

void App::DrawLeak(ImDrawList* dl, const std::vector<I3>& path, const std::vector<I3>& gaps, I3 at) {
        size_t n = path.size(), step = std::max<size_t>(1, n / 1500);
        for (size_t i = step; i < n; i += step) {
            const I3& a = path[i - step]; const I3& b = path[i]; float t = (float)i / std::max<size_t>(1, n - 1);
            Line3D(dl, { a.x + 0.5, a.y + 0.5, a.z + 0.5 }, { b.x + 0.5, b.y + 0.5, b.z + 0.5 }, IM_COL32(255, (int)(200 * (1 - t)), 60, 230));
        }
        for (const I3& g : gaps) {
            V3 c[8]; for (int k = 0; k < 8; k++) c[k] = { g.x + ((k & 1) ? 1.05 : -0.05), g.y + ((k & 2) ? 1.05 : -0.05), g.z + ((k & 4) ? 1.05 : -0.05) };
            const int e[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
            for (auto& k : e) Line3D(dl, c[k[0]], c[k[1]], IM_COL32(255, 60, 60, 255));
            ImVec2 sp; if (Project({ g.x + 0.5, g.y + 1.3, g.z + 0.5 }, sp)) dl->AddText(ImVec2(sp.x - 14, sp.y - 14), IM_COL32(255, 90, 90, 255), "hole");
        }
        ImVec2 sp; if (Project({ at.x + 0.5, at.y + 0.5, at.z + 0.5 }, sp)) dl->AddText(ImVec2(sp.x - 40, sp.y - 14), IM_COL32(255, 200, 80, 255), "air gets out");
    }

std::string App::RoomStatus(const RoomDef& d) const {
        const RoomSet::Live* L = rooms.liveOf(d.id);
        if (!L || !L->searched) return "searching ...";
        if (L->joined) { const RoomDef* o = rooms.list.find(L->joined); return "one room with " + (o ? o->label() : std::string("another")); }
        if (L->open) return d.marked() ? "no air in its boxes" : L->gaps.empty() ? "not closed (its air gets out)" : "not closed: a hole lets its air out";
        if (L->shape.empty()) return "waiting for its chunks";
        char b[96]; std::snprintf(b, sizeof b, "%zu blocks%s%s", L->shape.cells, L->shape.roofless ? ", no roof" : "", d.marked() ? ", marked" : ""); return b;
    }

void App::RoomsWindow() {
        if (!roomsOpenW) return;
        float ui = settings.uiScale;
        ImGui::SetNextWindowSize(ImVec2(620 * ui, 680 * ui), ImGuiCond_FirstUseEver);
        if (focusRooms) { ImGui::SetNextWindowFocus(); focusRooms = false; }
        if (!ImGui::Begin("Rooms", &roomsOpenW)) { ImGui::End(); return; }
        if (!world) { ImGui::TextDisabled("Open a world first."); ImGui::End(); return; }
        bool ch = false;
        Hint("Rooms come from map cameras: the air closed in by walls and doors (a door is where a room ends) around each map camera. A room without a roof goes by its floor, up to the top of its walls. Each room has a name, its own ambient light and music. The map needs no rooms: walking into chunks puts them on the map.");
        { int n = 0; for (const RoomDef& d : rooms.list.rooms) { const RoomSet::Live* L = rooms.liveOf(d.id); if (L && !L->shape.empty()) n++; }
          ImGui::Text("%d room%s", n, n == 1 ? "" : "s"); if (rooms.busy()) { ImGui::SameLine(); ImGui::TextDisabled("   %s", rooms.busyText().c_str()); } }
        { uint32_t here = RoomHere(); const RoomDef* h = rooms.list.find(here); ImGui::TextDisabled("You are in: %s", h ? h->label().c_str() : "no room (the outside)");
          if (h) { ImGui::SameLine(); if (ImGui::SmallButton("Pick it")) for (int i = 0; i < (int)rooms.list.rooms.size(); i++) if (rooms.list.rooms[i].id == here) roomSel = i; } }
        ImGui::Checkbox("Show the rooms in the world", &showRooms);
        ImGui::SameLine(); if (ImGui::Button("Search again")) rooms.researchAll();
        {   // rooms found by themselves before (around you, beside doors): the ones nobody touched can go - a map camera's room comes back by itself
            auto untouched = [](const RoomDef& d) { return d.name.empty() && !d.marked() && !d.ambOn && d.musicMode == 0 && !d.open; };
            int n = 0; for (const RoomDef& d : rooms.list.rooms) n += untouched(d);
            if (n > 0) {
                if (ImGui::Button(("Remove " + std::to_string(n) + " unnamed room" + (n == 1 ? "" : "s")).c_str())) {
                    rooms.list.rooms.erase(std::remove_if(rooms.list.rooms.begin(), rooms.list.rooms.end(), untouched), rooms.list.rooms.end());
                    rooms.forget(); roomPeek.clear(); roomSel = -1; SaveRooms(); Toast("Removed " + std::to_string(n) + " unnamed rooms - rooms with a map camera come back by themselves");
                }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Rooms with no name, no boxes, no ambient light, no music and not \"open\" - the ones found by themselves around you and beside doors.\nRooms only come from map cameras now; a room with a map camera in it is found again by itself (as a new room).");
            }
        }
        if (ImGui::Button("Add a room edge")) {   // an invisible wall only rooms see, in front of you
            WorldObject o; o.id = nextObjId++; o.model = "@zone"; ApplyPreset(o); o.trigger.action = TriggerAction::RoomEdge; o.trigger.text.clear(); o.trigger.once = false;
            o.name = UniqueObjectName("Room edge"); o.folder = "Room edges"; o.size = { 8, 8, 1 };
            V3 f{ std::sin(player.yaw), 0, std::cos(player.yaw) }; I3 c = RoomProbe();
            o.pos = { std::floor(c.x + f.x * 6) + 0.5, (double)c.y - 1, std::floor(c.z + f.z * 6) + 0.5 };
            objects.push_back(o); sel = Sel::Object; selIndex = (int)objects.size() - 1; SaveObjectsNow(); Toast("Placed a room edge: size and turn it in the object panel");
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("An invisible box only rooms see - a wall for them. Put it across an open side to close a room there.\n(It is a trigger zone set to \"Room edge\": nothing happens when you walk through it.)");
        Prop("No roof: walls at least"); ImGui::SetNextItemWidth(160 * ui); if (ImGui::SliderInt("##rband", &rooms.list.band, 1, 8, "%d blocks high")) { ch = true; rooms.researchAll(); }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("A room without a roof is closed in by walls at least this high (lower ones you can jump over:\nthey don't split rooms).");
        ImGui::SameLine(); ImGui::Checkbox("3D view", &rvOn);
        if (rvOn) {
            if (roomSel >= 0 && roomSel < (int)rooms.list.rooms.size()) { if (ImGui::SmallButton("Look at the picked room")) RoomViewCenterOn(rooms.list.rooms[roomSel].id); ImGui::SameLine(); }
            if (ImGui::SmallButton("Look at where I am")) { I3 c = RoomProbe(); rvCenter = { c.x + 0.5, c.y + 0.5, c.z + 0.5 }; }
            RoomViewUI(std::max(160.f, ImGui::GetContentRegionAvail().y * 0.48f));
        }
        {   // door sides that aren't closed: a room that should be (a hole?), or just the outside
            int n = 0; for (const auto& lk : rooms.leaks) n += lk.gaps.empty() ? 0 : 1;
            std::string hdr = "Not closed beside doors (" + std::to_string(rooms.leaks.size()) + (n ? ", " + std::to_string(n) + " with holes" : std::string()) + ")###leaks";
            if (false && !rooms.leaks.empty() && ImGui::CollapsingHeader(hdr.c_str())) {   // (door sides are not searched any more: only map cameras find rooms)
                Hint("Beside these doors the air gets out to the sky, so there is no room there. Fine if that side is the outside; if it should be a room, the red line shows the way out (pick Show) and the holes on it can be filled.");
                std::vector<CookDoor> drs = CookDoors();
                for (int i = 0; i < (int)rooms.leaks.size(); i++) {
                    const RoomSet::Leak& lk = rooms.leaks[i]; ImGui::PushID(i);
                    std::string dn = "a door"; for (const CookDoor& d : drs) if (std::abs(lk.seed.x - (d.lo.x + d.hi.x) / 2) <= 2 && std::abs(lk.seed.z - (d.lo.z + d.hi.z) / 2) <= 2 && lk.seed.y >= d.lo.y - 1 && lk.seed.y <= d.hi.y) dn = d.name;
                    bool on = leakShow == i; if (ImGui::Checkbox("Show", &on)) leakShow = on ? i : -1;
                    ImGui::SameLine(); ImGui::Text("beside %s: out at %d %d %d%s", dn.c_str(), lk.at.x, lk.at.y, lk.at.z, lk.gaps.empty() ? "" : "");
                    if (!lk.gaps.empty()) { ImGui::SameLine(); ImGui::TextColored(ImVec4(1, 0.45f, 0.4f, 1), "%d hole%s", (int)lk.gaps.size(), lk.gaps.size() == 1 ? "" : "s"); }
                    if (on) { ImGui::Indent(); LeakUI("dleak", lk.leak, lk.at, lk.gaps, false); ImGui::Unindent(); }
                    ImGui::PopID();
                }
            }
        }
        ImGui::Separator();
        if (ImGui::BeginTable("rooms", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV)) {
            ImGui::TableSetupColumn("list", ImGuiTableColumnFlags_WidthStretch, 0.8f); ImGui::TableSetupColumn("room", ImGuiTableColumnFlags_WidthStretch, 1.2f);
            ImGui::TableNextColumn();
            ImGui::BeginChild("##rlist", ImVec2(0, 0));
            for (int i = 0; i < (int)rooms.list.rooms.size(); i++) {
                const RoomDef& d = rooms.list.rooms[i]; ImGui::PushID((int)d.id);
                ImVec2 p = ImGui::GetCursorScreenPos(); float hh = ImGui::GetTextLineHeight();
                ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, p.y + 2), ImVec2(p.x + hh - 4, p.y + hh - 2), IM_COL32((d.color >> 16) & 255, (d.color >> 8) & 255, d.color & 255, 255), 2);
                ImGui::SetCursorScreenPos(ImVec2(p.x + hh + 2, p.y));
                if (ImGui::Selectable(d.label().c_str(), roomSel == i)) roomSel = i;
                ImGui::SameLine(); ImGui::TextDisabled("%s", RoomStatus(d).c_str());
                ImGui::PopID();
            }
            if (rooms.list.rooms.empty()) ImGui::TextDisabled("None yet: rooms are found beside doors\nand where you fly (give it a moment).");
            ImGui::EndChild();
            ImGui::TableNextColumn();
            ImGui::BeginChild("##rroom", ImVec2(0, 0));
            if (roomSel >= 0 && roomSel < (int)rooms.list.rooms.size()) {
                RoomDef& d = rooms.list.rooms[roomSel]; const RoomSet::Live* L = rooms.liveOf(d.id);
                ImGui::SeparatorText(d.label().c_str());
                Prop("Name"); ch |= ImGui::InputTextWithHint("##rn", ("Room " + std::to_string(d.id)).c_str(), &d.name);
                { float c[3] = { ((d.color >> 16) & 255) / 255.f, ((d.color >> 8) & 255) / 255.f, (d.color & 255) / 255.f }; Prop("Colour");
                  if (ImGui::ColorEdit3("##rc", c, ImGuiColorEditFlags_NoInputs)) { d.color = ((uint32_t)(c[0] * 255 + 0.5f) << 16) | ((uint32_t)(c[1] * 255 + 0.5f) << 8) | (uint32_t)(c[2] * 255 + 0.5f); ch = true; } }
                Prop("Its name shows as you walk in"); ch |= ImGui::Checkbox("##rsn", &d.showName);
                if (!d.marked()) { Prop("Open room (outdoors)"); if (ImGui::Checkbox("##ropen", &d.open)) { ch = true; rooms.researchAll(); }
                  if (ImGui::IsItemHovered()) ImGui::SetTooltip("Searched with much bigger limits: up to 160 blocks over its ground, up to 1000 wide.\nFor outdoor areas like Talon Overworld (close open sides with room edges)."); }
                ImGui::TextDisabled("%s", RoomStatus(d).c_str());
                if (L && !L->shape.empty()) ImGui::TextDisabled("%d x %d x %d blocks, %zu door(s)", L->shape.hi.x - L->shape.lo.x + 1, L->shape.hi.y - L->shape.lo.y + 1, L->shape.hi.z - L->shape.lo.z + 1, L->shape.doors.size());
                if (L && L->leak && !d.marked()) LeakUI("rleak", L->leak, L->leakAt, L->gaps, !L->open);
                if (ImGui::Button("Go there")) { V3 at{ d.anchor.x + 0.5, (double)d.anchor.y, d.anchor.z + 0.5 }; if (L && !L->shape.empty() && !d.marked()) at = { (L->shape.lo.x + L->shape.hi.x + 1) * 0.5, (double)L->shape.lo.y, (L->shape.lo.z + L->shape.hi.z + 1) * 0.5 }; player.feet = at; player.flying = true; }
                ImGui::SameLine();
                if (d.marked()) {
                    if (ImGui::Button("Delete this room")) { rooms.list.rooms.erase(rooms.list.rooms.begin() + roomSel); roomSel = -1; ch = true; rooms.edited(); ImGui::EndChild(); ImGui::EndTable(); SaveRooms(); ImGui::End(); return; }
                } else {
                    if (ImGui::Button("Forget")) { rooms.list.rooms.erase(rooms.list.rooms.begin() + roomSel); roomSel = -1; ch = true; rooms.edited(); ImGui::EndChild(); ImGui::EndTable(); SaveRooms(); ImGui::End(); return; }
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Its name and settings go. If it is still a room it is found again (as a new one).");
                }
                if (d.marked()) {
                    ImGui::SeparatorText("Its boxes (blocks, both corners included)");
                    for (int b = 0; b < (int)d.boxes.size(); b++) {
                        ImGui::PushID(b); auto& bx = d.boxes[b];
                        int lo[3] = { bx.first.x, bx.first.y, bx.first.z }, hi[3] = { bx.second.x, bx.second.y, bx.second.z };
                        ImGui::SetNextItemWidth(-40 * ui); if (ImGui::DragInt3("##lo", lo, 0.2f)) { bx.first = { lo[0], lo[1], lo[2] }; ch = true; }
                        ImGui::SameLine(); ImGui::TextDisabled("from");
                        ImGui::SetNextItemWidth(-40 * ui); if (ImGui::DragInt3("##hi", hi, 0.2f)) { bx.second = { hi[0], hi[1], hi[2] }; ch = true; }
                        ImGui::SameLine(); ImGui::TextDisabled("to");
                        if (bx.first.x > bx.second.x) std::swap(bx.first.x, bx.second.x); if (bx.first.y > bx.second.y) std::swap(bx.first.y, bx.second.y); if (bx.first.z > bx.second.z) std::swap(bx.first.z, bx.second.z);
                        if (d.boxes.size() > 1 && ImGui::SmallButton("Remove this box")) { d.boxes.erase(d.boxes.begin() + b); ch = true; ImGui::PopID(); break; }
                        ImGui::PopID();
                    }
                    if (ImGui::SmallButton("Add a box around me")) { I3 c = RoomProbe(); d.boxes.push_back({ { c.x - 3, c.y - 1, c.z - 3 }, { c.x + 3, c.y + 3, c.z + 3 } }); ch = true; }
                    ImGui::SameLine(); if (ImGui::SmallButton("Grow the first box to me")) { I3 c = RoomProbe(); auto& bx = d.boxes[0]; bx.first = { std::min(bx.first.x, c.x), std::min(bx.first.y, c.y - 1), std::min(bx.first.z, c.z) }; bx.second = { std::max(bx.second.x, c.x), std::max(bx.second.y, c.y), std::max(bx.second.z, c.z) }; ch = true; }
                }
                ImGui::SeparatorText("Ambient light");
                Prop("Its own ambient light"); ch |= ImGui::Checkbox("##ramb", &d.ambOn);
                if (d.ambOn) ch |= AmbientSettingsUI(d.amb, true);
                else ImGui::TextDisabled("(off: the sky's light, or an ambient light object in it)");
                ImGui::SeparatorText("Music");
                { const char* mm[] = { "Keep what is playing", "Play this (it loops)", "Silence" }; Prop("When you walk in"); ImGui::SetNextItemWidth(-1); ch |= ImGui::Combo("##rmm", &d.musicMode, mm, 3); }
                if (d.musicMode == 1) { Prop("Music"); ch |= MusicEdit("##rmus", d.music); }
                if (d.musicMode != 0) { Prop("Fades over"); ImGui::SetNextItemWidth(-1); ch |= ImGui::SliderFloat("##rmf", &d.musicFade, 0, 6, "%.1f s"); }
                Hint("The music of the Soundtrack list (Player > Soundtrack). The same piece in the next room just plays on. A boss fight's own music wins.");
            } else ImGui::TextDisabled("Pick a room on the left.");
            ImGui::EndChild();
            ImGui::EndTable();
        }
        if (ch) SaveRooms();
        ImGui::End();
    }

void App::UpdateLavaMap() {
        lavaAge += frameDt; if (!world || settings.lavaLight <= 0) { lavaAny = false; return; }
        I3 cb{ ifloor(camPos.x), ifloor(camPos.y), ifloor(camPos.z) };
        bool moved = std::abs(cb.x - lavaAt.x - LAVAN / 2) > 8 || std::abs(cb.z - lavaAt.z - LAVAN / 2) > 8 || std::abs(cb.y - lavaBase) > 4;
        if (!moved && lavaAge < (lavaAny ? 0.5 : 2.0)) return;
        lavaAge = 0; lavaAt = { cb.x - LAVAN / 2, 0, cb.z - LAVAN / 2 }; lavaBase = cb.y;
        if (!lavaTex) {
            D3D11_TEXTURE2D_DESC d{}; d.Width = d.Height = LAVAN; d.MipLevels = 0; d.ArraySize = 1; d.Format = DXGI_FORMAT_R16G16B16A16_FLOAT; d.SampleDesc.Count = 1;
            d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET; d.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
            HR(dev->CreateTexture2D(&d, nullptr, &lavaTex)); HR(dev->CreateShaderResourceView(lavaTex.Get(), nullptr, &lavaSRV));
        }
        int y0 = lavaBase - 40, y1 = lavaBase + 16;
        {   // nothing changed (no chunk with lava changed, not moved): keep it
            uint64_t sig = 1469598103934665603ull ^ (uint64_t)(lavaAt.x * 73856093) ^ (uint64_t)(lavaAt.z * 19349663) ^ (uint64_t)(lavaBase * 83492791);
            for (int cz = floorDiv(lavaAt.z, CS); cz <= floorDiv(lavaAt.z + LAVAN - 1, CS); cz++) for (int cx = floorDiv(lavaAt.x, CS); cx <= floorDiv(lavaAt.x + LAVAN - 1, CS); cx++)
                for (int cy = floorDiv(y1, CS); cy >= floorDiv(y0, CS); cy--) { const Chunk* ch = world->chunk({ cx, cy, cz }); if (ch && ch->emitters) sig = (sig ^ (ch->version + 1) ^ ((uint64_t)(cx * 31 + cz * 977 + cy * 7919) << 20)) * 1099511628211ull; }
            if (!moved && sig == lavaSig) return;
            lavaSig = sig;
        }
        lavaPx.assign((size_t)LAVAN * LAVAN * 4, 0); bool any = false;
        const uint16_t one = DirectX::PackedVector::XMConvertFloatToHalf(1.f);
        for (int cz = floorDiv(lavaAt.z, CS); cz <= floorDiv(lavaAt.z + LAVAN - 1, CS); cz++)
            for (int cx = floorDiv(lavaAt.x, CS); cx <= floorDiv(lavaAt.x + LAVAN - 1, CS); cx++)
                for (int cy = floorDiv(y1, CS); cy >= floorDiv(y0, CS); cy--) {
                    const Chunk* ch = world->chunk({ cx, cy, cz }); if (!ch || !ch->emitters) continue;
                    LavaTops& lt = lavaTops[I3{ cx, cy, cz }];   // (each chunk's lava tops, worked out once per change)
                    if (!lt.have || lt.ver != ch->version) {
                        lt.have = true; lt.ver = ch->version;
                        for (int lz = 0; lz < CS; lz++) for (int lx = 0; lx < CS; lx++) {
                            int8_t t = -1;
                            for (int ly = CS - 1; ly >= 0; ly--) { BlockId v = ch->get(lx, ly, lz); if (v != AIR && (soakOf(v) == 2 || reg.get(v).liquid == 2)) { t = (int8_t)ly; break; } }
                            lt.top[lz * CS + lx] = t;
                        }
                    }
                    for (int lz = 0; lz < CS; lz++) for (int lx = 0; lx < CS; lx++) {
                        int t = lt.top[lz * CS + lx]; if (t < 0) continue;
                        int wy = cy * CS + t; if (wy < y0 || wy > y1) continue;
                        int mx = cx * CS + lx - lavaAt.x, mz = cz * CS + lz - lavaAt.z; if (mx < 0 || mz < 0 || mx >= LAVAN || mz >= LAVAN) continue;
                        uint16_t* o = &lavaPx[((size_t)mz * LAVAN + mx) * 4]; if (o[0]) continue;   // (a higher one is there already)
                        o[0] = one; o[1] = DirectX::PackedVector::XMConvertFloatToHalf((float)(wy + 0.9 - lavaBase)); o[3] = one; any = true;
                    }
                }
        lavaAny = any;
        ctx->UpdateSubresource(lavaTex.Get(), 0, nullptr, lavaPx.data(), LAVAN * 8, 0);
        ctx->GenerateMips(lavaSRV.Get());
    }

void App::CookFrame(const XMMATRIX& vp, FrameCB& fc) {   // each frame: which rooms show, and the cooked data for the shaders
        (void)fc;
        UpdateLavaMap();
        cookCB.lavaM[0] = (float)(lavaAt.x - camPos.x); cookCB.lavaM[1] = (float)(lavaAt.z - camPos.z); cookCB.lavaM[2] = (float)LAVAN; cookCB.lavaM[3] = lavaAny ? settings.lavaLight : 0.f;
        cookCB.lavaH[0] = (float)(lavaBase - camPos.y);
        cookCB.ambV[0] = (float)(ambVolOrigin.x - camPos.x); cookCB.ambV[1] = (float)(ambVolOrigin.y - camPos.y); cookCB.ambV[2] = (float)(ambVolOrigin.z - camPos.z);
        cookCB.ambS[0] = AMBX; cookCB.ambS[1] = AMBY; cookCB.ambS[2] = AMBZ; cookCB.ambS[3] = ambOn ? 1.f : 0.f;
        { ID3D11ShaderResourceView* av[2] = { ambOn ? ambObjSRV.Get() : nullptr, ambOn ? ambVolSRV.Get() : nullptr }; ctx->PSSetShaderResources(53, 2, av); }
        { ID3D11ShaderResourceView* lv = lavaAny ? lavaSRV.Get() : nullptr; ctx->PSSetShaderResources(51, 1, &lv); }
        cookCullOn = cookUse && cookHave && !cookChunkRooms.empty();
        cookCamRoom = cookHave ? cookRes.roomAt(ifloor(camPos.x), ifloor(camPos.y), ifloor(camPos.z)) : 0;
        if (cookCullOn) { XMFLOAT4X4 m; XMStoreFloat4x4(&m, vp); visibleRooms(cookRes, &m._11, camPos, cookVis); cookSeenRooms = 0; for (size_t k = 1; k < cookVis.size(); k++) cookSeenRooms += cookVis[k]; }
        cookLitOn = cookUse && cookLitHave && LampBlocks() > 0;
        CookCB& c = cookCB; std::memset(c.cook, 0, sizeof c.cook); std::memset(c.litO, 0, sizeof c.litO); std::memset(c.litS, 0, sizeof c.litS);
        int np = cookUse && cookCubeSRV ? std::min(cookProbesReady, 64) : 0;
        c.cook[0] = (float)np; c.cook[1] = cookLitOn ? 1.f : 0.f; c.cook[2] = 64; c.cook[3] = 96;   // reflections: real time to 64 blocks, the rooms' pictures from 96 on
        if (cookLitOn) {
            double H1 = CookLampFar(), H0 = H1 * 0.67;
            c.litO[0] = (float)(cookLitLo.x - camPos.x); c.litO[1] = (float)(cookLitLo.y - camPos.y); c.litO[2] = (float)(cookLitLo.z - camPos.z); c.litO[3] = (float)H0;
            c.litS[0] = (float)cookLitN.x; c.litS[1] = (float)cookLitN.y; c.litS[2] = (float)cookLitN.z; c.litS[3] = (float)H1;
        }
        for (int k = 0; k < np; k++) {
            const CookProbeInfo& p = cookProbes[k];
            c.pos[k][0] = (float)(p.pos.x - camPos.x); c.pos[k][1] = (float)(p.pos.y - camPos.y); c.pos[k][2] = (float)(p.pos.z - camPos.z); c.pos[k][3] = (float)PROBE_MIPS;
            c.lo[k][0] = (float)(p.lo.x - camPos.x); c.lo[k][1] = (float)(p.lo.y - camPos.y); c.lo[k][2] = (float)(p.lo.z - camPos.z);
            c.hi[k][0] = (float)(p.hi.x - camPos.x); c.hi[k][1] = (float)(p.hi.y - camPos.y); c.hi[k][2] = (float)(p.hi.z - camPos.z);
        }
        UploadCookCB();
        ID3D11ShaderResourceView* t3[3] = { np ? cookCubeSRV.Get() : nullptr, cookLitOn ? cookLitSRV.Get() : nullptr, cookLitOn ? cookDirSRV.Get() : nullptr };
        ctx->PSSetShaderResources(46, 3, t3);
    }

void App::StartProbeBake() {
        auto spots = probeSpots(cookRes, 64);
        cookProbes.clear(); cookProbesReady = 0; cookCubeSRV.Reset(); cookCubeTex.Reset();
        for (auto& sp : spots) { const CookRoom& rm = cookRes.rooms[sp.first - 1]; cookProbes.push_back({ sp.first, sp.second, rm.lo, rm.hi }); }
        if (cookProbes.empty() || playMode) return;
        cookProbePx.assign(cookProbes.size() * 6 * PROBE_RES * PROBE_RES * 4, 0);
        cookBake = CookBake{}; cookBake.on = true; cookBake.feet = player.feet; cookBake.yaw = player.yaw; cookBake.pitch = player.pitch;
    }

void App::FinishProbeBake(bool keep) {
        CookBake& B = cookBake; if (!B.on) return;
        B.on = false; player.feet = B.feet; player.yaw = B.yaw; player.pitch = B.pitch; player.vel = { 0, 0, 0 };
        if (!keep || cookProbes.empty()) { cookProbes.clear(); cookProbePx.clear(); return; }
        int n = (int)cookProbes.size();
        D3D11_TEXTURE2D_DESC d{}; d.Width = d.Height = PROBE_RES; d.MipLevels = PROBE_MIPS; d.ArraySize = 6 * n; d.Format = DXGI_FORMAT_R16G16B16A16_FLOAT; d.SampleDesc.Count = 1;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET; d.MiscFlags = D3D11_RESOURCE_MISC_TEXTURECUBE | D3D11_RESOURCE_MISC_GENERATE_MIPS;
        if (FAILED(dev->CreateTexture2D(&d, nullptr, &cookCubeTex))) { cookProbes.clear(); return; }
        for (int sl = 0; sl < 6 * n; sl++) ctx->UpdateSubresource(cookCubeTex.Get(), D3D11CalcSubresource(0, sl, PROBE_MIPS), nullptr, &cookProbePx[(size_t)sl * PROBE_RES * PROBE_RES * 4], PROBE_RES * 8, 0);
        D3D11_SHADER_RESOURCE_VIEW_DESC sv{}; sv.Format = d.Format; sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBEARRAY; sv.TextureCubeArray.MipLevels = PROBE_MIPS; sv.TextureCubeArray.NumCubes = n;
        HR(dev->CreateShaderResourceView(cookCubeTex.Get(), &sv, &cookCubeSRV));
        ctx->GenerateMips(cookCubeSRV.Get());
        cookProbesReady = n; cookProbePx.clear(); cookProbePx.shrink_to_fit();
        cookMsg += "\n" + std::to_string(n) + " room reflection pictures taken.";
    }

void App::CookBakeStep() {   // (each frame, before the world is drawn)
        CookBake& B = cookBake; if (!B.on) return;
        if (!world || playMode || screen != Screen::Game) { FinishProbeBake(false); return; }
        if (B.grabbed) {
            B.grabbed = false; B.frame = 0;
            if (++B.face == 6) { B.face = 0; B.wait = 0; if (++B.i >= (int)cookProbes.size()) { FinishProbeBake(true); return; } }
        }
        const CookProbeInfo& p = cookProbes[B.i];
        player.feet = { p.pos.x, p.pos.y - player.eyeH, p.pos.z }; player.vel = { 0, 0, 0 };
        B.grab = false;
        if (B.face == 0 && B.frame == 0) {   // a new room: wait until it is loaded and built, and the light has settled a bit
            B.wait++;
            bool ready = world->dirty.empty() && workers->pending() == 0 && B.wait >= 24;
            if (!ready && B.wait < 600) return;
        }
        B.frame++; B.grab = B.frame >= 3;
    }

void App::GrabProbeFace() {   // (inside RenderWorld, before the fog: the picture of this side, the middle square, made small)
        CookBake& B = cookBake; B.grab = false;
        D3D11_TEXTURE2D_DESC d; reflTex->GetDesc(&d);
        if (d.Format != DXGI_FORMAT_R16G16B16A16_FLOAT) { B.grabbed = true; return; }
        int W = std::min(rw, (int)d.Width), H = std::min(rh, (int)d.Height), side = std::min(W, H), x0 = (W - side) / 2, y0 = (H - side) / 2;
        D3D11_TEXTURE2D_DESC sdsc{}; sdsc.Width = sdsc.Height = side; sdsc.MipLevels = 1; sdsc.ArraySize = 1; sdsc.Format = d.Format; sdsc.SampleDesc.Count = 1; sdsc.Usage = D3D11_USAGE_STAGING; sdsc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        ComPtr<ID3D11Texture2D> st; if (FAILED(dev->CreateTexture2D(&sdsc, nullptr, &st))) { B.grabbed = true; return; }
        D3D11_BOX box{ (UINT)x0, (UINT)y0, 0, (UINT)(x0 + side), (UINT)(y0 + side), 1 };
        ctx->CopySubresourceRegion(st.Get(), 0, 0, 0, 0, reflTex.Get(), 0, &box);
        D3D11_MAPPED_SUBRESOURCE m; if (FAILED(ctx->Map(st.Get(), 0, D3D11_MAP_READ, 0, &m))) { B.grabbed = true; return; }
        uint16_t* out = &cookProbePx[((size_t)B.i * 6 + B.face) * PROBE_RES * PROBE_RES * 4];
        for (int oy = 0; oy < PROBE_RES; oy++) for (int ox = 0; ox < PROBE_RES; ox++) {
            int sx0 = ox * side / PROBE_RES, sx1 = std::max(sx0 + 1, (ox + 1) * side / PROBE_RES), sy0 = oy * side / PROBE_RES, sy1 = std::max(sy0 + 1, (oy + 1) * side / PROBE_RES);
            float acc[3] = { 0, 0, 0 }; int n = 0;
            for (int sy = sy0; sy < sy1; sy++) { const uint16_t* row = (const uint16_t*)((const uint8_t*)m.pData + (size_t)sy * m.RowPitch);
                for (int sx = sx0; sx < sx1; sx++) { for (int c = 0; c < 3; c++) { float v = DirectX::PackedVector::XMConvertHalfToFloat(row[sx * 4 + c]); acc[c] += std::isfinite(v) ? std::clamp(v, 0.f, 4096.f) : 0.f; } n++; } }
            uint16_t* o = out + ((size_t)oy * PROBE_RES + ox) * 4;
            for (int c = 0; c < 3; c++) o[c] = DirectX::PackedVector::XMConvertFloatToHalf(acc[c] / std::max(n, 1));
            o[3] = DirectX::PackedVector::XMConvertFloatToHalf(1.f);
        }
        ctx->Unmap(st.Get(), 0);
        B.grabbed = true;
    }
