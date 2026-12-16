// app_menu.cpp : part of App (app.h) - the game menu (Lorey's menus, 2026-12-15, grayscale 2026-12-16): Tab opens it, Q / E switch
// the tabs (INVENTORY, SKILLS, MAP, QUESTS, CRAFTING, SYSTEM). Inventory: the equipment around the hero, the stats, the pack grid
// (Path of Exile: items take the spaces of their shape, R turns the held one), tooltips comparing with what is worn, the quick items.
#include "app.h"
#include "uikit.h"
#include <sstream>
#include <filesystem>
using namespace uik;

static const char* kTabs[6] = { "INVENTORY", "SKILLS", "MAP", "QUESTS", "CRAFTING", "SYSTEM" };

static MenuSpace menuSpace(int rw, int rh, float vx, float vy) { MenuSpace m; m.s = rh / 1080.f; m.ox = vx + (rw - 1920 * m.s) * 0.5f; m.oy = vy; return m; }
static bool inRect(ImVec2 p, float x, float y, float w, float h) { return p.x >= x && p.x < x + w && p.y >= y && p.y < y + h; }

// the equipment slots' boxes (layout space): Lorey's Main.dc.html, the area's top left at (102, 224)
static void slotBox(EquipSlot sl, float& x, float& y, float& w, float& h) {
    const float ax = 102, ay = 224;
    switch (sl) {
    case EquipSlot::Helmet: x = ax + 280; y = ay; w = 80; h = 80; break;
    case EquipSlot::Weapon: x = ax + 20; y = ay + 62; w = 96; h = 200; break;
    case EquipSlot::Support: x = ax + 524; y = ay + 62; w = 96; h = 200; break;
    case EquipSlot::Chest: x = ax + 20; y = ay + 354; w = 96; h = 96; break;
    case EquipSlot::Legs: x = ax + 20; y = ay + 482; w = 96; h = 80; break;
    case EquipSlot::Hands: x = ax + 524; y = ay + 354; w = 96; h = 96; break;
    case EquipSlot::Feet: x = ax + 524; y = ay + 482; w = 96; h = 80; break;
    default: { int i = (int)sl - (int)EquipSlot::Ring1; x = ax + 320 - 100 + i * 70; y = ay + 586; w = 60; h = 60; break; }
    }
}
static const float kGridX = 910, kGridY = 236, kCell = 70;   // the pack grid (12 x 6 of 70 px)
static float quickX(int q) { return kGridX + q * 80.f; }
static const float kQuickY = kGridY + 6 * kCell + 50;

// ---------------------------------------------------------------- the item icons (Lorey's drawings), fitted into a box
void App::MenuItemIcon(ImDrawList* dl, const ItemDef& d, ImVec2 a, ImVec2 b, float alpha) {
        if (!d.picture.empty()) { int iw = 0, ih = 0; if (ID3D11ShaderResourceView* im = PictureAt(d.picture, uiClock, true, &iw, &ih)) { float k = std::min((b.x - a.x) / std::max(1, iw), (b.y - a.y) / std::max(1, ih)); ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f); dl->AddImage((ImTextureID)(intptr_t)im, ImVec2(c.x - iw * k * 0.5f, c.y - ih * k * 0.5f), ImVec2(c.x + iw * k * 0.5f, c.y + ih * k * 0.5f), ImVec2(0, 0), ImVec2(1, 1), col(0xFFFFFF, alpha)); return; } }
        float vw = 100, vh = 100;   // the drawing's own box
        switch (d.icon) { case ItemIcon::Sword: case ItemIcon::Arrows: vh = 300; break; case ItemIcon::Bow: vh = 400; break; case ItemIcon::Torch: case ItemIcon::Knife: case ItemIcon::Focus: vh = 200; break;
                          case ItemIcon::Shield: case ItemIcon::Helmet: vw = vh = 200; break; default: break; }
        float k = std::min((b.x - a.x) / vw, (b.y - a.y) / vh); ImVec2 o((a.x + b.x - vw * k) * 0.5f, (a.y + b.y - vh * k) * 0.5f);
        auto P = [&](float x, float y) { return ImVec2(o.x + x * k, o.y + y * k); };
        auto C = [&](uint32_t rgb) { return col(rgb, alpha); };
        auto line = [&](float x0, float y0, float x1, float y1, uint32_t c, float w) { dl->AddLine(P(x0, y0), P(x1, y1), C(c), std::max(1.f, w * k)); dl->AddCircleFilled(P(x0, y0), w * k * 0.5f, C(c)); dl->AddCircleFilled(P(x1, y1), w * k * 0.5f, C(c)); };
        auto poly = [&](std::initializer_list<float> v, uint32_t fill, uint32_t stroke = 0, float w = 0) {
            std::vector<ImVec2> p; for (auto it = v.begin(); it != v.end(); it += 2) p.push_back(P(*it, *(it + 1)));
            if (fill) dl->AddConcavePolyFilled(p.data(), (int)p.size(), C(fill)); if (stroke) dl->AddPolyline(p.data(), (int)p.size(), C(stroke), ImDrawFlags_Closed, std::max(1.f, w * k));
        };
        auto circ = [&](float x, float y, float r, uint32_t fill, uint32_t stroke = 0, float w = 0) { if (fill) dl->AddCircleFilled(P(x, y), r * k, C(fill), 32); if (stroke) dl->AddCircle(P(x, y), r * k, C(stroke), 32, std::max(1.f, w * k)); };
        auto qcurve = [&](float x0, float y0, float cx, float cy, float x1, float y1, uint32_t c, float w) { dl->PathLineTo(P(x0, y0)); dl->PathBezierQuadraticCurveTo(P(cx, cy), P(x1, y1)); dl->PathStroke(C(c), 0, std::max(1.f, w * k)); };
        uint32_t t = d.tint ? d.tint : 0xB0B0B0; const uint32_t gold = 0xBCA86E, edge = 0xC9A96E, wood = 0x7A5A3E;   // (item icons keep their colours)
        switch (d.icon) {
        case ItemIcon::Sword: line(50, 22, 50, 200, t, 10); line(20, 208, 80, 208, gold, 9); line(50, 212, 50, 256, wood, 12); circ(50, 268, 9, gold); break;
        case ItemIcon::Knife: line(50, 20, 50, 120, t, 12); line(28, 126, 72, 126, gold, 8); line(50, 130, 50, 176, wood, 13); break;
        case ItemIcon::Bow: qcurve(62, 24, 4, 200, 62, 376, t, 10); line(62, 24, 62, 376, edge, 2); break;
        case ItemIcon::Arrows: for (float x : { 34.f, 50.f, 66.f }) { line(x, x == 50 ? 30.f : 40.f, x, 270, t, 5); poly({ x - 8, (x == 50 ? 44.f : 54.f), x, (x == 50 ? 20.f : 30.f), x + 8, (x == 50 ? 44.f : 54.f) }, 0xCDBF9E); line(x - 6, 250, x, 270, edge, 4); line(x + 6, 250, x, 270, edge, 4); } break;
        case ItemIcon::Shield: circ(100, 100, 74, t, 0x9A9CA4, 8); circ(100, 100, 16, 0x9A9CA4); break;
        case ItemIcon::Helmet: poly({ 40, 140, 44, 90, 62, 56, 100, 40, 138, 56, 156, 90, 160, 140, 140, 140, 132, 104, 68, 104, 60, 140 }, t, edge, 5); break;
        case ItemIcon::Potion: poly({ 42, 18, 58, 18, 58, 36, 70, 42, 78, 56, 78, 72, 70, 84, 50, 88, 30, 84, 22, 72, 22, 56, 30, 42, 42, 36 }, t, edge, 3); dl->AddRectFilled(P(40, 10), P(60, 20), C(0x8A6A48)); break;
        case ItemIcon::Ring: circ(50, 58, 24, 0, 0xCDBF9E, 8); poly({ 50, 20, 60, 32, 50, 44, 40, 32 }, t); break;
        case ItemIcon::Key: circ(32, 50, 14, 0, t, 7); line(46, 50, 84, 50, t, 7); line(74, 50, 74, 64, t, 7); line(84, 50, 84, 62, t, 7); break;
        case ItemIcon::Ore: poly({ 20, 64, 32, 34, 58, 24, 80, 42, 78, 72, 50, 82 }, t, 0xB6B8BE, 3); line(44, 40, 52, 48, 0xC98D5A, 4); line(60, 56, 66, 50, 0xC98D5A, 4); break;
        case ItemIcon::Cloth: dl->AddRectFilled(P(18, 34), P(82, 68), C(t), 16 * k); for (float x : { 34.f, 50.f, 66.f }) line(x, 36, x, 66, 0x9E9378, 2); break;
        case ItemIcon::Food: poly({ 18, 64, 20, 50, 30, 40, 50, 34, 70, 40, 80, 50, 82, 64 }, t, 0xE3C48C, 3); for (float x : { 36.f, 50.f, 64.f }) line(x, 44, x + 6, 54, 0xE3C48C, 3); break;
        case ItemIcon::Torch: line(50, 70, 50, 186, wood, 12); poly({ 50, 16, 64, 34, 66, 52, 58, 66, 50, 70, 42, 66, 34, 52, 36, 34 }, t); break;
        case ItemIcon::Scroll: dl->AddRectFilled(P(26, 20), P(74, 80), C(t)); circ(26, 20, 8, 0xB3A383); circ(74, 80, 8, 0xB3A383); for (float y : { 38.f, 50.f, 62.f }) line(36, y, y == 62 ? 56.f : 64.f, y, 0x7A6A50, 3); break;
        case ItemIcon::Bandage: circ(44, 54, 22, t, 0xB6B0A2, 3); circ(44, 54, 7, 0xB6B0A2); line(60, 70, 84, 78, t, 10); break;
        case ItemIcon::Coat: poly({ 30, 14, 42, 20, 58, 20, 70, 14, 88, 30, 78, 44, 72, 40, 72, 88, 28, 88, 28, 40, 22, 44, 12, 30 }, t, edge, 3); break;
        case ItemIcon::Trousers: poly({ 26, 10, 74, 10, 80, 92, 58, 92, 50, 38, 42, 92, 20, 92 }, t, edge, 3); break;
        case ItemIcon::Gloves: poly({ 30, 92, 30, 52, 24, 40, 30, 32, 36, 42, 36, 14, 48, 12, 48, 10, 60, 10, 60, 14, 72, 14, 72, 60, 68, 92 }, t, edge, 3); line(30, 70, 70, 70, edge, 2); line(30, 80, 69, 80, edge, 2); break;
        case ItemIcon::Boots: poly({ 26, 10, 50, 10, 50, 56, 70, 62, 84, 72, 84, 88, 26, 88 }, t, edge, 3); line(26, 80, 84, 80, edge, 3); break;
        case ItemIcon::Focus: line(50, 80, 50, 186, wood, 10); circ(50, 50, 30, t, edge, 4); circ(50, 50, 12, 0xF3D48A); break;
        case ItemIcon::Gem: poly({ 50, 14, 80, 40, 50, 86, 20, 40 }, t, 0xE3E3E3, 2); break;
        case ItemIcon::Wood: dl->AddRectFilled(P(14, 40), P(86, 60), C(t), 8 * k); dl->AddRect(P(14, 40), P(86, 60), C(0xC9A77C), 8 * k, 0, std::max(1.f, 3 * k)); circ(22, 50, 6, 0xC9A77C); break;   // (Lorey's)
        case ItemIcon::Feather: qcurve(30, 84, 40, 40, 76, 16, t, 4); qcurve(76, 16, 70, 56, 30, 84, t, 4); line(30, 84, 62, 34, t, 4); break;
        case ItemIcon::Herb: line(50, 88, 50, 30, 0x4A6A30, 4); for (int i = 0; i < 3; i++) { float y = 40.f + i * 16; poly({ 50, y + 8, 30, y - 2, 22, y + 10, 40, y + 16 }, t); poly({ 50, y + 8, 70, y - 2, 78, y + 10, 60, y + 16 }, t); } break;
        case ItemIcon::Leather: poly({ 20, 30, 40, 22, 60, 26, 80, 20, 84, 50, 78, 80, 54, 76, 30, 82, 18, 60 }, t, 0xC9A77C, 3); break;
        case ItemIcon::Whetstone: dl->AddRectFilled(P(16, 38), P(84, 62), C(t), 4 * k); dl->AddRect(P(16, 38), P(84, 62), C(0xD0D0D0), 4 * k, 0, std::max(1.f, 2 * k)); line(26, 46, 74, 46, 0xD0D0D0, 2); break;
        default: poly({ 28, 34, 72, 34, 76, 78, 24, 78 }, t, edge, 4); qcurve(40, 30, 40, 22, 50, 22, edge, 5); qcurve(50, 22, 60, 22, 60, 30, edge, 5); break;
        }
    }

