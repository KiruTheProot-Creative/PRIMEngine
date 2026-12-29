// app_web.cpp : part of App (app.h) - the one skill tree (skillweb.h; the project's skill_trees*.json, Lorey's): reading it, what its lit nodes do
// (SkillFx, the moves he has learned, the vows), and the menu's Skills tab: the web, zoomed with the wheel and dragged, the chosen skill beside it.
// Lit for Lumen, at a shrine or a lit beacon. A project without the file keeps the old trees (app_skills.cpp).
#include "app.h"
#include "uikit.h"
#include <functional>
#include <sstream>
using namespace uik;

static const uint32_t kLight = 0xF4EFE2, kDim = 0x6E6A62, kBetter = 0xA9C491, kWorse = 0xD58B80;
static const char* kAttr[] = { "Strength", "Dexterity", "Constitution", "Intelligence", "Wisdom", "Charisma" };

void App::LoadSkillWeb() {   // the newest skill_trees*.json in the project (its folder, or one inside it)
        skillWeb = SkillWeb{}; webFx.clear(); if (projectDir.empty()) return;
        std::vector<std::pair<std::string, std::string>> names;
        std::function<void(const std::string&, int)> look = [&](const std::string& dir, int deep) {
            for (const VfsEntry& ve : vfsList(dir)) {
                const std::string n = fs::u8path(ve.name).filename().u8string(), l = Lower(n); if (n.empty() || n == "." || n == "..") continue;
                if (ve.dir) { if (deep < 3 && l != "worlds" && l != "saves" && l != "textures" && l != "sounds" && l[0] != '_') look(dir + "/" + n, deep + 1); continue; }
                if (l.rfind("skill_trees", 0) == 0 && l.size() > 5 && l.substr(l.size() - 5) == ".json") names.push_back({ n, dir + "/" + n });
            }
        };
        look(projectDir, 0); if (names.empty()) return; std::sort(names.begin(), names.end());
        std::string text, why; if (!vfsRead(names.back().second, text) || !skillWeb.load(text, &why)) { skillWeb = SkillWeb{}; Toast(names.back().first + " couldn't be read: " + why); return; }
        for (const WebNode& n : skillWeb.nodes) for (const auto& f : n.fx) { bool known = false; for (int i = 0; i < kWebEffectCount; i++) known |= f.first == kWebEffects[i]; if (!known) LogW("skill tree: \"" + n.name + "\" has an effect the game doesn't know: " + f.first); }
        LogI("Skill tree: " + names.back().first + ", " + std::to_string(skillWeb.nodes.size()) + " skills");
    }
void App::WebBegin(const std::string& talent) {   // a new journey (or one from before the tree): his talent's start
        if (!skillWeb.on()) return; std::string b = Lower(talent); webProg.begin(skillWeb, skillWeb.start(b) >= 0 ? b : "swordsman"); WebChanged();
    }
void App::WebAll() {   // (a play test: everything that is finished, vows left out - they take something away)
        if (!skillWeb.on()) return; int lots = 1 << 30; std::string why; bool more = true;
        while (more) { more = false; for (size_t i = 0; i < skillWeb.nodes.size(); i++) if (skillWeb.nodes[i].kind != WebNode::Vow && webProg.light(skillWeb, (int)i, lots, why)) more = true; }
        const auto up = webProg.confirm(skillWeb, lots); for (int a = 0; a < AttrCount; a++) bag.attrs[a] += up[a]; WebChanged(); UpdatePlayRules();
    }
void App::WebChanged() { webFx.clear(); for (const std::string& id : webProg.lit) { const int n = skillWeb.find(id); if (n >= 0) for (const auto& f : skillWeb.nodes[n].fx) webFx[f.first] += f.second; } }
bool App::Learned(const char* what) const { return skillWeb.on() && SkillFx((std::string("unlock ") + what).c_str()) > 0; }

// ---------------------------------------------------------------- what they do in a fight
void App::HeroLearnedMoves(CombatClips& c, bool two) const {   // the moves he knows (without a tree: as before)
        if (!skillWeb.on()) return;
        c.learn(Move::Light4, Learned("light_4")); c.learn(Move::Light5, Learned("light_5")); c.learn(Move::RiseSlam, Learned(two ? "gs_rise_slam" : "rise_slam")); c.learn(Move::Spin, Learned(two ? "gs_spin" : "light_spin"));
        c.learn(Move::SprintCut, Learned("sprint_attack")); c.learn(Move::Counter, !two && Learned("counter_cut")); c.learn(Move::Charge, !two && Learned("shield_charge"));
        const int more = (int)std::lround(SkillFx("parry_window")); c.parryFrom = std::max(1, c.parryFrom - more); c.parryTo += std::max(0, more - 1);   // (a frame earlier, then later)
    }
