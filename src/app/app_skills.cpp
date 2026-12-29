// app_skills.cpp : part of App (app.h) - the skill trees (the project's skills.txt, the Skill trees window) and the menu's Skills tab
// (Lorey's Skills.dc.html): the six trees on the left with his attributes, his level and XP; the tree (use bars that rise as he fights,
// skills joined by lines: owned, bought in part, can buy now, locked); the chosen skill with its ranks. F adds a point, X takes back an
// unconfirmed one, Enter confirms. Levels come from XP; each gives skill points and a little health, stamina and mana.
#include "app.h"
#include "uikit.h"
#include <sstream>
using namespace uik;

static const char* kTreeNames[] = { "Strength", "Dexterity", "Constitution", "Intelligence", "Wisdom", "Charisma" };
static const uint32_t kGold = 0xBCA86E;

void App::LoadSkillTrees() { skillTrees = SkillTrees{}; if (projectDir.empty() || !skillTrees.load(projectDir + "/skills.txt")) skillTrees = SkillTrees::examples(); LoadSkillWeb(); }
void App::SaveSkillTrees() { if (!projectDir.empty() && !skillTrees.save(projectDir + "/skills.txt")) Toast("Couldn't save skills.txt"); }

static std::vector<std::string> skillWrap(App* a, const std::string& text, float size, float width) {
    std::vector<std::string> out; std::string line, word; std::istringstream f(text);
    while (f >> word) { std::string t = line.empty() ? word : line + " " + word; if (!line.empty() && a->SpacedWidth(size, t.c_str(), 0.01f) > width) { out.push_back(line); line = word; } else line = t; }
    if (!line.empty()) out.push_back(line);
    return out;
}
static void dashedLine(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 c, float th, float on, float off) {
    float dx = b.x - a.x, dy = b.y - a.y, L = std::sqrt(dx * dx + dy * dy); if (L < 0.5f) return; dx /= L; dy /= L;
    for (float t = 0; t < L; t += on + off) { float e = std::min(L, t + on); dl->AddLine(ImVec2(a.x + dx * t, a.y + dy * t), ImVec2(a.x + dx * e, a.y + dy * e), c, th); }
}
static void diamondPts(ImVec2 c, float r, ImVec2* q) { q[0] = ImVec2(c.x, c.y - r); q[1] = ImVec2(c.x + r, c.y); q[2] = ImVec2(c.x, c.y + r); q[3] = ImVec2(c.x - r, c.y); }

