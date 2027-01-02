// app_map_sound.cpp : part of App (app.h)
#include "app.h"






























void App::InitAudio() {
        if (FAILED(XAudio2Create(&xa, 0, XAUDIO2_DEFAULT_PROCESSOR))) { Log("sound: XAudio2 could not start"); return; }
        if (FAILED(xa->CreateMasteringVoice(&master))) { Log("sound: no sound device"); xa->Release(); xa = nullptr; return; }
        XAUDIO2_VOICE_DETAILS d; master->GetVoiceDetails(&d); masterChannels = (int)d.InputChannels; audioOk = true;
        if (FAILED(xa->CreateSubmixVoice(&gameMix, d.InputChannels, d.InputSampleRate, XAUDIO2_VOICE_USEFILTER, 1))) gameMix = nullptr;   // the game's sounds go through here (muffled under water)
        mixRate = d.InputSampleRate; RoomStart();
    }

void App::UpdateMuffle(double dt, bool under) {   // under water and in a mech's cockpit: a low-pass filter on everything but menus and music
        if (!gameMix) return;
        const float to = std::log(muffleTarget(playerSounds, under, mechOn && playMode && mechCockpit)); if (muffleNow <= 0) muffleNow = std::log(20000.f);
        muffleNow += (to - muffleNow) * (float)std::min(1.0, dt * 8); const float hz = std::exp(muffleNow);
        XAUDIO2_FILTER_PARAMETERS fp{ LowPassFilter, std::min(1.f, 2.f * std::sin(3.14159265f * std::min(hz, mixRate / 6.f) / (float)mixRate)), 1.0f };
        gameMix->SetFilterParameters(&fp);
    }

void App::ShutdownAudio() {   // (on quitting, before the sounds' data goes: XAudio's own thread still reads it until its voices are gone)
        StopSoundBackground(); TitleMusicStop();
        for (Voice& v : voices) if (v.v) v.v->DestroyVoice(); voices.clear();
        RoomStop(); if (gameMix) gameMix->DestroyVoice(); gameMix = nullptr;
        if (master) master->DestroyVoice(); master = nullptr; if (xa) xa->Release(); xa = nullptr; audioOk = false;
    }

void App::SoundsInBackground(const std::vector<std::string>& files, bool first) {
        std::lock_guard<std::mutex> lk(sndBg.mx);
        for (const std::string& f : files) {
            if (soundCache.count(f) || sndBg.done.count(f) || Lower(fs::u8path(f).extension().u8string()) != ".wav") continue;   // (other kinds go through Windows: read when played)
            if (!sndBg.asked.insert(f).second) { if (!first) continue; for (auto it = sndBg.todo.begin(); it != sndBg.todo.end(); ++it) if (it->first == f) { auto j = *it; sndBg.todo.erase(it); sndBg.todo.push_front(j); break; } continue; }
            std::pair<std::string, std::string> j{ f, SoundsDir() + "/" + f };
            if (first) sndBg.todo.push_front(j); else sndBg.todo.push_back(j);
        }
        if (!sndBg.th.joinable()) sndBg.th = std::thread([this] {
            for (;;) {
                std::pair<std::string, std::string> j;
                { std::unique_lock<std::mutex> lk(sndBg.mx); sndBg.cv.wait(lk, [this] { return sndBg.quit || !sndBg.todo.empty(); }); if (sndBg.quit) return; j = sndBg.todo.front(); sndBg.todo.pop_front(); }
                auto d = std::make_shared<WavData>(); std::string raw, err;
                bool ok = vfsRead(j.second, raw);
                if (ok) { std::vector<uint8_t> bytes(raw.begin(), raw.end()); std::string().swap(raw); ok = readWav(bytes, *d, err); }
                std::lock_guard<std::mutex> lk(sndBg.mx); sndBg.done[j.first] = ok ? d : nullptr;
            }
        });
        sndBg.cv.notify_one();
    }

bool App::SoundReady(const std::string& file) {
        if (soundCache.count(file)) return true;
        { std::lock_guard<std::mutex> lk(sndBg.mx); auto it = sndBg.done.find(file); if (it != sndBg.done.end()) { if (it->second) soundCache[file] = it->second; sndBg.done.erase(it); return true; } }   // (failed: LoadSound says why)
        if (Lower(fs::u8path(file).extension().u8string()) != ".wav") return true;   // (read right away when played)
        SoundsInBackground({ file }, true); return false;
    }

void App::StopSoundBackground() {
        { std::lock_guard<std::mutex> lk(sndBg.mx); sndBg.quit = true; } sndBg.cv.notify_all();
        if (sndBg.th.joinable()) sndBg.th.join();
    }

std::shared_ptr<WavData> App::LoadSound(const std::string& file) {
        if (file.empty()) return nullptr;
        auto it = soundCache.find(file); if (it != soundCache.end()) return it->second;
        { std::lock_guard<std::mutex> lk(sndBg.mx); auto d = sndBg.done.find(file); if (d != sndBg.done.end() && d->second) { soundCache[file] = d->second; auto r = d->second; sndBg.done.erase(d); return r; } }   // (read in the background already)
        SlowTimer st{ this, "a sound read from disk and decoded: " + file };
        std::shared_ptr<WavData>& w = soundCache[file];
        auto d = std::make_shared<WavData>(); std::string err;
        if (Lower(fs::u8path(file).extension().u8string()) != ".wav") {   // MP3, M4A, WMA, FLAC...: through Windows
            if (!media::loadAudio(SoundsDir() + "/" + file, d->channels, d->rate, d->samples, err)) { Toast(file + ": " + err); return nullptr; }
            w = d; return w;
        }
        std::string raw; if (!vfsRead(SoundsDir() + "/" + file, raw)) return nullptr;
        std::vector<uint8_t> bytes(raw.begin(), raw.end());
        if (!readWav(bytes, *d, err)) { Toast(file + ": " + err); return nullptr; }
        w = d; return w;
    }

std::vector<std::string> App::SoundFiles() const {
        std::vector<std::string> v;
        for (const VfsEntry& e : vfsList(SoundsDir())) { if (e.dir) continue; std::string x = Lower(fs::u8path(e.name).extension().u8string());
            if (x == ".wav" || x == ".mp3" || x == ".m4a" || x == ".aac" || x == ".wma" || x == ".flac") v.push_back(e.name); }
        std::sort(v.begin(), v.end()); return v;
    }

IXAudio2SourceVoice* App::PlaySound(const SoundUse& s, float vol, const V3* at, int tag, bool loop) {
        if (!audioOk || s.empty() || vol <= 0.001f) return nullptr;
        std::shared_ptr<WavData> w = LoadSound(s.file); if (!w || w->samples.empty()) return nullptr;
        if (voices.size() >= 48) {   // too many: the oldest one stops (never the music)
            auto old = std::find_if(voices.begin(), voices.end(), [](const Voice& v) { return v.tag != TAG_MUSIC; });
            if (old != voices.end()) { old->v->DestroyVoice(); voices.erase(old); }
        }
        WAVEFORMATEX fmt{}; fmt.wFormatTag = WAVE_FORMAT_IEEE_FLOAT; fmt.nChannels = (WORD)w->channels; fmt.nSamplesPerSec = (DWORD)w->rate; fmt.wBitsPerSample = 32;
        fmt.nBlockAlign = (WORD)(4 * w->channels); fmt.nAvgBytesPerSec = fmt.nSamplesPerSec * fmt.nBlockAlign;
        bool viaMix = gameMix && soundCat != SND_MENUS && soundCat != SND_MUSIC;
        const bool viaRoom = viaMix && roomMixV; XAUDIO2_SEND_DESCRIPTOR sd[2]{ { 0, viaMix ? (IXAudio2Voice*)gameMix : (IXAudio2Voice*)master }, { 0, roomMixV } }; XAUDIO2_VOICE_SENDS sends{ viaRoom ? 2u : 1u, sd };   // (the game's sounds also go into the room: what comes back of them)
        IXAudio2SourceVoice* v = nullptr; if (FAILED(xa->CreateSourceVoice(&v, &fmt, 0, 4.f, nullptr, &sends))) return nullptr;
        UINT32 frames = (UINT32)(w->samples.size() / w->channels), begin = (UINT32)std::clamp((double)s.trimStart * w->rate, 0.0, (double)frames - 1);
        UINT32 len = s.length > 0 ? (UINT32)std::min<double>(s.length * w->rate, frames - begin) : 0;
        XAUDIO2_BUFFER b{}; b.AudioBytes = (UINT32)(w->samples.size() * 4); b.pAudioData = (const BYTE*)w->samples.data(); b.Flags = XAUDIO2_END_OF_STREAM; b.PlayBegin = begin; b.PlayLength = len;
        if (loop) { b.LoopBegin = begin; b.LoopLength = len; b.LoopCount = XAUDIO2_LOOP_INFINITE; }
        float volume = s.volume * vol * CatVolume(soundCat);
        if (at) {   // in the world: quieter with distance, and from its side
            V3 d = *at - player.eye(); double dist = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
            const float near1 = (float)std::clamp(1.0 - dist / 40.0, 0.0, 1.0), roomK = std::min(3.f, (float)std::max(0.0, 1.0 - dist / 60.0) / std::max(0.05f, near1)); volume *= near1;   // (far away you hear more of the room than of the sound itself)
            if (w->channels == 1 && masterChannels >= 2 && dist > 0.01) {
                V3 r = Norm(cross({ 0, 1, 0 }, player.forward())); float pan = (float)std::clamp((d.x * r.x + d.y * r.y + d.z * r.z) / dist, -1.0, 1.0);
                std::vector<float> m(masterChannels, 0.f); m[0] = std::sqrt(0.5f * (1 - pan)); m[1] = std::sqrt(0.5f * (1 + pan));
                v->SetOutputMatrix(viaMix ? (IXAudio2Voice*)gameMix : (IXAudio2Voice*)master, 1, masterChannels, m.data());
                if (viaRoom) { const float q[2] = { m[0] * roomK, m[1] * roomK }; v->SetOutputMatrix(roomMixV, 1, 2, q); }
            }
        }
        else if (soundPan != 0 && masterChannels >= 2 && w->channels <= 2) {   // from its side, without a place of its own
            const float p = std::clamp(soundPan, -1.f, 1.f), l = std::sqrt(1 - p), r = std::sqrt(1 + p); const int S = w->channels; std::vector<float> m((size_t)masterChannels * S, 0.f); m[0] = l; m[S + (S - 1)] = r; v->SetOutputMatrix(viaMix ? (IXAudio2Voice*)gameMix : (IXAudio2Voice*)master, S, masterChannels, m.data());
        }
        v->SetVolume(volume); v->SetFrequencyRatio(soundCat == SND_MUSIC ? 1.f : randomPitch(s, soundSeed));   // (music: never pitched - not by its pitch, not by a random change)
        std::shared_ptr<WavData> baked;   // music with loop points (the Audio editor): the intro once, then the loop round and round
        if (loop && soundCat == SND_MUSIC) if (const mc::MusicLoop* L = musicLoops.find(s.file); L && L->on) {
            mc::LoopFrames lf; baked = BakedLoop(s.file, w, *L, lf);
            if (baked && lf.ok) { if (!SubmitLoop(v, *w, *baked, lf, musicFrom)) { Log("music: the loop points of " + s.file + " could not be used (it plays whole)"); v->FlushSourceBuffers(); baked = nullptr; } }
            else baked = nullptr;
        }
        if (!baked && FAILED(v->SubmitSourceBuffer(&b))) { v->DestroyVoice(); return nullptr; }
        v->Start(); voices.push_back({ v, w, tag, baked });
        return v;
    }

