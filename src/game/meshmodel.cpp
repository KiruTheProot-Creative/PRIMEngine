#include "meshmodel.h"
#include "../core/vfs.h"
#include "../core/json.h"
#include "../core/png.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>

// from stb_image (built in png.cpp): unpacks the zlib-packed lists in binary FBX files
extern "C" char* stbi_zlib_decode_malloc_guesssize(const char* buffer, int len, int initial_size, int* outlen);
extern "C" void stbi_image_free(void* retval_from_stbi_load);

namespace fs = std::filesystem;
namespace mc {

// ------------------------------------------------------------------ the model
int MeshModel::findLook(const std::string& name) const {
    for (size_t i = 0; i < looks.size(); i++) if (looks[i] == name) return (int)i + 1;
    return 0;
}
void MeshModel::update() {
    lo = { 1e30, 1e30, 1e30 }; hi = { -1e30, -1e30, -1e30 };
    for (size_t q = 0; q < raw.size(); q++) {
        const MeshVert& v = raw[q]; if (q < vlook.size() && vlook[q] && vlook.size() == raw.size()) continue;   // (hair: not part of his size)
        lo = { std::min(lo.x, (double)v.p[0]), std::min(lo.y, (double)v.p[1]), std::min(lo.z, (double)v.p[2]) };
        hi = { std::max(hi.x, (double)v.p[0]), std::max(hi.y, (double)v.p[1]), std::max(hi.z, (double)v.p[2]) };
    }
    if (lo.x > hi.x) lo = hi = { 0, 0, 0 };
    sx = (hi.x - lo.x) * unitScale; sy = (hi.y - lo.y) * unitScale; sz = (hi.z - lo.z) * unitScale;
    pivot = { sx * 0.5, 0, sz * 0.5 };
    transparent = false;
    for (size_t i = 3; i < tex.size(); i += 4) if (tex[i] < 128) { transparent = true; break; }
}

template <class T> static void put(std::ofstream& f, const T& v) { f.write((const char*)&v, sizeof v); }
template <class T> static bool get(std::istream& f, T& v) { return (bool)f.read((char*)&v, sizeof v); }
static void putStr(std::ofstream& f, const std::string& s) { uint32_t n = (uint32_t)s.size(); put(f, n); f.write(s.data(), n); }
static bool getStr(std::istream& f, std::string& s) { uint32_t n; if (!get(f, n) || n > (1u << 20)) return false; s.resize(n); return (bool)f.read(&s[0], n); }

bool MeshModel::save(const std::string& path) const {
    std::ofstream f(fs::u8path(path), std::ios::binary); if (!f) return false;
    f.write("PMSH", 4); put(f, (uint32_t)6); putStr(f, name); putStr(f, source); put(f, unitScale);
    put(f, (uint32_t)raw.size()); f.write((const char*)raw.data(), raw.size() * sizeof(MeshVert));
    put(f, (uint32_t)idx.size()); f.write((const char*)idx.data(), idx.size() * 4);
    put(f, (int32_t)tw); put(f, (int32_t)th); f.write((const char*)tex.data(), tex.size());
    put(f, (uint32_t)parts.size()); for (const MeshPart& p : parts) { putStr(f, p.name); f.write((const char*)p.parent, sizeof p.parent); for (const double* a : { p.t, p.r, p.s, p.pre, p.pivot }) f.write((const char*)a, 24); }
    put(f, (uint32_t)vpart.size()); f.write((const char*)vpart.data(), vpart.size() * 2);
    put(f, (uint32_t)clips.size());
    for (const AnimClip& c : clips) {
        putStr(f, c.name); put(f, c.length); put(f, (uint32_t)c.tracks.size());
        for (const AnimTrack& t : c.tracks) { put(f, (int32_t)t.part); put(f, (int32_t)t.prop); put(f, (int32_t)t.axis); put(f, (uint32_t)t.time.size()); f.write((const char*)t.time.data(), t.time.size() * 4); f.write((const char*)t.value.data(), t.value.size() * 4); }
    }
    for (const MeshPart& p : parts) { put(f, (int32_t)p.parentPart); put(f, (int32_t)p.order); }   // v3: parts inside moving parts
    put(f, (uint32_t)ik.size()); for (const MeshIK& k : ik) for (int v : { k.root, k.mid, k.end, k.target, k.pole }) put(f, (int32_t)v);   // v4: IK chains
    put(f, (uint32_t)looks.size()); for (const std::string& s : looks) putStr(f, s); put(f, (int32_t)lookOn);   // v6: looks (hair styles)
    put(f, (uint32_t)vlook.size()); f.write((const char*)vlook.data(), vlook.size());
    return (bool)f;
}
bool MeshModel::load(const std::string& path) {
    VIn f(path, std::ios::binary); if (!f) return false;
    char m[4]; uint32_t ver = 0, nv = 0, ni = 0; int32_t w = 0, h = 0;
    if (!f.read(m, 4) || std::memcmp(m, "PMSH", 4) || !get(f, ver) || ver < 1 || ver > 6) return false;
    if (!getStr(f, name) || !getStr(f, source) || !get(f, unitScale) || !get(f, nv) || nv > (1u << 24)) return false;
    raw.resize(nv); if (!f.read((char*)raw.data(), nv * sizeof(MeshVert))) return false;
    if (!get(f, ni) || ni > (1u << 26)) return false;
    idx.resize(ni); if (!f.read((char*)idx.data(), ni * 4)) return false;
    if (!get(f, w) || !get(f, h) || w <= 0 || h <= 0 || w > 8192 || h > 8192) return false;
    tw = w; th = h; tex.resize((size_t)w * h * 4); if (!f.read((char*)tex.data(), tex.size())) return false;
    for (uint32_t i : idx) if (i >= nv) return false;
    parts.clear(); vpart.clear(); clips.clear(); ik.clear(); looks.clear(); vlook.clear(); lookOn = 0;
    if (ver >= 2) {
        uint32_t np = 0; if (!get(f, np) || np > 65535) return false;
        parts.resize(np);
        for (MeshPart& p : parts) { if (!getStr(f, p.name) || !f.read((char*)p.parent, sizeof p.parent)) return false; for (double* a : { p.t, p.r, p.s, p.pre, p.pivot }) if (!f.read((char*)a, 24)) return false; }
        uint32_t nvp = 0; if (!get(f, nvp) || (nvp && nvp != nv)) return false; vpart.resize(nvp); if (nvp && !f.read((char*)vpart.data(), nvp * 2)) return false;
        uint32_t nc = 0; if (!get(f, nc) || nc > 4096) return false; clips.resize(nc);
        for (AnimClip& c : clips) {
            uint32_t nt = 0; if (!getStr(f, c.name) || !get(f, c.length) || !get(f, nt) || nt > 65535) return false; c.tracks.resize(nt);
            for (AnimTrack& t : c.tracks) {
                int32_t a, b, d; uint32_t n; if (!get(f, a) || !get(f, b) || !get(f, d) || !get(f, n) || n > (1u << 20)) return false;
                t.part = a; t.prop = b; t.axis = d; t.time.resize(n); t.value.resize(n);
                if (!f.read((char*)t.time.data(), n * 4) || !f.read((char*)t.value.data(), n * 4)) return false;
            }
        }
        if (ver >= 3) for (MeshPart& p : parts) { int32_t a = -1, b = 0; if (!get(f, a) || !get(f, b)) return false; p.parentPart = a >= 0 && a < (int)parts.size() ? a : -1; p.order = std::clamp((int)b, 0, 5); }
        if (ver >= 4) { uint32_t nk = 0; if (!get(f, nk) || nk > 4096) return false; ik.resize(nk);
            for (MeshIK& k : ik) { int32_t v[5]; for (int32_t& q : v) if (!get(f, q)) return false;
                k.root = v[0]; k.mid = v[1]; k.end = v[2]; k.target = v[3]; k.pole = v[4]; } }
        if (ver >= 6) {
            uint32_t nl = 0; int32_t on = 0; if (!get(f, nl) || nl > 250) return false; looks.resize(nl); for (std::string& s : looks) if (!getStr(f, s)) return false;
            uint32_t nvl = 0; if (!get(f, on) || !get(f, nvl) || (nvl && nvl != nv)) return false; vlook.resize(nvl); if (nvl && !f.read((char*)vlook.data(), nvl)) return false;
            lookOn = on >= 0 && on <= (int)nl ? on : 0; for (uint8_t& q : vlook) if (q > nl) q = 0;
        }
    }
    if (ver < 5) mirrorX();   // (saved before v5: still the file's right-handed way, so drawn mirrored)
    update(); return true;
}
// Blockbench, FBX, glTF and OBJ are right-handed; the engine (DirectX) is left-handed. Without this every imported model is drawn as its
// mirror image (the hero's right hand on his left, roll_right rolling left). Mirroring x keeps -z the front; each move, turn and size
// is mirrored by itself (a turn about x stays, turns about y and z reverse), so every pose and IK chain comes out mirrored too.
void MeshModel::mirrorX() {
    for (MeshVert& v : raw) { v.p[0] = -v.p[0]; v.n[0] = -v.n[0]; }
    for (size_t t = 0; t + 2 < idx.size(); t += 3) std::swap(idx[t + 1], idx[t + 2]);   // (mirrored triangles turn inside out: back the right way)
    for (MeshPart& p : parts) {
        p.t[0] = -p.t[0]; p.pivot[0] = -p.pivot[0];
        p.r[1] = -p.r[1]; p.r[2] = -p.r[2]; p.pre[1] = -p.pre[1]; p.pre[2] = -p.pre[2];
        for (int c = 0; c < 4; c++) for (int r = 0; r < 4; r++) if ((r == 0) != (c == 0)) p.parent[c * 4 + r] = -p.parent[c * 4 + r];   // (M * parent * M)
    }
    for (AnimClip& c : clips) for (AnimTrack& t : c.tracks)
        if ((t.prop == 0 && t.axis == 0) || (t.prop == 1 && t.axis > 0)) for (float& v : t.value) v = -v;
    update();
}

bool isModelFile(const std::string& path) {
    std::string e = fs::u8path(path).extension().string(); for (auto& c : e) c = (char)std::tolower((unsigned char)c);
    return e == ".bbmodel" || e == ".obj" || e == ".gltf" || e == ".glb" || e == ".fbx";
}

// ------------------------------------------------------------------ building: triangles + their pictures, then one texture
namespace {
struct Img { int w = 1, h = 1; std::vector<uint8_t> px{ 255, 255, 255, 255 }; };
Img solid(float r, float g, float b, float a) { Img i; i.px = { (uint8_t)std::lround(std::clamp(r, 0.f, 1.f) * 255), (uint8_t)std::lround(std::clamp(g, 0.f, 1.f) * 255), (uint8_t)std::lround(std::clamp(b, 0.f, 1.f) * 255), (uint8_t)std::lround(std::clamp(a, 0.f, 1.f) * 255) }; return i; }

struct Builder {
    std::vector<MeshVert> v; std::vector<uint32_t> i; std::vector<int> img;   // img: per vertex
    std::vector<Img> imgs;
    // ref: the direction the triangle faces (null: use the vertex normals); vertex normals of zero get the face's
    void tri(MeshVert a, MeshVert b, MeshVert c, int image, const float* ref = nullptr) {
        float e1[3] = { b.p[0] - a.p[0], b.p[1] - a.p[1], b.p[2] - a.p[2] }, e2[3] = { c.p[0] - a.p[0], c.p[1] - a.p[1], c.p[2] - a.p[2] };
        float cr[3] = { e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0] };
        float len = std::sqrt(cr[0] * cr[0] + cr[1] * cr[1] + cr[2] * cr[2]); if (len < 1e-12f) return;   // no area
        float r[3] = { 0, 0, 0 };
        if (ref) { r[0] = ref[0]; r[1] = ref[1]; r[2] = ref[2]; }
        else for (int k = 0; k < 3; k++) r[k] = a.n[k] + b.n[k] + c.n[k];
        if (r[0] * r[0] + r[1] * r[1] + r[2] * r[2] < 1e-12f) { r[0] = cr[0]; r[1] = cr[1]; r[2] = cr[2]; }
        bool flip = cr[0] * r[0] + cr[1] * r[1] + cr[2] * r[2] < 0;
        if (flip) { std::swap(b, c); for (float& x : cr) x = -x; }
        for (MeshVert* q : { &a, &b, &c }) if (q->n[0] * q->n[0] + q->n[1] * q->n[1] + q->n[2] * q->n[2] < 1e-12f) for (int k = 0; k < 3; k++) q->n[k] = cr[k] / len;
        for (const MeshVert& q : { a, b, c }) { i.push_back((uint32_t)v.size()); v.push_back(q); img.push_back(image); }
    }
    void finish(MeshModel& m) {
        m.raw = v; m.idx = i;
        if (imgs.empty()) imgs.push_back(Img{});
        if (imgs.size() == 1) { m.tw = imgs[0].w; m.th = imgs[0].h; m.tex = imgs[0].px; m.update(); return; }
        // several pictures: stack them into one (texture coordinates are moved to match)
        int W = 1, H = 0; std::vector<int> y0;
        for (const Img& im : imgs) { y0.push_back(H); W = std::max(W, im.w); H += im.h; }
        m.tw = W; m.th = H; m.tex.assign((size_t)W * H * 4, 0);
        for (size_t k = 0; k < imgs.size(); k++)
            for (int y = 0; y < imgs[k].h; y++) std::memcpy(&m.tex[((size_t)(y0[k] + y) * W) * 4], &imgs[k].px[(size_t)y * imgs[k].w * 4], (size_t)imgs[k].w * 4);
        for (size_t q = 0; q < m.raw.size(); q++) {
            const Img& im = imgs[std::clamp(img[q], 0, (int)imgs.size() - 1)]; int k = std::clamp(img[q], 0, (int)imgs.size() - 1);
            float u = std::clamp(m.raw[q].uv[0], 0.f, 1.f), vv = std::clamp(m.raw[q].uv[1], 0.f, 1.f);
            // keep half a pixel away from the edge of each picture so neighbours do not bleed in
            u = (0.5f + u * (im.w - 1)) / W; vv = (y0[k] + 0.5f + vv * (im.h - 1)) / H;
            m.raw[q].uv[0] = u; m.raw[q].uv[1] = vv;
        }
        m.update();
    }
};

std::string readFile(const fs::path& p) { VIn f(p.u8string(), std::ios::binary); std::stringstream ss; ss << f.rdbuf(); return ss.str(); }
std::vector<uint8_t> dataUri(const std::string& uri) {   // data:...;base64,....
    size_t c = uri.find(','); if (c == std::string::npos) return {};
    return base64Decode(uri.substr(c + 1));
}
bool imageFrom(const std::vector<uint8_t>& bytes, Img& out) { return readImageMemory(bytes.data(), bytes.size(), out.w, out.h, out.px); }

// a 3 x 3 rotation (row major) from degrees around x, y, z in Blockbench's order (z, then y, then x)
void eulerZYX(const double deg[3], double m[9]) {
    double a = deg[0] * 3.14159265358979 / 180, b = deg[1] * 3.14159265358979 / 180, c = deg[2] * 3.14159265358979 / 180;
    double ca = std::cos(a), sa = std::sin(a), cb = std::cos(b), sb = std::sin(b), cc = std::cos(c), sc = std::sin(c);
    double X[9] = { 1, 0, 0, 0, ca, -sa, 0, sa, ca }, Y[9] = { cb, 0, sb, 0, 1, 0, -sb, 0, cb }, Z[9] = { cc, -sc, 0, sc, cc, 0, 0, 0, 1 };
    auto mul = [](const double* A, const double* B, double* C) { for (int r = 0; r < 3; r++) for (int k = 0; k < 3; k++) { C[r * 3 + k] = 0; for (int j = 0; j < 3; j++) C[r * 3 + k] += A[r * 3 + j] * B[j * 3 + k]; } };
    double ZY[9]; mul(Z, Y, ZY); mul(ZY, X, m);   // Three.js order "ZYX": matrix = Rz * Ry * Rx
}
} // namespace

