// app_echo.cpp : part of App (app.h) - the sounds of the animations' frames (clipsounds.h), and echo and reverb from the world (roomsound.h)
#include "app.h"
#include "../core/unzip.h"
#include <xapo.h>

// ---------------------------------------------------------------- the reverb inside XAudio2: an effect on a mix of its own
class RoomEffect : public IXAPO {
public:
    void Aim(const RoomSound& s) { std::lock_guard<std::mutex> lk(mx); next = s; fresh = true; }
    STDMETHOD(QueryInterface)(REFIID id, void** out) override { if (!out) return E_POINTER; if (id == __uuidof(IXAPO) || id == __uuidof(IUnknown)) { *out = static_cast<IXAPO*>(this); AddRef(); return S_OK; } *out = nullptr; return E_NOINTERFACE; }
    STDMETHOD_(ULONG, AddRef)() override { return ++refs; }
    STDMETHOD_(ULONG, Release)() override { const ULONG n = --refs; if (!n) delete this; return n; }
    STDMETHOD(GetRegistrationProperties)(XAPO_REGISTRATION_PROPERTIES** out) override {
        if (!out) return E_POINTER; auto* p = (XAPO_REGISTRATION_PROPERTIES*)CoTaskMemAlloc(sizeof(XAPO_REGISTRATION_PROPERTIES)); if (!p) return E_OUTOFMEMORY; ZeroMemory(p, sizeof *p);
        wcscpy_s(p->FriendlyName, L"Room"); p->MajorVersion = 1; p->Flags = XAPO_FLAG_CHANNELS_MUST_MATCH | XAPO_FLAG_FRAMERATE_MUST_MATCH | XAPO_FLAG_BITSPERSAMPLE_MUST_MATCH | XAPO_FLAG_BUFFERCOUNT_MUST_MATCH | XAPO_FLAG_INPLACE_SUPPORTED;
        p->MinInputBufferCount = p->MaxInputBufferCount = p->MinOutputBufferCount = p->MaxOutputBufferCount = 1; *out = p; return S_OK; }
    STDMETHOD(IsInputFormatSupported)(const WAVEFORMATEX*, const WAVEFORMATEX* f, WAVEFORMATEX**) override { return Fits(f); }
    STDMETHOD(IsOutputFormatSupported)(const WAVEFORMATEX*, const WAVEFORMATEX* f, WAVEFORMATEX**) override { return Fits(f); }
    STDMETHOD(Initialize)(const void*, UINT32) override { return S_OK; }
    STDMETHOD_(void, Reset)() override { room.clear(); }
    STDMETHOD(LockForProcess)(UINT32 ni, const XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS* in, UINT32 no, const XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS*) override { if (ni != 1 || no != 1 || !in || FAILED(Fits(in[0].pFormat))) return E_INVALIDARG; room.start((float)in[0].pFormat->nSamplesPerSec); return S_OK; }
    STDMETHOD_(void, UnlockForProcess)() override {}
    STDMETHOD_(void, Process)(UINT32, const XAPO_PROCESS_BUFFER_PARAMETERS* in, UINT32, XAPO_PROCESS_BUFFER_PARAMETERS* out, BOOL) override {   // (XAudio2's own thread: never waits for the game)
        if (mx.try_lock()) { if (fresh) { room.aim(next); fresh = false; } mx.unlock(); }
        room.run(in[0].BufferFlags == XAPO_BUFFER_SILENT ? nullptr : (const float*)in[0].pBuffer, (float*)out[0].pBuffer, (int)in[0].ValidFrameCount);
        out[0].ValidFrameCount = in[0].ValidFrameCount; out[0].BufferFlags = XAPO_BUFFER_VALID; }   // (it rings on after the last sound)
    STDMETHOD_(UINT32, CalcInputFrames)(UINT32 n) override { return n; }
    STDMETHOD_(UINT32, CalcOutputFrames)(UINT32 n) override { return n; }
private:
    static HRESULT Fits(const WAVEFORMATEX* f) { return f && f->nChannels == 2 && f->wBitsPerSample == 32 ? S_OK : XAPO_E_FORMAT_UNSUPPORTED; }
    virtual ~RoomEffect() = default;
    std::atomic<ULONG> refs{ 1 }; std::mutex mx; RoomSound next; bool fresh = false; RoomReverb room;
};

