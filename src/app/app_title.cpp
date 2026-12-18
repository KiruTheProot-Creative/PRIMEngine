// app_title.cpp : part of App (app.h) - the title screen (Legends of Teneram: Lightkeeper): the splash, the fog and light,
// the title blooming and burning in, the menu, and New Game burning the screen away. The layers come from titlescreen.h; here
// they become textures drawn with ImGui (behind its windows, so Options opens over the title), and the music plays.
#include "app.h"

static void TitleWrapCb(const ImDrawList*, const ImDrawCmd*) { g_app->ctx->PSSetSamplers(0, 1, g_app->sampLinear.GetAddressOf()); }   // (scrolling fog and grain: wrapped, smooth)
static void TitleFogCb(const ImDrawList*, const ImDrawCmd*) { g_app->TitleFogDraw(); }   // (the moving fog: its own shader, over the whole screen)
static void TitleAddCb(const ImDrawList*, const ImDrawCmd*) { const float f[4] = { 0, 0, 0, 0 }; g_app->ctx->OMSetBlendState(g_app->bsTitleAdd.Get(), f, 0xffffffff); }   // (light: added)

std::string App::TitleFontFile() {   // the project's font (fonts folder): the one picked, else the first there
        std::string dir = projectDir + "/fonts";
        if (!game.titleFont.empty()) return dir + "/" + game.titleFont;
        std::vector<std::string> names;
        for (const VfsEntry& e : vfsList(dir)) if (!e.dir) { std::string x = Lower(fs::u8path(e.name).extension().u8string()); if (x == ".otf" || x == ".ttf") names.push_back(e.name); }
        std::sort(names.begin(), names.end());
        return names.empty() ? "" : dir + "/" + names[0];
    }

std::string App::TitleMusicFile() {   // the title's music (sounds folder): the one picked, else one called "menu..." or "title..."
        if (!game.titleMusic.empty()) return game.titleMusic;
        std::vector<std::string> names;
        for (const VfsEntry& e : vfsList(SoundsDir())) if (!e.dir) { std::string n = Lower(e.name); if (n.rfind("menu", 0) == 0 || n.rfind("title", 0) == 0) names.push_back(e.name); }
        std::sort(names.begin(), names.end());
        return names.empty() ? "" : names[0];
    }

bool App::TitleSeen() { std::string d; return vfsRead(SavesRoot() + "/title_seen.txt", d); }
void App::MarkTitleSeen() {
        std::error_code ec; fs::create_directories(fs::u8path(SavesRoot()), ec);
        std::ofstream(fs::u8path(SavesRoot() + "/title_seen.txt")) << "the splash was watched once: any key skips it now\n";
    }

bool App::TitleFontReady() {   // the game's font (the project's fonts folder; else the engine's)
        if (titleFontOk) return true;
        std::string f = TitleFontFile(), bytes;
        if (f.empty() || !vfsRead(f, bytes)) {
            if (!titleFontTold) { Toast("The title screen's font: put a .otf or .ttf in the project's fonts folder (the engine's font for now)"); titleFontTold = true; }
            vfsRead(ExeDir() + "assets\\fonts\\Barlow-Medium.ttf", bytes);
        }
        titleFontOk = titleFont.loadBytes(std::vector<uint8_t>(bytes.begin(), bytes.end()));
        return titleFontOk;
    }