// ------------------------------------------------------------------ Wavefront .obj (+ .mtl)
static bool importObj(const fs::path& path, MeshModel& m, std::string& err) {
    VIn f(path.u8string()); if (!f) { err = "The file could not be opened."; return false; }
    Builder B; std::vector<std::array<float, 3>> P, N; std::vector<std::array<float, 2>> T;
    std::map<std::string, int> matImg; int cur = -1;
    auto loadMtl = [&](const fs::path& mp) {
        VIn mf(mp.u8string()); std::string line, name; float kd[3] = { 1, 1, 1 }; bool hasMap = false;
        auto close = [&]() { if (!name.empty() && !matImg.count(name)) { matImg[name] = (int)B.imgs.size(); B.imgs.push_back(solid(kd[0], kd[1], kd[2], 1)); } };
        while (std::getline(mf, line)) {
            std::istringstream l(line); std::string k; l >> k;
            if (k == "newmtl") { close(); l >> std::ws; std::getline(l, name); kd[0] = kd[1] = kd[2] = 1; hasMap = false; }
            else if (k == "Kd") l >> kd[0] >> kd[1] >> kd[2];
            else if (k == "map_Kd" && !name.empty()) {
                std::string rest; std::getline(l, rest); std::string file = rest.substr(rest.find_first_not_of(' '));
                if (file.find(' ') != std::string::npos && file[0] == '-') file = file.substr(file.rfind(' ') + 1);   // options before the name
                Img im; int w, h; std::vector<uint8_t> px;
                if (readImage((mp.parent_path() / fs::u8path(file)).string(), w, h, px)) { im.w = w; im.h = h; im.px = px; matImg[name] = (int)B.imgs.size(); B.imgs.push_back(im); hasMap = true; }
            }
        }
        (void)hasMap; close();
    };
    std::string line;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::istringstream l(line); std::string k; l >> k;
        if (k == "v") { std::array<float, 3> p{}; l >> p[0] >> p[1] >> p[2]; P.push_back(p); }
        else if (k == "vt") { std::array<float, 2> t{}; l >> t[0] >> t[1]; T.push_back({ t[0], 1 - t[1] }); }   // .obj counts from the bottom of the picture
        else if (k == "vn") { std::array<float, 3> n{}; l >> n[0] >> n[1] >> n[2]; N.push_back(n); }
        else if (k == "mtllib") { std::string mf; l >> std::ws; std::getline(l, mf); loadMtl(path.parent_path() / fs::u8path(mf)); }
        else if (k == "usemtl") { std::string mn; l >> std::ws; std::getline(l, mn); auto it = matImg.find(mn); cur = it == matImg.end() ? -1 : it->second; }
        else if (k == "f") {
            std::vector<MeshVert> poly; std::string tok;
            while (l >> tok) {
                int vi = 0, ti = 0, ni = 0; size_t a = tok.find('/'), b = a == std::string::npos ? std::string::npos : tok.find('/', a + 1);
                vi = std::atoi(tok.substr(0, a).c_str());
                if (a != std::string::npos) { std::string ts = tok.substr(a + 1, b == std::string::npos ? std::string::npos : b - a - 1); if (!ts.empty()) ti = std::atoi(ts.c_str()); }
                if (b != std::string::npos) ni = std::atoi(tok.substr(b + 1).c_str());
                auto fix = [](int x, size_t n) { return x < 0 ? (int)n + x : x - 1; };
                vi = fix(vi, P.size()); ti = ti ? fix(ti, T.size()) : -1; ni = ni ? fix(ni, N.size()) : -1;
                if (vi < 0 || vi >= (int)P.size()) continue;
                MeshVert mv{ { P[vi][0], P[vi][1], P[vi][2] }, { 0, 0 }, { 0, 0, 0 } };
                if (ti >= 0 && ti < (int)T.size()) { mv.uv[0] = T[ti][0]; mv.uv[1] = T[ti][1]; }
                if (ni >= 0 && ni < (int)N.size()) { mv.n[0] = N[ni][0]; mv.n[1] = N[ni][1]; mv.n[2] = N[ni][2]; }
                poly.push_back(mv);
            }
            for (size_t q = 1; q + 1 < poly.size(); q++) B.tri(poly[0], poly[q], poly[q + 1], cur < 0 ? 0 : cur);
        }
    }
    if (B.i.empty()) { err = "There are no faces in this .obj file."; return false; }
    if (B.imgs.empty()) B.imgs.push_back(Img{});
    B.finish(m); m.unitScale = 1; m.update();
    return true;
}