// ---------------------------------------------------------------- the tree itself (the menu and the editor draw the same): o its top left, z its scale
void App::SkillTreeDraw(ImDrawList* dl, ImVec2 o, float z, int tree, const SkillProgress& p, const std::string& sel, const std::string& hover, float fa) {
        auto P = [&](float x, float y) { return ImVec2(o.x + x * z, o.y + y * z); };
        auto cl = [&](uint32_t rgb, float a = 1) { return col(rgb, a * fa); };
        // the use bars: a faint line 0 to 100, gold up to his level, ticks every 20, the name and level under it
        for (const UseSkill& u : skillTrees.uses) {
            if (u.tree != tree) continue;
            float lv = p.use(u.id);
            dl->AddLine(P(u.x, skillUseY(0)), P(u.x, skillUseY(100)), cl(0xA9A9A9, 0.22f), 2 * z);
            if (lv > 0) dl->AddLine(P(u.x, skillUseY(0)), P(u.x, skillUseY(lv)), cl(kGold), 4 * z);
            for (int v = 20; v <= 100; v += 20) dl->AddLine(P(u.x - 8, skillUseY((float)v)), P(u.x + 8, skillUseY((float)v)), v <= lv ? cl(0xD2D2D2) : cl(0xA9A9A9, 0.4f), 2 * z);
            std::string nm = u.name; for (char& ch : nm) ch = (char)std::toupper((unsigned char)ch);
            SpacedText(dl, 14 * z, P(u.x - 6, skillUseY(0) + 50), cl(0xBFBFBF), nm.c_str(), 0.18f, 0);
            std::string l = "use level " + std::to_string((int)lv); SpacedText(dl, 18 * z, P(u.x - 6, skillUseY(0) + 72), cl(0xD2D2D2), l.c_str(), 0.01f, 0);
        }
        // the lines: a skill and the ones it needs (lit: the one before is his, and this one isn't locked)
        auto lit = [&](const SkillDef& d) { SkillProgress::State s = p.state(skillTrees, d); return s == SkillProgress::Owned || s == SkillProgress::Partial; };
        for (const SkillDef& d : skillTrees.skills) {
            if (d.tree != tree) continue;
            for (const std::string& n : d.needs) {
                const SkillDef* a = skillTrees.find(n); if (!a || a->tree != tree) continue;
                bool on = lit(*a) && p.state(skillTrees, d) != SkillProgress::Locked;
                if (on) dl->AddLine(P(a->x, a->y), P(d.x, d.y), cl(0xACACAC), 3 * z); else dashedLine(dl, P(a->x, a->y), P(d.x, d.y), cl(0xA9A9A9, 0.28f), 2 * z, 6 * z, 6 * z);
            }
        }
        // the skills: a diamond (its state), the name, a pip a rank, what it needs while locked
        for (const SkillDef& d : skillTrees.skills) {
            if (d.tree != tree) continue;
            SkillProgress::State st = p.state(skillTrees, d); int r = p.rank(d.id), R = (int)d.ranks.size();
            ImVec2 c = P(d.x, d.y), q[4]; diamondPts(c, 25.5f * z, q);
            if (d.id == sel) { ImVec2 o4[4]; diamondPts(c, 39.6f * z, o4); dl->AddPolyline(o4, 4, cl(0xE3E3E3), ImDrawFlags_Closed, 1.2f * z); }
            else if (d.id == hover) { ImVec2 o4[4]; diamondPts(c, 39.6f * z, o4); dl->AddPolyline(o4, 4, cl(0xE3E3E3, 0.35f), ImDrawFlags_Closed, 1 * z); }
            switch (st) {
            case SkillProgress::Owned: UiGlow(dl, c, 44 * z, 0xA9A9A9, 0.35f * fa); dl->AddConvexPolyFilled(q, 4, cl(0xACACAC)); break;
            case SkillProgress::Partial: UiGlow(dl, c, 36 * z, 0xA9A9A9, 0.18f * fa); dl->AddConvexPolyFilled(q, 4, cl(0x262626, 0.95f)); dl->AddPolyline(q, 4, cl(0xACACAC), ImDrawFlags_Closed, 2 * z); break;
            case SkillProgress::Buy: UiGlow(dl, c, 40 * z, 0xA7A7A7, 0.3f * fa); dl->AddConvexPolyFilled(q, 4, cl(0x1C1C1C, 0.9f)); dl->AddPolyline(q, 4, cl(kGold), ImDrawFlags_Closed, 2 * z); break;
            default: dl->AddConvexPolyFilled(q, 4, cl(0x101010, 0.92f)); for (int e = 0; e < 4; e++) dashedLine(dl, q[e], q[(e + 1) % 4], cl(0xA9A9A9, 0.45f), 1 * z, 4 * z, 3 * z); break;
            }
            bool locked = st == SkillProgress::Locked; int need = R > 0 ? d.ranks[std::min(r, R - 1)].needUse : 0; bool hasNeed = locked && need > 0;
            float nx = d.x + 40, ny = d.y + (hasNeed ? -15.f : -5.f);
            SpacedText(dl, 20 * z, P(nx, ny), locked ? cl(0x999999) : cl(0xE3E3E3), d.name.c_str(), 0.01f, 0);
            for (int k = 0; k < R; k++) { ImVec2 pc = P(nx + 5 + k * 12, ny + 19); if (k < r) UiDiamond(dl, pc, 5 * z, cl(0xD2D2D2)); else UiDiamond(dl, pc, 5 * z, 0, cl(0xA9A9A9, 0.5f), 1 * z); }
            if (hasNeed) { std::string t = "needs use " + std::to_string(need); SpacedText(dl, 15 * z, P(nx, ny + 34), cl(0x999999), t.c_str(), 0.01f, 0); }
        }
    }
std::string App::SkillTreeHit(ImVec2 local, int tree) const {   // the skill under a point (tree space): its diamond or its name
        for (const SkillDef& d : skillTrees.skills) if (d.tree == tree && ((std::fabs(local.x - d.x) + std::fabs(local.y - d.y) < 30) || (local.x > d.x + 30 && local.x < d.x + 220 && std::fabs(local.y - d.y) < 24))) return d.id;
        return "";
    }

// ---------------------------------------------------------------- levels, and what the ranks do
void App::SkillsStep() {
        if (!bag.owed.empty() && !menuOn) for (const std::string& id : bag.giveOwed(items)) { const ItemDef* it = items.find(id); Toast("Into the pack: " + (it ? it->name : id)); }   // (a reward that waited for room)
        if (skillWeb.on()) return;   // (the one tree: no levels)
        int n = levelUps(bag, skillTrees, skillProg);
        if (n > 0) { Toast("Level " + std::to_string(bag.level) + "! +" + std::to_string(n * skillTrees.pointsPerLevel) + " skill points"); UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick); UpdatePlayRules(); }
    }
float App::SkillFx(const char* name) const { if (skillWeb.on()) { auto it = webFx.find(name); return it == webFx.end() ? 0.f : it->second; } return skillProg.effect(skillTrees, name); }
void App::SkillUse(const std::string& kind, float times) {
        if (skillWeb.on()) return; int risen = skillProg.raise(skillTrees, kind, times);
        if (risen > 0) for (const UseSkill& u : skillTrees.uses) if (u.raisedBy == kind) { int lv = (int)skillProg.use(u.id); if (lv % 10 == 0) Toast(u.name + " " + std::to_string(lv)); }
    }

