// app_shrine.cpp : part of App (app.h) - resting at a shrine: a burst of light in the shrine's own colour, "Shrine discovered" the first time,
// and the way from one shrine he has found to another (Use while he kneels: a list; black, the loading screen, and he stands at the other one).
#include "app.h"
#include "uikit.h"
using namespace uik;

static std::string shrineTitle(const std::string& n) { return n.empty() || n[0] == '_' ? "Shrine" : n; }

bool App::ShrineFound(uint32_t id) const { for (const auto& s : shrines) if (s.id == id && s.world == CurrentWorld()) return true; return false; }

void App::ShrineBurst(V3 at, uint32_t color) {   // the flash (a light that dies away, ShrineLight), sparks every way, then motes that rise slowly
        shrineGlowT = 0; shrineGlowAt = at; shrineGlowColor = color;
        ParticleSettings f; f.burst = 1; f.life = 0.55f; f.lifeVar = 0; f.speed = f.speedVar = 0; f.size0 = 0.8f; f.size1 = 5.5f; f.color0 = 0xFFFFFF; f.alpha0 = 0.8f; f.glow = 2.5f; f.shape = PShape::Flare; SpawnFx(f, at, V3{ 0, 1, 0 }, color);
        ParticleSettings s; s.burst = 130; s.life = 1.1f; s.lifeVar = 0.5f; s.spread = 180; s.speed = 6; s.speedVar = 3; s.drag = 3.2f; s.gravity = 0.6f; s.size0 = 0.09f; s.size1 = 0.02f; s.color0 = 0xFFFFFF; s.glow = 4; s.shape = PShape::Dot; SpawnFx(s, at, V3{ 0, 1, 0 }, color);
        ParticleSettings m; m.burst = 70; m.life = 3; m.lifeVar = 1; m.spread = 20; m.speed = 0.7f; m.speedVar = 0.5f; m.drag = 0.1f; m.size0 = 0.07f; m.size1 = 0.03f; m.color0 = color; m.glow = 3; m.area = PArea::Sphere; m.areaSize = { 1.5, 0.8, 1.5 }; m.wobble = 0.15f; m.shape = PShape::Dot; SpawnFx(m, at, V3{ 0, 1, 0 }, color);
    }
float App::ShrineLight() const {   // how bright the flash is now: up in a tenth of a second, gone after two and a half
        if (shrineGlowT < 0 || shrineGlowT > 2.5f) return 0; const float up = std::min(1.f, shrineGlowT / 0.1f), down = 1 - shrineGlowT / 2.5f; return up * down * down;
    }

void App::ShrineRested(const WorldObject& o) {   // he rested here: found, if it is new; its light
        FrameRef f = ModelOf(o); V3 mid = o.pos + V3{ 0, 0.7, 0 }; if (f) { Box3 b = objectBounds(o, *f); mid = (b.lo + b.hi) * 0.5; }
        const bool fresh = !ShrineFound(o.id); SaveGame::Shrine s; s.id = o.id; s.world = CurrentWorld(); s.region = RegionName(); s.name = shrineTitle(o.name); s.off = player.feet - o.pos; s.yaw = heroYaw;   // (where he knelt: there he fits, there he stands when he comes back)
        shrines.erase(std::remove_if(shrines.begin(), shrines.end(), [&](const SaveGame::Shrine& q) { return q.id == s.id && q.world == s.world; }), shrines.end()); shrines.push_back(s);
        ShrineBurst(mid, o.lit ? o.light.color : 0xFFDFA0);
        shrineSay = fresh ? "SHRINE DISCOVERED" : "RESTED"; shrineSayName = s.name; shrineSayT = fresh ? 4.5f : 2.6f; shrineSayAll = shrineSayT;
        const auto snd = fresh && !playerSounds.shrineFound.empty() ? &PlayerSounds::shrineFound : &PlayerSounds::shrineRest; GameSnd((playerSounds.*snd).empty() ? &PlayerSounds::pickHealth : snd, SND_WORLD);
        shrineHere = o.id; ShrineList();
    }
void App::ShrineList() {   // the others he can go to: this map's first (the nearest at the top), then the other maps'
        shrineTo.clear(); std::string world_; for (int pass = 0; pass < 2; pass++) for (const auto& s : shrines) {
            const bool here = s.world == CurrentWorld(); if (here != (pass == 0) || (here && s.id == shrineHere)) continue;
            if (!here && std::find(worldList.begin(), worldList.end(), s.world) == worldList.end()) continue;   // (that map is gone)
            for (const WorldObject& o : ZoneObjectsOf(s.world)) if (o.id == s.id && o.kind == ObjKind::Checkpoint && !(here && Gone(o))) {   // (still there, wherever it stands now)
                ShrineWay w; w.s = s; w.s.name = shrineTitle(o.name); w.far_ = here ? std::hypot(o.pos.x - player.feet.x, o.pos.z - player.feet.z) : -1; shrineTo.push_back(w); break; }
        }
        std::stable_sort(shrineTo.begin(), shrineTo.end(), [](const ShrineWay& a, const ShrineWay& b) { return (a.far_ >= 0) != (b.far_ >= 0) ? a.far_ >= 0 : a.far_ >= 0 ? a.far_ < b.far_ : a.s.world < b.s.world; });
    }

