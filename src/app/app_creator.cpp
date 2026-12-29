// app_creator.cpp : part of App (app.h) - New Game's character creator on one screen (Lorey's "Create your keeper", 2026-12-22): name,
// natural talent, hair style, hair and eye colour on the left; the keeper himself on the right, live, in what his talent starts with. The
// camera moves in on his head for hair and eyes. Also his head in small pictures: the hair styles here, the journeys in the file select.
#include "app.h"
#include "uikit.h"
#include <sstream>
using namespace uik;

enum { RowName, RowTalent, RowStyle, RowHair, RowEyes, RowButtons, ROWS };
static const float kPicX = 830, kPicW = 1090;   // where he stands (layout space: 1920 x 1080)
static const char* kNames[] = { "Aren", "Ivo", "Tobin", "Maric", "Lorin", "Edric", "Rowan", "Cael", "Joren", "Emrys" };
static uint32_t dice() { static uint32_t r = (uint32_t)GetTickCount64() | 1; r = r * 1664525u + 1013904223u; return r >> 8; }

// ---------------------------------------------------------------- his texture and his head in small pictures
ComPtr<ID3D11ShaderResourceView> App::KeeperSkin(const KeeperLook& k) {   // his bare body in these colours (null: the model's own picture)
        if (!k.repaints()) return {}; auto mi = meshModels.find(game.player.bodyModel); if (mi == meshModels.end()) return {}; const MeshModel& m = mi->second;
        const std::string key = game.player.bodyModel + "|" + std::to_string(k.hair) + "|" + std::to_string(k.eyes); auto it = keeperSkins.find(key); if (it != keeperSkins.end()) return it->second;
        ArmorPicture p; p.w = m.tw; p.h = m.th; p.rgba = m.tex; ComPtr<ID3D11ShaderResourceView> srv; if (!p.ok()) return srv; repaintKeeper(p, k);
        D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)p.w; d.Height = (UINT)p.h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA sd{ p.rgba.data(), (UINT)p.w * 4, 0 }; ComPtr<ID3D11Texture2D> t; if (SUCCEEDED(dev->CreateTexture2D(&d, &sd, &t))) dev->CreateShaderResourceView(t.Get(), nullptr, &srv);
        keeperSkins[key] = srv; return srv;
    }
void App::RenderHeads() {   // the pictures asked for (headWant), side by side; drawn again only when one of them changes
        if (!headOn) return;
        headOn = false; auto mi = meshModels.find(game.player.bodyModel); if (mi == meshModels.end() || mi->second.raw.empty() || headWant.empty()) return;
        const MeshModel& m = mi->second; std::string key = game.player.bodyModel + "|" + std::to_string(m.raw.size()); for (const HeadShot& h : headWant) key += "|" + h.look.text() + "," + std::to_string((int)(h.yaw * 100));
        if (key == headKey && headSRV) return;
        headKey = key; const int px = 256, n = (int)headWant.size();
        if (headSRV) retired.push_back(headSRV);   // (this frame still shows the old one)
        headRTV.Reset(); headSRV.Reset(); headDSV.Reset(); headN = n;
        D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)(px * n); d.Height = px; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        ComPtr<ID3D11Texture2D> t, z; HR(dev->CreateTexture2D(&d, nullptr, &t)); HR(dev->CreateRenderTargetView(t.Get(), nullptr, &headRTV)); HR(dev->CreateShaderResourceView(t.Get(), nullptr, &headSRV));
        d.Format = DXGI_FORMAT_D32_FLOAT; d.BindFlags = D3D11_BIND_DEPTH_STENCIL; HR(dev->CreateTexture2D(&d, nullptr, &z)); HR(dev->CreateDepthStencilView(z.Get(), nullptr, &headDSV));
        const float none4[4] = { 0, 0, 0, 0 }; ctx->ClearRenderTargetView(headRTV.Get(), none4); ctx->ClearDepthStencilView(headDSV.Get(), D3D11_CLEAR_DEPTH, 1, 0);
        const double k = HeroBodyScale(), u = k * m.sy / 36.3; PictureCamera cam; cam.eye = { 0, 31.6 * u, 27 * u }; cam.fovY = 28 * 3.14159265358979 / 180;   // (in his pixels: 36.3 tall, his head the top 10)
        const std::vector<MeshVert> body = m.posedFrom(m.pose(m.findClip("idle"), 0)); headGpu.resize(std::max(headGpu.size(), (size_t)n));
        for (int i = 0; i < n; i++) {
            const HeadShot& h = headWant[i]; int look = h.look.style.empty() ? 0 : m.findLook(h.look.style); if (!look && !game.player.hairStyle.empty()) look = m.findLook(game.player.hairStyle); if (!look) look = m.lookOn;
            ModelGpu& g = headGpu[i]; UploadMeshVerts(g, m, body, look); g.mesh = true; auto skin = KeeperSkin(h.look); g.tex = skin ? skin : GpuModel(game.player.bodyModel).tex;
            WorldObject at; at.model = game.player.bodyModel; at.kind = ObjKind::Prop; at.scale = k; at.yaw = h.yaw * 180 / 3.14159265358979 + game.player.bodyTurn;
            DrawHeroPicture(headRTV.Get(), headDSV.Get(), (float)(i * px), (float)px, (float)px, cam, { { at, &g } });
        }
    }