bool App::TitleArtReady() {   // the pictures, made for this screen size (again when the window changes size)
        int W = std::max(16, cw), H = std::max(16, ch);   // (the window's inside: what ImGui's display size becomes)
        double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        if (!titleTex.empty() && titleArt.screenW == W && titleArt.screenH == H) return true;
        if (!titleTex.empty() && now - titleSizeAt < 0.25) return true;   // (being resized: the old ones stretched, until it settles)
        titleSizeAt = now;
        if (!TitleFontReady()) return false;
        TitleTexts tx; tx.splash1 = game.titleSplash1; tx.splash2 = game.titleSplash2; tx.franchise = game.titleFranchise; tx.title = game.titleName;
        tx.buttons.clear(); titleButtons.clear();
        if (TitleHasSave()) { tx.buttons.push_back("CONTINUE"); titleButtons.push_back(TitleBtn::Continue); }
        tx.buttons.push_back("NEW GAME"); titleButtons.push_back(TitleBtn::NewGame);
        tx.buttons.push_back("OPTIONS"); titleButtons.push_back(TitleBtn::Options);
        tx.buttons.push_back("QUIT"); titleButtons.push_back(TitleBtn::Quit);
        { SlowTimer st{ this, "the title screen's pictures" }; if (!makeTitleArt(titleFont, tx, W, H, titleArt)) return false; }
        titleTex.clear();
        for (const Rgba& p : titleArt.pics) {
            D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)std::max(1, p.w); d.Height = (UINT)std::max(1, p.h); d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE; d.Usage = D3D11_USAGE_IMMUTABLE;
            uint32_t blank = 0; D3D11_SUBRESOURCE_DATA sd{ p.px.empty() ? (const void*)&blank : p.px.data(), (UINT)std::max(1, p.w) * 4, 0 };
            ComPtr<ID3D11Texture2D> t; ComPtr<ID3D11ShaderResourceView> v;
            if (FAILED(dev->CreateTexture2D(&d, &sd, &t)) || FAILED(dev->CreateShaderResourceView(t.Get(), nullptr, &v))) { titleTex.clear(); return false; }
            titleTex.push_back(v);
        }
        auto dynTex = [&](int w, int h, ComPtr<ID3D11Texture2D>& t, ComPtr<ID3D11ShaderResourceView>& v) {
            D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)w; d.Height = (UINT)h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1;
            d.BindFlags = D3D11_BIND_SHADER_RESOURCE; d.Usage = D3D11_USAGE_DYNAMIC; d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            t.Reset(); v.Reset(); return SUCCEEDED(dev->CreateTexture2D(&d, nullptr, &t)) && SUCCEEDED(dev->CreateShaderResourceView(t.Get(), nullptr, &v));
        };
        const Rgba& word = titleArt.pics[TitleArt::Title];
        dynTex(std::max(1, word.w), std::max(1, word.h), titleNowTx, titleNowSRV); titleWordField = wordBurnField(word.w, word.h, 5);
        dynTex(TITLE_BURN_W, TITLE_BURN_H, titleBurnTx, titleBurnSRV); if (titleScreenField.empty()) titleScreenField = screenBurnField(TITLE_BURN_W, TITLE_BURN_H, 3);
        if (!bsTitleAdd) {
            D3D11_BLEND_DESC bd{}; auto& rt = bd.RenderTarget[0]; rt.BlendEnable = TRUE; rt.SrcBlend = D3D11_BLEND_SRC_ALPHA; rt.DestBlend = D3D11_BLEND_ONE; rt.BlendOp = D3D11_BLEND_OP_ADD;
            rt.SrcBlendAlpha = D3D11_BLEND_ZERO; rt.DestBlendAlpha = D3D11_BLEND_ONE; rt.BlendOpAlpha = D3D11_BLEND_OP_ADD; rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
            dev->CreateBlendState(&bd, &bsTitleAdd);
        }
        return true;
    }

