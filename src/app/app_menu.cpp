// app_menu.cpp : part of App (app.h) - the game menu in stone and iron (Lorey, 2026-12-29): Tab opens it, Q / E switch the tabs
// (Inventory, Skills, Map, Quests, Codex, System) hanging from an iron beam. Inventory: the equipment around the hero, the stats, the pack grid
// (Path of Exile: items take the spaces of their shape, R turns the held one), what an item does beside it, the quick items.
#include "app.h"
#include "uikit.h"
#include "../game/ironkit.h"
#include <sstream>
#include <filesystem>
using namespace uik;

static const int kTabCount = 6;
static const char* kTabs[kTabCount] = { "Inventory", "Skills", "Map", "Quests", "Codex", "System" };

static MenuSpace menuSpace(int rw, int rh, float vx, float vy) { MenuSpace m; m.s = rh / 1080.f; m.ox = vx + (rw - 1920 * m.s) * 0.5f; m.oy = vy; return m; }
static bool inRect(ImVec2 p, float x, float y, float w, float h) { return p.x >= x && p.x < x + w && p.y >= y && p.y < y + h; }

// the equipment slots' boxes (layout space)
static void slotBox(EquipSlot sl, float& x, float& y, float& w, float& h) {
    w = h = 96;
    switch (sl) {
    case EquipSlot::Weapon: x = 114; y = 234; h = 216; break;
    case EquipSlot::Support: x = 630; y = 234; h = 216; break;
    case EquipSlot::Chest: x = 114; y = 498; break;
    case EquipSlot::Hands: x = 630; y = 498; break;
    case EquipSlot::Legs: x = 114; y = 630; break;
    case EquipSlot::Feet: x = 630; y = 630; break;
    case EquipSlot::Helmet: x = 276; y = 660; w = h = 66; break;
    default: { const int i = (int)sl - (int)EquipSlot::Ring1; x = 354 + i * 72.f; y = 660; w = h = 66; break; }
    }
}
static const float kGridX = 894, kGridY = 234, kCell = 72, kQuick = 84;   // the pack grid (12 x 6), the quick items' boxes
static float quickX(int q) { return 840 + q * 90.f; }
static const float kQuickY = 786;
static const float kTabX = 540, kTabStep = 168;   // the tabs' middles, under their medallions on the beam

// ---------------------------------------------------------------- the item icons (Lorey's drawings), fitted into a box
void App::MenuItemIcon(ImDrawList* dl, const ItemDef& d, ImVec2 a, ImVec2 b, float alpha) {
        if (!d.picture.empty()) { int iw = 0, ih = 0; if (ID3D11ShaderResourceView* im = PictureAt(d.picture, uiClock, true, &iw, &ih)) { float k = std::min((b.x - a.x) / std::max(1, iw), (b.y - a.y) / std::max(1, ih)); ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f); dl->AddImage((ImTextureID)(intptr_t)im, ImVec2(c.x - iw * k * 0.5f, c.y - ih * k * 0.5f), ImVec2(c.x + iw * k * 0.5f, c.y + ih * k * 0.5f), ImVec2(0, 0), ImVec2(1, 1), col(0xFFFFFF, alpha)); return; } }
        if (const UiTex& t = ItemTex(d); t.srv) {   // the pixel picture: whole dots, as big as the panels' where there is room, in the middle
            const float s = rh / 1080.f, bw = b.x - a.x + 16.5f * s, bh = b.y - a.y + 16.5f * s; float px = bigPixel(s); while (px > 1 && (t.w * px > bw || t.h * px > bh)) px -= 1; if (t.w * px > bw || t.h * px > bh) px = std::min(bw / t.w, bh / t.h);
            const float x = std::round((a.x + b.x - t.w * px) * 0.5f), y = std::round((a.y + b.y - t.h * px) * 0.5f); dl->AddCallback(PointSampling, nullptr); dl->AddImage((ImTextureID)(intptr_t)t.srv.Get(), ImVec2(x, y), ImVec2(x + t.w * px, y + t.h * px), ImVec2(0, 0), ImVec2(1, 1), col(0xFFFFFF, alpha)); dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr); return;
        }
        float vw = 100, vh = 100;   // the drawing's own box
        switch (d.icon) { case ItemIcon::Sword: case ItemIcon::Arrows: vh = 300; break; case ItemIcon::Bow: vh = 400; break; case ItemIcon::Torch: case ItemIcon::Knife: case ItemIcon::Focus: vh = 200; break;
                          case ItemIcon::Shield: case ItemIcon::Helmet: vw = vh = 200; break; default: break; }
        float k = std::min((b.x - a.x) / vw, (b.y - a.y) / vh); ImVec2 o((a.x + b.x - vw * k) * 0.5f, (a.y + b.y - vh * k) * 0.5f);
        auto P = [&](float x, float y) { return ImVec2(o.x + x * k, o.y + y * k); };
        auto C = [&](uint32_t rgb) { return col(rgb, alpha); };
        auto line = [&](float x0, float y0, float x1, float y1, uint32_t c, float w) { dl->AddLine(P(x0, y0), P(x1, y1), C(c), std::max(1.f, w * k)); dl->AddCircleFilled(P(x0, y0), w * k * 0.5f, C(c)); dl->AddCircleFilled(P(x1, y1), w * k * 0.5f, C(c)); };
        auto poly = [&](std::initializer_list<float> v, uint32_t fill, uint32_t stroke = 0, float w = 0) {
            std::vector<ImVec2> p; for (auto it = v.begin(); it != v.end(); it += 2) p.push_back(P(*it, *(it + 1)));
            if (fill) uik::fillOutline(dl, p, C(fill)); if (stroke) dl->AddPolyline(p.data(), (int)p.size(), C(stroke), ImDrawFlags_Closed, std::max(1.f, w * k));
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
        case ItemIcon::Staff: line(30, 92, 70, 12, t, 6); dl->AddCircleFilled(P(71, 11), 7 * k, C(0xC9D8F0)); dl->AddCircle(P(71, 11), 7 * k, C(edge), 16, std::max(1.f, 2 * k)); line(36, 80, 44, 64, 0x5A4632, 7); break;
        case ItemIcon::Wand: line(30, 78, 66, 30, t, 5); line(66, 30, 70, 24, 0xE8E0C8, 4); for (int q = 0; q < 4; q++) { float a = q * 1.5708f + 0.785f; line(72, 22, 72 + std::cos(a) * 9, 22 + std::sin(a) * 9, 0xF0E6B8, 2); } break;
        default: poly({ 28, 34, 72, 34, 76, 78, 24, 78 }, t, edge, 4); qcurve(40, 30, 40, 22, 50, 22, edge, 5); qcurve(50, 22, 60, 22, 60, 30, edge, 5); break;
        }
    }