void App::ShrineOpen() { if (shrineTo.empty() || shrineOpen || menuOn) return; shrineOpen = true; shrineSel = 0; shrineScroll = 0; shrineFade = 0; shrineSayT = 0; paused = true; Capture(false); GameSnd(&PlayerSounds::menuOpen); }
void App::ShrineClose() { if (!shrineOpen) return; shrineOpen = false; paused = false; Capture(true); GameSnd(&PlayerSounds::menuClose); }
void App::ShrineGo(int i) {
        if (i < 0 || i >= (int)shrineTo.size()) return; const SaveGame::Shrine s = shrineTo[i].s;
        UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick); shrineOpen = false; paused = false; Capture(true);
        zoneRun = ZoneRun{}; zoneRun.stage = ZoneRun::In; zoneRun.shrine = s.id; zoneRun.world = s.world == CurrentWorld() ? std::string() : s.world; zoneRun.fromWorld = CurrentWorld();
        zoneEye = heroCamSet ? heroCamEye : camPos; ShrineBurst(player.feet + V3{ 0, playRules.height * 0.5, 0 }, shrineGlowColor);
    }
bool App::ShrineArrive(V3& to, double& yaw) {   // (from TravelTo, all black) beside the shrine, on his feet
        const uint32_t id = zoneRun.shrine; zoneRun.walk = false; heroResting = false; heroSt = HeroState{}; if (zoneRun.world.empty()) BeginLoading();
        for (const auto& s : shrines) if (s.id == id && s.world == CurrentWorld()) for (const WorldObject& o : objects) if (o.id == id) {
            to = o.pos + s.off; yaw = s.yaw; shrineBurstAt = to + V3{ 0, playRules.height * 0.5, 0 }; shrineArriving = true; shrineGlowColor = o.lit ? o.light.color : 0xFFDFA0; return true; }
        return false;
    }
void App::ShrineStep(double dt) {   // (each frame in play)
        if (shrineGlowT >= 0) { shrineGlowT += (float)dt; if (shrineGlowT > 2.5f) shrineGlowT = -1; }
        shrineSayT = std::max(0.f, shrineSayT - (float)dt);
        if (shrineArriving && zoneRun.stage != ZoneRun::Away && zoneRun.stage != ZoneRun::In) { shrineArriving = false; ShrineBurst(shrineBurstAt, shrineGlowColor); }   // (the picture comes back in its light)
    }

bool App::ShrineKey(WPARAM k, bool repeat) {   // the list has the keys (true: taken)
        if (!shrineOpen) return false;
        if (k == VK_F5 || k == VK_F8) { if (!gameOnly) ShrineClose(); return false; }
        const int n = (int)shrineTo.size();
        if (k == VK_ESCAPE) { if (!repeat) ShrineClose(); }
        else if (k == VK_UP || k == 'W' || k == VK_DOWN || k == 'S') { const int d = k == VK_UP || k == 'W' ? -1 : 1; shrineSel = repeat ? std::clamp(shrineSel + d, 0, n - 1) : (shrineSel + d + n) % n; shrineFollow = true; UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); }
        else if (!repeat && (k == VK_RETURN || k == VK_SPACE || settings.keys.uses(Act::Use, (int)k))) ShrineGo(shrineSel);
        return true;
    }