// ---------------------------------------------------------------- opening, closing, keys
void App::OpenGameMenu(int tab) {
        if (!playMode || menuOn) return;
        menuOn = true; menuTab = std::clamp(tab, 0, 5); menuTabWas = -1; menuSysAsk = -1; menuFade = 0; menuDropAsk = -1; menuHeld = MenuHeld{};
        paused = true; Capture(false); GameSnd(&PlayerSounds::menuOpen);
    }
void App::CloseGameMenu() {
        if (!menuOn) return;
        MenuReturnHeld(); MenuSkillsLeave();
        menuOn = false; paused = false; Capture(true); GameSnd(&PlayerSounds::menuClose);
    }
void App::MenuReturnHeld() {   // the held item back where it came from (else anywhere in the pack, else back on him)
        if (!menuHeld.on) return;
        PackItem it = menuHeld.it; menuHeld.on = false;
        const ItemDef* d = items.find(it.id); if (!d) return;
        if (menuHeld.fromSlot < 0 && bag.pack.fits(items, it.x, it.y, it.w(*d), it.h(*d))) { bag.pack.items.push_back(it); return; }
        int left = bag.pack.add(items, it.id, it.count);
        if (left > 0 && menuHeld.fromSlot >= 0 && bag.eq.slot[menuHeld.fromSlot].empty()) bag.eq.slot[menuHeld.fromSlot] = it.id;
    }
bool App::GameMenuKey(WPARAM k, bool repeat) {
        if (!menuOn) {
            if (!playMode || paused || repeat || optOn) return false;
            if (settings.keys.uses(Act::Menu, (int)k)) { OpenGameMenu(menuTab); return true; }
            if (settings.keys.uses(Act::Map, (int)k)) { OpenGameMenu(2); mapFocusQuest = false; return true; }
            if (k >= '1' && k <= '4') { UseQuickItem((int)(k - '1')); return true; }
            return false;
        }
        auto tabSnd = [&]() { UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); };
        if (k == VK_ESCAPE || (!repeat && settings.keys.uses(Act::Menu, (int)k))) { if (menuHeld.on) { MenuReturnHeld(); return true; } CloseGameMenu(); return true; }
        if ((k == 'Q' || k == VK_PRIOR || k == 'E' || k == VK_NEXT) && menuTab == 1) MenuSkillsLeave();   // (leaving the Skills tab: points not confirmed go back)
        if (k == 'Q' || k == VK_PRIOR) { MenuReturnHeld(); menuTab = (menuTab + 5) % 6; menuDropAsk = -1; tabSnd(); return true; }
        if (k == 'E' || k == VK_NEXT) { MenuReturnHeld(); menuTab = (menuTab + 1) % 6; menuDropAsk = -1; tabSnd(); return true; }
        if (menuTab == 1) return MenuSkillsKey(k, repeat);
        if (menuTab == 5) return MenuSystemKey(k, repeat);   // System: up / down, Enter   // Skills: the arrows pick, 1 - 6 the tree, F adds a point, X takes it back, Enter confirms
        if (menuTab == 3) {   // Quests: up / down picks, F tracks, M shows it on the map
            std::vector<std::string> order = MenuQuestOrder(); int n = (int)order.size();
            if ((k == VK_UP || k == 'W') && n) { menuQuest = (menuQuest + n - 1) % n; tabSnd(); }
            else if ((k == VK_DOWN || k == 'S') && n) { menuQuest = (menuQuest + 1) % n; tabSnd(); }
            else if (k == 'F' && !repeat && n) { const QuestState* q = questLog.find(order[std::clamp(menuQuest, 0, n - 1)]); if (q && !q->done) { questLog.tracked = q->id; QuestSync(); UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick); } }
            else if (k == 'M' && !repeat && n) { const QuestState* q = questLog.find(order[std::clamp(menuQuest, 0, n - 1)]); if (q && !q->done) { questLog.tracked = q->id; QuestSync(); } menuTab = 2; mapFocusQuest = true; tabSnd(); }
            return true;
        }
        if (menuTab == 4) {   // Crafting: up / down picks, A / D the batches, F crafts (held: the most you can)
            std::vector<int> order = MenuRecipeOrder(); int n = (int)order.size();
            if ((k == VK_UP || k == 'W') && n) { menuRecipe = (menuRecipe + n - 1) % n; menuBatches = 1; tabSnd(); }
            else if ((k == VK_DOWN || k == 'S') && n) { menuRecipe = (menuRecipe + 1) % n; menuBatches = 1; tabSnd(); }
            else if (k == VK_LEFT || k == 'A') { menuBatches = std::max(1, menuBatches - 1); tabSnd(); }
            else if (k == VK_RIGHT || k == 'D') { menuBatches++; tabSnd(); }
            else if (k == 'F' || k == VK_RETURN) { if (!repeat) { craftHeldDone = false; CraftNow(false); } else if (!craftHeldDone) { craftHeldDone = true; CraftNow(true); } }
            return true;
        }
        if (menuTab == 2) {   // Map: the keys move it, + / - zoom, C back to him
            double step = 60 / mapZoom;
            if (k == VK_LEFT || k == 'A') mapCenter.x -= step; else if (k == VK_RIGHT || k == 'D') mapCenter.x += step;
            else if (k == VK_UP || k == 'W') mapCenter.y -= step; else if (k == VK_DOWN || k == 'S') mapCenter.y += step;
            else if (k == VK_OEM_PLUS || k == VK_ADD || k == 'R') mapZoom = std::min(16.0, mapZoom * 1.25);
            else if (k == VK_OEM_MINUS || k == VK_SUBTRACT || k == 'F') mapZoom = std::max(0.6, mapZoom / 1.25);
            else if (k == 'C') mapCenter = { player.feet.x, player.feet.z };
            return true;
        }
        if (menuTab != 0) return true;
        if (k == VK_LEFT || k == 'A') { menuCurX = std::max(0, menuCurX - 1); menuMouse = false; tabSnd(); }
        else if (k == VK_RIGHT || k == 'D') { menuCurX = std::min(bag.pack.cols - 1, menuCurX + 1); menuMouse = false; tabSnd(); }
        else if (k == VK_UP || k == 'W') { menuCurY = std::max(0, menuCurY - 1); menuMouse = false; tabSnd(); }
        else if (k == VK_DOWN || k == 'S') { menuCurY = std::min(bag.pack.rows - 1, menuCurY + 1); menuMouse = false; tabSnd(); }
        else if ((k == VK_RETURN || k == VK_SPACE) && !repeat) MenuGridClick(menuCurX, menuCurY);
        else if (k == 'R' && !repeat && menuHeld.on) { const ItemDef* d = items.find(menuHeld.it.id); if (d && d->w != d->h) { menuHeld.it.turned = !menuHeld.it.turned; tabSnd(); } }
        else if (k == 'F' && !repeat) { int i = MenuHoverIndex(); if (i >= 0) MenuUseOrWear(i); }
        else if (k == 'X' && !repeat) {
            int i = MenuHoverIndex();
            if (i >= 0) {
                if (menuDropAsk == i) { const ItemDef* d = items.find(bag.pack.items[i].id); Toast("Dropped " + (d ? d->name : bag.pack.items[i].id)); bag.pack.items.erase(bag.pack.items.begin() + i); menuDropAsk = -1; UiSnd(&PlayerSounds::pauseBack, &PlayerSounds::uiBack); }
                else menuDropAsk = i;
            }
        }
        return true;
    }