std::shared_ptr<WavData> App::BakedLoop(const std::string& file, const std::shared_ptr<WavData>& w, const mc::MusicLoop& L, mc::LoopFrames& lf) {
        BakedEntry& e = bakedLoops[file];
        if (!e.out || e.src != w || e.L != L) {
            e.L = L; e.src = w; e.out = std::make_shared<WavData>(); e.out->channels = w->channels; e.out->rate = w->rate;
            mc::bakeLoop(w->samples, w->channels, w->rate, L, e.out->samples, e.lf);
        }
        lf = e.lf; return e.lf.ok ? e.out : nullptr;
    }

bool App::SubmitLoop(IXAudio2SourceVoice* v, const WavData& orig, const WavData& bk, const mc::LoopFrames& lf, UINT32 from) {
        size_t S = (size_t)std::llround((double)lf.seam * bk.rate); bool post = S >= 2 && lf.start < S;   // (the tail blended into the loop's start: the first time through, the start plays as it is)
        UINT32 P = post ? (UINT32)std::min<size_t>(lf.start + S, lf.end - 1) : lf.start;
        if (from >= lf.end) from = lf.start;
        if (from < P) {
            XAUDIO2_BUFFER a{}; a.AudioBytes = (UINT32)(orig.samples.size() * 4); a.pAudioData = (const BYTE*)orig.samples.data(); a.PlayBegin = from; a.PlayLength = P - from;
            if (FAILED(v->SubmitSourceBuffer(&a))) return false;
            from = P;
        }
        XAUDIO2_BUFFER b{}; b.AudioBytes = (UINT32)(bk.samples.size() * 4); b.pAudioData = (const BYTE*)bk.samples.data(); b.Flags = XAUDIO2_END_OF_STREAM;
        b.PlayBegin = from; b.PlayLength = lf.end - from; b.LoopBegin = lf.start; b.LoopLength = lf.end - lf.start; b.LoopCount = XAUDIO2_LOOP_INFINITE;
        return SUCCEEDED(v->SubmitSourceBuffer(&b));
    }

IXAudio2SourceVoice* App::PlaySound(const SoundSet& set, float vol, const V3* at, int tag) { const SoundUse* u = set.pick(soundSeed); return u ? PlaySound(*u, vol, at, tag) : nullptr; }

float App::CatVolume(int cat) const {
        float g = cat == SND_WEAPONS ? settings.volWeapons : cat == SND_MOVEMENT ? settings.volMovement : cat == SND_ENEMIES ? settings.volEnemies
                : cat == SND_MENUS ? settings.volMenus : cat == SND_MUSIC ? settings.volMusic : settings.volWorld;
        if (cat == SND_MOVEMENT) g *= 1 - 0.55f * heroDarkIn;   // (a dark zone: footsteps muffled - the Hush)
        return std::clamp(settings.soundVolume, 0.f, 2.f) * std::clamp(g, 0.f, 2.f);
    }

bool App::SoundSetEdit(const char* id, SoundSet& set) {
        bool ch = false; ImGui::PushID(id); int drop = -1;
        for (int i = 0; i < (int)set.sounds.size(); i++) {
            ImGui::PushID(i);
            ImGui::BeginGroup();   // left: its number and the remove button
            if (set.sounds.size() > 1) ImGui::TextDisabled("%d", i + 1);
            if (ImGui::SmallButton("x")) drop = i;
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Remove this sound");
            ImGui::EndGroup(); ImGui::SameLine();
            ImGui::BeginGroup(); ch |= SoundEdit("s", set.sounds[i], true); ImGui::EndGroup();
            ImGui::PopID();
        }
        if (drop >= 0) { set.sounds.erase(set.sounds.begin() + drop); set.last = -1; ch = true; }
        if (ImGui::SmallButton(set.sounds.empty() ? "+ Sound" : "+ Another sound")) {
            SoundUse u; if (!set.sounds.empty()) { u = set.sounds.back(); u.file.clear(); } set.sounds.push_back(u); ch = true;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("+ Import several...")) {   // pick many WAVs: each one becomes a variation
            std::error_code ec; fs::create_directories(fs::u8path(SoundsDir()), ec); int n = 0;
            for (const std::string& f : PickFiles("WAV sounds (*.wav)\0*.wav\0", "Import sounds (pick as many as you like)")) {
                fs::path src = fs::u8path(f); std::string name = src.filename().u8string();
                fs::copy_file(src, fs::u8path(SoundsDir() + "/" + name), fs::copy_options::overwrite_existing, ec);
                if (ec) continue; soundCache.erase(name);
                SoundUse u; if (!set.sounds.empty()) u = set.sounds.back(); u.file = name; set.sounds.push_back(u); n++;
            }
            set.sounds.erase(std::remove_if(set.sounds.begin(), set.sounds.end(), [](const SoundUse& u) { return u.empty(); }), set.sounds.end());
            if (n) { Toast(std::to_string(n) + " sound(s) added"); ch = true; }
        }
        if (set.sounds.size() > 1) { ImGui::SameLine(); ImGui::TextDisabled("%d sounds: a random one each time", (int)set.sounds.size()); }
        ImGui::PopID(); return ch;
    }

void App::StopSounds(int tag) { for (Voice& v : voices) if (v.tag == tag && v.v) { v.v->Stop(); v.v->DestroyVoice(); v.v = nullptr; } voices.erase(std::remove_if(voices.begin(), voices.end(), [](const Voice& v) { return !v.v; }), voices.end()); }

void App::UpdateAudio() {   // finished sounds let go
        for (Voice& v : voices) { XAUDIO2_VOICE_STATE st; v.v->GetState(&st, XAUDIO2_VOICE_NOSAMPLESPLAYED); if (st.BuffersQueued == 0) { v.v->DestroyVoice(); v.v = nullptr; } }
        voices.erase(std::remove_if(voices.begin(), voices.end(), [](const Voice& v) { return !v.v; }), voices.end());
    }

std::vector<std::string> App::PickFiles(const char* filter, const char* title) {
        std::vector<char> buf(1 << 16, 0);
        OPENFILENAMEA o{}; o.lStructSize = sizeof o; o.hwndOwner = hwnd; o.lpstrFilter = filter; o.lpstrFile = buf.data(); o.nMaxFile = (DWORD)buf.size();
        o.lpstrTitle = title; o.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
        std::vector<std::string> out; if (!GetOpenFileNameA(&o)) return out;
        std::string first = buf.data(); const char* p = buf.data() + first.size() + 1;
        if (!*p) { out.push_back(first); return out; }
        for (; *p; p += strlen(p) + 1) out.push_back(first + "\\" + p);
        return out;
    }