// ---------------------------------------------------------------- the menu's Skills tab
std::vector<const SkillDef*> App::MenuTreeSkills() const { std::vector<const SkillDef*> v; for (const SkillDef& d : skillTrees.skills) if (d.tree == menuTree) v.push_back(&d); return v; }
void App::MenuSkillAdd() {
        std::string why;
        if (menuSkill.empty()) return;
        if (skillProg.add(skillTrees, menuSkill, why)) UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick); else { Toast(why); UiSnd(&PlayerSounds::pauseBack, &PlayerSounds::uiBack); }
    }
void App::MenuSkillsLeave() {   // (closing the menu with points not confirmed: they go back)
        if (skillWeb.on()) { if (!webProg.pending.empty()) { webProg.pending.clear(); Toast("Skills not confirmed went out again"); } return; }
        if (skillProg.pendingTotal() > 0) { skillProg.cancel(skillTrees); Toast("Points not confirmed went back"); }
    }
void App::MenuSkills(ImDrawList* dl, const MenuSpace& m, ImVec2 mouse, bool& click) {
        if (skillWeb.on()) { MenuWeb(dl, m, mouse, click); return; }
        const float s = m.s; menuTree = std::clamp(menuTree, 0, 5);
        std::vector<const SkillDef*> here = MenuTreeSkills();
        if (!here.empty() && (menuSkill.empty() || !skillTrees.find(menuSkill) || skillTrees.find(menuSkill)->tree != menuTree)) {   // (a tree just opened: its first skill not owned, else its first)
            menuSkill = here[0]->id; for (const SkillDef* d : here) if (skillProg.rank(d->id) < (int)d->ranks.size()) { menuSkill = d->id; break; }
        }
        if (here.empty()) menuSkill.clear();
        // ---- the trees, his level
        UiPlate(dl, m.P(72, 168), "TREES", s);
        for (int t = 0; t < 6; t++) {
            float y = 204 + t * 66.f; bool on = t == menuTree, over = inRectM(mouse, 72, y, 300, 56) && menuMouse;
            dl->AddRectFilled(m.P(72, y), m.P(372, y + 56), col(on ? 0x262626 : 0x0E0E0E, on ? 0.75f : 0.6f));
            dl->AddRect(m.P(72, y), m.P(372, y + 56), col(0xA9A9A9, on ? 0.7f : over ? 0.4f : 0.18f), 0.f, 0, (on ? 1.5f : 1.f) * s);
            if (on) for (int g = 1; g <= 3; g++) dl->AddRect(m.P(72 - g * 1.5f, y - g * 1.5f), m.P(372 + g * 1.5f, y + 56 + g * 1.5f), col(pal::glow, 0.05f), 0.f, 0, 1.5f * s);
            SpacedText(dl, 20 * s, m.P(91, y + 28), col(on ? 0xE3E3E3 : 0xBFBFBF), kTreeNames[t], 0.08f, 0);
            std::string v = std::to_string(bag.attrTotal(items, t)); SpacedText(dl, 22 * s, m.P(353, y + 28), col(on ? 0xE3E3E3 : 0xBFBFBF), v.c_str(), 0.01f, 1);
            if (over && click) { if (t != menuTree) { menuTree = t; menuSkill.clear(); UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); } click = false; }
        }
        {
            dl->AddRectFilled(m.P(72, 626), m.P(372, 818), col(0x0E0E0E, 0.6f)); dl->AddRect(m.P(72, 626), m.P(372, 818), col(0xA9A9A9, 0.18f), 0.f, 0, 1.f * s);
            std::string lv = "Level " + std::to_string(bag.level); SpacedText(dl, 20 * s, m.P(91, 656), col(pal::text), lv.c_str(), 0.01f, 0);
            int need = skillTrees.xpPerLevel * bag.level; auto grp = [](int v) { std::string t = std::to_string(v); for (int i = (int)t.size() - 3; i > 0; i -= 3) t.insert(i, ","); return t; };
            std::string xp = grp(bag.xp) + " / " + grp(need) + " XP"; SpacedText(dl, 20 * s, m.P(353, 656), col(pal::textMuted), xp.c_str(), 0.01f, 1);
            dl->AddRectFilled(m.P(91, 681), m.P(353, 687), col(0x080808, 0.6f)); dl->AddRect(m.P(91, 681), m.P(353, 687), col(0xA9A9A9, 0.32f), 0.f, 0, 1.f);
            dl->AddRectFilled(m.P(92, 682), m.P(92 + 260 * std::clamp((float)bag.xp / std::max(1, need), 0.f, 1.f), 686), col(0xACACAC));
            float ly = 714; for (const std::string& l : skillWrap(this, "XP comes from quests, kills and discoveries. Each level gives skill points and a little health, stamina or mana.", 18 * s, 262 * s)) { SpacedText(dl, 18 * s, m.P(91, ly), col(pal::textMuted), l.c_str(), 0.01f, 0); ly += 24.3f; }
        }
        // ---- the tree
        UiPanel(dl, m.P(404, 148), m.P(1404, 1008), s);
        { std::string nm = kTreeNames[menuTree]; for (char& ch : nm) ch = (char)std::toupper((unsigned char)ch); SpacedText(dl, 30 * s, m.P(434, 187), col(0xE3E3E3), nm.c_str(), 0.12f, 0); }
        if (skillProg.pendingTotal() > 0) { std::string t = std::to_string(skillProg.pendingTotal()) + (skillProg.pendingTotal() == 1 ? " point" : " points") + " to confirm (Enter)"; SpacedText(dl, 18 * s, m.P(1374, 188), col(kGold), t.c_str(), 0.01f, 1); }
        else if (here.empty()) SpacedText(dl, 18 * s, m.P(1374, 188), col(pal::textMuted), "No skills in this tree yet: the Skill trees window adds them", 0.01f, 1);
        ImVec2 local((mouse.x - 404), (mouse.y - 148));
        std::string hov = menuMouse && local.x > 0 && local.y > 0 && local.x < 1000 && local.y < 860 ? SkillTreeHit(local, menuTree) : "";
        if (!hov.empty() && click) { if (hov != menuSkill) UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); else MenuSkillAdd(); menuSkill = hov; click = false; }   // (click: pick it; again: add a point)
        SkillTreeDraw(dl, m.P(404, 148), s, menuTree, skillProg, menuSkill, hov, 1);
        {   // the key under it
            float x = 441, y = 977;
            auto item = [&](int kind, const char* t) {
                ImVec2 c = m.P(x, y), q[4]; diamondPts(c, 9.9f * s, q);
                if (kind == 0) dl->AddConvexPolyFilled(q, 4, col(0xACACAC)); else if (kind == 1) dl->AddPolyline(q, 4, col(kGold), ImDrawFlags_Closed, 2 * s); else if (kind == 2) for (int e = 0; e < 4; e++) dashedLine(dl, q[e], q[(e + 1) % 4], col(0xA9A9A9, 0.45f), 1 * s, 3 * s, 2 * s);
                else dl->AddLine(m.P(x - 9, y), m.P(x + 9, y), col(kGold), 3 * s);
                SpacedText(dl, 17 * s, m.P(x + 15, y), col(0xBFBFBF), t, 0.01f, 0); x += 15 + SpacedWidth(17 * s, t, 0.01f) / s + 34;
            };
            item(0, "Owned"); item(1, "Can buy now"); item(2, "Locked (use level or a skill before it)"); item(3, "Use level: rises as you fight");
        }
        // ---- the chosen skill
        UiPanel(dl, m.P(1436, 148), m.P(1848, 1008), s);
        const SkillDef* d = skillTrees.find(menuSkill);
        if (!d) { SpacedText(dl, 20 * s, m.P(1642, 560), col(pal::textMuted), "Pick a skill", 0.04f); return; }
        const UseSkill* u = skillTrees.findUse(d->use); int r = skillProg.rank(d->id), R = (int)d->ranks.size(); float useLv = skillProg.use(d->use);
        {
            std::string a = u ? u->name : std::string(), b = kTreeNames[d->tree]; for (char& ch : a) ch = (char)std::toupper((unsigned char)ch); for (char& ch : b) ch = (char)std::toupper((unsigned char)ch);
            float x = 1466; if (!a.empty()) { SpacedText(dl, 14 * s, m.P(x, 183), col(0x999999), a.c_str(), 0.22f, 0); x += SpacedWidth(14 * s, a.c_str(), 0.22f) / s + 9; dl->AddCircleFilled(m.P(x, 183), 1.6f * s, col(0x999999)); x += 9; }
            SpacedText(dl, 14 * s, m.P(x, 183), col(0x999999), b.c_str(), 0.22f, 0);
        }
        SpacedText(dl, 32 * s, m.P(1466, 218), col(0xE3E3E3), d->name.c_str(), 0.01f, 0);
        for (int k = 0; k < R; k++) { ImVec2 c = m.P(1472 + k * 18, 259); if (k < r) UiDiamond(dl, c, 8.5f * s, col(0xD2D2D2)); else UiDiamond(dl, c, 8.5f * s, 0, col(0xA9A9A9, 0.55f), 1 * s); }
        { std::string t = "Rank " + std::to_string(r) + " of " + std::to_string(R); SpacedText(dl, 20 * s, m.P(1472 + R * 18 + 4, 259), col(0xBFBFBF), t.c_str(), 0.01f, 0); }
        float y = 302;
        for (const std::string& l : skillWrap(this, d->line, 21 * s, 352 * s)) { SpacedText(dl, 21 * s, m.P(1466, y), col(pal::text), l.c_str(), 0.01f, 0); y += 29; }
        y += 10; dl->AddLine(m.P(1466, y), m.P(1818, y), col(0xA9A9A9, 0.25f), 1); y += 24;
        SpacedText(dl, 14 * s, m.P(1466, y), col(0x999999), "RANKS", 0.22f, 0); y += 29;
        for (int k = 0; k < R; k++) {
            const SkillRank& rk = d->ranks[k]; bool now = k == r - 1, next = k == r, needs = rk.needUse > 0 && useLv + 1e-4f < rk.needUse && k >= r;
            float h = now || next ? 34.f : 30.f;
            if (now) dl->AddRectFilled(m.P(1458, y - h * 0.5f), m.P(1826, y + h * 0.5f), col(0x2A2A2A, 0.85f));
            std::string lab = std::to_string(k + 1) + (now ? "  now" : needs ? "  needs use " + std::to_string(rk.needUse) : next ? "  next" : "");
            uint32_t c = now || next ? 0xE3E3E3 : 0x999999;
            float lx = 1466; SpacedText(dl, 19 * s, m.P(lx, y), col(c), std::to_string(k + 1).c_str(), 0.01f, 0);
            if (lab.size() > std::to_string(k + 1).size()) { lx += SpacedWidth(19 * s, std::to_string(k + 1).c_str(), 0.01f) / s + 7; dl->AddCircleFilled(m.P(lx, y), 1.6f * s, col(c)); SpacedText(dl, 19 * s, m.P(lx + 7, y), col(c), lab.substr(std::to_string(k + 1).size() + 2).c_str(), 0.01f, 0); }
            SpacedText(dl, 19 * s, m.P(1818, y), col(c), rk.text.c_str(), 0.01f, 1);
            y += h;
        }
        y += 4; dl->AddLine(m.P(1466, y), m.P(1818, y), col(0xA9A9A9, 0.25f), 1); y += 30;
        { std::string t = "Cost: " + std::to_string(d->cost) + (d->cost == 1 ? " skill point a rank" : " skill points a rank"); SpacedText(dl, 19 * s, m.P(1466, y), col(pal::text), t.c_str(), 0.01f, 0); y += 28; }
        if (!d->needs.empty()) { std::string t = "Needs: "; for (size_t i = 0; i < d->needs.size(); i++) { const SkillDef* nd = skillTrees.find(d->needs[i]); t += (i ? (i + 1 == d->needs.size() ? " or " : ", ") : "") + (nd ? nd->name : d->needs[i]); } SpacedText(dl, 19 * s, m.P(1466, y), col(pal::text), t.c_str(), 0.01f, 0); y += 28; }
        if (u) { std::string t = "Raised by: " + u->raisedText; for (const std::string& l : skillWrap(this, t, 19 * s, 352 * s)) { SpacedText(dl, 19 * s, m.P(1466, y), col(pal::text), l.c_str(), 0.01f, 0); y += 28; } }
        y += 22;
        std::string why; bool can = skillProg.canAdd(skillTrees, *d, why);
        auto key = [&](const char* k, const std::string& t, bool on) { float kw = UiKeyCap(dl, m.P(1466, y), k, s, 17) / s; SpacedText(dl, 19 * s, m.P(1466 + kw + 10, y), col(pal::text, on ? 1.f : 0.45f), t.c_str(), 0.01f, 0); y += 34; };
        key("F", can ? "Add a point (rank " + std::to_string(r + 1) + ")" : why, can);
        auto pd = skillProg.pending.find(d->id); key("X", "Take back an unconfirmed point", pd != skillProg.pending.end() && pd->second > 0);
        key("ENTER", "Confirm points", skillProg.pendingTotal() > 0);
    }
