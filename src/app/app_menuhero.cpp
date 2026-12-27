// app_menuhero.cpp : part of App (app.h) - the hero in the Inventory tab, live: his own model breathing, in the armor and hair he has now,
// the worn weapon and shield in his hands. Drawn into its own see-through picture (twice as fine, then shrunk: smooth edges); dragging turns him.
#include "app.h"
#include "uikit.h"
using namespace uik;

static const float kHeroX = 102, kHeroY = 318, kHeroW = 640, kHeroH = 500;   // the picture (layout space): as wide as the equipment area, behind the slots, so a long blade isn't cut off
static const double kHeroFill = 0.75;                                       // (he is 375 of its 500 tall: head at 380, feet at 755)

bool App::MenuHeroDraw(ImDrawList* dl, const MenuSpace& m, ImVec2 mouse) {   // the Inventory tab's side: asks for the picture, shows it, turns him
        auto mi = meshModels.find(game.player.bodyModel); if (game.player.bodyModel.empty() || mi == meshModels.end() || mi->second.raw.empty()) return false;
        const float s = m.s; menuHeroWant = ImVec2(kHeroW * s, kHeroH * s); menuHeroOn = true; menuHeroFree = false;
        UiGlow(dl, m.P(422, 560), 190 * s, pal::glow, 0.13f);
        const bool over = mouse.x > 222 && mouse.x < 622 && mouse.y > 336 && mouse.y < 786;
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && over && !menuHeld.on && !optOn) menuHeroDrag = true;
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) menuHeroDrag = false;
        if (menuHeroDrag) menuHeroYaw = std::remainder(menuHeroYaw - ImGui::GetIO().MouseDelta.x * 0.011f, 6.2831853f);
        if (menuHeroSRV) dl->AddImage((ImTextureID)(intptr_t)menuHeroSRV.Get(), m.P(kHeroX, kHeroY), m.P(kHeroX + kHeroW, kHeroY + kHeroH), ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, (int)(255 * menuFade)));
        return true;
    }

void App::RenderMenuHero(float dt) {   // his picture (before the interface is put on the screen), only while the Inventory tab asks for it
        RenderHeads();
        if (!menuHeroOn && !menuFoeOn) return;
        const bool foe = menuFoeOn; menuFoeOn = false;
        menuHeroOn = false; struct Shown { bool& on; ~Shown() { on = false; } } shown{ gearShow };   // (the Playtest gear tab: dressed for this picture only)
        const PlayerRules& r = game.player; auto mi = meshModels.find(r.bodyModel); if (!foe && (!Dressed() || mi == meshModels.end() || mi->second.raw.empty())) return;
        const float fine = std::min(2.f, 4096.f / std::max(16.f, std::max(menuHeroWant.x, menuHeroWant.y))); const int w = std::max(16, (int)std::lround(menuHeroWant.x * fine)), h = std::max(16, (int)std::lround(menuHeroWant.y * fine));
        if (w != menuHeroPxW || h != menuHeroPxH || !menuHeroSRV) {
            if (menuHeroSRV) retired.push_back(menuHeroSRV);   // (this frame still shows the old one)
            menuHeroPxW = w; menuHeroPxH = h; menuHeroRTV.Reset(); menuHeroSRV.Reset(); menuHeroDSV.Reset();
            D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)w; d.Height = (UINT)h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
            ComPtr<ID3D11Texture2D> t, z; HR(dev->CreateTexture2D(&d, nullptr, &t)); HR(dev->CreateRenderTargetView(t.Get(), nullptr, &menuHeroRTV)); HR(dev->CreateShaderResourceView(t.Get(), nullptr, &menuHeroSRV));
            d.Format = DXGI_FORMAT_D32_FLOAT; d.BindFlags = D3D11_BIND_DEPTH_STENCIL; HR(dev->CreateTexture2D(&d, nullptr, &z)); HR(dev->CreateDepthStencilView(z.Get(), nullptr, &menuHeroDSV));
        }
        if (foe) { RenderMenuFoe((float)w, (float)h, dt); return; }   // (the difficulty screen's skeleton)
        const MeshModel& m = mi->second;
        // what he wears now: his texture (at once, the game is paused), what is in his hands
        std::string worn; for (const std::string& id : bag.eq.slot) worn += id + "|"; worn += KeeperNow().text();
        if (worn != menuHeroWorn) { menuHeroWorn = worn; heroSkinCheckAt = -1e9; }
        HeroSkinStep();
        struct Held { const WeaponDef* w; const MeshModel* m; }; std::vector<Held> held; int mainKind = -1; bool shield = false;
        for (const std::string* nm : { &HeroSword(), &HeroShield() }) {
            if (nm->empty()) continue;
            auto wd = std::find_if(game.weapons.begin(), game.weapons.end(), [&](const WeaponDef& q) { return q.name == *nm; }); if (wd == game.weapons.end()) continue;
            auto wm = meshModels.find(wd->model); if (wm == meshModels.end()) continue;
            held.push_back({ &*wd, &wm->second }); if (wd->kind == WeaponKind::Shield) shield = true; else mainKind = (int)wd->kind;
        }
        const double k = HeroBodyScale();
        HeroInput hi; hi.onGround = true; hi.dt = dt; hi.pxBlocks = k / 16.0; hi.relaxed = held.empty();
        const std::vector<double> pose = heroPose(m, heroPictureClips(m, heroClips, mainKind, shield, HeroTwoHanded()), menuHeroSt, hi);
        std::vector<char> ikOn(m.ik.size(), 0);   // (as in play: a chain bends its limb when the clip moves its target)
        for (size_t q = 0; q < m.ik.size(); q++) { int tg = m.ik[q].target; if (tg >= 0 && (size_t)tg * 9 + 2 < pose.size()) ikOn[q] = std::fabs(pose[tg * 9]) + std::fabs(pose[tg * 9 + 1]) + std::fabs(pose[tg * 9 + 2]) > 1e-4; }
        WorldObject at; at.model = r.bodyModel; at.kind = ObjKind::Prop; at.scale = k; at.yaw = menuHeroYaw * 180 / 3.14159265358979 + r.bodyTurn;
        UploadMeshVerts(menuHeroGpu, m, m.posedFrom(pose, &ikOn), HeroLook(m)); menuHeroGpu.mesh = true; menuHeroGpu.tex = heroSkinSRV ? heroSkinSRV : GpuModel(r.bodyModel).tex;
        std::vector<WorldObject> things;
        for (const Held& c : held) { WorldObject o; GpuModel(c.w->model); if (placeWeapon(m, pose, at, c.w->hand, *c.m, c.w->grip, o, &ikOn)) things.push_back(o); }
        if (auto lm = meshModels.find(game.lantern.model); lm != meshModels.end()) if (const int rp = heroRootPart(m); rp >= 0) { const std::vector<V3> h = m.partCarry(pose, rp, { V3{ game.lantern.at[0], game.lantern.at[1], game.lantern.at[2] } }, &ikOn); WorldObject o; const V3 hip = objectPoint(at, m.frame(), { (h[0].x - m.lo.x) * m.unitScale, (h[0].y - m.lo.y) * m.unitScale, (h[0].z - m.lo.z) * m.unitScale }); GpuModel(game.lantern.model); if (placeLantern(lm->second, hip, { 0, 1, 0 }, at.yaw, k * game.lantern.size, o)) things.push_back(o); }   // (the lantern at his hip)
        std::vector<std::pair<WorldObject, const ModelGpu*>> what{ { at, &menuHeroGpu } }; for (const WorldObject& o : things) what.push_back({ o, nullptr });
        const float none4[4] = { 0, 0, 0, 0 }; ctx->ClearRenderTargetView(menuHeroRTV.Get(), none4); ctx->ClearDepthStencilView(menuHeroDSV.Get(), D3D11_CLEAR_DEPTH, 1, 0);
        DrawHeroPicture(menuHeroRTV.Get(), menuHeroDSV.Get(), 0, (float)w, (float)h, menuHeroFree ? menuHeroCam : heroPictureCamera(k * m.sy, kHeroFill), what);
    }

