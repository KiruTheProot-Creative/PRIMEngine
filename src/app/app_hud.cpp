// app_hud.cpp : part of App (app.h) - the in-game HUD in stone and iron (Lorey, 2026-12-29; positions at 1920 x 1080): the crest's medallion
// with health, stamina and mana top left; the square minimap top right with the current quest under it; in combat the lock-on corners,
// the target's bars over its head and the finisher prompt. hud.h has the plain parts (stamina, the minimap's picture and points).
#include "app.h"
#include "uikit.h"
namespace pal = uik::pal;

static ImU32 hudCol(uint32_t rgb, float a) { return IM_COL32((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, (int)(std::clamp(a, 0.f, 1.f) * 255)); }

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
        // ---- the bars, the medallion over their left ends
        const float maxH = std::max(1.f, r.maxHealth);
        UiBar(dl, ImVec2(X(120), Y(36)), ImVec2(X(564), Y(66)), "fill_health", play.health / maxH, hudHealthLag / maxH, s);
        UiBar(dl, ImVec2(X(120), Y(69)), ImVec2(X(456), Y(90)), "fill_stamina", stam.value / stam.max, 0, s);
        if (r.maxMana > 0) UiBar(dl, ImVec2(X(120), Y(93)), ImVec2(X(411), Y(114)), "fill_mana", mana / r.maxMana, 0, s);
        IronPic(dl, "node_start_0", ImVec2(X(30), Y(21)), ImVec2(X(138), Y(129))); IronPic(dl, "crest_small", ImVec2(X(27), Y(33)), ImVec2(X(141), Y(117)));
        char now[24], mx[24]; std::snprintf(now, sizeof now, "%.0f", std::max(0.f, play.health)); std::snprintf(mx, sizeof mx, "/ %.0f", r.maxHealth);
        UiHudText(dl, 24 * s, ImVec2(X(576), Y(50)), pal::textBright, now, 0, s); UiHudText(dl, 24 * s, ImVec2(X(584) + SpacedWidth(24 * s, now, 0), Y(50)), pal::textMuted, mx, 0, s);
        if (wheelAmt > 0.01f && wheelSel >= 0) if (const SpellDef* sd = spellBook.find(spellsKnown.wheel[wheelSel])) UiHudText(dl, 22 * s, ImVec2(X(424), Y(103)), mana >= sd->cost ? 0x9CC4EA : pal::worse, ("-" + std::to_string(sd->cost)).c_str(), 0, s, false, wheelAmt);   // (what the spell under the pointer would cost)
        float iy = 154;   // what he carries (keys, counted things), small, under the medallion
        auto line = [&](const std::string& t) { IronMark(dl, "mark_quest", ImVec2(X(60), Y(iy)), s); UiHudText(dl, 21 * s, ImVec2(X(90), Y(iy)), pal::text, t.c_str(), 0, s); iy += 33; };
        for (const std::string& k : inv.keys) line(k); for (auto& c : inv.counts) line(c.first + "  x " + std::to_string(c.second));
    }
