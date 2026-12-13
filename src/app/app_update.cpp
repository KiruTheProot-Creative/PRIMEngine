// app_update.cpp : part of App (app.h)
#include "app.h"

void App::UpdateGame(double dt) {
        player.applySize(game.player);   // the size from the player rules (editor camera too)
        bool frozen = Frozen() || ((bench.on || bench.loading) && !bench.replay);   // (loading, booting up, the benchmark: nothing moves, nothing can be done - a replay: the game runs)
        if (!frozen) PlayKeys();
        UpdateRadial();   // build modes: holding Tab (the mouse moves its pointer, not the view)
        bool locked = UpdateLockOn(dt);
        if ((Playing() || (playMode && demoDrive)) && !frozen) {
            V3 lockC; bool lookLocked = locked && LockPoint(lockId, lockC);
            if (lookLocked) {   // locked on: the view swings to the target and stays there; the mouse does not turn it
                lockLook(player.eye(), lockC, player.yaw, player.pitch, weapons.lock.turnSpeed, dt);
                if (FreeAiming()) { float k = (float)std::exp(-dt * 8); freeAim.x *= k; freeAim.y *= k; }
            } else if (lockHeld && weapons.lock.holdLooksAhead && visor != 1) {   // holding with nothing locked: the view stays still
            } else if (FreeAiming()) {   // free aim: the mouse moves a cursor; near the edges the camera turns
                float ty, tp; freeAim.update(weapons, (float)(mouseDX * settings.mouseSensitivity), (float)(mouseDY * settings.mouseSensitivity * (settings.invertY ? -1 : 1)), (float)rw, (float)rh, dt, ty, tp);
                player.look(ty * 3.14159265358979 / 180, -tp * 3.14159265358979 / 180);
            } else { double s = 0.0022 * settings.mouseSensitivity; player.look(mouseDX * s, mouseDY * s * (settings.invertY ? -1 : 1)); }
            Controls c; bool fg = GetForegroundWindow() == hwnd || (bench.replay && bench.on);   // (a replay: its keys count, the window needn't be in front)
            if (fg && Playing()) { c.forward = ActDown(Act::Forward); c.back = ActDown(Act::Back); c.left = ActDown(Act::Left); c.right = ActDown(Act::Right); c.jump = ActDown(Act::Jump); c.sneak = ActDown(Act::Walk);
                                   c.sprint = ActDown(Act::Sprint) && (playMode || (!Down('Z') && !Down('Y'))); }
            if (demoDrive) c = demoCtl;
            if (playMode) { c.sprint = player.ball ? ActDown(Act::Sprint) : c.sprint && game.player.canSprint; if (play.dead()) c = Controls{}; }   // (rolled up: Sprint charges the Boost Ball - even in a game without sprinting)
            if (kZS && playMode && !player.flying) HeroControls(c, lookLocked);   // ZS-Engine: the hero's jump, crouch and roll
            if (lookLocked && !player.flying) {
                if (weapons.lock.orbit) { c.orbit = true; c.orbitAround = lockC; }
                // the dash: jump while strafing (A or D alone) hops to the side
                if (weapons.lock.dash && c.jump && !lockJumpPrev && player.onGround && !player.ball && (c.left != c.right) && !c.forward && !c.back) {
                    V3 rt{ std::cos(player.yaw), 0, -std::sin(player.yaw) }; player.dash(rt * (double)(c.right ? weapons.lock.dashSpeed : -weapons.lock.dashSpeed));
                }
            }
            lockJumpPrev = c.jump;
            UpdateItemRules();
            player.update(*world, c, std::min(dt, 0.05), playMode ? playRules : PlayerRules{});
            if (bench.replay && bench.on) ReplayPose();   // (a replay: exactly where it has her)
            UpdateGrapple(std::min(dt, 0.05), c);   // the Grapple Beam: after moving (its rope holds you where it should)
            if (playMode && player.ball) BoostBallFx(std::min(dt, 0.05));   // the Boost Ball: its charge, its burst, what it smashes
            if (playMode && player.boosting) {   // the Speed Booster: blocks marked for it break as you run into them
                V3 f = player.forward(); double hw = player.halfW + 0.45;
                for (int y = (int)std::floor(player.feet.y + 0.05); y <= (int)std::floor(player.feet.y + player.height - 0.05); y++)
                    for (int x = (int)std::floor(player.feet.x - hw + f.x * 0.3); x <= (int)std::floor(player.feet.x + hw + f.x * 0.3); x++)
                        for (int z = (int)std::floor(player.feet.z - hw + f.z * 0.3); z <= (int)std::floor(player.feet.z + hw + f.z * 0.3); z++) TryBreak(x, y, z, "Speed Booster", false, false);
            }
            if (playMode) hoverValid = false; else if (toolMode) ToolInteract(dt); else Interact(dt);
        } else { lPrev = rPrev = mPrev = true; if (stroking) EndStroke(); }
        toolValid = toolMode && !playMode && world->raycast(player.eye(), player.forward(), 160.0, toolHit);   // where the brush is (shown even with the mouse free)
        CpuMark("game: platforms, physics, cables");   // (the game's update split up: which part a hitch is in)
        if (!paused && !frozen) UpdatePlatforms(std::min(dt, 0.05));
        if (!paused && !frozen && playMode) { UpdatePhysics(std::min(dt, 0.05)); UpdateCables(std::min(dt, 0.05)); }
        CpuMark("game: objects touched, helpers");
        if (!paused && !frozen) UpdateHelpers(std::min(dt, 0.05));
        CpuMark("game: particles (moving them)");
        if (!paused && !frozen) UpdateParticles(std::min(dt, 0.05));
        CpuMark("game: Morph Ball, spheres");
        if (playMode && !paused && !frozen) { UpdateBall(std::min(dt, 0.05)); UpdateSpheres(std::min(dt, 0.05)); }
        CpuMark("game: doors, health, cutscenes");
        if (!playMode && !spheres.empty()) spheres.clear();
        UpdateHudSway(std::min(dt, 0.05));
        {   // paused (the pause menu, a scan's text, saving, options): the world blurs behind it; not on the map
            float target = playMode && paused && !mapOpen ? 1.f : 0.f;
            blurAmt += (target - blurAmt) * (float)(1 - std::exp(-dt * 10)); if (std::fabs(target - blurAmt) < 0.003f) blurAmt = target;
        }
        if (playMode && !paused && !frozen) UpdateDoors(std::min(dt, 0.05)); else if (frozen) {} else if (!playMode && !doorRt.empty()) { doorRt.clear(); doorGpu.clear(); shots.clear(); RebuildSolids(); }
        if (playMode && !paused && !frozen) {   // health, lava, falling out of the world, respawning
            PlayState::Event e = play.tick(*world, player, playRules, playSpawn, playYaw, std::min(dt, 0.05));
            if (e == PlayState::Died) { Toast(std::string("You ") + play.cause); GameSnd(&PlayerSounds::death, SND_MOVEMENT); StopScanLoop(); Signal(When::Dies, ""); ResetBossFights(); }
        }
        UpdateCutscene(dt); UpdateShip(); UpdateCutEditor(dt); UpdateCutActors(dt);   // cutscenes: the one playing (it may want the mouse), the editor's playhead, the actors
        mouseDX = mouseDY = 0;
        CpuMark("game: weather, liquids"); weather.update(dt, player.feet);
        world->liquidTimer += dt;   // water and lava flow 10 steps a second
        for (int k = 0; k < 3 && world->liquidTimer >= 0.1; k++) { world->liquidTimer -= 0.1; world->tickLiquids(); }
        if (world->liquidTimer > 0.3) world->liquidTimer = 0;
        {   // the air around you (a cutscene: around its camera; out in space: none - at once, both ways)
            static const std::vector<EnvZone> noZones; CamPose cp; bool space = CutSpaceNow() != nullptr;
            V3 at = CutCamera(cp) ? cp.pos : player.eye();
            if (space) envState.update(dt, at, "space", noZones, true);
            else envState.update(dt, at, info.environment, info.zones, cutSpaceWas);
            // the world objects a cutscene moves (the gunship): the shadows kept from before (of what stays) had them where they stood - drawn again when that changes
            std::string moved; { float ct; if (const Cutscene* cc = CutShowing(ct)) for (const CutActor& a : cc->actors) if (!a.object.empty()) moved += a.object + "|"; }
            if (space != cutSpaceWas || moved != cutMovedWas) { for (bool& v : cascValid) v = false; for (bool& o : cascStaticOk) o = false; for (LshSlot& s : lshSlots) s.staticOk = false; }   // (shadows drawn again where the world is)
            cutSpaceWas = space; cutMovedWas = moved;
        }
        UpdateLook(dt, false); UpdateCamOpen(dt);
        CpuMark("game: lamp lights"); UpdateLampProxies(dt);
        bgLeft = 3.0;   // this frame's time for background work (rooms, meshing, uploads, far copies) - shared, so they don't all pile up in one frame
        CpuMark("game: rooms"); UpdateRooms(dt);
        CpuMark("game: ambient lights"); UpdateAmbient(dt);
        CpuMark("game: sky volume"); UpdateSkyVolume();
        CpuMark("game: light voxels"); UpdateVoxels();
        CpuMark("game: water"); UpdateWater(dt);
        CpuMark("game: other");
        if (ambPresetsDirty && !ImGui::IsAnyItemActive()) { ambPresetsDirty = false; if (!projectDir.empty()) saveAmbientPresets(projectDir + "/ambient_presets.txt", ambPresets); }
        if (looksDirty && !ImGui::IsAnyItemActive()) { looksDirty = false; if (!projectDir.empty()) saveLooks(projectDir + "/looks.txt", looks); }
        if (planetsDirty && !ImGui::IsAnyItemActive()) { planetsDirty = false; if (!projectDir.empty()) savePlanets(projectDir + "/planets.txt", planets); }
        cloudTime += dt * (0.5 + weather.now.wind);
        precipTime += dt;
        {   // the wind comes in gusts (rain and snow sway with it); added up: a change of wind only changes how they move from now on
            double t = precipTime; double g = 0.55 * std::sin(t * 0.37) + 0.3 * std::sin(t * 1.13 + 1.7) + 0.15 * std::sin(t * 2.9 + 4.0);
            gustNow = (float)(1 + 0.45 * std::clamp(g, -0.7, 1.0));
            float w = EffWeather().wind * gustNow; precipWindX += dt * w; precipWindZ += dt * w * 0.45;
        }
        if (settings.dayCycle) { settings.timeOfDay += (float)(dt * 24.0 / 1200.0); if (settings.timeOfDay >= 24) settings.timeOfDay -= 24; }
        // load chunks around the player (a cutscene: around its camera) and keep their meshes fresh
        I3 pc = CutStreamCenter();
        CpuMark("game: loading chunks"); { auto t0 = std::chrono::steady_clock::now(); world->stream(pc, settings.renderDistance, settings.verticalDistance, 24, loadingOn ? 1e9 : BgLimit(2.0)); BgSpent(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count()); }   // (a frame's share: 24 chunks at once were up to 34 ms)
        CpuMark("game: meshing"); ScheduleMeshing(pc);
        CpuMark("game: uploading meshes"); CollectMeshes();
        CpuMark("game: other");
        if ((autosave += dt) > 60) { autosave = 0; SaveWorld(); }
        UpdateLoading(dt);
    }

