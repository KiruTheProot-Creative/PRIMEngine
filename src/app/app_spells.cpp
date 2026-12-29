// app_spells.cpp : part of App (app.h) - spells (the project's spells.txt, the Spells window) and Lorey's magic wheel (MagicWheel.dc.html):
// hold Z (the pad's D-pad left) and the wheel opens over the world (gone grey, time slowed to a quarter); the mouse or the right stick
// points at one of the 8 slots, letting go readies it in his hand; X (D-pad right) casts what is readied, for its mana.
#include "app.h"
#include "uikit.h"
#include "../game/ironkit.h"
using namespace uik;

void App::LoadSpells() { spellBook = SpellBook{}; if (projectDir.empty() || !spellBook.load(projectDir + "/spells.txt")) spellBook = SpellBook::examples(); }
void App::SaveSpells() { if (!projectDir.empty() && !spellBook.save(projectDir + "/spells.txt")) Toast("Couldn't save spells.txt"); }

static std::vector<std::string> spellWrap(App* a, const std::string& text, float size, float width) {
    std::vector<std::string> out; std::string line, word; std::istringstream f(text);
    while (f >> word) { std::string t = line.empty() ? word : line + " " + word; if (!line.empty() && a->SpacedWidth(size, t.c_str(), 0.01f) > width) { out.push_back(line); line = word; } else line = t; }
    if (!line.empty()) out.push_back(line);
    return out;
}

// ---------------------------------------------------------------- the wheel, casting
void App::UpdateWheel(double dt) {   // (real time: the wheel itself is not slowed)
        bool can = playMode && Playing() && !paused && !menuOn && !talk.on && !zoneRun.stage && !SceneOn() && !Frozen() && !play.dead() && heroFin.which < 0 && GetForegroundWindow() == hwnd;
        bool want = (can && ActDown(Act::Wheel)) || wheelForce;   // (wheelForce: the quick look holds it open)
        if (want && !wheelOn) {
            wheelOn = true; wheelAim = ImVec2(0, 0); wheelSel = -1;
            for (int i = 0; i < 8; i++) if (!spellsKnown.readied.empty() && spellsKnown.wheel[i] == spellsKnown.readied) wheelSel = i;
            UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover);
        }
        if (wheelOn) {
            wheelAim.x += (float)mouseDX * 0.8f; wheelAim.y += (float)mouseDY * 0.8f; mouseDX = mouseDY = 0;   // (the mouse moves the pointer, not the view)
            if (pad.connected) { float rx, ry; padStick(pad.rx, pad.ry, settings.padDeadzone, rx, ry); if (rx != 0 || ry != 0) wheelAim = ImVec2(rx * 200, ry * 200); }
            float l = std::sqrt(wheelAim.x * wheelAim.x + wheelAim.y * wheelAim.y); if (l > 200) { wheelAim.x *= 200 / l; wheelAim.y *= 200 / l; l = 200; }
            if (l > 60) {
                float a = std::atan2(wheelAim.x, -wheelAim.y); if (a < 0) a += 6.2831853f;
                int n = (int)std::floor(a / 0.78539816f + 0.5f) % 8; if (n != wheelSel) { wheelSel = n; UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); }
            }
            if (!want) {   // let go: the spell under the pointer in his hand
                wheelOn = false;
                const SpellDef* d = wheelSel >= 0 ? spellBook.find(spellsKnown.wheel[wheelSel]) : nullptr;
                if (d && d->id != spellsKnown.readied) { spellsKnown.readied = d->id; castReady(heroCast, castClips); Toast("Readied: " + d->name + " (" + KeyLabel(settings.keys.key[(int)Act::Cast][0]) + " to cast)"); UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick); }
                lPrev = Down(VK_LBUTTON); rPrev = Down(VK_RBUTTON);
            }
        }
        float target = wheelOn ? 1.f : 0.f; wheelAmt += (target - wheelAmt) * (float)(1 - std::exp(-dt * 14)); if (std::fabs(target - wheelAmt) < 0.004f) wheelAmt = target;
        bool cast = can && !wheelOn && ActDown(Act::Cast); if (cast && !castPrev) CastReadied(); castPrev = cast;
    }
float App::WheelTimeScale() const { return 1.f - 0.75f * wheelAmt; }   // (the world at a quarter speed while the wheel is open)