float App::HeroLoad() const {   // what he carries (worn armor lighter by its skill)
        float w = bag.carried(items); const float k = SkillFx("armor_weight") / 100; if (k == 0) return w;
        for (int s = 0; s < (int)EquipSlot::Count; s++) if (const ItemDef* d = items.find(bag.eq.slot[s])) if (d->st.armor > 0) w += d->st.weight * k; return std::max(0.f, w);
    }
void App::HeroSwingBegins() {   // a cut begins: what makes this one stronger (each only once: the first after a parry, a roll, a spell, a change of weapon)
        heroSwingMul = 1; heroSwingSpell.clear(); if (!skillWeb.on() || isShieldMove(heroCombat.move)) return;
        if (afterParryT > 0) { heroSwingMul *= 1 + SkillFx("damage_after_parry") / 100; afterParryT = 0; }
        if (afterRollT > 0) { heroSwingMul *= 1 + SkillFx("damage_after_roll") / 100; afterRollT = 0; }
        if (afterSpellT > 0) { heroSwingMul *= 1 + SkillFx("damage_after_spell") / 100; if (Learned("spellblade")) heroSwingSpell = heroCastSpell; afterSpellT = 0; }
        if (afterSwapT > 0) { if (Learned("skirmisher")) heroSwingMul *= 1.15f; afterSwapT = 0; }
    }
float App::HeroHitExtra(Move mv, bool two, bool behind, bool stunned, float& stag) const {   // on top of the weapon's own: what his skills make of this hit
        if (!skillWeb.on() || isShieldMove(mv)) return 1; float k = heroSwingMul; auto add = [&](const char* fx) { k *= 1 + SkillFx(fx) / 100; };
        const ItemDef* wi = items.find(bag.eq[EquipSlot::Weapon]); if (wi && Lower(wi->line).find("dagger") != std::string::npos) add("damage_dagger");
        if (mv == Move::Light2) add("damage_second_hit"); if (mv == Move::Light3) add("damage_third_hit"); if (behind) add("damage_behind"); if (stunned) add("damage_stunned");
        if (isCharged(mv)) { add("damage_charged"); stag *= 1 + SkillFx("stagger_charged") / 100; } if (play.health < playRules.maxHealth * 0.5f) add("damage_low_health");
        if (!two && Learned("vow_lone_blade")) k *= 1.3f; return k;
    }
void App::HeroHitLands(Move mv, const WorldObject* o, V3 at) {   // his blade has just hit someone
        if (!skillWeb.on()) return; if (isLight(mv)) stam.value = std::min(stam.max, stam.value + SkillFx("stamina_per_hit")); if (!isShieldMove(mv)) afterBladeT = 5;
        if (heroSwingSpell.empty() || !o) return; const SpellDef* sd = spellBook.find(heroSwingSpell); heroSwingSpell.clear(); if (!sd || sd->effect != SpellEffect::Bolt) return;   // (Spellblade: this cut carries the spell's element)
        SpellTouch(*sd, *o, at);
    }
void App::SpellTouch(const SpellDef& sd, const WorldObject& o, V3 at) {   // a blade or an arrow that carries a spell's element: a third of the spell, in its colour
        ParticleSettings ps; ps.rate = 0; ps.burst = 34; ps.life = 0.5f; ps.spread = 180; ps.speed = 4; ps.drag = 1.5f; ps.size0 = 0.14f; ps.size1 = 0.02f; ps.color0 = 0xFFFFFF; ps.glow = 3; SpawnFx(ps, at, { 0, 1, 0 }, sd.tint);
        FoeHit(o, sd.power * (1 + SkillFx("spell_power") / 100) * 0.33f, sd.stun * 0.33f, at, player.feet);
    }
void App::HeroFinished() {   // a finisher is over
        if (!skillWeb.on()) return; stam.value = std::min(stam.max, stam.value + SkillFx("finisher_stamina")); play.health = std::min(playRules.maxHealth, play.health + playRules.maxHealth * SkillFx("finisher_health") / 100);
    }
