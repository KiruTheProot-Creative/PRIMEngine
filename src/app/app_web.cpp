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
        FoeHit(o, sd.power * (1 + SkillFx("spell_power") / 100) * 0.33f, sd.stun * 0.33f, at, player.feet); if (auto er = enemyRt.find(o.id); er != enemyRt.end()) er->second.spellT = 5;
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
void App::WebView(bool whole) {   // the whole tree, or what he has lit
        if (whole) { webZoom = 0.36f; webMid = { 0, 0 }; return; }
        float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; for (const WebNode& n : skillWeb.nodes) if (webProg.has(n.id)) { x0 = std::min(x0, n.x); x1 = std::max(x1, n.x); y0 = std::min(y0, n.y); y1 = std::max(y1, n.y); }
        if (x0 > x1) { WebView(true); return; } webMid = { (x0 + x1) * 0.5f, (y0 + y1) * 0.5f }; webZoom = std::clamp(std::min(1100.f / (x1 - x0 + 520), 700.f / (y1 - y0 + 420)), 0.36f, 1.15f);
    }
void App::MenuWeb(ImDrawList* dl, const MenuSpace& m, ImVec2 mouse, bool& click) {   // on the dark wall itself, the chosen skill in a panel beside it
        const float s = m.s, gp = bigPixel(s), X0 = 0, Y0 = 150, X1 = 1428, Y1 = 1014; const ImGuiIO& io = ImGui::GetIO(); const bool may = WebMayLight(); const int left = bag.gold - webProg.cost(skillWeb);
        if (webSel < 0 || webSel >= (int)skillWeb.nodes.size()) { webSel = std::max(0, skillWeb.find(webProg.start)); WebView(false); }
        // ---- what lies over the tree takes the mouse first
        struct B { float x, y, w; const char* t; int what; }; const B bs[] = { { 72, 159, 54, "+", 0 }, { 132, 159, 54, "-", 1 }, { 192, 159, 159, "Whole tree", 2 }, { 357, 159, 135, "My path", 3 } }; int overB = -1;
        for (int i = 0; i < 4; i++) if (menuMouse && inRectM(mouse, bs[i].x, bs[i].y, bs[i].w, 48)) overB = i;
        const bool overBox = overB >= 0 || inRectM(mouse, 72, 219, 240, 222);
        // ---- the web: the wheel zooms where the pointer is, dragging moves it
        const bool in = inRectM(mouse, X0, Y0, X1 - X0, Y1 - Y0) && !overBox; const ImVec2 mid(750, 580); auto zoomAt = [&](float by, ImVec2 q) { const ImVec2 at(webMid.x + (q.x - mid.x) / webZoom, webMid.y + (q.y - mid.y) / webZoom); webZoom = std::clamp(webZoom * by, 0.3f, 1.8f); webMid = { at.x - (q.x - mid.x) / webZoom, at.y - (q.y - mid.y) / webZoom }; };
        if (in && io.MouseWheel != 0) zoomAt(std::pow(1.15f, io.MouseWheel), mouse);
        if (in && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) { webDrag = true; webDragged = 0; } if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) webDrag = false;
        if (webDrag) { webDragged += std::fabs(io.MouseDelta.x) + std::fabs(io.MouseDelta.y); if (webDragged > 6) { webMid.x -= io.MouseDelta.x / s / webZoom; webMid.y -= io.MouseDelta.y / s / webZoom; } }
        webMid.x = std::clamp(webMid.x, -1600.f, 1600.f); webMid.y = std::clamp(webMid.y, -1250.f, 1250.f);
        if (overB >= 0 && click) { click = false; if (overB == 0) zoomAt(1.25f, mid); else if (overB == 1) zoomAt(0.8f, mid); else WebView(overB == 2); UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); }
        dl->PushClipRect(ImVec2(std::min(m.P(0, 0).x, vx), m.P(0, Y0).y), m.P(X1, Y1), true);
        const float z = webZoom; auto P = [&](float x, float y) { return m.P(mid.x + (x - webMid.x) * z, mid.y + (y - webMid.y) * z); };
        // (how many screen pixels one of a node's picture pixels gets: whole, so all of them stay sharp)
        auto big = [&](float world, int pic) { return std::max(1.f, std::round(world * z * s / pic)); };
        const float pS = big(35.4f, 13), pB = big(67.2f, 26), pV = big(77.5f, 28), pSt = big(92, 36);
        auto half = [&](const WebNode& n) { return n.kind == WebNode::Start ? pSt * 18 : n.kind == WebNode::Vow ? pV * 14 : n.kind == WebNode::Big ? pB * 13 : pS * 6.5f; };
        for (const auto& l : skillWeb.links) {
            const WebNode &a = skillWeb.nodes[l.first], &b = skillWeb.nodes[l.second]; const int lit = (webProg.has(a.id) ? 1 : 0) + (webProg.has(b.id) ? 1 : 0); const bool dead = !a.ready || !b.ready;
            dl->AddLine(P(a.x, a.y), P(b.x, b.y), lit == 2 ? col(0xE2DDCD) : lit == 1 && !dead ? col(0x7F828B) : col(0x3B3D43, dead ? 0.45f : 1.f), std::max(2.f, std::round((lit == 2 ? 10.f : 7.f) * z * s)));
        }
        { const float k = std::max(1.f, std::round(150 * z * s / 52)); IronMark(dl, "crest_mid", P(0, 0), s, IM_COL32_WHITE, k / gp); }
        int hov = -1; std::vector<std::pair<int, float>> names; static const char* kPic[4] = { "node_small_", "node_big_", "node_vow_", "node_start_" };
        for (int i = 0; i < (int)skillWeb.nodes.size(); i++) {
            const WebNode& n = skillWeb.nodes[i]; const ImVec2 c0 = P(n.x, n.y), c(std::round(c0.x), std::round(c0.y)); const float r = half(n); const bool lit = webProg.lit.count(n.id) > 0, wait = !lit && webProg.has(n.id), can = n.ready && !lit && !wait && webProg.reached(skillWeb, i);
            if (in && menuMouse) { const float dx = io.MousePos.x - c.x, dy = io.MousePos.y - c.y, R = std::max(r, 15 * s) + 3 * s; if (dx * dx + dy * dy < R * R) hov = i; }
            if (c.x < m.P(X0, 0).x - 400 || c.x > m.P(X1, 0).x + 60 || c.y < m.P(0, Y0).y - 60 || c.y > m.P(0, Y1).y + 60) continue;
            const int t = n.kind == WebNode::Start ? 3 : n.kind == WebNode::Vow ? 2 : n.kind == WebNode::Big ? 1 : 0; const float px = t == 3 ? pSt : t == 2 ? pV : t == 1 ? pB : pS; const std::string pic = std::string(kPic[t]) + (wait ? "3" : lit ? "2" : can ? "1" : "0");
            IronMark(dl, pic.c_str(), c, s, IM_COL32(255, 255, 255, n.ready ? 255 : 110), px / gp);
            if (n.kind == WebNode::Start || !n.mark.empty()) {   // a sword in it: a new attack (a finisher: point down)
                const ImU32 q = lit || wait ? col(0x101014) : col(can ? 0xE3E3E3 : 0x8B867B); const float h = std::round(r * 0.46f), w = px, d = n.mark == "finisher" ? -1.f : 1.f, g = c.y + std::round(h * 0.38f) * d; dl->AddRectFilled(ImVec2(c.x - w, c.y - h), ImVec2(c.x + w, c.y + h), q); dl->AddRectFilled(ImVec2(c.x - 3 * w, g - w), ImVec2(c.x + 3 * w, g + w), q);
            }
            if (i == webSel) { const float q = std::round(r + 4 * gp); UiSquare(dl, ImVec2(c.x - q, c.y - q), ImVec2(c.x + q, c.y + q), gp, col(pal::textBright)); }
            const bool name = n.ready && (n.kind == WebNode::Start || n.kind == WebNode::Vow || (n.kind == WebNode::Big && (z >= 0.55f || lit || wait)) || z >= 1.0f); if (name || i == webSel) names.push_back({ i, r });
        }
        for (const auto& q : names) {
            const WebNode& n = skillWeb.nodes[q.first]; const ImVec2 c = P(n.x, n.y); const float size = (n.kind == WebNode::Small ? 17 : 19) * s, y = c.y + q.second + 15 * s; const std::string t = n.ready ? n.name : "Not open yet"; const float w = SpacedWidth(size, t.c_str(), 0) * 0.5f + 6 * s;
            dl->AddRectFilled(ImVec2(std::round(c.x - w), std::round(y - 11 * s)), ImVec2(std::round(c.x + w), std::round(y + 12 * s)), col(0x0D0C0C, 0.78f)); SpacedText(dl, size, ImVec2(c.x, y), col(webProg.has(n.id) || q.first == webSel ? 0xFFFFFF : 0xBDBDBD, n.ready ? 1.f : 0.6f), t.c_str(), 0);
        }
        dl->PopClipRect();
        for (int i = 0; i < 4; i++) { const ImVec2 a = m.P(bs[i].x, bs[i].y), b = m.P(bs[i].x + bs[i].w, bs[i].y + 48); if (i > 1) UiButton(dl, a, b, i == overB, bs[i].t, 23 * s, s); else { IronBox(dl, i == overB ? "slot_on" : "key", a, b, s); SpacedText(dl, 30 * s, ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f - 3 * s), col(pal::textBright), bs[i].t, 0); } }
        // ---- his attributes; what he has chosen but not confirmed counts already
        std::array<int, AttrCount> up{}; for (const std::string& id : webProg.pending) { const int n = skillWeb.find(id); if (n >= 0) for (int a = 0; a < AttrCount; a++) up[a] += skillWeb.nodes[n].attrs[a]; }
        IronBox(dl, "slab", m.P(72, 219), m.P(312, 441), s); UiCaps(dl, 21 * s, m.P(96, 246), col(pal::textMuted), "Attributes", 0); float y = 281;
        for (int a = 0; a < 5; a++) { SpacedText(dl, 21 * s, m.P(96, y), col(up[a] ? 0xFFFFFF : 0xC8C8C8), kAttr[a], 0, 0); const std::string v = std::to_string(bag.attrTotal(items, a) + up[a]); SpacedText(dl, 21 * s, m.P(288, y), col(up[a] ? kBetter : pal::textBright), v.c_str(), 0, 1); y += 30; }
        if (!may) { const char* t = "Skills are lit at a shrine or a lit beacon"; const float w = SpacedWidth(23 * s, t, 0) / s + 66; IronBox(dl, "slab", m.P(750 - w * 0.5f, 159), m.P(750 + w * 0.5f, 210), s); SpacedText(dl, 23 * s, m.P(750, 184), col(pal::textBright), t, 0); }
        // (a click on a skill picks it - let go without dragging; the chosen one again lights it)
        if (in && click) click = false; if (in && ImGui::IsMouseReleased(ImGuiMouseButton_Left) && webDragged <= 6 && hov >= 0) { if (hov == webSel) WebLight(); else { webSel = hov; UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); } }
        // ---- the chosen one
        const float px = 1452, pw = 396, tx = px + 39, R = px + pw - 39, tw = (R - tx) * s; UiPanel(dl, m.P(px, 162), m.P(px + pw, 1008), s); const WebNode& n = skillWeb.nodes[webSel];
        static const char* kinds[] = { "Small skill", "Great skill", "Vow", "Where you begin" }; const std::string road = n.road == "duelist" ? "The Duelist" : n.road == "heavy" ? "The Heavy" : n.road == "wall" ? "The Wall" : n.branch.empty() ? "" : std::string(1, (char)std::toupper(n.branch[0])) + n.branch.substr(1);
        const std::string kd = std::string(n.mark == "attack" ? "New attack" : n.mark == "finisher" ? "New finisher" : kinds[n.kind]) + (road.empty() || n.kind == WebNode::Start ? "" : ", " + road);
        { const float w = UiCapsWidth(20 * s, kd.c_str()); UiCaps(dl, 20 * s * std::min(1.f, tw / std::max(1.f, w)), m.P(tx, 216), col(pal::textMuted), kd.c_str(), 0); } y = 252;
        for (const std::string& l : UiWrap(n.ready ? n.name : "Not open yet", 33 * s, tw)) { UiCaps(dl, 31 * s, m.P(tx, y), col(0xF0F0F0), l.c_str(), 0); y += 36; } y += 3; UiRule(dl, m.P(tx, y), tw, s); y += 36;
        for (const std::string& l : UiWrap(n.ready ? n.effect : "This part of the tree is still being made.", 25 * s, tw)) { SpacedText(dl, 25 * s, m.P(tx, y), col(0xF0F0F0), l.c_str(), 0, 0); y += 32; } y += 6;
        bool any = false; int na = 0; for (int a = 0; a < AttrCount; a++) { any |= n.attrs[a] != 0; na += n.attrs[a] != 0; }
        if (n.ready && any) {
            const float h = 48 + na * 31.f; IronBox(dl, "slot_full", m.P(tx, y), m.P(R, y + h), s); UiCaps(dl, 21 * s, m.P(tx + 16, y + 24), col(pal::textMuted), "Raises", 0); float q = y + 55;
            for (int a = 0; a < AttrCount; a++) if (n.attrs[a]) { const std::string t = "+" + std::to_string(n.attrs[a]) + " " + kAttr[a]; SpacedText(dl, 23 * s, m.P(tx + 16, q), col(0xFFFFFF), t.c_str(), 0, 0); q += 31; } y += h + 18;
        }
        if (n.ready && !n.price.empty()) {   // a vow: what it takes
            const std::vector<std::string> ls = UiWrap(n.price, 22 * s, tw - 32 * s); const float h = 48 + ls.size() * 28.f; dl->AddRectFilled(m.P(tx, y), m.P(R, y + h), col(0x2A100E)); UiSquare(dl, m.P(tx, y), m.P(R, y + h), gp, col(0x5C2A24));
            UiCaps(dl, 21 * s, m.P(tx + 16, y + 24), col(0xF0B9B3), "The price", 0); float q = y + 54; for (const std::string& l : ls) { SpacedText(dl, 22 * s, m.P(tx + 16, q), col(0xF0B9B3), l.c_str(), 0, 0); q += 28; } y += h + 18;
        }
        // ---- what can be done with it: three buttons, each with its key
        const bool lit = webProg.lit.count(n.id) > 0, wait = !lit && webProg.has(n.id); std::string why; const bool can = may && webProg.canLight(skillWeb, webSel, bag.gold, why); if (!may && !lit) why = "Only at a shrine or a lit beacon";
        const std::string state = lit ? "Lit" : wait ? "Not confirmed yet" : !n.ready ? "" : can ? "Can light now" : why; { std::vector<std::string> ls = UiWrap(state, 21 * s, tw); float q = 748 - ((float)ls.size() - 1) * 26; for (const std::string& l : ls) { SpacedText(dl, 21 * s, m.P(tx, q), col(can ? pal::better : pal::textMuted), l.c_str(), 0, 0); q += 26; } }
        auto act = [&](float yy, const char* k, const std::string& t, bool on, uint32_t rgb = 0) {
            const bool over = on && menuMouse && inRectM(mouse, tx - 9, yy, R - tx + 18, 63); UiButton(dl, m.P(tx - 9, yy), m.P(R + 9, yy + 63), on && (over || rgb), "", 0, s, on ? 1.f : 0.7f); const float kw = UiKeyWidth(k, s), room = tw - kw - 36 * s, w = UiCapsWidth(25 * s, t.c_str()); UiKeyCap(dl, m.P(tx + 12, yy + 29), k, s, on ? 1.f : 0.6f);
            UiCaps(dl, 25 * s * std::min(1.f, room / std::max(1.f, w)), ImVec2(m.P(tx + 24, 0).x + kw, m.P(0, yy + 29).y), col(on ? (rgb ? rgb : pal::text) : 0x8C867A), t.c_str(), 0); const bool hit = over && click; if (hit) click = false; return hit;
        };
        const int c = !lit && !wait && n.ready ? webProg.nextPrice(skillWeb, webSel) : 0; const int np = (int)webProg.pending.size();
        if (act(774, "F", c > 0 ? "Light it: " + std::to_string(c) + " Lumen" : "Light it", can, 0xFFFFFF)) WebLight();
        if (act(846, "X", "Take one back", np > 0) && webProg.takeBack()) UiSnd(&PlayerSounds::pauseBack, &PlayerSounds::uiBack);
        if (act(918, "Enter", np ? "Confirm " + std::to_string(np) + (np > 1 ? " skills" : " skill") : "Confirm", np > 0, np ? 0xFFFFFF : 0)) WebConfirm(); (void)left;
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