// ---------------------------------------------------------------- opening, closing, keys
void App::OpenGameMenu(int tab, bool always) {   // always: also in a scene or on his way through a loading zone (Esc: the game must always be able to stop)
        if (!always && (zoneRun.stage || SceneOn())) return;
        if (!playMode || menuOn) return;
        menuOn = true; menuTab = std::clamp(tab, 0, kTabCount - 1); menuTabWas = -1; menuSysAsk = -1; if (menuTab == kSystemTab) menuSys = 0; codexTurn = CodexTurning{}; menuFade = 0; menuDropAsk = -1; menuHeld = MenuHeld{}; menuHeroYaw = 0.35f; menuHeroDrag = false;
        paused = true; Capture(false); if (GetForegroundWindow() == hwnd || gameOnly) GameSnd(&PlayerSounds::menuOpen);
    }
void App::CloseGameMenu() {
        if (!menuOn) return;
        if (optOn) CloseOptions();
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
        if (mechOn && !(menuOn && menuTab == kSystemTab)) return false;   // (a mech has no pack and no map yet: only the System page)
        if (mechOn && (k == 'Q' || k == VK_PRIOR || k == 'E' || k == VK_NEXT)) return true;
        if (!menuOn) {
            if (!playMode || paused || repeat || optOn) return false;
            if (settings.keys.uses(Act::Menu, (int)k)) { OpenGameMenu(menuTab); return true; }
            if (settings.keys.uses(Act::Map, (int)k)) { OpenGameMenu(2); mapFocusQuest = false; return true; }
            if (k >= '1' && k <= '4') { UseQuickItem((int)(k - '1')); return true; }
            return false;
        }
        if (k == VK_F5 || k == VK_F8) { if (!gameOnly) CloseGameMenu(); return false; }   // (back to the editor, a replay's end: also from here)
        auto tabSnd = [&]() { UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); };
        if (k == VK_ESCAPE || (!repeat && settings.keys.uses(Act::Menu, (int)k))) { if (menuHeld.on) { MenuReturnHeld(); return true; } CloseGameMenu(); return true; }
        if ((k == 'Q' || k == VK_PRIOR || k == 'E' || k == VK_NEXT) && menuTab == 1) MenuSkillsLeave();   // (leaving the Skills tab: points not confirmed go back)
        if (k == 'Q' || k == VK_PRIOR) { MenuReturnHeld(); menuTab = (menuTab + kTabCount - 1) % kTabCount; menuDropAsk = -1; tabSnd(); return true; }
        if (k == 'E' || k == VK_NEXT) { MenuReturnHeld(); menuTab = (menuTab + 1) % kTabCount; menuDropAsk = -1; tabSnd(); return true; }
        if (menuTab == 1) return MenuSkillsKey(k, repeat);
        if (menuTab == 4) return MenuCodexKey(k); if (menuTab == kSystemTab) return MenuSystemKey(k, repeat);   // System: up / down, Enter   // Skills: the arrows pick, 1 - 6 the tree, F adds a point, X takes it back, Enter confirms
        if (menuTab == 3) {   // Quests: up / down picks, F tracks, M shows it on the map
            std::vector<std::string> order = MenuQuestOrder(); int n = (int)order.size();
            if ((k == VK_UP || k == 'W') && n) { menuQuest = (menuQuest + n - 1) % n; tabSnd(); }
            else if ((k == VK_DOWN || k == 'S') && n) { menuQuest = (menuQuest + 1) % n; tabSnd(); }
            else if (k == 'F' && !repeat && n) { const QuestState* q = questLog.find(order[std::clamp(menuQuest, 0, n - 1)]); if (q && !q->done) { questLog.tracked = q->id; QuestSync(); UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick); } }
            else if (k == 'M' && !repeat && n) { const QuestState* q = questLog.find(order[std::clamp(menuQuest, 0, n - 1)]); if (q && !q->done) { questLog.tracked = q->id; QuestSync(); } menuTab = 2; mapFocusQuest = true; tabSnd(); }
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
        const ItemDef* d = items.find(bag.quick[q]);
        if (d && d->kind == ItemKind::Potion && playMode && !menuOn && !paused) {   // in play: he drinks it (use_drink; it works on the sip, frame 16)
            auto mi = meshModels.find(game.player.bodyModel);
            if (mi != meshModels.end() && mi->second.findClip(heroClipsNow.drink) >= 0) {
                if (d->st.health > 0 && d->st.stamina <= 0 && d->st.mana <= 0 && play.health >= playRules.maxHealth) { Toast("Your health is full"); return; }
                if (heroSt.over >= 0 && heroSt.overDrink) return;   // (one at a time)
                if (heroDrink(mi->second, heroClipsNow, heroSt)) heroDrinkItem = d->id;   // (used up on the sip: a heavy hit before it wastes nothing)
                return;
            }
        }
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
void App::GameMenu(float dt) {
        if (!menuOn) { menuFade = 0; return; }
        if (!playMode) { menuOn = false; return; }
        menuFade = std::min(1.f, menuFade + dt * 8);
        ImGuiIO& io = ImGui::GetIO(); ImDrawList* dl = ImGui::GetTopMostPopupModal() ? ImGui::GetBackgroundDrawList() : ImGui::GetForegroundDrawList();   // (a question stays on top)
        MenuSpace m = menuSpace(rw, rh, vx, vy); const float s = m.s; ImVec2 mouse = m.Inv(io.MousePos);
        if (io.MouseDelta.x != 0 || io.MouseDelta.y != 0) menuMouse = true;
        bool click = ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !optOn, rclick = ImGui::IsMouseClicked(ImGuiMouseButton_Right) && !optOn;
        float fa = menuFade;
        const ImU32 all = col(0xFFFFFF, fa);
        UiWall(dl, vx, vy, (float)rw, (float)rh, menuTab == 1, fa);
        // ---- the beam with the tabs hanging from it, Q and E; what he has on the right
        { char b[8]; std::snprintf(b, sizeof b, "tabs6_%d", menuTab); IronPic(dl, b, m.P(0, 0), m.P(1920, 147), all);
          for (float x = 0; m.P(x, 0).x > vx + 0.5f; x -= 480) IronBeam(dl, m.P(x - 480, 0), m.P(x, 147), all);   // (a wider screen: the beam goes on)
          for (float x = 1920; m.P(x, 0).x < vx + rw - 0.5f; x += 480) IronBeam(dl, m.P(x, 0), m.P(x + 480, 147), all); }
        if (optOn && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && optMenu.ask == OptionsMenu::Ask::None) for (int i = mechOn ? kSystemTab : 0; i < kTabCount; i++) if (inRect(mouse, kTabX - 60 + i * kTabStep, 0, 120, 147) && optMenu.back()) { CloseOptions(); click = true; }   // (Options open: another tab leaves them - with changes, it asks first)
        if (!optOn) { UiKeyCap(dl, m.P(420, 58), "Q", s, fa); UiKeyCap(dl, m.P(1470, 58), "E", s, fa); }
        for (int i = mechOn ? kSystemTab : 0; i < kTabCount; i++) {
            const float cx = kTabX + i * kTabStep; const bool open = i == menuTab;
            UiCaps(dl, (open ? 23 : 20) * s, m.P(cx, 132), col(open ? pal::textBright : pal::textMuted, fa), kTabs[i]);
            if (click && inRect(mouse, cx - 60, 0, 120, 147) && i != menuTab) { MenuReturnHeld(); menuTab = i; menuDropAsk = -1; UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); click = false; }
        }
        {   const bool web = skillWeb.on(); const std::string n = web ? std::to_string(menuTab == 1 ? bag.gold - webProg.cost(skillWeb) : bag.gold) + " Lumen" : menuTab == 1 ? std::to_string(skillProg.available(skillTrees)) + " skill points" : std::to_string(bag.gold) + " gold";
            SpacedText(dl, 24 * s, m.P(1848, 57), col(pal::text, fa), n.c_str(), 0, 1); IronMark(dl, "mark_light", m.P(1848 - SpacedWidth(24 * s, n.c_str(), 0) / s - 27, 57), s, all);
            const std::string l = web ? std::to_string(webProg.count()) + " skills lit" : "Level " + std::to_string(bag.level); SpacedText(dl, 24 * s, m.P(72, 57), col(pal::textMuted, fa), l.c_str(), 0, 0);
        }
        // ---- the tab
        if (menuTab == 2 && menuTabWas != 2) mapOpenedFresh = true;   // (the map opens on him, or the quest marker)
        if (menuTab == 4 && menuTabWas != 4) {   // (the codex opens at a page he hasn't seen, if there is one)
            CodexLoad(); codexTurn = CodexTurning{}; const std::vector<CodexSpread> sp = codexSpreads(codexBook, codexHas); for (int i = (int)sp.size() - 1; i >= 0; i--) if (sp[i].page >= 0 && !codexHas.pages[codexBook.pages[sp[i].page].key].seen) codexAt = i;
        }
        menuTabWas = menuTab;
        std::vector<std::pair<std::string, std::string>> keys = { { "Tab", "Close" } }; if (!optOn) keys.push_back({ "Q / E", "Switch tab" });
        if (menuTab == 0) { MenuInventory(dl, m, mouse, click, rclick); keys.push_back({ "Click", menuHeld.on ? "Place" : "Pick up" }); if (menuHeld.on) keys.push_back({ "R", "Turn" }); keys.push_back({ "Shift", "Compare" }); keys.push_back({ "Drag", "Turn the hero" }); }
        else if (menuTab == 3) { MenuQuests(dl, m, mouse, click); keys.push_back({ "W / S", "Choose" }); }
        else if (menuTab == 1) { MenuSkills(dl, m, mouse, click); if (skillWeb.on()) { keys.push_back({ "Wheel", "Zoom" }); keys.push_back({ "Drag", "Move" }); } else keys.push_back({ "1 - 6", "Switch tree" }); }
        else if (menuTab == 4) { MenuCodex(dl, m, mouse, click, dt); keys = { { "Tab", "Close" }, { "Q / E", "Switch tab" }, { "A / D", "Turn the page" }, { "W / S", "Next chapter" } }; }
        else if (menuTab == kSystemTab) { const bool opt = optOn; MenuSystem(dl, m, mouse, click); if (!opt && !optOn) { keys.push_back({ "W / S", "Choose" }); keys.push_back({ "Enter", "Select" }); } if (!menuOn) return; if (optOn) keys.clear(); }
        else { MenuMap(dl, m, mouse, click, rclick); keys.push_back({ "Drag", "Move" }); keys.push_back({ "Wheel", "Zoom" }); keys.push_back({ "Right click", "Set your own marker" }); }
        UiKeyHints(dl, m.P(menuTab == 4 ? 336.f : 72.f, 1045), keys, s, 0, fa);
    }

