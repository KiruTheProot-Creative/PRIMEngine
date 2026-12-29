// app_titleworld.cpp : part of App (app.h) - a living world behind the title (titleworld.h has its times and curves). A map of the project is
// opened while the notes and the splash show; the camera is its spawn point; the hero's model standing there is hidden and the keeper sits
// in its place, dressed, before the nearest lantern. Nothing of it is ever saved, and the map that was open comes back afterwards.
#include "app.h"
#include "uikit.h"
#include "../game/titleworld.h"
using namespace uik;

void App::TitleWorldOpen() {
        const std::string name = TitleWorldName(); if (name.empty()) { titleWorldWant = false; return; }
        SlowTimer slow{ this, "opening the world behind the title" };
        titleBack = CurrentWorld(); titleBackCam = player; titleBackHour = settings.timeOfDay; titleBackPlain = plainView;
        if (name != titleBack) { OpenWorld(name); if (!titleBack.empty()) { game.lastWorld = titleBack; game.save(gamePath); } }   // (closing the open one saves it; the project still opens where he was)
        else if (shotDir.empty()) SaveWorld();
        if (!world) { titleWorldWant = false; return; }
        titleWorldOn = true; plainView = true; toastT = 0; paused = false; toolMode = false; titleReady = 0; titleBlack = 1; titleKeeperOk = false; titleSitT = 0; titleLampId = 0;
        if (info.hasSpawn) { const Player was = player; player.feet = info.spawn; player.yaw = info.spawnYaw; player.pitch = length(was.feet - info.spawn) < 0.05 ? was.pitch : 0; }   // (set from where he stood: his look up or down too)
        player.vel = { 0, 0, 0 }; player.flying = true; player.crouched = false;
        // the stand-in, and the light before him
        const WorldObject* at = nullptr; evHidden.clear();
        for (const WorldObject& o : objects) { if (!at && o.kind != ObjKind::Enemy && titleStandIn(o.model, game.player.bodyModel)) { at = &o; evHidden.insert(o.id); } if (o.kind == ObjKind::Enemy || o.kind == ObjKind::Dummy || o.kind == ObjKind::Spot) evHidden.insert(o.id); }
        const V3 near0 = at ? at->pos : player.feet + player.forward() * 3.0; double best = at ? 6 : 16;
        for (const WorldObject& o : objects) {
            if (evHidden.count(o.id) || isZoneKind(o.kind) || o.kind == ObjKind::Ambient) continue;
            const bool gives = o.kind == ObjKind::Light || o.lit || (!o.model.empty() && o.model[0] != '@' && (materials.of(ModelMatKey(o.model)).givesLight || ModelEmitOf(o.model).on));
            if (const double d = length(o.pos - near0); gives && d < best) { best = d; titleLampId = o.id; }
        }
        // the keeper: the newest journey's own (his face, his clothes), else the usual one in traveller's clothes
        FlowReadSlots(); const SaveGame* sv = nullptr; for (const SaveGame& g : flowSaves) if (g.used && (!sv || g.savedAt > sv->savedAt)) sv = &g;
        keeper = KeeperLook{}; bag = Bag{}; titleSaveLine.clear();
        if (sv) {
            keeper.parse(sv->look); if (!sv->bag.empty()) bag.parse(sv->bag);
            std::string p = playedText(sv->played); if (const size_t c = p.rfind(" played"); c != std::string::npos) p.erase(c);
            std::string where = sv->region; if (where.rfind("The ", 0) == 0) where[0] = 't';
            titleSaveLine = sv->hero + (where.empty() ? "" : ", in " + where) + ", " + p;
        }
        const EquipSlot worn[4] = { EquipSlot::Chest, EquipSlot::Hands, EquipSlot::Legs, EquipSlot::Feet };
        for (int talent = -1; talent < 3; talent++) { Bag b; b.startWith(items, talent); for (EquipSlot e : worn) if (bag.eq[e].empty() && !b.eq[e].empty()) bag.eq[e] = b.eq[e]; }
        for (EquipSlot e : worn) if (const ItemDef* has = items.find(bag.eq[e]); !has || has->skin.empty())   // (nothing with a picture there: the first thing that has one)
            for (const ItemDef& d : items.defs) if (!d.skin.empty() && itemKindWorn(d.kind)) { Bag b; if (b.slotFor(d) == e) { bag.eq[e] = d.id; break; } }
        heroSkinCheckAt = -1e9;
        titleBody.clear(); auto sits = [&](const std::string& m) { auto it = meshModels.find(m); return it != meshModels.end() && it->second.findClip("title_sit") >= 0; };
        if (at) {
            const std::string& own = game.player.bodyModel;
            if (sits(own)) titleBody = own; else for (const auto& kv : meshModels) if (titleStandIn(kv.first, own) && sits(kv.first) && kv.first > titleBody) titleBody = kv.first;
            if (titleBody.empty()) titleBody = meshModels.count(own) ? own : at->model;
            titleKeeperAt = WorldObject{}; titleKeeperAt.model = titleBody; titleKeeperAt.kind = ObjKind::Prop; titleKeeperAt.pos = at->pos; titleKeeperAt.yaw = at->yaw; titleKeeperAt.scale = HeroBodyScale();
        }
        LogI("The title's world: " + name + (at ? sits(titleBody) ? ", the keeper sits there (" + titleBody + ")" : ", the keeper stands there (" + titleBody + " has no title_sit)" : ", nobody there (no model of the hero in it)") + (titleLampId ? ", with a light before him" : ", no light near him"));
        RebuildSolids(); BeginLoading();
    }