bool App::MenuSkillsKey(WPARAM k, bool repeat) {
        if (skillWeb.on()) return MenuWebKey(k, repeat);
        auto snd = [&]() { UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); };
        if (k >= '1' && k <= '6') { int t = (int)(k - '1'); if (t != menuTree) { menuTree = t; menuSkill.clear(); snd(); } return true; }
        std::vector<const SkillDef*> here = MenuTreeSkills(); const SkillDef* cur = skillTrees.find(menuSkill);
        int dx = (k == VK_LEFT || k == 'A') ? -1 : (k == VK_RIGHT || k == 'D') ? 1 : 0, dy = (k == VK_UP || k == 'W') ? -1 : (k == VK_DOWN || k == 'S') ? 1 : 0;
        if ((dx || dy) && cur) {   // the nearest skill that way
            const SkillDef* best = nullptr; float bs = 1e9f;
            for (const SkillDef* d : here) {
                if (d == cur) continue; float ox = d->x - cur->x, oy = d->y - cur->y, along = ox * dx + oy * dy, side = std::fabs(dx ? oy : ox);
                if (along <= 1) continue; float sc = along + side * 2.5f; if (sc < bs) { bs = sc; best = d; }
            }
            if (best) { menuSkill = best->id; menuMouse = false; snd(); }
            return true;
        }
        if (k == 'F' && !repeat) MenuSkillAdd();
        else if (k == 'X' && !repeat) { if (skillProg.takeBack(skillTrees, menuSkill)) UiSnd(&PlayerSounds::pauseBack, &PlayerSounds::uiBack); }
        else if ((k == VK_RETURN || k == VK_SPACE) && !repeat && skillProg.pendingTotal() > 0) { int n = skillProg.pendingTotal(); skillProg.confirm(skillTrees); UpdatePlayRules(); Toast(std::to_string(n) + (n == 1 ? " point confirmed" : " points confirmed")); UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick); }
        return true;
    }