void App::IronBeam(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 tint) { IronLoad(); IronQuads(dl, ironFind("tabs_0"), { { std::round(a.x), std::round(a.y), std::round(b.x), std::round(b.y), 8 / 640.f, 0, 168 / 640.f, 1 } }, tint); }   // a plain piece of it

void App::MenuSlot(ImDrawList* dl, const MenuSpace& m, EquipSlot sl, ImVec2 mouse, bool& click) {
        float x, y, w, h; slotBox(sl, x, y, w, h); const float s = m.s;
        const ItemDef* d = items.find(bag.eq[sl]); bool over = inRect(mouse, x, y, w, h) && menuMouse;
        const ItemDef* held = menuHeld.on ? items.find(menuHeld.it.id) : nullptr; bool fits = held && slotTakes(sl, held->kind);
        IronBox(dl, over || fits ? "slot_on" : d ? "slot_full" : "slot", m.P(x, y), m.P(x + w, y + h), s);
        if (d) MenuItemIcon(dl, *d, m.P(x + 12, y + 12), m.P(x + w - 12, y + h - 12));
        else {
            ItemDef ghost; ghost.icon = sl == EquipSlot::Helmet ? ItemIcon::Helmet : sl == EquipSlot::Chest ? ItemIcon::Coat : sl == EquipSlot::Hands ? ItemIcon::Gloves : sl == EquipSlot::Legs ? ItemIcon::Trousers : sl == EquipSlot::Feet ? ItemIcon::Boots : sl == EquipSlot::Weapon ? ItemIcon::Sword : sl == EquipSlot::Support ? ItemIcon::Shield : ItemIcon::Ring;
            ghost.tint = 0x3A3A3A; MenuItemIcon(dl, ghost, m.P(x + 15, y + 15), m.P(x + w - 15, y + h - 15), 0.45f);
        }
        if (over && click) { MenuSlotClick(sl); click = false; }
        if (over && d && !menuHeld.on) menuTip = d, menuTipSlot = (int)sl, menuTipAt = ImVec2(x + w, y);
    }