void App::TitleWorldClose() {   // the map that was open, as it was
        if (!titleWorldOn) return;
        evHidden.clear(); titleKeeperOk = false; loadingOn = false; keeper = KeeperLook{}; bag = Bag{};
        if (!titleBack.empty() && titleBack != CurrentWorld()) OpenWorld(titleBack);   // (still the title's: its own map isn't saved on the way out)
        player = titleBackCam; settings.timeOfDay = titleBackHour; toastT = 0;
        titleWorldOn = false; plainView = titleBackPlain; RebuildSolids();
    }

void App::TitleKeeperPose() {
        if (titleKeeperAt.model.empty() || titleBody.empty()) return; auto mi = meshModels.find(titleBody); if (mi == meshModels.end() || mi->second.raw.empty()) return;
        const MeshModel& m = mi->second; int c = m.findClip("title_sit"); if (c < 0) c = m.findClip("idle");
        const float len = c >= 0 ? std::max(0.05f, m.clips[c].length) : 1; const std::vector<double> pose = m.pose(c, std::fmod(titleSitT, len));
        std::vector<char> ikOn(m.ik.size(), 0);   // (as in play: a chain bends its limb when the clip moves its target)
        for (size_t q = 0; q < m.ik.size(); q++) { const int tg = m.ik[q].target; if (tg >= 0 && (size_t)tg * 9 + 2 < pose.size()) ikOn[q] = std::fabs(pose[tg * 9]) + std::fabs(pose[tg * 9 + 1]) + std::fabs(pose[tg * 9 + 2]) > 1e-4; }
        HeroSkinStep(); UploadMeshVerts(titleKeeperGpu, m, m.posedFrom(pose, &ikOn), HeroLook(m)); titleKeeperGpu.mesh = true; titleKeeperGpu.tex = heroSkinSRV ? heroSkinSRV : GpuModel(titleBody).tex; titleKeeperOk = true;
    }

void App::TitleWorldStep(float dt) {   // each frame (also behind the notes, while it loads)
        if (!titleWorldOn) return;
        const TitleNight& n = game.titleNight; const float t = openStep >= 0 ? 0.f : titleS.t;
        titleReady = loadingOn ? 0 : titleReady + dt; titleSitT += dt;
        const float want = titleNight(t, titleReady, n); titleBlack = want > titleBlack ? want : std::max(want, titleBlack - dt / 0.7f);   // (skipped: it still fades)
        titleLampK = loadingOn ? 1.f : titleLamp(t, n); titleSkyK = titleSky(t, n);   // (loading: lit, so its shadows are ready)
        const float dark = optOn || flow != TitleStep::None ? 1.f : 0.f; titleDark += (dark - titleDark) * std::min(1.f, dt * 5);
        if (!info.keepClock) settings.timeOfDay = info.startHour;   // (the title's hour stays)
        TitleKeeperPose();
    }