// ------------------------------------------------------------------ glTF 2.0 (.gltf / .glb)
static bool importGltf(const fs::path& path, MeshModel& m, std::string& err) {
    std::string file = readFile(path); if (file.empty()) { err = "The file could not be opened."; return false; }
    std::string jsonText; std::vector<uint8_t> bin;
    if (file.size() >= 12 && !std::memcmp(file.data(), "glTF", 4)) {   // .glb: header, a JSON chunk, a binary chunk
        size_t pos = 12;
        while (pos + 8 <= file.size()) {
            uint32_t len, type; std::memcpy(&len, &file[pos], 4); std::memcpy(&type, &file[pos + 4], 4); pos += 8;
            if (pos + len > file.size()) break;
            if (type == 0x4E4F534A) jsonText.assign(file, pos, len); else if (type == 0x004E4942) bin.assign(file.begin() + pos, file.begin() + pos + len);
            pos += (len + 3) & ~3u;
        }
    } else jsonText = file;
    Json j; if (!parseJson(jsonText, j, &err)) { err = "This glTF file could not be read (" + err + ")."; return false; }
    std::vector<std::vector<uint8_t>> buffers;
    for (size_t b = 0; b < j["buffers"].size(); b++) {
        const std::string& uri = j["buffers"][b]["uri"].str();
        if (uri.empty()) buffers.push_back(bin);
        else if (uri.rfind("data:", 0) == 0) buffers.push_back(dataUri(uri));
        else { std::string d = readFile(path.parent_path() / fs::u8path(uri)); buffers.emplace_back(d.begin(), d.end()); }
    }
    auto viewBytes = [&](int vi, size_t& size) -> const uint8_t* {
        const Json& bv = j["bufferViews"][vi]; int b = (int)bv["buffer"].num(-1);
        if (b < 0 || b >= (int)buffers.size()) return nullptr;
        size_t off = (size_t)bv["byteOffset"].num(0); size = (size_t)bv["byteLength"].num(0);
        if (off + size > buffers[b].size()) return nullptr;
        return buffers[b].data() + off;
    };
    // an accessor as floats (count x components); integers become floats (normalized ones 0..1)
    auto accessor = [&](int ai, int& comps) -> std::vector<float> {
        std::vector<float> out; const Json& a = j["accessors"][ai]; if (a.isNull()) return out;
        const std::string& ty = a["type"].str(); comps = ty == "SCALAR" ? 1 : ty == "VEC2" ? 2 : ty == "VEC3" ? 3 : ty == "VEC4" ? 4 : 0;
        int ct = (int)a["componentType"].num(); size_t cnt = (size_t)a["count"].num(); bool norm = a["normalized"].type == Json::Bool && a["normalized"].b;
        int cs = ct == 5126 || ct == 5125 ? 4 : ct == 5123 || ct == 5122 ? 2 : 1;
        size_t vsize = 0; const uint8_t* base = a.has("bufferView") ? viewBytes((int)a["bufferView"].num(), vsize) : nullptr;
        if (!base || !comps) return out;
        size_t stride = (size_t)j["bufferViews"][(size_t)a["bufferView"].num()]["byteStride"].num(0); if (!stride) stride = (size_t)cs * comps;
        size_t off = (size_t)a["byteOffset"].num(0);
        if (cnt && off + (cnt - 1) * stride + (size_t)cs * comps > vsize) return out;
        out.resize(cnt * comps);
        for (size_t i = 0; i < cnt; i++) for (int c = 0; c < comps; c++) {
            const uint8_t* p = base + off + i * stride + (size_t)c * cs; float v = 0;
            switch (ct) {
            case 5126: std::memcpy(&v, p, 4); break;
            case 5125: { uint32_t x; std::memcpy(&x, p, 4); v = (float)x; break; }
            case 5123: { uint16_t x; std::memcpy(&x, p, 2); v = norm ? x / 65535.f : x; break; }
            case 5122: { int16_t x; std::memcpy(&x, p, 2); v = norm ? std::max(x / 32767.f, -1.f) : x; break; }
            case 5121: v = norm ? *p / 255.f : *p; break;
            case 5120: v = norm ? std::max(*(const int8_t*)p / 127.f, -1.f) : *(const int8_t*)p; break;
            }
            out[i * comps + c] = v;
        }
        return out;
    };
    Builder B; std::map<int, int> matImg;
    auto materialImage = [&](int mi) -> int {
        auto it = matImg.find(mi); if (it != matImg.end()) return it->second;
        const Json& pbr = j["materials"][mi]["pbrMetallicRoughness"]; Img im; bool got = false;
        const Json& bt = pbr["baseColorTexture"];
        if (!bt.isNull()) {
            const Json& img = j["images"][(size_t)j["textures"][(size_t)bt["index"].num()]["source"].num(-1)];
            std::vector<uint8_t> bytes;
            if (img.has("bufferView")) { size_t n = 0; const uint8_t* p = viewBytes((int)img["bufferView"].num(), n); if (p) bytes.assign(p, p + n); }
            else if (img["uri"].str().rfind("data:", 0) == 0) bytes = dataUri(img["uri"].str());
            else if (!img["uri"].str().empty()) { std::string d = readFile(path.parent_path() / fs::u8path(img["uri"].str())); bytes.assign(d.begin(), d.end()); }
            got = imageFrom(bytes, im);
        }
        if (!got) { const Json& f = pbr["baseColorFactor"]; im = solid((float)f[0].num(1), (float)f[1].num(1), (float)f[2].num(1), (float)f[3].num(1)); }
        int id = (int)B.imgs.size(); B.imgs.push_back(im); matImg[mi] = id; return id;
    };
    using M4 = std::array<double, 16>;   // column-major, like glTF
    auto mul = [](const M4& a, const M4& b) { M4 c{}; for (int r = 0; r < 4; r++) for (int k = 0; k < 4; k++) { double s = 0; for (int q = 0; q < 4; q++) s += a[q * 4 + r] * b[k * 4 + q]; c[k * 4 + r] = s; } return c; };
    std::function<void(int, const M4&, int)> node = [&](int ni, const M4& parent, int depth) {
        if (depth > 64) return;
        const Json& nd = j["nodes"][ni]; M4 local{ 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
        if (nd["matrix"].size() == 16) for (int k = 0; k < 16; k++) local[k] = nd["matrix"][k].num();
        else {
            double tx = nd["translation"][0].num(0), ty = nd["translation"][1].num(0), tz = nd["translation"][2].num(0);
            double qx = nd["rotation"][0].num(0), qy = nd["rotation"][1].num(0), qz = nd["rotation"][2].num(0), qw = nd["rotation"][3].num(1);
            double sx = nd["scale"][0].num(1), sy = nd["scale"][1].num(1), sz = nd["scale"][2].num(1);
            double r[9] = { 1 - 2 * (qy * qy + qz * qz), 2 * (qx * qy + qz * qw), 2 * (qx * qz - qy * qw),
                            2 * (qx * qy - qz * qw), 1 - 2 * (qx * qx + qz * qz), 2 * (qy * qz + qx * qw),
                            2 * (qx * qz + qy * qw), 2 * (qy * qz - qx * qw), 1 - 2 * (qx * qx + qy * qy) };   // columns
            local = { r[0] * sx, r[1] * sx, r[2] * sx, 0, r[3] * sy, r[4] * sy, r[5] * sy, 0, r[6] * sz, r[7] * sz, r[8] * sz, 0, tx, ty, tz, 1 };
        }
        M4 w = mul(parent, local);
        if (nd.has("mesh")) {
            const Json& mesh = j["meshes"][(size_t)nd["mesh"].num()];
            for (size_t pi = 0; pi < mesh["primitives"].size(); pi++) {
                const Json& pr = mesh["primitives"][pi];
                if ((int)pr["mode"].num(4) != 4) continue;   // triangles only
                int pc = 0, nc = 0, tc = 0, ic = 0;
                std::vector<float> pos = accessor((int)pr["attributes"]["POSITION"].num(-1), pc);
                if (pc != 3 || pos.empty()) continue;
                std::vector<float> nor = pr["attributes"].has("NORMAL") ? accessor((int)pr["attributes"]["NORMAL"].num(), nc) : std::vector<float>{};
                std::vector<float> uv = pr["attributes"].has("TEXCOORD_0") ? accessor((int)pr["attributes"]["TEXCOORD_0"].num(), tc) : std::vector<float>{};
                size_t nv = pos.size() / 3;
                std::vector<uint32_t> ind;
                if (pr.has("indices")) { std::vector<float> f = accessor((int)pr["indices"].num(), ic); for (float x : f) ind.push_back((uint32_t)x); }
                else for (uint32_t q = 0; q < nv; q++) ind.push_back(q);
                int image = pr.has("material") ? materialImage((int)pr["material"].num()) : -1;
                if (image < 0) { image = (int)B.imgs.size(); B.imgs.push_back(Img{}); }
                auto vert = [&](uint32_t q) {
                    MeshVert v{};
                    double x = pos[q * 3], y = pos[q * 3 + 1], z = pos[q * 3 + 2];
                    for (int a = 0; a < 3; a++) v.p[a] = (float)(w[a] * x + w[4 + a] * y + w[8 + a] * z + w[12 + a]);
                    if (nc == 3 && q * 3 + 2 < nor.size()) { double nx = nor[q * 3], ny = nor[q * 3 + 1], nz = nor[q * 3 + 2]; double t[3]; for (int a = 0; a < 3; a++) t[a] = w[a] * nx + w[4 + a] * ny + w[8 + a] * nz; double l = std::sqrt(t[0] * t[0] + t[1] * t[1] + t[2] * t[2]); if (l > 0) for (int a = 0; a < 3; a++) v.n[a] = (float)(t[a] / l); }
                    if (tc == 2 && q * 2 + 1 < uv.size()) { v.uv[0] = uv[q * 2]; v.uv[1] = uv[q * 2 + 1]; }
                    return v;
                };
                for (size_t t = 0; t + 2 < ind.size(); t += 3) if (ind[t] < nv && ind[t + 1] < nv && ind[t + 2] < nv) B.tri(vert(ind[t]), vert(ind[t + 1]), vert(ind[t + 2]), image);
            }
        }
        for (size_t c = 0; c < nd["children"].size(); c++) node((int)nd["children"][c].num(), w, depth + 1);
    };
    M4 id{ 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    const Json& scene = j["scenes"][(size_t)j["scene"].num(0)];
    if (!scene.isNull()) for (size_t n = 0; n < scene["nodes"].size(); n++) node((int)scene["nodes"][n].num(), id, 0);
    else for (size_t n = 0; n < j["nodes"].size(); n++) node((int)n, id, 0);
    if (B.i.empty()) { err = "There are no triangles in this glTF file."; return false; }
    B.finish(m); m.unitScale = 1; m.update();   // glTF counts in metres: 1 metre = 1 block
    return true;
}

#include "fbx_import.inl"

// ------------------------------------------------------------------ animations: move the parts
int MeshModel::findClip(const std::string& n) const {
    auto low = [](char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; };   // (asked for by name dozens of times a frame: nothing copied, the length first)
    for (size_t i = 0; i < clips.size(); i++) {
        const std::string& c = clips[i].name; if (c.size() != n.size()) continue;
        size_t k = c.size(); while (k > 0 && low(c[k - 1]) == low(n[k - 1])) k--;   // (from the end: many begin alike)
        if (k == 0) return (int)i;
    }
    return -1;
}
static fbx::M4 inverseAffine(const fbx::M4& m) {
    // 3 x 3 inverse (cofactors), then the move
    double a = m[0], b = m[4], c = m[8], d = m[1], e = m[5], f = m[9], g = m[2], h = m[6], i = m[10];
    double A = e * i - f * h, B = -(d * i - f * g), C = d * h - e * g, det = a * A + b * B + c * C;
    fbx::M4 r = fbx::ident(); if (std::fabs(det) < 1e-12) return r;
    double inv[9] = { A / det, -(b * i - c * h) / det, (b * f - c * e) / det, B / det, (a * i - c * g) / det, -(a * f - c * d) / det, C / det, -(a * h - b * g) / det, (a * e - b * d) / det };
    for (int row = 0; row < 3; row++) for (int col = 0; col < 3; col++) r[col * 4 + row] = inv[row * 3 + col];
    for (int row = 0; row < 3; row++) r[12 + row] = -(r[row] * m[12] + r[4 + row] * m[13] + r[8 + row] * m[14]);
    return r;
}
void turnMix(double a[3], const double b[3], double w, int order) {
    if (w <= 0) return;
    double d[3], big = 0; for (int i = 0; i < 3; i++) { d[i] = std::remainder(b[i] - a[i], 360.0); big = std::max(big, std::fabs(d[i])); }
    if (w >= 1) { for (int i = 0; i < 3; i++) a[i] = b[i]; return; }
    if (big < 10) { for (int i = 0; i < 3; i++) a[i] += d[i] * w; return; }   // (close together: the same thing, quicker)
    static const int seq[6][3] = { { 0, 1, 2 }, { 0, 2, 1 }, { 1, 2, 0 }, { 1, 0, 2 }, { 2, 0, 1 }, { 2, 1, 0 } }; const int* q = seq[std::clamp(order, 0, 5)];
    auto quat = [&](const double r[3], double o[4]) {   // w x y z: the first turn, then the second, then the third
        double c[4] = { 1, 0, 0, 0 };
        for (int k = 0; k < 3; k++) {
            double h = r[q[k]] * 3.14159265358979 / 360, t[4] = { std::cos(h), 0, 0, 0 }, n[4]; t[1 + q[k]] = std::sin(h);
            n[0] = t[0] * c[0] - t[1] * c[1] - t[2] * c[2] - t[3] * c[3]; n[1] = t[0] * c[1] + t[1] * c[0] + t[2] * c[3] - t[3] * c[2];
            n[2] = t[0] * c[2] - t[1] * c[3] + t[2] * c[0] + t[3] * c[1]; n[3] = t[0] * c[3] + t[1] * c[2] - t[2] * c[1] + t[3] * c[0];
            for (int i = 0; i < 4; i++) c[i] = n[i];
        }
        for (int i = 0; i < 4; i++) o[i] = c[i];
    };
    double A[4], B[4]; quat(a, A); quat(b, B);
    double dt = 0; for (int i = 0; i < 4; i++) dt += A[i] * B[i]; const double sg = dt < 0 ? -1 : 1; dt = std::min(1.0, std::fabs(dt));
    double th = std::acos(dt), sn = std::sin(th), ka = sn < 1e-6 ? 1 - w : std::sin((1 - w) * th) / sn, kb = (sn < 1e-6 ? w : std::sin(w * th) / sn) * sg, Q[4], l = 0;
    for (int i = 0; i < 4; i++) { Q[i] = A[i] * ka + B[i] * kb; l += Q[i] * Q[i]; } l = std::sqrt(l); if (l < 1e-9) return; for (double& v : Q) v /= l;
    const double W = Q[0], X = Q[1], Y = Q[2], Z = Q[3];
    const double R[3][3] = { { 1 - 2 * (Y * Y + Z * Z), 2 * (X * Y - W * Z), 2 * (X * Z + W * Y) }, { 2 * (X * Y + W * Z), 1 - 2 * (X * X + Z * Z), 2 * (Y * Z - W * X) }, { 2 * (X * Z - W * Y), 2 * (Y * Z + W * X), 1 - 2 * (X * X + Y * Y) } };
    // back to the three angles; of the two ways to write a turn, the one nearer to where it came from (or is going)
    const int i = q[0], j = q[1], k = q[2]; const double e = (j - i + 3) % 3 == 1 ? 1 : -1, DEG = 180 / 3.14159265358979;
    double r1[3], r2[3]; const double sj = std::clamp(-e * R[k][i], -1.0, 1.0);
    r1[j] = std::asin(sj) * DEG;
    if (std::fabs(sj) > 0.999999) { r1[k] = w < 0.5 ? a[k] : b[k]; double g = r1[k] / DEG, cg = std::cos(g), sg2 = std::sin(g);   // (looking straight along the third axis: only their sum counts)
        double Rij = cg * R[i][j] + e * sg2 * R[j][j], Rjj = -e * sg2 * R[i][j] + cg * R[j][j]; (void)Rij;
        double Rjk = -e * sg2 * R[i][k] + cg * R[j][k]; r1[i] = std::atan2(-e * Rjk, Rjj) * DEG; }
    else { r1[i] = std::atan2(e * R[k][j], R[k][k]) * DEG; r1[k] = std::atan2(e * R[j][i], R[i][i]) * DEG; }
    r2[i] = r1[i] + 180; r2[j] = 180 - r1[j]; r2[k] = r1[k] + 180;
    const double* to = w < 0.5 ? a : b; double n1 = 0, n2 = 0;
    for (int c = 0; c < 3; c++) { r1[c] = to[c] + std::remainder(r1[c] - to[c], 360.0); r2[c] = to[c] + std::remainder(r2[c] - to[c], 360.0); n1 += std::fabs(r1[c] - to[c]); n2 += std::fabs(r2[c] - to[c]); }
    for (int c = 0; c < 3; c++) a[c] = n1 <= n2 ? r1[c] : r2[c];
}
void partMix(double* a, const double* b, double w, int order) {
    if (w <= 0) return; w = std::min(1.0, w);
    for (int i = 0; i < 3; i++) { a[i] += (b[i] - a[i]) * w; a[6 + i] += (b[6 + i] - a[6 + i]) * w; }
    turnMix(a + 3, b + 3, w, order);
}
static float sampleTrack(const AnimTrack& t, float time) {
    if (t.time.empty()) return 0;
    if (time <= t.time.front()) return t.value.front();
    if (time >= t.time.back()) return t.value.back();
    size_t k = std::upper_bound(t.time.begin(), t.time.end(), time) - t.time.begin();
    float a = t.time[k - 1], b = t.time[k], f = b > a ? (time - a) / (b - a) : 0;
    float d = t.value[k] - t.value[k - 1];
    if (t.prop == 1) d = std::remainder(d, 360.f);   // a turn goes the short way round (-150 to 177 is 33 degrees, not 327; -360 to 0 is no turn at all)
    return t.value[k - 1] + d * f;
}
std::vector<double> MeshModel::pose(int clip, float time) const {
    std::vector<double> p(parts.size() * 9);
    for (size_t i = 0; i < parts.size(); i++) for (int k = 0; k < 3; k++) { p[i * 9 + k] = parts[i].t[k]; p[i * 9 + 3 + k] = parts[i].r[k]; p[i * 9 + 6 + k] = parts[i].s[k]; }
    if (clip >= 0 && clip < (int)clips.size())
        for (const AnimTrack& t : clips[clip].tracks) if (t.part >= 0 && t.part < (int)parts.size() && t.prop >= 0 && t.prop < 3 && t.axis >= 0 && t.axis < 3) p[t.part * 9 + t.prop * 3 + t.axis] = sampleTrack(t, time);
    return p;
}
std::vector<double> poseBetween(const MeshModel& m, int clip, float time) {
    if (clip < 0 || clip >= (int)m.clips.size()) return m.pose(clip, time);
    const float f = std::max(0.f, time) * 24, f0 = std::floor(f + 1e-3f), k = f - f0; std::vector<double> a = m.pose(clip, f0 / 24); if (k < 1e-2f) return a;
    const std::vector<double> b = m.pose(clip, (f0 + 1) / 24); 
    // a joint that flips right over from one frame to the next (its neighbours undo it): there is no way between, so it and the limb around it hold the nearer frame
    const size_t n = m.parts.size(); std::vector<char> hold(n, 0); std::vector<int> kids(n, 0); for (const MeshPart& p : m.parts) if (p.parentPart >= 0 && p.parentPart < (int)n) kids[p.parentPart]++;
    for (size_t i = 0; i < n; i++) {
        const fbx::M4 A = fbx::euler({ a[i * 9 + 3], a[i * 9 + 4], a[i * 9 + 5] }, m.parts[i].order), B = fbx::euler({ b[i * 9 + 3], b[i * 9 + 4], b[i * 9 + 5] }, m.parts[i].order);
        double tr = 0; for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) tr += A[r * 4 + c] * B[r * 4 + c];
        if ((tr - 1) * 0.5 < std::cos(115 * 3.14159265358979 / 180)) { hold[i] = 1; const int p = m.parts[i].parentPart; if (p >= 0 && p < (int)n && kids[p] < 2) hold[p] = 1; }
    }
    for (int pass = 0; pass < 6; pass++) for (size_t i = 0; i < n; i++) { const int p = m.parts[i].parentPart; if (p >= 0 && p < (int)n && hold[p]) hold[i] = 1; }
    for (size_t i = 0; i < n; i++) { if (!hold[i]) partMix(&a[i * 9], &b[i * 9], k, m.parts[i].order); else if (k >= 0.5f) std::copy(&b[i * 9], &b[i * 9] + 9, &a[i * 9]); }
    return a;
}
std::vector<MeshVert> MeshModel::posed(int clip, float time) const {
    if (clip < 0 || clip >= (int)clips.size()) return raw;
    std::vector<char> on = ikUsedBy(clip);
    return posedFrom(pose(clip, time), &on);
}
std::vector<char> MeshModel::ikUsedBy(int clip) const {
    std::vector<char> on(ik.size(), 0);
    if (clip < 0 || clip >= (int)clips.size()) return on;
    for (size_t k = 0; k < ik.size(); k++) for (const AnimTrack& t : clips[clip].tracks) if (t.part == ik[k].target) { on[k] = 1; break; }
    return on;
}
// how each part is moved from where it is at rest (model space), for a pose; IK chains that are on bend their limbs
static fbx::M4 partLocal(const MeshPart& mp, const double T[3], const double R[3], const double S[3]) {   // a part's own move, turn (about its pivot) and size
    V3 piv{ mp.pivot[0], mp.pivot[1], mp.pivot[2] };
    return fbx::mul(fbx::trans({ T[0], T[1], T[2] }), fbx::mul(fbx::trans(piv), fbx::mul(fbx::euler({ mp.pre[0], mp.pre[1], mp.pre[2] }, 0),
           fbx::mul(fbx::euler({ R[0], R[1], R[2] }, mp.order), fbx::mul(fbx::trans(piv * -1), fbx::scal({ S[0], S[1], S[2] }))))));
}
V3 MeshModel::jointRest(int part) const {
    if (part < 0 || part >= (int)parts.size()) return { 0, 0, 0 };
    const MeshPart& mp = parts[part]; fbx::M4 parent; std::copy(mp.parent, mp.parent + 16, parent.begin());
    return fbx::point(fbx::mul(parent, partLocal(mp, mp.t, mp.r, mp.s)), { mp.pivot[0], mp.pivot[1], mp.pivot[2] });
}
static std::vector<fbx::M4> partMoves(const MeshModel& M, const std::vector<double>& pose, const std::vector<char>* ikOn, const std::vector<MeshReach>* reach = nullptr) {
    const auto& parts = M.parts;
    std::vector<fbx::M4> moveBy(parts.size(), fbx::ident()); std::vector<char> done(parts.size(), 0);
    if (pose.size() != parts.size() * 9) return moveBy;
    std::function<void(size_t, int)> solve = [&](size_t p, int depth) {   // a part moves by its own animation, on top of the part it hangs from
        if (done[p]) return;
        const MeshPart& mp = parts[p];
        int pp = mp.parentPart >= 0 && mp.parentPart < (int)parts.size() && mp.parentPart != (int)p && depth < 64 ? mp.parentPart : -1;
        if (pp >= 0) solve((size_t)pp, depth + 1);
        const double* now = &pose[p * 9];
        auto local = [&](const double T[3], const double R[3], const double S[3]) {
            V3 piv{ mp.pivot[0], mp.pivot[1], mp.pivot[2] };
            return fbx::mul(fbx::trans({ T[0], T[1], T[2] }), fbx::mul(fbx::trans(piv), fbx::mul(fbx::euler({ mp.pre[0], mp.pre[1], mp.pre[2] }, 0),
                   fbx::mul(fbx::euler({ R[0], R[1], R[2] }, mp.order), fbx::mul(fbx::trans(piv * -1), fbx::scal({ S[0], S[1], S[2] }))))));
        };
        fbx::M4 parent; std::copy(mp.parent, mp.parent + 16, parent.begin());
        fbx::M4 rest = fbx::mul(parent, local(mp.t, mp.r, mp.s)), at = fbx::mul(parent, local(now, now + 3, now + 6));
        if (pp >= 0) at = fbx::mul(moveBy[pp], at);   // the parent's motion carries it
        moveBy[p] = fbx::mul(at, inverseAffine(rest)); done[p] = 1;
    };
    for (size_t p = 0; p < parts.size(); p++) solve(p, 0);
    if (!ikOn && !reach) return moveBy;
    // IK: two bones. Shoulder S, elbow E, wrist W where the animation has them; the wrist should reach the target T, the elbow bend toward the pole
    auto pivotOf = [&](int p) { return fbx::point(moveBy[p], M.jointRest(p)); };   // (the joint where the pose has it)
    auto under = [&](int top, int p) { for (int d = 0; p >= 0 && d < 64; d++, p = parts[p].parentPart) if (p == top) return true; return false; };
    auto turnAbout = [&](V3 c, V3 from, V3 to) {   // the shortest turn taking direction `from` to `to`, about point c
        double lf = std::sqrt(dot(from, from)), lt = std::sqrt(dot(to, to)); if (lf < 1e-9 || lt < 1e-9) return fbx::ident();
        from = from * (1 / lf); to = to * (1 / lt);
        V3 ax = cross(from, to); double s = std::sqrt(dot(ax, ax)), c2 = std::clamp(dot(from, to), -1.0, 1.0);
        if (s < 1e-9) { if (c2 > 0) return fbx::ident(); V3 any = std::fabs(from.x) < 0.9 ? V3{ 1, 0, 0 } : V3{ 0, 1, 0 }; ax = cross(from, any); s = std::sqrt(dot(ax, ax)); }
        ax = ax * (1 / s); double ang = std::atan2(s, c2), ca = std::cos(ang), sa = std::sin(ang), t = 1 - ca;
        fbx::M4 R = fbx::ident();   // (column-major)
        R[0] = t * ax.x * ax.x + ca;        R[4] = t * ax.x * ax.y - sa * ax.z; R[8] = t * ax.x * ax.z + sa * ax.y;
        R[1] = t * ax.x * ax.y + sa * ax.z; R[5] = t * ax.y * ax.y + ca;        R[9] = t * ax.y * ax.z - sa * ax.x;
        R[2] = t * ax.x * ax.z - sa * ax.y; R[6] = t * ax.y * ax.z + sa * ax.x; R[10] = t * ax.z * ax.z + ca;
        return fbx::mul(fbx::trans(c), fbx::mul(R, fbx::trans(c * -1)));
    };
    auto bendTo = [&](int root, int mid, int end, V3 T, int pole) {   // two bones: shoulder S, elbow E, wrist W where the animation has them; the wrist to T, the elbow toward the pole
        int n = (int)parts.size();
        V3 S = pivotOf(root), E = pivotOf(mid), W = pivotOf(end);
        double a = std::sqrt(dot(E - S, E - S)), b = std::sqrt(dot(W - E, W - E)); if (a < 1e-6 || b < 1e-6) return;
        V3 d = T - S; double L = std::sqrt(dot(d, d)); if (L < 1e-6) return;
        V3 dir = d * (1 / L); L = std::clamp(L, std::fabs(a - b) + 1e-4, a + b - 1e-4);   // (out of reach: as far as it goes, straight at it)
        V3 bend = pole >= 0 && pole < n ? pivotOf(pole) - S : E - S;      // where the elbow points: the pole, else where the animation had it
        bend = bend - dir * dot(bend, dir); double bl = std::sqrt(dot(bend, bend));
        if (bl < 1e-6) { bend = cross(dir, std::fabs(dir.y) < 0.9 ? V3{ 0, 1, 0 } : V3{ 1, 0, 0 }); bl = std::sqrt(dot(bend, bend)); }
        bend = bend * (1 / bl);
        double cosA = std::clamp((a * a + L * L - b * b) / (2 * a * L), -1.0, 1.0), sinA = std::sqrt(1 - cosA * cosA);
        V3 E2 = S + dir * (a * cosA) + bend * (a * sinA), W2 = S + dir * L;
        fbx::M4 r1 = turnAbout(S, E - S, E2 - S);
        V3 W1 = fbx::point(r1, W);
        fbx::M4 r2 = turnAbout(E2, W1 - E2, W2 - E2), r21 = fbx::mul(r2, r1);
        for (int p = 0; p < n; p++) {
            if (under(mid, p)) moveBy[p] = fbx::mul(r21, moveBy[p]);
            else if (under(root, p)) moveBy[p] = fbx::mul(r1, moveBy[p]);
        }
    };
    if (ikOn) for (size_t k = 0; k < M.ik.size() && k < ikOn->size(); k++) {
        const MeshIK& c = M.ik[k]; if (!(*ikOn)[k]) continue;
        int n = (int)parts.size(); if (c.root < 0 || c.mid < 0 || c.end < 0 || c.target < 0 || c.root >= n || c.mid >= n || c.end >= n || c.target >= n) continue;
        bendTo(c.root, c.mid, c.end, pivotOf(c.target), c.pole);
    }
    if (reach) for (const MeshReach& r : *reach) {   // reaching for a point (a sword's grip on his back)
        int n = (int)parts.size(); if (r.root < 0 || r.mid < 0 || r.end < 0 || r.root >= n || r.mid >= n || r.end >= n || r.weight <= 0) continue;
        V3 W = pivotOf(r.end); const std::vector<fbx::M4> was = r.keep ? moveBy : std::vector<fbx::M4>{};
        bendTo(r.root, r.mid, r.end, W + (r.target - W) * std::min(1.0, r.weight), -1);
        if (r.keep) { const V3 W2 = pivotOf(r.end); const fbx::M4 lean = turnAbout(W2, { 0, 1, 0 }, r.up), by = fbx::mul(lean, fbx::trans(W2 - W)); for (int p = 0; p < n; p++) if (under(r.end, p)) moveBy[p] = fbx::mul(by, was[p]); }
    }
    return moveBy;
}
V3 MeshModel::partPoint(const std::vector<double>& pose, int part) const {
    if (part < 0 || part >= (int)parts.size()) return { 0, 0, 0 };
    std::vector<fbx::M4> mv = partMoves(*this, pose, nullptr);
    return fbx::point(mv[part], jointRest(part));
}
std::vector<V3> MeshModel::partCarry(const std::vector<double>& pose, int part, const std::vector<V3>& pts, const std::vector<char>* ikOn, const std::vector<MeshReach>* reach) const {
    if (part < 0 || part >= (int)parts.size() || pose.size() != parts.size() * 9) return pts;
    std::vector<fbx::M4> mv = partMoves(*this, pose, ikOn, reach); std::vector<V3> out; out.reserve(pts.size());
    for (V3 p : pts) out.push_back(fbx::point(mv[part], p));
    return out;
}
std::vector<V3> MeshModel::carryAll(const std::vector<double>& pose, const std::vector<std::pair<int, V3>>& pts, const std::vector<MeshReach>* reach) const {
    std::vector<V3> out; out.reserve(pts.size()); if (pose.size() != parts.size() * 9) { for (const auto& p : pts) out.push_back(p.second); return out; }
    const std::vector<fbx::M4> mv = partMoves(*this, pose, nullptr, reach); for (const auto& p : pts) out.push_back(p.first >= 0 && p.first < (int)mv.size() ? fbx::point(mv[p.first], p.second) : p.second); return out;
}
std::vector<PartBox> MeshModel::partBoxes(const std::vector<double>& pose, const std::vector<char>* ikOn, const std::vector<MeshReach>* reach) const {
    std::vector<PartBox> out; if (parts.empty() || vpart.size() != raw.size() || pose.size() != parts.size() * 9) return out;
    std::vector<V3> lo1(parts.size(), V3{ 1e30, 1e30, 1e30 }), hi1(parts.size(), V3{ -1e30, -1e30, -1e30 });
    for (size_t v = 0; v < raw.size(); v++) if (vpart[v] < parts.size()) {
        V3 &a = lo1[vpart[v]], &b = hi1[vpart[v]]; const float* p = raw[v].p;
        a = { std::min(a.x, (double)p[0]), std::min(a.y, (double)p[1]), std::min(a.z, (double)p[2]) }; b = { std::max(b.x, (double)p[0]), std::max(b.y, (double)p[1]), std::max(b.z, (double)p[2]) };
    }
    std::vector<fbx::M4> mv = partMoves(*this, pose, ikOn, reach);
    for (size_t i = 0; i < parts.size(); i++) if (lo1[i].x <= hi1[i].x) {
        V3 c = (lo1[i] + hi1[i]) * 0.5, h = (hi1[i] - lo1[i]) * 0.5; PartBox b; b.part = (int)i; b.c = fbx::point(mv[i], c);
        b.x = fbx::point(mv[i], c + V3{ h.x, 0, 0 }) - b.c; b.y = fbx::point(mv[i], c + V3{ 0, h.y, 0 }) - b.c; b.z = fbx::point(mv[i], c + V3{ 0, 0, h.z }) - b.c; out.push_back(b);
    }
    return out;
}
std::vector<MeshVert> MeshModel::posedFrom(const std::vector<double>& pose, const std::vector<char>* ikOn, const std::vector<MeshReach>* reach) const {
    std::vector<MeshVert> out = raw;
    if (parts.empty() || vpart.size() != raw.size() || pose.size() != parts.size() * 9) return out;
    std::vector<fbx::M4> moveBy = partMoves(*this, pose, ikOn, reach);
    for (size_t v = 0; v < out.size(); v++) {
        uint16_t p = vpart[v]; if (p >= parts.size()) continue;
        V3 q = fbx::point(moveBy[p], { out[v].p[0], out[v].p[1], out[v].p[2] }); V3 n = fbx::dir(moveBy[p], { out[v].n[0], out[v].n[1], out[v].n[2] });
        out[v].p[0] = (float)q.x; out[v].p[1] = (float)q.y; out[v].p[2] = (float)q.z; out[v].n[0] = (float)n.x; out[v].n[1] = (float)n.y; out[v].n[2] = (float)n.z;
    }
    return out;
}

// ------------------------------------------------------------------ Blockbench (.bbmodel): cubes and meshes, bones (groups), null objects,
// IK chains and animations. Groups become moving parts (their elements move with them, a group inside a group hangs from it), null objects become
// parts without corners (IK targets, poles, sockets), an IK chain bends a limb so its end reaches its target (two bones: upper and lower).
// a face's corners in the order round its edge, as Blockbench sorts them (its file lists a quad's corners in any order)
static void bbRound(std::vector<std::string>& q, std::map<std::string, V3>& at) {
    if (q.size() != 4) return;
    auto apart = [&](int b1, int b2, int t, int c) { const V3 o = at[q[b1]], ax = normalize(at[q[b2]] - o); auto off = [&](V3 p) { p = p - o; return p - ax * dot(p, ax); }; return dot(off(at[q[t]]), off(at[q[c]])) < 0; };
    if (apart(1, 2, 0, 3)) q = { q[2], q[0], q[1], q[3] }; else if (apart(0, 1, 2, 3)) q = { q[0], q[2], q[1], q[3] };
}
static double bbNum(const Json& j, double def = 0) {   // a keyframe value: a number, or a number in a string (Molang: other expressions count as 0)
    if (j.type == Json::Number) return j.num(def);
    if (j.type == Json::String) { const std::string& t = j.str(); char* e = nullptr; double v = std::strtod(t.c_str(), &e); return e && e != t.c_str() ? v : def; }
    return def;
}
static bool importBbmodel(const fs::path& path, MeshModel& m, std::string& err) {
    Json j; if (!parseJson(readFile(path), j, &err)) { err = "This Blockbench file could not be read (" + err + ")."; return false; }
    Builder B;
    double resW = j["resolution"]["width"].num(16), resH = j["resolution"]["height"].num(16);
    std::vector<std::pair<double, double>> uvSize;   // per texture: the size its face coordinates are counted in
    for (size_t t = 0; t < j["textures"].size(); t++) {
        const Json& tx = j["textures"][t]; Img im;
        if (tx["source"].str().rfind("data:", 0) == 0) imageFrom(dataUri(tx["source"].str()), im);
        else if (!tx["path"].str().empty()) { std::string bytes = readFile(fs::u8path(tx["path"].str())); imageFrom(std::vector<uint8_t>(bytes.begin(), bytes.end()), im); }
        B.imgs.push_back(im);
        uvSize.push_back({ tx["uv_width"].num(resW), tx["uv_height"].num(resH) });
    }
    // ---- the bones: groups (from the outliner: who hangs from whom) and null objects
    std::map<std::string, const Json*> elemOf, groupOf;
    for (size_t e = 0; e < j["elements"].size(); e++) elemOf[j["elements"][e]["uuid"].str()] = &j["elements"][e];
    for (size_t g = 0; g < j["groups"].size(); g++) groupOf[j["groups"][g]["uuid"].str()] = &j["groups"][g];
    std::map<std::string, int> partOf;                 // uuid (group or null object) -> part
    std::map<std::string, int> elemPart;               // element uuid -> the part it moves with (-1: none)
    std::vector<fbx::M4> restW;                        // per part: where it is at rest (model space)
    auto addPart = [&](const std::string& name, V3 pivot, const double rot[3], int parent) {
        MeshPart p{}; p.name = name; fbx::M4 pw = parent >= 0 ? restW[parent] : fbx::ident(); std::copy(pw.begin(), pw.end(), p.parent);
        for (int k = 0; k < 3; k++) { p.t[k] = 0; p.r[k] = rot[k]; p.s[k] = 1; p.pre[k] = 0; }
        p.pivot[0] = pivot.x; p.pivot[1] = pivot.y; p.pivot[2] = pivot.z; p.parentPart = parent; p.order = 0;   // (order 0: Rz * Ry * Rx, as Blockbench)
        fbx::M4 local = fbx::mul(fbx::trans(pivot), fbx::mul(fbx::euler({ rot[0], rot[1], rot[2] }, 0), fbx::trans(pivot * -1)));
        restW.push_back(fbx::mul(pw, local)); m.parts.push_back(p); return (int)m.parts.size() - 1;
    };
    std::function<void(const Json&, int)> walk = [&](const Json& list, int parent) {
        for (size_t i = 0; i < list.size(); i++) {
            const Json& c = list[i];
            if (c.type == Json::String) {   // an element (or a null object) in this group
                std::string id = c.str(); auto it = elemOf.find(id); if (it == elemOf.end()) continue;
                const Json& el = *it->second;
                if (el["type"].str() == "null_object") {
                    double z[3] = { 0, 0, 0 }; V3 at{ el["position"][0].num(), el["position"][1].num(), el["position"][2].num() };
                    if (parent >= 0) at = fbx::point(restW[parent], at);   // (its position is given at rest; parts hold it unturned - the same at rest)
                    partOf[id] = addPart(el["name"].str(), at, z, parent);
                } else elemPart[id] = parent;
                continue;
            }
            std::string id = c["uuid"].str(); auto g = groupOf.find(id); if (g == groupOf.end()) continue;
            const Json& gr = *g->second;
            if (gr.has("export") && gr["export"].type == Json::Bool && !gr["export"].b) continue;
            double rot[3] = { 0, 0, 0 }; if (gr["rotation"].type == Json::Array) for (int k = 0; k < 3; k++) rot[k] = gr["rotation"][k].num();
            V3 o{ gr["origin"][0].num(), gr["origin"][1].num(), gr["origin"][2].num() };
            int me = addPart(gr["name"].str(), o, rot, parent); partOf[id] = me;
            walk(c["children"], me);
        }
    };
    if (j["outliner"].type == Json::Array) walk(j["outliner"], -1);
    for (auto& kv : elemOf) if (!partOf.count(kv.first) && !elemPart.count(kv.first)) {   // not in the outliner: null objects still count (at the root)
        const Json& el = *kv.second;
        if (el["type"].str() == "null_object") { double z[3] = { 0, 0, 0 }; partOf[kv.first] = addPart(el["name"].str(), { el["position"][0].num(), el["position"][1].num(), el["position"][2].num() }, z, -1); }
    }
    // ---- the shapes: cubes and meshes, each placed where its group has it at rest
    int shapes = 0;
    std::vector<uint16_t> vp;   // per corner: its part
    std::vector<uint8_t> vl;    // per corner: its look (hair_<style>_...: 1-based), 0 always there
    for (size_t e = 0; e < j["elements"].size(); e++) {
        const Json& el = j["elements"][e]; std::string type = el.has("type") ? el["type"].str() : "cube";
        if (type != "cube" && type != "mesh") continue;
        int look = 0; bool shown = !(el.has("visibility") && el["visibility"].type == Json::Bool && !el["visibility"].b);
        {   // hair_<style>_<part>: one of the switchable looks, kept even when hidden in the file (the game picks one)
            std::string nm = el["name"].str();
            if (nm.size() > 5 && nm.compare(0, 5, "hair_") == 0) {
                std::string st = nm.substr(5); size_t u = st.find('_'); if (u != std::string::npos) st = st.substr(0, u);
                if (!st.empty()) {
                    auto it = std::find(m.looks.begin(), m.looks.end(), st);
                    if (it == m.looks.end() && m.looks.size() < 250) { m.looks.push_back(st); it = m.looks.end() - 1; }
                    if (it != m.looks.end()) { look = (int)(it - m.looks.begin()) + 1; if (shown && !m.lookOn) m.lookOn = look; }
                }
            }
        }
        if (!shown && !look) continue;   // (hidden in Blockbench: not in the game)
        if (el.has("export") && el["export"].type == Json::Bool && !el["export"].b) continue;
        auto ep = elemPart.find(el["uuid"].str()); int part = ep == elemPart.end() ? -1 : ep->second;
        fbx::M4 W = part >= 0 ? restW[part] : fbx::ident();
        double rot[3] = { 0, 0, 0 }, o[3];
        for (int k = 0; k < 3; k++) o[k] = el["origin"][k].num();
        if (el["rotation"].type == Json::Array) for (int k = 0; k < 3; k++) rot[k] = el["rotation"][k].num();
        else if (el["rotation"].type == Json::Object) {   // older files: one angle around one axis
            std::string ax = el["rotation"]["axis"].str(); int k = ax == "x" ? 0 : ax == "z" ? 2 : 1; rot[k] = el["rotation"]["angle"].num();
            for (int q = 0; q < 3; q++) o[q] = el["rotation"]["origin"][q].num(o[q]);
        }
        double R[9]; eulerZYX(rot, R);
        size_t before = B.v.size();
        if (type == "cube") {
            double inf = el["inflate"].num(0), f[3], t[3];
            for (int k = 0; k < 3; k++) { f[k] = el["from"][k].num() - inf; t[k] = el["to"][k].num() + inf; }
            auto P = [&](double x, double y, double z) {   // its own turn around its origin, then its group's place
                double d[3] = { x - o[0], y - o[1], z - o[2] }, r[3];
                for (int a = 0; a < 3; a++) r[a] = R[a * 3] * d[0] + R[a * 3 + 1] * d[1] + R[a * 3 + 2] * d[2];
                V3 q = fbx::point(W, { r[0] + o[0], r[1] + o[1], r[2] + o[2] });
                return std::array<float, 3>{ (float)q.x, (float)q.y, (float)q.z };
            };
            auto N = [&](double x, double y, double z) { V3 q = fbx::dir(W, { R[0] * x + R[1] * y + R[2] * z, R[3] * x + R[4] * y + R[5] * z, R[6] * x + R[7] * y + R[8] * z }); return std::array<float, 3>{ (float)q.x, (float)q.y, (float)q.z }; };
            struct Side { const char* name; double c[4][3]; double n[3]; };
            const Side sides[6] = {
                { "north", { { t[0], t[1], f[2] }, { f[0], t[1], f[2] }, { f[0], f[1], f[2] }, { t[0], f[1], f[2] } }, { 0, 0, -1 } },
                { "south", { { f[0], t[1], t[2] }, { t[0], t[1], t[2] }, { t[0], f[1], t[2] }, { f[0], f[1], t[2] } }, { 0, 0, 1 } },
                { "east", { { t[0], t[1], t[2] }, { t[0], t[1], f[2] }, { t[0], f[1], f[2] }, { t[0], f[1], t[2] } }, { 1, 0, 0 } },
                { "west", { { f[0], t[1], f[2] }, { f[0], t[1], t[2] }, { f[0], f[1], t[2] }, { f[0], f[1], f[2] } }, { -1, 0, 0 } },
                { "up", { { f[0], t[1], f[2] }, { t[0], t[1], f[2] }, { t[0], t[1], t[2] }, { f[0], t[1], t[2] } }, { 0, 1, 0 } },
                { "down", { { f[0], f[1], t[2] }, { t[0], f[1], t[2] }, { t[0], f[1], f[2] }, { f[0], f[1], f[2] } }, { 0, -1, 0 } },
            };
            for (const Side& sd : sides) {
                const Json& face = el["faces"][sd.name];
                if (face.isNull() || face["texture"].isNull() || face["texture"].type == Json::Bool) continue;
                int ti = (int)face["texture"].num(0);
                std::pair<double, double> us = ti >= 0 && ti < (int)uvSize.size() ? uvSize[ti] : std::make_pair(resW, resH);
                double u1 = face["uv"][0].num() / us.first, v1 = face["uv"][1].num() / us.second, u2 = face["uv"][2].num() / us.first, v2 = face["uv"][3].num() / us.second;
                double uv[4][2] = { { u1, v1 }, { u2, v1 }, { u2, v2 }, { u1, v2 } };
                int k = ((int)std::lround(face["rotation"].num(0) / 90) % 4 + 4) % 4;
                auto nn = N(sd.n[0], sd.n[1], sd.n[2]);
                MeshVert q[4];
                for (int c = 0; c < 4; c++) {
                    auto pp = P(sd.c[c][0], sd.c[c][1], sd.c[c][2]); const double* w = uv[(c - k + 4) % 4];
                    q[c] = { { pp[0], pp[1], pp[2] }, { (float)w[0], (float)w[1] }, { nn[0], nn[1], nn[2] } };
                }
                float ref[3] = { nn[0], nn[1], nn[2] };
                B.tri(q[0], q[3], q[2], ti, ref); B.tri(q[0], q[2], q[1], ti, ref);
            }
        } else {   // a mesh: corners by name (from its origin, turned with it), faces of 3 or 4 corners, each corner with its own texture spot
            std::map<std::string, V3> at; V3 mid{ 0, 0, 0 };
            const Json& vs = el["vertices"];
            for (const auto& kvv : vs.o) {
                const std::string& key = kvv.first; const Json& c = kvv.second;
                double d[3] = { c[0].num(), c[1].num(), c[2].num() }, r[3];
                for (int a = 0; a < 3; a++) r[a] = R[a * 3] * d[0] + R[a * 3 + 1] * d[1] + R[a * 3 + 2] * d[2];
                V3 q = fbx::point(W, { r[0] + o[0], r[1] + o[1], r[2] + o[2] }); at[key] = q; mid = mid + q;
            }
            if (!at.empty()) mid = mid * (1.0 / at.size());
            const Json& fs_ = el["faces"];
            std::vector<std::array<V3, 3>> skin; std::vector<const Json*> skinOf;   // all its triangles: to tell the outside from the inside
            for (const auto& kvf : fs_.o) {
                std::vector<std::string> q; for (size_t c = 0; c < kvf.second["vertices"].size(); c++) q.push_back(kvf.second["vertices"][c].str());
                bool ok = q.size() == 3 || q.size() == 4; for (auto& id : q) ok = ok && at.count(id) > 0; if (!ok) continue;
                bbRound(q, at); skin.push_back({ at[q[0]], at[q[1]], at[q[2]] }); skinOf.push_back(&kvf.second); if (q.size() == 4) { skin.push_back({ at[q[0]], at[q[2]], at[q[3]] }); skinOf.push_back(&kvf.second); }
            }
            // is the open air on that side? a ray from the face crosses the rest of the skin an even number of times (three, a little apart: one may graze an edge)
            auto airThere = [&](V3 from, V3 dir, const Json* self) {
                const double L = length(dir); if (L < 1e-12) return true; dir = dir * (1 / L); const V3 s1 = normalize(cross(dir, std::fabs(dir.y) < 0.9 ? V3{ 0, 1, 0 } : V3{ 1, 0, 0 })), s2 = cross(dir, s1); int even = 0;
                for (int k = 0; k < 3; k++) {
                    const V3 d = dir + s1 * (0.0231 * (k - 0.9)) + s2 * (0.0173 * (k == 1 ? 1.3 : -0.7)); int n = 0;
                    for (size_t i = 0; i < skin.size(); i++) { if (skinOf[i] == self) continue; const V3 e1 = skin[i][1] - skin[i][0], e2 = skin[i][2] - skin[i][0], p = cross(d, e2); const double det = dot(e1, p); if (std::fabs(det) < 1e-12) continue;
                        const V3 q = from - skin[i][0]; const double u = dot(q, p) / det; if (u < 0 || u > 1) continue; const V3 r = cross(q, e1); const double w = dot(d, r) / det; if (w < 0 || u + w > 1) continue; n += dot(e2, r) / det > 1e-7; }
                    even += n % 2 == 0;
                }
                return even >= 2;
            };
            for (const auto& kvf : fs_.o) {
                const Json& face = kvf.second;
                if (face["texture"].isNull() || face["texture"].type == Json::Bool) continue;
                int ti = (int)face["texture"].num(0);
                std::pair<double, double> us = ti >= 0 && ti < (int)uvSize.size() ? uvSize[ti] : std::make_pair(resW, resH);
                std::vector<std::string> ids; for (size_t c = 0; c < face["vertices"].size(); c++) ids.push_back(face["vertices"][c].str());
                if (ids.size() < 3 || ids.size() > 4) continue;
                bool ok = true; for (auto& id : ids) ok &= at.count(id) > 0; if (!ok) continue;
                auto vert = [&](const std::string& id) { V3 q = at[id]; const Json& uvj = face["uv"][id]; return MeshVert{ { (float)q.x, (float)q.y, (float)q.z }, { (float)(uvj[0].num() / us.first), (float)(uvj[1].num() / us.second) }, { 0, 0, 0 } }; };
                bbRound(ids, at);
                V3 a = at[ids[0]], b = at[ids[1]], c = at[ids[2]], n = cross(b - a, c - a), n1 = n;
                if (ids.size() == 4) n = n + cross(c - a, at[ids[3]] - a);
                V3 fc = (a + b + c) * (1.0 / 3); const bool front = airThere(fc, n1, &face), back = airThere(fc, n1 * -1.0, &face);
                if (back && !front) n = n * -1;   // (outwards: where the air is - a hollow shield's back too. Air on both sides or none, a cloth or a wall inside: the side Blockbench shows)
                float ref[3] = { (float)n.x, (float)n.y, (float)n.z };
                B.tri(vert(ids[0]), vert(ids[1]), vert(ids[2]), ti, ref);
                if (ids.size() == 4) B.tri(vert(ids[0]), vert(ids[2]), vert(ids[3]), ti, ref);
            }
        }
        vp.resize(B.v.size(), part >= 0 ? (uint16_t)part : (uint16_t)0xFFFF); vl.resize(B.v.size(), (uint8_t)look); (void)before;
        shapes++;
    }
    if (!shapes) { err = "This Blockbench file has no cubes or meshes in it."; return false; }
    // ---- IK chains: a null object pulls the end of a limb (its "ik_target" group) from its "ik_source" group, bending toward the "ik_pole" null
    for (size_t e = 0; e < j["elements"].size(); e++) {
        const Json& el = j["elements"][e]; if (el["type"].str() != "null_object" || el["ik_target"].str().empty()) continue;
        auto tg = partOf.find(el["uuid"].str()), end = partOf.find(el["ik_target"].str()), src = partOf.find(el["ik_source"].str()), pole = partOf.find(el["ik_pole"].str());
        if (tg == partOf.end() || end == partOf.end() || src == partOf.end()) continue;
        MeshIK ik; ik.target = tg->second; ik.end = end->second; ik.root = src->second; ik.pole = pole == partOf.end() ? -1 : pole->second;
        int mid = m.parts[ik.end].parentPart; if (mid < 0 || m.parts[mid].parentPart != ik.root) continue;   // (two bones: root -> middle -> end)
        ik.mid = mid; m.ik.push_back(ik);
    }
    // ---- animations: per bone (or null object) its turn, move and size over time; a turn adds to the bone's own
    for (size_t a = 0; a < j["animations"].size(); a++) {
        const Json& an = j["animations"][a]; AnimClip clip; clip.name = an["name"].str(); clip.length = (float)an["length"].num(0);
        const Json& ams = an["animators"];
        for (const auto& kva : ams.o) {
            auto pi = partOf.find(kva.first); if (pi == partOf.end()) continue;
            int part = pi->second; const Json& kfs = kva.second["keyframes"];
            for (int prop = 0; prop < 3; prop++) {
                const char* ch = prop == 0 ? "position" : prop == 1 ? "rotation" : "scale";
                std::vector<std::pair<float, std::array<double, 3>>> keys; std::vector<std::pair<float, bool>> stepAt;
                for (size_t q = 0; q < kfs.size(); q++) {
                    const Json& kf = kfs[q]; if (kf["channel"].str() != ch) continue;
                    const Json& dp = kf["data_points"][0];
                    keys.push_back({ (float)kf["time"].num(0), { bbNum(dp["x"], prop == 2), bbNum(dp["y"], prop == 2), bbNum(dp["z"], prop == 2) } });
                    stepAt.push_back({ (float)kf["time"].num(0), kf["interpolation"].str() == "step" });
                }
                if (keys.empty()) continue;
                std::sort(keys.begin(), keys.end(), [](auto& x, auto& y) { return x.first < y.first; });
                std::sort(stepAt.begin(), stepAt.end(), [](auto& x, auto& y) { return x.first < y.first; });
                {   // a "step" key holds its value until the next key (a head that comes off at once, not shrinking): one more key just before the next
                    std::vector<std::pair<float, std::array<double, 3>>> held;
                    for (size_t q = 0; q < keys.size(); q++) {
                        held.push_back(keys[q]);
                        if (q + 1 < keys.size() && q < stepAt.size() && stepAt[q].second && keys[q + 1].first - keys[q].first > 2e-3f)
                            held.push_back({ keys[q + 1].first - 1e-3f, keys[q].second });
                    }
                    keys = held;
                }
                for (int axis = 0; axis < 3; axis++) {
                    AnimTrack t; t.part = part; t.prop = prop; t.axis = axis;
                    double base = prop == 1 ? m.parts[part].r[axis] : 0;
                    for (auto& kq : keys) { t.time.push_back(kq.first); t.value.push_back((float)(base + kq.second[axis])); clip.length = std::max(clip.length, kq.first); }
                    clip.tracks.push_back(t);
                }
            }
        }
        m.clips.push_back(clip);
    }
    m.vlook = vl; if (m.looks.empty()) m.vlook.clear();
    B.finish(m); m.vpart = vp; if (m.parts.empty()) m.vpart.clear();
    m.unitScale = 1.0 / 16; m.update();
    return true;
}

// ---------------------------------------------------------------- the gaps between faces in a picture
static std::vector<uint8_t> faceCover(const MeshModel& m) {   // which pixels' middles a face covers
    std::vector<uint8_t> c((size_t)m.tw * m.th, 0);
    for (size_t t = 0; t + 2 < m.idx.size(); t += 3) {
        double x[3], y[3]; for (int k = 0; k < 3; k++) { const MeshVert& v = m.raw[m.idx[t + k]]; x[k] = v.uv[0] * m.tw; y[k] = v.uv[1] * m.th; }
        const double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]); if (std::fabs(area) < 1e-9) continue;
        const int x0 = std::max(0, (int)std::floor(std::min({ x[0], x[1], x[2] }))), x1 = std::min(m.tw - 1, (int)std::ceil(std::max({ x[0], x[1], x[2] }))), y0 = std::max(0, (int)std::floor(std::min({ y[0], y[1], y[2] }))), y1 = std::min(m.th - 1, (int)std::ceil(std::max({ y[0], y[1], y[2] })));
        for (int j = y0; j <= y1; j++) for (int i = x0; i <= x1; i++) { const double px = i + 0.5, py = j + 0.5; bool in = true; for (int k = 0; k < 3 && in; k++) { const int n = (k + 1) % 3; in = ((x[n] - x[k]) * (py - y[k]) - (y[n] - y[k]) * (px - x[k])) * (area > 0 ? 1 : -1) >= -1e-9; } if (in) c[(size_t)j * m.tw + i] = 1; }
    }
    return c;
}
static int spread(int w, int h, int wide, std::vector<uint8_t> known, const std::vector<uint8_t>& empty, std::vector<uint8_t>& px) {   // known pixels' colours go on into the empty ones beside them
    static const int D[8][2] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 }, { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 } }; int n = 0;
    for (int pass = 0; pass < wide; pass++) { std::vector<std::pair<size_t, size_t>> put; for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { const size_t i = (size_t)y * w + x; if (known[i] || !empty[i]) continue; for (const auto& d : D) { const int a = x + d[0], b = y + d[1]; if (a < 0 || b < 0 || a >= w || b >= h || !known[(size_t)b * w + a]) continue; put.push_back({ i, (size_t)b * w + a }); break; } }
        for (const auto& q : put) { for (int k = 0; k < 4; k++) px[q.first * 4 + k] = px[q.second * 4 + k]; known[q.first] = 1; n++; } if (put.empty()) break; }
    return n;
}
int fillGaps(MeshModel& m, int wide) {
    const size_t n = (size_t)m.tw * m.th; if (!n || m.tex.size() != n * 4) return 0; const std::vector<uint8_t> c = faceCover(m); std::vector<uint8_t> known(n), empty(n); bool any = false; for (size_t i = 0; i < n; i++) { const uint8_t a = m.tex[i * 4 + 3]; known[i] = c[i] && a > 127; empty[i] = !c[i] && a < 8; any |= empty[i] != 0; } return any ? spread(m.tw, m.th, wide, known, empty, m.tex) : 0;
}
int fillMaskGaps(const MeshModel& m, std::vector<uint8_t>& mask, int wide) {
    const size_t n = (size_t)m.tw * m.th; if (!n || mask.size() != n * 4) return 0; const std::vector<uint8_t> c = faceCover(m); std::vector<uint8_t> empty(n); for (size_t i = 0; i < n; i++) empty[i] = !c[i] && mask[i * 4] <= 128 && mask[i * 4 + 1] <= 128; return spread(m.tw, m.th, wide, c, empty, mask);
}