void App::WebStep(double dt) {   // (each frame in play)
        for (float* t : { &afterParryT, &afterRollT, &afterSpellT, &afterSwapT, &afterBladeT }) *t = std::max(0.f, *t - (float)dt); heroSinceRoll += (float)dt;
        const bool bow = HeroBowWeapon(); if (!HeroSword().empty()) { if (webBowWas >= 0 && webBowWas != (bow ? 1 : 0)) afterSwapT = 6; webBowWas = bow ? 1 : 0; }
        if (heroGuardBroke && stam.value > stam.max * 0.5f) heroGuardBroke = false;
        if (skillWeb.on() && Learned("vow_lone_blade") && !bag.eq[EquipSlot::Support].empty()) { std::string why; if (bag.unequip(items, EquipSlot::Support, why)) { Toast("Vow of the Lone Blade: nothing in the other hand"); UpdatePlayRules(); } }
        // a parry that met nothing (Vow of Cold Steel: it costs him everything)
        const bool p = heroCombat.guard == CombatState::Parry || heroCombat.guard == CombatState::ParryRecover; if (p && !webParryWas) webParryMet = false; if (!p && webParryWas && !webParryMet && Learned("vow_cold_steel")) stam.spend(stam.value); webParryWas = p;
    }

// ---------------------------------------------------------------- where he can light them: at a shrine or a lit beacon (a play test from the editor: anywhere)
bool App::WebMayLight() const {
        if (journeySlot < 0) return true; if (heroResting) return true;
        for (const WorldObject& o : objects) { const bool shrine = o.kind == ObjKind::Checkpoint, beacon = o.kind == ObjKind::Beacon && inv.has(o.id); if ((!shrine && !beacon) || Gone(o)) continue; const V3 d = o.pos - player.feet; if (d.x * d.x + d.z * d.z < (shrine ? 16 : 49) && std::fabs(d.y) < 4) return true; }
        return false;
    }
void App::WebLight() {
        std::string why; if (!WebMayLight()) why = "Skills are lit at a shrine or a lit beacon"; else if (webProg.light(skillWeb, webSel, bag.gold, why)) { UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick); return; }
        Toast(why); UiSnd(&PlayerSounds::pauseBack, &PlayerSounds::uiBack);
    }
void App::WebConfirm() {
        if (webProg.pending.empty()) return; const int n = (int)webProg.pending.size(); const auto up = webProg.confirm(skillWeb, bag.gold); for (int a = 0; a < AttrCount; a++) bag.attrs[a] += up[a];
        const float hp = playRules.maxHealth, mn = playRules.maxMana; WebChanged(); UpdatePlayRules(); play.health = std::max(1.f, play.health + std::max(0.f, playRules.maxHealth - hp)); mana += std::max(0.f, playRules.maxMana - mn); stam.max = playRules.maxStamina;
        Toast(std::to_string(n) + (n == 1 ? " skill lit" : " skills lit")); UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick);
    }

// ---------------------------------------------------------------- the Skills tab
static void ringOf(ImDrawList* dl, ImVec2 c, float r, ImU32 fill, ImU32 line, float th) { dl->AddCircleFilled(c, r, fill, 28); dl->AddCircle(c, r, line, 28, th); }
static std::vector<std::string> wrapText(App* a, const std::string& text, float size, float width) {
    std::vector<std::string> out; std::string line, word; std::istringstream f(text);
    while (f >> word) { std::string t = line.empty() ? word : line + " " + word; if (!line.empty() && a->SpacedWidth(size, t.c_str(), 0.01f) > width) { out.push_back(line); line = word; } else line = t; }
    if (!line.empty()) out.push_back(line); return out;
}
void App::WebView(bool whole) {   // the whole tree, or what he has lit
        if (whole) { webZoom = 0.36f; webMid = { 0, 0 }; return; }
        float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; for (const WebNode& n : skillWeb.nodes) if (webProg.has(n.id)) { x0 = std::min(x0, n.x); x1 = std::max(x1, n.x); y0 = std::min(y0, n.y); y1 = std::max(y1, n.y); }
        if (x0 > x1) { WebView(true); return; } webMid = { (x0 + x1) * 0.5f, (y0 + y1) * 0.5f }; webZoom = std::clamp(std::min(1100.f / (x1 - x0 + 520), 700.f / (y1 - y0 + 420)), 0.36f, 1.15f);
    }
