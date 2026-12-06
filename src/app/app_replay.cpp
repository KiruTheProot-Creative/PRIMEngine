// app_replay.cpp : part of App (app.h) - replays: your own play recorded and played back as a benchmark (like Source's demo files)
#include "app.h"

std::vector<std::string> App::ReplayFiles() const {   // the project's replays, newest first
        std::vector<std::pair<fs::file_time_type, std::string>> v; std::error_code ec;
        std::string dir = ReplayDir(); if (dir.empty()) return {};
        for (auto& e : fs::directory_iterator(fs::u8path(dir), ec)) if (e.is_regular_file(ec) && e.path().extension() == ".prr") v.push_back({ e.last_write_time(ec), e.path().u8string() });
        std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first > b.first; });
        std::vector<std::string> out; for (auto& p : v) out.push_back(p.second); return out;
    }

void App::StartRecording() {   // from the editor: the game starts at the spawn, and everything you do is recorded until F8 (or stopping play)
        if (playMode || !world || ReplayDir().empty()) return;
        StartPlay(true); if (!playMode) return;
        recRep = Replay{}; recRep.world = CurrentWorld(); recRep.build = PRIM_BUILD;
        { std::time_t now = std::time(nullptr); char tb[64]; std::strftime(tb, sizeof tb, "%Y-%m-%d %H:%M", std::localtime(&now)); recRep.when = tb; }
        recRep.hour = settings.timeOfDay; recRep.weather = weather.target; recRep.wetness = weather.wetness; recRep.puddles = weather.puddles;
        recWeatherAuto = weather.autoChange; weather.autoChange = false;   // (the weather as it is: a replay plays back with the same - runs compare fairly)
        recOn = true; recT = 0;
        Toast("Recording a replay - play as usual. F8 ends it (or stop playing)");
    }

void App::StopRecording(bool save) {
        if (!recOn) return;
        recOn = false; weather.autoChange = recWeatherAuto;
        if (!save) return;
        if (recRep.frames.size() < 30) { Toast("Replay too short: not kept"); return; }
        std::error_code ec; fs::create_directories(fs::u8path(ReplayDir()), ec);
        std::string name = "replay " + recRep.when; for (char& c : name) if (c == ':') c = '-';
        std::string path = ReplayDir() + "/" + name + ".prr";
        for (int k = 2; fs::exists(fs::u8path(path), ec); k++) path = ReplayDir() + "/" + name + " (" + std::to_string(k) + ").prr";
        if (!saveReplay(fs::u8path(path).string(), recRep)) { Toast("Couldn't save the replay"); return; }
        char b[256]; snprintf(b, sizeof b, "Replay saved (%.0f s): Benchmark > Replays plays it back", recRep.length()); Toast(b);
        Log("replay saved: " + path + " (" + std::to_string(recRep.frames.size()) + " frames, " + std::to_string(recRep.events.size()) + " key presses)");
    }

void App::RecordFrame(double dt) {   // after each frame of play: where Samus is, where she looks, what is held
        if (!recOn || !playMode || loadingOn || bootOn) return;
        recT += (float)dt;
        ReplayFrame f; f.t = recT; f.feet = player.feet; f.vel = player.vel; f.yaw = (float)player.yaw; f.pitch = (float)player.pitch; f.ball = player.ball ? 1 : 0;
        if (GetForegroundWindow() == hwnd) for (int vk = 1; vk < 256; vk++) if (vk != VK_F8 && (GetAsyncKeyState(vk) & 0x8000)) f.hold(vk);
        recRep.frames.push_back(f);
    }

void App::StartReplay(const std::string& path) {   // play a replay back as a benchmark: the world loads around its start first, then it runs
        if (playMode || !world || bench.on || bench.loading) return;
        Replay r; if (!loadReplay(fs::u8path(path).string(), r) || r.frames.size() < 2) { Toast("Couldn't read that replay"); return; }
        if (r.world != CurrentWorld()) { Toast("That replay was recorded in the world \\"" + r.world + "\\" - open it first"); return; }
        playRep = std::move(r); playClock = 0; playIdx = 0; playEv = 0;
        StartPlay(false); if (!playMode) return;
        settings.timeOfDay = playRep.hour;
        if (playRep.weather >= 0 && playRep.weather < (int)weatherTypes().size()) weather.set(playRep.weather, true);
        weather.wetness = playRep.wetness; weather.puddles = playRep.puddles; playWeatherAuto = weather.autoChange; weather.autoChange = false;
        bench = Bench{}; bench.replay = true; bench.replayPath = path; bench.replayName = fs::u8path(path).stem().u8string(); bench.keepS = settings;
        bench.keepFeet = player.feet; bench.keepYaw = player.yaw; bench.keepPitch = player.pitch; bench.keepFly = player.flying;
        bench.loading = true; Capture(false); ReplayPlace();
        BeginLoading(false);   // (everything around its start loaded first, the same way every run)
    }

void App::ReplayPlace() {   // waiting to start: Samus where the replay starts
        if (playRep.frames.empty()) return;
        const ReplayFrame& f = playRep.frames[0];
        player.feet = f.feet; player.vel = { 0, 0, 0 }; player.yaw = f.yaw; player.pitch = f.pitch;
    }

void App::ReplayStep(double dt) {   // each frame, before the game: this moment of the replay - its keys held, its key presses
        playClock += dt; bench.t = playClock;
        size_t i = playRep.frameAt((float)playClock, playIdx);
        replayHeld = &playRep.frames[i];
        while (playEv < playRep.events.size() && playRep.events[playEv].frame <= i) {
            const ReplayEvent& e = playRep.events[playEv++];
            if (e.kind == 0) OnKey((WPARAM)e.value, e.repeat != 0); else if (e.kind == 1) OnWheel(e.value);
        }
        playIdx = i; mouseDX = mouseDY = 0;   // (the view comes from the replay, not the mouse)
        if (playClock >= playRep.length()) FinishBench();
    }

void App::ReplayPose() {   // after Samus moved: exactly where the replay has her (so it never drifts - what she does on the way is the game's own)
        if (playRep.frames.empty()) return;
        V3 f; float y, p; playRep.poseAt((float)playClock, playIdx, f, y, p);
        player.feet = f; player.yaw = y; player.pitch = p; player.vel = playRep.frames[playIdx].vel;
    }