void App::Prop(const char* label) {
        float ui = settings.uiScale, avail = ImGui::GetContentRegionAvail().x, sp = ImGui::GetStyle().ItemSpacing.x;
        float lw = std::clamp(avail * 0.38f, 56 * ui, 150 * ui);
        ImVec2 p = ImGui::GetCursorScreenPos(); float fh = ImGui::GetFrameHeight();
        ImGui::Dummy(ImVec2(lw - sp, fh));
        float tw = ImGui::CalcTextSize(label).x; bool cut = tw > lw - sp;
        ImVec2 tp(p.x, p.y + ImGui::GetStyle().FramePadding.y);
        ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), tp, ImVec2(p.x + lw - sp, p.y + fh), p.x + lw - sp, label, nullptr, nullptr);
        if (cut && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", label);
        ImGui::SameLine(); ImGui::SetNextItemWidth(-FLT_MIN);
    }

void App::Hint(const char* fmt, ...) {
        char buf[1024]; va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled)); ImGui::TextWrapped("%s", buf); ImGui::PopStyleColor();
    }

void App::Flow(float nextWidth) {
        float right = ImGui::GetCurrentWindow()->WorkRect.Max.x;
        if (ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + nextWidth <= right) ImGui::SameLine();
    }

float App::ButtonW(const char* label, bool compact) { return ImGui::CalcTextSize(label, nullptr, true).x + (compact ? 0 : 2) * ImGui::GetStyle().FramePadding.x + (compact ? 2 * ImGui::GetStyle().FramePadding.x : 0); }