void App::SpellsStep(double dt) {   // (game time) the effects running out, mana coming back after a pause
        spellCool = std::max(0.f, spellCool - (float)dt); wardLeft = std::max(0.f, wardLeft - (float)dt); lightLeft = std::max(0.f, lightLeft - (float)dt);
        if ((manaWait -= (float)dt) <= 0) mana = std::min(playRules.maxMana, mana + (float)dt * 5 * (1 + SkillFx("mana_regen") / 100));
    }

void App::CastReadied() {
        const SpellDef* d = spellBook.find(spellsKnown.readied);
        if (!d) { Toast(spellsKnown.learned.empty() ? "You know no spells yet" : "No spell readied: hold " + KeyLabel(settings.keys.key[(int)Act::Wheel][0]) + " and pick one"); return; }
        if (spellCool > 0) return;
        const int cost = std::max(0, (int)std::lround(d->cost * std::max(0.f, 1 + SkillFx("mana_cost") / 100) * (afterBladeT > 0 ? std::max(0.f, 1 + SkillFx("mana_cost_after_hit") / 100) : 1.f))); const float power = d->power * std::max(0.f, 1 + SkillFx("spell_power") / 100);   // (the skill trees)
        if (mana < cost) { Toast("Not enough mana for " + d->name); UiSnd(&PlayerSounds::pauseBack, &PlayerSounds::uiBack); return; }
        if (heroCast.busy()) return;   // (one cast at a time)
        afterBladeT = 0; afterSpellT = 5; heroCastSpell = d->id; mana -= (float)cost; manaWait = 2.5f; spellCool = 0.45f;
        if (!d->school.empty()) SkillUse("cast_" + Lower(d->school));
        {   // his cast (the clip), the spell going on its frame; no clips for it: at once
            auto mi = meshModels.find(game.player.bodyModel);
            bool left = HeroArmed(WeaponKind::Wand);   // (through a wand: the left hand's copies)
            if (playMode && mi != meshModels.end() && bodyReady && castStart(mi->second, castClips, heroCast, d->anim, left)) { heroCastSpell = d->id; heroCastPower = power; GameSnd(&PlayerSounds::menuOpen); return; }
        }
        SpellFire(*d, power);
        GameSnd(&PlayerSounds::menuOpen);
    }

void App::SpellFire(const SpellDef& sd, float power) {   // the spell's effect, now
        const SpellDef* d = &sd;
        V3 hand = player.feet + V3{ 0, playRules.height * 0.75, 0 }; double yaw = player.yaw; V3 fw{ std::sin(yaw), 0, std::cos(yaw) };
        ParticleSettings ps; ps.rate = 0; ps.burst = 26; ps.life = 0.55f; ps.lifeVar = 0.2f; ps.spread = 22; ps.speed = 9; ps.speedVar = 3; ps.drag = 1.5f; ps.size0 = 0.16f; ps.size1 = 0.02f; ps.color0 = 0xFFFFFF; ps.glow = 3;
        switch (d->effect) {
        case SpellEffect::Bolt: {   // the locked dummy, else the nearest ahead in reach
            uint32_t best = 0; double bestD = 1e9; V3 bestAt{ 0, 0, 0 };
            for (const WorldObject& o : objects) {
                if (!FoeUp(o)) continue;
                V3 at = FoePos(o) + V3{ 0, 1.1, 0 }, v = at - hand; double L = length(v);
                if (L > d->range) continue;
                double ahead = L > 1e-6 ? (v.x * fw.x + v.z * fw.z) / std::max(1e-6, std::sqrt(v.x * v.x + v.z * v.z)) : 1;
                if (o.id != heroLockId && ahead < 0.6) continue;
                if (!SeesFrom(hand, at)) continue;   // (a wall in the way)
                double score = o.id == heroLockId ? -1 : L; if (score < bestD) { bestD = score; best = o.id; bestAt = at; }
            }
            if (best) { V3 v = normalize(bestAt - hand); ps.dir = v; fw = v; }
            else ps.dir = normalize(player.forward());
            SpawnFx(ps, hand, ps.dir, d->tint);
            if (best) {
                for (const WorldObject& o : objects) if (o.id == best) { FoeHit(o, power, d->stun, bestAt, player.feet); break; }
                ParticleSettings hit = ps; hit.burst = 40; hit.spread = 180; hit.speed = 4; hit.life = 0.5f; SpawnFx(hit, bestAt, { 0, 1, 0 }, d->tint);
            }
            break; }
        case SpellEffect::Heal: { float before = play.health; play.health = std::min(playRules.maxHealth, play.health + power); ps.spread = 180; ps.speed = 2; ps.dir = { 0, 1, 0 }; SpawnFx(ps, player.feet + V3{ 0, 0.9, 0 }, ps.dir, d->tint); if (play.health <= before) Toast("Your health is full"); break; }
        case SpellEffect::Ward: wardLeft = std::max(wardLeft, d->time); UpdatePlayRules(); ps.spread = 180; ps.speed = 3; SpawnFx(ps, player.feet + V3{ 0, 0.9, 0 }, { 0, 1, 0 }, d->tint); Toast(d->name + ": blows land half as hard"); break;
        case SpellEffect::Light: lightLeft = std::max(lightLeft, d->time); lightTint = d->tint; ps.spread = 180; ps.speed = 1.5f; SpawnFx(ps, hand, { 0, 1, 0 }, d->tint); break;
        default: break;
        }
    }