// ---------------------------------------------------------------- the Skill trees window: the trees on a canvas, a skill's settings, the use skills, a test character
void App::SkillTreesWindow() {
        if (!skillsWin) return;
        const ImGuiViewport* mv = ImGui::GetMainViewport(); float ui = settings.uiScale;
        ImGui::SetNextWindowSize(ImVec2(mv->WorkSize.x * 0.8f, mv->WorkSize.y * 0.8f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImVec2(mv->WorkPos.x + mv->WorkSize.x * 0.5f, mv->WorkPos.y + mv->WorkSize.y * 0.5f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
        if (!ImGui::Begin("Skill trees", &skillsWin)) { ImGui::End(); return; }
        bool ch = false;
        if (ImGui::BeginTabBar("##trees")) { for (int t = 0; t < 6; t++) if (ImGui::BeginTabItem(kTreeNames[t])) { if (skEdTree != t) { skEdTree = t; skEdSel.clear(); } ImGui::EndTabItem(); } ImGui::EndTabBar(); }
        // ---- the canvas (the tree as the player sees it, with the test character)
        float panelW = 420 * ui; ImVec2 avail = ImGui::GetContentRegionAvail();
        ImGui::BeginChild("##skcanvas", ImVec2(avail.x - panelW - 8 * ui, 0), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        {
            ImVec2 cs = ImGui::GetContentRegionAvail(); float z = std::max(0.2f, std::min(cs.x / 1000.f, cs.y / 860.f));
            ImVec2 o = ImGui::GetCursorScreenPos(); o.x += (cs.x - 1000 * z) * 0.5f;
            ImGui::InvisibleButton("##skc", cs, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddRectFilled(o, ImVec2(o.x + 1000 * z, o.y + 860 * z), IM_COL32(12, 12, 12, 255)); dl->AddRect(o, ImVec2(o.x + 1000 * z, o.y + 860 * z), IM_COL32(169, 169, 169, 60));
            ImVec2 mp = ImGui::GetIO().MousePos, local((mp.x - o.x) / z, (mp.y - o.y) / z); bool over = ImGui::IsItemHovered();
            std::string hov = over ? SkillTreeHit(local, skEdTree) : "";
            if (over && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) { skEdSel = hov; skEdDrag = !hov.empty(); if (skEdTest && !hov.empty() && ImGui::GetIO().KeyShift) { std::string why; if (!skEdProg.add(skillTrees, hov, why)) Toast(why); } }
            if (skEdDrag && ImGui::IsMouseDown(ImGuiMouseButton_Left) && !skEdSel.empty()) { if (SkillDef* d = skillTrees.find(skEdSel)) { ImVec2 dd = ImGui::GetIO().MouseDelta; if (dd.x != 0 || dd.y != 0) { d->x = std::clamp(d->x + dd.x / z, 30.f, 900.f); d->y = std::clamp(d->y + dd.y / z, 90.f, 800.f); skEdMoved = true; } } }
            if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) { if (skEdMoved) ch = true; skEdDrag = false; skEdMoved = false; }
            if (over && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) skEdLink = hov;   // right drag from one skill to another: the line between them (on, or off again)
            if (!skEdLink.empty() && ImGui::IsMouseReleased(ImGuiMouseButton_Right)) {
                if (!hov.empty() && hov != skEdLink) { if (SkillDef* d = skillTrees.find(hov)) { auto it = std::find(d->needs.begin(), d->needs.end(), skEdLink); if (it == d->needs.end()) d->needs.push_back(skEdLink); else d->needs.erase(it); ch = true; } }
                else if (hov == skEdLink) { skEdSel = hov; ImGui::OpenPopup("##skpop"); }
                skEdLink.clear();
            }
            if (over && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && hov.empty()) {   // double-click: a new skill there
                SkillDef d; d.name = "New skill"; d.id = skillTrees.uniqueId(d.name); d.tree = skEdTree; d.x = local.x; d.y = local.y; d.ranks.push_back({ "+5% something", "", 0 });
                for (const UseSkill& u : skillTrees.uses) if (u.tree == skEdTree) { d.use = u.id; if (std::fabs(u.x + 70 - local.x) < 150) break; }
                skillTrees.skills.push_back(d); skEdSel = d.id; ch = true;
            }
            SkillTreeDraw(dl, o, z, skEdTree, skEdTest ? skEdProg : skEdAll, skEdSel, hov, 1);
            if (!skEdLink.empty()) if (const SkillDef* a = skillTrees.find(skEdLink)) dl->AddLine(ImVec2(o.x + a->x * z, o.y + a->y * z), mp, IM_COL32(188, 168, 110, 220), 2);
            if (ImGui::BeginPopup("##skpop")) { if (ImGui::MenuItem("Delete this skill")) { std::string id = skEdSel; skillTrees.skills.erase(std::remove_if(skillTrees.skills.begin(), skillTrees.skills.end(), [&](const SkillDef& d) { return d.id == id; }), skillTrees.skills.end()); for (SkillDef& d : skillTrees.skills) d.needs.erase(std::remove(d.needs.begin(), d.needs.end(), id), d.needs.end()); skEdSel.clear(); ch = true; } ImGui::EndPopup(); }
            ImGui::SetCursorScreenPos(ImVec2(o.x + 8, o.y + cs.y - ImGui::GetTextLineHeightWithSpacing() - 6));
            ImGui::TextDisabled(skEdTest ? "Test character: Shift+click buys a rank (the panel takes back, confirms)" : "Drag: move  -  right-drag to another skill: a line (again: off)  -  right-click: delete  -  double-click: a new skill");
        }
        ImGui::EndChild(); ImGui::SameLine();
        // ---- the panel
        ImGui::BeginChild("##skpanel", ImVec2(0, 0));
        auto prop = [&](const char* l) { ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(l); ImGui::SameLine(130 * ui); ImGui::SetNextItemWidth(-1); };
        if (ImGui::CollapsingHeader("Skill", ImGuiTreeNodeFlags_DefaultOpen)) {
            SkillDef* d = skillTrees.find(skEdSel);
            if (!d) ImGui::TextDisabled("Click a skill in the tree (double-click empty space: a new one).");
            else {
                prop("Name"); ch |= ImGui::InputText("##skn", &d->name);
                prop("Id"); ImGui::TextDisabled("%s", d->id.c_str());
                prop("About it"); ch |= ImGui::InputTextMultiline("##skl", &d->line, ImVec2(-1, ImGui::GetTextLineHeight() * 3.2f));
                prop("Tree"); if (ImGui::Combo("##skt", &d->tree, kTreeNames, 6)) { skEdTree = d->tree; ch = true; }
                prop("Use skill"); { const UseSkill* cu = skillTrees.findUse(d->use); if (ImGui::BeginCombo("##sku", cu ? cu->name.c_str() : "(none)")) { if (ImGui::Selectable("(none)", !cu)) { d->use.clear(); ch = true; } for (const UseSkill& u : skillTrees.uses) if (u.tree == d->tree && ImGui::Selectable(u.name.c_str(), cu == &u)) { d->use = u.id; ch = true; } ImGui::EndCombo(); } }
                prop("Points a rank"); if (ImGui::SliderInt("##skc", &d->cost, 1, 5)) ch = true;
                prop("Where"); { float xy[2] = { d->x, d->y }; if (ImGui::DragFloat2("##skxy", xy, 1, 0, 1000, "%.0f")) { d->x = xy[0]; d->y = xy[1]; ch = true; } }
                if (!d->ranks.empty() && ImGui::SmallButton("Up to its use level's height")) { d->y = skillUseY((float)d->ranks[0].needUse); ch = true; }
                ImGui::SeparatorText("Ranks (the effect: the rank's total)");
                int drop = -1;
                for (int i = 0; i < (int)d->ranks.size(); i++) {
                    SkillRank& r = d->ranks[i]; ImGui::PushID(i); ImGui::Text("%d", i + 1); ImGui::SameLine(24 * ui);
                    ImGui::SetNextItemWidth(70 * ui); if (ImGui::InputInt("##need", &r.needUse, 0)) { r.needUse = std::clamp(r.needUse, 0, 100); ch = true; } ImGui::SetItemTooltip("The use level it needs");
                    ImGui::SameLine(); ImGui::SetNextItemWidth(-30 * ui); ch |= ImGui::InputTextWithHint("##txt", "what the player reads", &r.text);
                    ImGui::SameLine(); if (ImGui::SmallButton("x")) drop = i;
                    ImGui::Dummy(ImVec2(24 * ui, 0)); ImGui::SameLine(24 * ui); ImGui::SetNextItemWidth(-70 * ui); ch |= ImGui::InputTextWithHint("##fx", "damage_one_handed 10; stagger 5", &r.effect);
                    ImGui::SameLine(); if (ImGui::BeginCombo("##fxpick", "+", ImGuiComboFlags_NoPreview)) { for (int e = 0; e < kSkillEffectCount; e++) if (ImGui::Selectable(kSkillEffects[e])) { r.effect += (r.effect.empty() ? "" : "; ") + std::string(kSkillEffects[e]) + " 5"; ch = true; } ImGui::EndCombo(); }
                    ImGui::PopID();
                }
                if (drop >= 0) { d->ranks.erase(d->ranks.begin() + drop); ch = true; }
                if (ImGui::Button("Add a rank")) { SkillRank r; if (!d->ranks.empty()) { r = d->ranks.back(); r.needUse = std::min(100, r.needUse + 10); } d->ranks.push_back(r); ch = true; }
                ImGui::SeparatorText("Needs first (the lines; any one of them)");
                int dn = -1; for (int i = 0; i < (int)d->needs.size(); i++) { const SkillDef* nd = skillTrees.find(d->needs[i]); ImGui::PushID(200 + i); ImGui::BulletText("%s", nd ? nd->name.c_str() : d->needs[i].c_str()); ImGui::SameLine(); if (ImGui::SmallButton("x")) dn = i; ImGui::PopID(); }
                if (dn >= 0) { d->needs.erase(d->needs.begin() + dn); ch = true; }
                if (d->needs.empty()) ImGui::TextDisabled("None: it can be bought from the start.");
            }
        }
        if (ImGui::CollapsingHeader("Use skills in this tree")) {
            int drop = -1;
            for (int i = 0; i < (int)skillTrees.uses.size(); i++) {
                UseSkill& u = skillTrees.uses[i]; if (u.tree != skEdTree) continue; ImGui::PushID(300 + i);
                ImGui::SetNextItemWidth(150 * ui); ch |= ImGui::InputText("##un", &u.name); ImGui::SameLine(); if (ImGui::SmallButton("x")) drop = i;
                prop("Raised by"); if (ImGui::BeginCombo("##ur", u.raisedBy.c_str())) { for (int e = 0; e < kSkillUseCount; e++) if (ImGui::Selectable(kSkillUses[e], u.raisedBy == kSkillUses[e])) { u.raisedBy = kSkillUses[e]; ch = true; } ImGui::EndCombo(); }
                prop("Shown as"); ch |= ImGui::InputText("##urt", &u.raisedText);
                prop("How fast"); ch |= ImGui::SliderFloat("##urate", &u.rate, 0.05f, 5, "%.2f a use");
                prop("Bar at x"); ch |= ImGui::SliderFloat("##ux", &u.x, 20, 950, "%.0f");
                ImGui::Separator(); ImGui::PopID();
            }
            if (drop >= 0) { std::string id = skillTrees.uses[drop].id; skillTrees.uses.erase(skillTrees.uses.begin() + drop); for (SkillDef& d : skillTrees.skills) if (d.use == id) d.use.clear(); ch = true; }
            if (ImGui::Button("Add a use skill")) { UseSkill u; u.name = "New use skill"; u.id = skillTrees.uniqueId(u.name); u.tree = skEdTree; u.x = 120; for (const UseSkill& o2 : skillTrees.uses) if (o2.tree == skEdTree) u.x = std::max(u.x, o2.x + 300); skillTrees.uses.push_back(u); ch = true; }
        }
        if (ImGui::CollapsingHeader("Levels")) {
            prop("Points a level"); ch |= ImGui::SliderInt("##lp", &skillTrees.pointsPerLevel, 0, 10);
            prop("XP a level"); if (ImGui::InputInt("##lx", &skillTrees.xpPerLevel)) { skillTrees.xpPerLevel = std::max(1, skillTrees.xpPerLevel); ch = true; } ImGui::TextDisabled("(level 12 needs 12 x this)");
            prop("Health a level"); ch |= ImGui::SliderFloat("##lh", &skillTrees.levelHealth, 0, 50, "%.0f");
            prop("Stamina a level"); ch |= ImGui::SliderFloat("##ls", &skillTrees.levelStamina, 0, 50, "%.0f");
            prop("Mana a level"); ch |= ImGui::SliderFloat("##lm", &skillTrees.levelMana, 0, 50, "%.0f");
        }
        if (ImGui::CollapsingHeader("Test character (the preview)")) {
            ImGui::Checkbox("Show the tree as he would see it", &skEdTest);
            if (skEdTest) {
                prop("Skill points"); ImGui::SliderInt("##tp", &skEdProg.points, 0, 60);
                for (const UseSkill& u : skillTrees.uses) if (u.tree == skEdTree) { prop(u.name.c_str()); float v = skEdProg.use(u.id); ImGui::PushID(u.id.c_str()); if (ImGui::SliderFloat("##tu", &v, 0, 100, "use %.0f")) skEdProg.useLevel[u.id] = v; ImGui::PopID(); }
                if (const SkillDef* d = skillTrees.find(skEdSel)) { if (ImGui::Button("Buy a rank")) { std::string why; if (!skEdProg.add(skillTrees, d->id, why)) Toast(why); } ImGui::SameLine(); if (ImGui::Button("Take back")) skEdProg.takeBack(skillTrees, d->id); ImGui::SameLine(); }
                if (ImGui::Button("Confirm")) skEdProg.confirm(skillTrees); ImGui::SameLine(); if (ImGui::Button("Start over")) skEdProg = SkillProgress{};
            } else ImGui::TextDisabled("Off: every skill shows as he would see it with nothing bought and no use levels.");
            if (playMode && ImGui::Button("Give this journey 5 skill points")) skillProg.points += 5;
        }
        ImGui::EndChild();
        if (ch) SaveSkillTrees();
        ImGui::End();
    }