void App::MenuWeb(ImDrawList* dl, const MenuSpace& m, ImVec2 mouse, bool& click) {
        const float s = m.s, X0 = 72, Y0 = 148, X1 = 1428, Y1 = 1008; const ImGuiIO& io = ImGui::GetIO(); const bool may = WebMayLight(); const int left = bag.gold - webProg.cost(skillWeb);
        if (webSel < 0 || webSel >= (int)skillWeb.nodes.size()) { webSel = std::max(0, skillWeb.find(webProg.start)); WebView(false); }
        // ---- the web: the wheel zooms where the pointer is, dragging moves it
        const bool in = inRectM(mouse, X0, Y0, X1 - X0, Y1 - Y0); const ImVec2 mid((X0 + X1) * 0.5f, (Y0 + Y1) * 0.5f);
        if (in && io.MouseWheel != 0) { const ImVec2 at(webMid.x + (mouse.x - mid.x) / webZoom, webMid.y + (mouse.y - mid.y) / webZoom); webZoom = std::clamp(webZoom * std::pow(1.15f, io.MouseWheel), 0.3f, 1.8f); webMid = { at.x - (mouse.x - mid.x) / webZoom, at.y - (mouse.y - mid.y) / webZoom }; }
        if (in && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) { webDrag = true; webDragged = 0; } if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) webDrag = false;
        if (webDrag) { webDragged += std::fabs(io.MouseDelta.x) + std::fabs(io.MouseDelta.y); if (webDragged > 6) { webMid.x -= io.MouseDelta.x / s / webZoom; webMid.y -= io.MouseDelta.y / s / webZoom; } }
        webMid.x = std::clamp(webMid.x, -1600.f, 1600.f); webMid.y = std::clamp(webMid.y, -1250.f, 1250.f);
        UiPanel(dl, m.P(X0, Y0), m.P(X1, Y1), s); dl->PushClipRect(m.P(X0 + 6, Y0 + 6), m.P(X1 - 6, Y1 - 6), true);
        const float z = webZoom, k = std::clamp(z, 0.42f, 1.2f); auto P = [&](float x, float y) { return m.P(mid.x + (x - webMid.x) * z, mid.y + (y - webMid.y) * z); };
        auto size = [&](const WebNode& n) { return (n.kind == WebNode::Start ? 30.f : n.kind == WebNode::Vow ? 24.f : n.kind == WebNode::Big ? 21.f : 11.f) * k; };
        UiCrest(dl, P(0, 0), 74 * z * s, col(pal::crest, 0.5f));
        for (const auto& l : skillWeb.links) {
            const WebNode &a = skillWeb.nodes[l.first], &b = skillWeb.nodes[l.second]; const int lit = (webProg.has(a.id) ? 1 : 0) + (webProg.has(b.id) ? 1 : 0); const bool dead = !a.ready || !b.ready;
            dl->AddLine(P(a.x, a.y), P(b.x, b.y), lit == 2 ? col(kLight, 0.95f) : lit == 1 && !dead ? col(0xA59F93, 0.75f) : col(kDim, dead ? 0.16f : 0.45f), (lit == 2 ? 4.f : 2.f) * std::max(0.6f, k) * s);
        }
        int hov = -1; std::vector<std::pair<int, float>> names;
        for (int i = 0; i < (int)skillWeb.nodes.size(); i++) {
            const WebNode& n = skillWeb.nodes[i]; const ImVec2 c = P(n.x, n.y); const float r = size(n) * s; const bool lit = webProg.lit.count(n.id) > 0, wait = !lit && webProg.has(n.id), can = n.ready && !lit && !wait && webProg.reached(skillWeb, i);
            if (in && menuMouse) { const float dx = io.MousePos.x - c.x, dy = io.MousePos.y - c.y, R = std::max(r, 13 * s) + 3 * s; if (dx * dx + dy * dy < R * R) hov = i; }
            if (c.x < m.P(X0, 0).x - 60 || c.x > m.P(X1, 0).x + 60 || c.y < m.P(0, Y0).y - 60 || c.y > m.P(0, Y1).y + 60) continue;
            const ImU32 fill = lit ? col(kLight) : wait ? col(0xC9A860) : col(0x15130F, n.ready ? 0.95f : 0.6f), line = lit ? col(0xFFFFFF) : wait ? col(0xF2D79A) : can ? col(kLight) : col(kDim, n.ready ? 0.9f : 0.28f); const float th = (can ? 2.4f : 1.6f) * s;
            if (lit || wait) UiGlow(dl, c, r * 2.2f, wait ? 0xE3A65A : 0xF4EFE2, 0.28f);
            if (n.kind == WebNode::Start) { ringOf(dl, c, r, fill, line, 3 * s); dl->AddCircle(c, r * 0.72f, lit ? col(0x2C1D10, 0.7f) : line, 28, 1.5f * s); }
            else if (n.kind == WebNode::Vow) { dl->AddRectFilled(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), fill); dl->AddRect(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), line, 0, 0, th); dl->AddRect(ImVec2(c.x - r * 0.68f, c.y - r * 0.68f), ImVec2(c.x + r * 0.68f, c.y + r * 0.68f), lit || wait ? col(0x2C1D10, 0.7f) : line, 0, 0, 1.2f * s); }
            else if (n.kind == WebNode::Big) UiDiamond(dl, c, r * 1.15f, fill, line, th); else ringOf(dl, c, r, fill, line, th);
            if (n.kind == WebNode::Start || !n.mark.empty()) {   // a sword in it: a new attack (a finisher: point down)
                const ImU32 q = lit || wait ? col(0x2C1D10) : line; const float h = r * 0.62f, d = n.mark == "finisher" ? -1.f : 1.f; dl->AddLine(ImVec2(c.x, c.y - h * d), ImVec2(c.x, c.y + h * d), q, 2.2f * k * s); dl->AddLine(ImVec2(c.x - h * 0.5f, c.y + h * 0.42f * d), ImVec2(c.x + h * 0.5f, c.y + h * 0.42f * d), q, 2.2f * k * s);
            }
            if (i == webSel) { const float q = r + 9 * s; dl->AddRect(ImVec2(c.x - q, c.y - q), ImVec2(c.x + q, c.y + q), col(kLight), 0, 0, 2 * s); }
            const bool name = n.ready && (n.kind == WebNode::Start || n.kind == WebNode::Vow || (n.kind == WebNode::Big && (z >= 0.55f || lit || wait)) || z >= 1.0f); if (name || i == webSel) names.push_back({ i, r });
        }
        for (const auto& q : names) { const WebNode& n = skillWeb.nodes[q.first]; const ImVec2 c = P(n.x, n.y); const float y = c.y + q.second * (n.kind == WebNode::Big ? 1.15f : 1.f) + 17 * s; const std::string t = n.ready ? n.name : "Not open yet"; SpacedText(dl, 17 * s, ImVec2(c.x + 1.5f * s, y + 2 * s), col(0x000000, 0.8f), t.c_str(), 0.01f); SpacedText(dl, 17 * s, ImVec2(c.x, y), col(webProg.has(n.id) || q.first == webSel ? 0xFFFFFF : 0xDCD6C8), t.c_str(), 0.01f); }
        dl->PopClipRect();
        // ---- his attributes, how many are lit; what he has chosen but not confirmed
        std::array<int, AttrCount> up{}; for (const std::string& id : webProg.pending) { const int n = skillWeb.find(id); if (n >= 0) for (int a = 0; a < AttrCount; a++) up[a] += skillWeb.nodes[n].attrs[a]; }
        dl->AddRectFilled(m.P(X0 + 18, Y0 + 18), m.P(X0 + 268, Y0 + 212), col(0x0E0C0A, 0.82f)); float y = Y0 + 42;
        for (int a = 0; a < 5; a++) { SpacedText(dl, 18 * s, m.P(X0 + 34, y), col(0xA59F93), kAttr[a], 0.01f, 0); const std::string v = std::to_string(bag.attrTotal(items, a) + up[a]); SpacedText(dl, 19 * s, m.P(X0 + 252, y), col(up[a] ? kBetter : 0xF4EFE2), v.c_str(), 0.01f, 1); y += 27; }
        SpacedText(dl, 18 * s, m.P(X0 + 34, y + 6), col(0xA59F93), "Skills lit", 0.01f, 0); SpacedText(dl, 19 * s, m.P(X0 + 252, y + 6), col(0xF4EFE2), std::to_string(webProg.count()).c_str(), 0.01f, 1);
        auto button = [&](float x, float yy, float w, const char* t) { const bool over = inRectM(mouse, x, yy, w, 40) && menuMouse; dl->AddRectFilled(m.P(x, yy), m.P(x + w, yy + 40), col(over ? 0x3A352C : 0x1B1814, 0.95f)); dl->AddRect(m.P(x, yy), m.P(x + w, yy + 40), col(0xA59F93, over ? 0.9f : 0.45f), 0, 0, 1.5f * s); SpacedText(dl, 18 * s, m.P(x + w * 0.5f, yy + 20), col(0xDCD6C8), t, 0.03f); if (over) hov = -1; if (over && click) { click = false; webDrag = false; return true; } return false; };
        if (button(X0 + 18, Y1 - 58, 150, "Whole tree")) WebView(true); if (button(X0 + 178, Y1 - 58, 130, "My path")) WebView(false);
        if (!may) SpacedText(dl, 19 * s, m.P((X0 + X1) * 0.5f, Y0 + 34), col(0xE3A65A), "Skills are lit at a shrine or a lit beacon", 0.02f);
        // (a click on a skill picks it - let go without dragging; the chosen one again lights it)
        if (in && click) click = false; if (in && ImGui::IsMouseReleased(ImGuiMouseButton_Left) && webDragged <= 6 && hov >= 0) { if (hov == webSel) WebLight(); else { webSel = hov; UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); } }
        // ---- the chosen one
        const float px = 1460, pw = 388; UiPanel(dl, m.P(px, Y0), m.P(px + pw, Y1), s); const WebNode& n = skillWeb.nodes[webSel]; const float tx = px + 28, tw = (pw - 56) * s; y = Y0 + 40;
        static const char* kinds[] = { "SKILL", "GREAT SKILL", "VOW", "THE BEGINNING" }; std::string kd = n.mark == "attack" ? "NEW ATTACK" : n.mark == "finisher" ? "NEW FINISHER" : kinds[n.kind]; const std::string road = n.road == "duelist" ? "The Duelist" : n.road == "heavy" ? "The Heavy" : n.road == "wall" ? "The Wall" : n.branch.empty() ? "" : std::string(1, (char)std::toupper(n.branch[0])) + n.branch.substr(1);
        SpacedText(dl, 15 * s, m.P(tx, y), col(0xA59F93), kd.c_str(), 0.12f, 0); SpacedText(dl, 16 * s, m.P(px + pw - 28, y), col(0xA59F93), road.c_str(), 0.02f, 1); y += 40;
        for (const std::string& l : wrapText(this, n.ready ? n.name : "Not open yet", 32 * s, tw)) { SpacedText(dl, 32 * s, m.P(tx, y), col(0xFFFFFF), l.c_str(), 0.01f, 0); y += 38; } y += 8;
        for (const std::string& l : wrapText(this, n.ready ? n.effect : "This part of the tree is still being made.", 22 * s, tw)) { SpacedText(dl, 22 * s, m.P(tx, y), col(0xDCD6C8), l.c_str(), 0.01f, 0); y += 30; } y += 14;
        if (n.ready && !n.price.empty()) {   // a vow: what it takes
            const std::vector<std::string> ls = wrapText(this, n.price, 20 * s, tw - 28 * s); const float h = 46 + ls.size() * 27.f; dl->AddRectFilled(m.P(tx, y), m.P(px + pw - 28, y + h), col(0x3A1512, 0.9f)); dl->AddRect(m.P(tx, y), m.P(px + pw - 28, y + h), col(kWorse, 0.8f), 0, 0, 1.5f * s);
            SpacedText(dl, 14 * s, m.P(tx + 14, y + 20), col(kWorse), "THE PRICE", 0.12f, 0); float q = y + 46; for (const std::string& l : ls) { SpacedText(dl, 20 * s, m.P(tx + 14, q), col(0xF4EFE2), l.c_str(), 0.01f, 0); q += 27; } y += h + 22;
        }
        bool any = false; for (int a = 0; a < AttrCount; a++) any |= n.attrs[a] != 0;
        if (n.ready && any) { SpacedText(dl, 14 * s, m.P(tx, y), col(0xA59F93), "RAISES", 0.12f, 0); y += 30; for (int a = 0; a < AttrCount; a++) if (n.attrs[a]) { const std::string t = "+" + std::to_string(n.attrs[a]) + " " + kAttr[a]; SpacedText(dl, 21 * s, m.P(tx, y), col(kBetter), t.c_str(), 0.01f, 0); y += 30; } y += 12; }
        const bool lit = webProg.lit.count(n.id) > 0, wait = !lit && webProg.has(n.id); std::string why; const bool can = may && webProg.canLight(skillWeb, webSel, bag.gold, why); if (!may && !lit) why = "Only at a shrine or a lit beacon";
        dl->AddLine(m.P(tx, y), m.P(px + pw - 28, y), col(0xA59F93, 0.4f), 1.5f * s); y += 30;
        if (lit) SpacedText(dl, 22 * s, m.P(tx, y), col(0xFFFFFF), "Lit", 0.01f, 0); else if (wait) SpacedText(dl, 22 * s, m.P(tx, y), col(0xE3A65A), "Chosen, not confirmed", 0.01f, 0);
        else if (n.ready) { const int c = webProg.nextPrice(skillWeb, webSel); SpacedText(dl, 22 * s, m.P(tx, y), col(0xDCD6C8), "Costs", 0.01f, 0); const std::string t = std::to_string(c) + " Lumen"; SpacedText(dl, 22 * s, m.P(px + pw - 28, y), col(c <= left ? 0xF4EFE2 : kWorse), t.c_str(), 0.01f, 1); }
        y = Y1 - 176; const bool padOn = padLast && pad.connected; (void)padOn;
        auto key = [&](const char* q, const std::string& t, bool on) { const float kw = UiKeyCap(dl, m.P(tx, y), q, s, 17) / s; float yy = y; const std::vector<std::string> ls = wrapText(this, t, 19 * s, tw - (kw + 12) * s); for (const std::string& l : ls) { SpacedText(dl, 19 * s, m.P(tx + kw + 12, yy), col(0xDCD6C8, on ? 1.f : 0.45f), l.c_str(), 0.01f, 0); yy += 23; } y += 42 + (ls.size() > 1 ? 14.f : 0.f); };
        key("F", can ? "Light it" : lit || wait ? "Light it" : why, can); key("X", "Take the last one back", !webProg.pending.empty());
        key("ENTER", webProg.pending.empty() ? "Confirm" : "Confirm " + std::to_string(webProg.pending.size()) + " for " + std::to_string(webProg.cost(skillWeb)) + " Lumen", !webProg.pending.empty());
    }