int App::MenuHoverIndex() { return menuHeld.on ? -1 : bag.pack.at(items, menuCurX, menuCurY); }
void App::MenuUseOrWear(int i) {
        if (i < 0 || i >= (int)bag.pack.items.size()) return;
        const ItemDef* d = items.find(bag.pack.items[i].id); if (!d) return;
        std::string why;
        if (itemKindWorn(d->kind)) { if (bag.equip(items, i, why)) { UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick); if (!why.empty()) Toast(why); } else if (!why.empty()) Toast(why); return; }
        if (UseItem(d->id)) UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick);
    }
bool App::UseItem(const std::string& id) {   // potions, food, bandages: what they give back
        const ItemDef* d = items.find(id); if (!d) return false;
        float maxH = playRules.maxHealth;
        if (d->st.health > 0 && d->st.stamina <= 0 && d->st.mana <= 0 && play.health >= maxH) { Toast("Your health is full"); return false; }
        ItemStats g; if (!bag.use(items, id, g)) return false;
        if (g.health > 0) play.health = std::min(maxH, play.health + g.health);
        if (g.stamina > 0) stam.value = std::min(stam.max, stam.value + g.stamina);
        if (g.mana > 0) mana = std::min(playRules.maxMana, mana + g.mana);
        Toast("Used " + d->name);
        return true;
    }
void App::UseQuickItem(int q) {
        if (q < 0 || q >= 4 || bag.quick[q].empty()) return;
        if (bag.pack.countOf(bag.quick[q]) <= 0) { const ItemDef* d = items.find(bag.quick[q]); Toast("No " + (d ? d->name : bag.quick[q]) + " left"); return; }
        UseItem(bag.quick[q]);
    }

// a click on the pack's space (x, y): picks up what is there, or puts the held item down (its middle under the pointer / cursor), swapping
void App::MenuGridClick(int cx, int cy) {
        Pack& p = bag.pack; auto snd = [&]() { UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick); };
        if (!menuHeld.on) {
            int i = p.at(items, cx, cy); if (i < 0) return;
            menuHeld = MenuHeld{}; menuHeld.on = true; menuHeld.it = p.items[i]; p.items.erase(p.items.begin() + i); menuDropAsk = -1; snd(); return;
        }
        const ItemDef* d = items.find(menuHeld.it.id); if (!d) { menuHeld.on = false; return; }
        int w = menuHeld.it.w(*d), h = menuHeld.it.h(*d), x, y; MenuHeldPlace(w, h, x, y);
        std::vector<int> under; for (int i = 0; i < (int)p.items.size(); i++) { const ItemDef* od = items.find(p.items[i].id); int ow = od ? p.items[i].w(*od) : 1, oh = od ? p.items[i].h(*od) : 1; if (x < p.items[i].x + ow && p.items[i].x < x + w && y < p.items[i].y + oh && p.items[i].y < y + h) under.push_back(i); }
        if (under.size() > 1) { UiSnd(&PlayerSounds::pauseBack, &PlayerSounds::uiBack); return; }
        if (under.size() == 1) {
            PackItem& o = p.items[under[0]];
            if (o.id == menuHeld.it.id && o.count < d->stack) {   // onto its own kind: stacked
                int n = std::min(menuHeld.it.count, d->stack - o.count); o.count += n; menuHeld.it.count -= n; if (menuHeld.it.count <= 0) menuHeld.on = false; snd(); return;
            }
            PackItem other = o; p.items.erase(p.items.begin() + under[0]);   // swapped: the other one is held now
            menuHeld.it.x = x; menuHeld.it.y = y; p.items.push_back(menuHeld.it); menuHeld = MenuHeld{}; menuHeld.on = true; menuHeld.it = other; snd(); return;
        }
        menuHeld.it.x = x; menuHeld.it.y = y; p.items.push_back(menuHeld.it); menuHeld.on = false; snd();
    }
void App::MenuHeldPlace(int w, int h, int& x, int& y) {   // where the held item would go: its middle under the pointer (the keys: on the cursor)
        const Pack& p = bag.pack;
        if (menuMouse) { x = (int)std::lround(menuCurFX - w * 0.5f); y = (int)std::lround(menuCurFY - h * 0.5f); }
        else { x = menuCurX - (w - 1) / 2; y = menuCurY - (h - 1) / 2; }
        x = std::clamp(x, 0, std::max(0, p.cols - w)); y = std::clamp(y, 0, std::max(0, p.rows - h));
    }
void App::MenuSlotClick(EquipSlot sl) {
        std::string why; auto snd = [&]() { UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick); };
        if (!menuHeld.on) {   // take it off: held
            if (bag.eq[sl].empty()) return;
            menuHeld = MenuHeld{}; menuHeld.on = true; menuHeld.it.id = bag.eq[sl]; menuHeld.it.count = 1; menuHeld.fromSlot = (int)sl; bag.eq[sl].clear(); snd(); return;
        }
        const ItemDef* d = items.find(menuHeld.it.id); if (!d) return;
        if (!slotTakes(sl, d->kind)) { Toast(std::string("That doesn't go in the ") + equipSlotName(sl) + " slot"); return; }
        if (!bag.meetsNeeds(*d)) { for (int a = 0; a < AttrCount; a++) if (bag.attrs[a] < d->needs[a]) { Toast(std::string("Too weak for it (needs ") + attrName(a) + " " + std::to_string(d->needs[a]) + "): it works, but badly"); break; } }   // (worn anyway)
        std::string old = bag.eq[sl]; bag.eq[sl] = menuHeld.it.id;
        if (--menuHeld.it.count > 0) { MenuReturnHeld(); if (!old.empty()) bag.pack.add(items, old, 1); snd(); return; }
        menuHeld = MenuHeld{};
        if (!old.empty()) { menuHeld.on = true; menuHeld.it.id = old; menuHeld.it.count = 1; menuHeld.fromSlot = (int)sl; }   // (what was worn is held now)
        snd();
    }

// ---------------------------------------------------------------- drawing
static void dashedRect(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 c, float dash, float th) {
    auto run = [&](ImVec2 p, ImVec2 q) { float L = std::hypot(q.x - p.x, q.y - p.y); ImVec2 d((q.x - p.x) / L, (q.y - p.y) / L); for (float t = 0; t < L; t += dash * 2) { float e = std::min(L, t + dash); dl->AddLine(ImVec2(p.x + d.x * t, p.y + d.y * t), ImVec2(p.x + d.x * e, p.y + d.y * e), c, th); } };
    run(a, ImVec2(b.x, a.y)); run(ImVec2(b.x, a.y), b); run(b, ImVec2(a.x, b.y)); run(ImVec2(a.x, b.y), a);
}