// ---------------------------------------------------------------- choosing
static const std::vector<std::string>& stylesOf(const std::map<std::string, MeshModel>& mm, const std::string& body) { static const std::vector<std::string> none; auto it = mm.find(body); return it == mm.end() ? none : it->second.looks; }
void App::CreatorOpen() {
        const auto& st = stylesOf(meshModels, game.player.bodyModel);
        if (std::find(st.begin(), st.end(), flowLook.style) == st.end()) { flowLook.style = std::find(st.begin(), st.end(), game.player.hairStyle) != st.end() ? game.player.hairStyle : ""; if (flowLook.style.empty()) if (auto it = meshModels.find(game.player.bodyModel); it != meshModels.end() && it->second.lookOn > 0 && it->second.lookOn <= (int)st.size()) flowLook.style = st[it->second.lookOn - 1]; }
        flowYaw = flowYawTo = -0.42f; flowNear = 0; flowClose = false; flowTurnDrag = false; menuHeroSt = HeroState{}; flowBagFor = -1;
    }
int App::CreatorCount(int row) const { return row == RowTalent ? 3 : row == RowStyle ? std::min(8, (int)stylesOf(meshModels, game.player.bodyModel).size()) : row == RowHair ? kHairColours : row == RowEyes ? kEyeColours : row == RowButtons ? 2 : 0; }
int App::CreatorAt(int row) const {
        if (row == RowStyle) { const auto& st = stylesOf(meshModels, game.player.bodyModel); for (int i = 0; i < (int)st.size(); i++) if (st[i] == flowLook.style) return i; return 0; }
        return row == RowTalent ? flowTalent : row == RowHair ? flowLook.hair : row == RowEyes ? flowLook.eyes : row == RowButtons ? flowGrid : 0;
    }
void App::CreatorPick(int row, int v) {   // chosen: he turns to show it, the camera goes where it is seen
        flowRow = row; const int n = CreatorCount(row); if (row != RowName && (v < 0 || v >= n)) return;
        if (row == RowName) flowClose = false;
        else if (row == RowTalent) { static const float to[3] = { -0.5f, 0.42f, -0.95f }; flowTalent = v; flowYawTo = to[v]; flowClose = false; }
        else if (row == RowStyle) { const std::string& s = stylesOf(meshModels, game.player.bodyModel)[v]; flowLook.style = s; flowYawTo = s == "tied" || s == "long" ? -2.3f : -0.55f; flowClose = true; }
        else if (row == RowHair) { flowLook.hair = v; flowClose = true; }
        else if (row == RowEyes) { flowLook.eyes = v; flowYawTo = -0.12f; flowClose = true; }
        else flowGrid = v;
        UiSnd(&PlayerSounds::titleMove, &PlayerSounds::uiHover);
    }
