// app_hud.cpp : part of App (app.h) - the in-game HUD after Lorey's design (2026-12-14), in the title's look and the game's font:
// health, stamina and mana top left; the round minimap top right with the current quest under it; in combat the lock-on brackets,
// the target's bars over its head and the finisher prompt. hud.h has the plain parts (stamina, the minimap's picture and points).
#include "app.h"
#include "uikit.h"
namespace pal = uik::pal;

static ImU32 hudCol(uint32_t rgb, float a) { return IM_COL32((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, (int)(std::clamp(a, 0.f, 1.f) * 255)); }
static void hudDiamond(ImDrawList* dl, ImVec2 c, float r, ImU32 fill, ImU32 stroke = 0, float th = 1) {
    ImVec2 p[4] = { ImVec2(c.x, c.y - r), ImVec2(c.x + r, c.y), ImVec2(c.x, c.y + r), ImVec2(c.x - r, c.y) };
    if (fill >> 24) dl->AddConvexPolyFilled(p, 4, fill);
    if (stroke >> 24) dl->AddPolyline(p, 4, stroke, ImDrawFlags_Closed, th);
}

// ---------------------------------------------------------------- the minimap's picture (a few rows a frame)
uint32_t App::TexAverage(int layer) {   // a texture's average colour (0xAABBGGRR; 0 see-through all over), worked out once
        if (layer < 0 || layer >= (int)reg.textureCount()) return 0;
        if ((int)hudTexAvg.size() != (int)reg.textureCount()) hudTexAvg.assign(reg.textureCount(), 0xFFFFFFFFu);
        uint32_t& c = hudTexAvg[layer];
        if (c == 0xFFFFFFFFu) {
            const TexImage& im = reg.image(layer); double r = 0, g = 0, b = 0, n = 0;
            for (size_t i = 0; i + 3 < im.rgba.size(); i += 4) if (im.rgba[i + 3] > 128) { r += im.rgba[i]; g += im.rgba[i + 1]; b += im.rgba[i + 2]; n++; }
            c = n > 0 ? (uint32_t)(r / n) | ((uint32_t)(g / n) << 8) | ((uint32_t)(b / n) << 16) | 0xFF000000u : 0;
        }
        return c;
    }
uint32_t App::HudColumn(int x, int z, int& h) {
        if (!world) return 0;
        int y0 = (int)std::floor(player.feet.y) + 24, y1 = y0 - 56; const Chunk* c0 = nullptr; int cy = INT_MIN;
        for (int y = y0; y > y1; y--) {
            if (floorDiv(y, CS) != cy) { cy = floorDiv(y, CS); c0 = world->chunk(chunkOf(x, y, z)); }   // (one look for its chunk, not one a block)
            BlockId v = c0 ? c0->get(floorMod(x, CS), floorMod(y, CS), floorMod(z, CS)) : AIR; if (typeOf(v) == AIR || !reg.has(v)) continue;
            const BlockDef& d = reg.get(v); int layer = d.tex[F_PY];
            if (layer < 0 || layer >= (int)reg.textureCount()) continue;
            uint32_t c = TexAverage(layer);
            if (!c) continue;   // (see-through all over: look further down)
            h = y; return c;
        }
        h = y1; return 0;
    }
void App::HudMinimapStep() {   // builds the next picture a few rows a frame; when done it is shown and the next one starts where he is now
        if (!world) return;
        const int N = 96, rowsAFrame = 12;
        if (hudMapBuild.size != N || hudMapRow >= N) {
            if (hudMapBuild.size == N && hudMapRow >= N && !hudMapDone) {   // (finished: up to the graphics card)
                hudMapShown = hudMapBuild;
                if (!hudMapTx) {
                    D3D11_TEXTURE2D_DESC d{}; d.Width = d.Height = N; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1;
                    d.BindFlags = D3D11_BIND_SHADER_RESOURCE; d.Usage = D3D11_USAGE_DYNAMIC; d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
                    if (FAILED(dev->CreateTexture2D(&d, nullptr, &hudMapTx)) || FAILED(dev->CreateShaderResourceView(hudMapTx.Get(), nullptr, &hudMapSRV))) { hudMapTx.Reset(); return; }
                }
                D3D11_MAPPED_SUBRESOURCE m;
                if (SUCCEEDED(ctx->Map(hudMapTx.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) { for (int y = 0; y < N; y++) std::memcpy((uint8_t*)m.pData + (size_t)y * m.RowPitch, &hudMapShown.px[(size_t)y * N], N * 4); ctx->Unmap(hudMapTx.Get(), 0); }
            }
            const int nx = (int)std::floor(player.feet.x), nz = (int)std::floor(player.feet.z); const bool first = hudMapBuild.size != N;
            hudMapRow = N;   // (the next one: at most 10 a second while he moves, one a second while he stands)
            if (!first && animTime >= hudMapAt && animTime - hudMapAt < (nx != hudMapCX || nz != hudMapCZ ? 0.1 : 1.0)) { hudMapDone = true; return; }
            hudMapAt = animTime; hudMapDone = false;
            hudMapBuild.size = N; hudMapRow = 0; hudMapCX = (int)std::floor(player.feet.x); hudMapCZ = (int)std::floor(player.feet.z);
        }
        minimapRows(hudMapBuild, hudMapCX, hudMapCZ, hudMapRow, hudMapRow + rowsAFrame, [this](int x, int z, int& h) { return HudColumn(x, z, h); });
        hudMapRow += rowsAFrame;
    }

// ---------------------------------------------------------------- the lock-on target (the nearest training dummy in view)
bool App::SeesFrom(V3 eye, V3 at) const {   // nothing solid between (blocks, shut doors)
        V3 d = at - eye; double L = length(d); if (!world || L < 1e-3) return true; d = d * (1 / L); Hit h;
        return !world->raycast(eye, d, L, h) && world->sightBlocked(eye, d, L, &at) >= L - 1e-6;
    }
void App::HudPickTarget() {
        if (!heroLocked) { heroLockId = 0; return; }
        auto posOf = [&](const WorldObject& o) { return FoePos(o); };
        if (heroLockId) {   // (kept while it is there and near)
            for (const WorldObject& o : objects) if (o.id == heroLockId && (IsFoe(o) || EnemyAway(o.id))) { V3 d = posOf(o) - player.feet; if (std::sqrt(d.x * d.x + d.z * d.z) < 20) return; }
            heroLockId = 0;
        }
        V3 fw{ std::sin(player.yaw), 0, std::cos(player.yaw) }; double best = 1e9;
        for (const WorldObject& o : objects) {
            if (!IsFoe(o) || (ShifterWatches(o) && shiftForm < 2)) continue;   // (the Shifter: not while it only watches from afar)
            V3 d = posOf(o) - player.feet; d.y = 0; double l = std::sqrt(d.x * d.x + d.z * d.z); if (l > 14 || l < 1e-3) continue;
            double facing = (d.x * fw.x + d.z * fw.z) / l; if (facing < 0.35) continue;   // (ahead of the camera, roughly)
            if (!SeesFrom(player.feet + V3{ 0, playRules.height * 0.85, 0 }, posOf(o) + V3{ 0, 1.1, 0 })) continue;   // (behind a wall)
            double score = l * (2 - facing); if (score < best) { best = score; heroLockId = o.id; }
        }
    }
bool App::HudTargetPos(V3& at) const {
        if (!heroLockId) return false;
        for (const WorldObject& o : objects) if (o.id == heroLockId) { at = FoePos(o); return true; }
        return false;
    }

// ---------------------------------------------------------------- stamina (spent in HeroControls, coming back here)
void App::HudStaminaStep(float dt, bool sprinting) {
        const PlayerRules& r = playRules;
        stam.max = std::max(1.f, r.maxStamina); stam.value = std::min(stam.value, stam.max);
        stam.update(dt, sprinting, heroCombat.blocking, r.costSprint * std::max(0.f, 1 + SkillFx("sprint_stamina") / 100), r.staminaRegen, r.staminaDelay, 0.4f + 0.6f * std::clamp(SkillFx("stamina_regen_blocking") / 100, 0.f, 1.f)); WebStep(dt);
        mana = std::min(mana, r.maxMana);
        // the bars' lag: what was just lost shows a moment longer, then drains away (Souls style)
        auto lag = [&](float& shown, float now, float& wait) { if (now >= shown) { shown = now; wait = 0; } else if ((wait += dt) > 0.6f) shown = std::max(now, shown - (shown - now) * std::min(1.f, dt * 5) - dt * 2); };
        lag(hudHealthLag, play.health, hudHealthWait); lag(hudStaminaLag, stam.value, hudStaminaWait);
    }

// ---------------------------------------------------------------- drawing
void App::GameHud(ImDrawList* dl) {
        if (menuOn) return;   // (the game menu covers it)
        int from = dl->VtxBuffer.Size;   // (talking: all of it fades out)
        HudMinimapStep();
        HudVitals(dl); HudMinimap(dl); HudQuest(dl); HudCombat(dl);
        BowCrosshair(dl);   // (aiming the bow)
        MagicWheel(dl);   // (held: over the rest, the vitals still showing)
        if (scene.on) HudFade(dl, from, 0); else if (talk.fade > 0) HudFade(dl, from, 1 - talk.fade);
    }
#define HUD_FRAME const float s = rh / 1080.f, W = (float)rw; (void)W; \
        auto X = [&](float x) { return vx + x * s; }; auto Y = [&](float y) { return vy + y * s; }; auto XR = [&](float fromRight) { return vx + W - fromRight * s; }; (void)X; (void)Y; (void)XR;
void App::HudVitals(ImDrawList* dl) {
        HUD_FRAME const PlayerRules& r = playRules;
        // ---- the crest medallion (top left, 92 px) and from its right edge health, stamina, mana (Lorey's restyle, 2026-12-15)
        {
            auto row = [&](float yMid, float lead, float leadTh, float pad, float w, float h, float frac, float lagFrac, uint32_t t0, uint32_t t1, uint32_t t2) {
                float x0 = X(126 + pad); dl->AddLine(ImVec2(x0, Y(yMid)), ImVec2(x0 + lead * s, Y(yMid)), hudCol(pal::line, 1), leadTh * s);
                ImVec2 a(x0 + lead * s, std::round(Y(yMid) - h * 0.5f * s)), b(x0 + (lead + w) * s, std::round(Y(yMid) + h * 0.5f * s));
                UiBar(dl, a, b, frac, lagFrac, t0, t1, t2, s, 1);
                return b.x + 14 * s;
            };
            float maxH = std::max(1.f, r.maxHealth);
            float tx = row(46, 14, 2, 0, 440, 18, play.health / maxH, hudHealthLag / maxH, pal::health0, pal::health1, pal::health2);
            char now[24], mx[24]; std::snprintf(now, sizeof now, "%.0f ", std::max(0.f, play.health)); std::snprintf(mx, sizeof mx, "/ %.0f", r.maxHealth);
            float nx = tx + 10 * s; SpacedText(dl, 16 * s, ImVec2(nx + 1, Y(46) + 1), IM_COL32(0, 0, 0, 200), now, 0.06f, 0); SpacedText(dl, 16 * s, ImVec2(nx, Y(46)), hudCol(pal::text, 1), now, 0.06f, 0);
            nx += SpacedWidth(16 * s, now, 0.06f); SpacedText(dl, 16 * s, ImVec2(nx, Y(46)), hudCol(pal::textMuted, 1), mx, 0.06f, 0);
            row(76, 6, 1, 8, 330, 10, stam.value / stam.max, stam.value / stam.max, pal::stamina0, pal::stamina1, pal::stamina2);
            if (r.maxMana > 0) row(106, 6, 1, 8, 290, 10, mana / r.maxMana, mana / r.maxMana, pal::mana0, pal::mana1, pal::mana2);
            if (wheelAmt > 0.01f && wheelSel >= 0) if (const SpellDef* sd = spellBook.find(spellsKnown.wheel[wheelSel])) {   // (the wheel: what the spell under the pointer would cost)
                std::string c = "-" + std::to_string(sd->cost); SpacedText(dl, 15 * s, ImVec2(X(470), Y(95)), hudCol(mana >= sd->cost ? 0x9FBDE3 : pal::worse, wheelAmt), c.c_str(), 0.02f); }
            ImVec2 cc(X(86), Y(76)); float cr = 46 * s;   // (the medallion over the bars' lead lines, as drawn)
            for (int i = 3; i >= 1; i--) dl->AddCircleFilled(ImVec2(cc.x, cc.y + 4 * s), cr + 4 * s + 4.f * i * s, IM_COL32(0, 0, 0, 40), 64);   // (drop shadow)
            dl->AddCircleFilled(cc, cr + 4 * s, hudCol(pal::line, 0.5f), 64); dl->AddCircleFilled(cc, cr + 2 * s, IM_COL32(10, 10, 10, 255), 64);
            UiRadial(dl, ImVec2(cc.x, cc.y - cr * 0.24f), cr, pal::medalInner, pal::back); dl->AddCircle(cc, cr - 1.5f * s, hudCol(pal::rim, 1), 64, 3 * s);
            UiInnerShadow(dl, cc, cr - 3 * s, 14 * s, 0.9f);
            UiCrest(dl, cc, 46 * s, uik::col(pal::crest));
            float iy = 150;   // what he carries (keys, counted things), small, under the medallion
            for (const std::string& k : inv.keys) { hudDiamond(dl, ImVec2(X(62), Y(iy)), 4 * s, hudCol(pal::line, 1)); SpacedText(dl, 17 * s, ImVec2(X(74), Y(iy)), hudCol(pal::text, 0.9f), k.c_str(), 0.04f, 0); iy += 24; }
            for (auto& c : inv.counts) { std::string tt = c.first + "  x " + std::to_string(c.second); hudDiamond(dl, ImVec2(X(62), Y(iy)), 4 * s, 0, hudCol(pal::line, 1), s); SpacedText(dl, 17 * s, ImVec2(X(74), Y(iy)), hudCol(pal::text, 0.9f), tt.c_str(), 0.04f, 0); iy += 24; }
        }
    }
// the minimap (top right): 248 px of sepia map in a heavy bronze ring (ticks, rivets, studs, a shield plate with N), north up
void App::HudMinimap(ImDrawList* dl) {
        HUD_FRAME const float blocksAcross = 64;
        ImVec2 mc(XR(44 + 150), Y(30 + 150)); const float mr = 124 * s;
        {
            dl->AddCircleFilled(mc, mr, IM_COL32(0x1B, 0x1A, 0x14, 255), 96);
            if (hudMapSRV && hudMapShown.size > 0) {
                float N = (float)hudMapShown.size, half = blocksAcross * 0.5f;
                float u0 = ((float)player.feet.x - half - hudMapShown.originX) / N, v0 = ((float)player.feet.z - half - hudMapShown.originZ) / N;
                dl->AddCallback(PointSampling, nullptr);   // (blocky: each block a square)
                dl->AddImageRounded((ImTextureID)(intptr_t)hudMapSRV.Get(), ImVec2(mc.x - mr, mc.y - mr), ImVec2(mc.x + mr, mc.y + mr), ImVec2(u0, v0), ImVec2(u0 + blocksAcross / N, v0 + blocksAcross / N), IM_COL32(232, 212, 178, 255), mr);   // (sepia, a little darker)
                dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
            }
            UiInnerShadow(dl, mc, mr, 30 * s, 0.9f);
            // the quest marker: a glowing pale gold diamond (at the ring's edge when it is further away)
            V3 qp; if (quest.on && QuestMarkerPos(qp)) {
                float ox, oy; bool in; minimapPoint(player.feet.x, player.feet.z, qp.x, qp.z, blocksAcross, 248 * s, ox, oy, in);
                if (!in) { float l = std::sqrt(ox * ox + oy * oy); if (l > 1e-3f) { ox *= (mr - 10 * s) / l; oy *= (mr - 10 * s) / l; } }
                dl->AddCircleFilled(ImVec2(mc.x + ox, mc.y + oy), 11 * s, hudCol(pal::marker, 0.18f));
                hudDiamond(dl, ImVec2(mc.x + ox, mc.y + oy), 8 * s, hudCol(pal::marker, 1), hudCol(pal::back, 1), s);
            }
            if (ownMarkerOn && ownMarkerWorld == CurrentWorld()) {   // his own marker (set on the map)
                float ox, oy; bool in; minimapPoint(player.feet.x, player.feet.z, ownMarker.x, ownMarker.y, blocksAcross, 248 * s, ox, oy, in);
                if (!in) { float l = std::sqrt(ox * ox + oy * oy); if (l > 1e-3f) { ox *= (mr - 10 * s) / l; oy *= (mr - 10 * s) / l; } }
                hudDiamond(dl, ImVec2(mc.x + ox, mc.y + oy), 6 * s, hudCol(0x7A1F12, 0.9f), hudCol(0xE6E6E6, 1), 1.2f * s);
            }
            // the ring
            dl->AddCircle(mc, 146 * s, hudCol(pal::line, 0.55f), 128, 1 * s);
            UiRing(dl, mc, 125.5f * s, 140.5f * s);
            dl->AddCircle(mc, 125 * s, hudCol(pal::ink, 1), 128, 1.5f * s); dl->AddCircle(mc, 141 * s, hudCol(pal::ink, 1), 128, 1.5f * s);
            for (int k = 0; k < 36; k++) { float an = k * 3.14159265f / 18; ImVec2 d(std::cos(an), std::sin(an)); dl->AddLine(ImVec2(mc.x + d.x * 128 * s, mc.y + d.y * 128 * s), ImVec2(mc.x + d.x * 134 * s, mc.y + d.y * 134 * s), hudCol(pal::tick, 1), 1.5f * s); }
            for (int k = 0; k < 12; k++) { if (k % 3 == 0) continue; float an = k * 3.14159265f / 6; ImVec2 p(mc.x + std::cos(an) * 140 * s, mc.y + std::sin(an) * 140 * s); dl->AddCircleFilled(p, 2.4f * s, hudCol(pal::metalHi, 1), 12); dl->AddCircle(p, 2.4f * s, hudCol(pal::tick, 1), 12, 0.8f * s); }
            for (int k = 0; k < 3; k++) {   // studs east, south, west
                ImVec2 d = k == 0 ? ImVec2(1, 0) : k == 1 ? ImVec2(0, 1) : ImVec2(-1, 0); ImVec2 p(mc.x + d.x * 141 * s, mc.y + d.y * 141 * s);
                UiDiamond(dl, p, 9 * s, hudCol(pal::tipBack, 1), hudCol(pal::line, 1), 1.6f * s); UiDiamond(dl, p, 4 * s, hudCol(pal::line, 1));
            }
            ImVec2 sh[6] = { ImVec2(mc.x, mc.y - 146 * s), ImVec2(mc.x + 20 * s, mc.y - 136 * s), ImVec2(mc.x + 20 * s, mc.y - 124 * s), ImVec2(mc.x, mc.y - 114 * s), ImVec2(mc.x - 20 * s, mc.y - 124 * s), ImVec2(mc.x - 20 * s, mc.y - 136 * s) };
            dl->AddConvexPolyFilled(sh, 6, hudCol(pal::shieldBack, 1)); dl->AddPolyline(sh, 6, hudCol(pal::ring2, 1), ImDrawFlags_Closed, 2.5f * s);
            SpacedText(dl, 13 * s, ImVec2(mc.x, mc.y - 130 * s), hudCol(pal::textBright, 1), "N", 0, 0.5f);
            // the hero: a red ink arrow pointing where he faces
            double yaw = heroAnimOn ? heroYaw : player.yaw; float sn = (float)std::sin(3.14159265 - yaw), cs = (float)std::cos(3.14159265 - yaw);
            auto rot = [&](float x, float y) { return ImVec2(mc.x + (x * cs - y * sn) * s, mc.y + (x * sn + y * cs) * s); };
            ImVec2 ar[4] = { rot(0, -14), rot(8, 10), rot(0, 4), rot(-8, 10) };
            ImVec2 a1[3] = { ar[0], ar[1], ar[2] }, a2[3] = { ar[0], ar[2], ar[3] };
            dl->AddConvexPolyFilled(a1, 3, hudCol(pal::heroArrow, 1)); dl->AddConvexPolyFilled(a2, 3, hudCol(pal::heroArrow, 1));
            dl->AddPolyline(ar, 4, hudCol(pal::heroArrowEdge, 1), ImDrawFlags_Closed, 1.4f * s);
        }
    }
// the current quest (right-aligned under the map): MAIN QUEST on a nameplate, on a dark backing that fades to the left
void App::HudQuest(ImDrawList* dl) {
        HUD_FRAME
        if (quest.on) {
            float right = XR(44 + 12), top = Y(346), g = 7 * s;
            V3 qp; bool marker = QuestMarkerPos(qp);
            float hgt = 16 * s + 36 * s + g + 29 * s + g + 10 * s + (quest.objective.empty() ? 0 : g + 27 * s) + (marker ? g + 21 * s : 0) + 16 * s;
            float bl = XR(44 + 380), br = XR(44), bm = bl + (br - bl) * 0.4f;
            dl->AddRectFilledMultiColor(ImVec2(bl, top), ImVec2(bm, top + hgt), IM_COL32(10, 10, 10, 0), IM_COL32(10, 10, 10, 115), IM_COL32(10, 10, 10, 115), IM_COL32(10, 10, 10, 0));
            dl->AddRectFilledMultiColor(ImVec2(bm, top), ImVec2(br, top + hgt), IM_COL32(10, 10, 10, 115), IM_COL32(10, 10, 10, 184), IM_COL32(10, 10, 10, 184), IM_COL32(10, 10, 10, 115));
            float y = top + 16 * s;
            UiPlate(dl, ImVec2(right, y + 18 * s), "MAIN QUEST", s * 0.9f, 1); y += 36 * s + g;
            SpacedText(dl, 24 * s, ImVec2(right + 1, y + 15 * s + 1), IM_COL32(0, 0, 0, 200), quest.name.c_str(), 0.04f, 1);
            SpacedText(dl, 24 * s, ImVec2(right, y + 15 * s), hudCol(pal::textBright, 1), quest.name.c_str(), 0.04f, 1); y += 29 * s + g;
            dl->AddLine(ImVec2(right - 230 * s, y + 5 * s), ImVec2(right - 20 * s, y + 5 * s), hudCol(pal::line, 0.55f), 1); UiDiamond(dl, ImVec2(right - 10 * s, y + 5 * s), 5 * s, hudCol(pal::line, 1)); y += 10 * s;
            if (!quest.objective.empty()) { y += g; SpacedText(dl, 21 * s, ImVec2(right + 1, y + 13 * s + 1), IM_COL32(0, 0, 0, 200), quest.objective.c_str(), 0.02f, 1); SpacedText(dl, 21 * s, ImVec2(right, y + 13 * s), hudCol(pal::text, 1), quest.objective.c_str(), 0.02f, 1); y += 27 * s; }
            if (marker) {
                y += g; double d = std::sqrt((qp.x - player.feet.x) * (qp.x - player.feet.x) + (qp.z - player.feet.z) * (qp.z - player.feet.z));
                char t[64]; std::snprintf(t, sizeof t, "%.0f m to the marker", d);
                float tw = SpacedWidth(17 * s, t, 0.02f);
                hudDiamond(dl, ImVec2(right - tw - 13 * s, y + 10 * s), 5 * s, 0, hudCol(pal::marker, 1), 1.4f * s);
                SpacedText(dl, 17 * s, ImVec2(right, y + 10 * s), hudCol(pal::textMuted, 1), t, 0.02f, 1);
            }
        }
    }
// combat: the lock-on brackets, the target's bars, the finisher prompt
void App::HudCombat(ImDrawList* dl) {
        HUD_FRAME
        HudPickTarget();
        V3 tp;
        if (HudTargetPos(tp) && !EnemyAway(heroLockId)) {
            const WorldObject* to = nullptr; for (const WorldObject& o : objects) if (o.id == heroLockId) to = &o;
            FrameRef f = to ? ModelOf(*to) : FrameRef{};
            if (to && f && heroFin.victim != to->id) {
                Box3 b = objectBounds(*to, *f); V3 off = tp - to->pos;
                float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f; bool any = false;
                for (int k = 0; k < 8; k++) { V3 c{ (k & 1) ? b.hi.x : b.lo.x, (k & 2) ? b.hi.y : b.lo.y, (k & 4) ? b.hi.z : b.lo.z }; ImVec2 p; if (Project(c + off, p)) { x0 = std::min(x0, p.x); y0 = std::min(y0, p.y); x1 = std::max(x1, p.x); y1 = std::max(y1, p.y); any = true; } }
                if (any) HudLockOn(dl, x0, y0, x1, y1);
            }
        }
        for (const WorldObject& o : objects) {   // over a target's head: its health in the iron housing (bronze tips both ends), while stunned STUNNED and the glowing stun bar
            if (o.kind != ObjKind::Dummy || Gone(o) || heroFin.victim == o.id) continue;
            auto it = dummyRt.find(o.id); if (it == dummyRt.end()) continue; const DummyRt& rt = it->second; FrameRef f = ModelOf(o); if (!f) continue;
            bool show = o.id == heroLockId || rt.d.sinceHit < 5 || rt.d.stunned > 0 || rt.d.down > 0; if (!show) continue;
            V3 at = rt.moved ? rt.pos : o.pos; Box3 b = objectBounds(o, *f); ImVec2 sp; if (!Project(V3{ at.x, at.y + (b.hi.y - o.pos.y) + 0.35, at.z }, sp)) continue;
            float st = rt.d.stunned > 0 ? rt.d.stunned / std::max(0.01f, rt.d.stunTime) : rt.d.stun / 100.f;
            HudTargetBar(dl, sp, rt.d.hp / std::max(1.f, rt.d.maxHp), st, rt.d.stunned > 0);
            if (rt.d.stunned > 0 && length(V3{ at.x - player.feet.x, 0, at.z - player.feet.z }) < 3.0 * HeroBodyScale() + 0.5) hudFinisherNow = true;
        }
        EnemyHud(dl); BossBar(dl);
        if (hudFinisherNow) {   // the finisher prompt: its key in an ember diamond with a glow, FINISHER, on a dark band with bronze lines above and below
            hudPromptNow = true;
            std::string key = padLast && pad.connected ? padButtonLabel((PadButton)std::max(0, settings.pad.of(Act::Finisher)), pad.kind) : KeyLabel(settings.keys.key[(int)Act::Finisher][0]);
            HudFinisherPrompt(dl, key.c_str());
        } else if (heroUse.kind) {   // (his hands are on something: no prompt)
        } else if (const char* what = nullptr; UseInReach(&what) >= 0) {   // a chest, a lever, something to pick up
            hudPromptNow = true;
            std::string key = padLast && pad.connected ? padButtonLabel((PadButton)std::max(0, settings.pad.of(Act::Use)), pad.kind) : KeyLabel(settings.keys.key[(int)Act::Use][0]);
            HudFinisherPrompt(dl, key.c_str(), what);
        } else if (playMode && !talk.on && !heroResting && player.onGround && HeroDoorInReach() >= 0) {   // a door in front of him: Use opens it
            hudPromptNow = true;
            std::string key = padLast && pad.connected ? padButtonLabel((PadButton)std::max(0, settings.pad.of(Act::Use)), pad.kind) : KeyLabel(settings.keys.key[(int)Act::Use][0]);
            HudFinisherPrompt(dl, key.c_str(), "OPEN");
        } else if (playMode && !talk.on && NpcTalkInReach() >= 0) {   // someone to talk to in front of him: Use talks
            hudPromptNow = true;
            std::string key = padLast && pad.connected ? padButtonLabel((PadButton)std::max(0, settings.pad.of(Act::Use)), pad.kind) : KeyLabel(settings.keys.key[(int)Act::Use][0]);
            HudFinisherPrompt(dl, key.c_str(), "TALK");
        } else if (playMode && !talk.on && heroResting && heroRestHealed && heroRestT > 1 && !shrineTo.empty() && !shrineOpen && !zoneRun.stage) {   // kneeling: Use for the other shrines
            hudPromptNow = true;
            std::string key = padLast && pad.connected ? padButtonLabel((PadButton)std::max(0, settings.pad.of(Act::Use)), pad.kind) : KeyLabel(settings.keys.key[(int)Act::Use][0]);
            HudFinisherPrompt(dl, key.c_str(), "TRAVEL");
        } else if (playMode && !talk.on && !heroResting && player.onGround && !heroLedge && HeroNearCheckpoint()) {   // by a shrine: Use to kneel and rest
            hudPromptNow = true;
            std::string key = padLast && pad.connected ? padButtonLabel((PadButton)std::max(0, settings.pad.of(Act::Use)), pad.kind) : KeyLabel(settings.keys.key[(int)Act::Use][0]);
            HudFinisherPrompt(dl, key.c_str(), "REST");
        } else if (playMode && !talk.on && !heroResting && !heroLedge && heroClimbDown) {   // at an edge with a ladder or a climbable wall below: Use climbs down
            hudPromptNow = true;
            std::string key = padLast && pad.connected ? padButtonLabel((PadButton)std::max(0, settings.pad.of(Act::Use)), pad.kind) : KeyLabel(settings.keys.key[(int)Act::Use][0]);
            HudFinisherPrompt(dl, key.c_str(), "CLIMB DOWN");
        }
        hudFinisherNow = false; HudFound(dl);
    }

// the lock-on: bronze corner brackets, each with a thin inner line, two curls and a pale diamond at its point; a diamond in a ring in the middle
void App::HudLockOn(ImDrawList* dl, float x0, float y0, float x1, float y1) {
        HUD_FRAME
        float pad = 10 * s; x0 -= pad; y0 -= pad; x1 += pad; y1 += pad;
        ImU32 bz = hudCol(pal::line, 1), bz5 = hudCol(pal::line, 0.5f);
        auto corner = [&](float cx, float cy, float sx, float sy) {
            auto P = [&](float x, float y) { return ImVec2(cx + sx * x * s, cy + sy * y * s); };
            ImVec2 L1[3] = { P(2, 30), P(2, 2), P(30, 2) }; dl->AddPolyline(L1, 3, bz, 0, 2.5f * s);
            ImVec2 L2[3] = { P(8, 24), P(8, 8), P(24, 8) }; dl->AddPolyline(L2, 3, bz5, 0, 1.f * s);
            dl->PathLineTo(P(30, 2)); dl->PathBezierCubicCurveTo(P(38, 2), P(40, 8), P(36, 11)); dl->PathBezierCubicCurveTo(P(33, 13), P(30, 10), P(32, 8)); dl->PathStroke(bz, 0, 1.6f * s);
            dl->PathLineTo(P(2, 30)); dl->PathBezierCubicCurveTo(P(2, 38), P(8, 40), P(11, 36)); dl->PathBezierCubicCurveTo(P(13, 33), P(10, 30), P(8, 32)); dl->PathStroke(bz, 0, 1.6f * s);
            UiDiamond(dl, P(2, 2), 5 * s, hudCol(pal::textBright, 1));
        };
        corner(x0, y0, 1, 1); corner(x1, y0, -1, 1); corner(x0, y1, 1, -1); corner(x1, y1, -1, -1);
        ImVec2 m((x0 + x1) * 0.5f, (y0 + y1) * 0.5f);
        dl->AddCircle(m, 12 * s, hudCol(pal::line, 0.6f), 32, 1.f * s); UiDiamond(dl, m, 9 * s, hudCol(pal::marker, 1));
    }
// a target's bars over its head (sp: above its head): health in the iron housing with bronze tips both ends; STUNNED and the stun bar, glowing while stunned
void App::HudTargetBar(ImDrawList* dl, ImVec2 sp, float hp, float st, bool stunned) {
        HUD_FRAME
        float bw = 150 * s, x0 = std::round(sp.x - bw * 0.5f), y = std::round(sp.y);
        if (stunned) { SpacedText(dl, 13 * s, ImVec2(sp.x + 1, y - 15 * s + 1), IM_COL32(0, 0, 0, 200), "STUNNED", 0.26f); SpacedText(dl, 13 * s, ImVec2(sp.x, y - 15 * s), hudCol(pal::stunned, 1), "STUNNED", 0.26f); }
        UiBar(dl, ImVec2(x0, y), ImVec2(x0 + bw, y + 9 * s), hp, hp, pal::health0, pal::health1, pal::health2, s, 2);
        if (st > 0.001f) {
            float yy = y + 9 * s + 5 * s, sw = bw * std::clamp(st, 0.f, 1.f); float al = stunned ? 1.f : 0.6f;
            dl->AddRectFilled(ImVec2(x0, yy), ImVec2(x0 + bw, yy + 4 * s), hudCol(pal::ink, 1)); dl->AddRect(ImVec2(x0 - 1, yy - 1), ImVec2(x0 + bw + 1, yy + 4 * s + 1), hudCol(pal::metalDark, 1), 0.f, 0, 1.f);
            if (stunned) for (int i = 1; i <= 3; i++) dl->AddRectFilled(ImVec2(x0 - 2.f * i * s, yy - 2.f * i * s), ImVec2(x0 + sw + 2.f * i * s, yy + (4 + 2.f * i) * s), hudCol(pal::stun0, 0.07f), 3 * s * i);
            dl->AddRectFilledMultiColor(ImVec2(x0, yy), ImVec2(x0 + sw, yy + 4 * s), hudCol(pal::stun0, al), hudCol(pal::stun1, al), hudCol(pal::stun1, al), hudCol(pal::stun0, al));
        }
    }
// the finisher prompt: its key in an ember diamond with a glow, FINISHER, on a dark band with bronze lines above and below
void App::HudFinisherPrompt(ImDrawList* dl, const char* key, const char* label) {
        HUD_FRAME
        float tw = SpacedWidth(20 * s, label, 0.32f), w = 22 * s + 46 * s + 18 * s + tw + 40 * s, h = 70 * s;
        float x0 = std::round(vx + (W - w) * 0.5f), y0 = Y(870), e = w * 0.18f;
        ImU32 dk = IM_COL32(16, 16, 16, 230), z = IM_COL32(10, 10, 10, 0);
        dl->AddRectFilledMultiColor(ImVec2(x0, y0), ImVec2(x0 + e, y0 + h), z, dk, dk, z); dl->AddRectFilled(ImVec2(x0 + e, y0), ImVec2(x0 + w - e, y0 + h), dk); dl->AddRectFilledMultiColor(ImVec2(x0 + w - e, y0), ImVec2(x0 + w, y0 + h), dk, z, z, dk);
        dl->AddLine(ImVec2(x0, y0), ImVec2(x0 + w, y0), hudCol(pal::line, 0.55f), 1); dl->AddLine(ImVec2(x0, y0 + h), ImVec2(x0 + w, y0 + h), hudCol(pal::line, 0.55f), 1);
        ImVec2 kc(x0 + 22 * s + 23 * s, y0 + h * 0.5f); float kr = 17 * s * 1.414f * 0.82f;
        UiGlow(dl, kc, kr + 14 * s, pal::glow, 0.32f);
        ImVec2 dm[4] = { ImVec2(kc.x, kc.y - kr), ImVec2(kc.x + kr, kc.y), ImVec2(kc.x, kc.y + kr), ImVec2(kc.x - kr, kc.y) };
        for (int i = 0; i < 6; i++) { float t = i / 5.f, rr = kr * (1 - t * 0.8f); ImVec2 q[4] = { ImVec2(kc.x, kc.y - rr), ImVec2(kc.x + rr, kc.y), ImVec2(kc.x, kc.y + rr), ImVec2(kc.x - rr, kc.y) }; dl->AddConvexPolyFilled(q, 4, uik::mix(pal::activeOuter, pal::activeInner, t)); }
        dl->AddPolyline(dm, 4, hudCol(pal::edgeBright, 1), ImDrawFlags_Closed, 2 * s);
        SpacedText(dl, 19 * s, kc, hudCol(pal::pale, 1), key, 0, 0.5f);
        ImVec2 tp2(kc.x + 23 * s + 18 * s, y0 + h * 0.5f);
        for (int i = 0; i < 3; i++) SpacedText(dl, 20 * s, ImVec2(tp2.x + (i - 1) * 1.5f * s, tp2.y), hudCol(pal::glow, 0.12f), label, 0.32f, 0);
        SpacedText(dl, 20 * s, tp2, hudCol(pal::textBright, 1), label, 0.32f, 0);
    }

bool App::QuestMarkerPos(V3& at) const {   // the quest marker's object, where it is now
        if (!quest.on || quest.marker.empty()) return false;
        for (const WorldObject& o : objects) if (o.name == quest.marker && !Gone(o)) { at = FoePos(o); return true; }
        return false;
    }