// the minimap (top right): a square of map in a thin iron frame, north up, its key on the top edge
void App::HudMinimap(ImDrawList* dl) {
        HUD_FRAME const float across = 64, in = 246;   // (blocks; the map's side inside the frame)
        const ImVec2 a(XR(309), Y(33)), b(a.x + 264 * s, a.y + 264 * s), A(a.x + 9 * s, a.y + 9 * s), B(A.x + in * s, A.y + in * s), mc((A.x + B.x) * 0.5f, (A.y + B.y) * 0.5f);
        dl->AddRectFilled(a, b, IM_COL32(0x1A, 0x1A, 0x1A, 255));
        if (hudMapSRV && hudMapShown.size > 0) {
            const float N = (float)hudMapShown.size, half = across * 0.5f, u0 = ((float)player.feet.x - half - hudMapShown.originX) / N, v0 = ((float)player.feet.z - half - hudMapShown.originZ) / N;
            dl->AddCallback(PointSampling, nullptr);   // (blocky: each block a square)
            dl->AddImage((ImTextureID)(intptr_t)hudMapSRV.Get(), A, B, ImVec2(u0, v0), ImVec2(u0 + across / N, v0 + across / N), IM_COL32(208, 200, 186, 255));   // (a little darker)
            dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
        }
        { const float e = 30 * s; const ImU32 d = IM_COL32(6, 6, 6, 190), z = IM_COL32(6, 6, 6, 0); dl->AddRectFilledMultiColor(A, ImVec2(B.x, A.y + e), d, d, z, z); dl->AddRectFilledMultiColor(ImVec2(A.x, B.y - e), B, z, z, d, d); dl->AddRectFilledMultiColor(A, ImVec2(A.x + e, B.y), d, z, z, d); dl->AddRectFilledMultiColor(ImVec2(B.x - e, A.y), B, z, d, d, z); }   // (the map's darkened rim)
        auto at = [&](double x, double z) { const float k = in * s / across, r = (in * 0.5f - 15) * s; return ImVec2(mc.x + std::clamp((float)(x - player.feet.x) * k, -r, r), mc.y + std::clamp((float)(z - player.feet.z) * k, -r, r)); };   // (further away: at the edge)
        V3 qp; if (quest.on && QuestMarkerPos(qp)) IronMark(dl, "mark_quest", at(qp.x, qp.z), s);
        if (ownMarkerOn && ownMarkerWorld == CurrentWorld()) { const ImVec2 p = at(ownMarker.x, ownMarker.y); UiDiamond(dl, p, 12 * s, hudCol(0x0B0B0C, 1)); UiDiamond(dl, p, 9 * s, hudCol(0xE6E6E6, 1)); UiDiamond(dl, p, 6 * s, hudCol(0x7A1F12, 1)); }   // his own marker (set on the map)
        const double yaw = heroAnimOn ? heroYaw : player.yaw; IronTurned(dl, "mark_you", mc, s, (float)(3.14159265358979 - yaw));   // him: the arrow points where he faces
        IronBox(dl, "frame_thin", a, b, s);
        const float kw = UiKeyWidth("N", s); UiKeyCap(dl, ImVec2(std::round(mc.x - kw * 0.5f), Y(34.5f)), "N", s);
    }
// the current quest (right-aligned under the map): plain text with a hard shadow, no box (and no distance: his wish)
void App::HudQuest(ImDrawList* dl) {
        HUD_FRAME if (!quest.on) return;
        const QuestDef* d = questBook.find(questLog.tracked); const float right = XR(45), wide = 420 * s; float y = 331;
        UiHudText(dl, 22 * s, ImVec2(right, Y(y)), 0xC4BDAE, d && !d->main ? "Side quest" : "Main quest", 1, s, true); y += 32;
        { float size = 32 * s; const float w = UiCapsWidth(size, quest.name.c_str()); if (w > wide * 1.3f) size *= wide * 1.3f / w; UiHudText(dl, size, ImVec2(right, Y(y)), pal::textBright, quest.name.c_str(), 1, s, true); y += 38; }
        if (!quest.objective.empty()) for (const std::string& l : UiWrap(quest.objective, 25 * s, wide)) { UiHudText(dl, 25 * s, ImVec2(right, Y(y)), pal::text, l.c_str(), 1, s); y += 32; }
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
            if (!signId) HudFinisherPrompt(dl, key.c_str(), what);
        } else if (playMode && !talk.on && !heroResting && player.onGround && HeroDoorInReach() >= 0) {   // a door in front of him: Use opens it
            hudPromptNow = true;
            std::string key = padLast && pad.connected ? padButtonLabel((PadButton)std::max(0, settings.pad.of(Act::Use)), pad.kind) : KeyLabel(settings.keys.key[(int)Act::Use][0]);
            HudFinisherPrompt(dl, key.c_str(), "Open");
        } else if (playMode && !talk.on && NpcTalkInReach() >= 0) {   // someone to talk to in front of him: Use talks
            hudPromptNow = true;
            std::string key = padLast && pad.connected ? padButtonLabel((PadButton)std::max(0, settings.pad.of(Act::Use)), pad.kind) : KeyLabel(settings.keys.key[(int)Act::Use][0]);
            HudFinisherPrompt(dl, key.c_str(), "Talk");
        } else if (playMode && !talk.on && heroResting && heroRestHealed && heroRestT > 1 && !shrineTo.empty() && !shrineOpen && !zoneRun.stage) {   // kneeling: Use for the other shrines
            hudPromptNow = true;
            std::string key = padLast && pad.connected ? padButtonLabel((PadButton)std::max(0, settings.pad.of(Act::Use)), pad.kind) : KeyLabel(settings.keys.key[(int)Act::Use][0]);
            HudFinisherPrompt(dl, key.c_str(), "Travel");
        } else if (playMode && !talk.on && !heroResting && player.onGround && !heroLedge && HeroNearCheckpoint()) {   // by a shrine: Use to kneel and rest
            hudPromptNow = true;
            std::string key = padLast && pad.connected ? padButtonLabel((PadButton)std::max(0, settings.pad.of(Act::Use)), pad.kind) : KeyLabel(settings.keys.key[(int)Act::Use][0]);
            HudFinisherPrompt(dl, key.c_str(), "Rest");
        } else if (playMode && !talk.on && !heroResting && !heroLedge && heroClimbDown) {   // at an edge with a ladder or a climbable wall below: Use climbs down
            hudPromptNow = true;
            std::string key = padLast && pad.connected ? padButtonLabel((PadButton)std::max(0, settings.pad.of(Act::Use)), pad.kind) : KeyLabel(settings.keys.key[(int)Act::Use][0]);
            HudFinisherPrompt(dl, key.c_str(), "Climb down");
        }
        hudFinisherNow = false; SignDraw(dl); HudFound(dl);
    }