void App::TitleWorldUnder(ImDrawList* dl) {   // over the world, under the words: sparks off the lantern, the eyes, darker behind the other screens
        if (!titleWorldOn || titleBlack > 0.999f) return; const float s = titleArt.scale, t = titleS.t;
        if (titleLampId) for (const WorldObject& o : objects) if (o.id == titleLampId) {
            ImVec2 p; FrameRef f = ModelOf(o); V3 top = o.pos; if (f) { const Box3 b = objectBounds(o, *f); top = { (b.lo.x + b.hi.x) * 0.5, b.hi.y, (b.lo.z + b.hi.z) * 0.5 }; }
            if (!Project(top, p)) break; const float k = std::min(1.f, titleLampK) * std::clamp((t - game.titleNight.lantern - 0.4f) / 2.f, 0.f, 1.f); if (k <= 0) break;
            ImVec2 kh[2], kb[2]; bool body = false;   // (the keeper before the lantern hides the sparks behind him: his head and his body, as boxes on the screen)
            if (auto mi = meshModels.find(titleBody); titleKeeperOk && mi != meshModels.end() && length(titleKeeperAt.pos - player.eye()) < length(o.pos - player.eye())) {
                const double tall = (mi->second.findClip("title_sit") >= 0 ? 0.68 : 1.0) * mi->second.sy * titleKeeperAt.scale, wide = mi->second.sx * titleKeeperAt.scale; ImVec2 lo, neck, hi;
                if (Project(titleKeeperAt.pos, lo) && Project(titleKeeperAt.pos + V3{ 0, tall * 0.66, 0 }, neck) && Project(titleKeeperAt.pos + V3{ 0, tall, 0 }, hi)) {
                    const float px = (lo.y - hi.y) / (float)tall, w1 = px * (float)wide * 0.30f, w2 = px * (float)wide * 0.46f; body = true; kh[0] = ImVec2(hi.x - w1, hi.y); kh[1] = ImVec2(hi.x + w1, neck.y); kb[0] = ImVec2(neck.x - w2, neck.y); kb[1] = ImVec2(lo.x + w2, lo.y);
                }
            }
            auto hidden = [&](float x, float y) { auto in = [&](const ImVec2* b) { return x > b[0].x && x < b[1].x && y > b[0].y && y < b[1].y; }; return body && (in(kh) || in(kb)); };
            for (int i = 0; i < 26; i++) {   // (each rises, sways and goes out, then starts again elsewhere)
                const float life = 3.2f + 0.13f * (i * 7 % 23), age = std::fmod(t + i * 1.37f, life) / life, h = (190 + 5.f * (i * 11 % 27)) * s; const int r = (int)((t + i * 1.37f) / life) * 31 + i * 17;
                const float x = p.x + ((r % 89) / 88.f - 0.5f) * 110 * s + std::sin(t * 0.9f + i * 2.1f) * 12 * s, y = p.y + 30 * s - h * age, a = k * std::min(1.f, age * 6) * (1 - age) * (0.65f + 0.35f * std::sin(t * 5 + i));
                if (hidden(x, y)) continue;
                const float z = std::max(1.f, (i % 3 ? 1.1f : 1.7f) * s); dl->AddRectFilled(ImVec2(x - z, y - z), ImVec2(x + z, y + z), IM_COL32(255, 205, 120, (int)(230 * a)));
                dl->AddCircleFilled(ImVec2(x, y), 5 * s, IM_COL32(255, 150, 50, (int)(26 * a)), 10);
            }
            break;
        }
        if (const float open = titleEyes(t, game.titleNight); open > 0.02f && titleDark < 0.05f) {   // only where a dark zone is seen there, nothing solid before it
            const float ex = titleArt.screenW * 0.5f + 72 * s, ey = 452 * s; const double th = std::tan(settings.fov * 3.14159265358979 / 360), nx = (ex / titleArt.screenW * 2 - 1) * th * aspect, ny = (1 - ey / titleArt.screenH * 2) * th;
            const V3 f = player.forward(), r = normalize(cross(V3{ 0, 1, 0 }, f)), u = cross(f, r), d = normalize(f + r * nx + u * ny); Hit hit{}; const double wall = world->raycast(player.eye(), d, 260, hit) ? hit.t : 1e9; bool dark = false;
            const std::vector<EnvZone> zs = DarkZonesNow(); for (double q = 2; q < 260 && q < wall && !dark; q += 2) for (const EnvZone& z : zs) dark |= z.contains(player.eye() + d * q);
            if (dark) for (int k : { -1, 1 }) {
                const ImVec2 c(ex + k * 21 * s, ey); const float w = 9 * s, h = std::max(0.6f, 4 * s * open);
                for (int g = 4; g >= 1; g--) dl->AddRectFilled(ImVec2(c.x - w - g * 3 * s, c.y - h - g * 3 * s), ImVec2(c.x + w + g * 3 * s, c.y + h + g * 3 * s), IM_COL32(120, 40, 220, (int)(20 * open)), 4 * s);
                dl->AddRectFilled(ImVec2(c.x - w, c.y - h), ImVec2(c.x + w, c.y + h), IM_COL32(178, 92, 255, (int)(235 * open))); dl->AddRectFilled(ImVec2(c.x - w * 0.5f, c.y - h * 0.5f), ImVec2(c.x + w * 0.5f, c.y + h * 0.5f), IM_COL32(236, 205, 255, (int)(235 * open)));
            }
        }
        if (titleDark > 0.005f) dl->AddRectFilled(ImVec2(0, 0), ImGui::GetIO().DisplaySize, IM_COL32(3, 3, 6, (int)((optOn ? 135 : 165) * titleDark)));
    }