bool importModel(const std::string& path, MeshModel& out, std::string& error) {
    fs::path p = fs::u8path(path);
    std::string e = p.extension().string(); for (auto& c : e) c = (char)std::tolower((unsigned char)c);
    out = MeshModel{}; out.name = p.stem().string(); out.source = p.filename().string();
    bool ok = e == ".bbmodel" ? importBbmodel(p, out, error) : e == ".obj" ? importObj(p, out, error) : (e == ".gltf" || e == ".glb") ? importGltf(p, out, error)
            : e == ".fbx" ? importFbx(p, out, error) : (error = "Models can be .bbmodel (Blockbench), .obj, .gltf, .glb or .fbx files.", false);
    if (ok && out.triangles() == 0) { error = "The model has no triangles."; return false; }
    if (ok && e == ".bbmodel") fillGaps(out);
    if (ok) { out.mirrorX(); out.restClosed(); }   // (into the engine's left-handed space)
    return ok;
}

static bool wordIn(const std::string& name, const char* w) { std::string l; for (char c : name) l += (char)std::tolower((unsigned char)c); return l.find(w) != std::string::npos; }
int MeshModel::openingClip(bool closing) const {
    int c = findClip(closing ? "close" : "open"); if (c >= 0) return c;
    for (size_t i = 0; i < clips.size(); i++) if (wordIn(clips[i].name, closing ? "close" : "open")) return (int)i; return -1;
}
float MeshModel::lidFront() const {
    const int c = openingClip(); if (c < 0 || clips[c].tracks.empty()) return 0; int part = clips[c].tracks[0].part; for (const AnimTrack& t : clips[c].tracks) if (t.prop == 1 && t.value.size() > 1 && std::fabs(t.value.back() - t.value.front()) > 5) { part = t.part; break; }
    const V3 h = jointRest(part); const double x = h.x - (lo.x + hi.x) * 0.5, z = h.z - (lo.z + hi.z) * 0.5; if (std::max(std::fabs(x), std::fabs(z)) < 1e-3) return 0;
    const double u = std::fabs(x) / std::max(1e-6, hi.x - lo.x), w = std::fabs(z) / std::max(1e-6, hi.z - lo.z); return w >= u ? (z > 0 ? 180.f : 0.f) : x > 0 ? -90.f : 90.f;
}
bool MeshModel::restClosed() {
    const int c = openingClip(); if (c < 0 || parts.empty() || vpart.size() != raw.size()) return false;
    for (const AnimClip& k : clips) if (!wordIn(k.name, "open") && !wordIn(k.name, "close")) return false;   // (a figure with a clip for opening a chest stays as it is)
    const std::vector<double> at = pose(c, 0), was = pose(-1, 0); bool differs = false; for (size_t i = 0; i < at.size(); i++) differs = differs || std::fabs(at[i] - was[i]) > 1e-3; if (!differs) return false;
    const std::vector<fbx::M4> mv = partMoves(*this, at, nullptr); raw = posedFrom(at);
    for (size_t p = 0; p < parts.size(); p++) {
        MeshPart& q = parts[p]; for (int k = 0; k < 3; k++) { q.t[k] = at[p * 9 + k]; q.r[k] = at[p * 9 + 3 + k]; q.s[k] = at[p * 9 + 6 + k]; }
        if (q.parentPart >= 0 && q.parentPart < (int)parts.size()) { fbx::M4 m; std::copy(q.parent, q.parent + 16, m.begin()); m = fbx::mul(mv[q.parentPart], m); std::copy(m.begin(), m.end(), q.parent); }
    }
    update(); return true;
}

