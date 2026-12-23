// app_spells.cpp : part of App (app.h) - spells (the project's spells.txt, the Spells window) and Lorey's magic wheel (MagicWheel.dc.html):
// hold Z (the pad's D-pad left) and the wheel opens over the world (gone grey, time slowed to a quarter); the mouse or the right stick
// points at one of the 8 slots, letting go readies it in his hand; X (D-pad right) casts what is readied, for its mana.
#include "app.h"
#include "uikit.h"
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
        bool can = playMode && Playing() && !paused && !menuOn && !talk.on && !zoneRun.stage && !Frozen() && !play.dead() && heroFin.which < 0 && GetForegroundWindow() == hwnd;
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
        if ((manaWait -= (float)dt) <= 0) mana = std::min(playRules.maxMana, mana + (float)dt * 5);
    }

void App::CastReadied() {
        const SpellDef* d = spellBook.find(spellsKnown.readied);
        if (!d) { Toast(spellsKnown.learned.empty() ? "You know no spells yet" : "No spell readied: hold " + KeyLabel(settings.keys.key[(int)Act::Wheel][0]) + " and pick one"); return; }
        if (spellCool > 0) return;
        const int cost = std::max(0, (int)std::lround(d->cost * std::max(0.f, 1 + SkillFx("mana_cost") / 100))); const float power = d->power * std::max(0.f, 1 + SkillFx("spell_power") / 100);   // (the skill trees)
        if (mana < cost) { Toast("Not enough mana for " + d->name); UiSnd(&PlayerSounds::pauseBack, &PlayerSounds::uiBack); return; }
        if (heroCast.busy()) return;   // (one cast at a time)
        mana -= (float)cost; manaWait = 2.5f; spellCool = 0.45f;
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
                if (o.kind != ObjKind::Dummy || Gone(o)) continue;
                auto it = dummyRt.find(o.id); if (it == dummyRt.end() || it->second.d.down > 0) continue;
                V3 at = (it->second.moved ? it->second.pos : o.pos) + V3{ 0, 1.1, 0 }, v = at - hand; double L = length(v);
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
                DummyRt& r = dummyRt[best]; r.d.hitBy(power, d->stun, bestAt, std::atan2(bestAt.x - player.feet.x, bestAt.z - player.feet.z) * 180 / 3.14159265358979);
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

// an annular sector (a0..a1 radians, r0..r1), its colour by radius (inner -> outer), as one mesh (no seams)
static void sectorFill(ImDrawList* dl, ImVec2 c, float r0, float r1, float a0, float a1, uint32_t inner, uint32_t outer, float from, float rad, float alpha) {
    const int N = 24, M = 10; ImVec2 uv = dl->_Data->TexUvWhitePixel;
    dl->PrimReserve(N * M * 6, (N + 1) * (M + 1)); ImDrawIdx base = (ImDrawIdx)dl->_VtxCurrentIdx;
    for (int j = 0; j <= M; j++) {
        float r = r0 + (r1 - r0) * j / M, t = std::clamp((r / rad - from) / (1 - from), 0.f, 1.f);
        ImU32 cl = mix(inner, outer, t, alpha);
        for (int i = 0; i <= N; i++) { float a = a0 + (a1 - a0) * i / N; dl->PrimWriteVtx(ImVec2(c.x + std::cos(a) * r, c.y + std::sin(a) * r), uv, cl); }
    }
    for (int j = 0; j < M; j++) for (int i = 0; i < N; i++) {
        ImDrawIdx k = (ImDrawIdx)(base + j * (N + 1) + i);
        dl->PrimWriteIdx(k); dl->PrimWriteIdx((ImDrawIdx)(k + 1)); dl->PrimWriteIdx((ImDrawIdx)(k + N + 2)); dl->PrimWriteIdx(k); dl->PrimWriteIdx((ImDrawIdx)(k + N + 2)); dl->PrimWriteIdx((ImDrawIdx)(k + N + 1));
    }
}
static void sectorPath(ImDrawList* dl, ImVec2 c, float r0, float r1, float a0, float a1) {
    dl->PathArcTo(c, r1, a0, a1, 32); dl->PathArcTo(c, r0, a1, a0, 24);
}

void App::MagicWheel(ImDrawList* dl) {
        const float A = wheelAmt; if (A <= 0.01f) return;
        const float s = rh / 1080.f, k = s * (0.94f + 0.06f * A);   // (it grows in a little as it opens)
        const ImVec2 C(vx + rw * 0.5f, vy + rh * 0.5f);
        auto P = [&](float ang, float r) { return ImVec2(C.x + std::cos(ang) * r * k, C.y + std::sin(ang) * r * k); };
        auto cl = [&](uint32_t rgb, float a = 1) { return col(rgb, a * A); };
        // the world behind: (grey, darker at the edges: the picture's own look, app_render) and a soft shade under the wheel
        {   // (a soft dark halo, one mesh: dark at the rim, nothing 140 px out)
            const int N = 96; ImVec2 uv = dl->_Data->TexUvWhitePixel; dl->PrimReserve(N * 6, N * 2 + 2); ImDrawIdx base = (ImDrawIdx)dl->_VtxCurrentIdx;
            for (int i = 0; i <= N; i++) { float a = i * 6.2831853f / N, cs = std::cos(a), sn = std::sin(a);
                dl->PrimWriteVtx(ImVec2(C.x + cs * 372 * k, C.y + sn * 372 * k), uv, IM_COL32(6, 6, 6, (int)(150 * A))); dl->PrimWriteVtx(ImVec2(C.x + cs * 520 * k, C.y + sn * 520 * k), uv, IM_COL32(6, 6, 6, 0)); }
            for (int i = 0; i < N; i++) { ImDrawIdx q = (ImDrawIdx)(base + i * 2); dl->PrimWriteIdx(q); dl->PrimWriteIdx((ImDrawIdx)(q + 1)); dl->PrimWriteIdx((ImDrawIdx)(q + 3)); dl->PrimWriteIdx(q); dl->PrimWriteIdx((ImDrawIdx)(q + 3)); dl->PrimWriteIdx((ImDrawIdx)(q + 2)); }
        }
        // ---- the outer ring: a faint line, the iron band between two black lines, its ticks and 8 studs
        dl->AddCircleFilled(C, 373 * k, cl(0x0E0E0E), 128);
        dl->AddCircle(C, 380 * k, cl(0xACACAC, 0.45f), 128, 1.2f * s);
        UiRing(dl, C, 350 * k, 372 * k, A);
        dl->AddCircle(C, 373 * k, cl(0x050505, 0.9f), 128, 2 * s); dl->AddCircle(C, 349 * k, cl(0x050505, 0.9f), 128, 2 * s);
        for (int t = 0; t < 90; t++) { float a = t * 0.0698132f - 1.5707963f; dl->AddLine(P(a, 355), P(a, 360), cl(0x636363), 1.5f * s); }
        for (int i = 0; i < 8; i++) { float a = -1.5707963f + 0.3926991f + i * 0.78539816f; UiDiamond(dl, P(a, 361), 8 * k, cl(0x222222), cl(0xACACAC), 1.2f * s); }
        // ---- the 8 slots
        for (int i = 0; i < 8; i++) {
            float mid = -1.5707963f + i * 0.78539816f, half = 0.3665191f, a0 = mid - half, a1 = mid + half; bool sel = i == wheelSel;
            float r1 = sel ? 342.f : 338.f;
            sectorFill(dl, C, 152 * k, r1 * k, a0, a1, sel ? 0x484848 : 0x232323, sel ? 0x181818 : 0x0C0C0C, 0.45f, r1 * k, A);
            if (sel) for (int g = 3; g >= 1; g--) { sectorPath(dl, C, 152 * k, r1 * k, a0, a1); dl->PathStroke(col(pal::glow, 0.07f * A), ImDrawFlags_Closed, (2.5f + g * 4.f) * s); }
            sectorPath(dl, C, 152 * k, r1 * k, a0, a1); dl->PathStroke(sel ? cl(0xD6D6D6) : cl(0xACACAC, 0.75f), ImDrawFlags_Closed, (sel ? 2.5f : 1.2f) * s);
            dl->PathArcTo(C, 159 * k, a0 + 0.02f, a1 - 0.02f, 20); dl->PathStroke(cl(0x050505, 0.8f), 0, 2 * s);
            // its spell: the socket, the name, the cost
            const SpellDef* d = spellBook.find(spellsKnown.wheel[i]);
            ImVec2 b = P(mid, 250); ImVec2 sc(b.x, b.y - 27 * k);
            if (sel) UiGlow(dl, sc, 120 * k, pal::glow, 0.10f * A);
            dl->AddCircleFilled(sc, 30 * k, cl(0x050505, 0.6f), 48);
            UiRadial(dl, ImVec2(sc.x, sc.y - 8 * k), 29 * k, 0x171717, 0x0A0705, A);
            if (sel) for (int g = 3; g >= 1; g--) dl->AddCircle(sc, 29 * k, col(pal::glow, 0.09f * A), 48, (1.6f + g * 3.f) * s);
            dl->AddCircle(sc, 29 * k, sel ? cl(0xD6D6D6) : cl(0x8C8C8C), 48, (sel ? 1.6f : 1.2f) * s);
            if (d) {
                SpellGlyph(dl, (int)d->icon, sc, 13 * k, cl(d->tint), 1.7f * s);
                SpacedText(dl, 16 * s, ImVec2(b.x, b.y + 15 * k), sel ? cl(pal::pale) : cl(pal::text), d->name.c_str(), 0.06f);
                std::string cost = std::to_string(d->cost) + " mana"; SpacedText(dl, 15 * s, ImVec2(b.x, b.y + 36 * k), cl(0x9FBDE3), cost.c_str(), 0.02f);
            } else {
                SpellGlyph(dl, -1, sc, 13 * k, cl(pal::textMuted, 0.8f), 1.4f * s);
                SpacedText(dl, 16 * s, ImVec2(b.x, b.y + 15 * k), cl(pal::textMuted, 0.85f), "Empty slot", 0.06f);
            }
        }
        // ---- the middle: stone in an iron rim; what is under the pointer
        dl->AddCircleFilled(C, 151 * k, cl(0x050505, 0.85f), 96);
        UiRadial(dl, ImVec2(C.x, C.y - 50 * k), 146 * k, 0x262626, 0x121212, A);
        UiRing(dl, C, 142 * k, 150 * k, A); dl->AddCircle(C, 150 * k, cl(0x050505, 0.8f), 96, 1.5f * s); dl->AddCircle(C, 142 * k, cl(0x050505, 0.8f), 96, 1.5f * s);
        dl->AddCircle(C, 134 * k, cl(0xACACAC, 0.28f), 96, 1 * s);
        UiInnerShadow(dl, C, 141 * k, 16 * k, 0.35f * A);
        const SpellDef* d = wheelSel >= 0 ? spellBook.find(spellsKnown.wheel[wheelSel]) : nullptr;
        auto Y = [&](float y) { return C.y + (y - 540) * k; };
        auto dotted = [&](const std::string& a, const std::string& b, float size, float track, float y, ImU32 c, float xShift) {   // "a · b", centred (the font has no middle dot: a drawn one)
            float wa = SpacedWidth(size, a.c_str(), track), wb = b.empty() ? 0 : SpacedWidth(size, b.c_str(), track), gap = b.empty() ? 0 : size * (0.9f + track * 3.5f), x0 = C.x + xShift - (wa + gap + wb) * 0.5f;
            SpacedText(dl, size, ImVec2(x0, y), c, a.c_str(), track, 0);
            if (!b.empty()) { dl->AddCircleFilled(ImVec2(x0 + wa + gap * 0.5f, y), std::max(1.2f, size * 0.09f), c, 12); SpacedText(dl, size, ImVec2(x0 + wa + gap, y), c, b.c_str(), track, 0); }
            return x0;
        };
        if (d) {
            std::string sa = d->school.empty() ? d->element : d->school, sb = d->school.empty() ? "" : d->element;
            for (char& ch : sa) ch = (char)std::toupper((unsigned char)ch); for (char& ch : sb) ch = (char)std::toupper((unsigned char)ch);
            dotted(sa, sb, 12 * s, 0.26f, Y(449), cl(pal::textMuted), 0);
            UiGlow(dl, ImVec2(C.x, Y(478)), 80 * k, pal::glow, 0.06f * A);
            SpacedText(dl, 30 * s, ImVec2(C.x, Y(478)), cl(pal::pale), d->name.c_str(), 0.02f);
            float x0 = dotted(std::to_string(d->cost) + " mana", d->id == spellsKnown.readied ? "held" : "", 18 * s, 0.02f, Y(507), cl(0x9FBDE3), 8 * s);
            UiDiamond(dl, ImVec2(x0 - 13 * s, Y(507)), 4 * k, cl(0x6F9FE0));
            float ly = 536; for (const std::string& l : spellWrap(this, d->line, 17 * s, 250 * k)) { SpacedText(dl, 17 * s, ImVec2(C.x, Y(ly)), cl(pal::text, 0.92f), l.c_str(), 0.01f); ly += 22; if (ly > 600) break; }
        } else if (wheelSel >= 0) {
            SpacedText(dl, 26 * s, ImVec2(C.x, Y(500)), cl(pal::textMuted), "Empty slot", 0.04f);
            SpacedText(dl, 16 * s, ImVec2(C.x, Y(538)), cl(pal::textMuted, 0.8f), "A spell you learn goes here.", 0.01f);
        } else {
            UiCrest(dl, ImVec2(C.x, Y(510)), 70 * k, col(pal::crest, 0.22f * A));
            SpacedText(dl, 16 * s, ImVec2(C.x, Y(580)), cl(pal::textMuted, 0.9f), spellsKnown.learned.empty() ? "You know no spells yet" : "Point at a spell", 0.04f);
        }
        // ---- the pointer: a pale diamond on the rim at the chosen slot
        if (wheelSel >= 0) {
            float a = -1.5707963f + wheelSel * 0.78539816f; ImVec2 pc = P(a, 382), ax(std::cos(a), std::sin(a)), px(-ax.y, ax.x);
            ImVec2 q[4] = { ImVec2(pc.x + ax.x * 14 * k, pc.y + ax.y * 14 * k), ImVec2(pc.x + px.x * 10 * k, pc.y + px.y * 10 * k), ImVec2(pc.x - ax.x * 14 * k, pc.y - ax.y * 14 * k), ImVec2(pc.x - px.x * 10 * k, pc.y - px.y * 10 * k) };
            UiGlow(dl, pc, 30 * k, pal::glow, 0.18f * A);
            dl->AddConvexPolyFilled(q, 4, cl(0xD6D6D6)); dl->AddPolyline(q, 4, cl(0x5A5A5A), ImDrawFlags_Closed, 1 * s);
        }
        // ---- the keys under it
        {
            const bool padNow = padLast && pad.connected;
            std::string hold = "HOLD " + (padNow ? padButtonLabel((PadButton)std::max(0, settings.pad.of(Act::Wheel)), pad.kind) : KeyLabel(settings.keys.key[(int)Act::Wheel][0]));
            struct K { std::string k; const char* t; } ks[3] = { { hold, "Open the wheel (time slows)" }, { padNow ? "RIGHT STICK" : "MOUSE", "Point at a spell" }, { "RELEASE", "Ready it in your hand" } };
            float w = 0; for (const K& q : ks) w += std::max(SpacedWidth(15 * s, q.k.c_str(), 0.05f) + 16 * s, 30 * s) + 8 * s + SpacedWidth(19 * s, q.t, 0.02f) + 34 * s; w -= 34 * s;
            float x = C.x - w * 0.5f, y = vy + 954 * s;
            for (const K& q : ks) {
                float kw = UiKeyCap(dl, ImVec2(x, y), q.k.c_str(), s, 15); x += kw + 8 * s;
                SpacedText(dl, 19 * s, ImVec2(x, y), cl(pal::text), q.t, 0.02f, 0); x += SpacedWidth(19 * s, q.t, 0.02f) + 34 * s;
            }
            std::string note = d ? (d->id == spellsKnown.readied ? "In your hand. " : "") + std::string("Cast with ") + (padNow ? padButtonLabel((PadButton)std::max(0, settings.pad.of(Act::Cast)), pad.kind) : KeyLabel(settings.keys.key[(int)Act::Cast][0])) + "; slots fill from spells you have learned."
                                 : "Slots fill from spells you have learned; an empty slot shows where a new one goes.";
            SpacedText(dl, 16 * s, ImVec2(C.x, vy + 997 * s), cl(pal::textMuted, 0.9f), note.c_str(), 0.01f);
        }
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