void App::GameMenu(float dt) {
        if (!menuOn) { menuFade = 0; return; }
        if (!playMode) { menuOn = false; return; }
        menuFade = std::min(1.f, menuFade + dt * 8);
        ImGuiIO& io = ImGui::GetIO(); ImDrawList* dl = ImGui::GetForegroundDrawList();
        MenuSpace m = menuSpace(rw, rh, vx, vy); const float s = m.s; ImVec2 mouse = m.Inv(io.MousePos);
        if (io.MouseDelta.x != 0 || io.MouseDelta.y != 0) menuMouse = true;
        bool click = ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !optOn, rclick = ImGui::IsMouseClicked(ImGuiMouseButton_Right) && !optOn;
        float fa = menuFade;
        dl->AddRectFilled(m.P(-2000, -10), m.P(4000, 1100), col(0x0A0A0A, 0.62f * fa));
        // ---- the tab bar: a dark band, Q, the six medallions, E; level and gold on the right
        dl->AddRectFilledMultiColor(ImVec2(vx, vy), ImVec2(vx + rw, m.P(0, 124).y), col(0x060606, 0.85f * fa), col(0x060606, 0.85f * fa), col(0x060606, 0.35f * fa), col(0x060606, 0.35f * fa));
        dl->AddLine(ImVec2(vx, m.P(0, 124).y), ImVec2(vx + rw, m.P(0, 124).y), col(pal::line, 0.25f * fa), 1);
        const float tabsW = 6 * 96 + 5 * 22.f, x0 = (1920 - (30 + 28 + tabsW + 28 + 30)) * 0.5f;
        UiKeyCap(dl, m.P(x0, 62), "Q", s); UiKeyCap(dl, m.P(x0 + 30 + 28 + tabsW + 28, 62), "E", s);
        for (int i = 0; i < 6; i++) {
            float cx = x0 + 58 + i * 118 + 48; bool open = i == menuTab;
            UiMedallion(dl, m.P(cx, 50), open, i, s);
            SpacedText(dl, 14 * s, m.P(cx, 98), col(open ? pal::textBright : pal::textMuted, fa), kTabs[i], 0.16f);
            if (click && inRect(mouse, cx - 48, 14, 96, 100) && i != menuTab) { MenuReturnHeld(); menuTab = i; menuDropAsk = -1; UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); click = false; }
        }
        if (menuTab == 1) {   // Skills: the points to spend instead of level and gold
            std::string n = std::to_string(skillProg.available(skillTrees)); float nw = SpacedWidth(24 * s, n.c_str(), 0.02f) / s;
            SpacedText(dl, 24 * s, m.P(1920 - 64, 51), col(pal::textBright, fa), n.c_str(), 0.02f, 1);
            SpacedText(dl, 21 * s, m.P(1920 - 64 - nw - 8, 52), col(pal::text, fa), "Skill points", 0.02f, 1);
        } else if (menuTab == 4) {   // Crafting: the crafting skill instead of level and gold
            float x0b = 1920 - 64 - 260; char v[8]; std::snprintf(v, sizeof v, "%d ", bag.craftSkill);
            SpacedText(dl, 20 * s, m.P(x0b, 46), col(pal::metalHi, fa), "Crafting", 0.01f, 0);
            float w100 = SpacedWidth(16 * s, "/ 100", 0.02f) / s; SpacedText(dl, 16 * s, m.P(1920 - 64, 47), col(pal::textMuted, fa), "/ 100", 0.02f, 1);
            SpacedText(dl, 20 * s, m.P(1920 - 64 - w100 - 4, 46), col(pal::textBright, fa), v, 0.02f, 1);
            dl->AddRectFilled(m.P(x0b, 62), m.P(x0b + 260, 69), col(0x080808, 0.6f * fa)); dl->AddRect(m.P(x0b, 62), m.P(x0b + 260, 69), col(0xA9A9A9, 0.32f * fa), 0.f, 0, 1.f);
            dl->AddRectFilled(m.P(x0b + 1, 63), m.P(x0b + 1 + 258 * bag.craftSkill / 100.f, 68), col(0xBCA86E, fa));
        } else {   char g[32]; std::snprintf(g, sizeof g, "%d", bag.gold); char lv[16]; std::snprintf(lv, sizeof lv, "%d", bag.level);
            float x = 1920 - 64; float gw = SpacedWidth(21 * s, "gold", 0.02f) / s, nw = SpacedWidth(21 * s, g, 0.02f) / s;
            SpacedText(dl, 21 * s, m.P(x, 50), col(pal::textMuted, fa), "gold", 0.02f, 1); x -= gw + 8;
            SpacedText(dl, 21 * s, m.P(x, 50), col(pal::textBright, fa), g, 0.02f, 1); x -= nw + 14;
            dl->AddCircle(m.P(x, 50), 6.5f * s, col(pal::metalHi, fa), 20, 1.6f * s); dl->AddCircleFilled(m.P(x, 50), 2.2f * s, col(pal::metalHi, fa)); x -= 36;
            SpacedText(dl, 21 * s, m.P(x, 50), col(pal::textBright, fa), lv, 0.02f, 1); x -= SpacedWidth(21 * s, lv, 0.02f) / s + 8;
            SpacedText(dl, 21 * s, m.P(x, 50), col(pal::textMuted, fa), "Level", 0.02f, 1);
        }
        // ---- the tab
        if (menuTab == 2 && menuTabWas != 2) mapOpenedFresh = true;   // (the map opens on him, or the quest marker)
        menuTabWas = menuTab;
        std::vector<std::pair<const char*, const char*>> keys = { { "TAB", "Close" }, { "Q / E", "Switch tab" } };
        if (menuTab == 0) { MenuInventory(dl, m, mouse, click, rclick); keys.push_back({ "CLICK", menuHeld.on ? "Place" : "Pick up" }); if (menuHeld.on) keys.push_back({ "R", "Turn" }); keys.push_back({ "F", "Equip / use" }); keys.push_back({ "SHIFT", "Compare" }); }
        else if (menuTab == 3) MenuQuests(dl, m, mouse, click);
        else if (menuTab == 4) { MenuCrafting(dl, m, mouse, click); keys.push_back({ "HOLD F", "Craft the most you can" }); }
        else if (menuTab == 1) { MenuSkills(dl, m, mouse, click); keys.push_back({ "1 - 6", "Switch tree" }); }
        else if (menuTab == 5) { MenuSystem(dl, m, mouse, click); keys.push_back({ "W / S", "Choose" }); keys.push_back({ "ENTER", "Select" }); }
        else if (menuTab == 2) { MenuMap(dl, m, mouse, click, rclick); keys.push_back({ "DRAG", "Move" }); keys.push_back({ "WHEEL", "Zoom" }); keys.push_back({ "RIGHT CLICK", "Set your own marker" }); }
        else MenuSoon(dl, m, kTabs[menuTab]);
        float kx = 72; for (auto& k2 : keys) { float w = UiKeyCap(dl, m.P(kx, 1050), k2.first, s, 15) / s; SpacedText(dl, 18 * s, m.P(kx + w + 8, 1050), col(pal::text, fa), k2.second, 0.02f, 0); kx += w + 8 + SpacedWidth(18 * s, k2.second, 0.02f) / s + 30; }
    }

void App::MenuSoon(ImDrawList* dl, const MenuSpace& m, const char* tab) {   // a tab not built yet: its panel, its name, a line
        const float s = m.s;
        UiPanel(dl, m.P(560, 300), m.P(1360, 700), s);
        UiPlate(dl, m.P(960, 360), tab, s, 0.5f);
        SpacedText(dl, 26 * s, m.P(960, 480), col(pal::textBright), "Being built", 0.06f);
        SpacedText(dl, 19 * s, m.P(960, 530), col(pal::textMuted), "Lorey has drawn this one; it comes in a later step.", 0.02f);
        UiCrest(dl, m.P(960, 610), 60 * s, col(pal::crest, 0.25f));
    }

void App::MenuSlot(ImDrawList* dl, const MenuSpace& m, EquipSlot sl, ImVec2 mouse, bool& click) {
        float x, y, w, h; slotBox(sl, x, y, w, h); const float s = m.s;
        const ItemDef* d = items.find(bag.eq[sl]); bool over = inRect(mouse, x, y, w, h) && menuMouse;
        const ItemDef* held = menuHeld.on ? items.find(menuHeld.it.id) : nullptr; bool fits = held && slotTakes(sl, held->kind);
        if (d) { dl->AddRectFilled(m.P(x, y), m.P(x + w, y + h), col(0x1F1F1F, 0.85f)); dl->AddRect(m.P(x, y), m.P(x + w, y + h), col(pal::line, over || fits ? 0.95f : 0.55f), 0.f, 0, 1.f); MenuItemIcon(dl, *d, m.P(x + 8, y + 8), m.P(x + w - 8, y + h - 8)); }
        else {
            dl->AddRectFilled(m.P(x, y), m.P(x + w, y + h), col(0x0A0A0A, 0.55f)); dashedRect(dl, m.P(x, y), m.P(x + w, y + h), col(pal::line, over || fits ? 0.8f : 0.35f), 4 * s, 1);
            ItemDef ghost; ghost.icon = sl == EquipSlot::Helmet ? ItemIcon::Helmet : sl == EquipSlot::Chest ? ItemIcon::Coat : sl == EquipSlot::Hands ? ItemIcon::Gloves : sl == EquipSlot::Legs ? ItemIcon::Trousers : sl == EquipSlot::Feet ? ItemIcon::Boots : sl == EquipSlot::Weapon ? ItemIcon::Sword : sl == EquipSlot::Support ? ItemIcon::Shield : ItemIcon::Ring;
            ghost.tint = 0x3A3A3A; MenuItemIcon(dl, ghost, m.P(x + 14, y + 14), m.P(x + w - 14, y + h - 14), 0.5f);
        }
        if (fits) for (int i = 1; i <= 3; i++) dl->AddRect(m.P(x - i * 2.f, y - i * 2.f), m.P(x + w + i * 2.f, y + h + i * 2.f), col(pal::glow, 0.08f), 0.f, 0, 2.f * s);
        if (over && click) { MenuSlotClick(sl); click = false; }
        if (over && d && !menuHeld.on) menuTip = d, menuTipSlot = (int)sl, menuTipAt = ImVec2(x + w, y);
    }