// ------------------------------------------------------------------ collision: fill the shape with small cubes, merge them into boxes
Box3 doorOpening(const MeshModel& m) {
    Box3 b{ { 1e30, 1e30, 1e30 }, { -1e30, -1e30, -1e30 } }; bool any = false;
    if (m.vpart.size() == m.raw.size())
        for (size_t i = 0; i < m.raw.size(); i++) if (m.vpart[i] != 0xFFFF) {
            V3 p = m.blockPos(m.raw[i]); any = true;
            b.lo = { std::min(b.lo.x, p.x), std::min(b.lo.y, p.y), std::min(b.lo.z, p.z) }; b.hi = { std::max(b.hi.x, p.x), std::max(b.hi.y, p.y), std::max(b.hi.z, p.z) };
        }
    if (!any) b = { { m.sx * 0.15, 0, 0 }, { m.sx * 0.85, m.sy * 0.85, m.sz } };
    return b;
}
std::vector<Box3> meshBoxes(const MeshModel& m, int maxCells, bool stillOnly) {
    std::vector<Box3> out;
    double ext = std::max({ m.sx, m.sy, m.sz }); if (ext <= 0 || m.idx.empty()) return out;
    double cell = std::max(1.0 / 8, ext / maxCells);
    int nx = std::max(1, (int)std::ceil(m.sx / cell - 1e-6)), ny = std::max(1, (int)std::ceil(m.sy / cell - 1e-6)), nz = std::max(1, (int)std::ceil(m.sz / cell - 1e-6));
    int X = nx + 2, Y = ny + 2, Z = nz + 2;   // one empty cell around it, so "outside" is connected
    std::vector<uint8_t> g((size_t)X * Y * Z, 0);   // 0 unknown, 1 surface, 2 outside
    auto at = [&](int x, int y, int z) -> uint8_t& { return g[((size_t)y * Z + z) * X + x]; };
    auto mark = [&](V3 p) {
        int x = std::clamp((int)std::floor(p.x / cell), 0, nx - 1) + 1, y = std::clamp((int)std::floor(p.y / cell), 0, ny - 1) + 1, z = std::clamp((int)std::floor(p.z / cell), 0, nz - 1) + 1;
        at(x, y, z) = 1;
    };
    for (size_t t = 0; t + 2 < m.idx.size(); t += 3) {   // dense points on every triangle
        if (stillOnly && m.vpart.size() == m.raw.size() && m.vpart[m.idx[t]] != 0xFFFF) continue;
        V3 a = m.blockPos(m.raw[m.idx[t]]), b = m.blockPos(m.raw[m.idx[t + 1]]), c = m.blockPos(m.raw[m.idx[t + 2]]);
        auto len = [](V3 d) { return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z); };
        int steps = std::max(1, (int)std::ceil(std::max({ len(b - a), len(c - a), len(c - b) }) / (cell * 0.45)));
        steps = std::min(steps, 2000);
        for (int i = 0; i <= steps; i++) for (int k = 0; k <= steps - i; k++) {
            double u = (double)i / steps, v = (double)k / steps;
            mark(a + (b - a) * u + (c - a) * v);
        }
    }
    // everything the outside can reach without crossing the surface is outside; the rest is the solid inside
    std::vector<int> stack; stack.push_back(0); at(0, 0, 0) = 2;
    while (!stack.empty()) {
        int i = stack.back(); stack.pop_back(); int x = i % X, z = (i / X) % Z, y = i / (X * Z);
        const int d[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
        for (auto& o : d) {
            int a = x + o[0], b = y + o[1], c = z + o[2]; if (a < 0 || b < 0 || c < 0 || a >= X || b >= Y || c >= Z) continue;
            if (at(a, b, c) == 0) { at(a, b, c) = 2; stack.push_back((b * Z + c) * X + a); }
        }
    }
    auto solid = [&](int x, int y, int z) { return at(x + 1, y + 1, z + 1) != 2; };
    std::vector<uint8_t> used((size_t)nx * ny * nz, 0);
    auto u = [&](int x, int y, int z) -> uint8_t& { return used[((size_t)y * nz + z) * nx + x]; };
    for (int y = 0; y < ny; y++) for (int z = 0; z < nz; z++) for (int x = 0; x < nx; x++) {
        if (u(x, y, z) || !solid(x, y, z)) continue;
        int x2 = x; while (x2 + 1 < nx && !u(x2 + 1, y, z) && solid(x2 + 1, y, z)) x2++;
        auto rowOk = [&](int yy, int zz) { for (int k = x; k <= x2; k++) if (u(k, yy, zz) || !solid(k, yy, zz)) return false; return true; };
        int z2 = z; while (z2 + 1 < nz && rowOk(y, z2 + 1)) z2++;
        auto layerOk = [&](int yy) { for (int zz = z; zz <= z2; zz++) if (!rowOk(yy, zz)) return false; return true; };
        int y2 = y; while (y2 + 1 < ny && layerOk(y2 + 1)) y2++;
        for (int yy = y; yy <= y2; yy++) for (int zz = z; zz <= z2; zz++) for (int k = x; k <= x2; k++) u(k, yy, zz) = 1;
        out.push_back({ { x * cell, y * cell, z * cell }, { std::min(m.sx, (x2 + 1) * cell), std::min(m.sy, (y2 + 1) * cell), std::min(m.sz, (z2 + 1) * cell) } });
    }
    return out;
}