void App::ImportSounds() {
        std::error_code ec; fs::create_directories(fs::u8path(SoundsDir()), ec); int n = 0;
        for (const std::string& f : PickFiles("Sounds and music (WAV, MP3, M4A, WMA, FLAC)\0*.wav;*.mp3;*.m4a;*.aac;*.wma;*.flac\0", "Import sounds")) {
            fs::path s = fs::u8path(f); std::string name = s.filename().u8string();
            fs::copy_file(s, fs::u8path(SoundsDir() + "/" + name), fs::copy_options::overwrite_existing, ec);
            if (!ec) { n++; soundCache.erase(name); }
        }
        if (n) Toast(std::to_string(n) + " sound(s) imported");
    }

bool App::SoundEdit(const char* id, SoundUse& s, bool cut) {
        bool ch = false; ImGui::PushID(id); float bw = ImGui::GetFrameHeight();
        ImGui::SetNextItemWidth(std::max(60.f, ImGui::GetContentRegionAvail().x - bw - ImGui::GetStyle().ItemSpacing.x));
        if (ImGui::BeginCombo("##file", s.file.empty() ? "(no sound)" : s.file.c_str())) {
            if (ImGui::Selectable("(no sound)", s.file.empty())) { s.file.clear(); ch = true; }
            for (const std::string& f : SoundFiles()) if (ImGui::Selectable(f.c_str(), s.file == f)) { s.file = f; ch = true; }
            ImGui::Separator(); if (ImGui::Selectable("Import sounds...")) ImportSounds();
            ImGui::EndCombo();
        }
        { std::string f; if (AcceptAsset(AssetType::Sound, f)) { s.file = f; ch = true; } }   // (a sound dragged from the Assets)
        ImGui::SameLine(); ImGui::BeginDisabled(s.empty()); if (ImGui::ArrowButton("##play", ImGuiDir_Right)) PlaySound(s); ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip(audioOk ? "Listen" : "No sound device found");
        if (!s.empty()) {
            float row[3] = { s.volume, s.pitch, s.pitchVar };
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::DragFloat3("##vp", row, 0.01f, 0, 4, "%.2f")) { s.volume = std::clamp(row[0], 0.f, 4.f); s.pitch = std::clamp(row[1], 0.05f, 4.f); s.pitchVar = std::clamp(row[2], 0.f, 1.f); ch = true; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Volume, pitch, random pitch (how much it changes each time)");
            if (cut) {
                float c2[2] = { s.trimStart, s.length }; ImGui::SetNextItemWidth(-FLT_MIN);
                if (ImGui::DragFloat2("##cut", c2, 0.005f, 0, 600, "%.3f s")) { s.trimStart = std::max(0.f, c2[0]); s.length = std::max(0.f, c2[1]); ch = true; }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Start into the sound, and how long (0: to the end) - %.2f s in all", SoundSeconds(s.file));
            }
        }
        ImGui::PopID(); return ch;
    }

std::vector<std::string> App::MusicFiles() const {   // "music/<file>", sorted
        std::vector<std::string> v;
        for (const VfsEntry& e : vfsList(SoundsDir() + "/music")) { if (e.dir) continue; std::string x = Lower(fs::u8path(e.name).extension().u8string());
            if (x == ".wav" || x == ".mp3" || x == ".m4a" || x == ".aac" || x == ".wma" || x == ".flac") v.push_back("music/" + e.name); }
        std::sort(v.begin(), v.end());
        for (const std::string& f : musicMarked) if (vfsExists(SoundsDir() + "/" + f)) v.push_back(f);   // (sounds made music: after the soundtrack)
        return v;
    }

void App::LoadMusicMarked() {
        musicMarked.clear(); std::string d; if (projectDir.empty() || !vfsRead(projectDir + "/music_list.txt", d)) return;
        std::istringstream in(d); std::string line;
        while (std::getline(in, line)) { while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back(); if (!line.empty() && line[0] != '#') musicMarked.insert(line); }
    }
void App::SaveMusicMarked() {
        if (projectDir.empty() || gameOnly) return;
        std::ofstream f(fs::u8path(projectDir + "/music_list.txt")); f << "# sounds (in the sounds folder) that are music: the Audio editor's loop points work on them\n";
        for (const std::string& m : musicMarked) f << m << "\n";
    }
void App::MakeMusic(const std::string& file, bool on) {   // a sound made music (or not any more); the file stays where it is
        if (file.empty() || file.rfind("music/", 0) == 0) return;
        if (on) musicMarked.insert(file); else musicMarked.erase(file);
        SaveMusicMarked();
        Toast(on ? MusicTitle(file) + " is music now: give it loop points here" : MusicTitle(file) + " is a plain sound again");
    }

std::string App::MusicTitle(const std::string& f) { std::string t = f.rfind("music/", 0) == 0 ? f.substr(6) : f; size_t d = t.rfind('.'); return d == std::string::npos ? t : t.substr(0, d); }

void App::ImportMusic() {
        std::error_code ec; fs::create_directories(fs::u8path(SoundsDir() + "/music"), ec); int n = 0;
        for (const std::string& f : PickFiles("Music (WAV, MP3, M4A, WMA, FLAC)\0*.wav;*.mp3;*.m4a;*.aac;*.wma;*.flac\0", "Import music into the soundtrack")) {
            fs::path src = fs::u8path(f); std::string name = src.filename().u8string();
            fs::copy_file(src, fs::u8path(SoundsDir() + "/music/" + name), fs::copy_options::overwrite_existing, ec);
            if (!ec) { n++; soundCache.erase("music/" + name); }
        }
        if (n) Toast(std::to_string(n) + " piece(s) of music added to the soundtrack");
    }

void App::PreviewMusic(const std::string& file) {   // listen in the editor (one at a time; again: stop)
        StopSounds(TAG_MUSICPREVIEW);
        if (musicPreviewing == file || file.empty()) { musicPreviewing.clear(); return; }
        SoundUse u; u.file = file; u.pitchVar = 0; if (PlaySoundIn(SND_MUSIC, u, 1, nullptr, TAG_MUSICPREVIEW, false)) musicPreviewing = file;
    }

bool App::MusicEdit(const char* id, SoundUse& s) {   // picks a piece of the soundtrack (and its volume)
        bool ch = false; ImGui::PushID(id); float bw = ImGui::GetFrameHeight();
        ImGui::SetNextItemWidth(std::max(60.f, ImGui::GetContentRegionAvail().x - bw - ImGui::GetStyle().ItemSpacing.x));
        std::string shown = s.file.empty() ? "(no music)" : s.file.rfind("music/", 0) == 0 ? MusicTitle(s.file) : s.file + "  (a sound)";
        if (ImGui::BeginCombo("##music", shown.c_str())) {
            if (ImGui::Selectable("(no music)", s.file.empty())) { s.file.clear(); ch = true; }
            ImGui::SeparatorText("Soundtrack");
            std::vector<std::string> ost = MusicFiles();
            for (const std::string& f : ost) if (ImGui::Selectable(MusicTitle(f).c_str(), s.file == f)) { s.file = f; s.pitchVar = 0; ch = true; }
            if (ost.empty()) ImGui::TextDisabled("  (empty: import some music)");
            if (ImGui::Selectable("Import music...")) ImportMusic();
            if (ImGui::BeginMenu("Other sounds (not the soundtrack)")) { for (const std::string& f : SoundFiles()) if (ImGui::MenuItem(f.c_str(), nullptr, s.file == f)) { s.file = f; s.pitchVar = 0; ch = true; } ImGui::EndMenu(); }
            ImGui::EndCombo();
        }
        { std::string f; if (AcceptAsset(AssetType::Sound, f)) { s.file = f; ch = true; } }
        ImGui::SameLine(); ImGui::BeginDisabled(s.empty());
        bool playing = !s.empty() && musicPreviewing == s.file;
        if (ImGui::Button(playing ? "##stop" : "##play", ImVec2(bw, bw))) PreviewMusic(s.file);
        { ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax(), c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f); float r = bw * 0.22f; ImDrawList* dl = ImGui::GetWindowDrawList(); ImU32 col = ImGui::GetColorU32(ImGuiCol_Text);
          if (playing) dl->AddRectFilled(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), col); else dl->AddTriangleFilled(ImVec2(c.x - r * 0.8f, c.y - r), ImVec2(c.x - r * 0.8f, c.y + r), ImVec2(c.x + r, c.y), col); }
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip(playing ? "Stop" : "Listen");
        if (!s.empty()) { float lw = ImGui::CalcTextSize("Loop...").x + ImGui::GetStyle().FramePadding.x * 2;
            ImGui::SetNextItemWidth(std::max(60.f, ImGui::GetContentRegionAvail().x - lw - ImGui::GetStyle().ItemSpacing.x)); if (ImGui::SliderFloat("##mvol", &s.volume, 0, 2, "volume %.2f")) ch = true;
            ImGui::SameLine(); if (ImGui::Button("Loop...")) OpenAudioEditor(s.file);
            if (ImGui::IsItemHovered()) { const mc::MusicLoop* L = musicLoops.find(s.file); ImGui::SetTooltip(L && L->on ? "Loop points set (the Audio editor)" : "Set its loop points in the Audio editor (an intro, then a loop)"); } }
        ImGui::PopID(); return ch;
    }