void App::RoomStart() {   // (after gameMix: what the room adds goes into it, so water muffles it too)
        if (!xa || !gameMix) return;
        RoomEffect* fx = new RoomEffect(); XAUDIO2_EFFECT_DESCRIPTOR ed{ static_cast<IXAPO*>(fx), TRUE, 2 }; XAUDIO2_EFFECT_CHAIN chain{ 1, &ed };
        XAUDIO2_SEND_DESCRIPTOR sd{ 0, gameMix }; XAUDIO2_VOICE_SENDS sends{ 1, &sd };
        const HRESULT hr = xa->CreateSubmixVoice(&roomMixV, 2, mixRate, 0, 0, &sends, &chain);
        if (FAILED(hr)) { roomMixV = nullptr; fx->Release(); char b[80]; snprintf(b, sizeof b, "sound: no echo and reverb (%08lX)", (unsigned long)hr); Log(b); return; }
        roomFx = fx;
    }
void App::RoomStop() { if (roomMixV) roomMixV->DestroyVoice(); roomMixV = nullptr; if (roomFx) static_cast<RoomEffect*>(roomFx)->Release(); roomFx = nullptr; }

void App::UpdateRoom(double dt) {   // feels out the place he is in (a few rays a frame) and tells the reverb
        (void)dt; const bool on = playerSounds.rooms && world && (playMode || roomTab > 0); if (roomTab > 0) roomTab--;
        RoomSound s;
        if (on) {
            if (!(playMode && paused) || roomTab > 0) roomProbe.look(*world, player.eye(), 6);
            const V3 f = player.forward(); V3 r = cross({ 0, 1, 0 }, f); const double l = length(r); r = l > 1e-6 ? r * (1 / l) : V3{ 1, 0, 0 };
            s = roomProbe.sound(r); if (playMode) s = darkRoom(s, heroDarkIn, heroDarkDeep, playerSounds.roomDark); if (playMode && headWet) s.bright *= 0.3f;
            RoomSoundSet t; t.reverb = playerSounds.roomReverb; t.echo = playerSounds.roomEcho; s = roomMix(s, t);
        } else roomProbe.clear();
        roomNow = s; if (roomFx) static_cast<RoomEffect*>(roomFx)->Aim(s);
    }

bool App::RoomSelfTest() {   // (the build machine has no sound card: the effect run by hand, as XAudio2 would)
        RoomEffect* fx = new RoomEffect(); WAVEFORMATEX f{}; f.wFormatTag = WAVE_FORMAT_IEEE_FLOAT; f.nChannels = 2; f.nSamplesPerSec = 48000; f.wBitsPerSample = 32; f.nBlockAlign = 8; f.nAvgBytesPerSec = 384000;
        XAPO_REGISTRATION_PROPERTIES* rp = nullptr; bool ok = SUCCEEDED(fx->GetRegistrationProperties(&rp)) && rp && rp->MaxInputBufferCount == 1; CoTaskMemFree(rp); IXAPO* q = nullptr; ok = ok && SUCCEEDED(fx->QueryInterface(__uuidof(IXAPO), (void**)&q)) && q; if (q) q->Release();
        XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS lk{ &f, 480 }; ok = ok && fx->IsInputFormatSupported(&f, &f, nullptr) == S_OK && SUCCEEDED(fx->LockForProcess(1, &lk, 1, &lk));
        RoomSound s; s.t60 = 2; s.wet = 0.5f; fx->Aim(s); std::vector<float> b(960, 0.f); b[0] = b[1] = 1; double late = 0;
        for (int k = 0; k < 100 && ok; k++) { XAPO_PROCESS_BUFFER_PARAMETERS in{ b.data(), k ? XAPO_BUFFER_SILENT : XAPO_BUFFER_VALID, 480 }, out{ b.data(), XAPO_BUFFER_SILENT, 0 }; fx->Process(1, &in, 1, &out, TRUE); ok = out.BufferFlags == XAPO_BUFFER_VALID && out.ValidFrameCount == 480; if (k == 50) for (float x : b) late += std::fabs(x); }
        fx->UnlockForProcess(); ok = ok && fx->Release() == 0 && late > 1e-4 && std::isfinite(late); return ok;
    }