void App::DrawHeroPicture(ID3D11RenderTargetView* rtv, ID3D11DepthStencilView* dsv, float x, float w, float h, const PictureCamera& cam, const std::vector<std::pair<WorldObject, const ModelGpu*>>& what) {   // like the 3D viewer: simple light from the front, high on one side, nothing around him
        ID3D11ShaderResourceView* none[10] = {}; ctx->PSSetShaderResources(0, 10, none);
        ctx->OMSetRenderTargets(1, &rtv, dsv); D3D11_VIEWPORT v{ x, 0, w, h, 0, 1 }; ctx->RSSetViewports(1, &v);
        ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->RSSetState(rsCull.Get());
        PreviewCB pc{}; XMStoreFloat4x4((XMFLOAT4X4*)pc.vp, XMMatrixLookToLH(XMVectorZero(), XMVectorSet(0, 0, -1, 0), XMVectorSet(0, 1, 0, 0)) * XMMatrixPerspectiveFovLH((float)cam.fovY, w / h, 0.05f, 600));
        pc.light[0] = 0.5f; pc.light[1] = 0.75f; pc.light[2] = 0.6f;
        ctx->UpdateSubresource(cbPreview.Get(), 0, nullptr, &pc, 0, 0);
        ctx->VSSetConstantBuffers(2, 1, cbPreview.GetAddressOf()); ctx->PSSetConstantBuffers(2, 1, cbPreview.GetAddressOf()); ctx->VSSetConstantBuffers(1, 1, cbChunk.GetAddressOf());
        ctx->IASetInputLayout(layout.Get()); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vsPreview.Get(), nullptr, 0); ctx->PSSetShader(psPreview.Get(), nullptr, 0);
        ctx->PSSetShaderResources(0, 1, texArray.GetAddressOf()); ctx->PSSetShaderResources(14, 1, emitArray.GetAddressOf()); ctx->PSSetSamplers(0, 1, sampBlocks.GetAddressOf());
        const bool cullWas = cullOn; cullOn = false;   // (nothing here is in the world's view)
        for (int pass = 0; pass < 2; pass++) for (const auto& o : what) DrawObject(o.first, pass, cam.eye, o.second);
        cullOn = cullWas;
        ctx->PSSetShaderResources(0, 10, none);
    }