// the lock-on: one iron corner, turned four ways
void App::HudLockOn(ImDrawList* dl, float x0, float y0, float x1, float y1) {
        HUD_FRAME const float c = 16 * bigPixel(s), pad = 12 * s; x0 -= pad; y0 -= pad; x1 += pad; y1 += pad;
        if (x1 - x0 < c * 2.4f) { const float m = (x0 + x1) * 0.5f; x0 = m - c * 1.2f; x1 = m + c * 1.2f; } if (y1 - y0 < c * 2.4f) { const float m = (y0 + y1) * 0.5f; y0 = m - c * 1.2f; y1 = m + c * 1.2f; }   // (far away: the corners stay apart)
        IronPic(dl, "lock_corner", ImVec2(x0, y0), ImVec2(x0 + c, y0 + c)); IronPic(dl, "lock_corner", ImVec2(x1 - c, y0), ImVec2(x1, y0 + c), IM_COL32_WHITE, true);
        IronPic(dl, "lock_corner", ImVec2(x0, y1 - c), ImVec2(x0 + c, y1), IM_COL32_WHITE, false, true); IronPic(dl, "lock_corner", ImVec2(x1 - c, y1 - c), ImVec2(x1, y1), IM_COL32_WHITE, true, true);
    }
// a target's bars over its head (sp: above its head): health in iron, a thin pale stagger bar under it; "Stunned" while it can be finished
void App::HudTargetBar(ImDrawList* dl, ImVec2 sp, float hp, float st, bool stunned) {
        HUD_FRAME const float px = bigPixel(s), x0 = std::round(sp.x - 99 * s), y = std::round(sp.y - 12 * s);
        if (stunned) UiHudText(dl, 24 * s, ImVec2(sp.x, y - 18 * s), pal::textBright, "Stunned", 0.5f, s, true);
        UiBar(dl, ImVec2(x0, y), ImVec2(x0 + 198 * s, y + 21 * s), "fill_health", hp, 0, s);
        if (st > 0.001f) UiThinBar(dl, ImVec2(x0 + 3 * px, y + 8 * px), 60 * px, st, px, stunned ? 0xFFFFFF : pal::text);
    }
void App::UiThinBar(ImDrawList* dl, ImVec2 a, float w, float v, float px, uint32_t rgb, float alpha) {   // a pale strip in a black rim, three big pixels high
        dl->AddRectFilled(a, ImVec2(a.x + w, a.y + 3 * px), hudCol(0x0B0B0C, alpha)); dl->AddRectFilled(ImVec2(a.x + px, a.y + px), ImVec2(a.x + px + std::round((w - 2 * px) * std::clamp(v, 0.f, 1.f) / px) * px, a.y + 2 * px), hudCol(rgb, alpha));
    }
// a prompt: an iron button with its key and what it does
void App::HudFinisherPrompt(ImDrawList* dl, const char* key, const char* label) {
        HUD_FRAME const float kw = UiKeyWidth(key, s), tw = UiCapsWidth(31 * s, label), all = kw + 18 * s + tw, w = std::max(294 * s, all + 84 * s); const ImVec2 a(std::round(vx + (W - w) * 0.5f), Y(870)), b(a.x + w, a.y + 66 * s);
        IronBox(dl, "button_on", a, b, s); const float x = a.x + (w - all) * 0.5f, cy = a.y + 30.5f * s; UiKeyCap(dl, ImVec2(std::round(x), cy), key, s); UiCaps(dl, 31 * s, ImVec2(x + kw + 18 * s, cy), hudCol(0xFFFFFF, 1), label, 0);
    }

bool App::QuestMarkerPos(V3& at) const {   // the quest marker's object, where it is now
        if (!quest.on || quest.marker.empty()) return false;
        for (const WorldObject& o : objects) if (o.name == quest.marker && !Gone(o)) { at = FoePos(o); return true; }
        return false;
    }