void App::RoomTab() {
        roomTab = 3; bool ch = false; ImGui::Spacing();
        ImGui::TextWrapped("The engine listens to the world around him: how far the walls are, what they are made of (each block's Surface) and how much is open sky. A stone cave rings, a forest hardly does, a far cliff answers. All by itself: nothing to place.");
        ImGui::Spacing(); Prop("Echo and reverb"); ch |= ImGui::Checkbox("##rmon", &playerSounds.rooms);
        ImGui::BeginDisabled(!playerSounds.rooms);
        auto sl = [&](const char* l, const char* id, float* v, const char* tip) { Prop(l); float p = *v * 100; if (ImGui::SliderFloat(id, &p, 0, 200, "%.0f %%")) { *v = std::clamp(p / 100, 0.f, 2.f); ch = true; } if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tip); };
        sl("Reverb", "##rmr", &playerSounds.roomReverb, "How loud the place rings after each sound"); sl("Echoes", "##rme", &playerSounds.roomEcho, "How loud far walls and cliffs answer"); sl("Dark zones", "##rmd", &playerSounds.roomDark, "What a dark zone adds: a long, dull ring and a slow answer from nowhere, more the deeper he is");
        ImGui::SeparatorText("Where you are now"); ImGui::TextWrapped("%s", roomWords(roomNow, roomProbe.view()).c_str()); { const RoomView v = roomProbe.view(); ImGui::TextDisabled("%.0f %% open, %.1f blocks from wall to wall, the walls swallow %.0f %%", v.open * 100, v.path, v.keeps * 100); }
        if (ImGui::Button("Clap your hands")) { std::shared_ptr<WavData>& w = soundCache["@clap"]; if (!w) { w = std::make_shared<WavData>(); w->channels = 1; w->rate = 48000; uint32_t r = 9; float a = 0; for (int i = 0; i < 4800; i++) { r = r * 1664525u + 1013904223u; const float x = (r >> 8) / 8388608.f - 1; a += (x - a) * 0.45f; w->samples.push_back((x - a) * std::exp(-i / 260.f) * 0.8f); } } SoundUse u; u.file = "@clap"; u.pitchVar = 0.04f; const V3 at = player.eye() + player.forward() * 0.5; PlaySoundIn(SND_WORLD, u, 1, &at); }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Fly the camera somewhere (a cave, a valley, a house), open this again and clap: you hear that place.");
        if (audioOk && !roomFx) ImGui::TextColored(ImVec4(1, 0.6f, 0.4f, 1), "The reverb could not start on this PC (log.txt says why)");
        ImGui::EndDisabled(); Hint("Music, the menus and the underwater loop stay as they are. The surfaces that swallow most: Snow, Leaves, Grass; the least: Metal, Glass, Ice, Water, Rock.");
        if (ch) SavePlayerSounds();
    }

// ---------------------------------------------------------------- sounds on the animations' frames
void App::LoadClipSounds() {   // every *sounds*.json in the project's folder or its sounds folder; of several versions of one (_v38, _v39) the newest
        clipSounds = ClipSounds{}; clipListen.clear(); clipSoundFiles.clear(); clipSoundsError.clear(); if (projectDir.empty()) return;
        std::map<std::string, std::pair<int, std::string>> best;
        for (const std::string& dir : { SoundsDir(), projectDir }) for (const VfsEntry& e : vfsList(dir)) {
            const std::string n = fs::u8path(e.name).filename().u8string(); if (e.dir || !looksLikeClipSounds(n)) continue; std::string base = Lower(n.substr(0, n.size() - 5)); int v = 0;
            if (const size_t p = base.rfind("_v"); p != std::string::npos && p + 2 < base.size() && std::isdigit((unsigned char)base[p + 2])) { v = std::atoi(base.c_str() + p + 2); base.resize(p); }
            auto it = best.find(base); if (it == best.end() || v >= it->second.first) best[base] = { v, dir + "/" + n };
        }
        for (const auto& kv : best) { std::string t, err; const std::string n = fs::u8path(kv.second.second).filename().u8string(); if (vfsRead(kv.second.second, t) && clipSounds.read(t, &err)) clipSoundFiles.push_back(n); else clipSoundsError += n + ": " + (err.empty() ? "can't be read" : err) + "\n"; }
        {   // Lorey's stair clips (stairs_v2.json): how each lies on the steps, and its footsteps
            stairClips = StairClips{}; int v = -1; std::string file; for (const VfsEntry& e : vfsList(projectDir)) { const std::string n = fs::u8path(e.name).filename().u8string(), l = Lower(n); if (e.dir || l.rfind("stairs_v", 0) != 0 || l.size() < 14 || l.compare(l.size() - 5, 5, ".json") != 0) continue; if (const int q = std::atoi(l.c_str() + 8); q > v) { v = q; file = n; } }
            std::string t, err; if (!file.empty()) { if (!vfsRead(projectDir + "/" + file, t) || !stairClips.read(t, &err)) { stairClips = StairClips{}; LogW("The stairs file can't be read: " + file + " " + err); } }
            for (const auto& kv : stairClips.sounds) if (!clipSounds.clips.count(kv.first)) clipSounds.clips[kv.first] = kv.second;
        }
    }