App::FrameRef App::ModelNamed(const std::string& n) const {
        if (const BlockModel* b = models.find(n)) return { true, *b };
        auto it = meshModels.find(n); if (it != meshModels.end()) return { true, it->second.frame() };
        return {};
    }

std::vector<std::string> App::AllModelNames() const {
        std::vector<std::string> v; for (auto& kv : models.models) v.push_back(kv.first); for (auto& kv : meshModels) v.push_back(kv.first);
        std::sort(v.begin(), v.end()); return v;
    }

std::string App::UniqueModelName(const std::string& base) const {
        std::string b = base.empty() ? "Model" : base, n = b; int k = 2;
        while (models.find(n) || meshModels.count(n)) n = b + " " + std::to_string(k++);
        return n;
    }

std::string App::MeshPath(const std::string& n) const { std::string f; for (char c : n) f += (std::isalnum((unsigned char)c) || c == ' ' || c == '-' || c == '_') ? c : '_'; return models.dir + "/" + f + ".pmesh"; }

void App::LoadMeshModels() {
        meshModels.clear();
        for (const VfsEntry& e : vfsList(models.dir)) {
            if (e.dir || e.name.size() < 7 || Lower(e.name.substr(e.name.size() - 6)) != ".pmesh") continue;
            MeshModel m; if (m.load(models.dir + "/" + e.name)) { if (m.name.empty()) m.name = e.name.substr(0, e.name.size() - 6); meshModels[m.name] = m; }
        }
        AddBuiltins();
    }