void App::SoundtrackTab() {
        float ui = settings.uiScale; ImGui::Spacing();
        if (ImGui::Button("Import music...")) ImportMusic();
        ImGui::SameLine(); ImGui::TextDisabled("The game's soundtrack: its own list, apart from the sound effects.");
        Hint("Music for event cards (\"play the music\") is picked from here. It goes into the project's sounds/music folder.");
        ImGui::SeparatorText("All music");
        std::vector<std::string> ost = MusicFiles();
        if (ImGui::BeginTable("ost", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 28 * ui); ImGui::TableSetupColumn("Title", ImGuiTableColumnFlags_WidthStretch, 2);
            ImGui::TableSetupColumn("Length", ImGuiTableColumnFlags_WidthFixed, 70 * ui); ImGui::TableSetupColumn("Plays in", ImGuiTableColumnFlags_WidthStretch, 2);
            ImGui::TableSetupColumn("Loop", ImGuiTableColumnFlags_WidthStretch, 1.4f);
            ImGui::TableHeadersRow();
            for (const std::string& f : ost) {
                ImGui::PushID(f.c_str()); ImGui::TableNextRow(); ImGui::TableNextColumn();
                bool playing = musicPreviewing == f;
                if (ImGui::Button(playing ? "##s" : "##p", ImVec2(22 * ui, 22 * ui))) PreviewMusic(f);
                { ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax(), c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f); float r = 5 * ui; ImDrawList* dl = ImGui::GetWindowDrawList(); ImU32 col = ImGui::GetColorU32(ImGuiCol_Text);
                  if (playing) dl->AddRectFilled(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), col); else dl->AddTriangleFilled(ImVec2(c.x - r * 0.8f, c.y - r), ImVec2(c.x - r * 0.8f, c.y + r), ImVec2(c.x + r, c.y), col); }
                ImGui::TableNextColumn(); ImGui::TextUnformatted(MusicTitle(f).c_str());
                ImGui::TableNextColumn(); if (soundCache.count(f)) { float sec = SoundSeconds(f); ImGui::TextDisabled("%d:%02d", (int)sec / 60, (int)sec % 60); } else ImGui::TextDisabled("-");   // (known once it has played: reading it takes a moment)
                ImGui::TableNextColumn();
                { std::string used; auto add = [&](const std::string& w) { if (!used.empty()) used += ", "; used += w; };
                  ImGui::TextDisabled("%s", used.empty() ? "-" : used.c_str()); if (!used.empty() && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", used.c_str()); }
                ImGui::TableNextColumn();
                { const mc::MusicLoop* L = musicLoops.find(f); if (ImGui::SmallButton("Loop points...")) OpenAudioEditor(f);
                  if (L && L->on) { ImGui::SameLine(); if (L->bpm > 0) ImGui::TextDisabled("%.0f bpm, from %.1f s", L->bpm, L->loopStart); else ImGui::TextDisabled("from %.1f s", L->loopStart); } }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        if (ost.empty()) ImGui::TextDisabled("No music yet: import some (MP3, WAV, M4A, WMA, FLAC).");
        std::vector<std::string> old; for (const std::string& f : SoundFiles()) if (soundCache.count(f) && SoundSeconds(f) > 45) old.push_back(f);
        if (!old.empty()) {
            ImGui::SeparatorText("Long sounds in the sound effects (music?)");
            for (const std::string& f : old) {
                ImGui::PushID(f.c_str()); ImGui::TextUnformatted(f.c_str()); ImGui::SameLine();
                if (ImGui::SmallButton("Copy into the soundtrack")) { std::error_code ec; fs::create_directories(fs::u8path(SoundsDir() + "/music"), ec); fs::copy_file(fs::u8path(SoundsDir() + "/" + f), fs::u8path(SoundsDir() + "/music/" + f), fs::copy_options::overwrite_existing, ec); if (!ec) Toast(f + " is in the soundtrack now"); }
                ImGui::PopID();
            }
            Hint("Things that already use them keep working; pick the soundtrack copy for new music.");
        }
    }

bool App::AePlaying() {   // (the voice can be gone: finished, or let go)
        if (!aeVoice) return false;
        for (const Voice& v : voices) if (v.v == aeVoice && v.tag == TAG_AUDIOED) return true;
        aeVoice = nullptr; return false;
    }

float App::AePos() {   // seconds: where it is playing now
        if (!AePlaying() || !aeWav) return -1;
        XAUDIO2_VOICE_STATE st; aeVoice->GetState(&st); uint64_t f = aeFrom + st.SamplesPlayed;
        if (aeLoopPlay) { const mc::MusicLoop* L = musicLoops.find(aeFile); if (L) { mc::LoopFrames lf = mc::loopFrames(*L, aeWav->samples.size() / std::max(1, aeWav->channels), aeWav->rate);
            if (lf.ok && f >= lf.end) f = lf.start + (f - lf.end) % std::max<uint32_t>(1, lf.end - lf.start); } }
        return (float)f / aeWav->rate;
    }

void App::AePlay(float from) {   // as in the game (the intro, then the loop round and round) - or, loop points off, straight through
        AeStop(); if (!aeWav) return;
        const mc::MusicLoop* L = musicLoops.find(aeFile); aeLoopPlay = L && L->on;
        SoundUse u; u.file = aeFile; u.pitchVar = 0; aeFrom = (UINT32)std::max(0.f, from * aeWav->rate);
        if (aeLoopPlay) { mc::LoopFrames lf = mc::loopFrames(*L, aeWav->samples.size() / std::max(1, aeWav->channels), aeWav->rate); if (lf.ok && aeFrom >= lf.end) aeFrom = lf.start;
            musicFrom = aeFrom; aeVoice = PlaySoundIn(SND_MUSIC, u, 1, nullptr, TAG_AUDIOED, true); musicFrom = 0; }
        else { u.trimStart = from; aeVoice = PlaySoundIn(SND_MUSIC, u, 1, nullptr, TAG_AUDIOED, false); }
    }

void App::AeLoadTrack() {
        aeWav = LoadSound(aeFile); aePkMin.clear(); aePkMax.clear(); aeJumpKnown = false;
        if (!aeWav || aeWav->samples.empty()) { aeWav = nullptr; return; }
        int ch = std::max(1, aeWav->channels); size_t frames = aeWav->samples.size() / ch, nb = (frames + AE_BLOCK - 1) / AE_BLOCK;
        aePkMin.assign(nb, 0.f); aePkMax.assign(nb, 0.f);
        for (size_t b = 0; b < nb; b++) { float lo = 1e9f, hi = -1e9f;
            for (size_t f = b * AE_BLOCK; f < std::min(frames, (b + 1) * AE_BLOCK); f++) { float v = 0; for (int c = 0; c < ch; c++) v += aeWav->samples[f * ch + c]; v /= ch; lo = std::min(lo, v); hi = std::max(hi, v); }
            aePkMin[b] = lo; aePkMax[b] = hi; }
        aeV0 = 0; aeVLen = aeWav->seconds(); aeCursor = 0;
    }

void App::AudioEditor() {
        if (!audioEdOpen) { if (aeVoice) AeStop(); return; }
        float ui = settings.uiScale; ImGuiIO& io = ImGui::GetIO();
        ImGui::SetNextWindowSize(ImVec2(1150 * ui, 560 * ui), ImGuiCond_FirstUseEver);
        if (focusAudioEd) { ImGui::SetNextWindowFocus(); focusAudioEd = false; }
        if (!ImGui::Begin("Audio editor", &audioEdOpen)) { ImGui::End(); return; }
        // the track
        std::vector<std::string> ost = MusicFiles();
        if (aeFile.empty() && !ost.empty()) aeFile = ost[0];
        Prop("Music"); ImGui::SetNextItemWidth(360 * ui);
        if (ImGui::BeginCombo("##aetrack", aeFile.empty() ? "(pick a piece of music)" : MusicTitle(aeFile).c_str())) {
            for (const std::string& f : ost) { const mc::MusicLoop* L = musicLoops.find(f); std::string lab = MusicTitle(f) + (L && L->on ? "   (loop points)" : "");
                if (ImGui::Selectable(lab.c_str(), f == aeFile)) { AeStop(); aeFile = f; aeWav = nullptr; } }
            if (ost.empty()) ImGui::TextDisabled("  (no music yet: import some in Assets > Soundtrack)");
            {   // any other sound can be made music (a theme in the sounds folder)
                bool head = false;
                for (const std::string& f : SoundFiles()) {
                    if (musicMarked.count(f)) continue;
                    if (!head) { ImGui::Separator(); ImGui::TextDisabled("Make a sound music:"); head = true; }
                    if (ImGui::Selectable(("   " + f).c_str())) { MakeMusic(f, true); AeStop(); aeFile = f; aeWav = nullptr; }
                }
            }
            ImGui::EndCombo();
        }
        if (musicMarked.count(aeFile)) {
            ImGui::SameLine(); if (ImGui::SmallButton("Not music")) { AeStop(); MakeMusic(aeFile, false); aeFile.clear(); aeWav = nullptr; ImGui::End(); return; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("A plain sound again (it stays in the sounds folder; its loop points are kept)");
        }
        if (!aeFile.empty() && (!aeWav || aeWav != LoadSound(aeFile))) AeLoadTrack();
        if (!aeWav) { ImGui::TextDisabled(aeFile.empty() ? "No music in the soundtrack yet." : "This file could not be read."); ImGui::End(); return; }
        const float dur = aeWav->seconds(); const int ch = std::max(1, aeWav->channels);
        mc::MusicLoop L; bool had = false; if (const mc::MusicLoop* f = musicLoops.find(aeFile)) { L = *f; had = true; }
        const mc::MusicLoop L0 = L; bool commit = false;   // commit: a change done (not mid-drag) - play it again from where it is
        // ---- playing
        bool playing = AePlaying(); float pos = AePos();
        ImGui::SameLine(); if (ImGui::Button(playing ? "Stop" : "Play", ImVec2(70 * ui, 0))) { if (playing) AeStop(); else AePlay(aeCursor); }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("From the cursor (click the waveform to move it). Space: play / stop.\nWith loop points on, it plays as in the game: on to the loop's end, then back to its start, round and round.");
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::IsAnyItemActive() && ImGui::IsKeyPressed(ImGuiKey_Space, false)) { if (playing) AeStop(); else AePlay(aeCursor); }
        ImGui::SameLine(); ImGui::BeginDisabled(!L.on);
        if (ImGui::Button("Listen to the seam")) { float e = L.loopEnd > 0 ? std::min(L.loopEnd, dur) : dur; AePlay(std::max(L.loopStart, e - 4.f)); }
        ImGui::EndDisabled(); if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("The last 4 seconds of the loop, and the jump back to its start");
        ImGui::SameLine(); ImGui::TextDisabled("%s / %s", AeTime(playing ? pos : aeCursor).c_str(), AeTime(dur).c_str());
        ImGui::SameLine(); if (ImGui::Checkbox("Loop points on", &L.on)) commit = true;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Off: the whole track plays round and round, as it is");
        // ---- the tempo (the grid)
        ImGui::SeparatorText("Tempo (the grid the loop points snap to)");
        if (aeBpmBusy && aeBpmFut.valid() && aeBpmFut.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            mc::BpmGuess g = aeBpmFut.get(); aeBpmBusy = false;
            if (aeBpmFor == aeFile) {
                if (g.bpm > 0) { L.bpm = std::round(g.bpm * 100) / 100; L.firstBar = g.firstBar; commit = true;
                    Toast("About " + std::to_string((int)std::lround(g.bpm)) + " bpm" + (g.confidence < 0.35f ? " (not sure: check it with the grid, or tap it)" : "")); }
                else Toast("No steady beat found: type the bpm, or tap it");
            }
        }
        Prop("Beats a minute"); ImGui::SetNextItemWidth(110 * ui);
        if (ImGui::DragFloat("##bpm", &L.bpm, 0.05f, 0, 400, L.bpm > 0 ? "%.2f bpm" : "(none)")) { L.bpm = std::clamp(L.bpm, 0.f, 400.f); }
        if (ImGui::IsItemDeactivatedAfterEdit()) commit = true;
        ImGui::SameLine(); ImGui::BeginDisabled(aeBpmBusy);
        if (ImGui::Button(aeBpmBusy ? "Listening..." : "Find the bpm")) {
            std::shared_ptr<WavData> w = aeWav; int bpb = L.beatsPerBar; aeBpmFor = aeFile; aeBpmBusy = true;
            aeBpmFut = std::async(std::launch::async, [w, bpb]() { std::vector<float> m = mc::monoOf(w->samples, w->channels); return mc::detectBpm(m.data(), m.size(), w->rate, bpb); });
        }
        ImGui::EndDisabled(); if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Listens for the beats: finds the tempo and where bar 1 starts.\nFast music sometimes comes out at half speed (or the other way): then x2 or /2.");
        ImGui::SameLine(); ImGui::BeginDisabled(L.bpm <= 0);
        if (ImGui::Button("x2")) { L.bpm *= 2; commit = true; } ImGui::SameLine(); if (ImGui::Button("/2")) { L.bpm /= 2; commit = true; }
        ImGui::EndDisabled();
        ImGui::SameLine(); if (ImGui::Button("Tap")) {   // tap along: the bpm from the taps (a pause of 2 s starts over)
            double now = ImGui::GetTime(); if (!aeTaps.empty() && now - aeTaps.back() > 2) aeTaps.clear(); aeTaps.push_back(now); if (aeTaps.size() > 9) aeTaps.erase(aeTaps.begin());
            if (aeTaps.size() >= 3) { L.bpm = (float)std::round(60.0 * (aeTaps.size() - 1) / (aeTaps.back() - aeTaps.front()) * 10) / 10; commit = true; }
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Click along with the beat while it plays (3 taps or more)");
        ImGui::SameLine(); ImGui::TextDisabled("  beats a bar"); ImGui::SameLine(); ImGui::SetNextItemWidth(70 * ui);
        if (ImGui::InputInt("##bpb", &L.beatsPerBar)) { L.beatsPerBar = std::clamp(L.beatsPerBar, 1, 16); commit = true; }
        Prop("Bar 1 starts at"); ImGui::SetNextItemWidth(110 * ui);
        if (ImGui::DragFloat("##fb", &L.firstBar, 0.001f, 0, dur, "%.3f s")) L.firstBar = std::clamp(L.firstBar, 0.f, dur);
        if (ImGui::IsItemDeactivatedAfterEdit()) commit = true;
        ImGui::SameLine(); ImGui::BeginDisabled(L.bpm <= 0);
        if (ImGui::Button("< a beat")) { L.firstBar -= L.beat(); if (L.firstBar < 0) L.firstBar += L.bar(); commit = true; }
        ImGui::SameLine(); if (ImGui::Button("a beat >")) { L.firstBar += L.beat(); if (L.firstBar >= L.bar() + 1e-3f) L.firstBar -= L.bar(); commit = true; }
        ImGui::EndDisabled(); if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Bar 1 one beat earlier / later (when the grid's strong lines sit on the wrong beat)");
        ImGui::SameLine(); ImGui::TextDisabled("  snap"); ImGui::SameLine();
        ImGui::RadioButton("off", &aeSnap, 0); ImGui::SameLine(); ImGui::RadioButton("beats", &aeSnap, 1); ImGui::SameLine(); ImGui::RadioButton("bars", &aeSnap, 2);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Dragged loop points land on the grid (hold Alt: free)");
        // ---- the loop
        ImGui::SeparatorText("The loop");
        float endEff = L.loopEnd > 0 ? std::min(L.loopEnd, dur) : dur;
        Prop("Loop start"); ImGui::SetNextItemWidth(130 * ui);
        if (ImGui::DragFloat("##ls", &L.loopStart, 0.001f, 0, dur, "%.3f s")) L.loopStart = std::clamp(L.loopStart, 0.f, std::max(0.f, endEff - 0.05f));
        if (ImGui::IsItemDeactivatedAfterEdit()) commit = true;
        ImGui::SameLine(); if (ImGui::Button("At the cursor##s")) { L.loopStart = std::min(mc::snapTime(aeCursor, L, aeSnap), std::max(0.f, endEff - 0.05f)); commit = true; }
        ImGui::SameLine(); ImGui::TextDisabled("   end"); ImGui::SameLine(); ImGui::SetNextItemWidth(130 * ui);
        float e = endEff; if (ImGui::DragFloat("##le", &e, 0.001f, 0, dur, "%.3f s")) { e = std::clamp(e, L.loopStart + 0.05f, dur); L.loopEnd = e >= dur - 1e-4f ? 0.f : e; }
        if (ImGui::IsItemDeactivatedAfterEdit()) commit = true;
        ImGui::SameLine(); if (ImGui::Button("At the cursor##e")) { float t = std::max(mc::snapTime(aeCursor, L, aeSnap), L.loopStart + 0.05f); L.loopEnd = t >= dur - 1e-4f ? 0.f : t; commit = true; }
        ImGui::SameLine(); if (ImGui::Button("The track's end")) { L.loopEnd = 0; commit = true; }
        Prop("Seam (crossfade)"); ImGui::SetNextItemWidth(200 * ui);
        if (ImGui::SliderFloat("##seam", &L.seam, 0, 0.5f, L.seam <= 0 ? "a hard jump" : "%.3f s")) L.seam = std::clamp(L.seam, 0.f, 0.5f);
        if (ImGui::IsItemDeactivatedAfterEdit()) commit = true;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("At the jump back, the end of the loop fades into what plays just before its start:\nthe jump lands where the sound already is (no click, no tail cut off). Shorter: tighter; longer: smoother.");
        ImGui::SameLine(); if (ImGui::Button("Auto")) { L.seam = std::round(mc::autoSeam(aeWav->samples, ch, aeWav->rate, L) * 1000) / 1000; commit = true; }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Listens to both sides of the seam: short where it already flows on, longer where it changes or a tail rings on");
        if (!aeJumpKnown || !(aeJumpFor == L) ) { if (aeDrag == 0) { aeJump = mc::seamJump(aeWav->samples, ch, aeWav->rate, L); aeJumpFor = L; aeJumpKnown = true; } }
        ImGui::SameLine();
        if (L.on && aeJump > 1 && L.seam < 0.004f) ImGui::TextColored(ImVec4(1, 0.55f, 0.3f, 1), "  this jump will probably click: give it a seam (or Auto)");
        else if (L.on && aeJump > 1) ImGui::TextDisabled("  the seam hides a jump there");
        else if (L.on) ImGui::TextDisabled("  the jump is smooth");
        {   // what it comes to
            float loopLen = endEff - L.loopStart; char b[256];
            if (L.bpm > 0) snprintf(b, sizeof b, "Intro: %.2f bars (%.2f s)   Loop: %.2f bars (%.2f s)", L.loopStart / L.bar(), L.loopStart, loopLen / L.bar(), loopLen);
            else snprintf(b, sizeof b, "Intro: %.2f s   Loop: %.2f s", L.loopStart, loopLen);
            ImGui::TextUnformatted(b);
            if (endEff < dur - 0.01f) { ImGui::SameLine(); ImGui::TextDisabled("   after the loop: %.2f s that never plays", dur - endEff); }
            if (L.bpm > 0) { float bars = loopLen / L.bar(); if (std::fabs(bars - std::round(bars)) > 0.02f) { ImGui::SameLine(); ImGui::TextColored(ImVec4(1, 0.8f, 0.3f, 1), "   (not whole bars: the beat may stumble at the jump)"); } }
        }
        // ---- the waveform
        ImGui::Spacing();
        ImVec2 p0 = ImGui::GetCursorScreenPos(); ImVec2 sz(std::max(200.f, ImGui::GetContentRegionAvail().x), std::max(140.f * ui, ImGui::GetContentRegionAvail().y - 40 * ui));
        ImGui::InvisibleButton("##wave", sz, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
        bool hov = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
        if (aeVLen <= 0 || aeVLen > dur) aeVLen = dur;
        auto tx = [&](float t) { return p0.x + (t - aeV0) / aeVLen * sz.x; };
        auto xt = [&](float x) { return aeV0 + (x - p0.x) / sz.x * aeVLen; };
        if (hov && io.MouseWheel != 0) {
            if (io.KeyShift) aeV0 -= io.MouseWheel * aeVLen * 0.1f;
            else { float tm = xt(io.MousePos.x), old = aeVLen; aeVLen = std::clamp(aeVLen * (io.MouseWheel > 0 ? 0.8f : 1.25f), std::min(dur, 0.05f), dur); aeV0 = tm - (tm - aeV0) * (aeVLen / old); }
        }
        if (act && (ImGui::IsMouseDown(1) || ImGui::IsMouseDown(2))) aeV0 -= io.MouseDelta.x / sz.x * aeVLen;
        float grip = 6 * ui; const float rulerH = 16 * ui;
        if (hov && ImGui::IsMouseClicked(0)) {   // grab a marker, else move the cursor (playing: it jumps there)
            float mx = io.MousePos.x; aeDrag = 0;
            if (L.bpm > 0 && io.MousePos.y < p0.y + rulerH && std::fabs(mx - tx(L.firstBar)) < grip) aeDrag = 3;
            else if (L.on && std::fabs(mx - tx(endEff)) < grip) aeDrag = 2;
            else if (L.on && std::fabs(mx - tx(L.loopStart)) < grip) aeDrag = 1;
            if (!aeDrag) { aeCursor = std::clamp(xt(mx), 0.f, dur); aeDrag = 4; if (playing) AePlay(aeCursor); }
        }
        if (aeDrag && ImGui::IsMouseDown(0)) {
            float t = std::clamp(xt(io.MousePos.x), 0.f, dur), ts = io.KeyAlt ? t : mc::snapTime(t, L, aeSnap);
            if (aeDrag == 1) L.loopStart = std::clamp(ts, 0.f, std::max(0.f, endEff - 0.05f));
            if (aeDrag == 2) { float v = std::clamp(ts, L.loopStart + 0.05f, dur); L.loopEnd = v >= dur - 1e-4f ? 0.f : v; }
            if (aeDrag == 3) L.firstBar = t;
            if (aeDrag == 4) aeCursor = t;
        }
        if (aeDrag && !ImGui::IsMouseDown(0)) { if (aeDrag != 4) commit = true; aeDrag = 0; }
        if (playing && pos >= 0 && aeDrag == 0 && !act && (pos < aeV0 || pos > aeV0 + aeVLen)) aeV0 = pos - aeVLen * 0.1f;   // follows what plays
        aeV0 = std::clamp(aeV0, 0.f, std::max(0.f, dur - aeVLen));
        endEff = L.loopEnd > 0 ? std::min(L.loopEnd, dur) : dur;
        ImDrawList* dl = ImGui::GetWindowDrawList(); ImVec2 p1(p0.x + sz.x, p0.y + sz.y);
        dl->PushClipRect(p0, p1, true);
        dl->AddRectFilled(p0, p1, IM_COL32(14, 16, 20, 255));
        float wy0 = p0.y + rulerH, wy1 = p1.y, mid = (wy0 + wy1) * 0.5f, amp = (wy1 - wy0) * 0.47f;
        if (L.on) {   // the intro, the loop, after it
            dl->AddRectFilled(ImVec2(tx(L.loopStart), wy0), ImVec2(tx(endEff), wy1), IM_COL32(40, 90, 70, 70));
            if (endEff < dur) dl->AddRectFilled(ImVec2(tx(endEff), wy0), p1, IM_COL32(0, 0, 0, 120));
            if (L.seam > 0) { bool pre = L.loopStart >= L.seam; float a = pre ? endEff - L.seam : L.loopStart, b = pre ? endEff : L.loopStart + L.seam;   // (where the crossfade is)
                dl->AddRectFilled(ImVec2(tx(a), wy0), ImVec2(tx(b), wy1), IM_COL32(220, 140, 60, 60)); }
        }
        // the grid: beats, bars (numbered)
        if (L.bpm > 0 && L.beat() > 1e-3f) {
            float pxBeat = sz.x * L.beat() / aeVLen, pxBar = pxBeat * L.beatsPerBar; int step = 1; while (pxBar * step < 30 * ui) step *= 2;
            long b0 = (long)std::floor((aeV0 - L.firstBar) / L.beat()) - 1, b1 = (long)std::ceil((aeV0 + aeVLen - L.firstBar) / L.beat()) + 1;
            for (long k = b0; k <= b1; k++) {
                float t = L.firstBar + k * L.beat(); if (t < 0 || t > dur) continue; float x = tx(t);
                long bar = (long)std::floor((double)k / L.beatsPerBar); bool isBar = k % L.beatsPerBar == 0;
                if (isBar && bar % step == 0) { dl->AddLine(ImVec2(x, wy0), ImVec2(x, wy1), IM_COL32(120, 130, 150, 90)); char nb[16]; snprintf(nb, sizeof nb, "%ld", bar + 1); dl->AddText(ImVec2(x + 2, p0.y + 1), IM_COL32(170, 180, 200, 255), nb); }
                else if (!isBar && pxBeat >= 6) dl->AddLine(ImVec2(x, wy0), ImVec2(x, wy1), IM_COL32(90, 100, 120, 40));
            }
            float fx = tx(L.firstBar); dl->AddTriangleFilled(ImVec2(fx - 5 * ui, p0.y), ImVec2(fx + 5 * ui, p0.y), ImVec2(fx, p0.y + rulerH * 0.8f), IM_COL32(240, 200, 60, 255));
        } else {
            const float steps[] = { 0.1f, 0.25f, 0.5f, 1, 2, 5, 10, 15, 30, 60, 120 }; float st = 120; for (float s : steps) if (sz.x * s / aeVLen >= 70 * ui) { st = s; break; }
            for (float t = std::ceil(aeV0 / st) * st; t <= aeV0 + aeVLen; t += st) { float x = tx(t); dl->AddLine(ImVec2(x, wy0), ImVec2(x, wy1), IM_COL32(120, 130, 150, 60)); dl->AddText(ImVec2(x + 2, p0.y + 1), IM_COL32(170, 180, 200, 255), AeTime(t).c_str()); }
        }
        {   // the waveform: min / max per pixel (from the peaks, or the samples themselves when zoomed far in)
            double fps = (double)aeVLen * aeWav->rate / sz.x; size_t frames = aeWav->samples.size() / ch;
            ImU32 wc = IM_COL32(110, 190, 230, 255);
            for (int px = 0; px < (int)sz.x; px++) {
                double f0 = (aeV0 * aeWav->rate) + px * fps, f1 = f0 + std::max(1.0, fps); if (f0 >= frames) break;
                float lo = 1e9f, hi = -1e9f;
                if (fps < AE_BLOCK) { for (size_t f = (size_t)f0; f < std::min<size_t>(frames, (size_t)f1 + 1); f++) { float v = 0; for (int c = 0; c < ch; c++) v += aeWav->samples[f * ch + c]; v /= ch; lo = std::min(lo, v); hi = std::max(hi, v); } }
                else for (size_t b = (size_t)(f0 / AE_BLOCK); b < std::min(aePkMin.size(), (size_t)(f1 / AE_BLOCK) + 1); b++) { lo = std::min(lo, aePkMin[b]); hi = std::max(hi, aePkMax[b]); }
                if (hi < lo) continue;
                dl->AddLine(ImVec2(p0.x + px + 0.5f, mid - std::clamp(hi, -1.f, 1.f) * amp), ImVec2(p0.x + px + 0.5f, mid - std::clamp(lo, -1.f, 1.f) * amp + 1), wc);
            }
        }
        if (L.on) {   // the loop's markers
            float xs = tx(L.loopStart), xe = tx(endEff);
            dl->AddLine(ImVec2(xs, wy0), ImVec2(xs, wy1), IM_COL32(90, 230, 140, 255), 2 * ui); dl->AddText(ImVec2(xs + 3, wy0 + 2), IM_COL32(90, 230, 140, 255), "loop start");
            dl->AddLine(ImVec2(xe, wy0), ImVec2(xe, wy1), IM_COL32(240, 120, 80, 255), 2 * ui); dl->AddText(ImVec2(xe - ImGui::CalcTextSize("jumps back").x - 3, wy0 + 2), IM_COL32(240, 120, 80, 255), "jumps back");
        }
        { float xc = tx(aeCursor); for (float y = wy0; y < wy1; y += 8 * ui) dl->AddLine(ImVec2(xc, y), ImVec2(xc, std::min(wy1, y + 4 * ui)), IM_COL32(255, 255, 255, 140)); }
        if (playing && pos >= 0) { float xp = tx(pos); dl->AddLine(ImVec2(xp, p0.y), ImVec2(xp, wy1), IM_COL32(255, 255, 255, 255), 1.5f * ui); }
        dl->PopClipRect();
        if (hov && !aeDrag) {
            float mx = io.MousePos.x;
            if ((L.on && (std::fabs(mx - tx(endEff)) < grip || std::fabs(mx - tx(L.loopStart)) < grip)) || (L.bpm > 0 && io.MousePos.y < p0.y + rulerH && std::fabs(mx - tx(L.firstBar)) < grip)) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
            float t = xt(mx); if (L.bpm > 0) { double bt = (t - L.firstBar) / L.beat(); long k = (long)std::floor(bt); ImGui::SetTooltip("%s   bar %ld, beat %ld", AeTime(t).c_str(), (long)std::floor((double)k / L.beatsPerBar) + 1, ((k % L.beatsPerBar) + L.beatsPerBar) % L.beatsPerBar + 1); }
            else ImGui::SetTooltip("%s", AeTime(t).c_str());
        }
        ImGui::TextDisabled("Wheel: zoom   Shift + wheel or right-drag: scroll   Click: the cursor   Drag the green / orange lines: the loop   The yellow mark: bar 1");
        // ---- keep it
        if (L != L0) {
            if (!had && L == mc::MusicLoop{}) {} else { musicLoops.byFile[aeFile] = L; aeSave = true; }
        }
        if (commit && AePlaying()) aeRestart = true;   // (what plays keeps up with the change: again from where it is)
        if (aeRestart && !ImGui::IsMouseDown(0)) { aeRestart = false; if (AePlaying()) AePlay(std::max(0.f, AePos())); }
        if (aeSave && !ImGui::IsMouseDown(0) && !ImGui::IsAnyItemActive()) { aeSave = false; if (!projectDir.empty()) mc::saveMusicLoops(projectDir + "/music_loops.txt", musicLoops); }
        ImGui::End();
    }

Surface* App::SurfaceUnder() {   // in water: the water; else the block under her feet (the middle, then the corners: on an edge, the one she stands on)
        if (!world) return nullptr;
        auto tagAt = [&](double x, double y, double z) -> Surface* {
            BlockId b = world->get(ifloor(x), ifloor(y), ifloor(z)); if (b == AIR) return nullptr;
            const BlockDef& d = reg.get(b); if (d.grass && d.surface == "Dirt") if (Surface* g = surfaces.find("Grass"); g && !g->step.empty()) return g;   // (earth with blades on top: grass)
            return d.surface.empty() ? nullptr : surfaces.find(d.surface);
        };
        V3 f = player.feet;
        { BlockId b = world->get(ifloor(f.x), ifloor(f.y + 0.1), ifloor(f.z)); if (b != AIR && reg.get(b).liquid) if (Surface* s = tagAt(f.x, f.y + 0.1, f.z)) return s; }
        if (Surface* s = tagAt(f.x, f.y - 0.05, f.z)) return s;
        double h = std::max(0.1, game.player.width * 0.45);
        for (auto o : { V3{ h, 0, h }, V3{ -h, 0, h }, V3{ h, 0, -h }, V3{ -h, 0, -h } }) if (Surface* s = tagAt(f.x + o.x, f.y - 0.05, f.z + o.z)) return s;
        return nullptr;
    }

void App::SoundsTab() {
        float ui = settings.uiScale; bool ch = false;
        ImGui::Spacing();
        if (ImGui::Button("Import sounds...")) ImportSounds();
        ImGui::SameLine(); ImGui::TextDisabled(audioOk ? "WAV files go into the project's sounds folder." : "WAV files go into the project's sounds folder. (No sound device found: they cannot play here.)");
        ImGui::Separator();
        if (ImGui::BeginTable("ps", 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_BordersInnerV)) {
            ImGui::TableSetupColumn("a", ImGuiTableColumnFlags_WidthStretch, 1.2f); ImGui::TableSetupColumn("b", ImGuiTableColumnFlags_WidthStretch, 1.0f);
            ImGui::TableNextColumn();
            ImGui::SeparatorText("Steps"); ch |= SoundSetEdit("step", playerSounds.step);
            Prop("A step every"); ch |= ImGui::SliderFloat("##se", &playerSounds.stepEvery, 0.4f, 5, "%.1f blocks walked");
            ImGui::SeparatorText("Jump"); ch |= SoundSetEdit("jump", playerSounds.jump);
            ImGui::SeparatorText("Landing"); ch |= SoundSetEdit("land", playerSounds.land);
            ImGui::SeparatorText("A block breaks"); ch |= SoundSetEdit("crumble", playerSounds.crumble);
            {   // the game's own sounds: the helmet, the menus, pickups, alerts
                const char* group = "";
                for (const GameSoundSlot& g : gameSoundSlots()) {
                    if (g.screen >= 0) continue;   // (the menus' and HUD's: the Screens window)
                    if (std::strcmp(group, g.group) != 0) {
                        group = g.group; ImGui::Spacing();
                        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.85f, 1, 1)); ImGui::SeparatorText(group); ImGui::PopStyleColor();
                    }
                    ImGui::TextDisabled("%s", g.label); ch |= SoundSetEdit(g.key, playerSounds.*g.set);
                    if (g.set == &PlayerSounds::underwater) { Prop("Under water: muffled to"); ch |= ImGui::SliderFloat("##mhz", &playerSounds.muffleHz, 200, 20000, playerSounds.muffleHz >= 19000 ? "not muffled" : "%.0f Hz"); }
                    if (g.set == &PlayerSounds::underwater) { Prop("In a mech's cockpit: muffled to"); ch |= ImGui::SliderFloat("##chz", &playerSounds.cabinHz, 200, 20000, playerSounds.cabinHz >= 19000 ? "not muffled" : "%.0f Hz"); Prop("In a mech's cockpit: steps from their side"); float pan = playerSounds.stepPan * 100; if (ImGui::SliderFloat("##span", &pan, 0, 100, pan < 1 ? "from the middle" : "%.0f %%")) { playerSounds.stepPan = pan / 100; ch = true; } }
                }
                if (ImGui::Button("Menu and HUD sounds: the Screens window...")) { screensOpen = true; focusScreens = true; }
                Hint("Each sound here can have several: a random one plays.");
            }
            Prop("Plays from"); ch |= ImGui::DragFloat("##ll", &playerSounds.landQuiet, 0.1f, 0, 40, "falling %.1f blocks/s");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Always the same volume; only drops slower than this are silent (stepping off a small ledge).");
            Hint("Each can have as many sounds as you like: a random one plays each time, never the same twice in a row (great for steps).");
            ImGui::TableNextColumn();
            ImGui::SeparatorText("All sounds in the project");
            for (const std::string& f : SoundFiles()) {
                ImGui::PushID(f.c_str()); SoundUse t; t.file = f; t.pitchVar = 0;
                if (ImGui::ArrowButton("##p", ImGuiDir_Right)) PlaySound(t);
                ImGui::SameLine(); ImGui::Text("%s", f.c_str()); ImGui::SameLine(); ImGui::TextDisabled("%.2f s", SoundSeconds(f));
                ImGui::PopID();
            }
            if (SoundFiles().empty()) ImGui::TextDisabled("None yet.");
            ImGui::EndTable();
        }
        if (ch) SavePlayerSounds();
    }



void App::SurfacesTab() {
        float ui = settings.uiScale; bool ch = false;
        ImGui::Spacing();
        ImGui::TextWrapped("Each block can be made of a surface (the block's settings: Surface). Walking, jumping, landing and rolling on it plays its sounds - on top of Samus's own (Sounds tab), or instead of them.");
        ImGui::Separator();
        surfEd = std::clamp(surfEd, 0, std::max(0, (int)surfaces.list.size() - 1));
        ImGui::BeginChild("surflist", ImVec2(220 * ui, 0), ImGuiChildFlags_Borders);
        for (int i = 0; i < (int)surfaces.list.size(); i++) {
            const Surface& x = surfaces.list[i]; int nb = 0; for (int b = 1; b < (int)reg.count(); b++) if (reg.has((BlockId)b) && reg.get((BlockId)b).surface == x.name) nb++;
            bool any = !x.step.empty() || !x.jump.empty() || !x.land.empty() || !x.roll.empty();
            std::string l = x.name + "   (" + std::to_string(nb) + " block" + (nb == 1 ? "" : "s") + ")" + (any ? "" : "  - silent");
            ImGui::PushID(i); if (ImGui::Selectable(l.c_str(), i == surfEd)) surfEd = i; ImGui::PopID();
        }
        ImGui::Separator();
        if (ImGui::Button("+ New")) { Surface x; int n = 1; do x.name = "Surface " + std::to_string(n++); while (surfaces.find(x.name)); surfaces.list.push_back(x); surfEd = (int)surfaces.list.size() - 1; ch = true; }
        if (surfaces.list.empty()) { ImGui::SameLine(); if (ImGui::Button("The starters")) { surfaces = defaultSurfaces(); ch = true; } }
        ImGui::EndChild();
        if (!surfaces.list.empty()) {
            ImGui::SameLine(); ImGui::BeginChild("surfprops", ImVec2(0, 0), ImGuiChildFlags_Borders);
            Surface& x = surfaces.list[surfEd];
            static char nameBuf[64]; static int nameFor = -1; if (nameFor != surfEd) { std::snprintf(nameBuf, sizeof nameBuf, "%s", x.name.c_str()); nameFor = surfEd; }
            Prop("Name"); ImGui::InputText("##sn", nameBuf, sizeof nameBuf);
            if (ImGui::IsItemDeactivatedAfterEdit() && nameBuf[0] && x.name != nameBuf && !surfaces.find(nameBuf)) {   // renamed: its blocks follow
                std::string old = x.name, nn = nameBuf; x.name = nn;
                ChangeBlocks([&] { for (int b = 1; b < (int)reg.count(); b++) if (reg.has((BlockId)b) && reg.get((BlockId)b).surface == old) { BlockDef d = reg.get((BlockId)b); d.surface = nn; reg.put((BlockId)b, d); } });
                library.saveBlocks(reg); ch = true;
            }
            Prop("Volume"); ch |= ImGui::SliderFloat("##sv", &x.volume, 0, 2, "%.2f");
            Prop("Instead of Samus's own"); ch |= ImGui::Checkbox("##sr", &x.replace);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("On: only this surface's sounds play here (water, snow: the metal boots would sound wrong).\nOff: they play on top of Samus's own steps, jumps, landings and rolling.");
            ImGui::SeparatorText("Steps"); ch |= SoundSetEdit("sf_step", x.step);
            ImGui::SeparatorText("Jumping off it"); ch |= SoundSetEdit("sf_jump", x.jump);
            ImGui::SeparatorText("Landing on it (louder from higher)"); ch |= SoundSetEdit("sf_land", x.land);
            ImGui::SeparatorText("Morph Ball rolling on it (a loop)"); ch |= SoundSetEdit("sf_roll", x.roll);
            ImGui::SeparatorText("Blocks made of it");
            { int shown = 0; for (int b = 1; b < (int)reg.count(); b++) if (reg.has((BlockId)b) && reg.get((BlockId)b).surface == x.name) { ImGui::BulletText("%s", reg.get((BlockId)b).name.c_str()); shown++; }
              if (!shown) Hint("None yet: pick this surface in a block's settings (Blocks: edit a block > Surface)."); }
            ImGui::Spacing();
            if (ImGui::Button("Delete this surface")) {
                std::string old = x.name; surfaces.list.erase(surfaces.list.begin() + surfEd); surfEd = std::max(0, surfEd - 1);
                ChangeBlocks([&] { for (int b = 1; b < (int)reg.count(); b++) if (reg.has((BlockId)b) && reg.get((BlockId)b).surface == old) { BlockDef d = reg.get((BlockId)b); d.surface.clear(); reg.put((BlockId)b, d); } });
                library.saveBlocks(reg); ch = true;
            }
            ImGui::EndChild();
        }
        if (ch) SaveSurfaces();
    }


void App::UpdatePlayerSounds(double dt, bool landed, float fallSpeed, bool jumped) {
        Surface* sf = playMode ? SurfaceUnder() : nullptr;
        if (!playMode || paused || mechOn) return;   // (a mech steps in app_mech.cpp; paused: no steps - the game stands still behind a pop-up or the menu)
        auto both = [&](SoundSet& own, SoundSet Surface::* layer, float v) {   // the character's own, and the surface's on top (or instead)
            bool has = sf && !(sf->*layer).empty();
            if (!has || !sf->replace) PlaySoundIn(SND_MOVEMENT, own, v);
            if (has) PlaySoundIn(SND_MOVEMENT, sf->*layer, v * std::max(0.f, sf->volume));
        };
        if (HeroClipsSound()) { if (landed && playerSounds.landVolume(fallSpeed) > 0) landWait = 0.12f; stepDist = 0; return; }   // (his feet and his jumps sound from their own frames)
        if (player.onGround) {
            stepDist += (float)(std::sqrt(player.vel.x * player.vel.x + player.vel.z * player.vel.z) * dt);
            if (stepDist >= std::max(0.2f, playerSounds.stepEvery)) { stepDist = 0; both(playerSounds.step, &Surface::step, 1); }
        }
        if (jumped) both(playerSounds.jump, &Surface::jump, 1);
        if (landed) { float v = playerSounds.landVolume(fallSpeed); if (v > 0) both(playerSounds.land, &Surface::land, v); stepDist = 0; }
    }







void App::StopVoice(IXAudio2SourceVoice* v) { for (Voice& x : voices) if (x.v == v) { x.v->Stop(); x.v->DestroyVoice(); x.v = nullptr; } voices.erase(std::remove_if(voices.begin(), voices.end(), [](const Voice& q) { return !q.v; }), voices.end()); }

void App::PlayMusic(const SoundUse& m, float fade, float from) {
        if (m.empty()) return;
        if (musicV && m.file == musicUse.file) { musicUse = m; musicWaiting = false; return; }   // already playing: it goes on
        if (!SoundReady(m.file)) { StopMusic(fade); musicPending = m; musicPendingFade = fade; musicPendingFrom = from; musicWaiting = true; return; }   // (StopMusic first: it forgets what waits)   // (still being read in the background: it starts once it is in - no hitch)
        musicWaiting = false;
        StopMusic(fade);
        musicUse = m; musicFadeS = std::max(0.f, fade); musicLevel = musicFadeS > 0.01f ? 0.f : 1.f;
        if (from > 0) if (auto w = LoadSound(m.file)) musicFrom = (UINT32)((double)from * w->rate); musicV = PlaySoundIn(SND_MUSIC, m, 1, nullptr, TAG_MUSIC, true); if (from > 0) musicFrom = 0;
        if (musicV) musicV->SetVolume(musicLevel * m.volume * CatVolume(SND_MUSIC));
    }

void App::StopMusic(float fade) {
        musicWaiting = false;
        if (!musicV) return;
        musicOut.push_back({ musicV, musicLevel, std::max(0.01f, fade), musicUse.volume }); musicV = nullptr; musicUse = SoundUse{};
    }

void App::UpdateMusic(double dt) {
        if (musicWaiting && SoundReady(musicPending.file)) { SoundUse m = musicPending; musicWaiting = false; PlayMusic(m, musicPendingFade, musicPendingFrom); }   // (read now: it starts)
        float base = CatVolume(SND_MUSIC);
        if (musicV) { musicLevel = std::min(1.f, musicLevel + (float)dt / std::max(0.01f, musicFadeS)); musicV->SetVolume(musicLevel * musicUse.volume * base); }
        for (MusicOut& o : musicOut) {
            o.level -= (float)dt / o.fade;
            if (o.level <= 0) { StopVoice(o.v); o.v = nullptr; } else o.v->SetVolume(o.level * o.vol * base);
        }
        musicOut.erase(std::remove_if(musicOut.begin(), musicOut.end(), [](const MusicOut& o) { return !o.v; }), musicOut.end());
    }

void App::PlayUi(int k) {
        // k: 0 picking, 1 using, 2 going back (3 a text appearing, 4 a letter typing in: nothing yet - they come back with the new screens)
        if (k < 0 || k > 2) return;
        SoundSet& set = k == 0 ? playerSounds.uiHover : k == 1 ? playerSounds.uiClick : playerSounds.uiBack;
        if (set.empty() || uiClock - uiSoundAt[k] < 0.05) return;
        uiSoundAt[k] = uiClock; PlaySoundIn(SND_MENUS, set);
    }







