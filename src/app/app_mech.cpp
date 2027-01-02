// app_mech.cpp : part of App (app.h) - the mech (E1): driving him in play, his camera, his guns' shots, what the pilot sees, and the Mech
// editor with its live picture. What he does is worked out in src/game/mech.cpp.
#include "app.h"

static const double kDeg = 180 / 3.14159265358979;

// ---------------------------------------------------------------- the project's mechs
void App::LoadMechs() {
        mechBook = MechBook{}; std::string t; if (vfsRead(projectDir + "/mechs.txt", t)) mechBook.read(t); mechDirty = false; mechFor.clear(); edFor.clear(); edSel = 0; edGun = -1; if (GuessCockpits()) mechDirty = true;
        if (!mechBook.mechs.empty()) LogI("Mechs: " + std::to_string(mechBook.mechs.size()) + ", guns: " + std::to_string(mechBook.guns.size()));
    }
bool App::GuessCockpits() {   // a mech without a cockpit: "Mech01_cockpit..." goes to the mech whose model is called "Mech01..."; the pilot: whoever has a "pilot_idle" ("-": none, on purpose)
        bool ch = false; for (MechDef& d : mechBook.mechs) for (const auto& kv : meshModels) {
            const MeshModel& m = kv.second; auto has = [&](const char* n) { for (const MeshPart& p : m.parts) if (p.name == n) return true; return false; }; const std::string n = Lower(kv.first); const size_t at = n.find("cockpit");
            if (d.cockpitModel.empty() && at != std::string::npos && has("stick_move")) { std::string who = n.substr(0, at); while (!who.empty() && (who.back() == '_' || who.back() == ' ' || who.back() == '-')) who.pop_back(); if (!who.empty() && Lower(d.model).rfind(who, 0) == 0) { d.cockpitModel = kv.first; ch = true; } }
            if (d.pilotModel.empty() && m.findClip("pilot_idle") >= 0) { d.pilotModel = kv.first; ch = true; } }
        // a gun without any sounds: sounds/guns/<its name>_start, _loop and _end.wav
        for (MechGun& g : mechBook.guns) if (g.sndUp.empty() && g.sndFire.empty() && g.sndDown.empty() && !projectDir.empty()) { std::string n = Lower(g.name); for (char& c : n) if (c == ' ') c = '_'; const char* part[3] = { "_start.wav", "_loop.wav", "_end.wav" }; std::string* to[3] = { &g.sndUp, &g.sndFire, &g.sndDown }; for (int i = 0; i < 3; i++) if (const std::string f = "guns/" + n + part[i]; vfsExists(SoundsDir() + "/" + f)) { *to[i] = f; ch = true; } if (!g.sndFire.empty()) LogI(g.name + ": its sounds are " + g.sndFire + " and what belongs to it"); }
        // what happens in the cockpit when he starts (lamps, sounds): the project's .json that names this cockpit's model
        std::error_code ec; for (MechDef& d : mechBook.mechs) if (d.cabinClips.empty() && d.cockpitModel.size() > 1 && !projectDir.empty()) for (const auto& e : fs::directory_iterator(fs::u8path(projectDir), ec)) {
            const std::string f = e.path().filename().u8string(); if (ExtOf(f) != ".json" || Lower(f).find("cockpit") == std::string::npos) continue; CockpitClips c; std::string t; if (!vfsRead(projectDir + "/" + f, t) || !c.parse(t)) continue;
            for (const std::string& n : c.models) if (Lower(n).rfind(Lower(d.cockpitModel), 0) == 0) { d.cabinClips = f; ch = true; LogI("Mech " + d.name + ": his cockpit's clips are " + f); break; } if (!d.cabinClips.empty()) break; }
        return ch;
    }
void App::SaveMechs() { if (projectDir.empty()) return; std::ofstream f(fs::u8path(projectDir + "/mechs.txt"), std::ios::binary); f << mechBook.text(); mechDirty = false; mechFor.clear(); }
bool App::MechReady(const MechDef& d, MechRig& rig, MechClips& c, std::string& was) {   // his bones and clips, worked out again when he is another one
        auto mi = meshModels.find(d.model); if (mi == meshModels.end() || mi->second.parts.empty()) return false;
        std::string key = d.name + "|" + d.model + "|" + d.clips + "|" + std::to_string((size_t)&mi->second) + "|" + std::to_string(mi->second.raw.size()); for (const MechSocket& s : d.sockets) key += "|" + s.bone + "," + s.aim; key += d.torso + d.hips + d.cockpit; for (const MechLeg& l : d.leg) key += l.thigh + l.shin + l.foot;
        if (key == was) return true; was = key; rig.make(d, mi->second); c = MechClips{};
        if (mechDemo.by.size() && d.name == "Demo") c = mechDemo; else { std::string t; if (!d.clips.empty() && vfsRead(projectDir + "/" + d.clips, t) && !c.parse(t)) LogW("The mech's clips could not be read: " + d.clips); }
        const int told = (int)c.by.size(), n = measureClips(mi->second, rig, c); LogI("Mech " + d.name + ": " + std::to_string(told) + " clips from " + (d.clips.empty() ? "no file" : d.clips) + ", " + std::to_string(n) + " measured from the animation" + (rig.legs() ? "" : ", NO LEGS found") + (c.find("mech_walk") ? ", walks " + std::to_string(c.find("mech_walk")->speed) + " px/s" : ", NO mech_walk clip"));
        return true;
    }
bool App::MechActive() { const MechDef* d = !playMode ? nullptr : hg.deployed ? hg.choice.def(mechBook) : mechBook.played(); if (!d || !MechReady(*d, mechRig, mechClips, mechFor)) return false; mechDef = hg.deployed ? hg.choice.worn(*d) : *d; return true; }
void App::MechStart() {   // play begins (or he comes back at the spawn)
        const bool begins = !mechOn; cabin = Cockpit{}; mechCalm = MechCalm{}; mechFree = false; mechFreeYaw = mechFreePitch = 0; cabinYaw = player.yaw; cabinPitch = player.pitch;
        mech.place(player.feet, player.yaw); mech.load(mechDef, mechBook); if (!foeWarm) FoesReset(); foeWarm = false; mechOff = mechDying = -1; pilotHit.clear(); pilotHandT = 20; mechShove = V3{ 0, 0, 0 }; mechOffReady = false; ownBodyOk = false; mechShells.clear(); mechCamSet = false; mechTracers.clear(); mechFlash.clear(); mechHintT = 12; MechQuiet(); mechOn = true; if (begins && (!demoDrive || demoBoot)) MechBootStart();
    }
void App::MechQuiet() { for (auto& v : mechGunV) { if (v) StopVoice(v); v = nullptr; } }
void App::MechStop() { MechQuiet(); if (mechOn) mechPic.ok = false; mechOn = false; mechTracers.clear(); mechFlash.clear(); mechShells.clear(); FoesReset(); foeWarm = false; mechOff = mechDying = -1; }
void App::MechSize() {   // the engine's player is his box: the camera, zones and loading go by it
        const double k = MechK(); player.halfW = 1.25 * k; player.height = 8.2 * k; player.eyeH = 7.4 * k; player.stepH = 1.2 * k;
    }

void App::TakeMechClips(const std::string& path, const MeshModel& m) {   // an imported mech: the *clips*.json files beside his file come into the project too
        if ((m.findClip("mech_walk") < 0 && m.findClip("cockpit_power_on") < 0) || projectDir.empty()) return; std::error_code ec;
        for (const auto& e : fs::directory_iterator(fs::u8path(path).parent_path(), ec)) { const std::string n = e.path().filename().u8string(); if (Lower(n).find("clip") == std::string::npos || ExtOf(n) != ".json") continue; fs::copy_file(e.path(), fs::u8path(projectDir) / e.path().filename(), fs::copy_options::overwrite_existing, ec); LogI("Taken along with " + m.name + ": " + n); }
        mechFor.clear(); edFor.clear();
    }