// a spell's mark (Lorey's glyphs: flame, snowflake, bolt, heart, shield, sun, hand; -1: the empty slot's plus), r: half its size
void App::SpellGlyph(ImDrawList* dl, int icon, ImVec2 c, float r, ImU32 cl, float th) {
        auto P = [&](float x, float y) { return ImVec2(c.x + x * r, c.y + y * r); };
        switch (icon) {
        case (int)SpellIcon::Flame:
            dl->PathLineTo(P(0, 0.95f)); dl->PathBezierCubicCurveTo(P(-0.75f, 0.9f), P(-0.7f, 0.05f), P(-0.15f, -0.4f)); dl->PathBezierCubicCurveTo(P(-0.05f, -0.6f), P(0.05f, -0.8f), P(0.05f, -0.98f));
            dl->PathBezierCubicCurveTo(P(0.55f, -0.55f), P(0.75f, 0.0f), P(0.65f, 0.4f)); dl->PathBezierCubicCurveTo(P(0.55f, 0.8f), P(0.3f, 0.95f), P(0, 0.95f)); dl->PathStroke(cl, 0, th);
            dl->PathLineTo(P(0, 0.75f)); dl->PathBezierCubicCurveTo(P(-0.3f, 0.7f), P(-0.3f, 0.25f), P(0.02f, -0.05f)); dl->PathBezierCubicCurveTo(P(0.25f, 0.25f), P(0.3f, 0.7f), P(0, 0.75f)); dl->PathStroke(cl, 0, th * 0.8f);
            break;
        case (int)SpellIcon::Frost:
            for (int k = 0; k < 3; k++) {
                float a = k * 1.0471976f, cs = std::cos(a + 1.5707963f), sn = std::sin(a + 1.5707963f);
                dl->AddLine(P(-cs * 0.95f, -sn * 0.95f), P(cs * 0.95f, sn * 0.95f), cl, th);
                for (int e = -1; e <= 1; e += 2) {
                    ImVec2 m = P(cs * 0.6f * e, sn * 0.6f * e);
                    for (int w = -1; w <= 1; w += 2) { float b = a + 1.5707963f + (e > 0 ? 0 : 3.14159265f) + w * 0.65f; dl->AddLine(m, ImVec2(m.x + std::cos(b) * 0.32f * r, m.y + std::sin(b) * 0.32f * r), cl, th * 0.9f); }
                }
            }
            break;
        case (int)SpellIcon::Spark: { ImVec2 p[6] = { P(0.2f, -1), P(-0.5f, 0.12f), P(-0.02f, 0.12f), P(-0.22f, 1), P(0.5f, -0.18f), P(0.02f, -0.18f) }; dl->AddPolyline(p, 6, cl, ImDrawFlags_Closed, th); break; }
        case (int)SpellIcon::Mend:
            dl->PathLineTo(P(0, 0.85f)); dl->PathBezierCubicCurveTo(P(-0.6f, 0.45f), P(-1.0f, 0.05f), P(-0.9f, -0.4f)); dl->PathBezierCubicCurveTo(P(-0.8f, -0.95f), P(-0.15f, -0.95f), P(0, -0.5f));
            dl->PathBezierCubicCurveTo(P(0.15f, -0.95f), P(0.8f, -0.95f), P(0.9f, -0.4f)); dl->PathBezierCubicCurveTo(P(1.0f, 0.05f), P(0.6f, 0.45f), P(0, 0.85f)); dl->PathStroke(cl, ImDrawFlags_Closed, th);
            dl->AddLine(P(0, -0.35f), P(0, 0.35f), cl, th); dl->AddLine(P(-0.35f, 0), P(0.35f, 0), cl, th);
            break;
        case (int)SpellIcon::Ward:
            dl->PathLineTo(P(0, -0.95f)); dl->PathLineTo(P(0.75f, -0.65f)); dl->PathBezierCubicCurveTo(P(0.75f, 0.1f), P(0.5f, 0.65f), P(0, 0.95f)); dl->PathBezierCubicCurveTo(P(-0.5f, 0.65f), P(-0.75f, 0.1f), P(-0.75f, -0.65f));
            dl->PathStroke(cl, ImDrawFlags_Closed, th); dl->AddLine(P(0, -0.5f), P(0, 0.4f), cl, th * 0.9f);
            break;
        case (int)SpellIcon::Lantern:
            dl->AddCircle(c, 0.38f * r, cl, 0, th);
            for (int k = 0; k < 8; k++) { float a = k * 0.78539816f; dl->AddLine(P(std::cos(a) * 0.6f, std::sin(a) * 0.6f), P(std::cos(a) * 0.95f, std::sin(a) * 0.95f), cl, th); }
            break;
        case (int)SpellIcon::Grasp:   // an open hand, its fingers up
            dl->PathLineTo(P(-0.55f, 0.1f)); dl->PathLineTo(P(-0.55f, -0.45f)); dl->PathArcTo(P(-0.4f, -0.45f), 0.15f * r, 3.14159f, 6.28318f); dl->PathLineTo(P(-0.25f, -0.15f));
            dl->PathLineTo(P(-0.25f, -0.7f)); dl->PathArcTo(P(-0.1f, -0.7f), 0.15f * r, 3.14159f, 6.28318f); dl->PathLineTo(P(0.05f, -0.2f));
            dl->PathLineTo(P(0.05f, -0.62f)); dl->PathArcTo(P(0.2f, -0.62f), 0.15f * r, 3.14159f, 6.28318f); dl->PathLineTo(P(0.35f, -0.15f));
            dl->PathLineTo(P(0.35f, -0.4f)); dl->PathArcTo(P(0.5f, -0.4f), 0.15f * r, 3.14159f, 6.28318f); dl->PathLineTo(P(0.65f, 0.35f));
            dl->PathBezierCubicCurveTo(P(0.65f, 0.75f), P(0.4f, 0.95f), P(0.05f, 0.95f)); dl->PathBezierCubicCurveTo(P(-0.3f, 0.95f), P(-0.5f, 0.75f), P(-0.55f, 0.1f));
            dl->PathStroke(cl, ImDrawFlags_Closed, th);
            break;
        default: dl->AddLine(P(-0.45f, 0), P(0.45f, 0), cl, th); dl->AddLine(P(0, -0.45f), P(0, 0.45f), cl, th); break;
        }
    }