void App::TitleUpload(ID3D11Texture2D* t, const Rgba& img) {
        if (!t || img.w <= 0) return; D3D11_MAPPED_SUBRESOURCE m;
        if (FAILED(ctx->Map(t, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return;
        for (int y = 0; y < img.h; y++) std::memcpy((uint8_t*)m.pData + (size_t)y * m.RowPitch, img.at(0, y), (size_t)img.w * 4);
        ctx->Unmap(t, 0);
    }

void App::TitleMusicStart(float from) {   // the theme from `from` seconds; at its end it goes on from the loop point (straight into the theme again)
        TitleMusicStop();
        std::string f = TitleMusicFile(); if (f.empty() || !audioOk) return;
        titleWav = LoadSound(f); if (!titleWav || titleWav->samples.empty() || titleWav->channels <= 0) { titleWav.reset(); return; }
        const WavData& w = *titleWav; titleS.times.musicLength = w.seconds();
        WAVEFORMATEX fmt{}; fmt.wFormatTag = WAVE_FORMAT_IEEE_FLOAT; fmt.nChannels = (WORD)w.channels; fmt.nSamplesPerSec = (DWORD)w.rate; fmt.wBitsPerSample = 32;
        fmt.nBlockAlign = (WORD)(4 * w.channels); fmt.nAvgBytesPerSec = fmt.nSamplesPerSec * fmt.nBlockAlign;
        XAUDIO2_SEND_DESCRIPTOR sd{ 0, (IXAudio2Voice*)master }; XAUDIO2_VOICE_SENDS sends{ 1, &sd };
        if (FAILED(xa->CreateSourceVoice(&titleVoice, &fmt, 0, 2.f, nullptr, &sends))) { titleVoice = nullptr; return; }
        UINT32 frames = (UINT32)(w.samples.size() / w.channels);
        UINT32 at = (UINT32)std::clamp((double)from * w.rate, 0.0, (double)frames - 1), lb = (UINT32)std::clamp((double)game.titleLoop * w.rate, 0.0, (double)frames - 2);
        XAUDIO2_BUFFER a{}; a.AudioBytes = (UINT32)(w.samples.size() * 4); a.pAudioData = (const BYTE*)w.samples.data(); a.PlayBegin = at; a.PlayLength = frames - at;
        bool looped = false;
        if (const mc::MusicLoop* L = musicLoops.find(f); L && L->on) {   // loop points from the Audio editor: the intro once, then the loop round and round (its seam crossfaded)
            mc::LoopFrames lf; titleBaked = BakedLoop(f, titleWav, *L, lf);
            if (titleBaked && lf.ok && SubmitLoop(titleVoice, w, *titleBaked, lf, at)) { looped = true; titleS.times.loopTo = L->loopStart; }
            else { titleVoice->FlushSourceBuffers(); titleBaked.reset(); }
        }
        if (!looped) {
            XAUDIO2_BUFFER b = a; b.Flags = XAUDIO2_END_OF_STREAM; b.PlayBegin = lb; b.PlayLength = frames - lb; b.LoopBegin = lb; b.LoopLength = frames - lb; b.LoopCount = XAUDIO2_LOOP_INFINITE;
            titleVoice->SubmitSourceBuffer(&a); titleVoice->SubmitSourceBuffer(&b);
        }
        titleVoice->SetVolume(CatVolume(SND_MUSIC)); titleVoice->Start();
    }
void App::TitleMusicStop() { if (titleVoice) { titleVoice->Stop(); titleVoice->DestroyVoice(); titleVoice = nullptr; } }

void App::OpenTitle(bool fromEditor) {
        if (playMode) { SaveJourney(nullptr); StopPlay(false); }   // (the journey saved first)
        flow = TitleStep::None; flowLeaving = false; flowGo = -1;   // (a built game: back to its title, not closed)
        if (captured) Capture(false);
        StopMusic(0.2f);
        titleOn = true; titleFromEditor = fromEditor; showSettings = false;
        titleS = TitleState{}; titleS.times.timeTo(game.titleBloom, game.titleBurnIn, game.titleMenuIn); titleS.times.loopTo = game.titleLoop; titleS.skippable = TitleSeen();
        titleFontOk = false; titleTex.clear();   // (the font and texts may have changed in the editor)
        if (!TitleArtReady()) { titleOn = false; Toast("The title screen couldn't be made (its font?)"); return; }
        titleS.selected = 0; for (size_t i = 0; i < titleButtons.size(); i++) if (titleButtons[i] == TitleBtn::Continue) titleS.selected = (int)i;   // (a save: Continue first)
        if (titleS.selected == 0) for (size_t i = 0; i < titleButtons.size(); i++) if (titleButtons[i] == TitleBtn::NewGame) { titleS.selected = (int)i; break; }
        TitleMusicStart(0);
    }

void App::CloseTitle() {   // (its textures kept one frame more: the frame that closes it has already drawn with them - freeing them now crashed New Game)
        titleOn = false; TitleMusicStop(); titleWav.reset(); titleBaked.reset();
        for (auto& v : titleTex) titleOld.push_back(v);
        titleOld.push_back(titleNowSRV); titleOld.push_back(titleNowTx); titleOld.push_back(titleBurnSRV); titleOld.push_back(titleBurnTx);
        titleTex.clear(); titleNowSRV.Reset(); titleNowTx.Reset(); titleBurnSRV.Reset(); titleBurnTx.Reset();
    }

bool App::TitleFogReady() {   // the fog's shader, made the first time the title shows
        if (psTitleFog) return true;
        if (titleFogTried) return false;
        titleFogTried = true;
        std::string src = ReadShader("title.hlsl"), err;
        ComPtr<ID3DBlob> v = CompileRaw(src, "VS_TitleFog", "vs_5_0", &err), p; if (v) p = CompileRaw(src, "PS_TitleFog", "ps_5_0", &err);
        if (!v || !p || FAILED(dev->CreateVertexShader(v->GetBufferPointer(), v->GetBufferSize(), nullptr, &vsTitleFog)) || FAILED(dev->CreatePixelShader(p->GetBufferPointer(), p->GetBufferSize(), nullptr, &psTitleFog))) {
            Toast("The title's fog shader didn't build: " + err.substr(0, 200)); psTitleFog.Reset(); return false;
        }
        D3D11_BUFFER_DESC bd{}; bd.ByteWidth = 32; bd.Usage = D3D11_USAGE_DYNAMIC; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (FAILED(dev->CreateBuffer(&bd, nullptr, &cbTitle))) { psTitleFog.Reset(); return false; }
        return true;
    }

void App::TitleFogDraw() {   // (inside ImGui's drawing: the state goes back to ImGui's right after)
        ID3D11ShaderResourceView* noise = fogNoise ? fogNoise : (titleTex.empty() ? nullptr : titleTex[TitleArt::Noise].Get());   // (the loading screen: the pause art's noise)
        if (!psTitleFog || !cbTitle || !noise) return;
        D3D11_MAPPED_SUBRESOURCE m;
        if (SUCCEEDED(ctx->Map(cbTitle.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
            float c[8] = { titleFogNow[0], titleFogNow[1], titleFogNow[2], 0, (float)cw, (float)ch, 0, 0 };
            std::memcpy(m.pData, c, sizeof c); ctx->Unmap(cbTitle.Get(), 0);
        }
        ctx->IASetInputLayout(nullptr); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vsTitleFog.Get(), nullptr, 0); ctx->PSSetShader(psTitleFog.Get(), nullptr, 0);
        ctx->PSSetConstantBuffers(0, 1, cbTitle.GetAddressOf()); ctx->PSSetShaderResources(0, 1, &noise); ctx->PSSetSamplers(0, 1, sampLinear.GetAddressOf());
        const float f[4] = { 0, 0, 0, 0 }; ctx->OMSetBlendState(bsOff.Get(), f, 0xffffffff);
        D3D11_RECT all{ 0, 0, cw, ch }; ctx->RSSetScissorRects(1, &all);   // (ImGui sets the scissor only for its own drawing: whatever it last was would cut the fog)
        D3D11_VIEWPORT vp{ 0, 0, (float)cw, (float)ch, 0, 1 }; ctx->RSSetViewports(1, &vp);
        ctx->Draw(3, 0);
    }

void App::TitleChoose(int i) {
        if (i < 0 || i >= (int)titleButtons.size() || titleS.leaving) return;
        if (!titleS.introDone()) return;
        UiSnd(&PlayerSounds::titleConfirm, &PlayerSounds::uiClick);
        switch (titleButtons[i]) {
        case TitleBtn::NewGame: FlowNewGame(-1); break;   // (brightness, the name, the talent; then it burns away into the game)
        case TitleBtn::Continue: FlowOpen(TitleStep::Files); break;
        case TitleBtn::Options: OpenOptions(); break;
        case TitleBtn::Quit: if (gameOnly) PostMessageA(hwnd, WM_CLOSE, 0, 0); else CloseTitle(); break;   // (the editor: back to it)
        }
    }

void App::TitleKey(WPARAM k, bool repeat) {
        if (optOn) { OptionsKey(k, repeat); return; }   // (Options open over it)
        if (titleS.leaving) return;
        if (FlowKey(k, repeat)) return;   // (New Game's and Continue's screens)
        if (!titleS.introDone()) {
            if (k == VK_ESCAPE && !gameOnly) { CloseTitle(); return; }   // (the editor: never mind)
            if (titleS.skippable && !repeat) { titleS.skip(); TitleMusicStart(titleS.musicT); }   // (seen once: any key goes to the finished title)
            return;
        }
        int n = (int)titleButtons.size(); if (n == 0) return;
        if (k == VK_UP || k == 'W') { titleS.selected = (titleS.selected + n - 1) % n; UiSnd(&PlayerSounds::titleMove, &PlayerSounds::uiHover); }
        else if (k == VK_DOWN || k == 'S') { titleS.selected = (titleS.selected + 1) % n; UiSnd(&PlayerSounds::titleMove, &PlayerSounds::uiHover); }
        else if ((k == VK_RETURN || k == VK_SPACE || k == 'E') && !repeat) TitleChoose(titleS.selected);
        else if (k == VK_ESCAPE && !repeat) { UiSnd(&PlayerSounds::titleBack, &PlayerSounds::uiBack); if (!gameOnly) CloseTitle(); }
    }

void App::TitleFrame(float dt) {
        if (!TitleArtReady()) { CloseTitle(); return; }
        bool wasDone = titleS.introDone();
        titleS.update(std::min(dt, 0.1f));
        if (!wasDone && titleS.introDone() && !titleS.skippable) MarkTitleSeen();   // (watched once whole: any key skips it from now on)
        if (titleVoice) titleVoice->SetVolume(CatVolume(SND_MUSIC) * (1 - titleS.burn()));   // (New Game: the music goes with the screen)
        // the mouse: pointing picks a button, a click chooses it
        const float s = titleArt.scale, cx = titleArt.screenW * 0.5f; ImGuiIO& io = ImGui::GetIO();
        if (titleS.introDone() && !titleS.leaving && !optOn && flow == TitleStep::None && !io.WantCaptureMouse) {
            for (int i = 0; i < (int)titleButtons.size(); i++) {
                const Rgba& p = titleArt.pics[TitleArt::ButtonFirst + 2 * i]; float y = (680 + 60.f * i) * s, hw = p.w * 0.5f + 20 * s;
                bool over = io.MousePos.x > cx - hw && io.MousePos.x < cx + hw && io.MousePos.y > y - 26 * s && io.MousePos.y < y + 26 * s;
                if (over && (io.MouseDelta.x != 0 || io.MouseDelta.y != 0) && titleS.selected != i) { titleS.selected = i; UiSnd(&PlayerSounds::titleMove, &PlayerSounds::uiHover); }
                if (over && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) TitleChoose(i);
            }
        }
        if (!titleOn) return;   // (Quit in the editor: closed)
        // the layers
        ImDrawList* dl = ImGui::GetBackgroundDrawList(); bool fogOk = TitleFogReady();
        float ti = (titleS.t - titleS.times.titleIn) / titleS.times.titleLen; bool burning = ti > 0 && ti < 1;
        if (burning) { burnIn(titleArt.pics[TitleArt::Title], ti, titleWordField, titleNowPx); TitleUpload(titleNowTx.Get(), titleNowPx); }
        dl->AddCallback(TitleWrapCb, nullptr); bool add = false;
        for (const TitleQuad& q : titleFrame(titleArt, titleS)) {
            if (q.pic == TitleArt::FogPass) {
                titleFogNow[0] = q.time; titleFogNow[1] = q.fog; titleFogNow[2] = q.light; fogNoise = nullptr;
                if (fogOk) { dl->AddCallback(TitleFogCb, nullptr); dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr); dl->AddCallback(TitleWrapCb, nullptr); add = false; }
                else dl->AddRectFilled(ImVec2(0, 0), io.DisplaySize, IM_COL32(6, 6, 7, 255));   // (no shader: dark, at least)
                continue;
            }
            if (q.pic < 0 || q.pic >= (int)titleTex.size()) continue;
            if ((optOn || flow != TitleStep::None) && q.pic != TitleArt::Vignette && q.pic != TitleArt::Grain) continue;   // (Options or the new game's screens: the fog and its light stay, the title's words make room)
            if (q.add != add) {
                if (q.add) dl->AddCallback(TitleAddCb, nullptr); else { dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr); dl->AddCallback(TitleWrapCb, nullptr); }
                add = q.add;
            }
            ID3D11ShaderResourceView* v = q.pic == TitleArt::Title && burning ? titleNowSRV.Get() : titleTex[q.pic].Get();
            dl->AddImageQuad((ImTextureID)(intptr_t)v, ImVec2(q.x[0], q.y[0]), ImVec2(q.x[1], q.y[1]), ImVec2(q.x[2], q.y[2]), ImVec2(q.x[3], q.y[3]),
                ImVec2(q.u[0], q.v[0]), ImVec2(q.u[1], q.v[1]), ImVec2(q.u[2], q.v[2]), ImVec2(q.u[3], q.v[3]), (ImU32)q.col);
        }
        dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
        FlowDraw(dl, std::min(dt, 0.1f));   // (New Game's and Continue's screens, over the fog: they burn away with it)
        if (titleS.leaving) {   // New Game: the screen burns away, then black
            float b = titleS.burn();
            if (b < 1) { burnMask(b, titleScreenField, TITLE_BURN_W, TITLE_BURN_H, titleBurnPx); TitleUpload(titleBurnTx.Get(), titleBurnPx); dl->AddImage((ImTextureID)(intptr_t)titleBurnSRV.Get(), ImVec2(0, 0), io.DisplaySize); }
            else dl->AddRectFilled(ImVec2(0, 0), io.DisplaySize, IM_COL32(0, 0, 0, 255));
            if (titleS.finished()) { CloseTitle(); titleBlackIn = 1; StartPlay(); FlowAfterStart(); }   // (the opening cutscene goes here once there is a story; for now: into the game, out of black)
        }
    }

void App::TitleBlackFade(float dt) {   // after New Game: the game comes up out of black
        if (titleBlackIn <= 0) return;
        titleBlackIn = std::max(0.f, titleBlackIn - dt / 1.4f); float a = titleBlackIn * titleBlackIn * (3 - 2 * titleBlackIn);
        ImGui::GetForegroundDrawList()->AddRectFilled(ImVec2(0, 0), ImGui::GetIO().DisplaySize, IM_COL32(0, 0, 0, (int)(a * 255)));
    }

// ---------------------------------------------------------------- the screens' sounds
void App::UiSnd(SoundSet PlayerSounds::* own, SoundSet PlayerSounds::* every) {   // a screen's sound: its own, else every menu's
        SoundSet& o = playerSounds.*own; SoundSet& set = o.empty() && every ? playerSounds.*every : o;
        if (!set.empty()) PlaySoundIn(SND_MENUS, set);
    }

void App::ScreenSoundsWatch() {   // each frame: the HUD's prompts and low health (the menus play theirs as they are used)
        if (playMode) {
            float f = playRules.maxHealth > 0 ? play.health / playRules.maxHealth : 1;
            if (f < 0.25f && healthFracWas >= 0.25f && play.health > 0) UiSnd(&PlayerSounds::hudLowHealth);
            healthFracWas = f;
            if (hudPromptNow && !hudPromptWas) UiSnd(&PlayerSounds::hudPrompt);
            hudPromptWas = hudPromptNow;
        } else { healthFracWas = 1; hudPromptWas = false; }
        hudPromptNow = false;
    }

// ---------------------------------------------------------------- the pause menu
bool App::PauseArtReady() {
        int W = std::max(16, cw), H = std::max(16, ch);
        if (!pauseTex.empty() && pauseArt.screenW == W && pauseArt.screenH == H) return true;
        if (!TitleFontReady()) return false;
        TitleTexts tx; tx.title = "PAUSED"; tx.franchise = game.titleFranchise; tx.buttons.clear(); pauseButtons.clear();
        tx.buttons.push_back("RESUME"); pauseButtons.push_back(PauseBtn::Resume);
        tx.buttons.push_back("OPTIONS"); pauseButtons.push_back(PauseBtn::Options);
        tx.buttons.push_back(gameOnly ? (game.titleScreen ? "QUIT TO TITLE" : "QUIT") : "BACK TO THE EDITOR"); pauseButtons.push_back(PauseBtn::Quit);
        if (!makeTitleArt(titleFont, tx, W, H, pauseArt)) return false;
        for (auto& v : pauseTex) titleOld.push_back(v);   // (this frame may still draw with the old ones)
        pauseTex.clear();
        for (const Rgba& p : pauseArt.pics) {
            D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)std::max(1, p.w); d.Height = (UINT)std::max(1, p.h); d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE; d.Usage = D3D11_USAGE_IMMUTABLE;
            uint32_t blank = 0; D3D11_SUBRESOURCE_DATA sd{ p.px.empty() ? (const void*)&blank : p.px.data(), (UINT)std::max(1, p.w) * 4, 0 };
            ComPtr<ID3D11Texture2D> t; ComPtr<ID3D11ShaderResourceView> v;
            if (FAILED(dev->CreateTexture2D(&d, &sd, &t)) || FAILED(dev->CreateShaderResourceView(t.Get(), nullptr, &v))) { pauseTex.clear(); return false; }
            pauseTex.push_back(v);
        }
        return true;
    }

void App::PauseMenu(float dt) {   // paused in play: the game dimmed, PAUSED, the buttons (Options opens over it)
        if (!playMode || !paused || menuOn) { pauseFade = 0; return; }
        if (!PauseArtReady()) { PausedNote(ImGui::GetForegroundDrawList()); return; }
        if (pauseFade == 0) pauseSel = 0;
        pauseFade = std::min(1.f, pauseFade + dt * 7);
        int n = (int)pauseButtons.size(); pauseSel = std::clamp(pauseSel, 0, std::max(0, n - 1));
        for (int i = 0; i < 8; i++) pauseHover[i] += ((i == pauseSel ? 1.f : 0.f) - pauseHover[i]) * std::min(1.f, dt * 12);
        ImGuiIO& io = ImGui::GetIO(); const float s = pauseArt.scale, cx = pauseArt.screenW * 0.5f;
        if (!optOn && !io.WantCaptureMouse) for (int i = 0; i < n; i++) {
            const Rgba& p = pauseArt.pics[TitleArt::ButtonFirst + 2 * i]; float y = pauseButtonY(pauseArt, i), hw = p.w * 0.5f + 20 * s;
            bool over = io.MousePos.x > cx - hw && io.MousePos.x < cx + hw && io.MousePos.y > y - 26 * s && io.MousePos.y < y + 26 * s;
            if (over && (io.MouseDelta.x != 0 || io.MouseDelta.y != 0) && pauseSel != i) { pauseSel = i; UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); }
            if (over && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) { PauseChoose(i); if (!playMode || !paused) return; }
        }
        ImDrawList* dl = ImGui::GetBackgroundDrawList(); bool add = false;
        for (const TitleQuad& q : pauseFrame(pauseArt, pauseHover, pauseFade)) {
            if (q.pic < 0 || q.pic >= (int)pauseTex.size()) continue;
            if (optOn && q.pic != TitleArt::Dot && q.pic != TitleArt::Vignette) break;   // (Options open: only the game dimmed behind it)
            if (q.add != add) { if (q.add) dl->AddCallback(TitleAddCb, nullptr); else dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr); add = q.add; }
            dl->AddImageQuad((ImTextureID)(intptr_t)pauseTex[q.pic].Get(), ImVec2(q.x[0], q.y[0]), ImVec2(q.x[1], q.y[1]), ImVec2(q.x[2], q.y[2]), ImVec2(q.x[3], q.y[3]),
                ImVec2(q.u[0], q.v[0]), ImVec2(q.u[1], q.v[1]), ImVec2(q.u[2], q.v[2]), ImVec2(q.u[3], q.v[3]), (ImU32)q.col);
        }
        if (add) dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
    }