void App::ShrineFrame(ImDrawList* dl, float dt) {   // the list
        if (!playMode) shrineOpen = false; if (!shrineOpen) return;
        shrineFade = std::min(1.f, shrineFade + dt * 6); const ImGuiIO& io = ImGui::GetIO(); MenuSpace m; m.s = std::min(rh / 1080.f, rw / 1920.f); m.ox = vx + (rw - 1920 * m.s) * 0.5f; m.oy = vy + (rh - 1080 * m.s) * 0.5f; const float s = m.s;
        const int n = (int)shrineTo.size(), shown = std::min(n, 8); const float x0 = 560, w = 800, rowH = 64, h = 190 + shown * rowH + 70, y0 = 540 - h * 0.5f, top = y0 + 130;
        dl->AddRectFilled(ImVec2(vx, vy), ImVec2(vx + rw, vy + rh), IM_COL32(3, 3, 5, (int)(120 * shrineFade))); UiPanel(dl, m.P(x0, y0), m.P(x0 + w, y0 + h), s);
        SpacedText(dl, 36 * s, m.P(960, y0 + 52), col(pal::textBright), "TRAVEL", 0.2f); SpacedText(dl, 19 * s, m.P(960, y0 + 92), col(pal::textMuted), "To a shrine you have found", 0.03f);
        const ImVec2 mouse = m.Inv(io.MousePos); const bool moved = io.MouseDelta.x != 0 || io.MouseDelta.y != 0, click = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
        if (io.MouseWheel != 0) { shrineScroll -= (int)std::lround(io.MouseWheel); shrineFollow = false; } else if (shrineFollow) { shrineScroll = std::clamp(shrineScroll, shrineSel - shown + 1, shrineSel); shrineFollow = false; }
        shrineScroll = std::clamp(shrineScroll, 0, std::max(0, n - shown));
        for (int r = 0; r < shown; r++) {
            const int i = r + shrineScroll; const ShrineWay& q = shrineTo[i]; const float y = top + r * rowH; const bool over = inRectM(mouse, x0 + 30, y, w - 60, rowH - 8);
            if (over && (moved || io.MouseWheel != 0) && shrineSel != i) { shrineSel = i; UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); }
            const bool on = shrineSel == i; dl->AddRectFilled(m.P(x0 + 30, y), m.P(x0 + w - 30, y + rowH - 8), on ? col(pal::activeInner, 0.95f) : col(pal::plateBack, 0.85f)); dl->AddRect(m.P(x0 + 30, y), m.P(x0 + w - 30, y + rowH - 8), on ? col(0xE3A65A) : col(pal::metalDark, 0.6f), 0.f, 0, (on ? 2.f : 1.f) * s);
            dl->AddCircleFilled(m.P(x0 + 58, y + 28), (on ? 7.f : 5.f) * s, col(0xE3A65A, on ? 1.f : 0.6f)); SpacedText(dl, 24 * s, m.P(x0 + 84, y + 28), col(on ? pal::textBright : pal::text), q.s.name.c_str(), 0.02f, 0);
            const std::string side = q.far_ >= 0 ? std::to_string((int)std::lround(q.far_)) + " m" : q.s.region; SpacedText(dl, 19 * s, m.P(x0 + w - 50, y + 28), col(pal::textMuted), side.c_str(), 0.02f, 1);
            if (over && click) { ShrineGo(i); return; }
        }
        if (n > shown) { const float th = shown * rowH - 8, a = (float)shrineScroll / n, b = (float)(shrineScroll + shown) / n; dl->AddRectFilled(m.P(x0 + w - 18, top), m.P(x0 + w - 14, top + th), col(pal::metalDark, 0.4f)); dl->AddRectFilled(m.P(x0 + w - 18, top + th * a), m.P(x0 + w - 14, top + th * b), col(pal::metalHi)); }
        const float ky = y0 + h - 44; float x = 700; const std::string use = padLast && pad.connected ? padButtonLabel(PadButton::South, pad.kind) : KeyLabel(settings.keys.key[(int)Act::Use][0]), back = padLast && pad.connected ? padButtonLabel(PadButton::East, pad.kind) : std::string("ESC");
        UiKeyCap(dl, m.P(x, ky), use.c_str(), s); SpacedText(dl, 19 * s, m.P(x + 70, ky), col(pal::text), "Travel", 0.02f, 0); x = 1040; UiKeyCap(dl, m.P(x, ky), back.c_str(), s); SpacedText(dl, 19 * s, m.P(x + 80, ky), col(pal::text), "Stay here", 0.02f, 0);
    }
void App::ShrineSays(ImDrawList* dl) {   // "SHRINE DISCOVERED", its name, a thin line that opens
        if (shrineSayT <= 0 || !playMode) return; const float s = rh / 1080.f, age = shrineSayAll - shrineSayT, a = std::min({ 1.f, age / 0.5f, shrineSayT / 0.8f }); const bool big = shrineSay != "RESTED";
        const ImVec2 c(vx + rw * 0.5f, vy + rh * 0.27f); const float open = 1 - std::pow(1 - std::min(1.f, age / 0.9f), 3.f), w = (big ? 330 : 170) * s * open, size = (big ? 50 : 36) * s;
        auto text = [&](float sz, ImVec2 p, uint32_t cc, const char* t, float tr) { SpacedText(dl, sz, ImVec2(p.x + 2 * s, p.y + 2 * s), IM_COL32(0, 0, 0, (int)(190 * a)), t, tr); SpacedText(dl, sz, p, col(cc, a), t, tr); };
        text(size, c, 0xF3DDB0, shrineSay.c_str(), 0.16f); const float y = c.y + size * 0.85f; const ImU32 on = col(0xE3A65A, a * 0.9f), off = col(0xE3A65A, 0);
        dl->AddRectFilledMultiColor(ImVec2(c.x - w, y), ImVec2(c.x, y + 2 * s), off, on, on, off); dl->AddRectFilledMultiColor(ImVec2(c.x, y), ImVec2(c.x + w, y + 2 * s), on, off, off, on);
        if (big) text(28 * s, ImVec2(c.x, y + 30 * s), pal::textBright, shrineSayName.c_str(), 0.04f);
    }