void App::PlayClipSet(const std::string& set, float vol, float pitch, const V3* at) {
        const ClipSoundKind* k = clipSounds.find(set); if (!k) return; clipPlayed[set]++; const SoundUse* u = k->sounds.pick(soundSeed); if (!u) return; SoundUse q = *u; q.pitch *= pitch;
        PlaySoundIn(k->group == "enemies" ? SND_ENEMIES : k->group == "movement" ? SND_MOVEMENT : SND_WEAPONS, q, vol, k->positional ? at : nullptr);
    }
bool App::ClipEvent(const char* what, const V3& at, float vol) { auto i = clipSounds.events.find(what); if (i == clipSounds.events.end() || !clipSounds.find(i->second)) return false; const bool spin = std::strcmp(what, "spin_fully_charged") == 0; PlayClipSet(i->second, vol * (spin ? 0.7f : 1), spin ? 1.1f : 1, &at); return true; }
void App::BladeSound(bool bash, bool bleeds, const V3& at) {   // his hit lands (of one swing at most two are heard)
        if (hitSoundSwing != heroCombat.swing) { hitSoundSwing = heroCombat.swing; hitSounds = 0; } if (hitSounds++ >= 2) return;
        ClipEvent(bash ? "bash_on_anything" : HeroTwoHanded() ? (bleeds ? "greatsword_on_flesh" : "greatsword_on_bone") : (bleeds ? "sword_on_flesh" : "sword_on_bone"), at);
    }

void App::PlayClipMark(const ClipMark& k, const V3& at) {
        if (k.chance < 1) { soundSeed = soundSeed * 1664525u + 1013904223u; if ((soundSeed >> 8) / 16777216.f >= k.chance) return; }
        if (k.set.rfind("land", 0) == 0) landHeard = 0.35f;
        if (!k.ground) { PlayClipSet(k.set, k.volume, k.pitch, &at); return; }
        Surface* sf = SurfaceUnder(); const SoundSet* own = !sf ? nullptr : k.set == "step" ? &sf->step : k.set == "land" ? &sf->land : nullptr;   // (the Surfaces tab's sounds, if it has some: what is picked there is what plays)
        if (own && !own->empty()) { const SoundUse* u = own->pick(soundSeed); if (u) { SoundUse q = *u; q.pitch *= k.pitch; clipPlayed[k.set + "@" + sf->name]++; PlaySoundIn(SND_MOVEMENT, q, k.volume * std::max(0.f, sf->volume), &at); } return; }
        PlayClipSet(k.set + "_" + clipSounds.groundOf(sf ? sf->name : ""), k.volume, k.pitch, &at);
    }

bool App::HeroClipsSound() const { return !clipSounds.empty() && heroAnimOn && (clipSounds.clips.count(heroClipsNow.walk) || clipSounds.clips.count(heroClipsNow.run)); }