bool App::MenuWebKey(WPARAM k, bool repeat) {
        const int dx = (k == VK_LEFT || k == 'A') ? -1 : (k == VK_RIGHT || k == 'D') ? 1 : 0, dy = (k == VK_UP || k == 'W') ? -1 : (k == VK_DOWN || k == 'S') ? 1 : 0;
        if ((dx || dy) && webSel >= 0 && webSel < (int)skillWeb.nodes.size()) {   // the nearest one that way (joined ones before others)
            const WebNode& c = skillWeb.nodes[webSel]; int best = -1; float bs = 1e9f;
            for (int i = 0; i < (int)skillWeb.nodes.size(); i++) { if (i == webSel) continue; const WebNode& n = skillWeb.nodes[i]; const float ox = n.x - c.x, oy = n.y - c.y, along = ox * dx + oy * dy, side = std::fabs(dx ? oy : ox); if (along < 6) continue; float sc = along + side * 2.2f; if (std::find(c.joined.begin(), c.joined.end(), i) != c.joined.end()) sc *= 0.45f; if (sc < bs) { bs = sc; best = i; } }
            if (best >= 0) { webSel = best; menuMouse = false; const WebNode& n = skillWeb.nodes[best]; const float hx = 520 / webZoom, hy = 330 / webZoom; webMid.x = std::clamp(webMid.x, n.x - hx, n.x + hx); webMid.y = std::clamp(webMid.y, n.y - hy, n.y + hy); UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); }
            return true;
        }
        if (repeat) return true;
        if (k == 'F') WebLight(); else if (k == 'X') { if (webProg.takeBack()) UiSnd(&PlayerSounds::pauseBack, &PlayerSounds::uiBack); } else if (k == VK_RETURN || k == VK_SPACE) WebConfirm();
        return true;
    }