void App::TitleWorldMenu(ImDrawList* dl) {   // on the left, in the game's own font: the picked one on its stone plate with the light's mark
        if (!titleWorldOn || optOn || flow != TitleStep::None || titleButtons.empty()) return;
        const float mn = titleEase((titleS.t - titleS.times.menuIn) / titleS.times.menuLen), s = titleArt.scale; if (mn <= 0.002f) return;
        const bool more = titleButtons[0] == TitleBtn::Continue;
        for (int i = 0; i < (int)titleButtons.size() && i < 8; i++) {
            const char* name = titleButtons[i] == TitleBtn::Continue ? "Continue" : titleButtons[i] == TitleBtn::NewGame ? "New Game" : titleButtons[i] == TitleBtn::Options ? "Options" : "Quit";
            const float y = titleMenuY(i, more), h = titleS.hover[i], x = 160 + 48 * h; const ImVec2 at(x * s, y * s), low(at.x + 2 * s, at.y + 2 * s);
            if (h > 0.01f) { IronBox(dl, "button_on", ImVec2(132 * s, (y - 33) * s), ImVec2(528 * s, (y + 33) * s), s, col(0xFFFFFF, mn * h)); IronMark(dl, "mark_light", ImVec2(174 * s, y * s), s, col(0xFFFFFF, mn * h)); }
            UiCaps(dl, 38 * s, low, col(0x000000, 0.8f * mn), name, 0);
            const int c0[3] = { 0xB9, 0xB3, 0xA6 }; uint32_t ink = 0; for (int k = 0; k < 3; k++) ink = (ink << 8) | (uint32_t)(c0[k] + (255 - c0[k]) * h);
            UiCaps(dl, 38 * s, at, col(ink, mn), name, 0);
            if (i == 0 && more && !titleSaveLine.empty()) { SpacedText(dl, 22 * s, ImVec2(161.5f * s, (y + 53.5f) * s), col(0x000000, 0.8f * mn), titleSaveLine.c_str(), 0, 0); SpacedText(dl, 22 * s, ImVec2(160 * s, (y + 52) * s), col(0x8D887E, mn), titleSaveLine.c_str(), 0, 0); }
        }
    }