void App::HeroClipSounds(const MeshModel& m, double dt) {   // after he is posed: what sounds on this frame of what he is doing
        if (clipSounds.empty() || !playMode) return; if (paused) return;
        std::vector<ClipNow> now; std::vector<const ClipMark*> hits; auto one = [&](const std::string& clip, float t, bool loop = false) { const int i = m.findClip(clip); if (i >= 0) now.push_back({ clip, t, std::max(0.01f, m.clips[i].length), loop }); };
        const V3 at = player.feet + V3{ 0, 0.1, 0 };
        if (deathFin.which >= 0) {   // (an enemy finishes him: the clip's sounds, by his own clip's name)
            auto f = clipSounds.finishers.find(deathFins[deathFin.which].victim); if (f != clipSounds.finishers.end()) { clipMarks(f->second, clipSounds.fps, deathFin.prevT <= 0 ? -1.f : deathFin.prevT, deathFin.t, hits); for (const ClipMark* k : hits) PlayClipMark(*k, at + V3{ 0, 0.8, 0 }); }
            else for (const auto& mk : deathFins[deathFin.which].marks) if (deathFin.prevT * 24 < mk.first && deathFin.t * 24 >= mk.first && (mk.second == "stab" || mk.second == "pin" || mk.second == "strike" || mk.second == "cut")) ClipEvent("hero_is_cut", at + V3{ 0, 1, 0 });
            clipListen.clear(); return;
        }
        if (heroFin.which >= 0 && heroFin.which < (int)finishers.size()) {
            auto f = clipSounds.finishers.find(finishers[heroFin.which].hero); if (f != clipSounds.finishers.end()) { clipMarks(f->second, clipSounds.fps, heroFin.prevT <= 0 ? -1.f : heroFin.prevT, heroFin.t, hits); const V3 v = heroFin.vPos + V3{ 0, 0.8, 0 }; for (const ClipMark* k : hits) PlayClipMark(*k, clipSounds.find(k->set) && clipSounds.find(k->set)->group == "movement" ? at : v); }
            clipListen.clear(); return;
        }
        now = heroPlaying(m, heroClipsNow, heroSt);
        if (heroLedge == 1 && heroShimmy) { const int g = m.findClip(heroClipsNow.ledgeGrab); if (g < 0 || heroSt.ledgeT >= m.clips[g].length) { const std::string& c = heroShimmy < 0 ? heroClipsNow.shimmyLeft : heroClipsNow.shimmyRight; const int i = m.findClip(c); if (i >= 0) { now.clear(); one(c, std::fmod(heroSt.ledgeT, std::max(0.01f, m.clips[i].length)), true); } } }
        if (heroLedge == 4 && heroClimb.on()) one(heroClimb.clip, heroClimb.clipT, heroClimb.stage == Climber::On);
        const CombatClips& cc = heroCombatClips;
        if (heroCombat.move != Move::None) { const MoveClips& mc2 = cc.move[(int)heroCombat.move]; const bool strike = heroCombat.piece == Piece::Strike; const std::string& heavy = cc.move[(int)Move::Heavy].strike;
            one(heroCombat.piece == Piece::Windup ? mc2.windup : strike ? (clipSounds.clips.count(mc2.strike) || isShieldMove(heroCombat.move) ? mc2.strike : heavy) : heroCombat.piece == Piece::Hold ? mc2.hold : mc2.recover, heroCombat.t, heroCombat.piece == Piece::Hold); }   // (a move without sounds of its own swings like the heavy)
        else if (heroCombat.guard == CombatState::BlockHit) one(cc.blockHit, heroCombat.gt); else if (heroCombat.guard == CombatState::Parry) one(cc.parry, heroCombat.gt);
        if (HeroBowWeapon()) switch (heroBow.stage) {
            case BowState::Draw: one(heroBow.quick ? bowClips.quick : heroBow.fromGuard ? bowClips.drawGuard : bowClips.draw, heroBow.t); break;
            case BowState::Nock: one(bowClips.nock, heroBow.t); break; case BowState::Release: one(bowClips.release, heroBow.t); break; default: break; }
        clipListen.step(clipSounds, now, (float)dt, hits); for (const ClipMark* k : hits) PlayClipMark(*k, at);
        // the weapon out and away
        if (heroDraw.stage != drawStageWas) { const bool sword = !HeroSword().empty() && std::any_of(game.weapons.begin(), game.weapons.end(), [&](const WeaponDef& w) { return w.name == HeroSword() && w.kind == WeaponKind::Sword; });
            if (sword && heroDraw.stage == WeaponDraw::Pull) ClipEvent(HeroTwoHanded() ? "greatsword_drawn" : "sword_drawn", at); if (sword && heroDraw.stage == WeaponDraw::ReachBack) ClipEvent(HeroTwoHanded() ? "greatsword_put_away" : "sword_put_away", at); drawStageWas = heroDraw.stage; }
        // a landing no clip showed (a small drop, straight into a roll): quieter
        landHeard = std::max(0.f, landHeard - (float)dt); if (landWait > 0) { if (landHeard > 0) landWait = 0; else if ((landWait -= (float)dt) <= 0) { landWait = 0; ClipMark k; k.set = "land"; k.volume = 0.6f; PlayClipMark(k, at); k.ground = true; PlayClipMark(k, at); } }
    }