bool App::ImportModelFile(const std::string& path) {
        MeshModel m; std::string err;
        if (!importModel(path, m, err)) { Toast("Could not import " + fs::u8path(path).filename().u8string() + ": " + err); return false; }
        m.name = UniqueModelName(m.name); meshModels[m.name] = m; SaveMesh(m); ModelChanged(m.name);
        Toast("Imported " + m.name + ": " + std::to_string(m.triangles()) + " triangles");
        viewerModel = m.name; viewerOpen = true; viewerFit = true; viewerClip = -1; sel = Sel::Model; selModel = m.name; assetKind = 3; assetCat.clear();
        return true;
    }

std::vector<std::string> App::PickModels() {
        std::vector<char> buf(1 << 16, 0);
        OPENFILENAMEA o{}; o.lStructSize = sizeof o; o.hwndOwner = hwnd; o.lpstrFilter = "3D models (*.bbmodel, *.obj, *.gltf, *.glb, *.fbx)\0*.bbmodel;*.obj;*.gltf;*.glb;*.fbx\0"; o.lpstrFile = buf.data(); o.nMaxFile = (DWORD)buf.size();
        o.lpstrTitle = "Import 3D models"; o.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
        std::vector<std::string> out; if (!GetOpenFileNameA(&o)) return out;
        std::string first = buf.data(); const char* p = buf.data() + first.size() + 1;
        if (!*p) { out.push_back(first); return out; }
        for (; *p; p += strlen(p) + 1) out.push_back(first + "\\" + p);
        return out;
    }

void App::BuildMeshGpu(ModelGpu& g, const MeshModel& m) {
        g.mesh = true; g.boxes = meshBoxes(m); g.boxesStill = m.parts.empty() ? g.boxes : meshBoxes(m, 24, true);
        UploadMeshVerts(g, m, m.raw);
        D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)m.tw; d.Height = (UINT)m.th; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA sd{ m.tex.data(), (UINT)m.tw * 4, 0 };
        ComPtr<ID3D11Texture2D> t; if (SUCCEEDED(dev->CreateTexture2D(&d, &sd, &t))) dev->CreateShaderResourceView(t.Get(), nullptr, &g.tex);
    }

void App::UploadMeshVerts(ModelGpu& g, const MeshModel& m, const std::vector<MeshVert>& verts) {   // a posed mesh (the arm cannon animating): into the same buffers every frame
        if (g.parts.size() != 1) { g.parts.clear(); g.parts.push_back({ { 0, 0, 0 }, GpuChunk{} }); }
        static thread_local std::vector<Vtx> vv; vv.clear(); vv.reserve(verts.size());
        int none[3] = { 0, 0, 0 };
        for (const MeshVert& v : verts) {
            V3 p = m.blockPos(v);
            vv.push_back({ (float)p.x, (float)p.y, (float)p.z, v.uv[0], v.uv[1], 16383.f, packLit(1, none, false), packNormal(v.n[0], v.n[1], v.n[2], 0) });
        }
        GpuChunk& gc = g.parts[0].second;
        ComPtr<ID3D11Buffer>& vb = m.transparent ? gc.vbC : gc.vbO; ComPtr<ID3D11Buffer>& ib = m.transparent ? gc.ibC : gc.ibO; UINT& n = m.transparent ? gc.nC : gc.nO;
        if (m.idx.empty() || vv.empty()) { vb.Reset(); ib.Reset(); n = 0; return; }
        UploadInto(vb, D3D11_BIND_VERTEX_BUFFER, vv.data(), (UINT)(vv.size() * sizeof(Vtx)));
        if (!ib || n != (UINT)m.idx.size()) UploadInto(ib, D3D11_BIND_INDEX_BUFFER, m.idx.data(), (UINT)(m.idx.size() * 4));   // (the triangles never change: once)
        n = (UINT)m.idx.size();
    }

void App::ViewerProject(const XMMATRIX& vp, V3 eye, ImVec2 o, ImVec2 sz, V3 p, ImVec2& out, bool& ok) {
        XMVECTOR c = XMVector4Transform(XMVectorSet((float)(p.x - eye.x), (float)(p.y - eye.y), (float)(p.z - eye.z), 1), vp);
        float w = XMVectorGetW(c); ok = w > 0.05f;
        out = ImVec2(o.x + (XMVectorGetX(c) / w * 0.5f + 0.5f) * sz.x, o.y + (0.5f - XMVectorGetY(c) / w * 0.5f) * sz.y);
    }