void App::CreatorRandom() {
        flowName = kNames[dice() % 10]; flowTalent = dice() % 3; flowLook.hair = dice() % kHairColours; flowLook.eyes = dice() % kEyeColours;
        const auto& st = stylesOf(meshModels, game.player.bodyModel); if (!st.empty()) flowLook.style = st[dice() % st.size()]; flowYawTo = -0.42f; UiSnd(&PlayerSounds::titleMove, &PlayerSounds::uiHover);
    }
void App::CreatorBegin() {
        while (!flowName.empty() && flowName.back() == ' ') flowName.pop_back(); if (flowName.empty()) flowName = kNames[dice() % 10];
        UiSnd(&PlayerSounds::titleConfirm, &PlayerSounds::uiClick); FlowOpen(TitleStep::Difficulty);   // (then how dark it shall be)
    }
bool App::CreatorKey(WPARAM k, bool repeat) {
        const bool typing = flowRow == RowName && !padLast;
        auto row = [&](int by) { do flowRow = (flowRow + by + ROWS) % ROWS; while (flowRow == RowStyle && !CreatorCount(RowStyle)); if (flowRow == RowName || flowRow == RowTalent) flowClose = false; else if (flowRow != RowButtons) flowClose = true; if (flowRow == RowButtons) flowGrid = 1; UiSnd(&PlayerSounds::titleMove, &PlayerSounds::uiHover); };
        if (k == VK_ESCAPE && !repeat) { UiSnd(&PlayerSounds::titleBack, &PlayerSounds::uiBack); FlowOpen(TitleStep::Brightness); return true; }
        if (k == VK_UP || (!typing && k == 'W')) { row(-1); return true; }
        if (k == VK_DOWN || k == VK_TAB || (!typing && k == 'S')) { row(1); return true; }
        if (k == VK_RETURN && !repeat) {
            if (flowRow == RowName && padLast) { UiSnd(&PlayerSounds::titleConfirm, &PlayerSounds::uiClick); FlowOpen(TitleStep::Naming); return true; }   // (a controller: the letters)
            if (flowRow == RowButtons && flowGrid == 0) { CreatorRandom(); return true; }
            CreatorBegin(); return true;
        }
        if (k == VK_BACK && flowRow == RowName) { if (!flowName.empty()) { flowName.pop_back(); UiSnd(&PlayerSounds::titleMove, &PlayerSounds::uiHover); } return true; }
        if (typing) return true;   // (letters go into the name)
        const int n = CreatorCount(flowRow);
        if ((k == VK_LEFT || k == 'A') && n) CreatorPick(flowRow, (CreatorAt(flowRow) + n - 1) % n);
        else if ((k == VK_RIGHT || k == 'D') && n) CreatorPick(flowRow, (CreatorAt(flowRow) + 1) % n);
        else if (k == 'Q') flowYawTo += repeat ? 0.25f : 0.4f; else if (k == 'E') flowYawTo -= repeat ? 0.25f : 0.4f;
        else if (k == 'Z' && !repeat) flowClose = !flowClose;
        else if (k == 'R' && !repeat) CreatorRandom();
        return true;
    }