// ---------------------------------------------------------------- a sound pack: a zip of WAVs with its timing file, put where it belongs
void App::ImportSoundPacks() {
        const std::vector<std::string> zips = PickFiles("Sound packs (*.zip)\0*.zip\0", "Import sound packs (pick as many as you like)"); if (zips.empty()) return; std::error_code ec; fs::create_directories(fs::u8path(SoundsDir()), ec);
        int waves = 0, timing = 0; std::string bad; SurfaceSet pack;
        for (const std::string& z : zips) {
            std::ifstream f(z, std::ios::binary); std::stringstream ss; ss << f.rdbuf(); std::vector<ZipItem> items2; std::string err; if (!f || !unzip(ss.str(), items2, err)) { bad += fs::path(z).filename().u8string() + ": " + (err.empty() ? "can't be opened" : err) + "  "; continue; }
            for (const ZipItem& it : items2) {
                const size_t sl = it.name.rfind('/'); const std::string n = sl == std::string::npos ? it.name : it.name.substr(sl + 1), x = Lower(fs::u8path(n).extension().u8string()); if (n.empty() || n[0] == '.' || n.find(':') != std::string::npos || it.name.rfind("__MACOSX", 0) == 0) continue;
                std::string to; if (x == ".wav") to = SoundsDir() + "/" + n; else if (looksLikeClipSounds(n)) to = projectDir + "/" + n; else if (Lower(n) == "surfaces.txt") to = projectDir + "/_pack_surfaces.txt"; else continue;
                { std::ofstream o(fs::u8path(to), std::ios::binary); o.write(it.data.data(), (std::streamsize)it.data.size()); if (!o) { bad += n + " could not be written  "; continue; } }
                if (x == ".wav") { waves++; soundCache.erase(n); } else if (Lower(n) == "surfaces.txt") { SurfaceSet p; if (loadSurfaces(to, p)) for (const Surface& s : p.list) if (!pack.find(s.name)) pack.list.push_back(s); fs::remove(fs::u8path(to), ec); } else timing++;
            }
        }
        { std::lock_guard<std::mutex> lk(sndBg.mx); sndBg.asked.clear(); sndBg.done.clear(); }
        LoadClipSounds(); const int put = timing ? SoundPackSlots(pack) : 0;
        Toast(std::to_string(waves) + " sounds and " + std::to_string(timing) + " timing file(s) imported" + (put ? ", " + std::to_string(put) + " slots filled" : "") + (bad.empty() ? "" : ".  " + bad));
    }