bool App::PauseKey(WPARAM k, bool repeat) {   // the pause menu's keys (Esc stays the game's: back into it)
        if (!playMode || !paused || optOn || menuOn || pauseButtons.empty()) return false;
        int n = (int)pauseButtons.size();
        if (k == VK_UP || k == 'W') { pauseSel = (pauseSel + n - 1) % n; UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); return true; }
        if (k == VK_DOWN || k == 'S') { pauseSel = (pauseSel + 1) % n; UiSnd(&PlayerSounds::pauseMove, &PlayerSounds::uiHover); return true; }
        if ((k == VK_RETURN || k == VK_SPACE || k == 'E') && !repeat) { PauseChoose(pauseSel); return true; }
        return false;
    }

void App::PauseChoose(int i) {
        if (i < 0 || i >= (int)pauseButtons.size()) return;
        UiSnd(&PlayerSounds::pauseConfirm, &PlayerSounds::uiClick);
        switch (pauseButtons[i]) {
        case PauseBtn::Resume: paused = false; Capture(true); GameSnd(&PlayerSounds::menuClose); break;
        case PauseBtn::Options: OpenOptions(); break;
        case PauseBtn::Quit:
            SaveJourney(nullptr);
            if (!gameOnly) StopPlay();
            else if (game.titleScreen) OpenTitle(false);
            else PostMessageA(hwnd, WM_CLOSE, 0, 0);
            break;
        }
    }