// ---------------------------------------------------------------- driving him
void App::MechDrive(const Controls& c, double dt) {
        if (!mechOn || length(mech.feet - player.feet) > 3 * mechDef.scale) MechStart();   // (put somewhere else: a spawn, a teleporter)
        MechSize(); MechOrders o; o.go = c.stick ? c.stickY : (float)(c.forward - c.back); if (c.stick && std::fabs(o.go) < 0.3f) o.go = 0; o.turn = c.stick ? (float)c.stickX : (float)(c.right - c.left); o.run = c.sprint;
        MechBootStep(dt); MechDarkStep(dt); const bool starting = mechBoot >= 0 || mechOff >= 0 || mech.move == Mech::Boot || mech.move == Mech::Off; if (play.dead() || starting) o = MechOrders{};
        { V3 e, f; MechCamera(e, f, 0); }   // (he aims from where the camera is)
        const bool freeNow = mechCockpit && Playing() && !menuOn && (Down(VK_MENU) || pad.down(PadButton::RightStick));   // held: he looks round in his cabin, torso and guns stay where they aim
        if (freeNow && !mechFree) { mechAimYaw = player.yaw; mechAimPitch = player.pitch; mechAimHeading = mech.heading; } if (!freeNow && mechFree) { player.yaw = mechAimYaw + (mech.heading - mechAimHeading); player.pitch = mechAimPitch; } mechFree = freeNow;
        const double ay = mechFree ? mechAimYaw + (mech.heading - mechAimHeading) : player.yaw, ap = mechFree ? mechAimPitch : player.pitch;
        const double k = MechK(); const V3 look{ std::sin(ay) * std::cos(ap), std::sin(ap), std::cos(ay) * std::cos(ap) }; const double skip = std::max(0.0, dot(mech.feet + V3{ 0, 6 * k, 0 } - mechEye, look)) + 6 * k; Hit h;   // (from behind him: past himself)
        const V3 from = mechEye + look * (mechCockpit ? 3.0 * k : skip); mechAim = from + look * 400; if (world->rayFar(from, look, 400, h, 2)) mechAim = V3{ h.px, h.py, h.pz }; { MechMet m; if (MechMeets(from, look, length(mechAim - from), 0, m)) mechAim = from + look * m.t; } o.aim = mechAim; o.hasAim = !play.dead() && !starting;
        const bool mine = Playing() && GetForegroundWindow() == hwnd && !menuOn; if (mine) { o.fire[0] = Down(VK_LBUTTON) || pad.down(PadButton::LeftTrigger); o.fire[1] = Down(VK_RBUTTON) || pad.down(PadButton::RightTrigger); } if (starting) o.fire[0] = o.fire[1] = false; if (demoDrive) { o.fire[0] = mechDemoFire; o.fire[1] = mechDemoFire; }
        for (size_t s = 0; s < mechDef.sockets.size() && s < 2; s++) if (!mechDef.sockets[s].left) std::swap(o.fire[0], o.fire[1]); else break;
        const CockpitNow cn = [&] { CockpitNow q; q.go = o.go; q.turn = o.turn; const double h = std::max(dt, 1e-3); if (!mechFree) { q.aimYaw = (float)(std::remainder(ay - cabinYaw, 2 * 3.14159265358979) / h / 2.2); q.aimPitch = (float)((ap - cabinPitch) / h / 1.6); } cabinYaw = ay; cabinPitch = ap; return q; }();
        const double head0 = mech.heading; mech.step(mechDef, mechRig, mechClips, mechBook, o, dt, [&](V3 at, V3& v, bool& g) -> V3 { v.x += mechShove.x; v.z += mechShove.z; mechShove = mechShove * std::exp(-dt * 4); return MechWalk(at, v, g, &mech, k, dt); }, [&](double x, double z, double fromY, double& y, V3& n) { return MechGroundAt(x, z, fromY, k, y, n); });
        player.feet = mech.feet; player.vel = mech.vel; player.onGround = mech.onGround;
        if (mechFree) player.yaw += std::remainder(mech.heading - head0, 2 * 3.14159265358979);   // (looking round: his head goes with the cabin)
        mechCalm.step(mech, mechDef, mechRig, mechCamSet ? mechCamY : mech.feet.y, mechSeen, starting ? mechOff >= 0 ? nullptr : &mechAim : &mechAim, dt);
        {   // his cabin: what moves in it, and the shaking
            CockpitNow q = cn; const double v = mech.vel.x * std::sin(mech.heading) + mech.vel.z * std::cos(mech.heading); const MechClipInfo* fast = mechClips.find("mech_run"); const double top = std::max(1.0, (fast ? fast->speed : 46.0) * mech.px(mechDef)); q.speed = (float)std::clamp(v / top, -1.0, 1.0);
            q.power = std::min(1.f, 0.15f + 0.45f * std::fabs(q.speed) + 0.2f * (mech.spin[0] + mech.spin[1])); q.onSpot = std::fabs(q.speed) < 0.05f; q.braking = std::fabs(o.go) < 0.3f && std::fabs(q.speed) > 0.05f;
            for (const std::string& e : mech.events) cabin.event(e, mech.run > 0.5f, false); for (const MechShot& s : mech.shots) cabin.event(mechDef.sockets[s.socket].left ? "gun_l" : "gun_r", false, s.gun->heavy);
            cabin.shake = std::clamp(settings.screenShake * mechDef.shake, 0.f, 1.5f); CockpitStep(q, dt);
        }
        // what is heard
        for (const std::string& e : mech.events) {
            if (e == "step_l" || e == "step_r" || e == "land" || e == "land_hard") { const float loud = e[0] == 's' ? 1.f : e == "land" ? 1.2f : 1.5f; SoundSet set; for (const std::string& f : mechDef.steps) { SoundUse u; u.file = f; u.pitchVar = 0.04f; set.sounds.push_back(u); } set.last = mechStepLast; if (const SoundUse* u = set.pick(soundSeed)) { mechStepLast = (int)(u - &set.sounds[0]); if (e[0] == 's' && mechCockpit) soundPan = playerSounds.stepPan * (e == "step_l" ? -1.f : 1.f); PlaySoundIn(SND_MOVEMENT, *u, loud); soundPan = 0; }   // (in his cockpit: from the side of the foot that came down)
                if (e[0] == 's') MechDust(e == "step_l" ? 0 : 1, 1 + 0.7f * mech.run, false); else MechDust(-1, e == "land" ? 1.f : 1.6f, true);
                if (e == "land_hard" && !CockpitOn()) camShake = std::max(camShake, 0.5f * mechDef.shake); }
            if (e == "heat_high") MechSay({ "heat_critical" }); if (e == "overheat") MechDark(false); if (e == "crash" || e == "crash_small") MechCrash(mech, mechDef, mechRig, e != "crash");
            for (int s = 0; s < 2 && s < (int)mechDef.sockets.size(); s++) {
                const std::string side = mechDef.sockets[s].left ? "_l" : "_r"; const MechGun* g = mechBook.gun(mechDef.sockets[s].gun); if (!g) continue; auto snd = [&](const std::string& f, bool loop) -> IXAudio2SourceVoice* { if (f.empty()) return nullptr; SoundUse u; u.file = f; u.pitchVar = 0.02f; return PlaySoundIn(SND_WEAPONS, u, 0.8f * g->loud, nullptr, 0, loop); };
                if (e == "gun_up" + side) snd(g->sndUp, false); if (e == "gun_empty" + side) MechSay({ mechDef.sockets[s].left ? "left_arm" : "right_arm", "empty" });
                if (e == "gun_fire" + side || e == "gun_both" + side) { if (g->heavy || g->cannon() || g->laser()) snd(g->sndFire, false); else { if (mechGunV[s]) StopVoice(mechGunV[s]); mechGunV[s] = snd(g->sndFire, true); } }
                if (e == "gun_stop" + side) { if (mechGunV[s]) StopVoice(mechGunV[s]); mechGunV[s] = nullptr; snd(g->sndDown, false); }
            }
        }
        // his shots: from the muzzle to the point he aims at when the gun looks that way, else where it really looks
        ownBodyOk = false; for (const MechShot& q : mech.shots) { const MeshModel* gm = MechGunModel(mechDef.sockets[q.socket], *q.gun); V3 at, dir; if (!gm || !MechMuzzle(q.socket, *q.gun, *gm, at, dir, q.barrel)) continue; const V3 to = normalize(mechAim - at); if (dot(to, dir) > std::cos(6 / kDeg)) dir = to; MechShoot(*q.gun, V3{ mech.feet.x, at.y, mech.feet.z }, at, dir, 0); }
        FoesStep(dt);
        MechShellsStep(dt); DestructStep(dt); mechScreenT += dt;
        for (MechTracer& t : mechTracers) t.t += (float)dt; mechTracers.erase(std::remove_if(mechTracers.begin(), mechTracers.end(), [](const MechTracer& t) { return t.beam > 0 ? t.t > t.beam : t.t * 260 > t.len + 8; }), mechTracers.end());
        for (MechGlow& g : mechFlash) g.t -= (float)dt; mechFlash.erase(std::remove_if(mechFlash.begin(), mechFlash.end(), [](const MechGlow& g) { return g.t <= 0; }), mechFlash.end());
        mechHintT = std::max(0.f, mechHintT - (float)dt); if (paused) MechQuiet();
    }
const MeshModel* App::MechGunModel(const MechSocket& s, const MechGun& g) { auto i = meshModels.find(s.left && !g.modelL.empty() ? g.modelL : g.modelR.empty() ? g.modelL : g.modelR); return i == meshModels.end() ? nullptr : &i->second; }