int App::SoundPackSlots(const SurfaceSet& pack) {   // the pack's sounds into the player's, the surfaces' and the skeletons' slots (what was there before: kept in _trash)
        std::error_code ec; fs::create_directories(fs::u8path(projectDir + "/_trash"), ec); for (const char* f : { "player_sounds.txt", "surfaces.txt", "enemies.txt" }) fs::copy_file(fs::u8path(projectDir + "/" + f), fs::u8path(projectDir + "/_trash/before_the_sound_pack_" + f), fs::copy_options::skip_existing, ec);
        int n = 0; auto take = [&](const std::string& set, SoundSet& to) { const ClipSoundKind* k = clipSounds.find(set); if (!k) return; to = k->sounds; if (k->loop && to.sounds.size() > 1) to.sounds = { to.sounds.back() }; to.last = -1; n++; };
        for (const auto& kv : clipSounds.playerSlots) { if (kv.first == "step") take(kv.second, playerSounds.step); else if (kv.first == "jump") take(kv.second, playerSounds.jump); else if (kv.first == "land") take(kv.second, playerSounds.land); else for (const GameSoundSlot& g : gameSoundSlots()) if (kv.first == g.key) take(kv.second, playerSounds.*g.set); }
        for (const Surface& s : pack.list) { if (s.step.empty() && s.jump.empty() && s.land.empty()) continue; Surface* to = surfaces.find(s.name); if (!to) { surfaces.list.push_back(s); n++; continue; } const SoundSet roll = to->roll; *to = s; if (s.roll.empty()) to->roll = roll; n++; }
        for (const auto& kv : clipSounds.grounds) { Surface* to = surfaces.find(kv.first); if (!to) { surfaces.list.push_back(Surface{}); to = &surfaces.list.back(); to->name = kv.first; } if (to->step.empty()) take("step_" + kv.second, to->step); if (to->land.empty()) take("land_" + kv.second, to->land); }
        for (EnemyDef& d : enemyBook.list) if (Lower(d.model + d.name).find("skelet") != std::string::npos) for (int k = 0; k < EnemyDef::SOUNDS; k++) { if (k == EnemyDef::Hurt || !d.sounds[k].empty()) continue; auto it = clipSounds.skeletonSlots.find(enemySoundName(k)); if (it != clipSounds.skeletonSlots.end()) take(it->second, d.sounds[k]); }   // (hit: the blade's own sound, by what it cuts)
        SavePlayerSounds(); SaveSurfaces(); EnemiesSave(); return n;
    }

void App::ClipSoundsTab() {
        ImGui::Spacing(); ImGui::TextWrapped("Sounds that sit on the animations' frames: steps when a foot comes down, the swish of each cut, climbing, swimming, the finishers. A sound pack is a zip with WAVs and a timing file (like combat_sounds_v39.zip and movement_sounds_v39.zip).");
        ImGui::Spacing(); if (ImGui::Button("Import sound packs (.zip)...")) ImportSoundPacks(); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Pick the zips, no need to unpack them. The WAVs go into the sounds folder, the timing files into the project,\nand the player's, the surfaces' and the skeletons' slots are filled. The old settings are kept in the project's _trash folder.");
        ImGui::SameLine(); if (ImGui::Button("Read the files again")) { LoadClipSounds(); clipMissing = -1; }
        if (!clipSoundsError.empty()) ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "%s", clipSoundsError.c_str());
        if (clipSounds.empty()) { Hint("None yet: his steps come from how far he walks, his attacks are silent."); return; }
        if (clipMissing < 0) { clipMissing = 0; clipMissingNames.clear(); std::set<std::string> have; for (const std::string& f : SoundFiles()) have.insert(Lower(f)); for (const std::string& f : clipSounds.files()) if (!have.count(Lower(f))) { if (clipMissing++ < 6) clipMissingNames += f + "\n"; } }
        for (const std::string& f : clipSoundFiles) ImGui::BulletText("%s", f.c_str()); ImGui::Text("%d kinds of sound, on %d clips and %d finishers", (int)clipSounds.sets.size(), (int)clipSounds.clips.size(), (int)clipSounds.finishers.size());
        if (clipMissing) { ImGui::TextColored(ImVec4(1, 0.65f, 0.35f, 1), "%d of its sounds are not in the sounds folder:", clipMissing); ImGui::TextDisabled("%s", clipMissingNames.c_str()); } else ImGui::TextColored(ImVec4(0.5f, 0.9f, 0.55f, 1), "ok  all its sounds are there");
        if (ImGui::Button("Fill the slots from it")) { Toast(std::to_string(SoundPackSlots(SurfaceSet{})) + " slots filled"); } if (ImGui::IsItemHovered()) ImGui::SetTooltip("The player's own sounds (steps, jump, landing, water), and the empty ones of the surfaces and the skeletons");
        ImGui::SeparatorText("Listen"); ImGui::BeginChild("##csl"); for (const auto& kv : clipSounds.sets) { ImGui::PushID(kv.first.c_str()); if (ImGui::ArrowButton("##p", ImGuiDir_Right)) PlayClipSet(kv.first, 1, 1, nullptr); ImGui::SameLine(); ImGui::Text("%s", kv.first.c_str()); ImGui::SameLine(); ImGui::TextDisabled("%d", (int)kv.second.sounds.sounds.size()); ImGui::PopID(); } ImGui::EndChild();
    }
