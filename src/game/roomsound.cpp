// roomsound.cpp : see roomsound.h
#include "roomsound.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <map>

namespace mc {

static const double SPEED = 343, FAR_WALL = 72;   // blocks (metres) a second; how far a ray looks

struct Mat { const char* name; double keep, bright; };
static const Mat MATS[] = { { "metal", 0.07, 0.9 }, { "grate", 0.3, 0.85 }, { "glass", 0.07, 0.9 }, { "ice", 0.07, 0.9 }, { "water", 0.06, 0.8 }, { "rock", 0.12, 0.65 }, { "wood", 0.22, 0.5 }, { "dirt", 0.4, 0.35 },
                            { "gravel", 0.45, 0.35 }, { "sand", 0.5, 0.3 }, { "mud", 0.5, 0.3 }, { "organic", 0.45, 0.3 }, { "grass", 0.55, 0.3 }, { "leaves", 0.75, 0.2 }, { "snow", 0.8, 0.15 } };
static const Mat& mat(const std::string& s) { static const Mat none{ "", 0.18, 0.55 }; std::string l; for (char c : s) l += (char)std::tolower((unsigned char)c); for (const Mat& m : MATS) if (l == m.name) return m; return none; }
double soundSwallowed(const std::string& s) { return mat(s).keep; }
double soundBright(const std::string& s) { return mat(s).bright; }

RoomProbe::Ray RoomProbe::cast(const World& w, V3 p, V3 d) const {
    Ray r; r.dir = d; double keep = 0, bright = 0, path = 0; int n = 0; bool out = false;
    for (int b = 0; b < 3; b++) {   // on from wall to wall
        Hit h;
        if (!w.raycast(p, d, FAR_WALL, h) || h.t >= FAR_WALL) { out = true; break; }
        V3 nrm = hitNormal(h); const double nl = length(nrm); nrm = nl > 1e-6 ? nrm * (1 / nl) : d * -1.0; if (dot(nrm, d) > 0) nrm = nrm * -1.0;
        const std::string& sf = w.reg.get(w.get(h.x, h.y, h.z)).surface; const Mat& m = mat(sf);
        if (b == 0) { r.first = (float)h.t; r.facing = (float)-dot(nrm, d); r.wall = std::fabs(nrm.y) < 0.7; r.surface = sf; r.keep = (float)m.keep; }
        keep += m.keep; bright += m.bright; path += h.t; n++;
        p = p + d * h.t + nrm * 0.02; d = d - nrm * (2 * dot(d, nrm)); if (h.t < 1e-4) break;
    }
    r.out = out; r.hits = n; r.path = n ? (float)(path / n) : 0.f; r.bright = n ? (float)(bright / n) : 0.5f;
    if (n) r.keep = (float)((keep + (out ? 1 : 0)) / (n + (out ? 1 : 0))); else r.keep = 1;   // (gone into the open: all of it lost)
    return r;
}

void RoomProbe::look(const World& w, V3 ears, int rays) {
    const bool jump = rays_.empty() || length(ears - last_) > 12; if (jump) { rays_.assign(RAYS, Ray{}); next_ = 0; rays = RAYS; }
    last_ = ears;
    for (int k = 0; k < rays; k++) {   // evenly round him (a spiral over the ball); taken in a mixed order, so a few rays already look everywhere
        const int i = (int)((long long)next_ * 37 % RAYS); next_ = (next_ + 1) % RAYS; const double y = 1 - 2 * (i + 0.5) / RAYS, r = std::sqrt(std::max(0.0, 1 - y * y)), a = i * 2.399963229728653;
        rays_[i] = cast(w, ears, { std::cos(a) * r, y, std::sin(a) * r });
    }
}

RoomView RoomProbe::view() const {
    RoomView v; if (rays_.empty()) return v; double open = 0, keep = 0, path = 0; int hit = 0; std::map<std::string, int> what;
    for (const Ray& r : rays_) { open += r.hits == 0; keep += r.keep; if (r.hits) { path += r.path; hit++; what[r.surface]++; } }
    v.open = (float)(open / rays_.size()); v.keeps = (float)(keep / rays_.size()); v.path = hit ? (float)(path / hit) : 0.f;
    int most = 0; for (const auto& kv : what) if (kv.second > most) { most = kv.second; v.mostly = kv.first; }
    return v;
}

// the walls far enough away that their sound comes back apart, by how far they are: the three strongest
static const double BIN = 3; static const int BINS = (int)(FAR_WALL / BIN) + 1;
RoomSound RoomProbe::sound(V3 right) const {
    RoomSound s; if (rays_.empty()) return s; const RoomView v = view(); const double lost = std::clamp((double)v.keeps, 0.01, 0.99);
    // Eyring's formula with the way between two walls: how long until it is 60 dB down (a block: a metre)
    s.t60 = (float)std::clamp(0.0403 * std::max(1.0, (double)v.path) / -std::log(1 - lost), 0.12, 7.0);
    const double shut = 1 - v.open; double bright = 0, near = 0; int n = 0; for (const Ray& r : rays_) if (r.hits) { bright += r.bright; near += r.first; n++; }
    s.bright = n ? (float)(bright / n) : 0.5f; s.pre = n ? (float)std::clamp(near / n * 2 / SPEED, 0.004, 0.08) : 0.01f;
    // loud where little gets lost; outside hardly any of it comes back
    s.wet = (float)(std::clamp(std::sqrt((1 - lost) / lost) * 0.16, 0.0, 0.62) * shut * shut);
    double e[BINS] = {}, dist[BINS] = {}, side[BINS] = {};
    for (const Ray& r : rays_) {
        if (!r.hits || !r.wall || r.first < 9 || r.facing < 0.3) continue;   // (nearer than about 9 blocks the ear hears one sound)
        const double g = r.facing * r.facing * (1 - mat(r.surface).keep); const int b = std::min(BINS - 1, (int)(r.first / BIN)); e[b] += g; dist[b] += g * r.first; side[b] += g * dot(r.dir, right);
    }
    for (int k = 0; k < 3; k++) {
        int b = -1; double top = 0; for (int i = 0; i < BINS; i++) { const double at = e[i] + (i ? e[i - 1] * 0.5 : 0) + (i + 1 < BINS ? e[i + 1] * 0.5 : 0); if (e[i] > 0.05 && at > top) { top = at; b = i; } }
        if (b < 0) break;
        double sum = 0, d = 0, p = 0; for (int i = std::max(0, b - 1); i <= std::min(BINS - 1, b + 1); i++) { sum += e[i]; d += dist[i]; p += side[i]; e[i] = dist[i] = side[i] = 0; }
        d /= sum; s.echo[k].delay = (float)(2 * d / SPEED); s.echo[k].pan = (float)std::clamp(p / sum, -1.0, 1.0);
        s.echo[k].gain = (float)std::min(0.4, 1.9 * std::sqrt(sum / RAYS) * std::sqrt(9 / d));   // (a big wall: loud; far: quieter)
    }
    if (s.echo[0].gain > 0) s.again = (float)(0.35 * std::clamp(1 - lost, 0.0, 1.0) * shut);
    return s;
}

RoomSound darkRoom(RoomSound s, float in, float deep, float amount) {
    const float k = std::clamp(in, 0.f, 1.f) * std::clamp(amount, 0.f, 2.f), q = std::min(1.f, k); if (k <= 0) return s; deep = std::clamp(deep, 0.f, 1.f);
    s.t60 += (std::max(s.t60, 3.2f + 2.2f * deep) - s.t60) * q; s.wet = std::max(s.wet, (0.2f + 0.14f * deep) * k); s.bright += (0.22f - s.bright) * q * 0.8f; s.pre += (0.045f - s.pre) * q;
    s.echo[2].delay = 0.42f; s.echo[2].pan = 0; s.echo[2].gain = (0.16f + 0.1f * deep) * k; s.again = std::max(s.again, 0.45f * q);   // (as if something far off answered)
    return s;
}
RoomSound roomMix(const RoomSound& a, const RoomSoundSet& t) { RoomSound s = a; const float r = t.on ? std::clamp(t.reverb, 0.f, 2.f) : 0, e = t.on ? std::clamp(t.echo, 0.f, 2.f) : 0; s.wet = std::min(1.f, s.wet * r); for (auto& q : s.echo) q.gain = std::min(0.8f, q.gain * e); return s; }

std::string roomWords(const RoomSound& s, const RoomView& v) {
    char b[200]; const bool open = v.open > 0.35f; const char* size = open ? "out in the open" : v.path < 3 ? "a small room" : v.path < 7 ? "a room" : v.path < 16 ? "a hall" : "a huge hall";
    std::string t = size; if (!v.mostly.empty()) t += std::string(open ? ", over " : ", mostly ") + v.mostly;
    if (s.wet < 0.02f) t += ": hardly any ringing"; else { std::snprintf(b, sizeof b, ": rings for %.1f s", s.t60); t += b; }
    int k = 0; for (int i = 1; i < 3; i++) if (s.echo[i].gain > s.echo[k].gain) k = i;
    if (s.echo[k].gain > 0.02f) { std::snprintf(b, sizeof b, ", an echo after %.2f s (%.0f blocks away)", s.echo[k].delay, s.echo[k].delay * SPEED / 2); t += b; }
    return t;
}

// ---------------------------------------------------------------- the sound
void RoomReverb::start(float rate) {
    rate_ = std::max(8000.f, rate); static const float MS[LINES] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 61.9f, 71.3f, 83.9f };   // (no two share a rhythm)
    for (int i = 0; i < LINES; i++) line_[i].assign((size_t)(MS[i] * rate_ / 1000) | 1, 0.f);
    pre_.assign((size_t)(0.12f * rate_) + 2, 0.f); ap_[0].assign((size_t)(0.0071f * rate_) | 1, 0.f); ap_[1].assign((size_t)(0.0113f * rate_) | 1, 0.f);
    echoL_.assign((size_t)(0.7f * rate_) + 4, 0.f); echoR_ = echoL_; clear();
}
void RoomReverb::clear() {
    for (int i = 0; i < LINES; i++) { std::fill(line_[i].begin(), line_[i].end(), 0.f); at_[i] = 0; low_[i] = 0; }
    std::fill(pre_.begin(), pre_.end(), 0.f); for (auto& a : ap_) std::fill(a.begin(), a.end(), 0.f); std::fill(echoL_.begin(), echoL_.end(), 0.f); std::fill(echoR_.begin(), echoR_.end(), 0.f);
    preAt_ = apAt_[0] = apAt_[1] = echoAt_ = 0; for (Head& h : head_) h = Head{}; started_ = false;
}
void RoomReverb::run(const float* in, float* out, int frames) {
    if (line_[0].empty()) start(rate_);
    const int CH = 32; const int EN = (int)echoL_.size(), PN = (int)pre_.size();
    for (int from = 0; from < frames; from += CH) {   // the settings glide on every 32 samples
        const int n = std::min(CH, frames - from); const float k = started_ ? 1 - std::exp(-n / (rate_ * 0.25f)) : 1.f; started_ = true;
        auto go = [&](float& a, float b) { if (std::isfinite(b)) a += (b - a) * k; };
        go(now_.t60, std::clamp(want_.t60, 0.05f, 12.f)); const float wet0 = now_.wet; go(now_.wet, std::clamp(want_.wet, 0.f, 1.f)); go(now_.bright, std::clamp(want_.bright, 0.f, 1.f)); go(now_.pre, std::clamp(want_.pre, 0.f, 0.11f)); go(now_.again, std::clamp(want_.again, 0.f, 0.7f));
        float g[LINES], mean = 0; for (int i = 0; i < LINES; i++) { g[i] = std::pow(10.f, -3 * (float)line_[i].size() / (rate_ * std::max(0.05f, now_.t60))); mean += g[i] * g[i] / LINES; }
        const float dull = std::clamp(0.72f - 0.68f * now_.bright, 0.02f, 0.8f);                 // one-pole in each line: the highs go first
        const float level = std::sqrt(std::max(0.0005f, 1 - mean)) * 1.0f;                       // the same loudness in all, however long it rings: `wet` alone says how loud
        for (int q = 0; q < 3; q++) { Head& h = head_[q]; const auto& w = want_.echo[q]; const float d = std::clamp(w.delay, 0.f, 0.69f) * rate_;
            go(h.gain, std::clamp(w.gain, 0.f, 0.9f)); go(h.pan, std::clamp(w.pan, -1.f, 1.f));
            if (h.fade >= 1 && std::fabs(d - h.delay) > std::max(24.f, h.delay * 0.015f) && w.gain > 0) { h.next = d; h.fade = h.gain < 1e-3f ? 1 : 0; if (h.fade >= 1) h.delay = d; } }   // (the wall is nearer or farther now: over to there, no slide in pitch)
        const int preN = std::clamp((int)(now_.pre * rate_), 1, PN - 1);
        for (int f = 0; f < n; f++) {
            const int j = (from + f) * 2; float l = in ? in[j] : 0.f, r = in ? in[j + 1] : 0.f; if (!std::isfinite(l)) l = 0; if (!std::isfinite(r)) r = 0;
            // the echoes: read back from what was heard, dull, and fed in again
            float el = 0, er = 0, bl = 0, br = 0;
            for (Head& h : head_) { if (h.gain < 1e-4f) continue;
                auto rd = [&](const std::vector<float>& v, float d) { int a = echoAt_ - (int)d; if (a < 0) a += EN; return v[a]; };
                float a = rd(echoL_, h.delay), b = rd(echoR_, h.delay); if (h.fade < 1) { const float u = h.fade; a += (rd(echoL_, h.next) - a) * u; b += (rd(echoR_, h.next) - b) * u; h.fade += 1 / (rate_ * 0.08f); if (h.fade >= 1) { h.fade = 1; h.delay = h.next; } }
                h.lowL += (a - h.lowL) * 0.35f; h.lowR += (b - h.lowR) * 0.35f; const float m = (h.lowL + h.lowR) * 0.5f, pl = std::sqrt(0.5f * (1 - h.pan)), pr = std::sqrt(0.5f * (1 + h.pan));
                el += (h.lowL * 0.3f + m * 0.7f * pl * 1.41421f) * h.gain; er += (h.lowR * 0.3f + m * 0.7f * pr * 1.41421f) * h.gain; }
            bl = el; br = er; echoL_[echoAt_] = l + bl * now_.again; echoR_[echoAt_] = r + br * now_.again; if (++echoAt_ >= EN) echoAt_ = 0;
            // the ringing
            pre_[preAt_] = (l + r) * 0.5f + (el + er) * 0.25f; int pa = preAt_ - preN; if (pa < 0) pa += PN; float x = pre_[pa]; if (++preAt_ >= PN) preAt_ = 0;
            for (int a = 0; a < 2; a++) { float& s = ap_[a][apAt_[a]]; const float y = s - 0.6f * x; s = x + 0.6f * y; x = y; if (++apAt_[a] >= (int)ap_[a].size()) apAt_[a] = 0; }
            float v[LINES], sum = 0; for (int i = 0; i < LINES; i++) { const float o = line_[i][at_[i]] * g[i]; low_[i] = o + (low_[i] - o) * dull; v[i] = low_[i]; sum += v[i]; }
            const float back = sum * (2.f / LINES); float wl = 0, wr = 0;
            for (int i = 0; i < LINES; i++) { line_[i][at_[i]] = x + v[i] - back + 1e-20f; if (++at_[i] >= (int)line_[i].size()) at_[i] = 0; (i & 1 ? wr : wl) += (i & 2) ? -v[i] : v[i]; }   // (Householder: everything into everything, nothing gained)
            const float w = (wet0 + (now_.wet - wet0) * (f + 1) / n) * level; out[j] = wl * w + el; out[j + 1] = wr * w + er;
        }
    }
}

}
