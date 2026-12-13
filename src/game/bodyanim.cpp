#include "bodyanim.h"
#include <algorithm>
#include <cctype>
#include <cmath>

namespace mc {

static std::string low(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
static bool has(const std::string& s, const char* w) { return s.find(w) != std::string::npos; }

bool bodyPartAutoHidden(const std::string& name) {
    std::string n = low(name);
    return has(n, "head") || has(n, "helmet") || has(n, "neck") || has(n, "shoulder") || has(n, "arm") || has(n, "hand") || has(n, "canon") || has(n, "cannon") || has(n, "finger");
}
std::vector<bool> bodyHiddenParts(const MeshModel& m, const std::vector<std::string>& hide) {
    std::vector<bool> h(m.parts.size(), false);
    for (size_t i = 0; i < m.parts.size(); i++) {
        if (hide.empty()) h[i] = bodyPartAutoHidden(m.parts[i].name);
        else h[i] = std::find(hide.begin(), hide.end(), m.parts[i].name) != hide.end();
    }
    for (int pass = 0; pass < 8; pass++)   // (a part on a hidden one goes too: the hand on the arm)
        for (size_t i = 0; i < m.parts.size(); i++) { int p = m.parts[i].parentPart; if (p >= 0 && p < (int)h.size() && h[p]) h[i] = true; }
    return h;
}
void bodyHide(const MeshModel& m, std::vector<MeshVert>& v, const std::vector<bool>& hidden) {
    for (size_t i = 0; i < v.size() && i < m.vpart.size(); i++) {
        uint16_t p = m.vpart[i]; if (p == 0xFFFF || p >= hidden.size() || !hidden[p]) continue;
        v[i].p[0] = v[i].p[1] = v[i].p[2] = 0;   // (folded to one point: its triangles are gone)
    }
}

// which part is which (by its name): its turn about its own X bends it forward (+) for legs and arms, back (+) for the torso and head
enum class Bone { None, Thigh, Shin, Foot, Hips, Chest, Head, Shoulder, UpperArm, LowerArm };
static Bone boneOf(const std::string& name) {
    std::string n = low(name);
    if (has(n, "thigh") || has(n, "upper-leg") || has(n, "upper_leg") || has(n, "upperleg")) return Bone::Thigh;
    if (has(n, "lower-leg") || has(n, "lower_leg") || has(n, "lowerleg") || has(n, "shin") || has(n, "calf") || has(n, "knee")) return Bone::Shin;
    if (has(n, "foot") || has(n, "feet") || has(n, "toe")) return Bone::Foot;
    if (has(n, "head") || has(n, "helmet")) return Bone::Head;
    if (has(n, "shoulder")) return Bone::Shoulder;
    if (has(n, "upper-arm") || has(n, "upper_arm") || has(n, "upperarm")) return Bone::UpperArm;
    if (has(n, "lower arm") || has(n, "lower-arm") || has(n, "lower_arm") || has(n, "lowerarm") || has(n, "forearm") || has(n, "hand") || has(n, "canon") || has(n, "cannon")) return Bone::LowerArm;
    if (has(n, "lower_torso") || has(n, "lower-torso") || has(n, "lower torso") || has(n, "hip") || has(n, "pelvis") || has(n, "waist")) return Bone::Hips;
    if (has(n, "torso") || has(n, "chest") || has(n, "spine") || has(n, "body")) return Bone::Chest;
    return Bone::None;
}
static void bend(const MeshModel& m, std::vector<double>& pose, Bone b, double deg) {
    for (size_t i = 0; i < m.parts.size() && i * 9 + 3 < pose.size(); i++) if (boneOf(m.parts[i].name) == b) pose[i * 9 + 3] += deg;
}
void bodyTuck(const MeshModel& m, std::vector<double>& pose, float k) {
    if (k <= 0) return;
    bend(m, pose, Bone::Thigh, 58 * k); bend(m, pose, Bone::Shin, -92 * k); bend(m, pose, Bone::Foot, 18 * k);
    bend(m, pose, Bone::Chest, -9 * k); bend(m, pose, Bone::UpperArm, 16 * k); bend(m, pose, Bone::LowerArm, 12 * k);
}
void bodyCurl(const MeshModel& m, std::vector<double>& pose, float k) {
    if (k <= 0) return;
    bend(m, pose, Bone::Hips, -42 * k); bend(m, pose, Bone::Chest, -48 * k); bend(m, pose, Bone::Head, -30 * k);
    bend(m, pose, Bone::Thigh, 112 * k); bend(m, pose, Bone::Shin, -138 * k); bend(m, pose, Bone::Foot, 30 * k);
    bend(m, pose, Bone::Shoulder, 10 * k); bend(m, pose, Bone::UpperArm, 62 * k); bend(m, pose, Bone::LowerArm, 40 * k);
}

static float approach(float v, float to, float rate, float dt) { float d = to - v, s = rate * dt; return std::fabs(d) <= s ? to : v + (d > 0 ? s : -s); }
static void mix(std::vector<double>& a, const std::vector<double>& b, double w) {   // a toward b by w (turns the short way round)
    if (w <= 0 || b.size() != a.size()) return;
    for (size_t i = 0; i < a.size(); i++) { double d = b[i] - a[i]; if (i % 9 >= 3 && i % 9 < 6) d = std::remainder(d, 360.0); a[i] += d * std::min(1.0, w); }
}
static float clipLen(const MeshModel& m, int c) { return c >= 0 && c < (int)m.clips.size() ? std::max(0.01f, m.clips[c].length) : 1.f; }

std::vector<double> bodyPose(const MeshModel& m, const BodyClips& c, BodyState& s, const BodyInput& in) {
    int ci = m.findClip(c.idle), cw = m.findClip(c.walk), cr = m.findClip(c.run), cf = m.findClip(c.fall), cl = m.findClip(c.land), ck = m.findClip(c.look);
    float dt = std::max(0.f, in.dt);
    double sp = std::sqrt(in.fwdSpeed * in.fwdSpeed + in.sideSpeed * in.sideSpeed), dir = in.fwdSpeed < -0.2 ? -1 : 1;   // (walking backwards: the walk played backwards)
    double walkRef = std::max(0.5, in.walkSpeed), runRef = std::max(walkRef + 0.1, in.runSpeed);
    // in the air: a jump (going up from the ground) tucks the legs; falling plays the fall; touching down plays the landing
    bool wasAir = s.air > 0.12f;
    if (!in.onGround) { if (s.air == 0 && in.vy > 1.5) s.jumping = true; s.air += dt; }
    else { if (wasAir && s.air > 0.3f && cl >= 0) s.tLand = 0; s.air = 0; s.jumping = false; }
    bool air = s.air > 0.12f || (s.jumping && !in.onGround);
    s.wAir = approach(s.wAir, air ? 1.f : 0.f, air ? 7.f : 9.f, dt);
    s.wJump = approach(s.wJump, s.jumping && in.vy > -2 ? 1.f : 0.f, s.jumping && in.vy > -2 ? 9.f : 3.f, dt);
    if (s.tLand >= 0) { s.tLand += dt; if (s.tLand > clipLen(m, cl) * 0.6f || sp > walkRef * 0.6) s.tLand = -1; }
    s.wLand = approach(s.wLand, s.tLand >= 0 ? 1.f : 0.f, s.tLand >= 0 ? 14.f : 4.f, dt);
    // on the ground: standing, walking, running, by speed
    float wantWalk = (float)std::clamp((sp - 0.25) / (walkRef * 0.5), 0.0, 1.0), wantRun = (float)std::clamp((sp - walkRef) / std::max(0.2, runRef - walkRef), 0.0, 1.0);
    if (cr < 0) wantRun = 0;
    s.wWalk = approach(s.wWalk, wantWalk, 8, dt); s.wRun = approach(s.wRun, wantRun, 6, dt);
    s.tIdle += dt;
    float ws = (float)(sp / walkRef), rs = (float)(sp / runRef);
    s.tWalk += dt * (float)dir * std::max(0.35f, ws); s.tRun += dt * (float)dir * std::max(0.5f, rs);
    s.tFall += dt;
    if (sp < 0.2 && in.onGround) s.still += dt; else { s.still = 0; s.tLook = -1; }
    if (ck >= 0 && s.tLook < 0 && s.still > 9) { s.tLook = 0; }   // (standing a while: she looks around once)
    if (s.tLook >= 0) { s.tLook += dt; if (s.tLook > clipLen(m, ck)) { s.tLook = -1; s.still = 0; } }
    auto at = [&](int clip, float t, bool loop) { float L = clipLen(m, clip); float tt = loop ? std::fmod(std::fmod(t, L) + L, L) : std::min(t, L); return m.pose(clip, tt); };
    std::vector<double> p = ci >= 0 ? at(ci, s.tIdle, true) : m.pose(-1, 0);
    if (s.tLook >= 0 && ck >= 0) { float L = clipLen(m, ck), e = std::min({ 1.f, s.tLook / 0.5f, (L - s.tLook) / 0.5f }); mix(p, at(ck, s.tLook, false), std::max(0.f, e)); }
    if (cw >= 0) mix(p, at(cw, s.tWalk, true), s.wWalk);
    if (cr >= 0) mix(p, at(cr, s.tRun, true), s.wRun);
    if (cf >= 0) mix(p, at(cf, s.tFall, true), s.wAir * (1 - s.wJump));
    if (cl >= 0 && s.wLand > 0) mix(p, at(cl, std::max(0.f, s.tLand), false), s.wLand * (1 - s.wAir));
    bodyTuck(m, p, s.wJump * s.wAir);
    bodyCurl(m, p, std::clamp(in.morph, 0.f, 1.f));
    return p;
}

} // namespace mc
