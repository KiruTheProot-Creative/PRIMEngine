// clipsounds.cpp : see clipsounds.h
#include "clipsounds.h"
#include "stairs.h"
#include "../core/json.h"
#include <algorithm>
#include <cctype>
#include <cmath>

namespace mc {

static std::string low(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
bool looksLikeClipSounds(const std::string& n) { const std::string l = low(n); return l.size() > 5 && l.compare(l.size() - 5, 5, ".json") == 0 && l.find("sounds") != std::string::npos; }

std::vector<ClipMark> clipMarksFrom(const Json& a) {
    std::vector<ClipMark> v;
    for (size_t i = 0; i < a.size(); i++) { const Json& q = a[i]; ClipMark m; m.frame = (float)q["frame"].num(); m.set = q["set"].str(); m.volume = (float)q["volume"].num(1); m.pitch = (float)q["pitch"].num(1); m.chance = (float)q["chance"].num(1); m.ground = q["ground"].num() != 0; if (!m.set.empty()) v.push_back(m); }
    return v;
}
static void words(const Json& o, std::map<std::string, std::string>& out) { for (const auto& kv : o.o) if (!kv.second.str().empty()) out[kv.first] = kv.second.str(); }

bool ClipSounds::read(const std::string& text, std::string* err) {
    Json j; std::string e; if (!parseJson(text, j, &e)) { if (err) *err = e; return false; }
    if (j["sets"].type != Json::Object || (j["clips"].type != Json::Object && j["events"].type != Json::Object)) { if (err) *err = "no \"sets\" and \"clips\" in it"; return false; }
    fps = (float)std::max(1.0, j["fps"].num(24));
    for (const auto& kv : j["sets"].o) {
        const Json& s = kv.second; ClipSoundKind k; k.group = s["group"].str(); k.positional = s["positional"].num() != 0; k.loop = s["loop"].num() != 0;
        for (size_t i = 0; i < s["files"].size(); i++) { SoundUse u; u.file = s["files"][i].str(); u.volume = (float)s["volume"].num(1); u.pitchVar = (float)s["pitch_var"].num(0.05); if (!u.empty()) k.sounds.sounds.push_back(u); }
        if (!k.sounds.empty()) sets[kv.first] = k;
    }
    for (const auto& kv : j["clips"].o) clips[kv.first] = clipMarksFrom(kv.second);
    for (const auto& kv : j["finishers"].o) if (!kv.second["hero_clip"].str().empty()) finishers[kv.second["hero_clip"].str()] = clipMarksFrom(kv.second["sounds"]);
    words(j["events"], events); words(j["player_slots"], playerSlots); words(j["skeleton_slots"], skeletonSlots); words(j["surface_to_ground"], grounds);
    for (const auto& m : j["enemy_slots"].o) for (const auto& kv : m.second.o) { std::vector<std::string> v; if (!kv.second.str().empty()) v.push_back(kv.second.str()); for (const Json& q : kv.second.a) if (!q.str().empty()) v.push_back(q.str()); if (!v.empty()) enemySlots[m.first][kv.first] = v; }
    if (!j["ground_if_none"].str().empty()) groundIfNone = j["ground_if_none"].str();
    return true;
}

std::string ClipSounds::groundOf(const std::string& surface) const {
    auto i = grounds.find(surface); if (i != grounds.end()) return i->second;
    const std::string l = low(surface); if (sets.count("step_" + l)) return l;
    for (const auto& p : { std::pair<const char*, const char*>{ "sand", "dirt" }, { "organic", "mud" }, { "glass", "ice" } }) if (l == p.first && sets.count(std::string("step_") + p.second)) return p.second;   // (nothing of its own yet: what comes nearest)
    return groundIfNone;
}
std::vector<std::string> ClipSounds::files() const { std::vector<std::string> v; for (const auto& kv : sets) for (const SoundUse& u : kv.second.sounds.sounds) v.push_back(u.file); return v; }

void clipMarks(const std::vector<ClipMark>& marks, float fps, float from, float to, std::vector<const ClipMark*>& out) { for (const ClipMark& m : marks) { const float at = m.frame / fps; if (at > from && at <= to) out.push_back(&m); } }

std::vector<ClipNow> heroPlaying(const MeshModel& m, const HeroClips& c, const HeroState& s) {
    std::vector<ClipNow> v;
    auto len = [&](const std::string& n) { const int i = m.findClip(n); return i < 0 ? 0.f : std::max(0.01f, m.clips[i].length); };
    auto loop = [&](const std::string& n, float t, float w, bool stride) { const float L = len(n); if (L > 0) v.push_back({ n, std::fmod(std::max(0.f, t), L), L, true, w, stride }); };
    if (s.ledgeMode) {   // (4: a ladder or a wall - the climber's own)
        if (s.ledgeMode == 4) return v;
        const float g = len(c.ledgeGrab);
        if (s.ledgeMode == 1) { if (g > 0 && s.ledgeT < g) v.push_back({ c.ledgeGrab, s.ledgeT, g }); }
        else { const std::string& n = s.ledgeMode == 3 ? c.waterExit : c.ledgeClimb; if (len(n) > 0) v.push_back({ n, s.ledgeT, len(n) }); }
        return v;
    }
    const float shot = s.shot == HeroShot::None ? 0.f : s.shotW, ground = (1 - s.wAir) * (1 - s.wSwim) * (1 - shot);
    if (s.shot != HeroShot::None && s.shot != HeroShot::Lying && s.shotClip >= 0 && s.shotClip < (int)m.clips.size()) {
        const float L = std::max(0.01f, m.clips[s.shotClip].length); const bool round = s.shot == HeroShot::Rest || s.shot == HeroShot::Winded;
        v.push_back({ m.clips[s.shotClip].name, round ? std::fmod(s.shotT, L) : s.shotT, L, round, s.shotW });
    }
    const float up = ground * (1 - s.wCrouch) * s.wMove, side = std::min(1.f, s.wBack + s.wSideL + s.wSideR), onStairs = up * (1 - side) * (1 - s.wEight) * s.wStair, gait = up * (1 - side) * (1 - s.wEight) * (1 - s.wStair);
    auto phase = [&](const std::string& n, float ph, float w) { loop(n, ph * len(n), w, true); };
    if (s.wStair > 0) { phase(StairClips::name(s.stairKind, s.stairWay, false), s.stairWalkPh, onStairs * (1 - s.wStairRun)); phase(StairClips::name(s.stairKind, s.stairWay, true), s.stairRunPh, onStairs * s.wStairRun); }
    phase(c.walk, s.phase, gait * (1 - s.wRun) * (1 - s.wSprint)); phase(c.run, s.phase, gait * s.wRun * (1 - s.wSprint)); phase(c.sprint, s.phase, gait * s.wSprint);
    if (s.wEight > 0 && c.eight) { const std::string* n8[8] = { &c.walkGuard, &c.walkFR, &c.strafeRight, &c.walkBR, &c.walkBack, &c.walkBL, &c.strafeLeft, &c.walkFL };
        for (int i = 0; i < 8; i++) phase(*n8[i], s.phase8, up * s.wEight * s.w8[i]); }
    else { phase(c.walkBack, s.phaseBack, up * s.wBack); phase(c.strafeLeft, s.phaseSide, up * s.wSideL); phase(c.strafeRight, s.phaseSide, up * s.wSideR); }
    phase(c.crouchWalk, s.phaseCrouch, ground * s.wCrouch * s.wMove);
    if (s.wSwim > 0.5f) { const float w = s.wSwim * (1 - shot) * s.wSwimMove, on = 1 - s.wUnder;
        loop(c.swim, s.tSwim, w * on * (1 - s.wSwimFast), true); loop(c.swimFast, s.tSwim, w * on * s.wSwimFast, true); loop(c.under, s.tSwim, w * s.wUnder * (1 - s.wSwimFast), true); loop(c.underFast, s.tSwim, w * s.wUnder * s.wSwimFast, true); }
    return v;
}

void ClipListener::step(const ClipSounds& c, const std::vector<ClipNow>& now, float dt, std::vector<const ClipMark*>& out) {
    sinceStep += dt; const ClipNow* best = nullptr; for (const ClipNow& n : now) if (n.stride && (!best || n.weight > best->weight)) best = &n;
    std::map<std::string, float> next; bool stepped = false;
    for (const ClipNow& n : now) {
        next[n.clip] = n.t; auto cl = c.clips.find(n.clip); if (cl == c.clips.end()) for (const char* q : { "jump_start", "jump_land" }) if (n.clip.size() > 10 && n.clip.compare(n.clip.size() - std::char_traits<char>::length(q), std::string::npos, q) == 0) cl = c.clips.find(q);   // (ss_guard_jump_land sounds like jump_land)
        if (cl == c.clips.end()) continue; auto w = was.find(n.clip); const float fps = c.fps;
        if (n.loop) {
            if (w == was.end() || (n.stride && (&n != best || n.weight < 0.25f))) continue;
            const float L = std::max(0.01f, n.length); float go = std::fmod(n.t - w->second + L, L); if (go <= 0 || go > L * 0.5f) continue;   // (standing, or jumped to another place)
            for (const ClipMark& m : cl->second) { float d = std::fmod(std::fmod(m.frame / fps, L) - w->second + L, L); if (d <= 1e-4f) d += L; if (d <= go + 1e-4f &&   // (a little slack, the same on both sides: a foot exactly on a frame is neither missed nor heard twice)
                (!n.stride || sinceStep >= 0.12f)) { out.push_back(&m); stepped |= n.stride; } }
        } else {
            const bool fresh = w == was.end() || n.t < w->second; if (!fresh && n.weight < 0.15f) continue;   // (fading out)
            clipMarks(cl->second, fps, fresh ? -1.f : w->second, n.t, out);
        }
    }
    if (stepped) sinceStep = 0; was.swap(next);
}

}