// ---------------------------------------------------------------- his picture: him, his guns with their barrels turning
void App::MechPose(const Mech& a, const MechDef& d, const MechRig& rig, MechPicture& p) {
        p.ok = false; if (!rig.m || a.pose.size() != rig.m->parts.size() * 9) return; const MeshModel& m = *rig.m;
        std::vector<MeshVert> bv = m.posedFrom(a.pose, nullptr, &a.reach);
        for (int s = 0; s < 2 && s < (int)rig.aim.size(); s++) if (a.armOff(d, s) && rig.aim[s] >= 0 && m.vpart.size() == bv.size()) {   // (an arm that was shot off: all its points in one, inside him)
            std::vector<char> arm(m.parts.size(), 0); for (size_t q = 0; q < arm.size(); q++) for (int i = (int)q, n = 0; i >= 0 && n < 64; i = m.parts[i].parentPart, n++) if (i == rig.aim[s]) arm[q] = 1; const V3 c = rig.torso >= 0 ? m.partCarry(a.pose, rig.torso, { m.jointRest(rig.torso) }, nullptr, &a.reach)[0] : V3{ 0, 20, 0 }; for (size_t i = 0; i < bv.size(); i++) if (m.vpart[i] < arm.size() && arm[m.vpart[i]]) { bv[i].p[0] = (float)c.x; bv[i].p[1] = (float)c.y; bv[i].p[2] = (float)c.z; } }
        UploadMeshVerts(p.body, m, bv); p.body.mesh = true; p.body.tex = GpuModel(m.name).tex; if (d.painted()) if (auto t = HgPaintTex(m, d.mask, d.wear)) p.body.tex = t; p.at = mechObject(a, d, m); p.ok = true;
        for (int s = 0; s < 2; s++) {
            p.gunOn[s] = false; if (s >= (int)d.sockets.size() || a.armOff(d, s)) continue; const MechGun* g = mechBook.gun(d.sockets[s].gun); const MeshModel* gm = g ? MechGunModel(d.sockets[s], *g) : nullptr; if (!gm || !mechGunObject(a, d, rig, s, *g, *gm, p.gunAt[s])) continue;
            const std::vector<double> gp = mechGunPose(a, s, *gm, d.sockets[s].left);
            UploadMeshVerts(p.gun[s], *gm, gm->posedFrom(gp)); p.gun[s].mesh = true; p.gun[s].tex = GpuModel(gm->name).tex; p.gunOn[s] = true; if (const uint32_t* c = d.wear[0] || d.wear[1] ? d.wear : d.paint; !g->mask.empty() && (c[0] || c[1])) if (auto t = HgPaintTex(*gm, g->mask, c)) p.gun[s].tex = t;   // (a gun wears the paint of the mech that carries it)
        }
    }
void App::MechDrawPicture(const MechPicture& p, int pass, V3 cam, bool body) {   // body: false - out of his own cockpit: only his guns
        if (!p.ok) return; if (body) DrawObject(p.at, pass, cam, &p.body); const bool bolted = &p == &mechPic && mechCockpit && !mechSeen.pose.empty(); const double way = mech.heading + mech.torso / kDeg;
        for (int s = 0; s < 2; s++) { if (!p.gunOn[s]) continue; if (!bolted) { DrawObject(p.gunAt[s], pass, cam, &p.gun[s]); continue; }   // first person: bolted to the cabin, worked out here from the same eyes and the same shaking it is drawn with (shadows too, or the aiming guns' shadow would wander over them)
            const MechGun* g = mechBook.gun(mechDef.sockets[s].gun); const MeshModel* gm = g ? MechGunModel(mechDef.sockets[s], *g) : nullptr; WorldObject o; if (gm && mechGunObject(mechSeen, mechDef, mechRig, s, *g, *gm, o, [&](V3 q) { return cockpitWorld(cabin, mechEye, way, q); })) DrawObject(o, pass, cam, &p.gun[s]); }
    }
bool App::MechMuzzle(int s, const MechGun& g, const MeshModel& gm, V3& at, V3& dir, int barrel) const {   // where a shot starts and where it goes: the gun you see (in first person the one bolted to his cabin)
        if (mechCockpit && !mechSeen.pose.empty()) return mechSeen.muzzle(mechDef, mechRig, s, g, gm, at, dir, barrel); return mech.muzzle(mechDef, mechRig, s, g, gm, at, dir, barrel);
    }

// ---------------------------------------------------------------- the camera: behind and above him, or his cockpit (its horizon stays calm)
void App::MechCamera(V3& eye, V3& fwd, double dt) {   // (dt 0: where it is, without moving on)
        const double  k = MechK(), cabLook = mechCockpit && mechBoot >= 0 ? 0.9 / kDeg : 0; const CockpitClip* bc = cabLook > 0 ? cabinClips.find("cockpit_power_on") : nullptr; const V3 bl = bc ? bc->lookAt(mechBoot) * cabLook : V3{ 0, 0, 0 };   // (starting him up: where the pilot looks)
        const double yaw = player.yaw - bl.y, cp = std::clamp(player.pitch + bl.z, -1.2, 1.2); const V3 d{ std::sin(yaw) * std::cos(cp), std::sin(cp), std::cos(yaw) * std::cos(cp) };
        if (!mechCamSet) mechCamY = mech.feet.y; { const double up = (mech.feet.y - mechCamY) * std::min(1.0, dt * 8); mechCamY += up; mechSeen.feet.y += up; }   // (steps and slopes: the view glides)
        const V3 base{ mech.feet.x, mechCamY, mech.feet.z }; V3 want;
        if (mechCockpit && mechRig.cockpit >= 0) {   // 
            mechEye = mech.eyeAt(mechDef, mechRig, mechCamY);   // (his eyes stay calm: the cabin round him takes the shaking)
        } else {
            const V3 head = base + V3{ 0, 8.2 * k, 0 }; V3 e = d * (-(double)heroCamDist * 3.6 * k) + V3{ std::cos(yaw) * 3.4 * k, 3.1 * k, -std::sin(yaw) * 3.4 * k }; const double L = length(e); e = e * (1 / std::max(1e-6, L)); double at = L; Hit h; if (world->raycast(head, e, L + 0.5, h)) at = std::max(0.5, h.t - 0.5);
            mechCamAt = !mechCamSet || at < mechCamAt ? at : mechCamAt + (at - mechCamAt) * std::min(1.0, dt * 4); mechEye = head + e * mechCamAt;
        }
        mechCamSet = true; eye = mechEye; fwd = normalize(d);
    }

// ---------------------------------------------------------------- what the pilot sees
void App::MechHud(ImDrawList* dl) {
        const float ui = settings.uiScale, cx = vx + rw * 0.5f, cy = vy + rh * 0.5f; const ImU32 c = IM_COL32(170, 255, 200, 220), dim = IM_COL32(170, 255, 200, 90), black = IM_COL32(0, 0, 0, 150);
        MechFoeHud(dl); if (mechBoot >= 0 || mechOff >= 0) return;   // (he is only just waking up: nothing to aim with yet)
        if (!mechFree) for (int i = 0; i < 4; i++) { const float dx = i == 0 ? 1.f : i == 1 ? -1.f : 0.f, dy = i == 2 ? 1.f : i == 3 ? -1.f : 0.f; const ImVec2 a(cx + dx * 8 * ui, cy + dy * 8 * ui), b(cx + dx * 18 * ui, cy + dy * 18 * ui); dl->AddLine(a, b, black, 4 * ui); dl->AddLine(a, b, c, 1.6f * ui); } if (!mechFree) dl->AddCircleFilled(ImVec2(cx, cy), 1.6f * ui, c);
        // the ring: where the guns really look now (they follow the crosshair)
        const double far1 = std::max(20.0, length(mechAim - mech.feet)); for (int s = 0; s < 2 && s < (int)mechDef.sockets.size(); s++) { const MechGun* g = mechBook.gun(mechDef.sockets[s].gun); const MeshModel* gm = g ? MechGunModel(mechDef.sockets[s], *g) : nullptr; V3 at, dir; ImVec2 p; if (gm && !mech.armOff(mechDef, s) && MechMuzzle(s, *g, *gm, at, dir) && CockpitSees(at + dir * far1 - camPos) && Project(at + dir * far1, p)) { dl->AddCircle(p, 7 * ui, black, 20, 4 * ui); dl->AddCircle(p, 7 * ui, mech.spin[s] > 0.99f ? IM_COL32(255, 190, 90, 230) : c, 20, 1.6f * ui); } }
        const bool dash = CockpitOn(), own1 = dash && screenGlass[0].on, own2 = dash && screenGlass[1].on;   // (what his cockpit's own screens and dials show isn't written over them again)
        // his legs against his torso: the line is where the legs point
        const ImVec2 o(cx, vy + rh - 74 * ui); const float R = 34 * ui; if (!own2) dl->AddCircle(o, R, dim, 40, 1.5f * ui); const double rel = std::remainder(mech.heading - player.yaw, 2 * 3.14159265358979); const ImVec2 lg(o.x + (float)std::sin(rel) * R, o.y - (float)std::cos(rel) * R); if (!own2) dl->AddLine(o, lg, c, 3 * ui);
        if (!own2) for (int s : { -1, 1 }) { const double a = std::remainder(mech.heading + mech.torso / kDeg - player.yaw, 2 * 3.14159265358979) + s * 0.35; dl->AddLine(o, ImVec2(o.x + (float)std::sin(a) * R, o.y - (float)std::cos(a) * R), dim, 1.5f * ui); }
        char b[96]; const double v = std::hypot(mech.vel.x, mech.vel.z) * 3.6; snprintf(b, sizeof b, "%.0f km/h", v); if (!own1) dl->AddText(ImGui::GetFont(), 17 * ui, ImVec2(o.x + R + 14 * ui, o.y - 9 * ui), c, b);
        if (!own1) for (int s = 0; s < 2 && s < (int)mechDef.sockets.size(); s++) { const bool l = mechDef.sockets[s].left; const std::string& n = mechDef.sockets[s].gun; const int left1 = mech.left(mechDef, mechBook, s); char am[24] = ""; if (!n.empty() && left1 >= 0) snprintf(am, sizeof am, "   %d", left1); snprintf(b, sizeof b, "%s  %s%s", l ? "L" : "R", n.empty() ? "-" : n.c_str(), am); const float tw = ImGui::GetFont()->CalcTextSizeA(15 * ui, 9999, 0, b).x; dl->AddText(ImGui::GetFont(), 15 * ui, ImVec2(l ? cx - 150 * ui - tw : cx + 150 * ui, o.y - 8 * ui), mech.spin[s] > 0.05f ? IM_COL32(255, 190, 90, 230) : dim, b); }
        if (mechHintT > 0) { const char* t = "W S: walk    A D: turn the legs    Mouse: torso and guns    Left / right button: guns    Shift: run    F2: cockpit    Alt: look round in it    F5: editor"; const float full = ImGui::GetFont()->CalcTextSizeA(16 * ui, 9999, 0, t).x, fs1 = 16 * ui * std::min(1.f, (rw - 40.f) / std::max(1.f, full)); const ImVec2 q = ImGui::GetFont()->CalcTextSizeA(fs1, 9999, 0, t); const int al = (int)(230 * std::min(1.f, mechHintT)); dl->AddRectFilled(ImVec2(cx - q.x / 2 - 12 * ui, vy + 26 * ui), ImVec2(cx + q.x / 2 + 12 * ui, vy + 54 * ui), IM_COL32(0, 0, 0, al / 2), 4 * ui); dl->AddText(ImGui::GetFont(), fs1, ImVec2(cx - q.x / 2, vy + 31 * ui), IM_COL32(200, 255, 220, al), t); }
    }