void App::MenuInventory(ImDrawList* dl, const MenuSpace& m, ImVec2 mouse, bool& click, bool& rclick) {
        const float s = m.s; menuTip = nullptr; menuTipSlot = -1;
        Pack& p = bag.pack;
        // ---- equipment: the hero in the middle, the slots around him
        UiPanel(dl, m.P(72, 148), m.P(772, 1008), s);
        UiPlate(dl, m.P(102, 194), "EQUIPMENT", s);
        UiArtLoad();
        if (uiHero.srv) { float k = std::min(216.f / uiHero.w, 316.f / uiHero.h); float w = uiHero.w * k, h = uiHero.h * k; dl->AddImage((ImTextureID)(intptr_t)uiHero.srv.Get(), m.P(102 + 320 - w * 0.5f, 224 + 292 - h * 0.5f), m.P(102 + 320 + w * 0.5f, 224 + 292 + h * 0.5f)); }
        else { UiGlow(dl, m.P(422, 516), 150 * s, pal::glow, 0.18f); UiCrest(dl, m.P(422, 516), 190 * s, col(pal::crest, 0.16f)); }
        for (int i = 0; i < (int)EquipSlot::Count; i++) MenuSlot(dl, m, (EquipSlot)i, mouse, click);
        auto nameOf = [&](EquipSlot sl) { const ItemDef* d = items.find(bag.eq[sl]); return d ? d->name : std::string(); };
        auto label = [&](float x, float y, const char* t, float align) { SpacedText(dl, 13 * s, m.P(x, y), col(pal::textMuted), t, 0.2f, align); };
        auto name = [&](float x, float y, const std::string& t, float align) { SpacedText(dl, 18 * s, m.P(x, y), col(pal::text), t.c_str(), 0.02f, align); };
        { std::string h = nameOf(EquipSlot::Helmet); SpacedText(dl, 17 * s, m.P(422, 318), col(h.empty() ? pal::textMuted : pal::text), (h.empty() ? std::string("Helmet: empty") : h).c_str(), 0.02f); }
        label(122, 274, "WEAPON", 0); name(122, 498, nameOf(EquipSlot::Weapon), 0);
        label(722, 274, "SUPPORT", 1); name(722, 498, nameOf(EquipSlot::Support), 1);
        label(122, 566, "CHEST", 0); name(230, 626, nameOf(EquipSlot::Chest), 0);
        label(122, 694, "LEGS", 0); name(230, 746, nameOf(EquipSlot::Legs), 0);
        label(722, 566, "HANDS", 1); name(614, 626, nameOf(EquipSlot::Hands), 1);
        label(722, 694, "FEET", 1); name(614, 746, nameOf(EquipSlot::Feet), 1);
        { int worn = 0; for (EquipSlot r : { EquipSlot::Ring1, EquipSlot::Ring2, EquipSlot::Ring3 }) worn += !bag.eq[r].empty(); char t[48]; std::snprintf(t, sizeof t, "RINGS  -  %d OF 3 WORN", worn); label(422, 794, t, 0.5f); }
        // the numbers
        dl->AddLine(m.P(102, 868), m.P(742, 868), col(pal::line, 0.18f), 1);
        {
            float maxH = playRules.maxHealth, maxS = playRules.maxStamina, maxM = playRules.maxMana;   // (with what he wears: UpdatePlayRules)
            char v[6][32];
            std::snprintf(v[0], 32, "%.0f / %.0f", std::max(0.f, play.health), maxH); std::snprintf(v[1], 32, "%.0f", maxS); std::snprintf(v[2], 32, "%.0f", maxM);
            { const ItemDef* wi = items.find(bag.eq[EquipSlot::Weapon]); std::snprintf(v[3], 32, "%.0f", wi ? bag.weaponDamage(items, *wi) : 0.f); }   // (with his attributes) std::snprintf(v[4], 32, "%.0f", bag.total(items, &ItemStats::armor)); std::snprintf(v[5], 32, "%.0f%%", bag.total(items, &ItemStats::block));
            const char* L[6] = { "Health", "Stamina", "Mana", "Damage", "Armor", "Block" };
            for (int i = 0; i < 6; i++) { float x = 102 + (i % 3) * 222.f, y = 892 + (i / 3) * 30.f; SpacedText(dl, 19 * s, m.P(x, y), col(pal::textMuted), L[i], 0.02f, 0); SpacedText(dl, 19 * s, m.P(x + 196, y), col(pal::text), v[i], 0.02f, 1); }
            for (int a = 0; a < AttrCount; a++) {
                float x = 102 + a * 108.f, y = 944; dl->AddRect(m.P(x, y), m.P(x + 100, y + 52), col(pal::line, 0.22f), 0.f, 0, 1.f);
                SpacedText(dl, 13 * s, m.P(x + 50, y + 13), col(pal::textMuted), attrName(a), 0.14f);
                char n[8]; std::snprintf(n, sizeof n, "%d", bag.attrTotal(items, a)); SpacedText(dl, 24 * s, m.P(x + 50, y + 35), col(pal::text), n, 0.02f);
            }
        }
        // ---- the pack
        UiPanel(dl, m.P(812, 148), m.P(1848, 1008), s);
        UiPlate(dl, m.P(842, 194), "PACK", s);
        { char t[48]; std::snprintf(t, sizeof t, "%d of %d spaces used", p.spacesUsed(items), p.cols * p.rows); SpacedText(dl, 18 * s, m.P(1818, 194), col(pal::textMuted), t, 0.02f, 1);
          float kg = bag.carried(items), lim = bag.carryLimit(items); char w[48]; std::snprintf(w, sizeof w, "Weight %.0f / %.0f", kg, lim);
          SpacedText(dl, 18 * s, m.P(1818 - SpacedWidth(18 * s, t, 0.02f) / s - 44, 194), kg > lim ? col(pal::worse) : col(pal::textMuted), w, 0.02f, 1); }   // (over: he only walks, slowly)
        const float gx = kGridX, gy = kGridY, C = kCell;
        dl->AddRectFilled(m.P(gx, gy), m.P(gx + p.cols * C, gy + p.rows * C), col(0x141414, 0.6f));
        for (int i = 1; i < p.cols; i++) dl->AddLine(m.P(gx + i * C, gy), m.P(gx + i * C, gy + p.rows * C), col(pal::line, 0.09f), 1);
        for (int j = 1; j < p.rows; j++) dl->AddLine(m.P(gx, gy + j * C), m.P(gx + p.cols * C, gy + j * C), col(pal::line, 0.09f), 1);
        dl->AddRect(m.P(gx - 1, gy - 1), m.P(gx + p.cols * C + 1, gy + p.rows * C + 1), col(pal::line, 0.3f), 0.f, 0, 1.f);
        bool overGrid = inRect(mouse, gx, gy, p.cols * C, p.rows * C);
        if (overGrid && menuMouse) { menuCurFX = (mouse.x - gx) / C; menuCurFY = (mouse.y - gy) / C; menuCurX = std::clamp((int)menuCurFX, 0, p.cols - 1); menuCurY = std::clamp((int)menuCurFY, 0, p.rows - 1); }
        bool cursorOn = (overGrid && menuMouse) || !menuMouse;
        int hover = cursorOn && !menuHeld.on ? p.at(items, menuCurX, menuCurY) : -1;
        if (menuDropAsk >= 0 && menuDropAsk != hover) menuDropAsk = -1;
        for (int i = 0; i < (int)p.items.size(); i++) {
            const PackItem& it = p.items[i]; const ItemDef* d = items.find(it.id); int w = d ? it.w(*d) : 1, h = d ? it.h(*d) : 1;
            ImVec2 a = m.P(gx + it.x * C + 2, gy + it.y * C + 2), b = m.P(gx + (it.x + w) * C - 2, gy + (it.y + h) * C - 2); bool hv = i == hover;
            dl->AddRectFilled(a, b, hv ? col(pal::line, 0.16f) : col(0x262626, 0.85f)); dl->AddRect(a, b, hv ? col(pal::textBright) : col(pal::line, 0.32f), 0.f, 0, 1.f);
            if (d) MenuItemTurned(dl, *d, it.turned, ImVec2(a.x + 6 * s, a.y + 6 * s), ImVec2(b.x - 6 * s, b.y - 6 * s), 1);
            if (it.count > 1) { char n[8]; std::snprintf(n, sizeof n, "%d", it.count); SpacedText(dl, 18 * s, ImVec2(b.x - 6 * s, b.y - 11 * s), col(pal::textBright), n, 0, 1); }
        }
        if (!menuMouse && !menuHeld.on && hover < 0) { ImVec2 a = m.P(gx + menuCurX * C + 2, gy + menuCurY * C + 2); dl->AddRect(a, ImVec2(a.x + (C - 4) * s, a.y + (C - 4) * s), col(pal::textBright, 0.8f), 0.f, 0, 1.5f * s); }
        if (overGrid && click) { MenuGridClick(menuCurX, menuCurY); click = false; }
        if (overGrid && rclick && hover >= 0) { MenuUseOrWear(hover); rclick = false; }
        if (hover >= 0) { const PackItem& it = p.items[hover]; const ItemDef* d = items.find(it.id); if (d) { menuTip = d; menuTipAt = ImVec2(gx + (it.x + it.w(*d)) * C, gy + it.y * C); } }
        // ---- the quick items (keys 1 to 4): put a usable item on one; right click clears it
        SpacedText(dl, 13 * s, m.P(gx, kQuickY - 14), col(pal::textMuted), "QUICK ITEMS  -  1 TO 4", 0.2f, 0);
        for (int q = 0; q < 4; q++) {
            float x = quickX(q), y = kQuickY; const ItemDef* d = items.find(bag.quick[q]); bool over = inRect(mouse, x, y, C, C) && menuMouse;
            if (d) { dl->AddRectFilled(m.P(x, y), m.P(x + C, y + C), col(0x1F1F1F, 0.85f)); dl->AddRect(m.P(x, y), m.P(x + C, y + C), col(pal::line, over ? 0.9f : 0.5f), 0.f, 0, 1.f); MenuItemIcon(dl, *d, m.P(x + 8, y + 8), m.P(x + C - 8, y + C - 8), bag.pack.countOf(d->id) > 0 ? 1.f : 0.35f); char n[8]; std::snprintf(n, sizeof n, "%d", bag.pack.countOf(d->id)); SpacedText(dl, 17 * s, m.P(x + C - 5, y + C - 11), col(pal::textBright), n, 0, 1); }
            else { dl->AddRectFilled(m.P(x, y), m.P(x + C, y + C), col(0x0A0A0A, 0.55f)); dashedRect(dl, m.P(x, y), m.P(x + C, y + C), col(pal::line, over ? 0.8f : 0.35f), 4 * s, 1); }
            char k[4] = { (char)('1' + q), 0 }; SpacedText(dl, 13 * s, m.P(x + 8, y + 11), col(pal::textMuted), k, 0, 0);
            if (over && click && menuHeld.on) {
                const ItemDef* hd = items.find(menuHeld.it.id);
                if (hd && !itemKindWorn(hd->kind) && (hd->st.health > 0 || hd->st.stamina > 0 || hd->st.mana > 0)) { for (auto& o : bag.quick) if (o == hd->id) o.clear(); bag.quick[q] = hd->id; MenuReturnHeld(); UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick); }
                else Toast("Only things you can use go on the quick items");
                click = false;
            }
            if (over && rclick && d) { bag.quick[q].clear(); rclick = false; }
            if (over && d && !menuHeld.on) { menuTip = d; menuTipAt = ImVec2(x + C, y); }
        }
        // ---- the held item: under the pointer (or the cursor), where it would go shown on the grid
        if (menuHeld.on) {
            const ItemDef* d = items.find(menuHeld.it.id);
            if (d) {
                int w = menuHeld.it.w(*d), h = menuHeld.it.h(*d);
                if (cursorOn) {
                    int x, y; MenuHeldPlace(w, h, x, y); int n = 0;
                    for (int i = 0; i < (int)p.items.size(); i++) { const ItemDef* od = items.find(p.items[i].id); int ow = od ? p.items[i].w(*od) : 1, oh = od ? p.items[i].h(*od) : 1; if (x < p.items[i].x + ow && p.items[i].x < x + w && y < p.items[i].y + oh && p.items[i].y < y + h) n++; }
                    dl->AddRectFilled(m.P(gx + x * C + 1, gy + y * C + 1), m.P(gx + (x + w) * C - 1, gy + (y + h) * C - 1), n > 1 ? IM_COL32(200, 60, 50, 60) : col(0xFFFFFF, 0.08f));
                    dl->AddRect(m.P(gx + x * C + 1, gy + y * C + 1), m.P(gx + (x + w) * C - 1, gy + (y + h) * C - 1), n > 1 ? IM_COL32(220, 90, 80, 200) : col(pal::textBright, 0.6f), 0.f, 0, 1.5f * s);
                }
                int px, py; MenuHeldPlace(w, h, px, py);
                ImVec2 c = menuMouse ? ImGui::GetIO().MousePos : m.P(gx + (px + w * 0.5f) * C, gy + (py + h * 0.5f) * C);
                ImVec2 a(c.x - w * C * s * 0.5f + 4 * s, c.y - h * C * s * 0.5f + 4 * s), b(c.x + w * C * s * 0.5f - 4 * s, c.y + h * C * s * 0.5f - 4 * s);
                dl->AddRectFilled(a, b, col(0x262626, 0.7f)); dl->AddRect(a, b, col(pal::textBright, 0.8f), 0.f, 0, 1.f);
                MenuItemTurned(dl, *d, menuHeld.it.turned, ImVec2(a.x + 6 * s, a.y + 6 * s), ImVec2(b.x - 6 * s, b.y - 6 * s), 0.9f);
                if (menuHeld.it.count > 1) { char n[8]; std::snprintf(n, sizeof n, "%d", menuHeld.it.count); SpacedText(dl, 18 * s, ImVec2(b.x - 6 * s, b.y - 11 * s), col(pal::textBright), n, 0, 1); }
            }
        }
        // ---- the tooltip (Shift: what is worn beside it)
        if (menuTip) {
            const ItemDef* worn = menuTipSlot >= 0 ? nullptr : bag.wornFor(items, *menuTip);
            float tx = menuTipAt.x + 8, ty = menuTipAt.y; float h = MenuTooltipHeight(*menuTip, worn);
            if (tx + 340 > 1900) tx = menuTipAt.x - 8 - 340;
            ty = std::min(ty, 1060 - h);
            MenuTooltip(dl, m, *menuTip, worn, tx, ty, menuTipSlot < 0 && menuDropAsk >= 0);
            if (worn && ImGui::GetIO().KeyShift) { float wx = tx + 350 > 1900 - 340 ? tx - 350 : tx + 350; MenuTooltip(dl, m, *worn, nullptr, wx, ty, false, "WORN NOW"); }
        }
    }