void App::MenuInventory(ImDrawList* dl, const MenuSpace& m, ImVec2 mouse, bool& click, bool& rclick) {
        const float s = m.s; menuTip = nullptr; menuTipSlot = -1;
        Pack& p = bag.pack;
        // ---- equipment: the hero in the middle, the slots around him
        UiPanel(dl, m.P(72, 162), m.P(771, 1008), s); UiTitle(dl, m.P(108, 147), "Equipment", s);
        UiArtLoad(); dl->AddRectFilled(m.P(276, 228), m.P(564, 630), col(0x070708)); for (int i = 0; i < 6; i++) dl->AddEllipseFilled(m.P(420, 420), ImVec2((144 - i * 22) * s, (190 - i * 29) * s), col(0x0A0A0B + 0x050505 * i, 1), 0, 40);   // (a dark niche; steps of light, no smooth glow)
        IronBox(dl, "frame_thin", m.P(276, 228), m.P(564, 630), s);   // (his blade may reach over it)
        if (MenuHeroDraw(dl, m, mouse)) {}   // (him, live; no body model: the still picture, or the crest)
        else if (uiHero.srv) { const float k = std::min(270.f / uiHero.w, 378.f / uiHero.h), w = uiHero.w * k, h = uiHero.h * k; dl->AddImage((ImTextureID)(intptr_t)uiHero.srv.Get(), m.P(420 - w * 0.5f, 612 - h), m.P(420 + w * 0.5f, 612)); }
        else UiLantern(dl, m.P(420, 420), "crest", s, 0.25f);
        for (int i = 0; i < (int)EquipSlot::Count; i++) MenuSlot(dl, m, (EquipSlot)i, mouse, click);
        auto fitted = [&](float cx, float cy, const std::string& t, float size, uint32_t c, float room) { const float w = SpacedWidth(size * s, t.c_str(), 0) / s; SpacedText(dl, size * s * std::min(1.f, room / std::max(1.f, w)), m.P(cx, cy), col(c), t.c_str(), 0); };
        auto under = [&](EquipSlot sl, float y, const char* none) { float x, sy, w, h; slotBox(sl, x, sy, w, h); const ItemDef* d = items.find(bag.eq[sl]); fitted(x + w * 0.5f, y, d ? d->name : none, 20, d ? pal::text : pal::textMuted, 138); };
        under(EquipSlot::Weapon, 467, "Weapon"); under(EquipSlot::Support, 467, "Support"); under(EquipSlot::Chest, 611, "Chest"); under(EquipSlot::Hands, 611, "Hands"); under(EquipSlot::Legs, 743, "Legs"); under(EquipSlot::Feet, 743, "Feet");
        fitted(309, 645, "Helmet", 18, pal::textMuted, 90); fitted(459, 645, "Rings", 18, pal::textMuted, 200);
        // the numbers
        UiRule(dl, m.P(108, 762), 624 * s, s);
        {
            const float maxH = playRules.maxHealth, maxS = playRules.maxStamina, maxM = playRules.maxMana;   // (with what he wears: UpdatePlayRules)
            char v[6][32];
            std::snprintf(v[0], 32, "%.0f / %.0f", std::max(0.f, play.health), maxH); std::snprintf(v[1], 32, "%.0f", maxS); std::snprintf(v[2], 32, "%.0f", maxM);
            { const ItemDef* wi = items.find(bag.eq[EquipSlot::Weapon]); std::snprintf(v[3], 32, "%.0f", wi ? bag.weaponDamage(items, *wi) : 0.f); }   // (with his attributes)
            std::snprintf(v[4], 32, "%.0f", bag.total(items, &ItemStats::armor)); std::snprintf(v[5], 32, "%.0f%%", bag.total(items, &ItemStats::block));
            const char* L[6] = { "Health", "Stamina", "Mana", "Damage", "Armor", "Block" };
            for (int i = 0; i < 6; i++) { const float x = 108 + (i % 3) * 216.f, y = 792 + (i / 3) * 42.f; SpacedText(dl, 22 * s, m.P(x, y), col(pal::textMuted), L[i], 0, 0); const float room = 180 * s - SpacedWidth(22 * s, L[i], 0), vw = SpacedWidth(27 * s, v[i], 0); SpacedText(dl, 27 * s * std::min(1.f, room / std::max(1.f, vw)), m.P(x + 192, y - 2), col(pal::text), v[i], 0, 1); }
            for (int a = 0; a < AttrCount; a++) {
                const float x = 108 + a * 105.f; IronBox(dl, "slot", m.P(x, 882), m.P(x + 99, 972), s); std::string nm = attrName(a); for (size_t q = 1; q < nm.size(); q++) nm[q] = (char)std::tolower((unsigned char)nm[q]);
                UiCaps(dl, 19 * s, m.P(x + 49, 901), col(pal::textMuted), nm.c_str()); SpacedText(dl, 38 * s, m.P(x + 49, 937), col(pal::text), std::to_string(bag.attrTotal(items, a)).c_str(), 0);
            }
        }
        // ---- the pack
        UiPanel(dl, m.P(810, 162), m.P(1848, 1008), s); UiTitle(dl, m.P(840, 147), "Pack", s);
        { char t[48]; std::snprintf(t, sizeof t, "%d of %d spaces used", p.spacesUsed(items), p.cols * p.rows); SpacedText(dl, 20 * s, m.P(1758, 215), col(pal::textMuted), t, 0, 1);
          const float kg = HeroLoad(), lim = bag.carryLimit(items); char w[48]; std::snprintf(w, sizeof w, "Weight %.0f / %.0f", kg, lim); SpacedText(dl, 20 * s, m.P(894, 215), kg > lim ? col(pal::worse) : col(pal::textMuted), w, 0, 0); }   // (over: he only walks, slowly)
        const float gx = kGridX, gy = kGridY, C = kCell;
        {   // the spaces, in one go
            IronLoad(); const int k = ironFind("slot"); const IronDef& sd = ironDefs()[k]; std::vector<SliceQuad> all;
            for (int j = 0; j < p.rows; j++) for (int i = 0; i < p.cols; i++) { const ImVec2 a = m.P(gx + i * C, gy + j * C), b = m.P(gx + (i + 1) * C, gy + (j + 1) * C); const auto q = nineSlice(ironTex[k].w, ironTex[k].h, sd.bx, sd.by, std::round(a.x), std::round(a.y), std::round(b.x), std::round(b.y), bigPixel(s)); all.insert(all.end(), q.begin(), q.end()); }
            IronQuads(dl, k, all, IM_COL32_WHITE);
        }
        bool overGrid = inRect(mouse, gx, gy, p.cols * C, p.rows * C);
        if (overGrid && menuMouse) { menuCurFX = (mouse.x - gx) / C; menuCurFY = (mouse.y - gy) / C; menuCurX = std::clamp((int)menuCurFX, 0, p.cols - 1); menuCurY = std::clamp((int)menuCurFY, 0, p.rows - 1); }
        bool cursorOn = (overGrid && menuMouse) || !menuMouse;
        int hover = cursorOn && !menuHeld.on ? p.at(items, menuCurX, menuCurY) : -1;
        if (menuDropAsk >= 0 && menuDropAsk != hover) menuDropAsk = -1;
        for (int i = 0; i < (int)p.items.size(); i++) {
            const PackItem& it = p.items[i]; const ItemDef* d = items.find(it.id); int w = d ? it.w(*d) : 1, h = d ? it.h(*d) : 1;
            const ImVec2 a = m.P(gx + it.x * C, gy + it.y * C), b = m.P(gx + (it.x + w) * C, gy + (it.y + h) * C); IronBox(dl, i == hover ? "slot_on" : "slot_full", a, b, s);
            if (d) MenuItemTurned(dl, *d, it.turned, ImVec2(a.x + 9 * s, a.y + 9 * s), ImVec2(b.x - 9 * s, b.y - 9 * s), 1);
            if (it.count > 1) { char n[8]; std::snprintf(n, sizeof n, "%d", it.count); UiHudText(dl, 25 * s, ImVec2(b.x - 8 * s, b.y - 15 * s), 0xFFF8E6, n, 1, s); }
        }
        if (!menuMouse && !menuHeld.on && hover < 0) IronBox(dl, "slot_on", m.P(gx + menuCurX * C, gy + menuCurY * C), m.P(gx + (menuCurX + 1) * C, gy + (menuCurY + 1) * C), s);
        if (overGrid && click) { MenuGridClick(menuCurX, menuCurY); click = false; }
        if (overGrid && rclick && hover >= 0) { MenuUseOrWear(hover); rclick = false; }
        if (hover >= 0) { const PackItem& it = p.items[hover]; const ItemDef* d = items.find(it.id); if (d) { menuTip = d; menuTipAt = ImVec2(gx + (it.x + it.w(*d)) * C, gy + it.y * C); } }
        // ---- the quick items (keys 1 to 4): put a usable item on one; right click clears it
        SpacedText(dl, 20 * s, m.P(840, kQuickY - 20), col(pal::textMuted), "Quick items, 1 to 4", 0, 0);
        for (int q = 0; q < 4; q++) {
            float x = quickX(q), y = kQuickY; const ItemDef* d = items.find(bag.quick[q]); const float Q = kQuick; bool over = inRect(mouse, x, y, Q, Q) && menuMouse;
            IronBox(dl, over ? "slot_on" : d ? "slot_full" : "slot", m.P(x, y), m.P(x + Q, y + Q), s);
            if (d) { MenuItemIcon(dl, *d, m.P(x + 15, y + 15), m.P(x + Q - 15, y + Q - 15), bag.pack.countOf(d->id) > 0 ? 1.f : 0.35f); UiHudText(dl, 25 * s, m.P(x + Q - 8, y + Q - 17), 0xFFF8E6, std::to_string(bag.pack.countOf(d->id)).c_str(), 1, s); }
            char k[4] = { (char)('1' + q), 0 }; SpacedText(dl, 18 * s, m.P(x + 12, y + 16), col(pal::textMuted), k, 0, 0);
            if (over && click && menuHeld.on) {
                const ItemDef* hd = items.find(menuHeld.it.id);
                if (hd && !itemKindWorn(hd->kind) && (hd->st.health > 0 || hd->st.stamina > 0 || hd->st.mana > 0)) { for (auto& o : bag.quick) if (o == hd->id) o.clear(); bag.quick[q] = hd->id; MenuReturnHeld(); UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick); }
                else Toast("Only things you can use go on the quick items");
                click = false;
            }
            if (over && rclick && d) { bag.quick[q].clear(); rclick = false; }
            if (over && d && !menuHeld.on) { menuTip = d; menuTipSlot = 100 + q; }
        }
        // ---- the held item: under the pointer (or the cursor), where it would go shown on the grid
        if (menuHeld.on) {
            const ItemDef* d = items.find(menuHeld.it.id);
            if (d) {
                int w = menuHeld.it.w(*d), h = menuHeld.it.h(*d);
                if (cursorOn) {
                    int x, y; MenuHeldPlace(w, h, x, y); int n = 0;
                    for (int i = 0; i < (int)p.items.size(); i++) { const ItemDef* od = items.find(p.items[i].id); int ow = od ? p.items[i].w(*od) : 1, oh = od ? p.items[i].h(*od) : 1; if (x < p.items[i].x + ow && p.items[i].x < x + w && y < p.items[i].y + oh && p.items[i].y < y + h) n++; }
                    const bool bad = n > 1; dl->AddRectFilled(m.P(gx + x * C, gy + y * C), m.P(gx + (x + w) * C, gy + (y + h) * C), bad ? IM_COL32(200, 60, 50, 70) : col(0xF4EFE2, 0.10f)); UiSquare(dl, m.P(gx + x * C, gy + y * C), m.P(gx + (x + w) * C, gy + (y + h) * C), bigPixel(s), bad ? col(pal::worse) : col(pal::textBright));
                }
                int px, py; MenuHeldPlace(w, h, px, py);
                ImVec2 c = menuMouse ? ImGui::GetIO().MousePos : m.P(gx + (px + w * 0.5f) * C, gy + (py + h * 0.5f) * C);
                const ImVec2 a(c.x - w * C * s * 0.5f, c.y - h * C * s * 0.5f), b(c.x + w * C * s * 0.5f, c.y + h * C * s * 0.5f);
                IronBox(dl, "slot_on", a, b, s, IM_COL32(255, 255, 255, 215));
                MenuItemTurned(dl, *d, menuHeld.it.turned, ImVec2(a.x + 9 * s, a.y + 9 * s), ImVec2(b.x - 9 * s, b.y - 9 * s), 1);
                if (menuHeld.it.count > 1) { char n[8]; std::snprintf(n, sizeof n, "%d", menuHeld.it.count); UiHudText(dl, 25 * s, ImVec2(b.x - 8 * s, b.y - 15 * s), 0xFFF8E6, n, 1, s); }
            }
        }
        // ---- what it does, on its own slab (Shift: what is worn above it)
        const ItemDef* tip = menuTip ? menuTip : menuHeld.on ? items.find(menuHeld.it.id) : nullptr;
        if (!tip) { IronBox(dl, "slab", m.P(1212, 696), m.P(1815, 969), s); SpacedText(dl, 21 * s, m.P(1513, 832), col(pal::textMuted), "Point at something to see what it is.", 0); return; }
        const ItemDef* worn = menuTip && menuTipSlot >= 0 && menuTipSlot < 100 ? nullptr : bag.wornFor(items, *tip);
        const float top = MenuTooltip(dl, m, *tip, worn, 969, menuTip && menuTipSlot < 0 && menuDropAsk >= 0, menuHeld.on ? "In your hand" : nullptr);
        if (worn && ImGui::GetIO().KeyShift) MenuTooltip(dl, m, *worn, nullptr, top - 12, false, "Worn now");
    }