void App::ModelViewer() {
        if (!viewerOpen) return;
        FrameRef f = ModelNamed(viewerModel); if (!f) { viewerOpen = false; return; }
        float ui = settings.uiScale;
        ImGui::SetNextWindowSize(ImVec2(std::min(720 * ui, (float)cw * 0.8f), std::min(640 * ui, (float)ch * 0.85f)), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImVec2(cw * 0.5f, ch * 0.5f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
        if (!ImGui::Begin(("3D viewer: " + viewerModel + "###viewer").c_str(), &viewerOpen)) { ImGui::End(); return; }
        ImVec2 avail = ImGui::GetContentRegionAvail(); float ctrlH = 150 * ui;
        ImVec2 isz(std::max(64.f, avail.x), std::max(64.f, avail.y - ctrlH));
        viewerWant = isz;
        ImVec2 o = ImGui::GetCursorScreenPos();
        if (viewerSRV) ImGui::Image((ImTextureID)(intptr_t)viewerSRV.Get(), isz); else ImGui::Dummy(isz);
        ImGui::SetCursorScreenPos(o); ImGui::InvisibleButton("orbit", isz, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        ImGuiIO& io = ImGui::GetIO();
        if (ImGui::IsItemActive()) { viewerYaw += io.MouseDelta.x * 0.01f; viewerPitch = std::clamp(viewerPitch + io.MouseDelta.y * 0.01f, -1.4f, 1.4f); }
        if (ImGui::IsItemHovered() && io.MouseWheel != 0) viewerDist = std::clamp(viewerDist * (io.MouseWheel > 0 ? 0.88f : 1.14f), 1.5f, 200.f);
        if (viewerFit) { viewerDist = (float)std::max({ f->sx, f->sy, f->sz, 2.0 }) * 1.6f + 3; viewerFit = false; }
        // camera
        V3 target{ -0.6, std::max(0.9, f->sy * 0.5), 0 };
        V3 eye{ target.x + std::sin(viewerYaw) * std::cos(viewerPitch) * viewerDist, target.y + std::sin(viewerPitch) * viewerDist, target.z - std::cos(viewerYaw) * std::cos(viewerPitch) * viewerDist };
        viewerEye = eye;
        XMVECTOR fwd = XMVector3Normalize(XMVectorSet((float)(target.x - eye.x), (float)(target.y - eye.y), (float)(target.z - eye.z), 0));
        viewerVP = XMMatrixLookToLH(XMVectorZero(), fwd, XMVectorSet(0, 1, 0, 0)) * XMMatrixPerspectiveFovLH(XMConvertToRadians(45), isz.x / isz.y, 0.05f, 600);
        // overlay: floor grid, size, player and morph ball for scale, collision boxes
        ImDrawList* dl = ImGui::GetWindowDrawList(); dl->PushClipRect(o, ImVec2(o.x + isz.x, o.y + isz.y), true);
        auto L = [&](V3 a, V3 b, ImU32 col, float th = 1.f) { ImVec2 p, q; bool ka, kb; ViewerProject(viewerVP, eye, o, isz, a, p, ka); ViewerProject(viewerVP, eye, o, isz, b, q, kb); if (ka && kb) dl->AddLine(p, q, col, th); };
        auto T = [&](V3 a, ImU32 col, const char* t) { ImVec2 p; bool k; ViewerProject(viewerVP, eye, o, isz, a, p, k); if (k) dl->AddText(p, col, t); };
        int R = (int)std::ceil(std::max({ f->sx, f->sz }) * 0.5) + 4;
        for (int k = -R; k <= R; k++) { ImU32 c = k == 0 ? IM_COL32(255, 255, 255, 70) : IM_COL32(255, 255, 255, 28); L({ (double)k, 0, (double)-R }, { (double)k, 0, (double)R }, c); L({ (double)-R, 0, (double)k }, { (double)R, 0, (double)k }, c); }
        double hx = f->sx * 0.5, hz = f->sz * 0.5;
        V3 lo{ -hx, 0, -hz }, hi{ hx, f->sy, hz };
        if (viewerBounds) { V3 q[8]; for (int i = 0; i < 8; i++) q[i] = { (i & 1) ? hi.x : lo.x, (i & 2) ? hi.y : lo.y, (i & 4) ? hi.z : lo.z };
            const int e[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
            for (auto& k : e) L(q[k[0]], q[k[1]], IM_COL32(120, 200, 255, 120)); }
        char b[64];
        snprintf(b, sizeof b, "%.2f", f->sx); T({ 0, 0, lo.z - 0.4 }, IM_COL32(150, 210, 255, 255), b);
        snprintf(b, sizeof b, "%.2f", f->sz); T({ hi.x + 0.3, 0, 0 }, IM_COL32(150, 210, 255, 255), b);
        L({ hi.x + 0.6, 0, lo.z }, { hi.x + 0.6, f->sy, lo.z }, IM_COL32(150, 210, 255, 200), 2);   // height ruler, a tick every block
        for (int k = 0; k <= (int)f->sy; k++) L({ hi.x + 0.45, (double)k, lo.z }, { hi.x + 0.75, (double)k, lo.z }, IM_COL32(150, 210, 255, 200));
        snprintf(b, sizeof b, "%.2f tall", f->sy); T({ hi.x + 0.8, f->sy, lo.z }, IM_COL32(150, 210, 255, 255), b);
        if (viewerPeople) {   // the player and the morph ball, at the sizes in the player rules
            const PlayerRules& pr = game.player; double sw = pr.width / 0.6, sh = pr.height / 1.8, rb = pr.ballSize * 0.5;
            double px = lo.x - 0.5 - std::max(0.5, pr.width * 0.75);   // legs, body, arms, head
            ImU32 pc = IM_COL32(255, 210, 120, 230);
            auto box = [&](V3 a, V3 c) { a = { px + (a.x - px) * sw, a.y * sh, a.z * sw }; c = { px + (c.x - px) * sw, c.y * sh, c.z * sw };
                V3 q[8]; for (int i = 0; i < 8; i++) q[i] = { (i & 1) ? c.x : a.x, (i & 2) ? c.y : a.y, (i & 4) ? c.z : a.z };
                const int e[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
                for (auto& k : e) L(q[k[0]], q[k[1]], pc, 1.5f); };
            box({ px - 0.25, 0, -0.12 }, { px - 0.02, 0.8, 0.12 }); box({ px + 0.02, 0, -0.12 }, { px + 0.25, 0.8, 0.12 });
            box({ px - 0.27, 0.8, -0.15 }, { px + 0.27, 1.4, 0.15 }); box({ px - 0.42, 0.75, -0.1 }, { px - 0.28, 1.4, 0.1 }); box({ px + 0.28, 0.75, -0.1 }, { px + 0.42, 1.4, 0.1 });
            box({ px - 0.2, 1.4, -0.2 }, { px + 0.2, 1.8, 0.2 });
            char pl[48]; snprintf(pl, sizeof pl, "Player %.2f", pr.height); T({ px - 0.4, pr.height + 0.25, 0 }, pc, pl);
            double bx = px - std::max(0.5, pr.width * 0.75) - rb - 0.3; ImU32 bc = IM_COL32(255, 140, 200, 230);   // the morph ball
            for (int k = 0; k < 32; k++) { double a0 = k * 6.2832 / 32, a1 = (k + 1) * 6.2832 / 32;
                L({ bx + std::cos(a0) * rb, rb + std::sin(a0) * rb, 0 }, { bx + std::cos(a1) * rb, rb + std::sin(a1) * rb, 0 }, bc, 1.5f);
                L({ bx, rb + std::sin(a0) * rb, std::cos(a0) * rb }, { bx, rb + std::sin(a1) * rb, std::cos(a1) * rb }, bc, 1.5f);
                L({ bx + std::cos(a0) * rb, rb, std::sin(a0) * rb }, { bx + std::cos(a1) * rb, rb, std::sin(a1) * rb }, bc, 1.5f); }
            char bl[48]; snprintf(bl, sizeof bl, "Morph ball %.2f", pr.ballSize); T({ bx - rb, rb * 2 + 0.25, 0 }, bc, bl);
        }
        if (viewerBoxes) {
            WorldObject vo; vo.model = viewerModel;
            for (const Box3& bx : objectBoxes(vo, *f, GpuModel(viewerModel).boxes)) {
                V3 q[8]; for (int i = 0; i < 8; i++) q[i] = { (i & 1) ? bx.hi.x : bx.lo.x, (i & 2) ? bx.hi.y : bx.lo.y, (i & 4) ? bx.hi.z : bx.lo.z };
                const int e[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
                for (auto& k : e) L(q[k[0]], q[k[1]], IM_COL32(255, 150, 60, 150));
            }
        }
        dl->AddText(ImVec2(o.x + 8, o.y + 6), IM_COL32(200, 200, 210, 200), "Drag to turn, wheel to zoom");
        dl->PopClipRect();
        // settings
        ImGui::Spacing();
        auto it = meshModels.find(viewerModel);
        if (it == meshModels.end()) viewerClip = -1;
        if (it != meshModels.end()) {
            MeshModel& m = it->second; bool ch_ = false;
            Hint("From %s. %d triangles, picture %d x %d.", m.source.c_str(), (int)m.triangles(), m.tw, m.th);
            double hgt = m.sy; Prop("Height (blocks)");
            if (ImGui::InputDouble("##h", &hgt, 0.25, 1, "%.2f") && hgt > 0.01 && m.hi.y > m.lo.y) { m.unitScale = hgt / (m.hi.y - m.lo.y); ch_ = true; }
            double us = m.unitScale; Prop("Blocks per file unit");
            if (ImGui::InputDouble("##us", &us, 0, 0, "%.4f") && us > 1e-5) { m.unitScale = us; ch_ = true; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Blockbench: 1/16 (16 pixels = 1 block). glTF: 1 (1 metre = 1 block).");
            if (ch_) { m.update(); SaveMesh(m); ModelChanged(m.name); }
            if (!m.clips.empty()) {   // animations from the file (FBX): play them here; doors use them in Play mode
                ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted("Animations:");
                for (int c = 0; c < (int)m.clips.size(); c++) {
                    ImGui::SameLine(); ImGui::PushID(c);
                    bool on = viewerClip == c;
                    if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
                    if (ImGui::Button((m.clips[c].name + " (" + std::to_string((int)std::lround(m.clips[c].length * 1000)) + " ms)").c_str())) { viewerClip = c; viewerTime = 0; viewerPlayId++; }
                    if (on) ImGui::PopStyleColor();
                    ImGui::PopID();
                }
                ImGui::SameLine(); ImGui::Checkbox("Loop", &viewerLoop);
                ImGui::SameLine(); if (ImGui::SmallButton("As imported")) { viewerClip = -1; viewerPlayId++; }
                if (viewerClip >= (int)m.clips.size()) viewerClip = -1;
                if (viewerClip >= 0) {   // this animation's speed, everywhere it is used
                    float sp = animBlends.speedOf(m.name, m.clips[viewerClip].name);
                    Prop(("Speed of \"" + m.clips[viewerClip].name + "\"").c_str());
                    if (ImGui::SliderFloat("##clipsp", &sp, 0.1f, 4.f, "x %.2f", ImGuiSliderFlags_Logarithmic)) { animBlends.setSpeed(m.name, m.clips[viewerClip].name, std::round(sp * 100) / 100); SaveAnimBlends(); }
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Faster or slower, everywhere this animation plays (doors, arm cannons...).\nx 1 = as it was made. Right-click: back to x 1.");
                    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) { animBlends.setSpeed(m.name, m.clips[viewerClip].name, 1.f); SaveAnimBlends(); }
                    ImGui::SameLine(); ImGui::TextDisabled("%.2f s", m.clips[viewerClip].length / std::max(0.01f, sp));
                }
                if (viewerClip >= 0) {
                    viewerTime += std::min(io.DeltaTime, 1.f / 30) * ClipSpeed(m.name, viewerClip); float L = std::max(0.001f, m.clips[viewerClip].length);
                    if (viewerTime > L) viewerTime = viewerLoop ? std::fmod(viewerTime, L) : L;
                }
                Hint("%d moving parts. Doors play \"open\" and \"close\"; arm cannons the clips set on their beam.", (int)m.parts.size());
                {   // how one animation turns into the next (like the first prototype)
                    ImGui::SeparatorText("Changing between animations");
                    BlendSettings b = animBlends.of(m.name), before = b;
                    int mode = (int)b.mode; const char* modes[] = { "Inertialization (smooth, keeps its swing)", "Crossfade (a mix)", "Cut (no blending)" };
                    Prop("Blend type"); ImGui::Combo("##bmode", &mode, modes, 3); b.mode = (BlendMode)mode;
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Inertialization: the parts keep moving the way they were and settle onto the new animation.\nStays smooth even when a new one starts in the middle of a change.\nCrossfade: a plain mix from the old to the new, along the curve.");
                    if (b.mode != BlendMode::Cut) { Prop("Blend time"); ImGui::SliderFloat("##btime", &b.time, 0.02f, 1.5f, "%.2f s"); }
                    if (b.mode == BlendMode::Crossfade) { int cv = (int)b.curve; const char* curves[] = { "Linear", "Ease in", "Ease out", "Smooth" }; Prop("Curve"); ImGui::Combo("##bcurve", &cv, curves, 4); b.curve = (BlendCurve)cv; }
                    if (!(b == before)) { animBlends.byModel[m.name] = b; SaveAnimBlends(); }
                    Hint("Press another animation (or As imported) to watch the change. Counts everywhere this model is used.");
                }
            }
        } else if (const BlockModel* bm = models.find(viewerModel)) Hint("Made of %d blocks. Block models are always 1 block per block; size objects in the Inspector.", bm->blockCount());
        ImGui::Checkbox("Player and morph ball", &viewerPeople); ImGui::SameLine(); ImGui::Checkbox("Collision boxes", &viewerBoxes); ImGui::SameLine(); ImGui::Checkbox("Size box", &viewerBounds);
        if (ImGui::Button("Place it")) StartPlacing(viewerModel);
        ImGui::SameLine(); if (ImGui::Button("Close")) viewerOpen = false;
        ImGui::End();
    }

void App::RenderViewer() {   // into its own picture, with simple light (no world around it)
        if (!viewerOpen || viewerWant.x < 16 || !ModelNamed(viewerModel)) return;
        int w = (int)viewerWant.x, h = (int)viewerWant.y;
        if (w != viewerW || h != viewerH) {
            if (viewerSRV) retired.push_back(viewerSRV);
            viewerW = w; viewerH = h;
            D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)w; d.Height = (UINT)h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
            ComPtr<ID3D11Texture2D> t; HR(dev->CreateTexture2D(&d, nullptr, &t)); viewerRTV.Reset(); viewerSRV.Reset();
            HR(dev->CreateRenderTargetView(t.Get(), nullptr, &viewerRTV)); HR(dev->CreateShaderResourceView(t.Get(), nullptr, &viewerSRV));
            d.Format = DXGI_FORMAT_D32_FLOAT; d.BindFlags = D3D11_BIND_DEPTH_STENCIL; ComPtr<ID3D11Texture2D> dt; HR(dev->CreateTexture2D(&d, nullptr, &dt)); viewerDSV.Reset(); HR(dev->CreateDepthStencilView(dt.Get(), nullptr, &viewerDSV));
        }
        const float bg[4] = { 0.36f, 0.40f, 0.46f, 1 };   // a light studio grey-blue, so dark models still stand out
        ctx->OMSetRenderTargets(1, viewerRTV.GetAddressOf(), viewerDSV.Get()); ctx->ClearRenderTargetView(viewerRTV.Get(), bg); ctx->ClearDepthStencilView(viewerDSV.Get(), D3D11_CLEAR_DEPTH, 1, 0);
        D3D11_VIEWPORT v{ 0, 0, (float)w, (float)h, 0, 1 }; ctx->RSSetViewports(1, &v);
        ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->RSSetState(rsCull.Get());
        PreviewCB pc{}; XMStoreFloat4x4((XMFLOAT4X4*)pc.vp, viewerVP);   // row_major in the shader, like the world pc.light[0] = -0.45f; pc.light[1] = 0.8f; pc.light[2] = -0.4f;
        ctx->UpdateSubresource(cbPreview.Get(), 0, nullptr, &pc, 0, 0);
        ctx->VSSetConstantBuffers(2, 1, cbPreview.GetAddressOf()); ctx->PSSetConstantBuffers(2, 1, cbPreview.GetAddressOf());
        ctx->VSSetConstantBuffers(1, 1, cbChunk.GetAddressOf());
        ctx->IASetInputLayout(layout.Get()); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vsPreview.Get(), nullptr, 0); ctx->PSSetShader(psPreview.Get(), nullptr, 0);
        ctx->PSSetShaderResources(0, 1, texArray.GetAddressOf()); ctx->PSSetShaderResources(14, 1, emitArray.GetAddressOf()); ctx->PSSetSamplers(0, 1, sampBlocks.GetAddressOf());
        WorldObject vo; vo.model = viewerModel;
        const ModelGpu* use = nullptr;
        auto it = meshModels.find(viewerModel);
        if (it != meshModels.end() && !it->second.parts.empty()) {   // the animation, this frame (blended into the next one)
            if (viewerModel != viewerBlendModel) { viewerBlend.reset(); viewerBlendModel = viewerModel; }
            float dt = std::min(ImGui::GetIO().DeltaTime, 1.f / 30);
            const PartPose& p = viewerBlend.update(it->second.pose(viewerClip, viewerTime), viewerPlayId, dt, animBlends.of(viewerModel));
            if (viewerClip >= 0 || viewerBlend.busy()) {
                const ModelGpu& base = GpuModel(viewerModel);
                UploadMeshVerts(viewerAnim, it->second, it->second.posedFrom(p)); viewerAnim.mesh = true; viewerAnim.tex = base.tex; use = &viewerAnim;
            }
        }
        DrawObject(vo, 0, viewerEye, use); DrawObject(vo, 1, viewerEye, use);
        ID3D11ShaderResourceView* none[10] = {}; ctx->PSSetShaderResources(0, 10, none);
    }