// an item's icon in its box, turned a quarter when it lies turned in the pack
void App::MenuItemTurned(ImDrawList* dl, const ItemDef& d, bool turned, ImVec2 a, ImVec2 b, float alpha) {
        if (!turned) { MenuItemIcon(dl, d, a, b, alpha); return; }
        ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f); float hw = (b.y - a.y) * 0.5f, hh = (b.x - a.x) * 0.5f;   // (drawn upright in the swapped box, then turned)
        int v0 = dl->VtxBuffer.Size; MenuItemIcon(dl, d, ImVec2(c.x - hw, c.y - hh), ImVec2(c.x + hw, c.y + hh), alpha);
        for (int i = v0; i < dl->VtxBuffer.Size; i++) { ImVec2& p = dl->VtxBuffer[i].pos; float x = p.x - c.x, y = p.y - c.y; p = ImVec2(c.x - y, c.y + x); }
    }

static std::string fmtNum(float v, bool percent) { char t[32]; if (std::fabs(v - std::round(v)) < 1e-3f) std::snprintf(t, sizeof t, percent ? "%.0f%%" : "%.0f", v); else std::snprintf(t, sizeof t, percent ? "%.1f%%" : "%.1f", v); return t; }
float App::MenuTooltipHeight(const ItemDef& d, const ItemDef* worn) {
        float h = 18 + 30 + 22 + 25 + (float)itemLines(d, worn).size() * 29;
        bool needs = false; for (int a : d.needs) needs |= a > 0; if (needs) h += 28;
        bool sc = false; for (float v : d.st.scale) sc |= v > 0.001f; if (sc) h += 28;
        if (!d.flavour.empty()) h += 12 + 26 * (1 + (float)d.flavour.size() / 34);
        return h + 14 + 26 + 18;
    }
void App::MenuTooltip(ImDrawList* dl, const MenuSpace& m, const ItemDef& d, const ItemDef* worn, float x, float y, bool dropAsk, const char* heading) {
        const float s = m.s, w = 340, h = MenuTooltipHeight(d, worn);
        UiPanel(dl, m.P(x, y), m.P(x + w, y + h), s);
        float cy = y + 18 + 14;
        if (heading) { SpacedText(dl, 12 * s, m.P(x + w - 20, cy - 2), col(pal::textMuted), heading, 0.2f, 1); }
        SpacedText(dl, 22 * s, m.P(x + 20, cy), col(pal::textBright), d.name.c_str(), 0.03f, 0); cy += 28;
        std::string sub = (d.line.empty() ? std::string(itemKindLabel(d.kind)) : d.line) + "  -  " + std::to_string(d.w) + " x " + std::to_string(d.h) + " spaces";
        SpacedText(dl, 17 * s, m.P(x + 20, cy), col(pal::textMuted), sub.c_str(), 0.02f, 0); cy += 22;
        dl->AddLine(m.P(x + 20, cy), m.P(x + w - 20, cy), col(pal::line, 0.25f), 1); cy += 25;
        for (const ItemLine& l : itemLines(d, worn)) {
            SpacedText(dl, 19 * s, m.P(x + 20, cy), col(pal::textMuted), l.label.c_str(), 0.02f, 0);
            std::string v = fmtNum(l.value, l.percent);
            SpacedText(dl, 19 * s, m.P(x + w - 76, cy), col(pal::text), v.c_str(), 0.02f, 1);
            if (l.hasDiff) { bool better = l.lowerBetter ? l.diff < 0 : l.diff > 0; std::string dd = (l.diff > 0 ? "+" : "") + fmtNum(l.diff, l.percent); SpacedText(dl, 19 * s, m.P(x + w - 20, cy), col(better ? pal::better : pal::worse), dd.c_str(), 0.02f, 1); }
            cy += 29;
        }
        {   // its scaling: a letter an attribute (E low .. S high), how much he hits with it now
            std::string t = "Scaling"; bool any = false;
            for (int a = 0; a < AttrCount; a++) if (d.st.scale[a] > 0.001f) { t += std::string("  ") + attrName(a) + " " + scaleGrade(d.st.scale[a]); any = true; }
            if (any) {
                SpacedText(dl, 17 * s, m.P(x + 20, cy), col(pal::textMuted), t.c_str(), 0.02f, 0);
                if (d.kind == ItemKind::Weapon) { std::string now = "hits for " + fmtNum(std::round(bag.weaponDamage(items, d)), false); SpacedText(dl, 17 * s, m.P(x + w - 20, cy), col(pal::text), now.c_str(), 0.02f, 1); }
                cy += 28;
            }
        }
        bool needs = false; for (int a : d.needs) needs |= a > 0;
        if (needs) {
            std::string t = "Needs"; bool ok = true;
            for (int a = 0; a < AttrCount; a++) if (d.needs[a] > 0) { t += std::string(" ") + attrName(a) + " " + std::to_string(d.needs[a]); ok &= bag.attrs[a] >= d.needs[a]; }
            float tw = SpacedWidth(17 * s, t.c_str(), 0.02f) / s;
            SpacedText(dl, 17 * s, m.P(x + 20, cy), col(pal::textMuted), t.c_str(), 0.02f, 0);
            SpacedText(dl, 17 * s, m.P(x + 20 + tw + 8, cy), col(ok ? pal::better : pal::worse), ok ? "(you have it)" : "(not yet: weaker)", 0.02f, 0); cy += 28;
        }
        if (!d.flavour.empty()) {   // the flavour line, wrapped
            cy += 12; std::string line, word; std::istringstream ws(d.flavour);
            auto flush = [&]() { SpacedText(dl, 18 * s, m.P(x + 20, cy), col(pal::text, 0.85f), line.c_str(), 0.02f, 0); cy += 26; line.clear(); };
            while (ws >> word) { std::string t = line.empty() ? word : line + " " + word; if (SpacedWidth(18 * s, t.c_str(), 0.02f) / s > w - 40 && !line.empty()) { flush(); line = word; } else line = t; }
            if (!line.empty()) flush();
        }
        cy += 14;
        float kx = x + 20;
        auto key = [&](const char* k, const char* what) { float kw = UiKeyCap(dl, m.P(kx, cy), k, s, 14) / s; SpacedText(dl, 17 * s, m.P(kx + kw + 6, cy), col(pal::text), what, 0.02f, 0); kx += kw + 6 + SpacedWidth(17 * s, what, 0.02f) / s + 18; };
        if (!heading) {
            if (itemKindWorn(d.kind)) key("F", "Equip"); else if (d.st.health > 0 || d.st.stamina > 0 || d.st.mana > 0) key("F", "Use");
            key("X", dropAsk ? "Again to drop" : "Drop");
            if (d.w != d.h) key("R", "Turn");
        }
    }

// ---------------------------------------------------------------- what he wears shows: his texture, his weapons
const std::string& App::HeroSword() const {   // the worn Weapon item's weapon (Player > Weapons); else the one the Player window gives him
        if (playMode) if (const ItemDef* d = items.find(bag.eq[EquipSlot::Weapon])) if (!d->weapon.empty()) return d->weapon;
        return game.equipSword;
    }