// an item's icon in its box, turned a quarter when it lies turned in the pack
void App::MenuItemTurned(ImDrawList* dl, const ItemDef& d, bool turned, ImVec2 a, ImVec2 b, float alpha) {
        if (!turned) { MenuItemIcon(dl, d, a, b, alpha); return; }
        ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f); float hw = (b.y - a.y) * 0.5f, hh = (b.x - a.x) * 0.5f;   // (drawn upright in the swapped box, then turned)
        int v0 = dl->VtxBuffer.Size; MenuItemIcon(dl, d, ImVec2(c.x - hw, c.y - hh), ImVec2(c.x + hw, c.y + hh), alpha);
        for (int i = v0; i < dl->VtxBuffer.Size; i++) { ImVec2& p = dl->VtxBuffer[i].pos; float x = p.x - c.x, y = p.y - c.y; p = ImVec2(c.x - y, c.y + x); }
    }

static std::string fmtNum(float v, bool percent) { char t[32]; if (std::fabs(v - std::round(v)) < 1e-3f) std::snprintf(t, sizeof t, percent ? "%.0f%%" : "%.0f", v); else std::snprintf(t, sizeof t, percent ? "%.1f%%" : "%.1f", v); return t; }
// an item on a stone slab, its lower edge at `bottom`, as high as it needs (273 at least); returns its upper edge
float App::MenuTooltip(ImDrawList* dl, const MenuSpace& m, const ItemDef& d, const ItemDef* worn, float bottom, bool dropAsk, const char* heading) {
        const float s = m.s, x = 1212, w = 603, L = x + 27, R = x + w - 27; const std::vector<ItemLine> ls = itemLines(d, worn);
        bool scales = false, needs = false, ok = true; std::string sc = "Scales with", nd = "Needs"; static const char* full[] = { "Strength", "Dexterity", "Constitution", "Intelligence", "Wisdom", "Charisma" };
        for (int a = 0; a < AttrCount; a++) { if (d.st.scale[a] > 0.001f) { sc += std::string(scales ? ", " : " ") + full[a] + " " + scaleGrade(d.st.scale[a]); scales = true; } if (d.needs[a] > 0) { nd += std::string(needs ? ", " : " ") + std::to_string(d.needs[a]) + " " + full[a]; needs = true; ok &= bag.attrs[a] >= d.needs[a]; } }
        const std::vector<std::string> fl = d.flavour.empty() ? std::vector<std::string>() : UiWrap(d.flavour, 23 * s, (R - L) * s); const bool keys = !heading;
        const float h = std::max(273.f, std::ceil((84 + (float)((ls.size() + 1) / 2) * 32 + (scales ? 32 : 0) + (needs ? 32 : 0) + (float)fl.size() * 28 + (fl.empty() ? 0 : 6) + (keys ? 60 : 18)) / 3) * 3), y = bottom - h;
        UiShadow(dl, m.P(x, y), m.P(x + w, y + h), s, 0.6f); IronBox(dl, "slab", m.P(x, y), m.P(x + w, y + h), s);
        const std::string sub = heading ? std::string(heading) : d.line.empty() ? std::string(itemKindLabel(d.kind)) : d.line; const float sw = SpacedWidth(20 * s, sub.c_str(), 0); SpacedText(dl, 20 * s, m.P(R, y + 38), col(pal::textMuted), sub.c_str(), 0, 1);
        { const float nw = UiCapsWidth(33 * s, d.name.c_str()), room = (R - L - 18) * s - sw; UiCaps(dl, 33 * s * std::min(1.f, room / std::max(1.f, nw)), m.P(L, y + 36), col(pal::textBright), d.name.c_str(), 0); }
        float cy = y + 82;
        for (size_t i = 0; i < ls.size(); i++) {   // two beside each other
            const ItemLine& l = ls[i]; const float lx = i % 2 ? L + 291 : L; const bool better = l.lowerBetter ? l.diff < 0 : l.diff > 0; std::string dd = l.hasDiff ? (l.diff > 0 ? "+" : "") + fmtNum(l.diff, l.percent) : "";
            SpacedText(dl, 21 * s, m.P(lx, cy), col(pal::textMuted), l.label.c_str(), 0, 0); SpacedText(dl, 26 * s, m.P(lx + 200, cy - 1), col(pal::text), fmtNum(l.value, l.percent).c_str(), 0, 1); if (!dd.empty()) SpacedText(dl, 24 * s, m.P(lx + 208, cy - 1), col(better ? pal::better : pal::worse), dd.c_str(), 0, 0);
            if (i % 2 || i + 1 == ls.size()) cy += 32;
        }
        auto fit = [&](const std::string& t, uint32_t c, float room) { const float tw = SpacedWidth(21 * s, t.c_str(), 0) / s; SpacedText(dl, 21 * s * std::min(1.f, room / std::max(1.f, tw)), m.P(L, cy), col(c), t.c_str(), 0, 0); };
        if (scales) { const std::string now = d.kind == ItemKind::Weapon ? "hits for " + fmtNum(std::round(bag.weaponDamage(items, d)), false) : ""; const float nw = SpacedWidth(21 * s, now.c_str(), 0) / s; fit(sc, pal::textMuted, R - L - nw - 14); SpacedText(dl, 21 * s, m.P(R, cy), col(pal::text), now.c_str(), 0, 1); cy += 32; }
        if (needs) { if (!ok) { nd += ". You have"; bool f = false; for (int a = 0; a < AttrCount; a++) if (d.needs[a] > bag.attrs[a]) { nd += std::string(f ? ", " : " ") + std::to_string(bag.attrs[a]); f = true; } nd += ": weaker until then"; } fit(nd + ".", ok ? pal::better : pal::worse, R - L); cy += 32; }
        if (!fl.empty()) { cy += 6; for (const std::string& l : fl) { SpacedText(dl, 23 * s, m.P(L, cy), col(pal::text), l.c_str(), 0, 0); cy += 28; } }
        if (keys) {
            float kx = L - 3; auto key = [&](const char* k, const char* what) { const float kw = UiKeyCap(dl, m.P(kx, y + h - 33), k, s) / s; SpacedText(dl, 21 * s, m.P(kx + kw + 9, y + h - 34), col(pal::text), what, 0, 0); kx += kw + 9 + SpacedWidth(21 * s, what, 0) / s + 27; };
            if (itemKindWorn(d.kind)) key("F", "Equip"); else if (d.st.health > 0 || d.st.stamina > 0 || d.st.mana > 0) key("F", "Use");
            key("X", dropAsk ? "Again to drop it" : "Drop"); if (d.w != d.h) key("R", "Turn");
        }
        return y;
    }