// ------------------------------------------------------------------ built-in looks for helper objects
std::vector<std::string> builtinShapeNames() { return { "@chest", "@lever", "@sign", "@button", "@button-wall", "@plate", "@beacon", "@health", "@key", "@gem", "@checkpoint", "@teleporter", "@zone", "@loadzone", "@light", "@emitter", "@map-camera", "@map-station", "@enemy-crawler", "@enemy-hopper", "@enemy-flyer", "@enemy-walker", "@enemy-skree", "@enemy-turret", "@save-station", "@ambient", "@grapple-point" }; }
bool builtinShape(const std::string& name, MeshModel& m) {
    Builder B;
    auto colour = [&](uint32_t c) { Img im = solid(((c >> 16) & 255) / 255.f, ((c >> 8) & 255) / 255.f, (c & 255) / 255.f, 1); int id = (int)B.imgs.size(); B.imgs.push_back(im); return id; };
    auto quadTri = [&](V3 a, V3 b, V3 c, int img) { MeshVert x{ { (float)a.x, (float)a.y, (float)a.z }, { 0.5f, 0.5f }, { 0, 0, 0 } }, y = x, z = x;
        y.p[0] = (float)b.x; y.p[1] = (float)b.y; y.p[2] = (float)b.z; z.p[0] = (float)c.x; z.p[1] = (float)c.y; z.p[2] = (float)c.z;
        V3 mid = (a + b + c) * (1.0 / 3); float ref[3] = { (float)mid.x, (float)(mid.y - 0.5), (float)mid.z }; B.tri(x, y, z, img, ref); };
    auto prism = [&](int sides, double r, double y0, double y1, int img, double twist = 0) {   // a flat n-sided pad
        for (int k = 0; k < sides; k++) {
            double a0 = twist + k * 6.2831853 / sides, a1 = twist + (k + 1) * 6.2831853 / sides;
            V3 p0{ std::cos(a0) * r, y0, std::sin(a0) * r }, p1{ std::cos(a1) * r, y0, std::sin(a1) * r }, q0{ p0.x, y1, p0.z }, q1{ p1.x, y1, p1.z };
            MeshVert v[4]; V3 c[4] = { p0, p1, q1, q0 }; V3 n{ std::cos((a0 + a1) / 2), 0, std::sin((a0 + a1) / 2) };
            for (int i = 0; i < 4; i++) v[i] = { { (float)c[i].x, (float)c[i].y, (float)c[i].z }, { 0.5f, 0.5f }, { (float)n.x, 0, (float)n.z } };
            float rf[3] = { (float)n.x, 0, (float)n.z }; B.tri(v[0], v[1], v[2], img, rf); B.tri(v[0], v[2], v[3], img, rf);
            float up[3] = { 0, 1, 0 }, dn[3] = { 0, -1, 0 };
            MeshVert t0{ { 0, (float)y1, 0 }, { 0.5f, 0.5f }, { 0, 1, 0 } }, t1 = v[3], t2 = v[2]; t1.n[0] = t1.n[2] = 0; t1.n[1] = 1; t2.n[0] = t2.n[2] = 0; t2.n[1] = 1; B.tri(t0, t1, t2, img, up);
            MeshVert b0{ { 0, (float)y0, 0 }, { 0.5f, 0.5f }, { 0, -1, 0 } }, b1 = v[0], b2 = v[1]; b1.n[0] = b1.n[2] = 0; b1.n[1] = -1; b2.n[0] = b2.n[2] = 0; b2.n[1] = -1; B.tri(b0, b1, b2, img, dn);
        }
    };
    auto diamond = [&](double r, double y0, double ym, double y1, int img) {
        V3 top{ 0, y1, 0 }, bot{ 0, y0, 0 };
        for (int k = 0; k < 4; k++) { double a0 = k * 1.5707963, a1 = (k + 1) * 1.5707963; V3 p0{ std::cos(a0) * r, ym, std::sin(a0) * r }, p1{ std::cos(a1) * r, ym, std::sin(a1) * r };
            float o1[3] = { (float)((p0.x + p1.x) / 2), 0.4f, (float)((p0.z + p1.z) / 2) }, o2[3] = { o1[0], -0.4f, o1[2] };
            MeshVert a{ { (float)top.x, (float)top.y, (float)top.z }, { 0.5f, 0.5f }, { 0, 0, 0 } }, b{ { (float)p0.x, (float)p0.y, (float)p0.z }, { 0.5f, 0.5f }, { 0, 0, 0 } }, c{ { (float)p1.x, (float)p1.y, (float)p1.z }, { 0.5f, 0.5f }, { 0, 0, 0 } }, d{ { (float)bot.x, (float)bot.y, (float)bot.z }, { 0.5f, 0.5f }, { 0, 0, 0 } };
            B.tri(a, b, c, img, o1); B.tri(d, b, c, img, o2); }
    };
    auto slab = [&](V3 lo, V3 hi, int img) {   // a box, each face its own normal
        const int f[6][4] = { { 0, 2, 6, 4 }, { 1, 5, 7, 3 }, { 0, 4, 5, 1 }, { 2, 3, 7, 6 }, { 0, 1, 3, 2 }, { 4, 6, 7, 5 } };
        const float nn[6][3] = { { -1, 0, 0 }, { 1, 0, 0 }, { 0, -1, 0 }, { 0, 1, 0 }, { 0, 0, -1 }, { 0, 0, 1 } };
        for (int k = 0; k < 6; k++) {
            MeshVert v[4];
            for (int i = 0; i < 4; i++) { int c = f[k][i]; v[i] = { { (float)((c & 1) ? hi.x : lo.x), (float)((c & 2) ? hi.y : lo.y), (float)((c & 4) ? hi.z : lo.z) }, { 0.5f, 0.5f }, { nn[k][0], nn[k][1], nn[k][2] } }; }
            float rf[3] = { nn[k][0], nn[k][1], nn[k][2] }; B.tri(v[0], v[1], v[2], img, rf); B.tri(v[0], v[2], v[3], img, rf);
        }
    };
    size_t moves = (size_t)-1; V3 turnAt{ 0, 0, 0 }; std::vector<std::pair<float, float>> keys;   // a part that moves: its corners from here on, what it turns about (its x), when and how far (its "open")
    if (name == "@chest") {   // a chest, 0.9 wide, its front to +Z: its lid's front edge where the hero's hands take it
        int w = colour(0x5A3E26), d = colour(0x3E2A19), i = colour(0x55585E), l = colour(0x8E9197), k = colour(0x120C08);
        slab({ -0.45, 0.0, -0.36 }, { 0.45, 0.06, 0.36 }, d);
        slab({ -0.45, 0.06, 0.31 }, { 0.45, 0.38, 0.36 }, w); slab({ -0.45, 0.06, -0.36 }, { 0.45, 0.38, -0.31 }, w);
        slab({ -0.45, 0.06, -0.31 }, { -0.40, 0.38, 0.31 }, w); slab({ 0.40, 0.06, -0.31 }, { 0.45, 0.38, 0.31 }, w);
        slab({ -0.40, 0.06, -0.31 }, { 0.40, 0.075, 0.31 }, k);
        for (double x : { -0.33, 0.27 }) slab({ x, 0.0, 0.36 }, { x + 0.06, 0.38, 0.375 }, i);
        moves = B.v.size(); turnAt = { 0, 0.38, -0.36 }; keys = { { 0.f, 0.f }, { 0.12f, 8.f }, { 0.46f, 52.f }, { 0.8f, 100.f }, { 0.95f, 104.f } };
        slab({ -0.45, 0.38, -0.36 }, { 0.45, 0.46, 0.36 }, w); slab({ -0.45, 0.46, -0.29 }, { 0.45, 0.54, 0.29 }, w); slab({ -0.45, 0.54, -0.18 }, { 0.45, 0.58, 0.18 }, d);
        for (double x : { -0.33, 0.27 }) { slab({ x, 0.38, 0.36 }, { x + 0.06, 0.47, 0.375 }, i); slab({ x, 0.54, -0.3 }, { x + 0.06, 0.595, 0.3 }, i); }
        slab({ -0.07, 0.30, 0.36 }, { 0.07, 0.45, 0.39 }, l);
    }
    else if (name == "@lever") {   // a lever, its front to +Z: the handle leans toward whoever stands there, and comes down to them
        int s = colour(0x54565A), d = colour(0x3A3C40), i = colour(0x74777D), g = colour(0x4A3322);
        slab({ -0.2, 0.0, -0.2 }, { 0.2, 0.1, 0.2 }, d); slab({ -0.11, 0.1, -0.11 }, { 0.11, 0.8, 0.11 }, s); slab({ -0.14, 0.8, -0.14 }, { 0.14, 0.94, 0.14 }, d);
        moves = B.v.size(); turnAt = { 0, 0.868, 0 }; keys = { { 0.f, 0.f }, { 0.08f, 8.f }, { 0.3f, 66.f }, { 0.375f, 72.f } };
        slab({ -0.025, 0.86, -0.025 }, { 0.025, 1.2, 0.025 }, i); slab({ -0.04, 1.16, -0.04 }, { 0.04, 1.36, 0.04 }, g); slab({ -0.045, 1.36, -0.045 }, { 0.045, 1.4, 0.045 }, i);
        const double a = 29 * 3.14159265358979 / 180, c = std::cos(a), sn = std::sin(a);   // (it leans from the start)
        for (size_t q = moves; q < B.v.size(); q++) { float* p = B.v[q].p; float* n = B.v[q].n; double y = p[1] - turnAt.y, z = p[2]; p[1] = (float)(turnAt.y + y * c - z * sn); p[2] = (float)(y * sn + z * c);
            double ny = n[1], nz = n[2]; n[1] = (float)(ny * c - nz * sn); n[2] = (float)(ny * sn + nz * c); }
    }
    else if (name == "@sign") {   // a wooden sign on a post, its front to +Z
        int w = colour(0x6B4A2C), d = colour(0x4A321D), i = colour(0x55585E);
        slab({ -0.06, 0.0, -0.06 }, { 0.06, 1.28, 0.06 }, d); slab({ -0.52, 0.72, 0.06 }, { 0.52, 0.94, 0.12 }, w); slab({ -0.55, 0.95, 0.06 }, { 0.49, 1.17, 0.12 }, w); slab({ -0.55, 0.94, 0.07 }, { 0.52, 0.95, 0.11 }, d);
        for (double x : { -0.02, -0.02 }) for (double y : { 0.8, 1.03 }) slab({ x, y, 0.12 }, { x + 0.04, y + 0.04, 0.135 }, i);
    }
    else if (name == "@button") {   // a button on a stone post: it goes down under his hand (turned a hair about a far axle: straight, to the eye)
        int s = colour(0x54565A), d = colour(0x3A3C40), g = colour(0xB08A3E);
        slab({ -0.22, 0.0, -0.22 }, { 0.22, 0.1, 0.22 }, d); slab({ -0.13, 0.1, -0.13 }, { 0.13, 0.8, 0.13 }, s); slab({ -0.2, 0.8, -0.2 }, { 0.2, 0.9, 0.2 }, d);
        moves = B.v.size(); turnAt = { 0, 0.9, -50 }; keys = { { 0.f, 0.f }, { 0.12f, 0.069f } }; prism(12, 0.13, 0.82, 0.97, g);
    }
    else if (name == "@button-wall") {   // a button on a wall, its back at the wall, its front to +Z
        int d = colour(0x3A3C40), s = colour(0x54565A), g = colour(0xB08A3E);
        slab({ -0.22, 0.0, 0.0 }, { 0.22, 0.44, 0.05 }, d); slab({ -0.18, 0.04, 0.05 }, { 0.18, 0.4, 0.08 }, s);
        moves = B.v.size(); turnAt = { 0, 50, 0 }; keys = { { 0.f, 0.f }, { 0.12f, 0.069f } }; slab({ -0.11, 0.11, 0.03 }, { 0.11, 0.33, 0.15 }, g);
    }
    else if (name == "@plate") {   // a floor plate, a block and a bit wide
        int d = colour(0x3A3C40), s = colour(0x74777D);
        slab({ -0.6, 0.0, -0.6 }, { 0.6, 0.03, 0.6 }, d);
        moves = B.v.size(); turnAt = { 0, 0.05, -50 }; keys = { { 0.f, 0.f }, { 0.15f, 0.06f } }; slab({ -0.52, 0.02, -0.52 }, { 0.52, 0.09, 0.52 }, s);
    }
    else if (name == "@beacon") {   // a beacon: three steps, a pillar, an iron bowl for its fire (2 blocks to the rim)
        int s = colour(0x5C5E62), d = colour(0x44464A), i = colour(0x2E2F33), l = colour(0x6E7076), c = colour(0x17120F);
        slab({ -0.75, 0.0, -0.75 }, { 0.75, 0.15, 0.75 }, d); slab({ -0.58, 0.15, -0.58 }, { 0.58, 0.32, 0.58 }, s); slab({ -0.42, 0.32, -0.42 }, { 0.42, 0.46, 0.42 }, d);
        slab({ -0.26, 0.46, -0.26 }, { 0.26, 1.45, 0.26 }, s); slab({ -0.34, 1.45, -0.34 }, { 0.34, 1.56, 0.34 }, l); slab({ -0.5, 1.56, -0.5 }, { 0.5, 1.68, 0.5 }, i);
        slab({ -0.6, 1.68, 0.5 }, { 0.6, 2.0, 0.6 }, i); slab({ -0.6, 1.68, -0.6 }, { 0.6, 2.0, -0.5 }, i); slab({ -0.6, 1.68, -0.5 }, { -0.5, 2.0, 0.5 }, i); slab({ 0.5, 1.68, -0.5 }, { 0.6, 2.0, 0.5 }, i);
        slab({ -0.5, 1.68, -0.5 }, { 0.5, 1.86, 0.5 }, c);
    }
    else if (name == "@visor-strut") {   // a helmet strut for the HUD (not in the object list)
        int d = colour(0x3A4352), m = colour(0x5A6578), c = colour(0x6CF0FF);
        slab({ -0.12, 0, -0.08 }, { 0.12, 0.08, 0.08 }, m);
        slab({ -0.06, 0.08, -0.05 }, { 0.06, 0.55, 0.05 }, d);
        slab({ -0.04, 0.55, -0.04 }, { 0.04, 0.8, 0.04 }, m);
        slab({ 0.06, 0.1, -0.02 }, { 0.075, 0.5, 0.02 }, c);
    }
    else if (name == "@morph-ball") {   // the morph ball (not in the object list): 1 block across, its middle at 0.5
        int shell = colour(0xD8722E), dark = colour(0x5A3018), glow = colour(0xFFE070);
        const int LON = 16, LAT = 10;
        auto P = [&](int i, int j) { double th = 3.14159265358979 * j / LAT, ph = 6.28318530717959 * i / LON; return V3{ std::sin(th) * std::cos(ph) * 0.5, 0.5 + std::cos(th) * 0.5, std::sin(th) * std::sin(ph) * 0.5 }; };
        for (int j = 0; j < LAT; j++) for (int i = 0; i < LON; i++) {
            V3 a = P(i, j), b = P(i + 1, j), c = P(i + 1, j + 1), d = P(i, j + 1);
            int img = (j == LAT / 2 - 1 || j == LAT / 2) ? (i % 4 == 0 ? glow : dark) : (i % 4 == 0 && (j == 2 || j == LAT - 3)) ? glow : shell;
            auto mv = [&](V3 p) { V3 n{ p.x, p.y - 0.5, p.z }; return MeshVert{ { (float)p.x, (float)p.y, (float)p.z }, { 0.5f, 0.5f }, { (float)(n.x * 2), (float)(n.y * 2), (float)(n.z * 2) } }; };
            V3 mid{ (a.x + c.x) * 0.5, (a.y + c.y) * 0.5 - 0.5, (a.z + c.z) * 0.5 }; float rf[3] = { (float)mid.x, (float)mid.y, (float)mid.z };
            if (j > 0) B.tri(mv(a), mv(b), mv(c), img, rf);
            if (j < LAT - 1) B.tri(mv(a), mv(c), mv(d), img, rf);
        }
    }
    else if (name == "@missile") {   // a missile (weapons; not in the object list): it flies toward +Z, 1 block long
        int body = colour(0xC8CCD4), tip = colour(0xFF7A30), fin = colour(0x505866), band = colour(0x6CF0FF);
        auto tube = [&](int sides, double r0, double r1, double z0, double z1, int img) {   // round along Z, r0 at z0 .. r1 at z1 (0: a point)
            const double cy = 0.15;
            for (int k = 0; k < sides; k++) {
                double a0 = k * 6.2831853 / sides, a1 = (k + 1) * 6.2831853 / sides, slope = (r0 - r1) / std::max(1e-6, z1 - z0);
                auto vert = [&](double a, double r, double z) { double nl = std::sqrt(1 + slope * slope);
                    return MeshVert{ { (float)(std::cos(a) * r), (float)(cy + std::sin(a) * r), (float)z }, { 0.5f, 0.5f }, { (float)(std::cos(a) / nl), (float)(std::sin(a) / nl), (float)(slope / nl) } }; };
                MeshVert p0 = vert(a0, r0, z0), p1 = vert(a1, r0, z0), q1 = vert(a1, r1, z1), q0 = vert(a0, r1, z1);
                double am = (a0 + a1) / 2; float rf[3] = { (float)std::cos(am), (float)std::sin(am), (float)slope };
                B.tri(p0, q1, p1, img, rf); if (r1 > 1e-6) B.tri(p0, q0, q1, img, rf);
            }
        };
        tube(10, 0.09, 0.09, 0.08, 0.72, body);
        tube(10, 0.095, 0.095, 0.5, 0.56, band);
        tube(10, 0.09, 0.0, 0.72, 1.0, tip);
        tube(10, 0.06, 0.09, 0.0, 0.08, fin);
        { MeshVert c{ { 0, 0.15f, 0 }, { 0.5f, 0.5f }, { 0, 0, -1 } }; float rf[3] = { 0, 0, -1 };   // the back: closed
          for (int k = 0; k < 10; k++) { double a0 = k * 0.62831853, a1 = (k + 1) * 0.62831853;
            MeshVert x{ { (float)(std::cos(a0) * 0.06), (float)(0.15 + std::sin(a0) * 0.06), 0 }, { 0.5f, 0.5f }, { 0, 0, -1 } }, y = x; y.p[0] = (float)(std::cos(a1) * 0.06); y.p[1] = (float)(0.15 + std::sin(a1) * 0.06); B.tri(c, y, x, fin, rf); } }
        slab({ -0.15, 0.14, 0.04 }, { 0.15, 0.16, 0.24 }, fin);   // fins: a cross at the back
        slab({ -0.01, 0.0, 0.04 }, { 0.01, 0.3, 0.24 }, fin);
    }
    else if (name == "@arm-cannon") {   // a simple arm cannon (weapons; not in the object list): its barrel points to +Z
        int b = colour(0xC0602A), g = colour(0x8A8F9A), d = colour(0x4A5262), c = colour(0x6CF0FF);
        slab({ -0.15, -0.15, 0 }, { 0.15, 0.15, 0.5 }, b);
        slab({ -0.08, -0.08, 0.5 }, { 0.08, 0.08, 0.9 }, g);
        slab({ -0.1, -0.1, 0.6 }, { 0.1, 0.1, 0.65 }, d);
        slab({ -0.1, -0.1, 0.78 }, { 0.1, 0.1, 0.82 }, d);
        slab({ -0.03, 0.15, 0.1 }, { 0.03, 0.17, 0.42 }, c);
    }
    else if (name == "@health") { int r = colour(0xFF4A5A), w = colour(0xFFFFFF); diamond(0.28, 0.1, 0.4, 0.7, r); prism(8, 0.12, 0.36, 0.44, w); }
    else if (name == "@key") { int y = colour(0xFFD23A); prism(6, 0.16, 0.1, 0.2, y); prism(4, 0.05, 0.2, 0.75, y, 0.785); prism(4, 0.09, 0.62, 0.7, y, 0.785); }
    else if (name == "@gem") { int c = colour(0x3AE0FF); diamond(0.25, 0.1, 0.45, 0.75, c); }
    else if (name == "@checkpoint") { int b = colour(0x8FA8C0), g = colour(0x6CF0FF); prism(6, 0.8, 0, 0.12, b); prism(6, 0.55, 0.12, 0.16, g); }
    else if (name == "@teleporter") { int d = colour(0x4A4060), v = colour(0xC070FF), w = colour(0xF0E0FF); prism(8, 1.0, 0, 0.18, d); prism(8, 0.78, 0.18, 0.22, v); prism(8, 0.35, 0.22, 0.25, w); }
    else if (name == "@loadzone") { int g = colour(0x050507); prism(4, 0.7071, 0, 1, g, 0.785398); }
    else if (name == "@zone") { int g = colour(0xFF9A3A); prism(4, 0.7071, 0, 1, g, 0.785398); }
    else if (name == "@grapple-point") { int c = colour(0x7FE8FF), d = colour(0x3A4250); prism(8, 0.22, 0.38, 0.62, d); prism(8, 0.34, 0.45, 0.55, c); diamond(0.12, 0.5, 0.38, 0.62, c); }   // a grapple point: a dark hub with a glowing ring
    else if (name == "@ambient") { int c = colour(0x9AB8FF), d = colour(0x404048); prism(8, 0.1, 0, 0.12, d); diamond(0.24, 0.14, 0.38, 0.62, c); prism(8, 0.3, 0.37, 0.39, c); }   // an ambient light (editor only): a soft blue gem with a ring
    else if (name == "@light") { int y = colour(0xFFF0B0), d = colour(0x404048); prism(8, 0.08, 0, 0.15, d); diamond(0.16, 0.12, 0.3, 0.48, y); }   // a little bulb (seen in the editor only)
    else if (name == "@map-camera") {   // a map reveal camera (seen in the editor only): a little box with a lens on +Z
        int d = colour(0x3A4352), g = colour(0x6CF0FF);
        slab({ -0.15, 0.3, -0.2 }, { 0.15, 0.55, 0.15 }, d);
        slab({ -0.08, 0.36, 0.15 }, { 0.08, 0.5, 0.3 }, g);
        prism(6, 0.04, 0, 0.3, d);
    }
    else if (name == "@map-station") {   // a map station terminal: a pedestal with a glowing hologram globe
        int b = colour(0x4A5262), m = colour(0x7A8598), g = colour(0x5CFF9A), w = colour(0xD8FFE8);
        prism(8, 0.55, 0, 0.12, b);
        prism(6, 0.16, 0.12, 0.9, m);
        prism(8, 0.4, 0.9, 1.0, b);
        prism(8, 0.32, 1.0, 1.03, g);
        diamond(0.22, 1.1, 1.35, 1.6, g);
        diamond(0.08, 1.28, 1.35, 1.42, w);
    }
    else if (name == "@save-station") {   // a save station: a round pad with a glowing ring, four posts and a ring of light above
        int b = colour(0x4A5262), m = colour(0x7A8598), g = colour(0xFFC85A), w = colour(0xFFF4D8);
        prism(16, 1.1, 0, 0.14, b);
        prism(16, 0.95, 0.14, 0.17, g);
        prism(16, 0.7, 0.17, 0.2, m);
        for (int k = 0; k < 4; k++) { double a = k * 1.5707963 + 0.785398, x = std::cos(a) * 0.95, z = std::sin(a) * 0.95; slab({ x - 0.07, 0.14, z - 0.07 }, { x + 0.07, 2.3, z + 0.07 }, m); }
        prism(16, 1.02, 2.3, 2.38, b);
        prism(16, 0.92, 2.38, 2.42, g);
        diamond(0.12, 0.9, 1.05, 1.2, w);
    }
    else if (name == "@enemy-crawler") {   // a spiky shell that crawls over blocks (faces +Z)
        int b = colour(0x9A5420), d = colour(0xE0A040), sp = colour(0xFFE6B0), e = colour(0xFF3020);
        prism(10, 0.42, 0.0, 0.2, b);
        diamond(0.32, 0.1, 0.22, 0.5, d);
        for (int k = 0; k < 6; k++) { double a = k * 1.0471976 + 0.5, x = std::cos(a) * 0.3, z = std::sin(a) * 0.3; slab({ x - 0.035, 0.15, z - 0.035 }, { x + 0.035, 0.42, z + 0.035 }, sp); }
        slab({ -0.14, 0.08, 0.36 }, { 0.14, 0.16, 0.45 }, e);
    }
    else if (name == "@enemy-hopper") {   // a squat frog-like hopper
        int g = colour(0x3E8A30), l = colour(0x6CC050), y = colour(0xFFE040), k = colour(0x203018);
        slab({ -0.34, 0.12, -0.34 }, { 0.34, 0.52, 0.26 }, g);
        slab({ -0.28, 0.3, 0.2 }, { 0.28, 0.66, 0.48 }, l);
        slab({ -0.24, 0.6, 0.3 }, { -0.1, 0.72, 0.44 }, y); slab({ 0.1, 0.6, 0.3 }, { 0.24, 0.72, 0.44 }, y);
        slab({ -0.2, 0.64, 0.42 }, { -0.14, 0.7, 0.45 }, k); slab({ 0.14, 0.64, 0.42 }, { 0.2, 0.7, 0.45 }, k);
        slab({ -0.46, 0, -0.36 }, { -0.3, 0.28, 0.06 }, g); slab({ 0.3, 0, -0.36 }, { 0.46, 0.28, 0.06 }, g);
        slab({ -0.3, 0, 0.16 }, { -0.18, 0.16, 0.36 }, l); slab({ 0.18, 0, 0.16 }, { 0.3, 0.16, 0.36 }, l);
    }
    else if (name == "@enemy-flyer") {   // a beetle with clear wings
        int b = colour(0x2E58A8), w = colour(0xA8E0FF), e = colour(0xFF4030);
        diamond(0.26, 0.05, 0.32, 0.62, b);
        slab({ -0.78, 0.36, -0.18 }, { -0.22, 0.4, 0.16 }, w); slab({ 0.22, 0.36, -0.18 }, { 0.78, 0.4, 0.16 }, w);
        slab({ -0.12, 0.3, 0.2 }, { 0.12, 0.4, 0.28 }, e);
    }
    else if (name == "@enemy-walker") {   // an armoured trooper with an arm cannon
        int a = colour(0x7A2E2E), d = colour(0x4A1818), v = colour(0xFF5020), m = colour(0x3C3C46), l = colour(0x5A2424);
        slab({ -0.24, 0, -0.1 }, { -0.07, 0.52, 0.1 }, l); slab({ 0.07, 0, -0.1 }, { 0.24, 0.52, 0.1 }, l);
        slab({ -0.3, 0.52, -0.17 }, { 0.3, 1.05, 0.17 }, a);
        slab({ -0.16, 1.05, -0.14 }, { 0.16, 1.32, 0.15 }, d);
        slab({ -0.12, 1.13, 0.14 }, { 0.12, 1.21, 0.19 }, v);
        slab({ 0.3, 0.74, -0.06 }, { 0.42, 0.86, 0.46 }, m); slab({ 0.32, 0.76, 0.44 }, { 0.4, 0.84, 0.48 }, v);
        slab({ -0.41, 0.58, -0.06 }, { -0.3, 1.0, 0.06 }, a);
    }
    else if (name == "@enemy-skree") {   // hangs from the ceiling: wings on top, a drill point below
        int w = colour(0x6A2EA8), b = colour(0xA868E8), e = colour(0xFFD040);
        slab({ -0.5, 0.74, -0.08 }, { 0.5, 0.8, 0.08 }, w); slab({ -0.08, 0.74, -0.42 }, { 0.08, 0.8, 0.42 }, w);
        diamond(0.24, 0.0, 0.55, 0.8, b);
        slab({ -0.1, 0.5, 0.17 }, { 0.1, 0.58, 0.22 }, e);
    }
    else if (name == "@enemy-turret") {   // a gun on a round base (the gun points +Z)
        int b = colour(0x4E5666), d = colour(0x6E7686), g = colour(0x2A2A32), e = colour(0xFF3040);
        prism(8, 0.45, 0, 0.22, b);
        prism(8, 0.3, 0.22, 0.58, d);
        slab({ -0.07, 0.36, 0 }, { 0.07, 0.5, 0.62 }, g); slab({ -0.09, 0.34, 0.6 }, { 0.09, 0.52, 0.64 }, e);
    }
    else if (name == "@emitter") { int o = colour(0xFF8040), d = colour(0x404048); prism(6, 0.22, 0, 0.08, d); prism(6, 0.08, 0.08, 0.3, o); }
    else return false;
    B.finish(m); m.name = name; m.source = "built in"; m.unitScale = 1;
    m.parts.clear(); m.vpart.clear(); m.clips.clear();
    if (moves != (size_t)-1) {
        MeshPart p{}; p.name = "moving"; for (int k = 0; k < 4; k++) p.parent[k * 5] = 1; for (int k = 0; k < 3; k++) p.s[k] = 1; p.pivot[0] = turnAt.x; p.pivot[1] = turnAt.y; p.pivot[2] = turnAt.z; m.parts.push_back(p);
        m.vpart.assign(m.raw.size(), 0xFFFF); for (size_t q = moves; q < m.raw.size(); q++) m.vpart[q] = 0;
        AnimClip c; c.name = "open"; c.length = keys.back().first; AnimTrack t; t.part = 0; t.prop = 1; t.axis = 0; const float sgn = name == "@chest" ? -1.f : 1.f;
        for (auto& k : keys) { t.time.push_back(k.first); t.value.push_back(k.second * sgn); } c.tracks.push_back(t); m.clips.push_back(c);
    }
    m.update();
    return true;
}