const std::string& App::HeroShield() const {
        if (playMode) if (const ItemDef* d = items.find(bag.eq[EquipSlot::Support])) if (!d->weapon.empty()) return d->weapon;
        return game.equipShield;
    }
static ArmorPicture armorPictureFrom(const std::string& path) { ArmorPicture p; if (!readImage(path, p.w, p.h, p.rgba)) p = ArmorPicture{}; return p; }
static int64_t fileStamp(const std::string& path) { std::error_code ec; auto t = std::filesystem::last_write_time(path, ec); return ec ? 0 : (int64_t)t.time_since_epoch().count(); }
void App::HeroSkinStep() {   // (each frame his body is drawn) the texture made again when what he wears, or one of its pictures, changes
        if (!playMode || game.player.bodyModel.empty()) { if (heroSkinSRV) { titleOld.push_back(heroSkinSRV); heroSkinSRV.Reset(); } heroSkinKey.clear(); return; }
        if (uiClock - heroSkinCheckAt < 0.5) return;   // (twice a second: a picture saved in a paint program shows up in play)
        heroSkinCheckAt = uiClock;
        static const EquipSlot slotOf[ArmorParts] = { EquipSlot::Helmet, EquipSlot::Chest, EquipSlot::Hands, EquipSlot::Legs, EquipSlot::Feet };
        std::string key = game.player.bodyModel; bool any = false;
        for (int p = 0; p < ArmorParts; p++) { const ItemDef* d = items.find(bag.eq[slotOf[p]]); std::string f = d && !d->skin.empty() ? ArmorDir() + "/" + d->skin : ""; key += "|" + f; if (!f.empty()) { key += ":" + std::to_string(fileStamp(f)); any = true; } }
        for (int p = 0; p < ArmorParts; p++) key += "|" + std::to_string(fileStamp(ArmorDir() + "/" + armorMaskFile(p)));
        if (key == heroSkinKey) return;
        heroSkinKey = key;
        if (heroSkinSRV) { titleOld.push_back(heroSkinSRV); heroSkinSRV.Reset(); }   // (this frame may still draw with it)
        if (!any) return;   // (nothing with a set picture worn: his own texture)
        auto mi = meshModels.find(game.player.bodyModel); if (mi == meshModels.end()) return;
        const MeshModel& m = mi->second;
        ArmorPicture body; body.w = m.tw; body.h = m.th; body.rgba = m.tex; if (!body.ok()) return;
        armorMasksFound = 0; for (int p = 0; p < ArmorParts; p++) { armorMasks[p] = armorPictureFrom(ArmorDir() + "/" + armorMaskFile(p)); armorMasksFound += armorMasks[p].ok(); }
        if (armorMasksFound < ArmorParts && !armorMasksTold) { armorMasksTold = true; Toast("Armor: put mask_helmet.png ... mask_feet.png in the project's armor folder"); }
        std::array<ArmorPicture, ArmorParts> sets; std::array<const ArmorPicture*, ArmorParts> use{};
        for (int p = 0; p < ArmorParts; p++) { const ItemDef* d = items.find(bag.eq[slotOf[p]]); if (d && !d->skin.empty()) { sets[p] = armorPictureFrom(ArmorDir() + "/" + d->skin); if (sets[p].ok()) use[p] = &sets[p]; } }
        ArmorPicture out; if (composeArmor(body, armorMasks, use, out) == 0) return;
        D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)out.w; d.Height = (UINT)out.h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;   // (like the model's own)
        D3D11_SUBRESOURCE_DATA sd{ out.rgba.data(), (UINT)out.w * 4, 0 };
        ComPtr<ID3D11Texture2D> t; if (SUCCEEDED(dev->CreateTexture2D(&d, &sd, &t))) dev->CreateShaderResourceView(t.Get(), nullptr, &heroSkinSRV);
    }

void App::UpdatePlayRules() {
        playRules = game.player;
        if (!playMode) return;
        if (wardLeft > 0) playRules.damageTaken *= 0.5f;   // (the Ward spell)
        playRules.damageTaken *= armorTakes(bag.total(items, &ItemStats::armor));   // (what he wears: softening - 50 armor lets two thirds through, 100 half)
        {   // carrying too much: he only walks, slowly (Constitution raises the limit)
            bool over = bag.carried(items) > bag.carryLimit(items) + 1e-3f;
            if (over) { playRules.walkSpeed = std::min(playRules.walkSpeed, std::max(0.5f, playRules.walkSpeed * 0.45f)); playRules.canSprint = false; }
            if (over && !overloaded) Toast("Carrying too much: you can only walk slowly"); overloaded = over;
        }
        {   // the skill trees: what his levels give, and what the ranks he has do
            const float lv = (float)skillProg.levelsGained;
            playRules.maxHealth += lv * skillTrees.levelHealth + SkillFx("max_health"); playRules.maxStamina += lv * skillTrees.levelStamina + SkillFx("max_stamina"); playRules.maxMana += lv * skillTrees.levelMana + SkillFx("max_mana");
            playRules.damageTaken *= std::max(0.f, 1 + SkillFx("damage_taken") / 100); playRules.staminaRegen *= std::max(0.f, 1 + SkillFx("stamina_regen") / 100);
        }
        playRules.maxHealth += bag.total(items, &ItemStats::health); playRules.maxStamina += bag.total(items, &ItemStats::stamina); playRules.maxMana += bag.total(items, &ItemStats::mana);
    }

// ---------------------------------------------------------------- the items, in the project (items.txt); the Items window
void App::LoadItems() {
        items = ItemLibrary{};
        std::string f = projectDir + "/items.txt", d;
        if (!projectDir.empty() && vfsRead(f, d) && d.rfind("items ", 0) == 0) {   // (the Metroid engine's items file: kept as items.metroid.txt, the examples instead)
            std::error_code ec; std::filesystem::rename(f, projectDir + "/items.metroid.txt", ec);
            Toast("The old Metroid items.txt is kept as items.metroid.txt");
        }
        if (projectDir.empty() || !items.load(f) || items.defs.empty()) items = ItemLibrary::examples();   // (a new project: Lorey's examples to start from)
    }
void App::SaveItems() { if (!projectDir.empty() && !items.save(projectDir + "/items.txt")) Toast("Couldn't save items.txt"); }