// ---------------------------------------------------------------- what he wears shows: his texture, his weapons
const std::string& App::HeroSword() const {   // the worn Weapon item's weapon (Player > Weapons); else the one the Player window gives him
        if (Dressed()) if (const ItemDef* d = items.find(bag.eq[EquipSlot::Weapon])) if (!d->weapon.empty()) return d->weapon;
        return game.equipSword;
    }
bool App::HeroTwoHanded() const {   // the worn weapon's kind says "Two-handed": Lorey's greatsword clips (gs_*, v34), if his model has them
        if (!Dressed()) return false;
        const ItemDef* d = items.find(bag.eq[EquipSlot::Weapon]); if (!d || d->weapon.empty()) return false;
        std::string ln = Lower(d->line); if (ln.find("two-handed") == std::string::npos && ln.find("two handed") == std::string::npos) return false;
        auto wd = std::find_if(game.weapons.begin(), game.weapons.end(), [&](const WeaponDef& w) { return w.name == d->weapon; }); if (wd == game.weapons.end() || wd->kind != WeaponKind::Sword) return false;
        auto mi = meshModels.find(game.player.bodyModel); return mi != meshModels.end() && mi->second.findClip("gs_guard") >= 0 && mi->second.findClip("gs_light_1_strike") >= 0;
    }