// ---------------------------------------------------------------- the screen
void App::CreatorDraw(ImDrawList* dl, const MenuSpace& m, float dt, float a, ImVec2 mouse, bool click, bool moved) {
        const float s = m.s; ImGuiIO& io = ImGui::GetIO(); (void)moved; const auto& st = stylesOf(meshModels, game.player.bodyModel); const bool hero = !game.player.bodyModel.empty() && meshModels.count(game.player.bodyModel);
        // him: dressed in what this talent starts with, breathing, the camera where the choice is seen
        if (flowBagFor != flowTalent) { flowBagFor = flowTalent; bag = Bag{}; bag.startWith(items, flowTalent); }
        const float rx = padLast ? pad.rx : 0; if (std::fabs(rx) > settings.padDeadzone) flowYawTo -= rx * dt * 3.2f;
        const bool overHim = mouse.x > kPicX && mouse.x < kPicX + kPicW && mouse.y < 915;
        if (click && overHim) flowTurnDrag = true; if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) flowTurnDrag = false;
        if (flowTurnDrag) flowYawTo -= io.MouseDelta.x / (kPicW * s) * 6;
        flowYaw += (flowYawTo - flowYaw) * (flowTurnDrag ? 1.f : 1 - std::exp(-dt * 9)); flowNear += ((flowClose ? 1.f : 0.f) - flowNear) * (1 - std::exp(-dt * 6));
        const double e = flowNear * flowNear * (3 - 2 * flowNear);
        for (int i = 0; i < 5; i++) dl->AddEllipseFilled(m.P(kPicX + kPicW * 0.5f, 497), ImVec2((430 - i * 70) * s, (520 - i * 85) * s), col(0xAAA69C, 0.045f * a), 0, 64);   // (light on the wall behind him, in steps)
        if (hero) {
            const double u = HeroBodyScale() * meshModels[game.player.bodyModel].sy / 36.3; menuHeroOn = true; menuHeroFree = true; menuHeroYaw = std::remainder(flowYaw, 6.2831853f); menuHeroWant = ImVec2(kPicW * s, 1080 * s);
            menuHeroCam.eye = { 0, (15 + 13 * e) * u, (104 - 63 * e) * u }; menuHeroCam.fovY = 28 * 3.14159265358979 / 180;
            if (e < 0.98) for (int i = 5; i > 0; i--) dl->AddEllipseFilled(m.P(1375, 850 + 700 * (float)e), ImVec2(270 * s * i / 5, 48 * s * i / 5), IM_COL32(0, 0, 0, (int)(48 * a * (1 - e))));   // (his shadow on the ground)
            if (menuHeroSRV) {   // (fading out toward the bottom, so close up he isn't cut off)
                const ImTextureID t = (ImTextureID)(intptr_t)menuHeroSRV.Get(); dl->AddImage(t, m.P(kPicX, 0), m.P(kPicX + kPicW, 864), ImVec2(0, 0), ImVec2(1, 0.8f), IM_COL32(255, 255, 255, (int)(255 * a)));
                for (int i = 0; i < 12; i++) { const float y0 = 864 + i * 10.f; dl->AddImage(t, m.P(kPicX, y0), m.P(kPicX + kPicW, y0 + 10), ImVec2(0, y0 / 1080), ImVec2(1, (y0 + 10) / 1080), IM_COL32(255, 255, 255, (int)(255 * a * (1 - (i + 0.5f) / 12)))); }
            }
        } else SpacedText(dl, 22 * s, m.P(kPicX + kPicW * 0.5f, 500), col(pal::textMuted, a), "No hero model yet (Player > Body and movement)", 0.02f);
        // the left side
        FlowTop(dl, m, "A new journey", "Who Are You, Keeper?", a);
        UiPanel(dl, m.P(110, 156), m.P(810, 894), s, false, a);
        const float L = 164, W = 592;
        auto label = [&](int row, const char* t, float y, const std::string& now) {
            const bool on = flowRow == row; if (on) IronMark(dl, "mark_quest", m.P(L - 24, y), s, col(0xFFFFFF, a), 2 / 3.f);
            UiCaps(dl, 23 * s, m.P(L, y), col(on ? 0xFFFFFF : 0xC4BDAE, a), t, 0); if (!now.empty()) SpacedText(dl, 24 * s, m.P(L + W, y), col(0xE3E3E3, a), now.c_str(), 0, 1);
        };
        auto tile = [&](int row, int i, int n, float y, float h, ImVec2& p0, ImVec2& p1) {   // one of n side by side; true: chosen
            const float w = std::floor((W - 9 * (n - 1)) / n / 3) * 3, gap = n > 1 ? (W - w * n) / (n - 1) : 0, x = L + i * (w + gap); const bool on = CreatorAt(row) == i, over = !padLast && inRectM(mouse, x, y, w, h); p0 = ImVec2(x, y); p1 = ImVec2(x + w, y + h);
            IronBox(dl, row == RowTalent ? (on ? "button_on" : "button") : on ? "slot_on" : "slot_full", m.P(x, y), m.P(x + w, y + h), s, over || on ? col(0xFFFFFF, a) : col(0xC8C8C8, a));
            if (over && click) CreatorPick(row, i); return on;
        };
        auto fitted = [&](const char* tx, float size, float y, uint32_t c) { const float w = SpacedWidth(size * s, tx, 0) / s; SpacedText(dl, size * s * std::min(1.f, W / std::max(1.f, w)), m.P(L, y), col(c, a), tx, 0, 0); };   // (never out of the frame)
        // name
        for (ImWchar c : io.InputQueueCharacters) if (!padLast && flowRow == RowName && !flowLeaving) { std::string t = keeperNameTyped(flowName, (unsigned)c, 16); if (t != flowName) { flowName = t; UiSnd(&PlayerSounds::titleMove, &PlayerSounds::uiHover); } }
        label(RowName, "Name", 204, ""); IronBox(dl, flowRow == RowName ? "slot_on" : "slot", m.P(L, 222), m.P(L + W, 282), s, col(0xFFFFFF, a));
        SpacedText(dl, 36 * s, m.P(L + 18, 250), flowName.empty() ? col(0x8F8A80, a) : col(0xFFFFFF, a), flowName.empty() ? "Your name" : flowName.c_str(), 0, 0);
        if (flowRow == RowName && std::fmod(uiClock, 1.0) < 0.6) { const float cx = L + 21 + (flowName.empty() ? 0 : SpacedWidth(36 * s, flowName.c_str(), 0) / s); dl->AddRectFilled(m.P(cx, 234), m.P(cx + 3, 270), col(pal::textBright, a)); }
        SpacedText(dl, 20 * s, m.P(L, 300), col(0xA0A0A0, a), "The dark takes the name last.", 0, 0);
        if (click && inRectM(mouse, L - 10, 190, W + 20, 96)) CreatorPick(RowName, 0);
        // natural talent
        label(RowTalent, "Natural talent", 342, ""); ImVec2 p, q;
        for (int i = 0; i < 3; i++) { const bool on = tile(RowTalent, i, 3, 360, 57, p, q); const std::string& nm = items.talents[i].name; const float w = UiCapsWidth(25 * s, nm.c_str()) / s; UiCaps(dl, 25 * s * std::min(1.f, (q.x - p.x - 36) / std::max(1.f, w)), m.P((p.x + q.x) * 0.5f, (p.y + q.y) * 0.5f - 2), col(on ? 0xFFFFFF : 0xB9B2A4, a), nm.c_str()); }
        {   // what he starts with (his clothes are seen on him), and what he is better at
            const Talent& T = items.talents[flowTalent]; std::string g; auto add = [&](const std::string& t) { g += (g.empty() ? "" : ", ") + t; };
            for (auto& o : T.start) { const ItemDef* d = items.find(o.first); if (!d || d->kind == ItemKind::Chest || d->kind == ItemKind::Legs || d->kind == ItemKind::Feet || d->kind == ItemKind::Hands || d->kind == ItemKind::Helmet) continue; std::string nm = d->name; if (o.second > 1) { if (!nm.empty() && nm.back() != 's') nm += 's'; nm = std::to_string(o.second) + " " + nm; } add(nm); }
            for (const std::string& id : T.spells) if (const SpellDef* sd = spellBook.find(id)) add(sd->name);
            fitted(g.c_str(), 21, 437, 0xE3E3E3);
            const char* an[] = { "Strength", "Dexterity", "Constitution", "Intelligence", "Wisdom", "Charisma" };
            std::string ln = "Every path stays open."; if (T.leanBy > 0 && T.lean >= 0 && T.lean < AttrCount) ln += std::string(" He starts a little stronger in ") + an[T.lean] + "."; fitted(ln.c_str(), 21, 464, 0xA0A0A0);
        }
        // hair style: his own head with each
        const int ns = CreatorCount(RowStyle);
        if (ns) {
            label(RowStyle, "Hair style", 505, hairStyleName(flowLook.style)); headWant.clear();
            for (int i = 0; i < ns; i++) { HeadShot h; h.look = flowLook; h.look.style = st[i]; h.yaw = st[i] == "tied" || st[i] == "long" ? -2.3f : -0.55f; headWant.push_back(h); } headOn = true;
            for (int i = 0; i < ns; i++) { tile(RowStyle, i, ns, 525, 102, p, q); if (headSRV && headN == ns) { const float c = (p.x + q.x) * 0.5f, r = std::min(45.f, (q.x - p.x) * 0.5f - 6); dl->AddImage((ImTextureID)(intptr_t)headSRV.Get(), m.P(c - r, 576 - r), m.P(c + r, 576 + r), ImVec2((float)i / ns, 0), ImVec2((i + 1.f) / ns, 1), IM_COL32(255, 255, 255, (int)(255 * a))); } }
        } else { label(RowStyle, "Hair style", 505, ""); fitted("This model has no hair styles (hair_<style>_... in Blockbench).", 20, 545, pal::textMuted); }
        label(RowHair, "Hair colour", 657, hairColours[flowLook.hair].name);
        for (int i = 0; i < kHairColours; i++) { tile(RowHair, i, kHairColours, 678, 48, p, q); const float x0 = p.x + 9, w = q.x - p.x - 18; const uint32_t c[3] = { hairColours[i].dark, hairColours[i].base, hairColours[i].light }; const float f[4] = { 0, 0.25f, 0.75f, 1 }; for (int k = 0; k < 3; k++) dl->AddRectFilled(m.P(x0 + w * f[k], p.y + 9), m.P(x0 + w * f[k + 1], q.y - 9), col(c[k], a)); }
        label(RowEyes, "Eye colour", 759, eyeColours[flowLook.eyes].name);
        for (int i = 0; i < kEyeColours; i++) { tile(RowEyes, i, kEyeColours, 780, 48, p, q); const float c = (p.x + q.x) * 0.5f; dl->AddRectFilled(m.P(c - 24, 792), m.P(c, 816), col(0xDEDEDE, a)); dl->AddRectFilled(m.P(c, 792), m.P(c + 12, 816), col(eyeColours[i].rgb, a)); dl->AddRectFilled(m.P(c + 12, 792), m.P(c + 24, 816), col(0x120C08, a)); }   // (his own eye's pixels: white, white, iris, pupil)
        // the buttons
        auto button = [&](float x, float y, float w, float h, const char* t, float size, bool on) { const bool over = !padLast && inRectM(mouse, x, y, w, h); UiButton(dl, m.P(x, y), m.P(x + w, y + h), on || over, t, size * s, s, a); return over && click; };
        if (button(110, 930, 339, 60, "Random", 28, flowRow == RowButtons && flowGrid == 0)) CreatorRandom();
        const bool go = button(471, 930, 339, 60, "Begin", 28, flowRow != RowButtons || flowGrid == 1);
        for (int d : { -1, 1 }) { const float cx = 1375 + d * 105.f; const bool over = !padLast && inRectM(mouse, cx - 21, 933, 42, 42); UiArrow(dl, m.P(cx, 954), d, over, s, a); if (over && click) flowYawTo -= d * 0.7f; }
        if (button(1303, 930, 144, 48, flowClose ? "Full" : "Closer", 22, false)) flowClose = !flowClose;
        if (flowNewSlot >= 0 && flowNewSlot < kSaveSlots && flowSaves[flowNewSlot].used) { const std::string n = "No free slot: this journey takes the place of " + flowSaves[flowNewSlot].hero + "'s."; SpacedText(dl, 18 * s, m.P(460, 1006), col(pal::worse, a), n.c_str(), 0); }
        UiKeyHints(dl, m.P(960, 1044), { { "Arrows", "Choose" }, { "Q / E", "Turn him" }, { "Z", "Closer" }, { "Enter", padLast && flowRow == RowName ? "Letters" : "Go on" }, { "Esc", "Back" } }, s, 0.5f, a);
        if (go) CreatorBegin();
    }