void App::ItemsWindow() {
        if (!itemsWin) return;
        const ImGuiViewport* mv = ImGui::GetMainViewport();
        ImGui::SetNextWindowSize(ImVec2(mv->WorkSize.x * 0.55f, mv->WorkSize.y * 0.72f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImVec2(mv->WorkPos.x + mv->WorkSize.x * 0.5f, mv->WorkPos.y + mv->WorkSize.y * 0.5f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
        if (!ImGui::Begin("Items", &itemsWin)) { ImGui::End(); return; }
        bool ch = false; float ui = settings.uiScale;
        ImGui::BeginChild("##itemlist", ImVec2(230 * ui, 0), ImGuiChildFlags_Borders);
        if (ImGui::Button("New item")) { ItemDef d; d.name = "New item"; d.id = items.uniqueId(d.name); items.defs.push_back(d); itemsSel = (int)items.defs.size() - 1; ch = true; }
        ImGui::SameLine(); ImGui::BeginDisabled(itemsSel < 0 || itemsSel >= (int)items.defs.size());
        if (ImGui::Button("Copy")) { ItemDef d = items.defs[itemsSel]; d.name += " (copy)"; d.id = items.uniqueId(d.name); items.defs.push_back(d); itemsSel = (int)items.defs.size() - 1; ch = true; }
        ImGui::SameLine(); if (ImGui::Button("Delete")) { items.defs.erase(items.defs.begin() + itemsSel); itemsSel = std::min(itemsSel, (int)items.defs.size() - 1); ch = true; }
        ImGui::EndDisabled();
        ImGui::Separator();
        for (int i = 0; i < (int)items.defs.size(); i++) {
            const ItemDef& d = items.defs[i]; ImVec2 p = ImGui::GetCursorScreenPos(); float h = ImGui::GetTextLineHeight() * 1.6f;
            ImGui::PushID(i); if (ImGui::Selectable("##it", i == itemsSel, 0, ImVec2(0, h))) itemsSel = i; ImGui::PopID();
            ImDrawList* dl = ImGui::GetWindowDrawList(); MenuItemIcon(dl, d, ImVec2(p.x + 2, p.y + 2), ImVec2(p.x + h - 2, p.y + h - 2));
            dl->AddText(ImVec2(p.x + h + 6, p.y + (h - ImGui::GetTextLineHeight()) * 0.5f), ImGui::GetColorU32(ImGuiCol_Text), d.name.c_str());
            dl->AddText(ImVec2(p.x + 160 * ui, p.y + (h - ImGui::GetTextLineHeight()) * 0.5f), ImGui::GetColorU32(ImGuiCol_TextDisabled), itemKindName(d.kind));
        }
        ImGui::EndChild(); ImGui::SameLine();
        ImGui::BeginChild("##itemedit", ImVec2(0, 0));
        if (itemsSel >= 0 && itemsSel < (int)items.defs.size()) {
            ItemDef& d = items.defs[itemsSel];
            {   // how it looks in the pack: its spaces, its icon
                ImDrawList* dl = ImGui::GetWindowDrawList(); ImVec2 p = ImGui::GetCursorScreenPos(); float c = 34 * ui;
                dl->AddRectFilled(p, ImVec2(p.x + d.w * c, p.y + d.h * c), IM_COL32(38, 38, 38, 255));
                for (int x = 0; x <= d.w; x++) dl->AddLine(ImVec2(p.x + x * c, p.y), ImVec2(p.x + x * c, p.y + d.h * c), IM_COL32(172, 172, 172, 70));
                for (int y = 0; y <= d.h; y++) dl->AddLine(ImVec2(p.x, p.y + y * c), ImVec2(p.x + d.w * c, p.y + y * c), IM_COL32(172, 172, 172, 70));
                MenuItemIcon(dl, d, ImVec2(p.x + 5, p.y + 5), ImVec2(p.x + d.w * c - 5, p.y + d.h * c - 5));
                ImGui::Dummy(ImVec2(6 * c, std::max(d.h, 1) * c + 6));
            }
            auto prop = [&](const char* l) { ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(l); ImGui::SameLine(150 * ui); ImGui::SetNextItemWidth(-1); };
            prop("Name"); if (ImGui::InputText("##iname", &d.name)) ch = true;
            prop("Id"); ImGui::TextDisabled("%s", d.id.c_str()); ImGui::SameLine(); if (ImGui::SmallButton("From the name")) { std::string old = d.id; d.id.clear(); d.id = items.uniqueId(d.name); for (auto& s0 : items.start) if (s0.first == old) s0.first = d.id; ch = true; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Pickups and events find items by their id. Changing it: pickups that gave the old id give nothing.");
            int k = (int)d.kind; prop("Kind"); if (ImGui::BeginCombo("##ikind", itemKindLabel(d.kind))) { for (int i = 0; i < (int)ItemKind::Count; i++) if (ImGui::Selectable(itemKindLabel((ItemKind)i), i == k)) { d.kind = (ItemKind)i; ch = true; } ImGui::EndCombo(); }
            prop("Line under its name"); if (ImGui::InputTextWithHint("##iline", itemKindLabel(d.kind), &d.line)) ch = true;
            int sz[2] = { d.w, d.h }; prop("Spaces (across, down)"); if (ImGui::SliderInt2("##isize", sz, 1, 6)) { d.w = sz[0]; d.h = sz[1]; ch = true; }
            prop("Stack"); if (ImGui::SliderInt("##istack", &d.stack, 1, 99, d.stack == 1 ? "1 (doesn't stack)" : "%d")) ch = true;
            int ic = (int)d.icon; prop("Icon"); if (ImGui::BeginCombo("##iicon", itemIconName(d.icon))) { for (int i = 0; i < (int)ItemIcon::Count; i++) if (ImGui::Selectable(itemIconName((ItemIcon)i), i == ic)) { d.icon = (ItemIcon)i; ch = true; } ImGui::EndCombo(); }
            float tc[3] = { ((d.tint >> 16) & 255) / 255.f, ((d.tint >> 8) & 255) / 255.f, (d.tint & 255) / 255.f };
            prop("Its colour"); if (ImGui::ColorEdit3("##itint", tc)) { d.tint = ((uint32_t)(tc[0] * 255 + 0.5f) << 16) | ((uint32_t)(tc[1] * 255 + 0.5f) << 8) | (uint32_t)(tc[2] * 255 + 0.5f); ch = true; }
            prop("Or a picture"); if (ImGui::InputTextWithHint("##ipic", "a file in the pictures folder (instead of the icon)", &d.picture)) ch = true;
            if (d.kind >= ItemKind::Helmet && d.kind <= ItemKind::Feet) {   // armor is texture: its set's full-body picture
                prop("Its set's picture");
                std::vector<std::string> files; { std::error_code ec; for (auto& e : std::filesystem::directory_iterator(ArmorDir(), ec)) { std::string n = e.path().filename().string(); if (e.is_regular_file() && Lower(n).size() > 4 && Lower(n).substr(Lower(n).size() - 4) == ".png" && Lower(n).rfind("mask_", 0) != 0) files.push_back(n); } }
                std::sort(files.begin(), files.end());
                if (ImGui::BeginCombo("##iskin", d.skin.empty() ? "(none: he wears no picture for it)" : d.skin.c_str())) {
                    if (ImGui::Selectable("(none)", d.skin.empty())) { d.skin.clear(); ch = true; }
                    for (const std::string& f : files) if (ImGui::Selectable(f.c_str(), f == d.skin)) { d.skin = f; ch = true; }
                    ImGui::EndCombo();
                }
                ImGui::SetCursorPosX(150 * ui);
                if (ImGui::SmallButton("Start one from his own texture")) {   // (his bare texture, to paint the set over in a paint program)
                    auto mi = meshModels.find(game.player.bodyModel);
                    if (mi == meshModels.end() || mi->second.tex.size() != (size_t)mi->second.tw * mi->second.th * 4) Toast("Pick his body model first (Player > Body and movement)");
                    else {
                        std::error_code ec; std::filesystem::create_directories(ArmorDir(), ec);
                        std::string base = d.id + "_set"; std::string f = base + ".png"; for (int n = 2; std::filesystem::exists(ArmorDir() + "/" + f, ec); n++) f = base + "_" + std::to_string(n) + ".png";
                        if (writePng(ArmorDir() + "/" + f, mi->second.tw, mi->second.th, mi->second.tex)) { d.skin = f; ch = true; Toast("Made armor/" + f + ": paint the set over his body in it"); } else Toast("Couldn't write the picture");
                    }
                }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Saves his bare texture into the armor folder as a new picture to paint the set over.\nOnly this slot's part of it is used (the slot's mask): one picture can hold a whole set.");
                int found = 0; for (int p2 = 0; p2 < ArmorParts; p2++) { std::error_code ec; found += std::filesystem::exists(ArmorDir() + "/" + armorMaskFile(p2), ec); }
                if (found < ArmorParts) ImGui::TextColored(ImVec4(1, 0.7f, 0.4f, 1), "The armor folder needs the masks (mask_helmet.png ... mask_feet.png): %d of 5 there.", found);
                else ImGui::TextDisabled("Worn in play, his texture takes the %s mask's part of this picture.", Lower(itemKindLabel(d.kind)).c_str());
            }
            if (d.kind == ItemKind::Weapon || d.kind == ItemKind::Support) {   // weapons and shields stay models
                prop("The weapon he holds");
                if (ImGui::BeginCombo("##iweap", d.weapon.empty() ? "(the Player window's)" : d.weapon.c_str())) {
                    if (ImGui::Selectable("(the Player window's)", d.weapon.empty())) { d.weapon.clear(); ch = true; }
                    for (const WeaponDef& w : game.weapons) if ((d.kind == ItemKind::Support) == (w.kind == WeaponKind::Shield) && ImGui::Selectable(w.name.c_str(), w.name == d.weapon)) { d.weapon = w.name; ch = true; }
                    ImGui::EndCombo();
                }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Worn in play, he draws and fights with this one (its model, its moves). Made in Player > Weapons.");
            }
            prop("Value (gold)"); if (ImGui::InputInt("##ival", &d.value)) { d.value = std::max(0, d.value); ch = true; }
            prop("Flavour text"); if (ImGui::InputTextMultiline("##iflav", &d.flavour, ImVec2(-1, ImGui::GetTextLineHeight() * 3))) ch = true;
            ImGui::SeparatorText("Numbers");
            auto num = [&](const char* l, float& v, float hi, const char* fmt = "%.0f") { prop(l); ImGui::PushID(l); if (ImGui::SliderFloat("##n", &v, 0, hi, fmt)) ch = true; ImGui::PopID(); };
            if (d.kind == ItemKind::Weapon) { num("Damage", d.st.damage, 200); num("Stagger", d.st.stagger, 100); num("Stamina per swing", d.st.swingStamina, 60); }
            if (itemKindWorn(d.kind) && d.kind != ItemKind::Weapon) num("Armor", d.st.armor, 100);
            if (d.kind == ItemKind::Support) num("Block", d.st.block, 100, "%.0f %%");
            if (itemKindWorn(d.kind)) { num("Weight", d.st.weight, 30); num("Health +", d.st.health, 200); num("Stamina +", d.st.stamina, 200); num("Mana +", d.st.mana, 200); }
            else { num("Restores health", d.st.health, 400); num("Restores stamina", d.st.stamina, 200); num("Restores mana", d.st.mana, 200); }
            if (itemKindWorn(d.kind)) {
                ImGui::SeparatorText("Attributes");
                for (int a = 0; a < AttrCount; a++) { ImGui::PushID(a); prop((std::string(attrName(a)) + " +").c_str()); if (ImGui::SliderInt("##ab", &d.st.attrs[a], 0, 20)) ch = true; ImGui::PopID(); }
                for (int a = 0; a < AttrCount; a++) { ImGui::PushID(100 + a); prop((std::string("Needs ") + attrName(a)).c_str()); if (ImGui::SliderInt("##an", &d.needs[a], 0, 60, d.needs[a] ? "%d" : "nothing")) ch = true; ImGui::PopID(); }
            }
        }
        ImGui::SeparatorText("A new game starts with");
        for (int i = 0; i < (int)items.start.size(); i++) {
            auto& st = items.start[i]; const ItemDef* d = items.find(st.first); ImGui::PushID(1000 + i);
            ImGui::SetNextItemWidth(220 * ui); if (ImGui::BeginCombo("##sid", d ? d->name.c_str() : st.first.c_str())) { for (const ItemDef& o : items.defs) if (ImGui::Selectable(o.name.c_str(), &o == d)) { st.first = o.id; ch = true; } ImGui::EndCombo(); }
            ImGui::SameLine(); ImGui::SetNextItemWidth(90 * ui); if (ImGui::InputInt("##sn", &st.second)) { st.second = std::clamp(st.second, 1, 999); ch = true; }
            ImGui::SameLine(); if (ImGui::SmallButton("x")) { items.start.erase(items.start.begin() + i); ch = true; ImGui::PopID(); break; }
            ImGui::PopID();
        }
        if (ImGui::Button("Add a starting item") && !items.defs.empty()) { items.start.push_back({ items.defs[std::clamp(itemsSel, 0, (int)items.defs.size() - 1)].id, 1 }); ch = true; }
        ImGui::TextDisabled("Weapons and armor in the list are worn at the start; the rest goes into the pack.");
        ImGui::EndChild();
        if (ch) SaveItems();
        ImGui::End();
    }