const std::string& App::HeroShield() const {
        static const std::string none; if (HeroTwoHanded() || Learned("vow_lone_blade")) return none;   // (both hands on the sword: the shield stays out of it)
        if (Dressed()) if (const ItemDef* d = items.find(bag.eq[EquipSlot::Support])) if (!d->weapon.empty()) return d->weapon;
        return game.equipShield;
    }
static ArmorPicture armorPictureFrom(const std::string& path) { ArmorPicture p; if (!readImage(path, p.w, p.h, p.rgba)) p = ArmorPicture{}; return p; }
static int64_t fileStamp(const std::string& path) { std::error_code ec; auto t = std::filesystem::last_write_time(path, ec); return ec ? 0 : (int64_t)t.time_since_epoch().count(); }
void App::HeroSkinStep() {   // (each frame his body is drawn) the texture made again when what he wears, or one of its pictures, changes
        if (!Dressed() || game.player.bodyModel.empty()) { if (heroSkinSRV) { titleOld.push_back(heroSkinSRV); heroSkinSRV.Reset(); } if (skinJob.valid()) skinJob.get(); heroSkinKey.clear(); return; }
        const bool wait = heroSkinKey.empty() || !shotDir.empty();   // (the first time he must not stand there undressed)
        if (skinJob.valid()) { if (!wait && skinJob.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return; HeroSkinTake(skinJob.get()); }
        if (uiClock - heroSkinCheckAt < 0.5) return;   // (twice a second: a picture saved in a paint program shows up in play)
        heroSkinCheckAt = uiClock;
        static const EquipSlot slotOf[ArmorParts] = { EquipSlot::Helmet, EquipSlot::Chest, EquipSlot::Hands, EquipSlot::Legs, EquipSlot::Feet };
        const KeeperLook look = KeeperNow(); const std::string head = game.player.bodyModel + "|" + std::to_string(look.hair) + "," + std::to_string(look.eyes);   // (his own hair and eyes, under what he wears)
        std::array<std::string, ArmorParts> worn, mask; for (int p = 0; p < ArmorParts; p++) { const ItemDef* d = items.find(bag.eq[slotOf[p]]); if (d && !d->skin.empty()) worn[p] = ArmorDir() + "/" + d->skin; mask[p] = ArmorDir() + "/" + armorMaskFile(p); }
        auto mi = meshModels.find(game.player.bodyModel); if (mi == meshModels.end()) return;
        if (!skinBody || skinBodyOf != game.player.bodyModel || skinBodyFrom != (const void*)mi->second.tex.data() || skinBody->w != mi->second.tw || skinBody->h != mi->second.th) { auto b = std::make_shared<ArmorPicture>(); b->w = mi->second.tw; b->h = mi->second.th; b->rgba = mi->second.tex; skinBody = b; skinBodyOf = game.player.bodyModel; skinBodyFrom = mi->second.tex.data(); }
        auto make = [look, head, worn, mask, was = heroSkinKey, plain = skinBody]() {
            SkinMade r; r.key = head; bool any = look.repaints();
            for (int p = 0; p < ArmorParts; p++) { r.key += "|" + worn[p]; if (!worn[p].empty()) { r.key += ":" + std::to_string(fileStamp(worn[p])); any = true; } }
            for (int p = 0; p < ArmorParts; p++) r.key += "|" + std::to_string(fileStamp(mask[p]));
            if (r.key == was) return r; r.masks = ArmorParts;
            if (!any || !plain->ok()) return r;   // (nothing with a set picture worn: his own texture)
            ArmorPicture body = *plain; repaintKeeper(body, look); std::array<ArmorPicture, ArmorParts> masks, sets; std::array<const ArmorPicture*, ArmorParts> use{}; r.masks = 0;
            for (int p = 0; p < ArmorParts; p++) { masks[p] = armorPictureFrom(mask[p]); r.masks += masks[p].ok(); if (!worn[p].empty()) { sets[p] = armorPictureFrom(worn[p]); if (sets[p].ok()) use[p] = &sets[p]; } }
            ArmorPicture out; if (composeArmor(body, masks, use, out) == 0) { if (!look.repaints()) return r; out = body; }
            r.pic = std::move(out); return r;
        };
        if (wait) HeroSkinTake(make()); else skinJob = std::async(std::launch::async, make);
    }
void App::HeroSkinTake(SkinMade&& s) {
        if (s.masks < 0) return; LogD("The hero's texture made again (armor, hair, eyes)"); heroSkinKey = s.key; heroSkinPic = std::move(s.pic); armorMasksFound = s.masks;
        if (heroSkinSRV) { titleOld.push_back(heroSkinSRV); heroSkinSRV.Reset(); }   // (this frame may still draw with it)
        if (armorMasksFound < ArmorParts && !armorMasksTold) { armorMasksTold = true; Toast("Armor: put mask_helmet.png ... mask_feet.png in the project's armor folder"); }
        const ArmorPicture& out = heroSkinPic; if (!out.ok()) return;
        D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)out.w; d.Height = (UINT)out.h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;   // (like the model's own)
        D3D11_SUBRESOURCE_DATA sd{ out.rgba.data(), (UINT)out.w * 4, 0 };
        ComPtr<ID3D11Texture2D> t; if (SUCCEEDED(dev->CreateTexture2D(&d, &sd, &t))) dev->CreateShaderResourceView(t.Get(), nullptr, &heroSkinSRV);
    }

void App::UpdatePlayRules() {
        playRules = game.player;
        if (!playMode) return;
        playRules.damageTaken *= difficulty(journeyHard).damage;
        if (wardLeft > 0) playRules.damageTaken *= 0.5f;   // (the Ward spell)
        playRules.damageTaken *= armorTakes(bag.total(items, &ItemStats::armor));   // (what he wears: softening - 50 armor lets two thirds through, 100 half)
        {   // carrying too much: he only walks, slowly (Constitution raises the limit)
            bool over = HeroLoad() > bag.carryLimit(items) + 1e-3f;
            if (over) { playRules.walkSpeed = std::min(playRules.walkSpeed, std::max(0.5f, playRules.walkSpeed * 0.45f)); playRules.canSprint = false; }
            if (over && !overloaded) Toast("Carrying too much: you can only walk slowly"); overloaded = over;
        }
        {   // the skill trees: what his levels give, and what the ranks he has do
            const float lv = skillWeb.on() ? 0.f : (float)skillProg.levelsGained;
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

// (the Item maker: app_itemmaker.cpp)