// the wheel's picture has its top field lit and sample spells drawn in: that field is laid with plain stone, the one under the pointer lit
// instead, and every field gets a dark socket with his own spell in it
void App::MagicWheel(ImDrawList* dl) {
        const float A = wheelAmt; if (A <= 0.01f) return;
        const float s = rh / 1080.f, k = s * (0.94f + 0.06f * A), top = vy + (rh - 1080 * s) * 0.5f;   // (it grows in a little as it opens)
        const ImVec2 C(vx + rw * 0.5f, top + 498 * s); const float R = 474 * k; IronLoad(); const int wk = ironFind("wheel"); if (wk < 0 || !ironTex[wk].srv) return; const ImTextureID id = (ImTextureID)(intptr_t)ironTex[wk].srv.Get();
        auto P = [&](float ang, float r) { return ImVec2(C.x + std::cos(ang) * r * k, C.y + std::sin(ang) * r * k); }; auto cl = [&](uint32_t rgb, float a = 1) { return col(rgb, a * A); }; const ImU32 tint = cl(0xFFFFFF);
        dl->AddRectFilled(ImVec2(vx, vy), ImVec2(vx + rw, vy + rh), IM_COL32(4, 4, 5, (int)(120 * A)));   // the world behind, darker
        dl->AddCallback(PointSampling, nullptr);
        dl->AddImage(id, ImVec2(C.x - R, C.y - R), ImVec2(C.x + R, C.y + R), ImVec2(0, 0), ImVec2(1, 1), tint);
        dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
        // (a field between two spokes, from the inner ring to the outer one, laid with the panels' stone; lit: lighter)
        const int st = ironFind("stone"); const float up = -1.5707963f, tile = 192 * bigPixel(s); auto field = [&](float at, bool lit) {
            const int N = 14; const float r0 = 198, r1 = 414; const ImVec2 c = P(at, 306); const ImTextureID sid = (ImTextureID)(intptr_t)ironTex[st].srv.Get();
            auto A2 = [&](float r, int i) { const float h = 0.3926991f - 14 / r; return at - h + 2 * h * i / N; }; auto uv = [&](ImVec2 p) { return ImVec2(0.5f + (p.x - c.x) / tile, 0.5f + (p.y - c.y) / tile); };
            dl->AddCallback(PointSampling, nullptr); for (int i = 0; i < N; i++) { const ImVec2 a = P(A2(r0, i), r0), b = P(A2(r0, i + 1), r0), d = P(A2(r1, i + 1), r1), e = P(A2(r1, i), r1); dl->AddImageQuad(sid, a, b, d, e, uv(a), uv(b), uv(d), uv(e), tint); } dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
            if (!lit) return; const ImDrawListFlags was = dl->Flags; dl->Flags &= ~ImDrawListFlags_AntiAliasedFill;   // (no soft edges: they would show as rays)
            for (int i = 0; i < N; i++) dl->AddQuadFilled(P(A2(r0, i), r0), P(A2(r0, i + 1), r0), P(A2(r1, i + 1), r1), P(A2(r1, i), r1), cl(0xF4EFE2, 0.2f)); dl->Flags = was;
        };
        if (wheelSel != 0) field(up, false); if (wheelSel > 0) field(up + wheelSel * 0.78539816f, true);
        for (int i = 0; i < 8; i++) {   // the sockets, the spells' names and what they cost
            const bool sel = i == wheelSel; const SpellDef* d = spellBook.find(spellsKnown.wheel[i]); const ImVec2 b = P(up + i * 0.78539816f, 302), sc(b.x, b.y - 29 * k); dl->AddCircleFilled(sc, 54 * k, cl(0x3E4148), 40); dl->AddCircleFilled(sc, 50 * k, cl(0x0D0D0F), 40);
            if (d) SpellGlyph(dl, (int)d->icon, sc, 26 * k, cl(d->tint), 3 * s); else SpellGlyph(dl, -1, sc, 18 * k, cl(0x5A5D66), 3 * s);
            const std::string nm = d ? d->name : "Empty"; const float w = SpacedWidth(23 * s, nm.c_str(), 0), room = 210 * k; SpacedText(dl, 23 * s * std::min(1.f, room / std::max(1.f, w)), ImVec2(b.x, b.y + 44 * k), cl(sel ? pal::textBright : d ? pal::text : 0x7D786E), nm.c_str(), 0);
            if (d) SpacedText(dl, 19 * s, ImVec2(b.x, b.y + 70 * k), cl(sel ? pal::text : pal::textMuted), (std::to_string(d->cost) + " mana").c_str(), 0);
        }
        const SpellDef* d = wheelSel >= 0 ? spellBook.find(spellsKnown.wheel[wheelSel]) : nullptr; auto Y = [&](float y) { return C.y + (y - 498) * k; };
        if (d) {   // the middle: what is under the pointer
            if (!d->school.empty()) UiCaps(dl, 22 * s, ImVec2(C.x, Y(408)), cl(pal::textMuted), d->school.c_str());
            const float w = UiCapsWidth(36 * s, d->name.c_str()); UiCaps(dl, 36 * s * std::min(1.f, 300 * k / std::max(1.f, w)), ImVec2(C.x, Y(449)), cl(pal::textBright), d->name.c_str());
            float y = 497; for (const std::string& l : UiWrap(d->line, 22 * s, 276 * k)) { if (y > 575) break; SpacedText(dl, 22 * s, ImVec2(C.x, Y(y)), cl(pal::text), l.c_str(), 0); y += 28; }
            SpacedText(dl, 23 * s, ImVec2(C.x, Y(604)), cl(mana >= d->cost ? 0x9CC4EA : pal::worse), (std::to_string(d->cost) + " mana" + (d->id == spellsKnown.readied ? ", ready" : "")).c_str(), 0);
        } else { IronMark(dl, "crest_mid", ImVec2(C.x, Y(480)), s, cl(0xFFFFFF, 0.5f)); SpacedText(dl, 22 * s, ImVec2(C.x, Y(575)), cl(pal::textMuted), wheelSel >= 0 ? "Nothing here yet" : "Point at a spell", 0); }
        const bool padNow = padLast && pad.connected;
        const std::string hold = "Hold " + (padNow ? padButtonLabel((PadButton)std::max(0, settings.pad.of(Act::Wheel)), pad.kind) : KeyLabel(settings.keys.key[(int)Act::Wheel][0])), cast = padNow ? padButtonLabel((PadButton)std::max(0, settings.pad.of(Act::Cast)), pad.kind) : KeyLabel(settings.keys.key[(int)Act::Cast][0]);
        UiKeyHints(dl, ImVec2(vx + rw * 0.5f, top + 1031 * s), { { hold, "Open the wheel" }, { padNow ? "Right stick" : "Mouse", "Point at a spell" }, { "Let go", "Ready it" }, { cast, "Cast it" } }, s, 0.5f, A);
    }