// ---------------------------------------------------------------- the Mech editor
static bool PickName(const char* label, std::string& v, const std::vector<std::string>& all, const char* none = nullptr) {
    bool ch = false; if (ImGui::BeginCombo(label, v.empty() ? (none ? none : "-") : v.c_str())) { if (none && ImGui::Selectable(none, v.empty())) { v.clear(); ch = true; } for (const std::string& n : all) if (ImGui::Selectable(n.c_str(), n == v)) { v = n; ch = true; } ImGui::EndCombo(); } return ch;
}
static bool V3Drag(const char* label, V3& v, float step = 0.05f) { float f[3] = { (float)v.x, (float)v.y, (float)v.z }; if (!ImGui::DragFloat3(label, f, step, -200, 200, "%.2f")) return false; v = V3{ f[0], f[1], f[2] }; return true; }

void App::MechWindow() {
        if (!mechWin) return;
        ImGui::SetNextWindowSize(ImVec2(1180, 720), ImGuiCond_FirstUseEver); if (!ImGui::Begin("Mech editor", &mechWin)) { ImGui::End(); return; }
        std::vector<std::string> bodies, all = AllModelNames(), names, guns; for (auto& kv : meshModels) if (!kv.second.parts.empty() && kv.first.rfind("@", 0) != 0) bodies.push_back(kv.first); for (const MechDef& d : mechBook.mechs) names.push_back(d.name); for (const MechGun& g : mechBook.guns) guns.push_back(g.name); std::sort(bodies.begin(), bodies.end());
        auto touch = [&](bool b) { if (b) mechDirty = true; return b; }; edSel = std::clamp(edSel, 0, std::max(0, (int)mechBook.mechs.size() - 1));
        ImGui::SetNextItemWidth(220); if (!names.empty()) { std::string n = names[edSel]; if (PickName("##mech", n, names)) for (int i = 0; i < (int)names.size(); i++) if (names[i] == n) { edSel = i; edFor.clear(); } ImGui::SameLine(); }
        if (ImGui::Button("+ New mech")) { MechDef d; int k = 1; do d.name = "Mech " + std::to_string(k++); while (mechBook.find(d.name)); mechBook.mechs.push_back(d); edSel = (int)mechBook.mechs.size() - 1; edFor.clear(); mechDirty = true; }
        ImGui::SameLine(); if (ImGui::Button("+ New gun")) { MechGun g; int k = 1; do g.name = "Gun " + std::to_string(k++); while (mechBook.gun(g.name)); mechBook.guns.push_back(g); mechDirty = true; }
        ImGui::SameLine(); if (ImGui::Button("Import models...")) ImportModelsDialog(); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Blockbench files (.bbmodel): a mech or a gun, with its bones and animations");
        if (mechBook.mechs.empty()) { ImGui::TextWrapped("No mech yet. Import his model, then \"+ New mech\"."); ImGui::End(); if (mechDirty) SaveMechs(); return; }
        MechDef& d = mechBook.mechs[edSel];
        ImGui::SameLine(); ImGui::BeginDisabled(!meshModels.count(d.model)); if (ImGui::Button("Try him out")) { mechBook.use = d.name; SaveMechs(); ImGui::EndDisabled(); ImGui::End(); StartPlay(); return; } ImGui::EndDisabled(); if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Starts playing with this mech. F5: back here"); ImGui::SameLine(); if (ImGui::Button("Place on the map")) PlaceMech(d.name); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Another mech on the open map: he stands calm until you hit him, then he fights back");
        // ---- his picture
        const float side = std::max(330.f, ImGui::GetContentRegionAvail().x * 0.36f); const ImVec2 sz(std::max(160.f, ImGui::GetContentRegionAvail().x - side - 10), std::max(160.f, ImGui::GetContentRegionAvail().y - 62)); const ImVec2 p0 = ImGui::GetCursorScreenPos(); ImGui::BeginGroup(); ImDrawList* dl = ImGui::GetWindowDrawList();
        ImGui::InvisibleButton("##mechpic", sz, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight); const bool over = ImGui::IsItemHovered(), held = ImGui::IsItemActive(); ImGuiIO& io = ImGui::GetIO();
        if (held && ImGui::IsMouseDown(ImGuiMouseButton_Right)) { edAimYaw = std::clamp(edAimYaw + io.MouseDelta.x * 0.35f, -170.f, 170.f); edAimPitch = std::clamp(edAimPitch - io.MouseDelta.y * 0.25f, -60.f, 60.f); } else if (held) { edYaw -= io.MouseDelta.x * 0.008f; edPitch = std::clamp(edPitch + io.MouseDelta.y * 0.006f, -0.2f, 1.45f); }
        if (over && io.MouseWheel != 0) edDist = std::clamp(edDist * (io.MouseWheel > 0 ? 0.88f : 1.14f), 0.25f, 4.f);
        dl->AddRectFilled(p0, ImVec2(p0.x + sz.x, p0.y + sz.y), IM_COL32(38, 42, 48, 255));
        const bool ready = MechReady(d, edRig, edClips, edFor); mechPicWant = sz; if (!ready) { mechPicOn = false; dl->AddText(ImVec2(p0.x + 14, p0.y + 14), IM_COL32(220, 220, 220, 255), "Pick his model on the right."); }
        else {
            if (edModelWas != edFor) { edModelWas = edFor; edMech = Mech{}; }
            const double dt = std::clamp((double)io.DeltaTime, 0.0, 0.05); MechOrders o; o.go = edGo == 1 || edGo == 2 ? 1.f : edGo == 3 ? -1.f : 0.f; o.run = edGo == 2; o.turn = edGo == 4 ? -1.f : edGo == 5 ? 1.f : 0.f; o.hasAim = true; const double ya = edMech.heading + edAimYaw / kDeg, pa = edAimPitch / kDeg; const V3 mid = edMech.feet + V3{ 0, 30 * edMech.px(d), 0 }; o.aim = mid + V3{ std::sin(ya) * std::cos(pa), std::sin(pa), std::cos(ya) * std::cos(pa) } * 80.0; o.fire[0] = edFire[0]; o.fire[1] = edFire[1];
            if (dt > 0) edMech.step(d, edRig, edClips, mechBook, o, dt, [&](V3 at, V3& v, bool& g) { at = at + v * dt; at.y = 0; v.y = 0; g = true; return at; }, [](double, double, double, double& y, V3& n) { y = 0; n = V3{ 0, 1, 0 }; return true; });
            if (length(edMech.feet) > 4000) edMech.place({ 0, 0, 0 }, edMech.heading);
            const MeshModel& m = meshModels.find(d.model)->second; const double tall = std::max(1.0, m.sy / std::max(1e-6, m.unitScale) * edMech.px(d)), R = tall * 1.9 * edDist; const V3 look = edMech.feet + V3{ 0, tall * 0.52, 0 }; const double a = edMech.heading + edYaw; mechPicEye = look + V3{ std::sin(a) * std::cos(edPitch), std::sin(edPitch), std::cos(a) * std::cos(edPitch) } * R; const V3 f = normalize(look - mechPicEye);
            mechPicVP = XMMatrixLookToLH(XMVectorZero(), XMVectorSet((float)f.x, (float)f.y, (float)f.z, 0), XMVectorSet(0, 1, 0, 0)) * XMMatrixPerspectiveFovLH(XMConvertToRadians(40), sz.x / sz.y, 0.1f, 900); mechPicOn = true;
            auto P = [&](V3 w, ImVec2& q) { bool ok; ViewerProject(mechPicVP, mechPicEye, p0, sz, w, q, ok); return ok; }; auto L = [&](V3 s, V3 e, ImU32 col, float th) { ImVec2 x, y; if (P(s, x) && P(e, y)) dl->AddLine(x, y, col, th); };
            dl->PushClipRect(p0, ImVec2(p0.x + sz.x, p0.y + sz.y), true);
            const double u = std::max(0.25, (double)d.scale / 4), gx = std::floor(edMech.feet.x / u) * u, gz = std::floor(edMech.feet.z / u) * u; for (int i = -12; i <= 12; i++) { L({ gx + i * u, 0, gz - 12 * u }, { gx + i * u, 0, gz + 12 * u }, IM_COL32(110, 118, 128, 70), 1); L({ gx - 12 * u, 0, gz + i * u }, { gx + 12 * u, 0, gz + i * u }, IM_COL32(110, 118, 128, 70), 1); }   // (the floor, a block a square at scale 4)
            if (mechPicSRV) dl->AddImage((ImTextureID)(intptr_t)mechPicSRV.Get(), p0, ImVec2(p0.x + sz.x, p0.y + sz.y));
            for (int s = 0; s < (int)d.sockets.size() && s < 2; s++) {   // the point a gun turns round, its muzzle, where it looks
                if (edRig.socket[s] < 0) continue; ImVec2 q; const V3 piv = edMech.point(d, edRig, edRig.aim[s], m.jointRest(edRig.aim[s] >= 0 ? edRig.aim[s] : edRig.socket[s])), so = edMech.point(d, edRig, edRig.socket[s], m.jointRest(edRig.socket[s]) + d.sockets[s].off);
                if (edMarks) { if (P(piv, q)) { dl->AddCircle(q, 7, IM_COL32(255, 210, 80, 255), 16, 2); } if (P(so, q)) dl->AddCircleFilled(q, 4, IM_COL32(90, 200, 255, 255)); }
                const MechGun* g = mechBook.gun(d.sockets[s].gun); const MeshModel* gm = g ? MechGunModel(d.sockets[s], *g) : nullptr; V3 at, dir; if (!gm || !edMech.muzzle(d, edRig, s, *g, *gm, at, dir)) continue;
                if (edMarks) { L(at, at + dir * 60.0, IM_COL32(255, 90, 80, 170), 1.5f); if (P(at, q)) dl->AddCircleFilled(q, 4, IM_COL32(255, 90, 80, 255)); }
                for (const MechShot& sh : edMech.shots) if (sh.socket == s) { edFlash[s] = 0.05f; } if (edFlash[s] > 0) { edFlash[s] -= (float)dt; if (P(at + dir * 0.4, q)) { dl->AddCircleFilled(q, 13, IM_COL32(255, 170, 60, 120)); dl->AddCircleFilled(q, 6, IM_COL32(255, 245, 200, 255)); } L(at, at + dir * 60.0, IM_COL32(255, 225, 150, 220), 2.5f); }
            }
            if (edZone >= 0 && edZone < (int)d.zones.size()) for (const PartBox& b : m.partBoxes(edMech.pose, nullptr, &edMech.reach)) if (d.zoneOf(m.parts[b.part].name) == edZone) {   // the picked damage zone's boxes
                V3 c8[8]; for (int i = 0; i < 8; i++) c8[i] = edMech.toWorld(d, b.c + b.x * (i & 1 ? 1.0 : -1.0) + b.y * (i & 2 ? 1.0 : -1.0) + b.z * (i & 4 ? 1.0 : -1.0)); const int e[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } }; for (auto& k : e) L(c8[k[0]], c8[k[1]], IM_COL32(120, 255, 150, 200), 1.5f); }
            dl->PopClipRect();
            dl->AddText(ImVec2(p0.x + 10, p0.y + 8), IM_COL32(200, 205, 212, 200), "Left drag: look round him    Right drag: aim    Wheel: closer");
        }
        const char* gos[6] = { "Stand", "Walk", "Run", "Back", "Turn left", "Turn right" }; for (int i = 0; i < 6; i++) { if (i) ImGui::SameLine(); if (ImGui::RadioButton(gos[i], edGo == i)) edGo = i; }
        for (int s = 0; s < 2 && s < (int)d.sockets.size(); s++) { if (s) ImGui::SameLine(); ImGui::Checkbox(("Fire " + d.sockets[s].name + "##f" + std::to_string(s)).c_str(), &edFire[s]); } ImGui::SameLine(); ImGui::Checkbox("Points and lines", &edMarks); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Yellow ring: the point the gun turns round. Blue: where it is mounted. Red: its muzzle and where it looks"); ImGui::SameLine(); if (ImGui::SmallButton("Aim straight")) edAimYaw = edAimPitch = 0;
        ImGui::EndGroup(); ImGui::SameLine();
        // ---- his numbers
        ImGui::BeginChild("##mechside", ImVec2(0, 0)); ImGui::PushItemWidth(-130);
        if (ImGui::CollapsingHeader("The mech", ImGuiTreeNodeFlags_DefaultOpen)) {
            char nm[64]; snprintf(nm, sizeof nm, "%s", d.name.c_str()); if (ImGui::InputText("Name", nm, sizeof nm) && nm[0] && !mechBook.find(nm)) { if (mechBook.use == d.name) mechBook.use = nm; d.name = nm; mechDirty = true; }
            if (touch(PickName("Model", d.model, bodies))) { d.sockets.clear(); d.zones.clear(); auto mi = meshModels.find(d.model); if (mi != meshModels.end()) d.guess(mi->second); if (d.clips.empty()) { const std::vector<std::string> js = MechClipFiles(); if (!js.empty()) d.clips = js[0]; } edFor.clear(); }
            touch(PickName("Clip numbers", d.clips, MechClipFiles(), "none")); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Lorey's .json that belongs to the animations: speeds, steps. It lies in the project's folder");
            touch(ImGui::DragFloat("Size", &d.scale, 0.02f, 0.5f, 20, "%.2f")); if (auto mi = meshModels.find(d.model); mi != meshModels.end()) ImGui::TextDisabled("%.1f blocks tall", mi->second.sy / mi->second.unitScale * d.scale / 16);
            if (ready) { const MechClipInfo* w = edClips.find("mech_walk"); if (w && std::fabs(w->speed) > 0.5f) ImGui::TextDisabled("walks %.1f blocks a second", w->speed * d.scale / 16); else ImGui::TextColored(ImVec4(1, 0.6f, 0.3f, 1), "He cannot walk: his model has no \"mech_walk\" animation, or no legs (l_thigh, l_shin, l_foot ...)"); }
            touch(ImGui::DragFloat("Torso turns up to", &d.torsoMax, 1, 0, 180, "%.0f deg")); touch(ImGui::DragFloat("Torso speed", &d.torsoSpeed, 1, 10, 720, "%.0f deg/s")); touch(ImGui::DragFloat("Gun speed", &d.gunSpeed, 1, 10, 720, "%.0f deg/s")); touch(ImGui::DragFloat("Turning while walking", &d.walkTurn, 0.5f, 5, 180, "%.0f deg/s"));
            touch(ImGui::SliderFloat("Starts and stops", &d.starts, 0.5f, 2.5f, "%.2f x")); if (ImGui::IsItemHovered()) ImGui::SetTooltip("How fast he gets going and stops: 1 as animated, higher is lighter"); touch(ImGui::Checkbox("Feet on the ground (IK)", &d.feetIK));
            touch(ImGui::SliderFloat("Walking to running", &d.runBlend, 0.05f, 1.5f, "%.2f s")); touch(ImGui::SliderFloat("Shakes the view", &d.shake, 0, 3, "%.2f x")); touch(ImGui::DragFloat("Carries up to", &d.tonsMax, 0.5f, 0, 200, d.tonsMax <= 0 ? "no limit" : "%.1f t")); touch(ImGui::DragFloat("Overheats at", &d.heatMax, 0.5f, 1, 500, "%.0f heat")); touch(ImGui::DragFloat("Cools by itself", &d.cooling, 0.02f, 0, 50, "%.2f a second"));
        }
        if (ImGui::CollapsingHeader("First person")) {
            if (touch(PickName("Cockpit", d.cockpitModel, bodies, "none")) && d.cockpitModel.empty()) d.cockpitModel = "-"; if (touch(PickName("Pilot", d.pilotModel, bodies, "none")) && d.pilotModel.empty()) d.pilotModel = "-"; if (ImGui::IsItemHovered()) ImGui::SetTooltip("Lorey's cockpit and pilot files: import them first. 0 0 0 in both is the pilot's eyes");
            std::vector<std::string> js; { std::error_code ec; if (!projectDir.empty()) for (const auto& e : fs::directory_iterator(fs::u8path(projectDir), ec)) { const std::string f = e.path().filename().u8string(); if (ExtOf(f) == ".json" && Lower(f).find("cockpit") != std::string::npos) js.push_back(f); } }
            if (touch(PickName("Starting him", d.cabinClips, js, "none"))) cabinClipsFor.clear(); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Lorey's cockpit clips .json: when the lamps, the screens and the sounds come while he is started.\nIts sounds belong in the project's sounds/cockpit folder. Space skips the start");
            ImGui::TextDisabled("F2 in play. How much it shakes: Options, Screen shake");
        }
        if (hg.enabled && ImGui::CollapsingHeader("In the menu")) {
            std::vector<std::string> ms; for (const VfsEntry& e : vfsList(projectDir + "/ui/masks")) if (!e.dir && ExtOf(e.name) == ".png") ms.push_back("ui/masks/" + e.name);
            touch(ImGui::InputText("Kind", &d.kind)); if (touch(PickName("Paint mask", d.mask, ms, "none"))) { hg.masks.clear(); hg.painted.clear(); hg.paintedOrder.clear(); } if (ImGui::IsItemHovered()) ImGui::SetTooltip("Lorey's picture that says which pixels are paint, in the project's ui/masks folder.\nThe colours below are the ones he is built in. Players change them in the game's Sandbox");
            for (int k = 0; k < 2; k++) { float q[3] = { ((d.paint[k] >> 16) & 255) / 255.f, ((d.paint[k] >> 8) & 255) / 255.f, (d.paint[k] & 255) / 255.f }; if (touch(ImGui::ColorEdit3(k ? "Second colour" : "Main colour", q))) d.paint[k] = (uint32_t)(q[0] * 255 + 0.5f) << 16 | (uint32_t)(q[1] * 255 + 0.5f) << 8 | (uint32_t)(q[2] * 255 + 0.5f); }
            for (MechGun& g : mechBook.guns) { ImGui::PushID(&g); ImGui::SeparatorText(g.name.c_str()); touch(PickName("Gun's paint mask", g.mask, ms, "none")); ImGui::PopID(); } touch(PickName("Cockpit's paint mask", d.cabinMask, ms, "none"));
            if (ImGui::Button("Show the menu")) OpenTitle(true);
        }
        const std::vector<std::string> bones = [&] { std::vector<std::string> v; auto mi = meshModels.find(d.model); if (mi != meshModels.end()) for (const MeshPart& p : mi->second.parts) v.push_back(p.name); return v; }();
        if (ImGui::CollapsingHeader("Sockets", ImGuiTreeNodeFlags_DefaultOpen)) for (size_t s = 0; s < d.sockets.size() && s < 2; s++) {
            MechSocket& k = d.sockets[s]; ImGui::PushID((int)s); ImGui::SeparatorText(k.name.c_str()); touch(PickName("Gun", k.gun, guns, "empty")); if (!k.gun.empty()) { float z = d.sizeOf(k.gun); if (ImGui::SliderFloat("Gun's size on him", &z, 0.4f, 1.5f, "x %.2f")) { z = std::round(z * 20) / 20; if (std::fabs(z - 1) < 0.01f) d.gunSize.erase(k.gun); else d.gunSize[k.gun] = z; mechDirty = true; } if (ImGui::IsItemHovered()) ImGui::SetTooltip("How big this gun looks on this mech. It stays on its mount; what it does stays the same.\nThe other arm takes the same size if it carries the same gun. Ctrl + click: type a number"); } touch(PickName("Size of the mount", k.size, { "small", "medium", "heavy" })); if (const MechGun* g2 = mechBook.gun(k.gun); g2 && g2->twoShots()) touch(ImGui::Checkbox("Both barrels at once", &k.full)); touch(V3Drag("Moved", k.off)); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Moves the mounting point: sideways, up, back (pixels of the model)");
            if (touch(PickName("Sits on bone", k.bone, bones)) || touch(PickName("Turns round", k.aim, bones))) edFor.clear(); touch(ImGui::DragFloat("Up", &k.up, 0.5f, 0, 90, "%.0f deg")); touch(ImGui::DragFloat("Down", &k.down, 0.5f, 0, 90, "%.0f deg")); touch(ImGui::DragFloat("Sideways", &k.side, 0.5f, 0, 90, "%.0f deg")); ImGui::PopID(); }
        if (ImGui::CollapsingHeader("Guns", ImGuiTreeNodeFlags_DefaultOpen)) for (size_t i = 0; i < mechBook.guns.size(); i++) {
            MechGun& g = mechBook.guns[i]; ImGui::PushID(1000 + (int)i); if (ImGui::TreeNode("g", "%s", g.name.c_str())) {
                char nm[64]; snprintf(nm, sizeof nm, "%s", g.name.c_str()); if (ImGui::InputText("Name", nm, sizeof nm) && nm[0] && !mechBook.gun(nm)) { for (MechDef& q : mechBook.mechs) { for (MechSocket& k : q.sockets) if (k.gun == g.name) k.gun = nm; if (auto z = q.gunSize.find(g.name); z != q.gunSize.end()) { const float v = z->second; q.gunSize.erase(z); q.gunSize[nm] = v; } } g.name = nm; mechDirty = true; }
                touch(PickName("Right model", g.modelR, all, "none")); touch(PickName("Left model", g.modelL, all, "same as right")); touch(V3Drag("Pivot", g.pivot)); if (ImGui::IsItemHovered()) ImGui::SetTooltip("The point of the gun that sits on the socket (pixels of the gun's model; 0 0 0 is its origin)"); touch(V3Drag("Muzzle moved", g.muzzle));
                touch(ImGui::DragFloat("Shots a minute", &g.rpm, 2, 1, 6000, "%.0f")); touch(ImGui::DragFloat("Spins up in", &g.spinUp, 0.02f, 0, 10, "%.2f s")); touch(ImGui::DragFloat("Spins down in", &g.spinDown, 0.02f, 0, 10, "%.2f s")); touch(ImGui::DragFloat("Barrels turn", &g.barrelTurn, 5, 0, 7200, "%.0f deg/s")); touch(ImGui::DragFloat("Damage", &g.damage, 0.1f, 0, 1000, "%.1f")); touch(ImGui::DragFloat("Range", &g.range, 1, 5, 2000, "%.0f blocks")); touch(ImGui::DragFloat("Spread", &g.spread, 0.01f, 0, 10, "%.2f deg")); touch(ImGui::DragFloat("Jumps back", &g.kick, 0.02f, 0, 10, "%.2f px")); touch(ImGui::Checkbox("Heavy (big recoil, single shots)", &g.heavy));
                { char bf[40]; snprintf(bf, sizeof bf, "%s", g.brief.c_str()); if (ImGui::InputText("Short name", bf, sizeof bf)) { g.brief = bf; mechDirty = true; } } touch(PickName("Fits a mount", g.size, { "small", "medium", "heavy" })); { int c = std::max(0, (int)mechBook.items.size()); (void)c; std::vector<std::string> kinds; for (const MechItem& it : mechBook.items) if (!it.ammo.empty() && std::find(kinds.begin(), kinds.end(), it.ammo) == kinds.end()) kinds.push_back(it.ammo); touch(PickName("Ammunition", g.ammo, kinds, "none")); } touch(ImGui::DragInt("Shots in the gun", &g.shots, 1, 0, 100000, g.shots <= 0 ? "never empty" : "%d")); touch(ImGui::DragFloat("Weighs", &g.tons, 0.1f, 0, 100, "%.1f t")); touch(ImGui::DragFloat("Heat of a shot", &g.heat, 0.005f, 0, 100, "%.3f"));
                bool can = g.cannon(); if (touch(ImGui::Checkbox("A cannon: waits after its shot", &can))) { if (can) g.cooldown = { 5.f }; else g.cooldown.clear(); } if (g.cannon()) { touch(ImGui::DragFloat("Waits", &g.cooldown[0], 0.05f, 0.05f, 60, "%.2f s")); touch(ImGui::SliderInt("Barrels", &g.barrels, 1, 2)); if (g.barrels > 1) touch(ImGui::DragFloat("Between the two", &g.gap, 0.01f, 0, 3, "%.2f s")); }
                if (!g.cannon()) touch(ImGui::SliderInt("Barrels, in turn", &g.barrels, 1, 4));
                touch(ImGui::SliderFloat("Loudness", &g.loud, 0, 3, "x %.2f")); if (ImGui::IsItemHovered()) ImGui::SetTooltip("How loud its shots are heard");
                bool las = g.laser(); if (touch(ImGui::Checkbox("A laser", &las))) g.beam = las ? 0.16f : 0; if (g.laser()) { touch(ImGui::DragFloat("Its beam is seen", &g.beam, 0.005f, 0.03f, 2, "%.2f s")); float q[3] = { ((g.beamColor >> 16) & 255) / 255.f, ((g.beamColor >> 8) & 255) / 255.f, (g.beamColor & 255) / 255.f }; if (touch(ImGui::ColorEdit3("Its colour", q))) g.beamColor = (uint32_t)(q[0] * 255 + 0.5f) << 16 | (uint32_t)(q[1] * 255 + 0.5f) << 8 | (uint32_t)(q[2] * 255 + 0.5f); }
                touch(ImGui::DragFloat("Shell flies", &g.speed, 1, 0, 2000, g.speed <= 0 ? "there at once" : "%.0f blocks/s")); touch(ImGui::DragFloat("Hurts around it", &g.splash, 0.05f, 0, 20, "%.1f blocks")); touch(ImGui::DragFloat("Damage to blocks", &g.blocks, 0.5f, 0, 10000, g.blocks <= 0 ? "as its damage" : "%.0f")); if (ImGui::IsItemHovered()) ImGui::SetTooltip("How much a kind of block takes: Blocks, \"Can be shot to pieces\"");
                const std::vector<std::string> snd = SoundFiles(); touch(PickName("Sound: spinning up", g.sndUp, snd, "none")); touch(PickName("Sound: firing", g.sndFire, snd, "none")); touch(PickName("Sound: spinning down", g.sndDown, snd, "none"));
                for (size_t q = 0; q < g.sndBurst.size(); q++) { ImGui::PushID(500 + (int)q); touch(PickName("##bs", g.sndBurst[q], snd)); ImGui::SameLine(); const bool off = ImGui::SmallButton("x"); ImGui::PopID(); if (off) { g.sndBurst.erase(g.sndBurst.begin() + q); mechDirty = true; break; } } if (ImGui::SmallButton("+ Sound of its shell bursting") && !snd.empty()) { g.sndBurst.push_back(snd[0]); mechDirty = true; }
                for (size_t q = 0; q < g.sndShot.size(); q++) { ImGui::PushID(700 + (int)q); touch(PickName("##ss", g.sndShot[q], snd)); ImGui::SameLine(); const bool off = ImGui::SmallButton("x"); ImGui::PopID(); if (off) { g.sndShot.erase(g.sndShot.begin() + q); mechDirty = true; break; } } if (ImGui::SmallButton("+ Sound of a single shot") && !snd.empty()) { g.sndShot.push_back(snd[0]); mechDirty = true; }
                if (ImGui::SmallButton("Remove this gun")) { for (MechDef& q : mechBook.mechs) for (MechSocket& k : q.sockets) if (k.gun == g.name) k.gun.clear(); mechBook.guns.erase(mechBook.guns.begin() + i); mechDirty = true; ImGui::TreePop(); ImGui::PopID(); break; } ImGui::TreePop(); } ImGui::PopID(); }
        if (ImGui::CollapsingHeader("Damage zones")) {
            ImGui::TextWrapped("Which bones belong to which part of him. Click a zone to see it. The torso's at 0: he is destroyed. An arm: its gun is gone. A leg: he limps.");
            for (int z = 0; z < (int)d.zones.size(); z++) { ImGui::PushID(2000 + z); if (ImGui::Selectable(d.zones[z].name.c_str(), edZone == z, 0, ImVec2(150, 0))) edZone = edZone == z ? -1 : z; ImGui::SameLine(); ImGui::SetNextItemWidth(90); touch(ImGui::DragFloat("health", &d.zones[z].hp, 1, 1, 10000, "%.0f")); ImGui::PopID(); }
            if (edZone >= 0 && edZone < (int)d.zones.size()) for (const std::string& b : bones) { bool on = d.zoneOf(b) == edZone; if (ImGui::Checkbox((b + "##z").c_str(), &on)) { for (MechZone& q : d.zones) q.bones.erase(std::remove(q.bones.begin(), q.bones.end(), b), q.bones.end()); if (on) d.zones[edZone].bones.push_back(b); mechDirty = true; } }
        }
        if (ImGui::CollapsingHeader("Footsteps")) { const std::vector<std::string> snd = SoundFiles(); for (size_t i = 0; i < d.steps.size(); i++) { ImGui::PushID(3000 + (int)i); touch(PickName("##st", d.steps[i], snd)); ImGui::SameLine(); if (ImGui::SmallButton("x")) { d.steps.erase(d.steps.begin() + i); mechDirty = true; ImGui::PopID(); break; } ImGui::PopID(); } if (ImGui::SmallButton("+ Sound") && !snd.empty()) { d.steps.push_back(snd[0]); mechDirty = true; } }
        ImGui::PopItemWidth(); ImGui::EndChild(); ImGui::End();
        if (mechDirty && !ImGui::IsAnyItemActive()) SaveMechs();
    }
