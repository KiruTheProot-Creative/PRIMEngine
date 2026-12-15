// app_hud.cpp : part of App (app.h) - the in-game HUD after Lorey's design (2026-12-14), in the title's look and the game's font:
// health, stamina and mana top left; the round minimap top right with the current quest under it; in combat the lock-on brackets,
// the target's bars over its head and the finisher prompt. hud.h has the plain parts (stamina, the minimap's picture and points).
#include "app.h"

static ImU32 hudCol(uint32_t rgb, float a) { return IM_COL32((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, (int)(std::clamp(a, 0.f, 1.f) * 255)); }
static const uint32_t kLine = 0xD8D4CC, kPale = 0xF2EAD8;
static void hudDiamond(ImDrawList* dl, ImVec2 c, float r, ImU32 fill, ImU32 stroke = 0, float th = 1) {
    ImVec2 p[4] = { ImVec2(c.x, c.y - r), ImVec2(c.x + r, c.y), ImVec2(c.x, c.y + r), ImVec2(c.x - r, c.y) };
    if (fill >> 24) dl->AddConvexPolyFilled(p, 4, fill);
    if (stroke >> 24) dl->AddPolyline(p, 4, stroke, ImDrawFlags_Closed, th);
}

// ---------------------------------------------------------------- the minimap's picture (a few rows a frame)
uint32_t App::HudColumn(int x, int z, int& h) {
        if (!world) return 0;
        int y0 = (int)std::floor(player.feet.y) + 24, y1 = y0 - 56;
        for (int y = y0; y > y1; y--) {
            BlockId v = world->get(x, y, z); if (typeOf(v) == AIR || !reg.has(v)) continue;
            const BlockDef& d = reg.get(v); int layer = d.tex[F_PY];
            if (layer < 0 || layer >= (int)reg.textureCount()) continue;
            if ((int)hudTexAvg.size() != (int)reg.textureCount()) hudTexAvg.assign(reg.textureCount(), 0xFFFFFFFFu);
            uint32_t& c = hudTexAvg[layer];
            if (c == 0xFFFFFFFFu) {   // (a texture's average colour, worked out once)
                const TexImage& im = reg.image(layer); double r = 0, g = 0, b = 0, n = 0;
                for (size_t i = 0; i + 3 < im.rgba.size(); i += 4) if (im.rgba[i + 3] > 128) { r += im.rgba[i]; g += im.rgba[i + 1]; b += im.rgba[i + 2]; n++; }
                c = n > 0 ? (uint32_t)(r / n) | ((uint32_t)(g / n) << 8) | ((uint32_t)(b / n) << 16) | 0xFF000000u : 0;
            }
            if (!c) continue;   // (see-through all over: look further down)
            h = y; return c;
        }
        h = y1; return 0;
    }
void App::HudMinimapStep() {   // builds the next picture a few rows a frame; when done it is shown and the next one starts where he is now
        if (!world) return;
        const int N = 96, rowsAFrame = 12;
        if (hudMapBuild.size != N || hudMapRow >= N) {
            if (hudMapBuild.size == N && hudMapRow >= N) {   // (finished: up to the graphics card)
                hudMapShown = hudMapBuild;
                if (!hudMapTx) {
                    D3D11_TEXTURE2D_DESC d{}; d.Width = d.Height = N; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1;
                    d.BindFlags = D3D11_BIND_SHADER_RESOURCE; d.Usage = D3D11_USAGE_DYNAMIC; d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
                    if (FAILED(dev->CreateTexture2D(&d, nullptr, &hudMapTx)) || FAILED(dev->CreateShaderResourceView(hudMapTx.Get(), nullptr, &hudMapSRV))) { hudMapTx.Reset(); return; }
                }
                D3D11_MAPPED_SUBRESOURCE m;
                if (SUCCEEDED(ctx->Map(hudMapTx.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) { for (int y = 0; y < N; y++) std::memcpy((uint8_t*)m.pData + (size_t)y * m.RowPitch, &hudMapShown.px[(size_t)y * N], N * 4); ctx->Unmap(hudMapTx.Get(), 0); }
            }
            hudMapBuild.size = N; hudMapRow = 0; hudMapCX = (int)std::floor(player.feet.x); hudMapCZ = (int)std::floor(player.feet.z);
        }
        minimapRows(hudMapBuild, hudMapCX, hudMapCZ, hudMapRow, hudMapRow + rowsAFrame, [this](int x, int z, int& h) { return HudColumn(x, z, h); });
        hudMapRow += rowsAFrame;
    }

// ---------------------------------------------------------------- the lock-on target (the nearest training dummy in view)
void App::HudPickTarget() {
        if (!heroLocked) { heroLockId = 0; return; }
        auto posOf = [&](const WorldObject& o) { auto it = dummyRt.find(o.id); return it != dummyRt.end() && it->second.moved ? it->second.pos : o.pos; };
        if (heroLockId) {   // (kept while it is there and near)
            for (const WorldObject& o : objects) if (o.id == heroLockId && !Gone(o)) { V3 d = posOf(o) - player.feet; if (std::sqrt(d.x * d.x + d.z * d.z) < 20) return; }
            heroLockId = 0;
        }
        V3 fw{ std::sin(player.yaw), 0, std::cos(player.yaw) }; double best = 1e9;
        for (const WorldObject& o : objects) {
            if (o.kind != ObjKind::Dummy || Gone(o)) continue;
            V3 d = posOf(o) - player.feet; d.y = 0; double l = std::sqrt(d.x * d.x + d.z * d.z); if (l > 14 || l < 1e-3) continue;
            double facing = (d.x * fw.x + d.z * fw.z) / l; if (facing < 0.35) continue;   // (ahead of the camera, roughly)
            double score = l * (2 - facing); if (score < best) { best = score; heroLockId = o.id; }
        }
    }
bool App::HudTargetPos(V3& at) const {
        if (!heroLockId) return false;
        for (const WorldObject& o : objects) if (o.id == heroLockId) { auto it = dummyRt.find(o.id); at = it != dummyRt.end() && it->second.moved ? it->second.pos : o.pos; return true; }
        return false;
    }

// ---------------------------------------------------------------- stamina (spent in HeroControls, coming back here)
void App::HudStaminaStep(float dt, bool sprinting) {
        const PlayerRules& r = playRules;
        stam.max = std::max(1.f, r.maxStamina); stam.value = std::min(stam.value, stam.max);
        stam.update(dt, sprinting, heroCombat.blocking, r.costSprint, r.staminaRegen, r.staminaDelay);
        mana = std::min(mana, r.maxMana);
        // the bars' lag: what was just lost shows a moment longer, then drains away (Souls style)
        auto lag = [&](float& shown, float now, float& wait) { if (now >= shown) { shown = now; wait = 0; } else if ((wait += dt) > 0.6f) shown = std::max(now, shown - (shown - now) * std::min(1.f, dt * 5) - dt * 2); };
        lag(hudHealthLag, play.health, hudHealthWait); lag(hudStaminaLag, stam.value, hudStaminaWait);
    }

// ---------------------------------------------------------------- drawing
void App::GameHud(ImDrawList* dl) {
        const float s = rh / 1080.f, W = (float)rw, H = (float)rh; ImGuiIO& io = ImGui::GetIO();
        auto X = [&](float x) { return vx + x * s; }; auto Y = [&](float y) { return vy + y * s; };
        auto XR = [&](float fromRight) { return vx + W - fromRight * s; };
        const PlayerRules& r = playRules;
        HudMinimapStep();
        // ---- health, stamina, mana (top left)
        {
            auto bar = [&](float x, float yMid, float w, float h, float frac, float lagFrac, uint32_t fill, float frameA) {
                ImVec2 a(X(x), std::round(yMid - h * 0.5f * s)), b(X(x + w), std::round(yMid + h * 0.5f * s));
                dl->AddRectFilled(a, b, IM_COL32(8, 8, 10, 153));
                if (lagFrac > frac + 1e-3f) dl->AddRectFilled(ImVec2(a.x + (b.x - a.x) * frac, a.y), ImVec2(a.x + (b.x - a.x) * std::min(1.f, lagFrac), b.y), hudCol(0xE8E0D0, 0.55f));
                if (frac > 0) dl->AddRectFilled(a, ImVec2(a.x + (b.x - a.x) * std::clamp(frac, 0.f, 1.f), b.y), hudCol(fill, 1));
                dl->AddRect(ImVec2(a.x - 1, a.y - 1), ImVec2(b.x + 1, b.y + 1), hudCol(kLine, frameA), 0.f, std::max(1.f, s));
            };
            float hy = 62, maxH = std::max(1.f, r.maxHealth);
            hudDiamond(dl, ImVec2(X(61), Y(hy)), 5 * s, hudCol(kLine, 1));
            bar(76, Y(hy), 440, 12, play.health / maxH, hudHealthLag / maxH, 0x9E2F2B, 0.38f);
            hudDiamond(dl, ImVec2(X(531), Y(hy)), 5 * s, 0, hudCol(kLine, 1), 1.2f * s);
            char t[48]; std::snprintf(t, sizeof t, "%.0f / %.0f", std::max(0.f, play.health), r.maxHealth);
            SpacedText(dl, 19 * s, ImVec2(X(546), Y(hy)), IM_COL32(207, 208, 212, 255), t, 0.04f, 0);
            bar(76, Y(87), 330, 7, stam.value / stam.max, hudStaminaLag / stam.max, 0xBCA86E, 0.32f);
            if (r.maxMana > 0) bar(76, Y(107), 290, 7, mana / r.maxMana, mana / r.maxMana, 0x4C7BB4, 0.32f);
            float iy = 132;   // what he carries (keys, counted things), small, under the bars
            for (const std::string& k : inv.keys) { hudDiamond(dl, ImVec2(X(62), Y(iy)), 4 * s, hudCol(0xE3C27A, 1)); SpacedText(dl, 17 * s, ImVec2(X(74), Y(iy)), IM_COL32(220, 214, 200, 230), k.c_str(), 0.04f, 0); iy += 24; }
            for (auto& c : inv.counts) { std::string tt = c.first + "  x " + std::to_string(c.second); hudDiamond(dl, ImVec2(X(62), Y(iy)), 4 * s, 0, hudCol(kPale, 1), s); SpacedText(dl, 17 * s, ImVec2(X(74), Y(iy)), IM_COL32(220, 214, 200, 230), tt.c_str(), 0.04f, 0); iy += 24; }
        }
        // ---- the minimap (top right): 248 px across inside a 276 px ring, north up, the hero in the middle
        const float blocksAcross = 64;
        ImVec2 mc(XR(56 + 138), Y(44 + 138)); const float mr = 124 * s;
        {
            dl->AddCircleFilled(mc, mr, IM_COL32(0x1B, 0x22, 0x1B, 255), 64);
            if (hudMapSRV && hudMapShown.size > 0) {
                float N = (float)hudMapShown.size, half = blocksAcross * 0.5f;
                float u0 = ((float)player.feet.x - half - hudMapShown.originX) / N, v0 = ((float)player.feet.z - half - hudMapShown.originZ) / N;
                dl->AddCallback(PointSampling, nullptr);   // (blocky: each block a square)
                dl->AddImageRounded((ImTextureID)(intptr_t)hudMapSRV.Get(), ImVec2(mc.x - mr, mc.y - mr), ImVec2(mc.x + mr, mc.y + mr), ImVec2(u0, v0), ImVec2(u0 + blocksAcross / N, v0 + blocksAcross / N), IM_COL32(235, 235, 235, 255), mr);
                dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
            }
            dl->AddCircle(mc, mr, hudCol(kLine, 0.6f), 96, 1.5f * s);
            dl->AddCircle(mc, 132 * s, hudCol(kLine, 0.22f), 96, 1.f * s);
            hudDiamond(dl, ImVec2(mc.x, mc.y - 124 * s), 8 * s, IM_COL32(12, 12, 14, 255), hudCol(0xE6E2D8, 1), 1.2f * s);
            SpacedText(dl, 12 * s, ImVec2(mc.x, mc.y - 123 * s), hudCol(0xE6E2D8, 1), "N", 0, 0.5f);
            hudDiamond(dl, ImVec2(mc.x + 126 * s, mc.y), 6 * s, hudCol(kLine, 0.55f)); hudDiamond(dl, ImVec2(mc.x, mc.y + 126 * s), 6 * s, hudCol(kLine, 0.55f)); hudDiamond(dl, ImVec2(mc.x - 126 * s, mc.y), 6 * s, hudCol(kLine, 0.55f));
            // the quest marker: a glowing pale diamond (at the ring's edge when it is further away)
            V3 qp; if (quest.on && QuestMarkerPos(qp)) {
                float ox, oy; bool in; minimapPoint(player.feet.x, player.feet.z, qp.x, qp.z, blocksAcross, 248 * s, ox, oy, in);
                if (!in) { float l = std::sqrt(ox * ox + oy * oy); if (l > 1e-3f) { ox *= (mr - 8 * s) / l; oy *= (mr - 8 * s) / l; } }
                dl->AddCircleFilled(ImVec2(mc.x + ox, mc.y + oy), 11 * s, hudCol(kPale, 0.16f));
                hudDiamond(dl, ImVec2(mc.x + ox, mc.y + oy), 8 * s, hudCol(kPale, 1), IM_COL32(12, 12, 14, 255), s);
            }
            // the hero: a pale arrow pointing where he faces
            double yaw = heroAnimOn ? heroYaw : player.yaw; float sn = (float)std::sin(3.14159265 - yaw), cs = (float)std::cos(3.14159265 - yaw);
            auto rot = [&](float x, float y) { return ImVec2(mc.x + (x * cs - y * sn) * s, mc.y + (x * sn + y * cs) * s); };
            ImVec2 ar[4] = { rot(0, -12), rot(8, 10), rot(0, 5), rot(-8, 10) };
            dl->AddConvexPolyFilled(ar, 3, hudCol(0xF2EFE8, 1)); ImVec2 ar2[3] = { ar[0], ar[2], ar[3] }; dl->AddConvexPolyFilled(ar2, 3, hudCol(0xF2EFE8, 1));
            dl->AddPolyline(ar, 4, IM_COL32(12, 12, 14, 255), ImDrawFlags_Closed, 1.4f * s);
        }
        // ---- the current quest (right-aligned under the map)
        if (quest.on) {
            float right = XR(56), y = Y(338);
            const float g = 6 * s;
            float w = SpacedWidth(13 * s, "MAIN QUEST", 0.22f);
            hudDiamond(dl, ImVec2(right - w - 12 * s, y + 8 * s), 4 * s, hudCol(kPale, 1));
            SpacedText(dl, 13 * s, ImVec2(right, y + 8 * s), IM_COL32(185, 187, 194, 255), "MAIN QUEST", 0.22f, 1); y += 16 * s + g;
            SpacedText(dl, 24 * s, ImVec2(right, y + 14 * s), IM_COL32(238, 238, 241, 255), quest.name.c_str(), 0.04f, 1); y += 29 * s + g;
            dl->AddLine(ImVec2(right - 220 * s, y), ImVec2(right, y), hudCol(kLine, 0.35f), 1); y += 1 + g;
            if (!quest.objective.empty()) { SpacedText(dl, 20 * s, ImVec2(right, y + 13 * s), IM_COL32(211, 212, 216, 255), quest.objective.c_str(), 0.02f, 1); y += 26 * s + g; }
            V3 qp; if (QuestMarkerPos(qp)) {
                double d = std::sqrt((qp.x - player.feet.x) * (qp.x - player.feet.x) + (qp.z - player.feet.z) * (qp.z - player.feet.z));
                char t[64]; std::snprintf(t, sizeof t, "%.0f m to the marker", d);
                float tw = SpacedWidth(17 * s, t, 0.02f);
                hudDiamond(dl, ImVec2(right - tw - 12 * s, y + 11 * s), 4.5f * s, 0, hudCol(kPale, 1), 1.4f * s);
                SpacedText(dl, 17 * s, ImVec2(right, y + 11 * s), IM_COL32(185, 187, 194, 255), t, 0.02f, 1);
            }
        }
        // ---- combat: the lock-on brackets, the target's bars, the finisher prompt
        HudPickTarget();
        V3 tp;
        if (HudTargetPos(tp)) {
            const WorldObject* to = nullptr; for (const WorldObject& o : objects) if (o.id == heroLockId) to = &o;
            FrameRef f = to ? ModelOf(*to) : FrameRef{};
            if (to && f && heroFin.victim != to->id) {
                Box3 b = objectBounds(*to, *f); V3 off = tp - to->pos;
                float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f; bool any = false;
                for (int k = 0; k < 8; k++) { V3 c{ (k & 1) ? b.hi.x : b.lo.x, (k & 2) ? b.hi.y : b.lo.y, (k & 4) ? b.hi.z : b.lo.z }; ImVec2 p; if (Project(c + off, p)) { x0 = std::min(x0, p.x); y0 = std::min(y0, p.y); x1 = std::max(x1, p.x); y1 = std::max(y1, p.y); any = true; } }
                if (any) {
                    float pad = 10 * s; x0 -= pad; y0 -= pad; x1 += pad; y1 += pad; float arm = 16 * s, th = 2 * s; ImU32 c = hudCol(kPale, 1);
                    dl->AddLine(ImVec2(x0, y0 + arm), ImVec2(x0, y0), c, th); dl->AddLine(ImVec2(x0, y0), ImVec2(x0 + arm, y0), c, th);
                    dl->AddLine(ImVec2(x1 - arm, y0), ImVec2(x1, y0), c, th); dl->AddLine(ImVec2(x1, y0), ImVec2(x1, y0 + arm), c, th);
                    dl->AddLine(ImVec2(x0, y1 - arm), ImVec2(x0, y1), c, th); dl->AddLine(ImVec2(x0, y1), ImVec2(x0 + arm, y1), c, th);
                    dl->AddLine(ImVec2(x1 - arm, y1), ImVec2(x1, y1), c, th); dl->AddLine(ImVec2(x1, y1), ImVec2(x1, y1 - arm), c, th);
                    hudDiamond(dl, ImVec2((x0 + x1) * 0.5f, (y0 + y1) * 0.5f), 7 * s, hudCol(kPale, 0.9f));
                }
            }
        }
        for (const WorldObject& o : objects) {   // over a target's head: its health, and while stunned STUNNED and the stun bar (the locked one, or one just hit)
            if (o.kind != ObjKind::Dummy || Gone(o) || heroFin.victim == o.id) continue;
            auto it = dummyRt.find(o.id); if (it == dummyRt.end()) continue; const DummyRt& rt = it->second; FrameRef f = ModelOf(o); if (!f) continue;
            bool show = o.id == heroLockId || rt.d.sinceHit < 5 || rt.d.stunned > 0 || rt.d.down > 0; if (!show) continue;
            V3 at = rt.moved ? rt.pos : o.pos; Box3 b = objectBounds(o, *f); ImVec2 sp; if (!Project(V3{ at.x, at.y + (b.hi.y - o.pos.y) + 0.35, at.z }, sp)) continue;
            float bw = 150 * s, x0 = std::round(sp.x - bw * 0.5f), y = sp.y;
            if (rt.d.stunned > 0) SpacedText(dl, 12 * s, ImVec2(sp.x, y - 14 * s), hudCol(0xE3C27A, 1), "STUNNED", 0.26f);
            dl->AddRectFilled(ImVec2(x0, y), ImVec2(x0 + bw, y + 5 * s), IM_COL32(8, 8, 10, 153));
            dl->AddRectFilled(ImVec2(x0, y), ImVec2(x0 + bw * std::clamp(rt.d.hp / std::max(1.f, rt.d.maxHp), 0.f, 1.f), y + 5 * s), hudCol(0x9E2F2B, 1));
            dl->AddRect(ImVec2(x0 - 1, y - 1), ImVec2(x0 + bw + 1, y + 5 * s + 1), hudCol(kLine, 0.35f), 0.f, std::max(1.f, s));
            float st = rt.d.stunned > 0 ? rt.d.stunned / std::max(0.01f, rt.d.stunTime) : rt.d.stun / 100.f;
            if (st > 0.001f) { float yy = y + 5 * s + 5 * s; dl->AddRectFilled(ImVec2(x0, yy), ImVec2(x0 + bw, yy + 3 * s), IM_COL32(8, 8, 10, 153)); dl->AddRectFilled(ImVec2(x0, yy), ImVec2(x0 + bw * std::clamp(st, 0.f, 1.f), yy + 3 * s), hudCol(0xE3C27A, rt.d.stunned > 0 ? 1.f : 0.55f)); }
            if (rt.d.stunned > 0 && length(V3{ at.x - player.feet.x, 0, at.z - player.feet.z }) < 3.0 * HeroBodyScale() + 0.5) hudFinisherNow = true;
        }
        if (hudFinisherNow) {   // the finisher prompt: its key (or button) in a thin frame, FINISHER, on a dark band with lines above and below
            hudPromptNow = true;
            std::string key = padLast && pad.connected ? padButtonLabel((PadButton)std::max(0, settings.pad.of(Act::Finisher)), pad.kind) : KeyLabel(settings.keys.key[(int)Act::Finisher][0]);
            float ks = 34 * s, kw = std::max(ks, SpacedWidth(18 * s, key.c_str(), 0) + 14 * s), tw = SpacedWidth(18 * s, "FINISHER", 0.3f), w = kw + 14 * s + tw + 44 * s, h = 54 * s;
            float x0 = std::round(vx + (W - w) * 0.5f), y0 = Y(880);
            dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + w, y0 + h), IM_COL32(8, 8, 10, 140));
            dl->AddLine(ImVec2(x0, y0), ImVec2(x0 + w, y0), hudCol(kLine, 0.3f), 1); dl->AddLine(ImVec2(x0, y0 + h), ImVec2(x0 + w, y0 + h), hudCol(kLine, 0.3f), 1);
            ImVec2 k0(x0 + 22 * s, y0 + (h - ks) * 0.5f); dl->AddRect(k0, ImVec2(k0.x + kw, k0.y + ks), hudCol(kPale, 1), 0.f, 1.5f * s);
            SpacedText(dl, 18 * s, ImVec2(k0.x + kw * 0.5f, k0.y + ks * 0.5f), hudCol(kPale, 1), key.c_str(), 0, 0.5f);
            SpacedText(dl, 18 * s, ImVec2(k0.x + kw + 14 * s, y0 + h * 0.5f), IM_COL32(238, 238, 241, 255), "FINISHER", 0.3f, 0);
        }
        hudFinisherNow = false;
        (void)H; (void)io;
    }

bool App::QuestMarkerPos(V3& at) const {   // the quest marker's object, where it is now
        if (!quest.on || quest.marker.empty()) return false;
        for (const WorldObject& o : objects) if (o.name == quest.marker && !Gone(o)) { auto it = dummyRt.find(o.id); at = it != dummyRt.end() && it->second.moved ? it->second.pos : o.pos; return true; }
        return false;
    }