// ---------------------------------------------------------------- the Spells window (the project's spells.txt; the wheel's slots; what each talent starts with)
void App::SpellsWindow() {
        if (!spellsWin) return;
        const ImGuiViewport* mv = ImGui::GetMainViewport();
        ImGui::SetNextWindowSize(ImVec2(mv->WorkSize.x * 0.5f, mv->WorkSize.y * 0.6f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImVec2(mv->WorkPos.x + mv->WorkSize.x * 0.5f, mv->WorkPos.y + mv->WorkSize.y * 0.5f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
        if (!ImGui::Begin("Spells", &spellsWin)) { ImGui::End(); return; }
        bool ch = false, chItems = false; float ui = settings.uiScale;
        ImGui::BeginChild("##slist", ImVec2(230 * ui, 0), ImGuiChildFlags_Borders);
        if (ImGui::Button("New spell")) { SpellDef d; d.name = "New spell"; d.id = spellBook.uniqueId(d.name); spellBook.defs.push_back(d); spellSel = (int)spellBook.defs.size() - 1; ch = true; }
        ImGui::SameLine(); ImGui::BeginDisabled(spellSel < 0 || spellSel >= (int)spellBook.defs.size());
        if (ImGui::Button("Delete")) { spellBook.defs.erase(spellBook.defs.begin() + spellSel); spellSel = std::min(spellSel, (int)spellBook.defs.size() - 1); ch = true; }
        ImGui::EndDisabled(); ImGui::Separator();
        for (int i = 0; i < (int)spellBook.defs.size(); i++) { const SpellDef& d = spellBook.defs[i]; std::string l = d.name + "  (" + std::to_string(d.cost) + " mana)"; ImGui::PushID(i); if (ImGui::Selectable(l.c_str(), i == spellSel)) spellSel = i; ImGui::PopID(); }
        ImGui::Separator(); ImGui::TextDisabled("Talents start knowing:");
        for (int t = 0; t < (int)items.talents.size() && t < 3; t++) {
            Talent& T = items.talents[t]; ImGui::PushID(500 + t); ImGui::TextUnformatted(T.name.c_str());
            for (const SpellDef& d : spellBook.defs) { bool on = std::find(T.spells.begin(), T.spells.end(), d.id) != T.spells.end(); if (ImGui::Checkbox(d.name.c_str(), &on)) { if (on) T.spells.push_back(d.id); else T.spells.erase(std::remove(T.spells.begin(), T.spells.end(), d.id), T.spells.end()); chItems = true; } }
            ImGui::PopID();
        }
        ImGui::EndChild(); ImGui::SameLine();
        ImGui::BeginChild("##sedit", ImVec2(0, 0));
        if (spellSel >= 0 && spellSel < (int)spellBook.defs.size()) {
            SpellDef& d = spellBook.defs[spellSel];
            auto prop = [&](const char* l) { ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(l); ImGui::SameLine(150 * ui); ImGui::SetNextItemWidth(-1); };
            prop("Name"); ch |= ImGui::InputText("##sname", &d.name);
            prop("Id"); ImGui::TextDisabled("%s", d.id.c_str());
            prop("School"); ch |= ImGui::InputTextWithHint("##sschool", "Intelligence, Wisdom, Charisma ...", &d.school);
            prop("Element"); ch |= ImGui::InputTextWithHint("##selem", "Fire, Frost, Light ...", &d.element);
            prop("Mana"); if (ImGui::SliderInt("##scost", &d.cost, 0, 200)) ch = true;
            prop("A line about it"); ch |= ImGui::InputText("##sline", &d.line);
            prop("Mark"); if (ImGui::BeginCombo("##sicon", spellIconName(d.icon))) { for (int i = 0; i < (int)SpellIcon::Count; i++) if (ImGui::Selectable(spellIconName((SpellIcon)i), (int)d.icon == i)) { d.icon = (SpellIcon)i; ch = true; } ImGui::EndCombo(); }
            prop("Its colour"); { float c3[3] = { ((d.tint >> 16) & 255) / 255.f, ((d.tint >> 8) & 255) / 255.f, (d.tint & 255) / 255.f }; if (ImGui::ColorEdit3("##stint", c3)) { d.tint = ((uint32_t)(c3[0] * 255 + 0.5f) << 16) | ((uint32_t)(c3[1] * 255 + 0.5f) << 8) | (uint32_t)(c3[2] * 255 + 0.5f); ch = true; } }
            prop("How he casts it"); if (ImGui::BeginCombo("##sanim", castAnimLabel(d.anim))) { for (int i = 0; i < (int)CastAnim::Count; i++) if (ImGui::Selectable(castAnimLabel((CastAnim)i), (int)d.anim == i)) { d.anim = (CastAnim)i; ch = true; } ImGui::EndCombo(); }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Lorey's cast clips: a bolt leaves the palm on cast_bolt_release's frame 2, a summon appears on cast_summon_release's frame 4,\na hold takes hold when cast_tk_start ends. Through a wand: the left hand's copies (_l).");
            ImGui::SeparatorText("What it does");
            prop("Effect"); if (ImGui::BeginCombo("##sfx", spellEffectLabel(d.effect))) { for (int i = 0; i < (int)SpellEffect::Count; i++) if (ImGui::Selectable(spellEffectLabel((SpellEffect)i), (int)d.effect == i)) { d.effect = (SpellEffect)i; ch = true; } ImGui::EndCombo(); }
            if (d.effect == SpellEffect::Bolt) { prop("Damage"); ch |= ImGui::SliderFloat("##spow", &d.power, 0, 200, "%.0f"); prop("Stun"); ch |= ImGui::SliderFloat("##sstun", &d.stun, 0, 100, "%.0f"); prop("Reach (blocks)"); ch |= ImGui::SliderFloat("##srange", &d.range, 2, 60, "%.0f"); }
            if (d.effect == SpellEffect::Heal) { prop("Health back"); ch |= ImGui::SliderFloat("##spow", &d.power, 0, 400, "%.0f"); }
            if (d.effect == SpellEffect::Ward || d.effect == SpellEffect::Light) { prop("How long (s)"); ch |= ImGui::SliderFloat("##stime", &d.time, 1, 120, "%.0f"); }
            if (playMode) {
                ImGui::SeparatorText("This journey");
                bool knows = std::find(spellsKnown.learned.begin(), spellsKnown.learned.end(), d.id) != spellsKnown.learned.end();
                if (!knows && ImGui::Button("Learn it now")) spellsKnown.learn(d.id); else if (knows) ImGui::TextDisabled("He knows it.");
            }
        }
        ImGui::EndChild();
        if (ch) SaveSpells();
        if (chItems) SaveItems();
        ImGui::End();
    }