std::vector<std::string> App::MechClipFiles() const { std::vector<std::string> v; for (const VfsEntry& e : vfsList(projectDir)) if (!e.dir && e.name.size() > 5 && Lower(e.name.substr(e.name.size() - 5)) == ".json" && Lower(e.name).find("clip") != std::string::npos) v.push_back(e.name); return v; }

void App::RenderMechPicture() {   // the editor's picture of him, into its own see-through picture (like the 3D viewer)
        if (!mechPicOn || !mechWin || mechPicWant.x < 16) return; mechPicOn = false; const int w = (int)mechPicWant.x, h = (int)mechPicWant.y;
        if (w != mechPicW || h != mechPicH || !mechPicSRV) {
            if (mechPicSRV) retired.push_back(mechPicSRV); mechPicW = w; mechPicH = h; mechPicRTV.Reset(); mechPicSRV.Reset(); mechPicDSV.Reset();
            D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)w; d.Height = (UINT)h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
            ComPtr<ID3D11Texture2D> t, z; HR(dev->CreateTexture2D(&d, nullptr, &t)); HR(dev->CreateRenderTargetView(t.Get(), nullptr, &mechPicRTV)); HR(dev->CreateShaderResourceView(t.Get(), nullptr, &mechPicSRV)); d.Format = DXGI_FORMAT_D32_FLOAT; d.BindFlags = D3D11_BIND_DEPTH_STENCIL; HR(dev->CreateTexture2D(&d, nullptr, &z)); HR(dev->CreateDepthStencilView(z.Get(), nullptr, &mechPicDSV));
        }
        MechPose(edMech, mechBook.mechs[edSel], edRig, edPic); if (!edPic.ok) return;
        const float none4[4] = { 0, 0, 0, 0 }; ctx->ClearRenderTargetView(mechPicRTV.Get(), none4); ctx->ClearDepthStencilView(mechPicDSV.Get(), D3D11_CLEAR_DEPTH, 1, 0);
        ID3D11ShaderResourceView* none[10] = {}; ctx->PSSetShaderResources(0, 10, none); ctx->OMSetRenderTargets(1, mechPicRTV.GetAddressOf(), mechPicDSV.Get()); D3D11_VIEWPORT v{ 0, 0, (float)w, (float)h, 0, 1 }; ctx->RSSetViewports(1, &v);
        ctx->OMSetBlendState(bsOff.Get(), nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(dsOn.Get(), 0); ctx->RSSetState(rsCull.Get());
        PreviewCB pc{}; XMStoreFloat4x4((XMFLOAT4X4*)pc.vp, mechPicVP); pc.light[0] = 0.5f; pc.light[1] = 0.8f; pc.light[2] = 0.4f; ctx->UpdateSubresource(cbPreview.Get(), 0, nullptr, &pc, 0, 0);
        ctx->VSSetConstantBuffers(2, 1, cbPreview.GetAddressOf()); ctx->PSSetConstantBuffers(2, 1, cbPreview.GetAddressOf()); ctx->VSSetShaderResources(123, 1, chunkSRV.GetAddressOf());
        ctx->IASetInputLayout(layout.Get()); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->VSSetShader(vsPreview.Get(), nullptr, 0); ctx->PSSetShader(psPreview.Get(), nullptr, 0);
        ctx->PSSetShaderResources(0, 1, texArray.GetAddressOf()); ctx->PSSetShaderResources(14, 1, emitArray.GetAddressOf()); ctx->PSSetSamplers(0, 1, sampBlocks.GetAddressOf());
        const bool cullWas = cullOn; cullOn = false; for (int pass = 0; pass < 2; pass++) MechDrawPicture(edPic, pass, mechPicEye); cullOn = cullWas; ctx->PSSetShaderResources(0, 10, none);
    }