// ------------------------------------------------------------------ example models
static std::vector<uint8_t> picture(int w, int h, const std::function<void(int, int, uint8_t*)>& f) {
    std::vector<uint8_t> px((size_t)w * h * 4); for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) f(x, y, &px[((size_t)y * w + x) * 4]); return px;
}
std::vector<std::string> writeDemoModels(const std::string& dir) {
    std::error_code ec; fs::create_directories(fs::u8path(dir), ec);
    std::vector<std::string> files;
    {   // Blockbench lamp post: a base, a pole, a tilted arm and a glowing head; top half of the picture metal, bottom half warm light
        auto px = picture(16, 16, [](int x, int y, uint8_t* p) {
            if (y < 8) { int v = 70 + ((x * 7 + y * 13) % 5) * 6 + (x == 0 || x == 15 ? -20 : 0); p[0] = (uint8_t)v; p[1] = (uint8_t)(v + 4); p[2] = (uint8_t)(v + 10); }
            else { p[0] = 255; p[1] = (uint8_t)(200 + (x % 3) * 10); p[2] = (uint8_t)(110 + (y % 2) * 30); }
            p[3] = 255; });
        std::string src = "data:image/png;base64," + base64Encode(pngBytes(16, 16, px));
        auto cube = [](const char* name, double f0, double f1, double f2, double t0, double t1, double t2, const char* rot, const char* uv) {
            std::string faces;
            for (const char* s : { "north", "south", "east", "west", "up", "down" }) faces += std::string(faces.empty() ? "" : ",") + "\"" + s + "\":{\"uv\":" + uv + ",\"texture\":0}";
            char b[1024]; snprintf(b, sizeof b, "{\"name\":\"%s\",\"from\":[%g,%g,%g],\"to\":[%g,%g,%g],\"origin\":[8,27,8],\"rotation\":%s,\"faces\":{%s}}", name, f0, f1, f2, t0, t1, t2, rot, faces.c_str());
            return std::string(b);
        };
        std::string els = cube("base", 4, 0, 4, 12, 2, 12, "[0,0,0]", "[0,0,16,8]") + "," + cube("pole", 7, 2, 7, 9, 30, 9, "[0,0,0]", "[0,0,2,8]") + ","
                        + cube("arm", 8, 26, 7, 18, 28, 9, "[0,0,-15]", "[0,0,16,2]") + "," + cube("head", 14, 20, 5, 20, 25, 11, "[0,0,-15]", "[0,8,16,16]");
        std::string j = "{\"meta\":{\"format_version\":\"4.5\",\"model_format\":\"free\"},\"name\":\"Lamp post\",\"resolution\":{\"width\":16,\"height\":16},\"elements\":[" + els
                      + "],\"textures\":[{\"name\":\"lamp\",\"source\":\"" + src + "\"}]}";
        std::string p = dir + "/Lamp post.bbmodel"; std::ofstream(fs::u8path(p)) << j; files.push_back(p);
    }
    {   // .obj rock: a lumpy ball (an icosahedron split once), grey speckled picture
        double t = (1 + std::sqrt(5.0)) / 2;
        std::vector<V3> v = { { -1, t, 0 }, { 1, t, 0 }, { -1, -t, 0 }, { 1, -t, 0 }, { 0, -1, t }, { 0, 1, t }, { 0, -1, -t }, { 0, 1, -t }, { t, 0, -1 }, { t, 0, 1 }, { -t, 0, -1 }, { -t, 0, 1 } };
        std::vector<std::array<int, 3>> f = { { 0, 11, 5 }, { 0, 5, 1 }, { 0, 1, 7 }, { 0, 7, 10 }, { 0, 10, 11 }, { 1, 5, 9 }, { 5, 11, 4 }, { 11, 10, 2 }, { 10, 7, 6 }, { 7, 1, 8 },
                                              { 3, 9, 4 }, { 3, 4, 2 }, { 3, 2, 6 }, { 3, 6, 8 }, { 3, 8, 9 }, { 4, 9, 5 }, { 2, 4, 11 }, { 6, 2, 10 }, { 8, 6, 7 }, { 9, 8, 1 } };
        std::map<std::pair<int, int>, int> mid; std::vector<std::array<int, 3>> f2;
        auto midp = [&](int a, int b) { auto k = std::minmax(a, b); auto it = mid.find(k); if (it != mid.end()) return it->second; v.push_back((v[a] + v[b]) * 0.5); return mid[k] = (int)v.size() - 1; };
        for (auto& tr : f) { int a = midp(tr[0], tr[1]), b = midp(tr[1], tr[2]), c = midp(tr[2], tr[0]); f2.push_back({ tr[0], a, c }); f2.push_back({ tr[1], b, a }); f2.push_back({ tr[2], c, b }); f2.push_back({ a, b, c }); }
        std::string o = "# rock\nmtllib rock.mtl\nusemtl rock\n";
        for (size_t i = 0; i < v.size(); i++) {
            double l = std::sqrt(v[i].x * v[i].x + v[i].y * v[i].y + v[i].z * v[i].z), r = 1.0 + 0.12 * std::sin(i * 2.3) * std::cos(i * 1.7);
            V3 p = v[i] * (r / l); p.y *= 0.7;
            char b[160]; snprintf(b, sizeof b, "v %.4f %.4f %.4f\nvt %.4f %.4f\n", p.x, p.y + 0.7, p.z, 0.5 + std::atan2(p.z, p.x) / 6.2832, 0.5 + p.y / 2); o += b;
        }
        for (auto& tr : f2) { char b[96]; snprintf(b, sizeof b, "f %d/%d %d/%d %d/%d\n", tr[0] + 1, tr[0] + 1, tr[1] + 1, tr[1] + 1, tr[2] + 1, tr[2] + 1); o += b; }
        std::ofstream(fs::u8path(dir + "/rock.obj")) << o;
        std::ofstream(fs::u8path(dir + "/rock.mtl")) << "newmtl rock\nKd 1 1 1\nmap_Kd rock.png\n";
        writePng(dir + "/rock.png", 32, 32, picture(32, 32, [](int x, int y, uint8_t* p) { int h = ((uint32_t)x * 73856093u ^ y * 19349663) & 255; int v = 95 + (h % 40) - ((x / 4 + y / 4) % 2) * 8; p[0] = (uint8_t)v; p[1] = (uint8_t)(v - 3); p[2] = (uint8_t)(v - 8); p[3] = 255; }));
        files.push_back(dir + "/rock.obj");
    }
    {   // glTF crystal: a tall double pyramid, flat sides, purple, turned 45 degrees by its node
        std::vector<V3> P = { { 0, 2, 0 }, { 0.5, 0.8, 0 }, { 0, 0.8, 0.5 }, { -0.5, 0.8, 0 }, { 0, 0.8, -0.5 }, { 0, 0, 0 } };
        int F[8][3] = { { 0, 2, 1 }, { 0, 3, 2 }, { 0, 4, 3 }, { 0, 1, 4 }, { 5, 1, 2 }, { 5, 2, 3 }, { 5, 3, 4 }, { 5, 4, 1 } };
        std::vector<float> pos, nor; std::vector<uint16_t> ind;
        for (auto& f : F) {
            V3 a = P[f[0]], b = P[f[1]], c = P[f[2]], e1 = b - a, e2 = c - a;
            V3 n{ e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x }; double l = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z); n = n * (1 / l);
            for (V3 p : { a, b, c }) { pos.insert(pos.end(), { (float)p.x, (float)p.y, (float)p.z }); nor.insert(nor.end(), { (float)n.x, (float)n.y, (float)n.z }); ind.push_back((uint16_t)ind.size()); }
        }
        std::vector<uint8_t> buf(pos.size() * 4 + nor.size() * 4 + ind.size() * 2);
        std::memcpy(buf.data(), pos.data(), pos.size() * 4); std::memcpy(buf.data() + pos.size() * 4, nor.data(), nor.size() * 4); std::memcpy(buf.data() + pos.size() * 8, ind.data(), ind.size() * 2);
        size_t pb = pos.size() * 4, ib = ind.size() * 2; size_t n = ind.size();
        char j[4096];
        snprintf(j, sizeof j,
            "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0,\"rotation\":[0,0.3826834,0,0.9238795],\"scale\":[1,1.25,1]}],"
            "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":1},\"indices\":2,\"material\":0}]}],"
            "\"materials\":[{\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.62,0.32,0.95,1]}}],"
            "\"buffers\":[{\"byteLength\":%zu,\"uri\":\"data:application/octet-stream;base64,%s\"}],"
            "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":%zu},{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu},{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu}],"
            "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":%zu,\"type\":\"VEC3\",\"min\":[-0.5,0,-0.5],\"max\":[0.5,2,0.5]},{\"bufferView\":1,\"componentType\":5126,\"count\":%zu,\"type\":\"VEC3\"},{\"bufferView\":2,\"componentType\":5123,\"count\":%zu,\"type\":\"SCALAR\"}]}",
            buf.size(), base64Encode(buf).c_str(), pb, pb, pb, pb * 2, ib, n, n, n);
        std::ofstream(fs::u8path(dir + "/crystal.gltf")) << j; files.push_back(dir + "/crystal.gltf");
    }
    return files;
}

} // namespace mc