// ---------------------------------------------------------------- the Screens window
void App::ScreensEditor() {   // each screen's sounds (more of each screen comes here later: texts, timing, the look)
        if (!screensOpen) return;
        const ImGuiViewport* mv = ImGui::GetMainViewport(); float ui = settings.uiScale;
        ImGui::SetNextWindowSize(ImVec2(mv->WorkSize.x * 0.5f, mv->WorkSize.y * 0.7f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImVec2(mv->WorkPos.x + mv->WorkSize.x * 0.5f, mv->WorkPos.y + mv->WorkSize.y * 0.5f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
        if (focusScreens) { ImGui::SetNextWindowFocus(); focusScreens = false; }
        if (!ImGui::Begin("Screens", &screensOpen)) { ImGui::End(); return; }
        bool ch = false;
        ImGui::BeginChild("pages", ImVec2(170 * ui, 0), ImGuiChildFlags_Borders);
        for (int p = 0; p < SCREEN_PAGES; p++) {
            if (p == ScreenEveryMenu) ImGui::Separator();
            if (ImGui::Selectable(screenPageName(p), screensPage == p)) screensPage = p;
        }
        ImGui::EndChild(); ImGui::SameLine();
        ImGui::BeginChild("page");
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.85f, 1, 1)); ImGui::SeparatorText(screenPageName(screensPage)); ImGui::PopStyleColor();
        switch (screensPage) {
        case ScreenTitle: if (ImGui::Button("Show the title screen")) OpenTitle(true); ImGui::SameLine(); ImGui::TextDisabled("(its texts, font and music: Game settings)"); break;
        case ScreenPause: Hint("Play (F5) and press Esc. Its buttons: arrow keys or W / S, Enter, or the mouse."); break;
        case ScreenOptions: Hint("The Options menu, from the title screen or the pause menu."); break;
        case ScreenHud: Hint("While playing: health, stamina and mana, the minimap and quest, lock-on and the finisher prompt (stamina and mana: Player > Body and movement; the quest: the event actions \"set the quest\", \"point the quest marker at\", \"finish the quest\")."); break;
        case ScreenEveryMenu: Hint("Used by every screen that has none of its own for moving, choosing and going back."); break;
        case ScreenDialogue: Hint("Talking to an NPC (Use in front of them, in play): a sound for every letter as it appears (spaces and punctuation have none; at most every second letter), pressing on to the next box, picking an answer. Moving between answers uses Every menu's."); break;
        }
        ImGui::Spacing();
        for (const GameSoundSlot& g : gameSoundSlots()) {
            if (g.screen != screensPage) continue;
            ImGui::PushID(g.key);
            ImGui::TextUnformatted(g.label);
            bool own = !(playerSounds.*g.set).empty();
            if (!own && screensPage != ScreenEveryMenu && (g.set == &PlayerSounds::titleMove || g.set == &PlayerSounds::pauseMove || g.set == &PlayerSounds::optionsMove)) { ImGui::SameLine(); ImGui::TextDisabled("(none: every menu's)"); }
            else if (!own && (g.set == &PlayerSounds::titleConfirm || g.set == &PlayerSounds::pauseConfirm || g.set == &PlayerSounds::optionsConfirm || g.set == &PlayerSounds::titleBack || g.set == &PlayerSounds::pauseBack || g.set == &PlayerSounds::optionsBack)) { ImGui::SameLine(); ImGui::TextDisabled("(none: every menu's)"); }
            ch |= SoundSetEdit(g.key, playerSounds.*g.set);
            ImGui::Spacing(); ImGui::PopID();
        }
        Hint("Each can have several sounds: a random one plays (never the same twice in a row). The sounds are in the project's sounds folder (Player > Sounds: Import sounds...).");
        ImGui::EndChild();
        ImGui::End();
        if (ch) SavePlayerSounds();
    }