// ---------------------------------------------------------------- the quick look: a mech of plain boxes is driven, and pictured (empty: fine)
std::string App::MechSelfTest(int& n) {
        const MechBook keepBook = mechBook; const V3 home = player.feet; const double yaw0 = player.yaw, pitch0 = player.pitch; const bool drive0 = demoDrive; const float cd0 = heroCamDist, hour0 = settings.timeOfDay; const size_t n0 = objects.size(); (void)n0; settings.timeOfDay = 13;
        MeshModel body, gun; MechDef d; MechGun g; demoMech(body, gun, d, g, mechDemo); d.name = "Demo"; MeshModel cab; demoCabin(cab); d.cockpitModel = cab.name; meshModels[cab.name] = cab; modelGpu.erase(cab.name); const std::string bn = body.name, gn = gun.name; meshModels[bn] = body; meshModels[gn] = gun; modelGpu.erase(bn); modelGpu.erase(gn); mechBook = MechBook{}; mechBook.mechs.push_back(d); mechBook.guns.push_back(g); mechBook.use = d.name; mechFor.clear();
        const int bx = (int)std::floor(home.x), by = (int)std::floor(home.y) + 26, bz = (int)std::floor(home.z); const BlockId st = reg.find("stone"), br = reg.find("bricks"); auto floorOf = [&](bool on) { for (int x = -14; x <= 14; x++) for (int z = -10; z <= 44; z++) { world->set(bx + x, by, bz + z, on ? st : AIR); if (z >= 16 && z < 26) world->set(bx + x, by + 1, bz + z, on ? br : AIR); if (std::abs(z - 44) < 1) for (int y = 1; y < 10; y++) world->set(bx + x, by + y, bz + z, on ? br : AIR); } }; floorOf(true);
        auto shot = [&](const char* name) { for (int k = 0; k < 6; k++) { RenderWorld(backRTV.Get()); if (k == 5) { ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::NewFrame(); MechHud(ImGui::GetForegroundDrawList()); ImGui::Render(); ctx->OMSetRenderTargets(1, backRTV.GetAddressOf(), nullptr); ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData()); char p[256]; snprintf(p, sizeof p, "%s/%02d_%s.png", shotDir.c_str(), ++n, name); SaveShot(std::string(p)); Log(p); } swap->Present(0, 0); retired.clear(); } };
        std::string bad; demoDrive = true; demoCtl = Controls{}; player.flying = false; player.feet = { bx + 0.5, by + 1.0, bz + 0.5 }; player.vel = { 0, 0, 0 }; player.yaw = 0; player.pitch = -0.12; heroCamDist = 4; mechHits = 0; auto go = [&](double s) { for (int k = 0; k < (int)(s * 60); k++) UpdateGame(1 / 60.0); };
        go(1); if (!mechOn) bad += " he is not driven"; const V3 a = mech.feet; demoCtl.forward = true; go(2.6); const V3 b = mech.feet; shot("mech_walks"); go(1.6); const V3 c = mech.feet; demoCtl.forward = false; go(1.5); if (b.z - a.z < 6) bad += " he does not walk"; if (c.y < by + 1.5) bad += " he does not step up";
        demoCtl.right = true; const double h0 = mech.heading; go(1); demoCtl.right = false; const double turned = std::remainder(mech.heading - h0, 2 * 3.14159265358979) * kDeg; go(0.6); if (turned < 15) bad += " his legs do not turn right"; if (std::fabs(std::remainder(mech.heading + mech.torso / kDeg - std::atan2(mechAim.x - mech.feet.x, mechAim.z - mech.feet.z), 2 * 3.14159265358979)) > 0.12) bad += " his torso does not follow the view";
        player.yaw += 0.35; go(0.5); mechDemoFire = true; go(2.2); shot("mech_fires"); const int hits = mechHits; mechDemoFire = false; if (mech.rounds[0] < 5 || mech.rounds[1] < 5) bad += " his guns do not fire"; if (hits < 5) bad += " his shots hit nothing"; mechCockpit = true; const float shk = settings.screenShake; settings.screenShake = 1; go(0.3); shot("mech_cockpit"); if (!CockpitOn()) bad += " no cockpit round him"; { const double y0 = player.yaw, p0 = player.pitch; player.yaw -= 0.55; player.pitch = -0.45; demoCtl.forward = true; go(0.2); demoCtl.forward = false; shot("mech_cockpit_side"); player.yaw = y0; player.pitch = p0; } settings.screenShake = shk; mechCockpit = false;
        {   // starting him up, in a cabin of plain boxes: dark at first, lit at the end, and then he drives
            player.pitch = -0.3; mechOn = false; demoBoot = true; const float shk2 = settings.screenShake; settings.screenShake = 0; cabinClipsFor = "|" + projectDir; cabinClips.parse("{\"fps\":24,\"clips\":{\"cockpit_power_on\":{\"seconds\":4,\"events\":[[40,\"lamps_red\"],[44,\"light_on\"],[48,\"mech_power_on\"],[52,\"screen_mech_on\"],[90,\"lamps_green\"]]}}}"); go(0.1); const bool begun = mechBoot >= 0; go(0.9); shot("mech_boot_dark"); const float l0 = cabinLights.light; go(1.6); shot("mech_boot_half"); go(6); demoBoot = false; shot("mech_boot_done"); if (!begun || l0 > 0.01f || mechBoot >= 0 || mech.move == Mech::Boot) bad += " he does not start up"; mechCockpit = false; player.pitch = -0.12;
// a tracer before a wall is seen, the same one behind it is not
            settings.screenShake = shk2; cabinClipsFor.clear(); player.yaw = 0; player.pitch = -0.12; go(1.5); fx.clear(); mechTracers.clear(); mechFlash.clear(); auto px = [&](std::vector<uint8_t>& v) { for (int k = 0; k < 6; k++) { RenderWorld(backRTV.Get()); if (k == 5) SaveShot("", &v); swap->Present(0, 0); retired.clear(); } };
            const V3 ahead = normalize(V3{ 0, -0.16, 1 }); Hit w; if (!world->raycast(mechEye, ahead, 90, w)) bad += " no wall to shoot behind"; else {
                int box[4] = { 0, 0, 0, 0 }; auto tracer = [&](double far1) { MechTracer t; t.dir = V3{ 1, 0, 0 }; t.from = mechEye + ahead * far1 - t.dir * 3.5; t.len = 7; t.t = 7 / 260.f; mechTracers.assign(1, t); ImVec2 p0, p1; if (Project(t.from, p0) && Project(t.from + t.dir * 7, p1)) { box[0] = (int)std::min(p0.x, p1.x); box[1] = (int)std::max(p0.x, p1.x); box[2] = (int)p0.y - 5; box[3] = (int)p0.y + 5; } };
                // (only the strip of the picture where it flies: the rest of it still settles)
                auto changed = [&](const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) { int c1 = 0; for (int y = std::max(0, box[2]); y <= box[3] && y < ch; y++) for (int x = std::max(0, box[0]); x <= box[1] && x < cw; x++) { const size_t i = ((size_t)y * cw + x) * 4; if (i + 3 < a.size() && i + 3 < b.size() && std::abs(a[i] - b[i]) + std::abs(a[i + 1] - b[i + 1]) + std::abs(a[i + 2] - b[i + 2]) > 90) c1++; } return c1; };
                std::vector<uint8_t> a0, a1, a2, a3; px(a0); tracer(w.t * 0.7); px(a1); const int before = changed(a0, a1); shot("mech_tracer"); mechTracers.clear(); px(a2); tracer(w.t + 4); px(a3); const int behind = changed(a2, a3); mechTracers.clear();
                Log("mech: a tracer changes " + std::to_string(before) + " pixels before a wall, " + std::to_string(behind) + " behind it"); if (before < 30 || behind > before / 10) bad += " tracers and walls"; }
            player.pitch = -0.12;
        }
        {   // shells: they fly, burst and dig a crater; what hangs loose falls; afterwards everything stands again
            const BlockDef wasBr = reg.get(br); BlockDef soft = wasBr; soft.breaks = 50; reg.put(br, soft); MechGun& q = mechBook.guns[0]; const MechGun wasGun = q; q.cooldown = { 0.6f }; q.speed = 120; q.range = 200; q.splash = 3.2f; q.blocks = 260; q.shots = 50; q.heavy = true; q.heat = 4; mech.load(mechDef, mechBook); broken.clear(); destructMs = 0;
            mechCockpit = false; player.yaw = 0; player.pitch = -0.02; go(0.8); const int left0 = mech.left(mechDef, mechBook, 0); mechDemoFire = true; go(1.5); shot("mech_flak"); mechDemoFire = false; go(1.2); const size_t gone = broken.size(); shot("mech_crater"); mechCockpit = true; go(0.3); shot("mech_cockpit_flak"); mechCockpit = false; const int used = left0 - mech.left(mechDef, mechBook, 0);
            const Broken one = gone ? broken[0] : Broken{ 0, 0, 0, AIR }; RestoreBroken(); const bool back = gone && world->get(one.x, one.y, one.z) == one.was; if (gone < 12 || !back || used < 2 || mech.heat < 1) bad += " shells and craters"; Log("mech: " + std::to_string(used) + " shells from the left gun, " + std::to_string(gone) + " blocks broken, back again " + (back ? "yes" : "NO") + ", heat " + std::to_string(mech.heat) + ", the breaking took at most " + std::to_string(destructMs) + " ms of a frame");
            reg.put(br, wasBr); q = wasGun; fx.clear(); mechShells.clear();
        }
        Log("mech: walked " + std::to_string(b.z - a.z) + " blocks in 2.6 s, up a step to " + std::to_string(c.y - by) + ", legs turned " + std::to_string(turned) + " degrees in a second, " + std::to_string(mech.rounds[0]) + " and " + std::to_string(mech.rounds[1]) + " shots, " + std::to_string(hits) + " hits" + (bad.empty() ? "" : " - FAILED:" + bad));
        bad += FoesSelfTest(n, bx, by, bz);
        {   // the editor, with its live picture
            mechWin = true; edSel = 0; edFor.clear(); edGo = 1; edFire[0] = edFire[1] = true; edZone = 1; const float keepFont = ImGui::GetStyle().FontScaleMain; ImGui::GetStyle().FontScaleMain = keepFont * 0.6f; const std::string pd = projectDir;
            for (int f = 0; f < 90; f++) { ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::GetIO().DeltaTime = 1 / 30.f; ImGui::NewFrame(); ImGui::SetNextWindowPos(ImVec2(0, 0)); ImGui::SetNextWindowSize(ImVec2((float)rw, (float)rh)); MechWindow(); ImGui::SetWindowSize("Mech editor", ImVec2((float)rw, (float)rh)); ImGui::Render(); RenderMechPicture(); const float black[4] = { 0, 0, 0, 1 }; ctx->OMSetRenderTargets(1, backRTV.GetAddressOf(), nullptr); ctx->ClearRenderTargetView(backRTV.Get(), black); D3D11_VIEWPORT v{ 0, 0, (float)rw, (float)rh, 0, 1 }; ctx->RSSetViewports(1, &v); ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
                if (f == 89) { char p[256]; snprintf(p, sizeof p, "%s/%02d_mech_editor.png", shotDir.c_str(), ++n); SaveShot(std::string(p)); Log(p); } swap->Present(0, 0); retired.clear(); }
            if (!edPic.ok || !edPic.gunOn[0] || edMech.rounds[0] < 3) { bad += " the editor's picture"; Log("mech editor: FAILED"); } mechWin = false; edGo = 0; edFire[0] = edFire[1] = false; edZone = -1; ImGui::GetStyle().FontScaleMain = keepFont;
        }
        floorOf(false); MechStop(); mechBook = keepBook; mechDirty = false; mechDemo = MechClips{}; mechFor.clear(); edFor.clear(); edModelWas.clear(); edMech = Mech{}; mechRig = MechRig{}; edRig = MechRig{}; meshModels.erase("demo_cabin"); modelGpu.erase("demo_cabin"); cabinOk = pilotOk = false; meshModels.erase(bn); meshModels.erase(gn); modelGpu.erase(bn); modelGpu.erase(gn); fx.clear();
        demoDrive = drive0; demoCtl = Controls{}; heroCamDist = cd0; settings.timeOfDay = hour0; player.applySize(game.player); player.feet = home; player.vel = { 0, 0, 0 }; player.yaw = yaw0; player.pitch = pitch0; heroCamSet = false; camShake = 0; return bad;
    }
