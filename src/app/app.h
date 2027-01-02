// app.h : the engine's App - its data, its types, what it can do (the doing is in the app_*.cpp files, by topic)
#pragma once
// PRIMEngine, Windows + Direct3D 11. The world, mesher and player live in src/world and src/game (no Windows code there);
// App is the window, the renderer, the editor and the menus. main.cpp: the window's start (WinMain) and messages.
#include "../world/mesher.h"
#include "../world/lod.h"
#include "../core/framesplit.h"
#include "../game/codex.h"
#include "../game/game.h"
#include "../world/library.h"
#include "../world/shapes.h"
#include "../game/demo.h"
#include "../game/project.h"
#include "../game/brush.h"
#include "../game/objects.h"
#include "../game/items.h"
#include "../game/savegame.h"
#include "../game/armor.h"
#include "../game/keeperlook.h"
#include "../game/difficulty.h"
#include "../game/lumenlight.h"
#include "../game/cape.h"
#include "../game/quests.h"
#include "../game/worldmap.h"
#include "../game/mapnotes.h"
#include "../game/npcs.h"
#include "../game/npcmove.h"
#include "../game/swallowed.h"
#include "../game/talk.h"
#include "../game/focus.h"
#include "../game/cutscene.h"
#include "../game/hiplantern.h"
#include "../game/heropicture.h"
#include "../game/interact.h"
#include "../game/loadzone.h"
#include "../game/contraption.h"
#include "../game/enemy.h"
#include "../game/deathfin.h"
#include "../game/enemypack.h"
#include "../game/shifter.h"
#include "../game/twin.h"
#include "../game/modelbrick.h"
#include "../game/spells.h"
#include "../game/skills.h"
#include "../game/skillweb.h"
#include "../game/archery.h"
#include "uikit.h"
#include "../game/meshmodel.h"
#include "../game/mech.h"
#include "../game/mechfoe.h"
#include "../game/cockpit.h"
#include "../game/hangar.h"
#include "../game/platform.h"
#include "../game/particles.h"
#include "../game/events.h"
#include "../game/materials.h"
#include "../game/anim.h"
#include "../game/folders.h"
#include "../game/replay.h"
#include "../game/heroanim.h"
#include "../game/ledge.h"
#include "../game/climb.h"
#include "../game/bodyshape.h"
#include "../game/combat.h"
#include "../game/titlescreen.h"
#include "../game/optionsmenu.h"
#include "../game/hud.h"
#include "../game/nineslice.h"
#include "../game/options.h"
#include "../game/cull.h"
#include "../game/assets.h"
#include "../game/looks.h"
#include "../game/cook.h"
#include "../game/ambient.h"
#include <deque>
#include "../game/surfaces.h"
#include "../game/clipsounds.h"
#include "../game/stairs.h"
#include "../game/headlook.h"
#include "../game/packs.h"
#include "../game/roomsound.h"
#include "../game/buildmodes.h"
#include "../game/physics.h"
#include "../game/flicker.h"
#include "../game/forest.h"
#ifndef PRIM_BUILD
#define PRIM_BUILD "local"
#endif
#include "../game/cable.h"
#include "../game/shadowplan.h"
#include "../core/logfile.h"
#include "../core/vfs.h"
#include "../game/gamebuild.h"
#include "../game/glowanim.h"
#include <tuple>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <fstream>
#include <unordered_map>
#include <future>
#include <memory>
#include "media.h"
#include "../world/visibility.h"
#include "../game/musicloop.h"
#include "../game/sound.h"
#include "../game/breakable.h"
#include "../game/weather.h"
#include "../core/png.h"
#include "../core/noise.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#include <commdlg.h>
#include <shlobj.h>
#include <knownfolders.h>
#include <d3d11.h>
#include <dxgi1_5.h>
#include <xaudio2.h>
#include <d3dcompiler.h>
#include <DirectXMath.h>
#include <DirectXPackedVector.h>
#include <wrl/client.h>

#include "../../third_party/imgui/imgui.h"
#include "../../third_party/imgui/imgui_internal.h"   // dock layout builder, side bars
#include "../../third_party/imgui/imgui_stdlib.h"
#include "../../third_party/imgui/backends/imgui_impl_win32.h"
#include "../../third_party/imgui/backends/imgui_impl_dx11.h"
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

#include <algorithm>
#include <cmath>
#include <chrono>
#include <ctime>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <functional>
#include <cctype>
#include <cstdarg>
#include <cfloat>

using namespace DirectX;
using Microsoft::WRL::ComPtr;
namespace fs = std::filesystem;
using namespace mc;

void HangStart(); void HangBeat(); void HangAfter(int ms); void HangNote(const std::string& what); void HangKeen(); int HangShortStops();   // main.cpp: a freeze writes where it stands into hang.txt
inline void LogD(const std::string& s) { mc::logLine(mc::LogLevel::Debug, s); } inline void LogI(const std::string& s) { mc::logLine(mc::LogLevel::Info, s); } inline void LogW(const std::string& s) { mc::logLine(mc::LogLevel::Warn, s); } inline void LogE(const std::string& s) { mc::logLine(mc::LogLevel::Error, s); }   // the running log (logfile.h)
inline std::atomic<const char*> g_where{ "starting" }; inline std::atomic<unsigned> g_msgNow{ 0 };   // what the main loop is at (its step's name), the window message it is in: for the one who watches it (main.cpp)
inline std::string g_shotLog;   // screenshot mode: errors go to this file instead of a message box
inline void Log(const std::string& line) { LogI(line); if (g_shotLog.empty()) return; std::ofstream f(g_shotLog, std::ios::app); f << line << "\n"; }
[[noreturn]] inline void Fatal(const std::string& what, HRESULT hr = S_OK) {
    char b[160]; snprintf(b, sizeof b, "\n(HRESULT 0x%08X)", (unsigned)hr);
    LogE("FATAL: " + what + (hr ? b : "")); mc::logFlush();
    if (!g_shotLog.empty()) { Log("FATAL: " + what + (hr ? b : "")); mc::logFlush(); ExitProcess(3); }
    MessageBoxA(nullptr, (what + (hr ? b : "")).c_str(), "PRIMEngine", MB_ICONERROR | MB_OK); ExitProcess(1);
}
#define HR(x) do { HRESULT _hr = (x); if (FAILED(_hr)) Fatal("Direct3D call failed: " #x, _hr); } while (0)

std::string MemoryLine();   // app_drivertest.cpp
struct CardCache { std::string name; double mb = 0; };   // the graphics driver's file of ready made shaders for this program
CardCache FindCardCache(); void ClearCardCacheIfAsked(); void GiveBackMemory();
inline std::string ExeDir() { char p[MAX_PATH]; GetModuleFileNameA(nullptr, p, MAX_PATH); std::string s(p); return s.substr(0, s.find_last_of("\\/") + 1); }
inline std::string ReadShader(const char* file) {
    for (const char* rel : { "shaders\\", "..\\shaders\\", "..\\..\\shaders\\" }) {
        std::string s; if (vfsRead(ExeDir() + rel + file, s)) return s;   // (a built game: from its pak)
    }
    Fatal(std::string("Could not find shaders\\") + file + " next to the program.");
}
// ---- shaders: compiled once and kept on disk (%LOCALAPPDATA%\PRIMEngine\shadercache), so the next start skips the compiler;
// on a first start (or after the shaders changed) every entry point is compiled at the same time on all processor cores
inline std::mutex g_shaderMx; inline std::unordered_map<std::string, ComPtr<ID3DBlob>> g_shaderMem;
inline uint64_t ShaderHash(const std::string& src, const std::string& entry, const std::string& target) {
    uint64_t h = 1469598103934665603ull; auto mix = [&](const std::string& s) { for (unsigned char c : s) { h ^= c; h *= 1099511628211ull; } h ^= 0xFF; h *= 1099511628211ull; };
    mix(src); mix(entry); mix(target); mix("O3 v1"); return h;
}
inline std::string ShaderCacheDir() {
    static std::string dir = [] { char b[MAX_PATH] = {}; DWORD n = GetEnvironmentVariableA("LOCALAPPDATA", b, MAX_PATH);
        std::string d = n ? std::string(b) + "\\PRIMEngine" : std::string("."); CreateDirectoryA(d.c_str(), nullptr); d += "\\shadercache"; CreateDirectoryA(d.c_str(), nullptr); return d; }();
    return dir;
}
inline ComPtr<ID3DBlob> CompileRaw(const std::string& src, const std::string& entry, const std::string& target, std::string* error) {
    char name[32]; std::snprintf(name, sizeof name, "%016llx.cso", (unsigned long long)ShaderHash(src, entry, target));
    std::string path = ShaderCacheDir() + "\\" + name;
    { std::lock_guard<std::mutex> lk(g_shaderMx); auto it = g_shaderMem.find(path); if (it != g_shaderMem.end()) return it->second; }
    ComPtr<ID3DBlob> code;
    {   // on disk from an earlier start?
        std::ifstream f(path, std::ios::binary | std::ios::ate);
        if (f) { std::streamsize n = f.tellg(); if (n > 0 && SUCCEEDED(D3DCreateBlob((SIZE_T)n, &code))) { f.seekg(0); if (!f.read((char*)code->GetBufferPointer(), n)) code.Reset(); } }
    }
    if (!code) {
        ComPtr<ID3DBlob> err;
        HRESULT hr = D3DCompile(src.data(), src.size(), "block.hlsl", nullptr, nullptr, entry.c_str(), target.c_str(), D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &err);
        if (FAILED(hr)) { if (error) *error = err ? (const char*)err->GetBufferPointer() : "Shader compile failed"; return nullptr; }
        std::ofstream o(path, std::ios::binary); if (o) o.write((const char*)code->GetBufferPointer(), (std::streamsize)code->GetBufferSize());
    }
    std::lock_guard<std::mutex> lk(g_shaderMx); g_shaderMem[path] = code; return code;
}
inline void PrecompileShaders(const std::string& src) {   // every VS_ / PS_ / CS_ entry point in the file, all cores at once (what is cached already: just read)
    std::vector<std::pair<std::string, std::string>> work;
    for (size_t i = 0; i + 4 < src.size(); i++) {
        if (!(src.compare(i, 3, "VS_") == 0 || src.compare(i, 3, "PS_") == 0 || src.compare(i, 3, "CS_") == 0)) continue;
        if (i == 0 || src[i - 1] != ' ') continue;
        size_t ls = src.rfind('\n', i); ls = ls == std::string::npos ? 0 : ls + 1;
        if (src.compare(ls, 2, "//") == 0 || ls == i) continue;
        size_t e = i + 3; while (e < src.size() && (std::isalnum((unsigned char)src[e]) || src[e] == '_')) e++;
        if (e >= src.size() || src[e] != '(') continue;
        std::string name = src.substr(i, e - i), tgt = name[0] == 'V' ? "vs_5_0" : name[0] == 'P' ? "ps_5_0" : "cs_5_0";
        bool dup = false; for (auto& w : work) dup |= w.first == name; if (!dup) work.push_back({ name, tgt });
    }
    std::atomic<size_t> next{ 0 };
    unsigned n = std::max(1u, std::min(16u, std::thread::hardware_concurrency()));
    std::vector<std::thread> th;
    for (unsigned t = 0; t < n; t++) th.emplace_back([&] { for (size_t k; (k = next++) < work.size();) CompileRaw(src, work[k].first, work[k].second, nullptr); });
    for (auto& t : th) t.join();
}
inline ComPtr<ID3DBlob> Compile(const std::string& src, const char* entry, const char* target) {
    std::string error; ComPtr<ID3DBlob> code = CompileRaw(src, entry, target, &error);
    if (!code) Fatal(error.c_str(), E_FAIL);
    return code;
}

// must match cbuffer Frame in block.hlsl
struct alignas(16) FrameCB {
    XMFLOAT4X4 viewProj, shadowVP;
    float sunDir[4], sunColor[4], ambient[4], fogRange[4], skyTop[4], skyHorizon[4], sunGlow[4], camF[4], camR[4], camU[4], proj[4], shadowInfo[4];
    float camPos[4], volume[4], depth[4], extra[4];
    XMFLOAT4X4 skyVP; float weather[4], weather2[4];
    float env[4], envPart[4], envPartColor[4], refl[4], clipPlane[4], mirror[4], ao[4];
    float shadow2[4];   // x edge mode (0 sharp, 1 smooth, 2 realistic), y softness
    float surf[4];      // x generated normals (0 off), y coated textures (0 off), z texture materials on (1)
    XMFLOAT4X4 cascVP[4];   // the four shadow maps (cascades), nearest first
    float cascR[4];         // how far each reaches (blocks, from the camera)
    float cascTexel[4];     // one shadow pixel in blocks, per cascade
    float precip[4];        // rain, snow, dust: x their own steady clock, yz how far the wind has carried them
    XMFLOAT4X4 occVP;       // the "roofs" map (true darkness)
    float occ[4];           // x true darkness on, y how open the sky is around the camera
    float lookFog[4];       // the look's fog: x thickness, y height, z thins over, w lights in the air
    float lookFogCol[4];    // rgb colour (linear), w its own glow
    float gi[4];            // bounce light: x strength, y reach (blocks)
    float skyVol[4];        // the sky light volume: xyz its corner relative to the camera, w ready
    float voxO[4];          // reflection rays' blocks: xyz the corner relative to the camera, w most steps
    float voxM[4];          // xyz where the corner sits in the wrapping 3D texture, w ready
    float splash[8][4];     // splashes on water (rings): where (camera-relative), how long ago
    float planar[4];        // x 1: the mirror view is a shiny floor / water
    float minLight[4];      // rgb the least light in closed spaces (true darkness); w the reflection rays' resolution
    float aa[4];            // anti-aliasing: how far along an edge, how strong; z a frame number (changing noise)
    XMFLOAT4X4 histVP;      // the frame before's camera-relative view (bounce light's memory)
    float histCam[4];       // how far the camera moved since; w 1 = usable
    float probeO[4], probeB[4], probeM[4], probeP[4];   // light probes: grid corner (camera-relative, spacing), corner in probe steps, its place in the atlas (frame's turn), on / rays / round / reach
    XMFLOAT4X4 waterVP;     // the water map: the water's tops seen from straight above (caustics, light shafts)
    float water[4];         // x caustics (0 off, 1 low, 2 high), y reflected caustics, z the map is ready, w light shafts under water
    float water2[4];        // x shore foam, y drops on the visor (how wet), z caustics brightness, w rain drops on the visor
    float rainX[4];         // xyz the camera's speed (rain slants toward you when you run), w gusts (multiplies the wind)
    float wet2[4];          // x puddles, y drips off edges
    float visFx[4];         // the visor: x fogged up (steam), y frost, z a splat, w static
    float visFx2[4];        // x how far up you look, y how fast the view turns sideways, z the face in the glass, w the splat's clock
    float visSplat[4];      // rgb the splat's colour (linear), w its seed (+ 1000: it glows)
    float hill[4];          // fog in the hills: x how thick (a block), y from, z to which height, w how much of it is closed
    float hill2[4];         // x 1 / the size of its pattern, yz how far it has crept (in patterns)
    float blocks[4];        // x connected textures on, y grass blades: how far (blocks, 0 off), z grass sway
};
// (what goes where for the shaders: framesplit.h)
struct FramePiece { size_t at, size; };
#define PIECE(member, name, n) FramePiece{ offsetof(FrameCB, member), (n) * 16 },
inline const std::vector<FramePiece>& framePieces(int block) { static const std::vector<FramePiece> v[3] = { { FRAME_VIEW(PIECE) }, { FRAME_RARE(PIECE) }, { FRAME_WORLD(PIECE) } }; return v[block]; }
#undef PIECE
#define PIECE(member, name, n) static_assert(sizeof(FrameCB::member) == (n) * 16, #member ": another size than framesplit.h says");
FRAME_VIEW(PIECE) FRAME_RARE(PIECE) FRAME_WORLD(PIECE)
#undef PIECE
#define PIECE(member, name, n) + (n) * 16
static_assert(sizeof(FrameCB) == 0 FRAME_VIEW(PIECE) FRAME_RARE(PIECE) FRAME_WORLD(PIECE), "FrameCB has a member that framesplit.h doesn't sort");
#undef PIECE
struct alignas(16) ChunkCB { float offset[4]; float ax[4] = { 1, 0, 0, 0 }, ay[4] = { 0, 1, 0, 0 }, az[4] = { 0, 0, 1, 0 }; };   // axes: objects are turned and sized

struct GpuChunk { ComPtr<ID3D11Buffer> vbO, ibO, vbC, ibC, vbW, ibW; UINT nO = 0, nC = 0, nW = 0; FaceSort sortO, sortC; DXGI_FORMAT ixO = DXGI_FORMAT_R32_UINT, ixC = DXGI_FORMAT_R32_UINT; UINT inst = 0; std::vector<GrassTop> grass; uint32_t ver = 0;   // ver: its blocks' version when this mesh was made (a new mesh, same version: only light or a neighbour changed)
    bool fadeNew = true, fadeShown = false, fading = false, fadeGone = false; double fadeT0 = 0; };   // (fading in / out as far copies take over or give way - App::UpdateFades)   // grass: its grass tops (blades drawn on the ones near you)   // inst: its place in the origins list (its own while it exists)
struct ModelGpu { std::vector<std::pair<I3, GpuChunk>> parts; std::vector<Box3> boxes, boxesStill; bool mesh = false; ComPtr<ID3D11ShaderResourceView> tex; };   // boxesStill: without the moving parts (an open door)
struct alignas(16) PreviewCB { float vp[16]; float light[4]; float x[4]; };
struct alignas(16) VisorCB { float tint[4], grade[4], lines[4], edge[4], misc[4], hud[4], outline[4]; };
struct alignas(16) LookCB { float k0[4], k1[4], shadow[4], high[4], adapt[4], death[4], deathCol[4], flare[4], flareCol[4], boot[4], bootCam[4], dk0[4], dkLant[4], dkCam[4], dkLo[4][4], dkHi[4][4], dkSw[8][4], lz0[4], lzPos[4][4], lzSize[4][4], lzTurn[4][4], dkN[4], dkFront[4][4], dkEdge[64][4]; };   // the colour look (b10)   // the visor's look (post-processing)   // a block model's meshes (16^3 pieces) and collision

struct App;
inline App* g_app = nullptr;

struct App {
    // ---- window + device
    HWND hwnd = nullptr; int cw = 1280, ch = 720; bool resized = false;
    int rw = 0, rh = 0; float vx = 0, vy = 0;            // size of the 3D picture, and where it sits in the window (the editor's viewport)
    ComPtr<ID3D11Texture2D> sceneTex; ComPtr<ID3D11RenderTargetView> sceneRTV; ComPtr<ID3D11ShaderResourceView> sceneSRV;   // the viewport picture
    ImVec2 viewSize{ 0, 0 };
    ComPtr<ID3D11Device> dev; ComPtr<ID3D11DeviceContext> ctx; ComPtr<IDXGISwapChain> swap; ComPtr<ID3D11RenderTargetView> backRTV;
    ComPtr<ID3D11Texture2D> depthTex; ComPtr<ID3D11DepthStencilView> dsv;
    ComPtr<ID3D11VertexShader> vsBlock, vsSky, vsShadow; ComPtr<ID3D11PixelShader> psOpaque, psCutout, psCutoutDepth, psFadeDepth, psSky, psGhost, psShadowCut, psPost, psVolume, psBloomDown, psBloomUp, psRain, psBolt;
    ComPtr<ID3D11VertexShader> vsSkyMap, vsRain, vsRainFar, vsDust, vsWaterMap, vsDrips;
    ComPtr<ID3D11Texture2D> waterMapTex; ComPtr<ID3D11DepthStencilView> waterMapDSV; ComPtr<ID3D11ShaderResourceView> waterMapSRV;   // the water's tops from above (caustics)
    float visorWet = 0, visorRain = 0;   // drops on the visor: after coming out of the water (dries off), from the rain
    ComPtr<ID3D11PixelShader> psReflect, psAO, psAOApply, psReflComp, psAA;
    ComPtr<ID3D11Texture2D> reflLowTex; ComPtr<ID3D11RenderTargetView> reflLowRTV; ComPtr<ID3D11ShaderResourceView> reflLowSRV; int reflLowW = 0, reflLowH = 0;   // reflections traced smaller
    // reusing reflections (Settings::reflectReuse): what the last frame ended with (each pixel and its distance), two of each, in turn
    ComPtr<ID3D11Texture2D> reflHistTex[2], reflHistZTex[2]; ComPtr<ID3D11RenderTargetView> reflHistRTV[2], reflHistZRTV[2]; ComPtr<ID3D11ShaderResourceView> reflHistSRV[2], reflHistZSRV[2];
    int reflHistCur = 0; bool reflHistOk = false; ComPtr<ID3D11PixelShader> psReflTemp;
    float reflRain = 0;   // how hard it rains where you are (0 under a roof): reflections are blurred by the ripples and the far ones hidden by the rain - cheaper ones then
    float ReflScale() const { static const float k[4] = { 1.f, 0.75f, 0.5f, 0.25f }; float s = k[std::clamp(settings.reflectRes, 0, 3)]; return reflRain > 0.3f ? std::min(s, 0.5f) : s; }
    // ---- grass blades: the grass tops near you, a patch of blades each (VS_Grass makes them from the instance and vertex ids)
    struct GrassInstGpu { float pos[4]; uint32_t info[4], quad[4], tex[4]; };
    ComPtr<ID3D11Buffer> grassBuf; ComPtr<ID3D11ShaderResourceView> grassSRV; UINT grassCap = 0; int grassDrawn = 0;
    ComPtr<ID3D11VertexShader> vsGrass; ComPtr<ID3D11PixelShader> psGrass;
    void DrawGrass(const XMMATRIX& vp); bool grassAll = false; int grassBlades = 0;   // (grassAll: skip nothing, for the test pictures)
      // (in the view only; the first so many of each top's 256 blades, as thick as it is there)
    void EnsureReflLow(int w, int h);
    ComPtr<ID3D11Texture2D> indTex, aoTex; ComPtr<ID3D11RenderTargetView> indRTV, aoRTV; ComPtr<ID3D11ShaderResourceView> indSRV, aoSRV;   // ambient occlusion
    ComPtr<ID3D11Texture2D> mirTex, mirDepth; ComPtr<ID3D11RenderTargetView> mirRTV; ComPtr<ID3D11ShaderResourceView> mirSRV; ComPtr<ID3D11DepthStencilView> mirDSV;   // a mirror's view (half size)
    ComPtr<ID3D11RasterizerState> rsCullFront; MirrorPlane lastMirror;
    ComPtr<ID3D11Texture2D> albTex, giTex; ComPtr<ID3D11RenderTargetView> albRTV, giRTV; ComPtr<ID3D11ShaderResourceView> albSRV, giSRV; ComPtr<ID3D11PixelShader> psGI, psGIApply, psGITemp;   // bounce light
    ComPtr<ID3D11PixelShader> psProbeUpdate; ComPtr<ID3D11Texture2D> probeTex[2]; ComPtr<ID3D11RenderTargetView> probeRTV[2]; ComPtr<ID3D11ShaderResourceView> probeSRV[2];
    int probeCur = 0, probeSpacing = 0; bool probesOn = false;   // light probes: their atlas (two, taking turns), the spacing it was made for
    void EnsureProbes(int spacing);
    ComPtr<ID3D11Texture2D> giHistTex[2]; ComPtr<ID3D11RenderTargetView> giHistRTV[2]; ComPtr<ID3D11ShaderResourceView> giHistSRV[2]; int giCur = 0; bool giHistOk = false;   // its memory (two, taking turns)
    XMMATRIX histVPNow = XMMatrixIdentity(), histVPPrev = XMMatrixIdentity(); V3 histCamPrev{ 0, 0, 0 }; uint32_t frameNo = 0; uint64_t shadowTick = 0;
    ComPtr<ID3D11Texture2D> surfTex, reflTex; ComPtr<ID3D11RenderTargetView> surfRTV, reflRTV; ComPtr<ID3D11ShaderResourceView> surfSRV, reflSRV;   // for reflections
    ComPtr<ID3D11Texture2D> skyMapTex; ComPtr<ID3D11DepthStencilView> skyMapDSV; ComPtr<ID3D11ShaderResourceView> skyMapSRV;   // what is above each spot
    Weather weather; bool weatherWin = false;
    EnvState envState; bool envWin = false;
    LookSet looks; LookState lookState; bool looksDirty = false;   // colour looks (looks.txt): the world's, a zone's
    ComPtr<ID3D11PixelShader> psLumLog, psAdapt; ComPtr<ID3D11Buffer> cbLook;
    ComPtr<ID3D11Texture2D> lumTex, adaptTex[2]; ComPtr<ID3D11RenderTargetView> lumRTV, adaptRTV[2]; ComPtr<ID3D11ShaderResourceView> lumSRV, adaptSRV[2]; int adaptCur = 0;
    std::string CurrentLookName() const;
    bool AmbientSettingsUI(AmbientSettings& A, bool room);
    std::vector<AmbientPreset> ambPresets; bool ambPresetsDirty = false;   // your own ambient presets (the project's ambient_presets.txt)
    const AmbientSettings& AmbEff(const AmbientSettings& A) const;
    int AmbientPresetUsers(const std::string& n) const;
    void DeleteAmbientPreset(const std::string& n);
    void AmbientInspector(WorldObject& o);
    void UpdateLook(double dt, bool instant) { std::string n = CurrentLookName(); lookState.update(dt, looks.get(n), n, instant); }
    // the weather as this environment allows it (no weather in space, snow instead of rain where it is cold)
    WeatherLook EffWeather() const;
    ComPtr<ID3D11Buffer> vbBolt, ibBolt; UINT nBolt = 0; ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11Texture2D> hdrTex; ComPtr<ID3D11RenderTargetView> hdrRTV; ComPtr<ID3D11ShaderResourceView> hdrSRV;      // the picture before tonemapping
    ComPtr<ID3D11Texture2D> volTex; ComPtr<ID3D11RenderTargetView> volRTV; ComPtr<ID3D11ShaderResourceView> volSRV;
    // the soft things (ambient occlusion, bounce light, fog) are worked out on a smaller picture: a half of the size up to 1440p, a third at 4K,
    // a quarter above (their cost stays about the same whatever the resolution), then brought back up carefully
    int lowW = 1, lowH = 1;
    ComPtr<ID3D11Texture2D> volLowTex, aoTex2; ComPtr<ID3D11RenderTargetView> volLowRTV, aoRTV2; ComPtr<ID3D11ShaderResourceView> volLowSRV, aoSRV2;
    ComPtr<ID3D11PixelShader> psVolumeLow, psHillFog, psAOBlur; ComPtr<ID3D11BlendState> bsAir;
    // PrimeScaler: the picture rebuilt at the screen's size from several frames (the camera moves a fraction of a pixel each frame)
    ComPtr<ID3D11PixelShader> psFocusDown, psFocusBlur, psFocusMix; FocusPull focusPull; float focusShow[2] = { 0, 0 }; void DrawFocus();   // depth of field (focus.h); focusShow: farFrom, nearTo as a test wants them
    ComPtr<ID3D11PixelShader> psPrimeScale, psPrimeSharpen, psMotionBlur; double frameDt = 1.0 / 60; V3 blurPrevCam{ 0, 0, 0 }, blurPrevFwd{ 0, 0, 1 }; float jitX = 0, jitY = 0; XMMATRIX jitM = XMMatrixIdentity(); float sampBias = 0;
    static float Halton(uint32_t i, uint32_t b) { float f = 1, r = 0; while (i > 0) { f /= (float)b; r += f * (float)(i % b); i /= b; } return r; }
    bool PrimeOn() const { return !dsFrame && (settings.upscaler == 1 || (VrBench() && vrDraw < 0.999f)); }   // (the DS mode: hard pixels, never rebuilt)
    // ---- render modes: DS (a low top screen, enlarged with hard pixels, and a smaller bottom screen under it), Wee (the world at 720p)
    bool dsFrame = false;            // this frame is drawn as the DS: the world in the top screen, the DS bottom screen below
    float dsTop[4] = { 0, 0, 0, 0 }, dsBot[4] = { 0, 0, 0, 0 };   // the two screens in the window: x, y, width, height
    void SetTextureSharpness(float bias);      // ... with clouds and fog
    ComPtr<ID3D11ShaderResourceView> depthSRV, noiseSRV, depthCopySRV; ComPtr<ID3D11Texture2D> depthCopy; ComPtr<ID3D11DepthStencilView> depthCopyDSV, depthCopyRODSV; bool waterNow = false; ComPtr<ID3D11PixelShader> psWater; ComPtr<ID3D11SamplerState> sampLinear, sampClamp; double cloudTime = 0, precipTime = 0, precipWindX = 0, precipWindZ = 0; float gustNow = 1; V3 rainCamLast{ 0, 0, 0 }; double rainCamT = -1; V3 rainCamVel{ 0, 0, 0 };   // depthCopy: the world's depth without the water (see-through things behind the water test against it)
    struct BloomLevel { ComPtr<ID3D11Texture2D> tex; ComPtr<ID3D11RenderTargetView> rtv; ComPtr<ID3D11ShaderResourceView> srv; int w = 0, h = 0; };
    BloomLevel focusLv[2];   // depth of field: the picture at half size, and that blurred
    BloomLevel aaSrc;   // anti-aliasing: the finished picture, before its edges are smoothed
    // render scale: the world drawn at sceneW x sceneH (rw x rh while it is drawn), then fitted to the screen (rw x rh the rest of the time)
    BloomLevel primeHist[2]; int primeCur = 0; bool primeOk = false; V3 primePrevCam{ 0, 0, 0 }; uint32_t primeFrame = 0; ID3D11RenderTargetView* primeLastOut = nullptr;
    int sceneW = 0, sceneH = 0; BloomLevel upSrc; ComPtr<ID3D11PixelShader> psUpscale, psUpscalePoint; ComPtr<ID3D11DepthStencilView> dispDSV; int dispDW = 0, dispDH = 0;
    bool Scaled() const { return sceneW > 0 && (sceneW != rw || sceneH != rh); }
    ID3D11DepthStencilView* DisplayDSV() { return Scaled() && dispDSV ? dispDSV.Get() : dsv.Get(); }   // a depth buffer the screen's size (the HUD over a scaled world)
    void MakeDisplayTargets();
    BloomLevel blurSrc; std::vector<BloomLevel> blurLv; ComPtr<ID3D11PixelShader> psBlurComp; float blurAmt = 0;   // paused: the world blurred behind the menu
    std::vector<BloomLevel> bloomLv; ComPtr<ID3D11BlendState> bsAdd; float nightAmount = 0, nightEyeLimit = 2;
    ComPtr<ID3D11Texture2D> shadowTex; ComPtr<ID3D11DepthStencilView> shadowDSV; ComPtr<ID3D11ShaderResourceView> shadowSRV; int shadowSize = 0, shadowWant = 0;
    // F3: who uses the processor - this program's threads, the busiest first, over the last second (app_ui.cpp)
    struct CpuWho { std::unordered_map<DWORD, uint64_t> was; std::chrono::steady_clock::time_point at{}; std::vector<std::string> lines; int sunMaps = 0, meshes = 0; uint32_t seqWas = 0; } cpuWho;
    void CpuWhoStep();
    ComPtr<ID3D11RasterizerState> rsShadow, rsNoCull, rsGhostBias, rsLightShadow; ComPtr<ID3D11SamplerState> sampShadow; std::string driverName = "graphics card";
    ComPtr<ID3D11Buffer> cbFrame, cbChunk;
    ComPtr<ID3D11RasterizerState> rsCull; ComPtr<ID3D11DepthStencilState> dsOn, dsOff, dsTestOnly; ComPtr<ID3D11BlendState> bsOff, bsAlpha;
    ComPtr<ID3D11Buffer> vbGhost, ibGhost; UINT nGhost = 0; BlockId ghostKey = 0xFFFFFFFFu;   // the see-through preview block
    ComPtr<ID3D11SamplerState> sampBlocks, sampPoint;
    ComPtr<ID3D11ShaderResourceView> texArray; std::vector<ComPtr<ID3D11ShaderResourceView>> icons;
    std::vector<ComPtr<ID3D11ShaderResourceView>> retired;   // replaced textures the UI of this frame may still draw   // icons: one small texture per block texture (menus)

    // ---- engine
    BlockRegistry reg; Settings settings; std::string settingsPath;
    enum class Screen { Title, Game } screen = Screen::Title;
    std::unique_ptr<World> world; std::unique_ptr<MeshWorkers> workers;
    WorldInfo info; std::string worldDir; Player player; EditHistory history;
    std::unordered_map<I3, GpuChunk, I3Hash> gpu; std::unordered_map<I3, uint32_t, I3Hash> latestSeq; uint32_t seqCounter = 0;
    BlockId hotbar[9] = {}; int hotSel = 0;
    Library library; double libPoll = 0;

    // ---- importing and editing blocks
    std::vector<std::string> importFiles; int importAs = 1;
    bool libraryOpen = false;                     // the blocks & textures window, opened from the title screen
    bool editorOpen = false; BlockDef draft; BlockId draftId = AIR; int faceMode = 0, pickSlot = -1;
    std::string deleteTexAsk; BlockId deleteBlockAsk = AIR; const char* wantPopup = nullptr;

    // ---- shapes
    bool shapeMenu = false; std::string shapeSearch; int shapeCat = 0;
    bool manualRot = false; int manRot = 0;          // R / T turn the next block by hand; G goes back to automatic
    bool targetValid = false; int tx = 0, ty = 0, tz = 0; BlockId targetValue = AIR;   // where the next block goes

    // ---- input + UI state
    bool focusEvents = false; bool captured = false, paused = false, inventory = false, showF3 = false, hideHud = false, showSettings = false;
    double mouseDX = 0, mouseDY = 0, lastSpace = -10, breakCool = 0, placeCool = 0, autosave = 0;
    bool lPrev = true, rPrev = true, mPrev = true;
    bool hoverValid = false; Hit hover{};
    std::string toast; double toastT = 0;
    double fps = 0; int fpsN = 0; double fpsAcc = 0; bool tearing = false;

    // ---- the editor (G1): docked panels around the viewport, and Play mode
    enum class Sel { None, World, Weather, Environment, Zone, Spawn, Player, Game, Block, Texture, Shape, Tool, Object, Selection, Model, Asset };
    // ---- objects (G2)
    ModelLibrary models; std::map<std::string, ModelGpu> modelGpu; std::map<std::string, MeshModel> meshModels;
    // the 3D viewer
    bool viewerOpen = false, viewerFit = true, viewerPeople = true, viewerBoxes = false, viewerBounds = true; std::string viewerModel;
    int viewerClip = -1; float viewerTime = 0; bool viewerLoop = false; ModelGpu viewerAnim;   // an animation playing in the viewer
    int itemsFilter = 0; std::string itemsSearch; ComPtr<ID3D11ShaderResourceView> viewerSkinSRV; std::string viewerSkinFor;   // the Item maker: the kind shown, a search; the 3D viewer: him in an armor set
    void ItemHandsSection(ItemDef& d, bool& ch); void ViewerWearSet(const std::string& skin);
    int weaponSel = -1; bool weaponSheathEdit = false, viewerWeaponOn = false, viewerPause = false;   // the Weapons tab: the weapon being placed (in his hand / put away), shown on the hero in the 3D viewer
    WeaponDraw viewerDraw; bool viewerDrawDemo = false; float viewerDrawHold = 0; std::vector<MeshReach> viewerReach;   // the 3D viewer showing him draw the weapon and put it away (Player > Weapons)
    WeaponDraw heroDraw; double heroDrawIdle = 0;
    struct DummyRt { TrainingDummy d; ModelGpu gpu; float t = 0; bool posed = false; bool moved = false; V3 pos{ 0, 0, 0 }; double yaw = 0; std::vector<double> lastPose; std::vector<char> cut; };
    std::vector<LoosePiece> looseParts;   // parts cut off in a finisher (the head), flying and lying about until their dummy stands up again
    std::map<uint32_t, DummyRt> dummyRt;   // play: each training dummy's state, by object id
    V3 bladeNow[2], bladePrev[2], shieldNow{ 0, 0, 0 }; bool bladeHas = false, bladePrevHas = false, shieldHas = false;   // his sword's blade line and his shield, this frame and last (hits)
    std::vector<SwingPt> swingTrail;   // the sword's swing trail (drawn with the particles: in the world's light)
    struct FinisherRun { int which = -1; uint32_t victim = 0; float t = 0, L = 0, prevT = 0, rate = 1, stopLeft = 0; V3 feet{ 0, 0, 0 }; double yaw = 0; V3 vPos{ 0, 0, 0 }, vFrom{ 0, 0, 0 }; double vYaw = 0, vYawFrom = 0; } heroFin;   // a finisher playing
    double HeroBodyScale() const;   // his body model's scale (as drawn)
    std::vector<FinisherDef> finishers; bool finishersLoaded = false; std::string finishersFile, finishersError;   // the built-in finishers, with Lorey's finishers*.json (project folder) on top
    void LoadFinisherData(); std::vector<int> finisherUsed; int ChooseFinisher(V3 victim, const std::vector<int>& fits); bool BeginFinisher(const WorldObject& who); std::vector<int> FinishersFor(const std::string& victimModel); bool FoeFinishable(const WorldObject& o) const; void EnemyFinished(uint32_t id);
    // an enemy finishes the hero (app_deathfin.cpp; deathfin.h). deathFin: feet and yaw are the killer's mark, vPos where the hero stands, victim the killer's id
    std::vector<DeathFinisher> deathFins; bool deathLoaded = false, deathDropped = false, deathDark = false, deathSkip = false, heroLanternOn0 = false; std::string deathFile; std::vector<int> deathUsed; FinisherRun deathFin; std::vector<double> deathFrom;
    struct DeathArm { WorldObject at; RigidBody b; V3 mid{ 0, 0, 0 }; }; std::vector<DeathArm> deathArms; double deathArmAcc = 0, deathHeld = 0, deathBlackT = 0, deathShownT = 0; std::string deathFoeClip; bool ArmFrom(const WorldObject& w, V3 vel, V3 spin, DeathArm& a); void ArmsFall(std::vector<DeathArm>& arms, double& acc, double dt); float deathBlack = 0, deathGlow = 0; V3 deathGlowAt{ 0, 0, 0 }; LumenLight deathLight;
    bool FinisherOn() const { return heroFin.which >= 0 || deathFin.which >= 0; }   // (his hands and feet aren't his)
    void LoadDeathFinishers(); bool BeginDeathFinisher(uint32_t killer, const std::string& cause); void DeathReset(); void DeathFinPose(const MeshModel& m, std::vector<double>& pose, double dt); void DeathArms(); void DeathStep(double dt); void DeathScreen(ImDrawList* dl); void heroHitClear() { heroSt.shot = HeroShot::None; heroSt.locked = false; }
    // the title screen (app_title.cpp): splash, fog and light, the title, the menu; New Game burns it away
    enum class TitleBtn { Continue, NewGame, Options, Quit };
    static constexpr int TITLE_BURN_W = 480, TITLE_BURN_H = 270;
    bool titleOn = false, titleFromEditor = false, titleFontOk = false, titleFontTold = false; float titleBlackIn = 0; double titleSizeAt = -10;
    // a world behind the title (app_titleworld.cpp): a map of the project, seen from its spawn point, the keeper sitting where his model stands
    bool titleWorldOn = false, titleWorldWant = false; std::string titleBack; Player titleBackCam; float titleBackHour = 0, titleReady = 0, titleBlack = 1, titleLampK = 1, titleSkyK = 1, titleDark = 0, titleSitT = 0, titleMusicFrom = 0; bool titleBackPlain = false;
    uint32_t titleLampId = 0; std::string titleBody, titleSaveLine; WorldObject titleKeeperAt; ModelGpu titleKeeperGpu; bool titleKeeperOk = false;
    std::string TitleWorldName() const { return titleWorldOf(game.titleWorld, worldList); } void TitleWorldOpen(); void TitleWorldClose(); void TitleWorldStep(float dt); void TitleKeeperPose(); void TitleWorldUnder(ImDrawList* dl); void TitleWorldMenu(ImDrawList* dl);
    float TitleLampOf(uint32_t id) const { return titleWorldOn && id == titleLampId ? titleLampK : 1.f; }
    TitleState titleS; TitleArt titleArt; TitleFont titleFont; std::vector<TitleBtn> titleButtons;
    std::vector<ComPtr<ID3D11ShaderResourceView>> titleTex; ComPtr<ID3D11Texture2D> titleNowTx, titleBurnTx; ComPtr<ID3D11ShaderResourceView> titleNowSRV, titleBurnSRV;
    ComPtr<ID3D11BlendState> bsTitleAdd; IXAudio2SourceVoice* titleVoice = nullptr; std::shared_ptr<WavData> titleWav, titleBaked;
    Rgba titleNowPx, titleBurnPx; std::vector<float> titleWordField, titleScreenField;
    ComPtr<ID3D11VertexShader> vsTitleFog; ComPtr<ID3D11PixelShader> psTitleFog; ComPtr<ID3D11Buffer> cbTitle; bool titleFogTried = false; float titleFogNow[3] = {};   // the moving fog (shaders/title.hlsl)
    std::vector<ComPtr<ID3D11DeviceChild>> titleOld;   // the title's textures after it closed: kept one frame more (that frame's drawing still uses them)
    void TitleFogDraw(); bool TitleFogReady();
    // paused without the game menu open (a click into another window, a question answered): the menu opens, on its System tab (app_title.cpp)
    TitleArt pauseArt; std::vector<ComPtr<ID3D11ShaderResourceView>> pauseTex;   // (its drifting noise: also the new game screens' dissolve)
    void PauseMenu(); bool PauseArtReady(); bool TitleFontReady();
    // the screens' sounds: the Screens window, and watching for what plays them
    bool screensOpen = false, focusScreens = false; int screensPage = 0;
    bool optionsWas = false, optionsActiveWas = false; ImGuiID optionsHoverWas = 0; float healthFracWas = 1; bool hudPromptNow = false, hudPromptWas = false;
    void UiSnd(SoundSet PlayerSounds::* own, SoundSet PlayerSounds::* every = nullptr); void ScreensEditor(); void ScreenSoundsWatch();
    // the game's Options menu (app_options.cpp; optionsmenu.h)
    OptionsMenu optMenu; bool optOn = false; float optFade = 0; std::string optTip;
    ImFont* fontGame = nullptr; bool gameFontTried = false;   // the game's font (the project's fonts folder) for the menus' changing text
    ImFont* spacedFont = nullptr;   // (the mech game's menu: its own font in the Options too)
    void GameFontStep(); float SpacedWidth(float size, const char* s, float track); void SpacedText(ImDrawList* dl, float size, ImVec2 at, ImU32 col, const char* s, float track, float align = 0.5f);
    // the game's dark fantasy look (app_uikit.cpp): pictures from the project's ui folder, drawn plainly without them
    struct UiTex { ComPtr<ID3D11ShaderResourceView> srv; int w = 0, h = 0; };
    UiTex uiCrest, uiHero; std::string uiArtFor = "\x01";
    void UiArtLoad();
    void UiGlow(ImDrawList* dl, ImVec2 c, float r, uint32_t rgb, float alpha);
    void UiDiamond(ImDrawList* dl, ImVec2 c, float r, ImU32 fill, ImU32 stroke = 0, float th = 1);
    void UiCrest(ImDrawList* dl, ImVec2 c, float h, ImU32 tint);
    // stone and iron (app_iron.cpp): the pictures of ui/iron, whole screen pixels; the pieces all the screens are made of
    std::vector<UiTex> ironTex; std::string ironFor = "\x01"; void IronLoad(); void IronQuads(ImDrawList* dl, int k, const std::vector<SliceQuad>& q, ImU32 tint);
    void IronBox(ImDrawList* dl, const char* name, ImVec2 a, ImVec2 b, float s, ImU32 tint = IM_COL32_WHITE); void IronTile(ImDrawList* dl, const char* name, ImVec2 a, ImVec2 b, float s, ImU32 tint = IM_COL32_WHITE);
    void IronPic(ImDrawList* dl, const char* name, ImVec2 a, ImVec2 b, ImU32 tint = IM_COL32_WHITE, bool flipX = false, bool flipY = false);
    void IronMark(ImDrawList* dl, const char* name, ImVec2 c, float s, ImU32 tint = IM_COL32_WHITE, float k = 1); void IronTurned(ImDrawList* dl, const char* name, ImVec2 c, float s, float turn, ImU32 tint = IM_COL32_WHITE);
    float UiCapsWidth(float size, const char* t); float UiCaps(ImDrawList* dl, float size, ImVec2 at, ImU32 c, const char* t, float align = 0.5f); std::vector<std::string> UiWrap(const std::string& text, float size, float width);
    void UiHudText(ImDrawList* dl, float size, ImVec2 at, uint32_t rgb, const char* t, float align, float s, bool caps = false, float alpha = 1);
    void UiShadow(ImDrawList* dl, ImVec2 a, ImVec2 b, float s, float alpha = 1); void UiPanel(ImDrawList* dl, ImVec2 a, ImVec2 b, float s, bool selected = false, float alpha = 1); void UiSquare(ImDrawList* dl, ImVec2 a, ImVec2 b, float th, ImU32 c);
    float UiTitle(ImDrawList* dl, ImVec2 a, const char* text, float s, float alpha = 1); void UiPlateBig(ImDrawList* dl, ImVec2 a, ImVec2 b, const char* text, float size, float s, float alpha = 1);
    void UiButton(ImDrawList* dl, ImVec2 a, ImVec2 b, bool on, const char* label, float size, float s, float alpha = 1, uint32_t rgb = 0); void UiRule(ImDrawList* dl, ImVec2 a, float w, float s, float alpha = 1);
    float UiKeyWidth(const char* key, float s); float UiKeyCap(ImDrawList* dl, ImVec2 at, const char* key, float s, float alpha = 1); float UiKeyHints(ImDrawList* dl, ImVec2 at, const std::vector<std::pair<std::string, std::string>>& keys, float s, float align = 0, float alpha = 1);
    void UiBar(ImDrawList* dl, ImVec2 a, ImVec2 b, const char* fill, float frac, float lagFrac, float s, float alpha = 1); void UiSlider(ImDrawList* dl, ImVec2 a, ImVec2 b, float v, float s, bool on, float alpha = 1);
    void UiWall(ImDrawList* dl, float x, float y, float w, float h, bool dark, float alpha = 1); void UiLantern(ImDrawList* dl, ImVec2 c, const char* which, float s, float alpha = 1);
    // the game menu (app_menu.cpp): Tab, Q / E for the tabs; the items (Game > Items, items.txt) and what the hero carries (bag)
    ItemLibrary items; Bag bag; bool itemsWin = false; int itemsSel = 0;
    bool menuOn = false, menuMouse = true; int menuTab = 0, menuCurX = 0, menuCurY = 0, menuDropAsk = -1; float menuFade = 0;
    struct MenuHeld { bool on = false; PackItem it; int fromSlot = -1; } menuHeld;
    const ItemDef* menuTip = nullptr; int menuTipSlot = -1; ImVec2 menuTipAt;
    void OpenGameMenu(int tab, bool always = false); void CloseGameMenu(); void GameMenu(float dt); bool GameMenuKey(WPARAM k, bool repeat); void MenuReturnHeld();
    int MenuHoverIndex(); void MenuUseOrWear(int i); bool UseItem(const std::string& id); void UseQuickItem(int q);
    void MenuGridClick(int cx, int cy); void MenuSlotClick(EquipSlot sl); void MenuHeldPlace(int w, int h, int& x, int& y); float menuCurFX = 0, menuCurFY = 0;
    void MenuInventory(ImDrawList* dl, const uik::MenuSpace& m, ImVec2 mouse, bool& click, bool& rclick);
    void MenuSlot(ImDrawList* dl, const uik::MenuSpace& m, EquipSlot sl, ImVec2 mouse, bool& click);
    void MenuItemIcon(ImDrawList* dl, const ItemDef& d, ImVec2 a, ImVec2 b, float alpha = 1); void MenuItemTurned(ImDrawList* dl, const ItemDef& d, bool turned, ImVec2 a, ImVec2 b, float alpha);
    void IronBeam(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 tint);
    float MenuTooltip(ImDrawList* dl, const uik::MenuSpace& m, const ItemDef& d, const ItemDef* worn, float bottom, bool dropAsk, const char* heading = nullptr);
    void PlayGearTab(); bool GearTest() const { return game.playGear.on && !gameOnly && journeySlot < 0; }   // (a play test, not a journey)
    void ItemsWindow(); void LoadItems(); void SaveItems();
    // armor is texture (app_menu.cpp): his texture with the worn sets on it, through the project's armor masks; his weapons from the worn items
    ComPtr<ID3D11ShaderResourceView> heroSkinSRV; std::string heroSkinKey; double heroSkinCheckAt = -10; int armorMasksFound = 0;
    struct SkinMade { std::string key; ArmorPicture pic; int masks = -1; };   // (masks -1: nothing has changed)
    std::future<SkinMade> skinJob; void HeroSkinTake(SkinMade&& s); std::shared_ptr<const ArmorPicture> skinBody; std::string skinBodyOf;   // his texture with his armor on, made beside the game: reading the pictures is no reason to wait
    const void* skinBodyFrom = nullptr; bool armorMasksTold = false;
    std::string ArmorDir() const { std::error_code ec; std::string b = projectDir + "/teneram_armor_folder/armor"; return std::filesystem::exists(projectDir + "/armor", ec) || !std::filesystem::exists(b, ec) ? projectDir + "/armor" : b; }
    void HeroSkinStep(); const std::string& HeroSword() const; const std::string& HeroShield() const;
    void HeroHitNumbers(Move mv, float& dmgMul, float& stunMul, std::string& use, bool behind = false, bool stunned = false) const; float HeroBlock(float dmg, V3 from, bool hasFrom); bool overloaded = false;
    // the bow (archery.h): its layer over his pose, the arrows in flight and stuck, the aim (camera closer, over his shoulder; a crosshair)
    // v27 (Lorey's audit): root motion, turning on the spot, stopping, hits, drinking, resting at a checkpoint
    float heroYawSign = 1; int heroShimmy = 0; double heroFallTop = 0; float heroGuardW = 0, heroGuardT = 0; std::string heroGuardSet; bool heroCastKeyPrev = false; bool heroMoveHeld = false, heroAnyHeld = false, heroUseHeld = false, heroKeysPrev = false, heroResting = false, heroRestHealed = false;   // (v27 stances: the staff's, wand's or bow's guard over his upper body)
    double heroRestT = 0; std::string heroDrinkItem; V3 heroRestAt{ 0, 0, 0 };
    // the map editor (app_mapeditor.cpp): the whole world from above; areas, paths and text drawn by hand (mapnotes.h), saved with the world
    bool mapEdWin = false; MapNotes mapNotes; WorldMapData mapEdTerrain; Parchment mapEdPic; UiTex mapEdTex; ParchmentJob mapEdJob;   // (the picture: drawn on a worker thread)
    std::vector<std::pair<int, int>> mapEdQueue; size_t mapEdQueued = 0, mapEdPicDone = 0; int mapEdCyTop = 0, mapEdCyBottom = 0; bool mapEdPicDirty = false;
    double mapEdCX = 0, mapEdCZ = 0; float mapEdZoom = 4, mapEdPathWidth = 2; int mapEdTool = 0, mapEdSel = -1, mapEdSelKind = 0;   // (sel kind: 1 area, 2 path, 3 text, 4 a dark zone: its place in the world's zones)
    std::vector<MapPt> mapEdDraft; MapPt mapEdDragFrom, mapEdRectFrom; ImVec2 mapEdPress{ 0, 0 }; int mapEdDragCorner = -1, mapEdDragWhat = 0; bool mapEdRectOn = false, mapEdMoved = false, mapEdFocusText = false;
    void MapEditorWindow(); void MapEditorStart(); void MapEditorScanStep(); void MapEditorPicture(); void MapNotesSave();
    bool MapColumnOfBlock(BlockId v, int y, MapColumn& c);
    void DrawMapNotes(ImDrawList* dl, const std::function<ImVec2(double, double)>& toScreen, float pxPerBlock, float uiScale, const WorldMapData* explored, int selKind = 0, int selId = -1);   // explored: only what he has seen (the in-game map)
    NpcBook npcs;               // the project's NPCs (npcs.txt; the NPCs window)
    bool npcWin = false; int npcSel = -1; std::map<std::string, ComPtr<ID3D11ShaderResourceView>> npcSkins;   // (outfit textures, by model, picture and its time stamp)
    std::string viewerSkinModel; int viewerLook = -1;   // the 3D viewer: whose texture viewerSkinSRV is; which hair style shows (-1: the file's own)
    void LoadNpcs(); void NpcsSave(); void NpcsWindow(); ComPtr<ID3D11ShaderResourceView> NpcSkin(const NpcDef& n);
    int NpcLook(const NpcDef& n, const MeshModel& m) const; std::string NpcProblem(const NpcDef& n) const; void NpcShowInViewer(const NpcDef& n, bool fearPose);
    // play: each NPC where their day puts them (npcPlaceAt), posed with the hero's animator (idle; in bed: lying), drawn like a dummy
    struct NpcRt { std::string id, model; ModelGpu gpu; HeroState anim; NpcSpot at; const NpcRoutineEntry* entry = nullptr; bool placed = false; double tryIn = 0, owed = 0; int sleepClip = -1; ComPtr<ID3D11ShaderResourceView> skin;
                   bool walking = false; double waitT = 0; MapPt target{}; uint32_t seed = 0; int floorY = 0, wanderArea = 0; V3 pos{ 0, 0, 0 }; double yaw = 0, pitch = 0, roll = 0, scale = 1; bool posed = false;
                   int go = 0; NpcWay way; size_t wp = 0; NpcSpot next; V3 goal{ 0, 0, 0 }; double goalYaw = 0, goalPitch = 0, goalRoll = 0; int nextSleep = -1, nextArea = 0;   // go: 0 at their place, 1 looking for the way, 2 walking, 3 far away: on paper
                   double tall = 1.8, speed = 0, vy = 0, stuck = 0, stepD = 0, touch = 0, headYaw = 0, headPitch = 0; int tries = 0, swing = -1; bool ground = true; V3 off{ 0, 0, 0 }, shove{ 0, 0, 0 }; Swallowed dark; std::vector<double> lastPose; };   // off: drawn this far from where they are (steps and arriving ease out)
    std::map<std::string, SaveGame::Frozen> npcFrozen; std::map<int, ParticleEmitter> npcFlames; void NpcSwallow(NpcRt& r, const NpcDef& n, const MeshModel& m, int minute); void NpcSwallowed(NpcRt& r, const NpcDef& n, double dt);   // (the swallowed: saved; their violet and black flames)
    struct NpcDoor { Box3 b; uint32_t id = 0; bool locked = false, shut = true; }; std::vector<NpcDoor> npcDoors; std::map<uint32_t, double> npcDoorHold; double npcLookBudget = 0; int npcLastMinute = -1;   // (this frame's doors; the ones an NPC holds open, seconds left; ms left for finding ways)
    NpcCell NpcCellAt(int x, int y, int z) const; bool NpcSeen(V3 p) const; void NpcStepSound(V3 at); void NpcHitBy(int i, V3 from); void NpcHits(); void NpcSettle(NpcRt& r); void NpcGo(NpcRt& r);
    void NpcWalk(NpcRt& r, double dt, double h); void NpcBodies(double dt); void NpcLooksAt(NpcRt& r, const MeshModel& m, std::vector<double>& pose, double dt);   // (walking ... wanderArea: wandering inside their area)
    std::vector<NpcRt> npcRt; int npcTick = 0; std::string npcRtWorld;   // (rebuilt when the book or the world changes)
    void NpcsStep(double dt); void DrawNpcs(int pass, V3 cam); int NpcMinuteNow() const;
    // talking to an NPC (app_talk.cpp; talk.h): TALK, the designer's dialogue box, answers that start or tick a quest
    struct TalkState { bool on = false; int npc = -1, line = -1; bool reply = false; std::vector<TalkPage> pages; int page = 0; float typed = 0; int sounded = -9;
                       bool scene = false; std::string who; bool choosing = false; std::vector<int> answers; int choice = 0; float fade = 0, pulse = 0; } talk;   // fade: 0..1 (the box in, the HUD out)
    std::set<std::string> npcMet; std::map<std::string, int> npcLastSaid; bool talkClickHold = false;   // (an answer clicked: Attack waits until the button is let go)   // (met: saved with the game; which line was said last: not)
    int NpcTalkInReach() const; void TalkStart(int npc); void TalkSay(const std::string& text); void TalkUse(); bool TalkKey(WPARAM k, bool repeat);
    void TalkStep(double dt); void TalkEnd(); void TalkPick(int shown); float TalkTextWidth(const std::string& s, bool key) const;
    void TalkDraw(ImDrawList* dl); void HudFade(ImDrawList* dl, int fromVtx, float alpha);   // (HudFade: the vertices drawn since fromVtx, their alpha times alpha)
    void QuestStartBy(const std::string& id, const std::string& objective = ""); void QuestNextBy(const std::string& id);   // (the events' "set the quest" and "next objective")
    bool placingSpot = false;   // (placing an NPC spot: the zone's marker, made a Spot when put down)
    void DrawFigure(ImDrawList* dl, V3 base, double yawDeg, bool lying, ImU32 col);   // a stick figure in the world (a bed's sleeper, a spot's NPC)
    // his hands on things (app_use.cpp): kind 1 a chest, 2 a lever, 3 a thing on the ground, 4 a heavy door; stage 0 walking up, 1 turning to it, 2 the clip
    struct HeroUseRun { int kind = 0; uint32_t id = 0; int stage = 0; double t = 0, yawFrom = 0, went = 0; UseSpot to; V3 from{ 0, 0, 0 }; bool began = false, did = false; } heroUse;
    std::map<uint32_t, float> useAnim, useShadowAt; std::vector<Found> found; float foundT = 0;   // how far open each chest / pulled each lever is (0..1); what he just got
    void MakeBeacon(WorldObject& o); bool ChestModel(const std::string& n) const { auto it = meshModels.find(n); return it != meshModels.end() && n[0] != '@' && Lower(n).find("chest") != std::string::npos && it->second.openingClip() >= 0 && it->second.clips.size() <= 3; }   // (his own model of one: placed as a chest)
    int UseInReach(const char** label = nullptr) const; bool UseGo(int id); void UseStep(Controls& c, V3 camFwd, V3 camRight, double dt); void UseDo(); void DoorOpens(const WorldObject& o); void UpdateUsables(double dt);
    void FoundShow(const std::vector<Found>& got); void HudFound(ImDrawList* dl); void UseInspector(WorldObject& o); void UseGuide(ImDrawList* dl, const WorldObject& o);
    int HeroDoorInReach() const;      // the closed door he reaches and faces best (Use opens it), or -1
    bool HeroOpenDoor(int id);        // Use on a door: opens it (a locked one needs its key: "Locked"); remembers which side he opened it from
    DoorWalk doorWalk; float doorWalkT = 0; uint32_t doorWalkNext = 0; void DoorWalkControls(Controls& c, V3& keys, V3 camFwd, V3 camRight, double dt);   // he opened a door by hand: he runs through by himself (Next: once his hands are off it)
    std::map<int, int> doorOpenerSide;   // (it closes once he has gone through to the other side)
    // shrines (app_shrine.cpp): the burst of light, "Shrine discovered", going from one to another
    std::vector<SaveGame::Shrine> shrines; struct ShrineWay { SaveGame::Shrine s; double far_ = -1; }; std::vector<ShrineWay> shrineTo; uint32_t shrineHere = 0;   // found; where he can go from here (far_: blocks, < 0 another map)
    bool shrineOpen = false, shrineFollow = false, shrineArriving = false; int shrineSel = 0, shrineScroll = 0; float shrineFade = 0, shrineGlowT = -1, shrineGlowFloor = 0, shrineSayT = 0, shrineSayAll = 1; V3 shrineGlowAt{ 0, 0, 0 }, shrineBurstAt{ 0, 0, 0 }; uint32_t shrineGlowColor = 0xFFDFA0; std::string shrineSay, shrineSayName;
    bool ShrineFound(uint32_t id) const; void ShrineBurst(V3 at, uint32_t color); float ShrineLight() const; void ShrineRested(const WorldObject& o); void ShrineList(); void ShrineOpen(); void ShrineClose(); void ShrineGo(int i);
    bool ShrineArrive(V3& to, double& yaw); void ShrineStep(double dt); bool ShrineKey(WPARAM k, bool repeat); void ShrineFrame(ImDrawList* dl, float dt); void ShrineSays(ImDrawList* dl);
    bool HeroNearCheckpoint(V3* at = nullptr) const; void HeroStartRest(); void HeroRestStep(double dt); void HeroHitReact(float dmg, V3 from, bool hasFrom);
    BowClips bowClips; BowState heroBow; std::vector<Arrow> arrows; V3 bowGripNow{ 0, 0, 0 }; bool bowHas = false; float aimZoom = 0, bowTwistSign = 1; std::string bowTwistFor;
    bool HeroBowWeapon() const; std::string HeroAmmo() const; void ShootArrow(float power); void UpdateArrows(double dt); void DrawArrows(ImDrawList* dl); void BowCrosshair(ImDrawList* dl);
    // quests (app_quests.cpp): the book (Game > Quests, quests.txt), the journey's log; `quest` is what the HUD shows (the tracked one)
    QuestBook questBook; QuestLog questLog; bool questsWin = false, mapFocusQuest = false; int questsSel = 0, menuQuest = 0; float menuQuestScroll = 0;
    void LoadQuests(); void SaveQuests(); void QuestSync(); void QuestReward(const QuestDef& d); void QuestsWindow();
    void MenuQuests(ImDrawList* dl, const uik::MenuSpace& m, ImVec2 mouse, bool& click);
    static constexpr int kSystemTab = 5;
    // the codex, the pack's pixel pictures, the signs (app_codex.cpp)
    CodexBook codexBook; CodexKnown codexHas; std::string codexFor = "\x01"; int codexAt = 0; std::vector<std::string> codexNew; double codexCalm = 0;
    struct CodexTurning { bool on = false, forward = true; float t = 0; std::vector<int> p; } codexTurn; struct CodexPic { UiTex t; int forH = 0; }; std::map<std::string, CodexPic> codexPics;
    void CodexLoad(); std::string CodexKeyOf(const EnemyDef& d); void CodexMeet(const EnemyDef& d); void CodexStep(double dt); bool HeroInFight() const; const UiTex& CodexTex(const std::string& name, float s); void CodexPageDraw(ImDrawList* dl, const CodexSpread& sp, int number, bool right, float s);
    void CodexGo(int to); void CodexGoCat(int c); bool MenuCodexKey(WPARAM k); void MenuCodex(ImDrawList* dl, const uik::MenuSpace& m, ImVec2 mouse, bool& click, float dt); bool MakeTex(const std::vector<uint8_t>& px, int w, int h, UiTex& t);
    std::map<std::string, UiTex> itemPics; std::string itemPicsFor = "\x01"; const UiTex& ItemTex(const ItemDef& d); uint32_t signId = 0; float signT = 0; std::string signText; void SignStep(double dt); void SignDraw(ImDrawList* dl);
    std::vector<std::string> MenuQuestOrder();   // the Quests tab's rows: main, side, done
    // the world map (app_map.cpp): what he has seen of each world, its parchment picture, the Map tab's view, his own marker, the places found
    std::map<std::string, WorldMapData> worldMaps; Parchment mapPic; UiTex mapTex; bool mapDirty = true, mapDragging = false, mapOpenedFresh = true, ownMarkerOn = false; double mapBuiltAt = -10, mapZoom = 4;
    struct MapXZ { double x = 0, y = 0; } mapCenter, ownMarker; std::string ownMarkerWorld; std::set<std::string> placesFound; int menuTabWas = -1;
    bool MapColumnAt(int x, int z, MapColumn& c); void MapExploreStep(); void MapBuildPicture(); void MapPictureStep(); void MapUploadPicture(); ParchmentJob mapJob; std::string mapPicWorld, mapJobWorld;   // (whose map is shown, whose is being drawn)
    void MenuMap(ImDrawList* dl, const uik::MenuSpace& m, ImVec2 mouse, bool& click, bool& rclick);
    std::vector<uint8_t> MapSaveBytes() const; void MapLoadBytes(const std::vector<uint8_t>& b);
    // the hero in the Inventory tab (app_menuhero.cpp): his picture, asked for this frame, its size; how he is turned; what he wore when it was last drawn
    ComPtr<ID3D11RenderTargetView> menuHeroRTV; ComPtr<ID3D11ShaderResourceView> menuHeroSRV; ComPtr<ID3D11DepthStencilView> menuHeroDSV; int menuHeroPxW = 0, menuHeroPxH = 0; ImVec2 menuHeroWant{ 0, 0 };
    bool menuHeroOn = false, menuHeroDrag = false; float menuHeroYaw = 0.35f; std::string menuHeroWorn; HeroState menuHeroSt; ModelGpu menuHeroGpu;
    bool MenuHeroDraw(ImDrawList* dl, const uik::MenuSpace& m, ImVec2 mouse); void RenderMenuHero(float dt);
    bool menuHeroFree = false; PictureCamera menuHeroCam;   // (the character creator: its own camera)
    // the difficulty (app_difficulty.cpp; difficulty.h): the journey's; its screen: the level under the pointer, how often it was asked (3: gone)
    int journeyHard = kNormal, flowHard = kNormal, flowAsk = 0, flowAskYes = 0; float flowAskT = 0, hardFade = 0, eyeX = 1249, eyeY = 440, eyeS = 0.8f, hardBars[4] = { 1, 1, 1, 1 }; bool menuFoeOn = false, journeyFell = false; int foeFor = -1; double foeFade = 0; std::vector<double> foePose, foeFrom;
    void DifficultyDraw(ImDrawList* dl, const uik::MenuSpace& m, float dt, float a, ImVec2 mouse, bool click); bool DifficultyKey(WPARAM k, bool repeat); void DifficultyBegin(); bool RenderMenuFoe(float w, float h, float dt); const EnemyDef* DifficultyFoe() const; void JourneyFell(); void JourneyOver();
    void DrawHeroPicture(ID3D11RenderTargetView* rtv, ID3D11DepthStencilView* dsv, float x, float w, float h, const PictureCamera& cam, const std::vector<std::pair<WorldObject, const ModelGpu*>>& what);
    // the character creator (app_creator.cpp; keeperlook.h): the keeper's look now, his head in small pictures (hair styles, the journeys)
    KeeperLook keeper, flowLook; int flowRow = 0; bool flowClose = false, flowTurnDrag = false; float flowYaw = -0.42f, flowYawTo = -0.42f, flowNear = 0; int flowBagFor = -1;
    bool gearShow = false; bool Dressed() const { return playMode || gearShow || titleWorldOn || flow == TitleStep::Creator; } const KeeperLook& KeeperNow() const { return flow == TitleStep::Creator ? flowLook : keeper; }
    struct HeadShot { KeeperLook look; float yaw = 0; }; std::vector<HeadShot> headWant; std::string headKey; int headN = 0; bool headOn = false; std::vector<ModelGpu> headGpu; std::map<std::string, ComPtr<ID3D11ShaderResourceView>> keeperSkins;
    ComPtr<ID3D11RenderTargetView> headRTV; ComPtr<ID3D11ShaderResourceView> headSRV; ComPtr<ID3D11DepthStencilView> headDSV;
    ComPtr<ID3D11ShaderResourceView> KeeperSkin(const KeeperLook& k); void RenderHeads(); void CreatorOpen(); void CreatorPick(int row, int v); int CreatorCount(int row) const; int CreatorAt(int row) const; void CreatorBegin(); void CreatorRandom(); bool CreatorKey(WPARAM k, bool repeat); void CreatorDraw(ImDrawList* dl, const uik::MenuSpace& m, float dt, float a, ImVec2 mouse, bool click, bool moved);
    // spells and the magic wheel (app_spells.cpp)
    SpellBook spellBook; SpellKnowledge spellsKnown; bool spellsWin = false, wheelOn = false, castPrev = false, wheelForce = false; int spellSel = 0, wheelSel = -1;
    float wheelAmt = 0, spellCool = 0, wardLeft = 0, lightLeft = 0, manaWait = 0; uint32_t lightTint = 0xF6E3B0; ImVec2 wheelAim{ 0, 0 };
    void LoadSpells(); void SaveSpells(); void UpdateWheel(double dt); float WheelTimeScale() const; void SpellsStep(double dt); void CastReadied();
    CastClips castClips; CastState heroCast; std::string heroCastSpell; float heroCastPower = 0; void SpellFire(const SpellDef& d, float power);   // (Lorey's v27 casts: the spell goes on the clip's frame)
    void MagicWheel(ImDrawList* dl); void SpellGlyph(ImDrawList* dl, int icon, ImVec2 c, float r, ImU32 cl, float th); void SpellsWindow();
    // the one skill tree (app_web.cpp; skillweb.h)
    SkillWeb skillWeb; WebProgress webProg; std::map<std::string, float> webFx; int webSel = -1, webBowWas = -1; float webZoom = 0.6f, webDragged = 0; ImVec2 webMid{ 0, 0 }; bool webDrag = false, webParryWas = false, webParryMet = false;
    float afterParryT = 0, afterRollT = 0, afterSpellT = 0, afterSwapT = 0, afterBladeT = 0, heroSwingMul = 1, heroSinceRoll = 9, heroPace = 1; std::string heroSwingSpell; bool heroGuardBroke = false, heroRollCut = false, heroRollAtk = false; int heroSlamSeen = -1;   // (what the next cut or spell gains, seconds left; an attack asked for in a roll)
    void LoadSkillWeb(); void WebBegin(const std::string& talent); void WebAll(); void WebChanged(); bool Learned(const char* what) const; void HeroLearnedMoves(CombatClips& c, bool two) const; float HeroLoad() const; void HeroSwingBegins();
    float HeroHitExtra(Move mv, bool two, bool behind, bool stunned, float& stag) const; void HeroHitLands(Move mv, const WorldObject* o, V3 at); void SpellTouch(const SpellDef& sd, const WorldObject& o, V3 at); void HeroFinished(); void WebStep(double dt);
    bool WebMayLight() const; void WebLight(); void WebConfirm(); void WebView(bool whole); void MenuWeb(ImDrawList* dl, const uik::MenuSpace& m, ImVec2 mouse, bool& click); bool MenuWebKey(WPARAM k, bool repeat);
    // the skill trees (app_skills.cpp)
    SkillTrees skillTrees; SkillProgress skillProg, skEdProg, skEdAll; int menuTree = 0, skEdTree = 0; std::string menuSkill, skEdSel, skEdLink; bool skillsWin = false, skEdTest = false, skEdDrag = false, skEdMoved = false;
    void LoadSkillTrees(); void SaveSkillTrees(); void SkillTreeDraw(ImDrawList* dl, ImVec2 o, float z, int tree, const SkillProgress& p, const std::string& sel, const std::string& hover, float fa);
    std::string SkillTreeHit(ImVec2 local, int tree) const; void SkillsStep(); float SkillFx(const char* name) const; void SkillUse(const std::string& kind, float times = 1);
    std::vector<const SkillDef*> MenuTreeSkills() const; void MenuSkillAdd(); void MenuSkillsLeave(); void MenuSkills(ImDrawList* dl, const uik::MenuSpace& m, ImVec2 mouse, bool& click); bool MenuSkillsKey(WPARAM k, bool repeat); void SkillTreesWindow();
    // the menu's System tab (app_system.cpp)
    enum class SysBtn { Save, Options, Title, Quit, Difficulty, Resume, Report }; void MenuSysReport(); int menuSys = 0, menuSysAsk = -1; int64_t journeySavedAt = 0;
    std::vector<SysBtn> MenuSystemButtons() const; void MenuSystemChoose(int i); bool MenuSystemKey(WPARAM k, bool repeat); void MenuSystem(ImDrawList* dl, const uik::MenuSpace& m, ImVec2 mouse, bool& click);
    void UpdatePlayRules();   // the rules he plays by now: the Player window's (game.txt), with what he wears added
    void OpenOptions(); void CloseOptions(); void OptionsApply(); void OptionsKey(WPARAM k, bool repeat); void OptionsAsk(int i); void OptionsRebindPoll(); void OptionsFrame(float dt, ImDrawList* inMenu = nullptr, const uik::MenuSpace* ms = nullptr);
    int openStep = -1; float openT = 0, openOut = -1, savingT = 0; bool openSeen = false, openingShown = false;   // the notes before the title (0 - 2, -1: over), since when, going since; the saving symbol's time left
    bool OpeningSeen(); void OpeningKey(); void OpeningFrame(float dt); void SavingSign(float dt);
    void OpenTitle(bool fromEditor); void CloseTitle(); void TitleFrame(float dt); void TitleKey(WPARAM k, bool repeat); void TitleChoose(int i);
    bool TitleArtReady(); void TitleUpload(ID3D11Texture2D* t, const Rgba& img); void TitleMusicStart(float from); void TitleMusicStop(); void TitleBlackFade(float dt);
    std::string TitleFontFile(); std::string TitleMusicFile(); bool TitleSeen(); void MarkTitleSeen();
    bool TitleHasSave();
    // New Game's and Continue's screens (app_titleflow.cpp): brightness, the keeper's name, his talent; the file select; the journeys' saves
    enum class TitleStep { None, Brightness, Creator, Naming, Difficulty, Files };
    TitleStep flow = TitleStep::None; bool flowLeaving = false; float flowT = 0; int flowBright = 50, flowGrid = 0, flowTalent = 0, flowFile = 0, flowDeleteAsk = -1, flowNewSlot = -1, flowGo = -1;
    std::string flowName; std::array<SaveGame, kSaveSlots> flowSaves; std::array<UiTex, kSaveSlots> flowSavePics;
    int journeySlot = -1; std::string heroName, heroTalentName; double playedSecs = 0;
    std::vector<std::string> loadTips; int loadTip = 0; ID3D11ShaderResourceView* fogNoise = nullptr;
    void FlowOpen(TitleStep f); void FlowNewGame(int slot); void FlowBurn(bool newGame, int loadSlot); void FlowAfterStart(); bool FlowKey(WPARAM k, bool repeat); void FlowTop(ImDrawList* dl, const uik::MenuSpace& m, const char* above, const char* title, float a); std::vector<std::vector<std::array<int, 3>>> flowShapes; void FlowBrighter(ImDrawList* dl, const char* pic, ImVec2 c, float s, float by); void FlowDraw(ImDrawList* dl, float dt);
    void FlowReadSlots(); void SaveJourney(const char* why); bool LoadJourney(int slot); void StartJourney(); std::string RegionName() const;
    void UiLoadTex(const std::string& path, UiTex& t); void DrawLoadingLook(ImDrawList* dl, float vx, float vy, float cw, float ch); void TitleRebuild();
    void PickFinisherData();                     // a file dialog: copies the chosen finishers JSON into the project folder, then reads it
    bool ReimportModel(const std::string& name); // a newer file for an imported model, keeping its name (the hero's body: Lorey's next version)
    float finFlash = 0, finCamW = 0, finCamFov = 46; V3 finCamEye{ 0, 0, 0 }, finCamFwd{ 0, 0, 1 };   // a finisher's white flash; its camera and how much of it is used (blends in and out)
    void FinisherCamera(V3& eye, V3& fwd, float& fov);
    struct BloodDrop { V3 pos, vel; float life, size; bool stuck; };
    std::vector<BloodDrop> blood;   // blood from the finishers (Lorey's events): drops that fly, land and fade
    void SpawnBlood(V3 at, V3 vel, int count, double spread); void FinisherBlood(const FinisherDef& fd, const MeshModel& m, const std::vector<double>& pose, const WorldObject& at, const FinisherRun& run);
    void UpdateDummies(double dt); void DrawDummy(const WorldObject& o, int pass); void DummyHud(ImDrawList* dl); bool StartFinisher();
    bool heroFinKeyPrev = false, bladeWarned = false, finisherNoDataSaid = false;
    bool placingDummy = false;   // placing a training dummy (the hero's body model as a Dummy object)
    CombatClips combatClips; CombatState heroCombat;   // sword and shield (combat.h): the stance, attacks, block, parry, bash
    bool heroKeyAttack = false, heroKeyBlock = false, heroKeyParry = false, heroKeyBash = false;   // this frame's combat keys (HeroControls -> UpdateBody)
    bool HeroTwoHanded() const; HeadLook heroHead; void HeroLooks(const MeshModel& m, std::vector<double>& pose, double dt); V3 FoeFace(const WorldObject& o) const;   // where his head turns
    StairClips stairClips; StairSpot heroStair; double heroDrawnY = 0, heroLift = 0; bool heroGuardJumps = false; double heroSink = 0;   // (how far below his box he is drawn: slopes)
    double heroStepVel = 0; bool heroStepOn = false, heroCarried = false; float heroWalkedT = 9; bool heroWinded = false; bool heroKeyLower = false;   // (v34) a greatsword; an attack carrying him ahead (blocks/s); out of breath; the bow let down
    double HeroStepLimit(double want) const;   // how far an attack may carry him: up to a target, never off an edge
    bool HeroArmed(WeaponKind k) const;   // he carries that kind and it is drawn (in his hand)   // drawing his weapons and putting them away (weapons.h); how long since he last fought
    LanternSwing heroSwing; WorldObject heroLantern; bool heroLanternOn = false; V3 heroLanternMid{ 0, 0, 0 }; void LanternStep(const MeshModel& m, const std::vector<double>& pose, const WorldObject& at, const std::vector<char>* ikOn, const std::vector<MeshReach>* reach, double dt); void LanternUI(bool& ch); void MakeShrine(WorldObject& o); void LanternGlows(const std::string& model);   // the lantern at his hip (app_lantern.cpp)
    std::vector<WorldObject> heroWeapons;   // in play: the weapons he carries, where they are this frame (drawn with his body)
    bool ViewerWeapon(const std::vector<double>& pose, WorldObject& wo, const MeshModel*& wm, const WeaponDef*& wd);   // the weapon being placed, on the hero in the viewer
    void WeaponsTab();
    float viewerYaw = 0.6f, viewerPitch = 0.35f, viewerDist = 8; ImVec2 viewerWant{ 0, 0 }; int viewerW = 0, viewerH = 0; V3 viewerEye{ 0, 0, 0 }; XMMATRIX viewerVP = XMMatrixIdentity();
    ComPtr<ID3D11RenderTargetView> viewerRTV; ComPtr<ID3D11ShaderResourceView> viewerSRV; ComPtr<ID3D11DepthStencilView> viewerDSV;
    ComPtr<ID3D11VertexShader> vsPreview; ComPtr<ID3D11PixelShader> psPreview; ComPtr<ID3D11Buffer> cbPreview;
    ComPtr<ID3D11BlendState> bsNoColor; ComPtr<ID3D11Buffer> cbVisor;   // (cbVisor: the picture's look over the world - b6 in post.hlsl)
    std::vector<WorldObject> objects; uint32_t nextObjId = 1;
    std::string placing, selModel, newModelName; double placeYaw = 0, placeScale = 1; int movingObj = -1, dupFrom = -1; bool replaceWithObject = true;
    I3 selA{ 0, 0, 0 }, selB{ 0, 0, 0 }; int selStage = 0; BlockModel clipboard; bool hasClip = false;   // selection box (tool 2)
    // ---- tools (T): a second hotbar with editing tools; slot 1 is the terrain brush
    bool toolMode = false, brushMenu = false; int toolSel = 0;
    BrushSettings brush; BlockId brushMat = 0;    // 0: the block in the block hotbar
    BrushStroke stroke; bool stroking = false; BrushOp strokeOp = BrushOp::Raise; int strokeY = 0; double dabCool = 0; uint32_t strokeSeed = 1;
    bool toolValid = false; Hit toolHit{};
    Sel sel = Sel::World; int selIndex = 0;
    int assetKind = 0; std::string assetCat, assetSearch; float assetSize = 64;   // asset browser: 0 blocks, 1 textures, 2 shapes
    bool resetLayout = false, showZones = true, captureNext = false, focusView = false, focusAssets = false;
    bool plainView = false;                       // screenshots: just the 3D picture, no editor around it
    GameSettings game; std::string gamePath;
    bool playMode = false; PlayState play; Player editCam; V3 playSpawn{}; double playYaw = 0;
    bool EditorView() const { return screen == Screen::Game && !playMode && !plainView && !bench.on && !bench.loading; }   // (the benchmark measures the game: no editor around it)
    // the editor: which objects really changed since the frame before (moved, turned, sized, swapped, added, removed) - only the shadows
    // near them are drawn again (it used to redraw every lamp's moving things every 8th frame, and every object into the sun's maps every frame)
    std::unordered_map<uint32_t, std::pair<uint64_t, V3>> edObjSig; std::vector<std::pair<V3, double>> edChanged;
    void TrackEditorChanges();
    std::string newName = "New World"; int newType = 0; std::string deleteAsk, renameFrom;
    std::string projectDir; std::vector<ProjectEntry> projects; int projSel = 0; std::string newProjName; int newWorldType = 0;
    double dayCarry = 0; std::function<void()> pending;                // a big change (open a project or world) done at the start of the next frame, not in the middle of drawing
    std::vector<std::string> worldList;

    // ================================================================== setup
    void Init();
    void MakeBackbuffer() { ComPtr<ID3D11Texture2D> bb; HR(swap->GetBuffer(0, IID_PPV_ARGS(&bb))); backRTV.Reset(); HR(dev->CreateRenderTargetView(bb.Get(), nullptr, &backRTV)); }
    // everything the 3D picture needs, at its size (rw x rh): the whole window when playing, the viewport panel in the editor
    void MakeTargets();
    static constexpr float SUN_CASTER_MARGIN = 64;   // (blocks past a sun shadow map's own range that may still cast into it: tall trees, hills - at most)
    float sunCasterMargin = SUN_CASTER_MARGIN;       // (this frame's: by the sun's height)
    static constexpr int CASCADES = 4; bool cascLogged = false;
    ComPtr<ID3D11DepthStencilView> cascDSV[CASCADES];
    void MakeShadowMap(int size);
    bool fsOn = false; RECT fsWindowed{};   // fullscreen (Options > Graphics): borderless over the monitor the window is on
    void ApplyFullscreen();
    void OnResize();
    // ---- materials per texture (shiny, metal, glowing, bumps, coat): a table the block shaders read by texture layer
    // emission maps (see UploadTextures): per texture layer, and per model
    struct EmitInfo { bool on = false; V3 col{ 0, 0, 0 }; };   // col: the average glowing colour (linear)
    std::vector<EmitInfo> emitInfo; ComPtr<ID3D11ShaderResourceView> emitArray; bool emissionDirty = false;
    struct ModelEmit { bool on = false; V3 col{ 0, 0, 0 }; ComPtr<ID3D11ShaderResourceView> srv; };
    std::map<std::string, ModelEmit> modelEmit;
    ComPtr<ID3D11Buffer> cbMeshMat;   // the material of the model being drawn (b4)
    struct alignas(16) MeshMatCB { float mm0[4], mm1[4], fs0[4], fsTint[4], gdir[3][4], gcol[3][4]; };
    std::map<std::string, ComPtr<ID3D11ShaderResourceView>> shinePics;   // fake shine pictures and masks (the project's "shine" folder), loaded once
    std::string ShineDir() const { return projectDir + "/shine"; }
    ID3D11ShaderResourceView* ShinePic(const std::string& file);
    void UnbindModelMat() { MeshMatCB z{}; ctx->UpdateSubresource(cbMeshMat.Get(), 0, nullptr, &z, 0, 0); ctx->PSSetShaderResources(125, 1, meshMatSRV.GetAddressOf()); }
    static std::string ModelMatKey(const std::string& model) { return "model:" + model; }
    // binds a model's own picture (if it is an imported one) and its material
    const ModelEmit& ModelEmitOf(const std::string& model);
    // ---- glow animations (src/game/glowanim.h): the clock (the block shader gets the same), objects, the arm cannon, lamp blocks
    double GlowTime() const { return std::fmod(animTime, 3600.0); }
    GlowAnimSettings ObjGlowAnim(const WorldObject& o) const { return o.ownGlow ? o.glowAnim : materials.of(ModelMatKey(o.model)).anim; }
    float ObjGlow(const WorldObject& o) const { return glowAt(ObjGlowAnim(o), GlowTime(), o.id) * SceneTorch(o.pos) * TitleLampOf(o.id) * (deathDark && &o == &heroLantern ? 0.f : 1.f); }
    double weapShotAt = -99;   // (animTime) the last shot: the cannon's glow flashes
    GlowAnimSettings BlockGlowAnim(const BlockDef& d) const;
    bool GlowAnimUI(const char* id, GlowAnimSettings& a);
    void BindModelTex(const ModelGpu& g, const std::string& model, float glowNow = 1);
    bool MaterialSliders(TexMaterial& m, const std::string& key = "");
    // fake shine: painted-on glints (like Metroid Prime's arm cannon), for models
    void PicCombo(const char* id, std::string& file, const char* none, const char* pickTitle);
    void FakeShineUI(TexMaterial& m);
    // a model's material (the same everywhere it is used: objects, HUD parts, cannons, missiles)
    void ModelMaterialUI(const std::string& model, bool openFirst = false);
    Materials materials; bool matsDirty = true; ComPtr<ID3D11Buffer> matBuf; ComPtr<ID3D11ShaderResourceView> matSRV; size_t matCount = 0;
    bool selectTexturesTab = false;
    std::string matTex;   // the texture picked in Blocks & textures (its material shows next to the list)
    void SaveMaterials() { if (!projectDir.empty()) saveMaterials(projectDir + "/materials.txt", materials); matsDirty = true; }
    void BindMaterials();
    // the material of one texture (Blocks & textures > Textures, next to the list)
    void MaterialPanel(const std::string& name);
    // ---- emission maps: a picture per texture (or model) of what glows, in the project's "emission" folder
    std::string EmissionDir() const { return projectDir + "/emission"; }
    std::string EmitFileFor(const std::string& key);
    static EmitInfo EmitAverage(const std::vector<uint8_t>& rgba);
    ComPtr<ID3D11ShaderResourceView> MakeArray(const std::vector<std::vector<uint8_t>>& px, int S);
    static std::vector<uint8_t> ScaleNearest(const std::vector<uint8_t>& src, int w, int h, int S);
    void UploadTextures();
    static int Threads() { return (int)std::max(2u, std::thread::hardware_concurrency()) - 1; }
    // Every change to blocks or textures goes through here: the mesh threads read the registry, so they pause,
    // then the textures are re-uploaded and every loaded chunk is rebuilt with the new look.
    void ApplyEmissionLights();
    template <class F> void ChangeBlocks(F fn) {
        if (workers) workers->stop();
        if (ambBusy) { ambFut.wait(); }   // (an ambient light's fill reads the blocks' kinds)
        fn(); reg.resolve(); UploadTextures(); ApplyEmissionLights(); modelEmit.clear(); ghostKey = 0xFFFFFFFFu;
        if (world) world->recountEmitters();   // a block may glow (or stop glowing) now
        if (workers) workers->start(Threads());
        if (world) { latestSeq.clear(); for (auto& kv : world->chunks) world->dirty.insert(kv.first); }
        for (auto& h : hotbar) if (h != AIR && !reg.has(h)) h = AIR;
    }
    void PollTextures(double dt);
    std::vector<std::string> PickImages();
    void OnDrop(HDROP d);
    void Style();

    // ================================================================== worlds
    std::string WorldsDir() { std::string d = projectDir + "/worlds"; std::error_code ec; if (!gameOnly) fs::create_directories(fs::u8path(d), ec); return d; }
    void RefreshWorlds();
    void Toast(const std::string& s) { toast = s; toastT = 3.5; LogI("On screen: " + s); }
    // the running log (app_log.cpp)
    std::vector<std::pair<const char*, std::chrono::steady_clock::time_point>> frameMarks; std::chrono::steady_clock::time_point logFrameEnd{}, logTenAt{}; double logWorst = 0, logSum = 0, logSlowAt = -9; int logFrames = 0, logSlowMore = 0, logSunWhole = 0, logSunSwaps = 0; bool logWin = false, logAll = false; std::string logFind; uint64_t logSeen = 0; std::deque<mc::LogEntry> logLines;
    void LogStart(); void LogSettings(); void StateWatch(); void FrameLog(std::chrono::steady_clock::time_point began); std::string FrameSteps(size_t most) const; void LogWindow();
    void CreateWorld(std::string name, int type);
    void OpenWorld(const std::string& folder);
    void SaveWorld();
    void CloseWorld();
    std::string CurrentWorld() const { return world ? fs::path(worldDir).filename().string() : ""; }
    void RenameWorld(const std::string& from, const std::string& to);
    void DeleteWorld(const std::string& folder);

    // ================================================================== input
    void Capture(bool on);
    bool Playing() const;
    // ZS-Engine (Zelda Souls): the engine for a third-person action RPG, made from PRIMEngine - the Metroid parts are gone (the HUD, menus,
    // screens, the map, enemies, cutscenes come back rebuilt for it)
    static constexpr const char* kEngineName = "E1-Engine";
    static constexpr bool kE1 = true;   // the mech game: the fantasy game's windows and menus stay out of sight (their code is still here, shared)
    static inline const ReplayFrame* replayHeld = nullptr;   // a replay playing back: the keys it held now (instead of the keyboard and mouse)
    static bool Down(int vk) { if (replayHeld) return replayHeld->held(vk); return (GetAsyncKeyState(vk) & 0x8000) != 0; }
    bool ActDown(Act a) const { return settings.keys.down(a, &App::Down) || PadActDown(a); }   // the player's keys and controller (Options > Controls)
    // controllers (app_gamepad.cpp, through SDL3)
    PadState pad, padPrev; PadMenuNav padNav; void* padDev = nullptr; bool padOk = false, padLast = false;   // (padLast: the controller was used last - its buttons are shown)
    void PadInit(); void PadShutdown(); void PadPoll(float dt); bool PadActDown(Act a) const; void PadMove(Controls& c, double dt); void PadMenuStep(float dt);
    bool actPrev[(int)Act::COUNT] = {}; ULONGLONG keysQuiet = 0;
    void PlayKeys();
    // ---- setting a key (Options > Controls): the next key or mouse button pressed
    int bindCapture = -1; bool capSnap[256] = {};   // action * 2 + slot
    void StartBindCapture(int act, int slot) { bindCapture = act * 2 + slot; for (int vk = 1; vk < 256; vk++) capSnap[vk] = Down(vk); }
    void PollBindCapture();
    std::string KeyLabel(int vk) const;
    void OnKey(WPARAM k, bool repeat);
    void OnWheel(int delta);

    // ================================================================== game update
    void UpdateGame(double dt);
    // ---- panel layout helpers: everything fits the width of whatever panel it is in
    // a property row: the label on the left (cut short with "..." when narrow, full text on hover), the field fills the rest
    void Prop(const char* label);
    // grey text that wraps at the panel's edge
    void Hint(const char* fmt, ...);
    // put the next item on this line only if it still fits (buttons wrap to the next line in narrow panels)
    void Flow(float nextWidth);
    float ButtonW(const char* label, bool compact = false);
    bool FlowButton(const char* label, bool compact = false) { Flow(ButtonW(label, compact)); return compact ? ImGui::SmallButton(label) : ImGui::Button(label); }
    float Cols(int n) { float sp = ImGui::GetStyle().ItemSpacing.x; return std::floor((ImGui::GetContentRegionAvail().x - sp * (n - 1)) / n); }   // width of n buttons side by side

    // ---- imported models (G2 attempt 2)
    struct FrameRef { bool ok = false; ModelFrame f; explicit operator bool() const { return ok; } const ModelFrame* operator->() const { return &f; } const ModelFrame& operator*() const { return f; } };
    FrameRef ModelNamed(const std::string& n) const;
    FrameRef ModelOf(const WorldObject& o) const { return ModelNamed(o.model); }
    bool IsMesh(const std::string& n) const { return meshModels.count(n) > 0; }
    std::vector<std::string> AllModelNames() const;
    std::string UniqueModelName(const std::string& base) const;
    std::string MeshPath(const std::string& n) const;
    void LoadMeshModels();
    void SaveMesh(const MeshModel& m) { m.save(MeshPath(m.name)); }
    bool ImportModelFile(const std::string& path);
    std::vector<std::string> PickModels();
    void ImportModelsDialog() { for (auto& f : PickModels()) ImportModelFile(f); }
    void BuildMeshGpu(ModelGpu& g, const MeshModel& m);
    void UploadMeshVerts(ModelGpu& g, const MeshModel& m, const std::vector<MeshVert>& verts, int look = -1);   // look: which hair style shows (1-based, 0 none; -1 the file's own)
    int HeroLook(const MeshModel& m) const;   // his hair style: the one picked (Player window), none under a helmet
    // ---- the 3D viewer: the model on a floor grid next to the hero, to see how big it is
    void ViewerProject(const XMMATRIX& vp, V3 eye, ImVec2 o, ImVec2 sz, V3 p, ImVec2& out, bool& ok);
    void ModelViewer();
    void RenderViewer();

    // ================================================================== lights and particles (G2 attempt 5)
    struct PVtx { float pos[3], corner[2], col[4], info[4], vel[3]; };   // info: size, turn, shape, streak
    struct LightGpu { float pos[4], col[4], dir[4], ext[4]; };   // see LightData in block.hlsl
    struct alignas(16) ClusterCB { float c0[4], c1[4]; };
    static constexpr int CLX = 16, CLY = 9, CLZ = 24, CLN = CLX * CLY * CLZ, MAXLIGHTS = 1024, CLMAX = 96, HUDLIGHTS = 64, LSH = 512;
    static constexpr float CL_NEAR = 0.5f, CL_FAR = 1000.f;
    size_t clusterIdxCap = 0;   // (the boxes' light lists all together: grows when many lights reach far)
    ComPtr<ID3D11Buffer> lightBuf, clusterBuf, clusterIdxBuf, lshVPBuf, hudLightBuf, cbCluster; ComPtr<ID3D11ShaderResourceView> lightSRV, clusterSRV, clusterIdxSRV, lshVPSRV, hudLightSRV;
    static constexpr int LSH_MAX = 128;   // lights with shadow maps at most
    ComPtr<ID3D11Texture2D> lshTex; std::vector<ComPtr<ID3D11DepthStencilView>> lshDSV; ComPtr<ID3D11ShaderResourceView> lshSRV; int lshCount = -1, lshRes = 0;   // their maps: 6 sides each
    ComPtr<ID3D11Texture2D> lshStatic; std::vector<ComPtr<ID3D11DepthStencilView>> lshStaticDSV;   // ... and each one's blocks only, baked once (what moves is added on a copy of it)
    size_t vramBytes = 0; int shadowPart = 0;   // shadowPart: drawing a lamp's map: 0 everything, 1 only what stays (blocks, props), 2 only what moves
    // a light keeps its map (its slot) while it stays in reach, and the map is only drawn again when something near it moves or changes
    double lshMsPerFace = 0;   // how long a lamp shadow side takes the processor to draw (measured, smoothed): the per-frame budget follows it
    std::map<uint32_t, V3> platShadowAt;   // where each platform was last frame (moving: its lamps' shadows follow)
    std::vector<LshSlot> lshSlots;   /* (LshSlot: shadowplan.h) */ std::vector<std::pair<V3, double>> lshMovers; std::vector<V3> meshesChanged;   // (hadMover: drawn with something moving near it - once more after it has gone, else its last shadow stays burned in)
    ComPtr<ID3D11Texture2D> occTex; ComPtr<ID3D11DepthStencilView> occDSV; ComPtr<ID3D11ShaderResourceView> occSRV;   // the roofs map (true darkness)
    XMMATRIX occBase = XMMatrixIdentity(); V3 occCam{ 0, 0, 0 }; int occAge = 1000; float camOpen = 1; bool lightShadowPass = false;
    std::vector<LightGpu> frameLights; int frameLightCount = 0;
    struct ShadowCaster { V3 rel; double range; int type; V3 dir; double cosCone; int slot; float nearZ = 0.05f; bool render = false; bool redoStatic = false; uint32_t owner = 0; V3 at{ 0, 0, 0 }; };   // render: its map is drawn this frame   // nearZ: a lamp block's view starts outside its own block
    std::vector<ShadowCaster> casters; XMFLOAT4X4 lshVP[LSH_MAX * 6];
    struct LampProxy { V3 p; double range; V3 col; float nearZ = 0.9f; V3 half{ 0, 0, 0 }; V3 eye{ 0, 0, 0 }; GlowAnimSettings anim; uint32_t seed = 0; int clear = 0; };   // clear: its free sides (shadowplan.h)   // anim: its blocks' glow animation (the light goes with it)   // nearZ: a lamp block's shadow view starts this far out (outside its own block); half: a glowing box (its surface shines); eye: where its shadow view is
    struct LampClear { uint64_t sig = 0; int bits = 0; I3 hi{ 0, 0, 0 }; bool front = false; V3 eye{ 0, 0, 0 }; }; std::unordered_map<I3, LampClear, I3Hash> lampClear; std::vector<LampProxy> lampProxies, realLamps; V3 lampScanAt{ 1e9, 0, 0 }; double lampScanAge = 99; int lampDropNow = -1;
    void Upload(ID3D11Buffer* b, const void* data, size_t bytes);
    ComPtr<ID3D11Buffer> MakeStructured(UINT count, UINT stride, ComPtr<ID3D11ShaderResourceView>& srv);
    void MakeLightResources();
    void EnsureLightShadowMaps();
    // the real lamp blocks in these chunks as lights: lamps of one colour side by side merged into glowing boxes (mergeMany: very many become fewer point lights)
    struct LampOne { V3 p; int lv[3]; bool out; int x, y, z; V3 eye; BlockId type = AIR; };
    struct LampChunk { uint64_t sig = 0; bool have = false; std::vector<LampOne> list; };
    std::unordered_map<I3, LampChunk, I3Hash> lampCache;   // each chunk's real lamps, until it (or a neighbour) changes
    std::vector<LampProxy> RealLampLights(I3 k0, I3 k1, bool mergeMany);
    // glowing blocks near you as lights too - only for objects, models, enemies and the HUD (blocks get theirs from the mesher)
    void UpdateLampProxies(double dt);
    void UpdateCamOpen(double dt);
    // ---- the blocks around you on the graphics card, for reflection rays (voxel ray tracing): 256 x 96 x 256 blocks, a
    // wrapping 3D texture of palette numbers (only chunks that changed or came into range are sent, nearest first)
    static constexpr int VCX = 16, VCY = 6, VCZ = 16;   // (shaders/block.hlsl VOXN: the same)
    struct VoxGpuType { uint32_t faces[4]; uint32_t info[4]; uint32_t form[16]; };   // form: slopes, slabs, stairs: their real form (ShapeCells)
    ComPtr<ID3D11Texture3D> voxTex; ComPtr<ID3D11ShaderResourceView> voxSRV; ComPtr<ID3D11Buffer> voxPalBuf; ComPtr<ID3D11ShaderResourceView> voxPalSRV; size_t voxPalCap = 0; bool voxPalDirty = true;
    std::unordered_map<BlockId, uint16_t> voxIdx; std::vector<VoxGpuType> voxPal;
    struct VoxSlot { I3 key{ INT32_MIN, 0, 0 }; uint32_t ver = 0xFFFFFFFFu; };
    std::vector<VoxSlot> voxSlots; I3 voxC0{ 0, 0, 0 }; bool voxReady = false;
    // beside it, 4 x 4 x 4 blocks to a cell: 1 where all 64 are empty (the ray walks skip the reading there). 1 = empty, so the map missing
    // (reads 0) only means no skipping - never a ray that walks through walls
    static constexpr int VOXG = 4;
    ComPtr<ID3D11Texture3D> voxEmptyTex; ComPtr<ID3D11ShaderResourceView> voxEmptySRV;
    uint16_t VoxIndex(BlockId b);
    // ---- objects in reflection rays: a 32 x 32 x 32 voxel copy of each model (its colours), up to 64 models, and where
    // the nearest objects are (as a transform from camera-relative positions into their copy)
    struct ObjVoxGpu { float r0[4], r1[4], r2[4], info[4]; };
    ComPtr<ID3D11Texture3D> brickTex; ComPtr<ID3D11ShaderResourceView> brickSRV; ComPtr<ID3D11Buffer> objVoxBuf; ComPtr<ID3D11ShaderResourceView> objVoxSRV;
    std::map<std::string, int> brickOf; std::vector<std::string> brickModel; std::vector<double> brickUsed; int objVoxCount = 0;
    std::map<int, V3> layerColor;
    V3 LayerColor(int L);
    int BrickFor(const std::string& model); int BrickPut(const std::string& model, const ModelBrick& k); void BrickStep(double ms); ModelBrick brickJob; std::string brickJobFor;
    // one thing for the reflection rays: drawn as world = pos + [ax ay az] (L - pivot), so L = pivot + [ax ay az]^-1 (world - pos), and its copy is L / size
    bool VoxAxes(std::vector<ObjVoxGpu>& out, const std::string& model, V3 pos, V3 ax, V3 ay, V3 az);
    bool VoxObject(std::vector<ObjVoxGpu>& out, const WorldObject& o);
    void UpdateObjectVoxels();
    void ResetVoxels();
    void UpdateVoxels();
    // ---- the shiny floor (or water) near you, reflected exactly: the height with the most shiny tops (water, polished
    // blocks, wet ground in the rain) in front of you; looked for a few times a second
    MirrorPlane floorPlane; bool floorWater = false, mirrorNarrow = true; ComPtr<ID3D11RasterizerState> rsCullFrontCut; double floorAge = 99; V3 floorAt{ 1e9, 0, 0 };
    MirrorPlane FloorMirror();
    // true darkness, block by block: sky light around you spreads like Minecraft's (15 under the open sky, one less per
    // block sideways or up, through anything that is not a full opaque block) - so it goes round corners and into cave
    // mouths but never through walls. Worked out on another thread when blocks change or you move far.
    static constexpr int SVX = 96, SVY = 64, SVZ = 96;
    struct SkyMask { const Chunk* ch = nullptr; uint32_t ver = 0; std::array<uint64_t, CS3 / 64> m{}; };   // which blocks of a chunk keep the sky out (made again only when it changed)
    std::unordered_map<I3, SkyMask, I3Hash> skyMasks; std::vector<uint8_t> skyLut;
    struct SkyVolJob { I3 origin; std::vector<uint8_t> solid, topOpen, out; std::vector<std::pair<I3, std::array<uint64_t, CS3 / 64>>> masks; };
    std::future<std::shared_ptr<SkyVolJob>> skyVolFuture; bool skyVolBusy = false, skyVolValid = false; I3 skyVolOrigin{ 0, 0, 0 };
    uint64_t skyVolSig = 0; int skyVolTick = 0;
    ComPtr<ID3D11Texture3D> skyVolTex; ComPtr<ID3D11ShaderResourceView> skyVolSRV; ComPtr<ID3D11SamplerState> sampSkyVol;
    std::unordered_map<BlockId, uint8_t> opaqueCache;
    bool BlocksSky(BlockId b);
    I3 SkyVolOriginFor(V3 c) const;
    uint64_t SkyVolSignature(I3 o) const;
    void UpdateSkyVolume();
    std::map<uint32_t, ParticleEmitter> emitters;     // the particle emitters placed in the world, by object id
    std::vector<ParticleEmitter> fx;                  // one-off effects (sparks where a shot hits, a finished trail ...)
    ComPtr<ID3D11VertexShader> vsParticle; ComPtr<ID3D11PixelShader> psParticle; ComPtr<ID3D11InputLayout> layoutParticle;
    ComPtr<ID3D11Buffer> vbParticles; UINT vbParticlesCap = 0; int particleCount = 0;
    static V3 ColorOf(uint32_t c) { return { ((c >> 16) & 255) / 255.0, ((c >> 8) & 255) / 255.0, (c & 255) / 255.0 }; }
    void MakeLight(WorldObject& o) { o.kind = ObjKind::Light; o.collide = Collide::None; if (o.folder == "Props") o.folder = "Lights"; }
    void MakeEmitter(WorldObject& o) { o.kind = ObjKind::Particles; o.collide = Collide::None; if (o.folder == "Props") o.folder = "Particles"; }
    V3 EmitterOrigin(const WorldObject& o) const { return { o.pos.x, o.pos.y + 0.3, o.pos.z }; }
    void SpawnFx(const ParticleSettings& s, V3 at, V3 dir, uint32_t tint = 0);
    void UpdateParticles(double dt);
    // every light that shines this frame: light objects (points, spots, strips), glowing models and emitters, shots,
    // glowing blocks near you (for objects only) - the most important first, up to 1024; a few of them get shadows
    void CollectLights(); V3 LightAt(const WorldObject& o) const; bool AroundLight(const WorldObject& o) const; void GivesLightInspector(WorldObject& o);
    uint32_t lightShadowOwner = 0; V3 lightShadowAt{ 0, 0, 0 }; bool wallLights = false;   // the light whose shadow map is being drawn; some light needs the blocks on the card (walls stop it)
    void SetClusterMode(bool clustered, int start, int count);
    void BindLightBuffers(bool hud);
    // sort the lights into the clusters (boxes of the view: 16 x 9 across the screen, 24 slices of distance)
    void PrepareLights(const FrameCB& fc);
    // all particles as quads: glowing ones added on top, soft ones (smoke) blended, back to front
    void DrawParticles();
    void LightInspector(WorldObject& o);
    void ParticleInspector(WorldObject& o);

    // ================================================================== pickups, checkpoints, teleporters, trigger zones (G2 attempt 4)
    PlayInventory inv; std::map<std::string, std::map<uint32_t, float>> takenByWorld;
    std::set<uint32_t> insideNow, firedOnce; uint32_t teleportLock = 0; double animTime = 0;
    std::string bigMsg; float bigMsgT = 0;
    std::string playStartWorld; Player startEditCam; bool travelling = false;
    static bool IsBuiltin(const std::string& n) { return !n.empty() && n[0] == '@'; }
    void AddBuiltins();
    // a new helper object: what it is follows from the built-in look it was placed with
    void ApplyPreset(WorldObject& o);
    std::string PresetName(const WorldObject& o) const;
    static bool Overlaps(const Box3& b, V3 f, double hw, double H, double grow);
    void Message(const std::string& t) { bigMsg = t; bigMsgT = 3.5f; if (!t.empty()) GameSnd(&PlayerSounds::message); }
    // the game's own sounds (Player > Sounds): messages, pickups ...
    void GameSnd(SoundSet PlayerSounds::* which, int cat = SND_MENUS, float vol = 1) { if (playMode) PlaySoundIn(cat, playerSounds.*which, vol); }
    // ================================================================== event cards (G3): "when ... only if ... do ..."
    std::vector<EventCard> events; EventRunner evRun;
    std::set<uint32_t> evHidden, evOff, evLocked, evHeld, evKick, touchNow; bool evSolids = false;
    std::map<int, double> evFlash;   // Play mode: when each card last ran (the panel lights it up)
    bool Hid(uint32_t id) const { return evHidden.count(id) || brkGone.count(id); }   // hidden by an event card, broken, or still inside something breakable
    bool Gone(const WorldObject& o) const { return (playMode || titleWorldOn) && Hid(o.id); }
    std::map<uint32_t, double> beaconLit; void BeaconsStep(double dt); void ZonesSave() { if (!worldDir.empty()) info.save(worldDir); }   // (lit in this world: how long ago, seconds) the dark zones tied to them lift
    bool BeaconField(EnvZone& z); void ZoneFromMap(const std::vector<MapPt>& pts); std::string BeaconName(uint32_t id) const; bool mapEdLink = false;
    bool SwitchedOff(const WorldObject& o) const { return playMode && (Hid(o.id) || evOff.count(o.id) || (o.kind == ObjKind::Beacon && !inv.has(o.id))); }   // (a beacon: until he lights it)
    std::set<uint32_t> brkGone;   // breakables broken now, and what is hidden in unbroken ones
    struct EvHost : EventHost {
        App& a; explicit EvHost(App& app) : a(app) {}
        bool hasKey(const std::string& n) override { return a.inv.keys.count(n) > 0; }
        int count(const std::string& n) override { auto it = a.inv.counts.find(n); return it == a.inv.counts.end() ? 0 : it->second; }
        float health() override { return a.play.health; }
        int place(const std::string& n) override { for (const WorldObject& o : a.objects) if (o.name == n) return a.ThingPlace(o); return 0; }
        void run(const EventDo& d) override { a.RunAction(d); }
    };
    void NoteFired() { for (int i = 0; i < (int)events.size(); i++) { int n = evRun.firedCount(i); if (n != evSeen[i]) { evSeen[i] = n; evFlash[i] = animTime; } } }
    std::map<int, int> evSeen;
    void Signal(When k, const std::string& subject, const std::string& also = "", float number = 0);
    // ---- what happened in each world (this play session, and in the save file): it stays that way when you come back
    std::map<std::string, WorldMemory> worldMem;
    WorldMemory CaptureMemory() const;
    void EvStart(bool keepFlags = false);
    void RunAction(const EventDo& d);
    void UpdateHelpers(double dt);
    // to another place: an object (by name) in this world or in another world of this game
    void TravelTo(const std::string& worldName, const std::string& target);
    void HelperGuides(ImDrawList* dl);
    // enemies (app_enemies.cpp)
    struct EnemyRt : EnemyWalk { EnemyRun run; V3 home{ 0, 0, 0 }; double homeHeading = 0, scale = 1, tall = 1.8, lookT = 0, fade = 0; bool sees = false, posed = false, sword = false, bladeOn = false, bladeWas = false; std::vector<BodyBox> body;
        float markT = 0, spellT = 0; std::vector<std::string> arrows;   // hit by an arrow a moment ago (Know the Prey); the arrows in him
        int swingBy = -1, struck = -1; V3 blade0[2], blade1[2]; ModelGpu gpu; WorldObject at, swordAt; std::vector<double> lastPose, fromPose; std::vector<TrainingDummy::Pop> pops; bool gone = false, introduced = false; V3 leftAt{ 0, 0, 0 }; Cape cape; int capeQ = -1; std::string capeOf; ModelGpu capeGpu; WorldObject capeAt; MeshModel capeMesh; bool capeOn = false; std::shared_ptr<Twin> twin; std::vector<double> own; V3 twinAt{ 0, 0, 0 }; bool shield = false; WorldObject shieldAt; std::vector<DeathArm> loose; double looseAcc = 0, slope = 0; bool dropped = false; };   // gone: he has turned into light; leftAt: where he vanished
    std::map<uint32_t, LumenLight> lumenLights; ParticleEmitter lumenFx; float drawLumen = 0;   // the fallen turning into light, their motes; what is being drawn now is this far along (LumenLight::body)
    // bosses (app_boss.cpp)
    std::map<std::string, EnemyMoves> enemyMoves; void LoadEnemyMoves(); const EnemyMoves* MovesOf(const EnemyDef& d) const; bool EnemyWeapon(const EnemyDef& d, const MeshModel& m, WeaponDef& w) const;
    struct BossEnd { bool on = false; uint32_t id = 0; double t = 0, yaw = 0, spark = 0, scale = 1; int side = 1; V3 at{ 0, 0, 0 }; } bossEnd;   // the scene of his defeat
    // the scene before a boss's fight (app_cutscene.cpp; cutscene.h)
    struct Scene { bool on = false, maySkip = false; uint32_t id = 0; const Cutscene* c = nullptr; CutsceneRun run; CutsceneStage st; double pre = 0, startY = 0, held = 0, blend = 0, fromFov = 40; V3 fromEye, fromAt; } scene;   // pre: the short black before it; blend: the camera glides on after a line read early
    struct SceneLit { bool on = false; uint32_t id = 0; V3 at{ 0, 0, 0 }, dir{ 0, 0, 1 }; double span = 10, f = -1e6, outNear = 0, outFar = 0, relight = 0; float k = 1; } sceneLit;   // the lights round him: going out from the hero's side, back again red; f: frames since the reveal began
    std::map<std::string, Cutscene> cutscenes; std::set<std::string> scenesSeen; float sceneBlack = 0, bladeLit = 0; ParticleEmitter bladeFire; V3 bladeAt{ 0, 0, 0 }; double bladeOwes = 0; uint32_t bladeSeed = 7;
    HRESULT presentWas = S_OK; void PresentWatch(HRESULT got); std::string WhoseWindow(HWND w) const; void CoverWatch(); HWND frontWas = nullptr, coverWas = nullptr; double coverAt = 0; bool hungWas = false;
    struct Heard { unsigned keys = 0, clicks = 0, raw = 0, moves = 0, late = 0; bool told[256] = {}; float wait[256] = {}; bool was[256] = {}; double deafT = 0, stillT = 0, saidAt[8] = {}, clickAt = -9; int inVain = 0; V3 at; POINT cur{}; unsigned rawWas = 0; double rawT = 0; } heard;   // what the window hears of the keys and the mouse, against what is really pressed
    bool PumpMessages(); void RestFor(double seconds);   // the window's messages, read so that Windows sees it (main.cpp); false: quit
    void Hear(UINT m, WPARAM w, LPARAM l); void HearWatch();   // is what we draw really shown? (app_log.cpp)
    std::string InputState() const; void InputWatch(); double awayT = 0, stuckT[3] = { 0, 0, 0 }; bool unstickPrev = false;   // never locked out of the panels (app_setup.cpp)
    bool SceneOn() const { return bossEnd.on || scene.on; } const Cutscene* SceneOf(const EnemyDef& d) const; bool SceneWaits(uint32_t id) const; float SceneTorch(V3 p, float* red = nullptr) const; bool SceneStageFind(const EnemyRt& r, const Cutscene& c, CutsceneStage& st, double& startY) const;
    void SceneSay(const std::string& who, const std::string& text); void SceneControls(Controls& c, V3& keys, V3 camFwd, V3 camRight); void ScenePlaceHero(double z, bool still); void SceneBegin(uint32_t id, const Cutscene& c, EnemyRt& r); void SceneMusic(const EnemyDef& d); void SceneEnd(const EnemyDef& d, EnemyRt& r, bool skipped); void SceneStep(double dt);
    void ScenePose(const WorldObject& o, EnemyRt& r, const EnemyDef& d, const Cutscene& c, const MeshModel& m, double dt); void SceneBladeFire(double dt); void SceneCamera(V3& eye, V3& target, float& fov) const; void SceneDraw(ImDrawList* dl);
    uint32_t bossId = 0; float bossLag = 1, bossIn = 0, bossTellT = 0; bool bossMusic = false; double capeWind = 0; SoundUse bossMusicWas; Move heroCutSeen = Move::None; float heroCutT = 0;
    void BossSmoke(V3 feet, double tall, bool back); void BossLeaps(EnemyRt& r, const EnemyDef& d, double px); float BossFire(const EnemyRt& r, const EnemyDef& d) const; bool BossFalls(const WorldObject& o, const EnemyDef& d); void BossStep(double dt); void BossCamera(V3& eye, V3& target, float& fov) const;
    std::map<std::string, CapeShape> capeShapes; const CapeShape* CapeOf(const std::string& model); void CapeStep(EnemyRt& r, const EnemyDef& d, const MeshModel& m, double dt);
    bool BossBeaten(uint32_t id) const { return evHeld.count(id) > 0; } int BossSwordInReach(V3* at = nullptr) const; void BossSwordTake(uint32_t id); void BossItem(EnemyDef& d);   // beaten for good (rests don't bring him back); his sword in the floor
    void BossBar(ImDrawList* dl); std::string BossCuts(const EnemyDef& d) const; bool BossHealthKey(WPARAM k); std::vector<V3> BodyPoints(const EnemyRt& r, const MeshModel& m, size_t want, uint32_t seed) const; bool EnemyAway(uint32_t id) const { auto it = enemyRt.find(id); return it != enemyRt.end() && it->second.run.hidden; }
    void LumenStep(double dt); void LumenPay(LumenLight& l); void LumenSettle(bool drop); int LumenOwed() const; bool LumenTurns(uint32_t id, const EnemyDef& d) const { return !d.boss && !isShifter(id); }
    // the Shifter (app_shifter.cpp; shifter.h): how far it is in each dark zone, the one that is out now, its body and picture
    std::map<std::string, SaveGame::Shifted> shifterMem; ShifterRun shiftRun; ShifterSettings shiftSet; std::string shiftZone, shiftBodyKey; MeshModel shiftBody, shiftShape; std::vector<uint8_t> shiftHead; ComPtr<ID3D11ShaderResourceView> shiftSkin; ModelGpu shiftSword; std::string shiftSwordOf;
    // hiding: the place it has, how far it leans out of it (0 hidden .. 1), where the eye was when it was chosen; looking for a place a little each frame; its buffers, kept
    struct ShiftStand { ShifterSpot spot; double out = 0, re = 0; V3 eye{ 0, 0, 0 }; } shiftStand[kShifters]; ShifterSpot& shiftSpot = shiftStand[0].spot; double& shiftOut = shiftStand[0].out; V3& shiftEye = shiftStand[0].eye; double& shiftRe = shiftStand[0].re; ShifterSpot shiftBest; int shiftPairTries = 0;   // (where each of them stands and how far it leans out; the first one's, by name)
    int shiftTries = -1; ModelGpu shiftGpu; double shiftSlowest = 0;
    double ShifterRoll(double yaw, uint32_t id = kShifterId) const { const ShiftStand& t = shiftStand[id - kShifterId]; const double a = yaw * 3.14159265358979 / 180; return (t.spot.side.x * std::cos(a) - t.spot.side.z * std::sin(a) >= 0 ? 1 : -1) * t.spot.lean * t.out; }
    // finished, it fights with its own mouse and keyboard (app_twin.cpp; twin.h). EnemyRt::own: its pose while it does
    Habits habits; ActWatch heroWatch; int twinParries = 0, twinBlocks = 0; HeroSeen HeroAsSeen() const; TwinRules TwinsRules(double px) const; bool TwinOn(const WorldObject& o, EnemyRt& r, const MeshModel& m); void TwinsWatch(double dt);
    void TwinStep(const WorldObject& o, EnemyRt& r, const EnemyDef& d, const EnemySenses& s, V3& goal, double& angle, double px, double dt); bool TwinTakes(EnemyRt& r, Move by, float& dmg, float& stagger, V3 from); void TwinBash(EnemyRt& r);
    // beaten, it comes back with one more of it: this many are still to come, in this long; how long each has lain there
    int shiftMore = 0, shiftMoreTries = 0; double shiftMoreT = 0; std::map<uint32_t, double> shiftLies; bool ShifterOneMore(const EnvZone& home); void ShifterGone(uint32_t id, bool smoke); void ShifterSmoke(V3 at, double half); void ShifterFighting(double dt, const EnvZone* home, bool inZone, bool heroOk);
    bool ShifterPeeks(double dt, int which = 0); void ShifterPair(const EnvZone& home); void ShifterStands(uint32_t id, V3 at); bool ShifterSearch(const EnvZone& home, double form); void ShifterTell(int k, V3 at);
    int shiftHair = 0; double shiftForm = -1, shiftDist = 99, shiftLieT = 0, shiftPoseAt = 0; std::string shiftClip; ArmorPicture heroSkinPic; bool shiftSwordShows = false, shiftDark = false;
    void ShifterLoad(); void ShifterKeep(); bool ShifterReady(); void ShifterStep(double dt); void ShifterTake(bool smoke); void ShifterFights(); bool ShifterMayHit(const WorldObject& o); void ShifterHeroDied(); void ShifterRested(); bool ShifterSeen(V3 feet, bool* middle = nullptr) const; bool ShifterShows(const ShifterSpot& s, double out, bool* middle = nullptr) const; void ShifterShape(double form); void ShifterUI(); WorldObject* ShifterObject(); const EnvZone* ShifterZoneNow() const;
    bool ShifterWatches(const WorldObject& o) const { return isShifter(o.id) && shiftRun.st != ShifterRun::Fighting; }
    // enemies that turn up by themselves (app_packs.cpp; packs.h)
    PackRun packRun; std::map<uint32_t, PackHunt> packHunt; std::string packWorld; NpcWay packWay; V3 packLook{ 0, 0, 0 }; int packTries = 0, packSel = -1; uint32_t packNext = 0;
    void PacksStep(double dt); void PacksClear(); void PackGone(uint32_t id); bool PackComes(const PackRule& q); void PackSound(const EnemyDef& d, V3 at); bool PackSees(V3 p) const; bool PackCalm() const; bool PackIn(const std::string& where, V3 p) const; std::string PackWhere(const std::string& where) const;
    bool PackFields(PackRule& r); void PacksUI(); void PackAdd(const std::string& where); void PackLink(const std::string& where);
    EnemyPack enemyPack; EnemyBook enemyBook; int enemySel = -1; bool enemyWin = false; std::string placingEnemy, enemyWorld; std::map<uint32_t, EnemyRt> enemyRt; std::map<uint32_t, ParticleEmitter> enemyEyesFx; std::map<std::string, EnemyEyes> enemyEyesOf; std::set<uint32_t> evSlain; double enemyLookBudget = 0;
    void LoadEnemies(); void EnemiesSave(); void EnemiesWindow(); void EnemyInspector(WorldObject& o); void PlaceEnemy(const std::string& type); void EnemiesReturn();
    bool IsFoe(const WorldObject& o) const; bool FoeUp(const WorldObject& o) const; V3 FoePos(const WorldObject& o) const; void FoeHit(const WorldObject& o, float dmg, float stun, V3 at, V3 from);
    float EnemyHurt(const WorldObject& o, float dmg, float stagger, V3 at, V3 from, bool breaks = false);   // (what it took; 0: caught on a shield)
    std::map<std::string, ComPtr<ID3D11ShaderResourceView>> enemyFurs; ComPtr<ID3D11ShaderResourceView> EnemyFur(const EnemyDef& d, uint32_t id); bool BodyHitsHero(const EnemyRt& r, const MeshModel& m, const std::string& bones) const; void EnemyDied(const WorldObject& o, const EnemyDef& d, bool now = false); bool EnemySlotSound(const EnemyDef& d, int k, V3 at); void EnemySound(const EnemyDef& d, const EnemyRt& r, int k); void EnemyHits(); void EnemyStrike(const WorldObject& o, EnemyRt& r, const EnemyDef& d);
    bool HeroCutBy(const V3 a[2], const V3 b[2]) const; void EnemiesStep(double dt); void EnemyPose(const WorldObject& o, EnemyRt& r, const EnemyDef& d, const MeshModel& m, double dt); void DrawEnemies(int pass, V3 cam); void EnemyHud(ImDrawList* dl);
    // contraptions (app_contraption.cpp): blocks turning around a pivot
    std::map<uint32_t, TurnRun> turnRun; std::map<uint32_t, double> turnShadowAt; struct TurnSound { IXAudio2SourceVoice* v = nullptr; SoundUse use; }; std::map<uint32_t, TurnSound> turnSounds;
    bool ContraptionOn(const WorldObject& o) const; double TurnedNow(const WorldObject& o) const; WorldObject PlacedNow(const WorldObject& o); std::vector<Box3> ContraptionBoxes(const WorldObject& o);
    std::map<uint32_t, int> turnPlace; std::map<uint32_t, double> turnWait; std::map<uint32_t, float> pressT, plateDown; bool platesFresh = true;   // which place each is sent to; how long it has been away from its start; buttons going in and out; plates held down (runs out a moment after nothing stands there)
    int ThingPlace(const WorldObject& o) const; int PlaceWanted(const WorldObject& o) const; void SendTo(const WorldObject& o, int to); void SendHome(const WorldObject& o); void WorkThings(const WorldObject& by, int how, bool quiet = false); void PlatesStep(double dt); void WorksUI(WorldObject& o); std::string PlaceLabel(const WorldObject& o, int place) const;
    void ContraptionSounds(const WorldObject& o, const TurnRun& r); void ContraptionsStop(); void UpdateContraptions(double dt);
    BlockSet turnPick; std::array<int, 3> turnPivotAt{ { 0, 0, 0 } }, turnLast{ { 0, 0, 0 } }; bool turnPivotOn = false, turnLastOn = false, turnOwn = false, turnPivotNext = false; std::string quickProblem; TurnSettings turnTool; std::string turnName;   // the tool: what is picked (turnOwn: its settings changed by hand - no more guessing)
    void TurnToolClick(bool L, bool R, bool pressedL); void TurnToolPivot(); void MakeContraption(); bool ContraptionBack(int i); void ContraptionGuides(ImDrawList* dl); bool TurnUI(TurnSettings& t, V3 size = { 3, 3, 3 }); void TurnToolInspector(); void ContraptionInspector(WorldObject& o);
    // loading zones (app_loadzone.cpp): a doorway of black to another map
    ZoneRun zoneRun; uint32_t zoneTold = 0; V3 zoneEye{ 0, 0, 0 }; float zoneNear = 1; std::vector<WorldObject> zonePeek; std::string zonePeekWorld; double zonePeekAt = -1e9;
    bool ZoneLeads(const WorldObject& o) const; void ZoneStep(double dt); bool ZoneArriveNow(const std::string& worldName, const std::string& target, V3& to, double& yaw);
    void ZoneControls(Controls& c, V3& keys, V3 camFwd, V3 camRight); double ZoneCamera(V3 from, V3 dir, double len) const; void ZoneCover(ImDrawList* dl); void ZoneCB(LookCB& lc);
    const std::vector<WorldObject>& ZoneObjectsOf(const std::string& w); void ZoneInspector(WorldObject& o); void ZoneGuide(ImDrawList* dl, const WorldObject& o, bool picked);
    void HelperInspector(WorldObject& o);

    // ================================================================== platforms and elevators (G2 attempt 3b)
    std::map<uint32_t, PlatformRun> platRun;          // by object id: where each platform (and its copies) is on its path
    bool previewPlatforms = false;                    // editor: let them move to try the path
    bool PlatformsMoving() const { return playMode || previewPlatforms; }
    void MakePlatform(WorldObject& o);
    // where the platform (and each copy) is right now: offsets from its own place
    std::vector<V3> PlatformOffsets(const WorldObject& o);
    // ---- elevators: E to ride (a prompt; more than two levels: pick one), the level's name when it gets there, its sounds
    static constexpr int TAG_LIFT = 46;
    uint32_t liftOn = 0; int liftPick = -1;   // the elevator you stand on (it goes with E), the level picked in its prompt
    struct LiftSound { IXAudio2SourceVoice* v = nullptr; SoundUse use; bool touched = false; };
    std::map<uint32_t, LiftSound> liftSounds;
    void StopLiftSounds() { for (auto& kv : liftSounds) if (kv.second.v) StopVoice(kv.second.v); liftSounds.clear(); }
    WorldObject* LiftUnderYou();
    std::vector<int> LiftChoices(const WorldObject& o, int here);
    int LiftHere(const WorldObject& o) { auto it = platRun.find(o.id); return it == platRun.end() ? -1 : it->second.stopHere(o.platform, 0); }
    void LiftGo();
    void LiftEvents(WorldObject& o, PlatformRun& run, const std::vector<bool>& was, const std::vector<bool>& on);
    void UpdatePlatforms(double dt);
    // the path tool (tool slot 4): click an object to pick it (it becomes a platform), then click where it should go
    void PathToolClick(bool left, bool right);
    void DrawPaths(ImDrawList* dl);
    void PlatformInspector(WorldObject& o, bool& ch_);

    // ================================================================== doors (G2 attempt 3a)
    std::map<uint32_t, DoorRuntime> doorRt;           // Play mode: each door's state, by object id
    std::map<uint32_t, ModelGpu> doorGpu;             // doors in the middle of an animation: their posed meshes
    struct FMVtx { float p[3], n[3]; };
    static V3 Linear(uint32_t rgb) { auto c = [](uint32_t v) { return std::pow(((v) & 255) / 255.0, 2.2); }; return { c(rgb >> 16), c(rgb >> 8), c(rgb) }; }
    Box3 OpeningOf(const std::string& model);
    int ClipOf(const std::string& model, int which);
    bool CloseIsReversed(const std::string& model) { return ClipOf(model, 1) < 0 && ClipOf(model, 0) >= 0; }   // no "close" animation: play "open" backwards
    float ClipLen(const std::string& model, int which);
    DoorRuntime DoorNow(const WorldObject& o) const { auto it = doorRt.find(o.id); return playMode && it != doorRt.end() ? it->second : DoorRuntime{}; }
    void MakeDoor(WorldObject& o);
    // the door's place in Play mode: it opens when you come near (a locked one only with its key), its animations, collision
    void UpdateDoors(double dt);
    void DoorInspector(WorldObject& o, bool& ch_);
    void PhysicsInspector(WorldObject& o, bool& ch_);
    void BreakableInspector(WorldObject& o, bool& ch_);

    // ================================================================== objects (G2)
    ModelGpu& GpuModel(const std::string& name);
    void ModelChanged(const std::string& name) { modelGpu.erase(name); RebuildSolids(); }
    void RebuildSolids();
    // draws one object (pass 0 solid, 1 cut-out, 2 water) with the current shaders
    void DrawObject(const WorldObject& o, int pass) { DrawObject(o, pass, camPos); }
    // culling objects: set while the world draws (each view: the camera, each shadow map, the reflection)
    bool cullOn = false, cullCount = false, cullCave = false; float cullVP[16] = {}; double cullFar = 0; int partsDrawn = 0, partsCulled = 0, partsDrawnShown = 0, partsCulledShown = 0;
    void DrawObject(const WorldObject& o, int pass, V3 cam, const ModelGpu* use = nullptr);
    void LoadWorldObjects();
    std::string UniqueObjectName(const std::string& base) const;
    // where a model would be placed: on the face you look at, lined up with the blocks (Alt: exactly where you look)
    bool PlacePose(WorldObject& o);
    void StartPlacing(const std::string& model);
    void PickUpObject(int i);
    void DeleteObject(int i);
    void DuplicateObject(int i);
    int ObjectUnderCrosshair(double maxT) const;
    // ---- selection box
    I3 SelLo() const { return { std::min(selA.x, selB.x), std::min(selA.y, selB.y), std::min(selA.z, selB.z) }; }
    I3 SelHi() const { return { std::max(selA.x, selB.x), std::max(selA.y, selB.y), std::max(selA.z, selB.z) }; }
    void ApplyEdits(std::vector<Edit>&& e, const std::string& what);
    void SelFill(BlockId v) { if (selStage == 2) ApplyEdits(fillEdits(*world, SelLo(), SelHi(), v), v ? "Filled" : "Deleted"); }
    void SelCopy();
    void SelPaste();
    void MakeIntoObject(const std::string& wanted, bool replace);
    void ObjectToolClick(bool left, bool right);
    void ObjectIcon(ImDrawList* dl, const BlockModel& m, ImVec2 c, float s);
    void DrawBox3(ImDrawList* dl, V3 lo, V3 hi, ImU32 col);
    void DrawObjectGuides(ImDrawList* dl);
    void ObjectInspector();
    void SelectionInspector();
    void ModelInspector();
    void ModelIcon(ImDrawList* dl, const std::string& name, ImVec2 c, float s);

    // ---- tools
    BlockId BrushMaterial() const { BlockId m = brushMat ? brushMat : typeOf(hotbar[hotSel]); return reg.has(m) ? typeOf(m) : reg.find("stone"); }
    void EndStroke();
    void ToolInteract(double dt);
    std::string ToolName() const;
    std::string ToolLabel() const;
    std::string BrushLabel() const;
    void ToolIcon(ImDrawList* dl, int tool, ImVec2 c, float s);
    void BrushShapeIcon(ImDrawList* dl, BrushShape sh, ImVec2 c, float s, ImU32 col);
    ImU32 OpColor(BrushOp o) const;
    void BlockPicker(const char* id, BlockId& v, const char* none);
    void BrushBody();
    void BrushMenu();
    // ================================================================== build modes (like the Effortless Building mod): hold Tab for the radial menu
    // right click: start, then the corner, then the height (for 3D shapes); left click does the same for breaking. Esc / Tab / the other button cancels.
    BuildMode bmode = BuildMode::Normal; int bFill[(int)BuildMode::COUNT] = {}; bool bCentre = false, bReplace = false;
    int bStage = 0; I3 bA{}, bB{}; int bH = 0; bool bBreak = false; BlockId bBlock = 0;   // stage 1: choosing the corner, 2: the height
    std::vector<I3> bCells; bool bCapped = false; std::string bKey;
    struct GhostChunk { I3 c; ComPtr<ID3D11Buffer> vb, ib; UINT n = 0; }; std::vector<GhostChunk> bGhost;
    bool radialOpen = false, radialClickPrev = false; ImVec2 radialCur{ 0, 0 }; int radialHover = -1, radialOpt = -1;
    static constexpr int RADIAL_N = (int)BuildMode::COUNT;
    void SetBuildMode(BuildMode m);
    // the closest point between the view ray and a line (p0 + u*dir); false when the line is behind you
    static bool RayLine(V3 e, V3 d, V3 p0, V3 dir, double& u, double& dist);
    void UpdateBuildPoints();
    BlockId BuildValue() const;
    bool BuildCellOk(I3 p, BlockId v) const;
    void UpdateBuildPreview();
    void CommitBuild();
    void BuildModeInteract(bool L, bool R);
    // ---- the radial menu (hold Tab): the modes around, their options in the middle (click them)
    void UpdateRadial();
    ImVec2 RadialOptPos(int i) const { float ui = settings.uiScale; return i == 0 ? ImVec2(0, -34 * ui) : i == 1 ? ImVec2(-32 * ui, 22 * ui) : ImVec2(32 * ui, 22 * ui); }
    void DrawModeIcon(ImDrawList* dl, BuildMode m, ImVec2 c, float s, ImU32 col);
    void DrawBuildHud(ImDrawList* dl, ImVec2 m, ImVec2 hotbarPos, float s);
    void Interact(double dt);
    int LookFace() const { V3 f = player.forward(); return std::fabs(f.x) > std::fabs(f.z) ? (f.x > 0 ? F_PX : F_NX) : (f.z > 0 ? F_PZ : F_NZ); }
    // where the held block would go, in which shape and rotation
    void UpdateTarget();
    void ScheduleMeshing(I3 pc);
    double bgLeft = 3.0;
    double BgLimit(double own) const;   // (each job: its own limit, or what is left of the frame's share - a little at least, so all move on)
    void BgSpent(double ms) { bgLeft -= ms; }
    void UploadInto(ComPtr<ID3D11Buffer>& b, UINT bind, const void* data, UINT bytes);
    void Upload(const MeshData& m, ComPtr<ID3D11Buffer>& vb, ComPtr<ID3D11Buffer>& ib, UINT& n);
    void UploadBlocks(const MeshData& m, const FaceSort& s, ComPtr<ID3D11Buffer>& vb, ComPtr<ID3D11Buffer>& ib, UINT& n, DXGI_FORMAT& ix);   // a chunk's or far group's: numbered with 16 bits where that is enough (ix: which); n: everything once
    std::deque<ChunkMesh> meshWait; uint64_t tidyUnloads = ~0ull;   // meshWait: built, not taken in yet (a few milliseconds a frame)
    void CollectMeshes();
    // ---- cave culling: which chunks can be seen from the camera (through air, never back toward it)
    std::unordered_map<I3, uint16_t, I3Hash> chunkSee;   // chunks with something solid in them (the rest: SEE_ALL)
    bool caveOn = false; int caveHidden = 0, caveHiddenShown = 0; std::vector<I3> caveList;
    I3 caveCam{ 0, 0, 0 }; int caveR = 0, caveV = 0; std::vector<uint8_t> caveGrid;   // seen chunks around the camera's chunk (outside it: drawn)
    bool CaveIn(I3 c) const;
    void UpdateCaveCulling(const XMMATRIX& vp);
    bool CaveSeen(V3 lo, V3 hi) const;

    // ================================================================== rendering
    XMMATRIX view, proj; V3 camPos; float aspect = 1;
    static bool BoxVisible(const XMMATRIX& vp, float x0, float y0, float z0, float s);
    // sun, sky and light colours for an hour of the day
    float exposure = 1;
    float BloomNorm() const;
    void SkyParams(FrameCB& fc, float hour);
    // a lightning bolt: a jagged line from the clouds to the ground with a few branches, drawn as glowing ribbons
    void DrawBolt();
    // ---- the timers (with the FPS counter on): how long each step takes, on the graphics card (timestamp queries, read a few
    // frames later so it never waits) and on the processor (a clock); shown under the counter, the slowest first
    struct GpuTimer {
        static constexpr int F = 4, N = 192;   // (N: the VR benchmark marks every step twice; the sun's shadows mark their parts)
        ComPtr<ID3D11Query> dis[F], ts[F][N]; const char* name[F][N] = {}; int n[F] = {}; bool live[F] = {}; int age[F] = {}; int cur = 0; bool made = false, rec = false;
        std::map<std::string, double> ms; double total = 0;
    } gpuT;
    struct CpuTimer {
        std::chrono::steady_clock::time_point t, frameStart, lastEnd; const char* cur = nullptr; bool rec = false, had = false;
        std::map<std::string, double> acc, ms; double total = 0;
    } cpuT;
    bool GpuOn() const { return settings.showFps || settings.targetFps > 0 || bench.on || logCard; }   // (auto resolution goes by the graphics card's time)
    void CpuMark(const char* step);
    void CpuBegin();
    void CpuEnd();
    void GpuBegin();
    void GpuMark(const char* step);
    bool sunMarks = false;   // (drawing the sun's shadows: the timers split it into blocks, models, the moving extras, copying)
    void GpuEnd();
    float DrawTimeList(ImDrawList* dl, ImVec2 topRight, const char* title, const std::map<std::string, double>& ms, double total);
    void DrawGpuTimes(ImDrawList* dl, ImVec2 topRight);
    // ---- this frame's origins of every world chunk and far copy, relative to the camera, in one list (slot 1 of the block vertex shaders)
    ComPtr<ID3D11Buffer> instBuf; UINT instCap = 0; std::vector<float> instCpu;
    bool instAll = true, instAnchorOk = false; V3 instAnchor{ 0, 0, 0 }; float instOff[3] = { 0, 0, 0 };   // instAll: every origin to be sent again
    std::vector<UINT> instFree; UINT instNext = 0, instLo = UINT_MAX, instHi = 0;   // each chunk / far group keeps its own place in the origins list (freed when it goes)
    UINT InstAlloc();
    void InstSet(UINT i, double x, double y, double z);
    void InstFree(UINT i) { instFree.push_back(i); }
    void InstReset() { instFree.clear(); instNext = 0; instAll = true; instLo = UINT_MAX; instHi = 0; }
    void UploadChunkOrigins();
    struct EyeMemory {   // the second eye's own memory of the frames before (bounce light): each eye blends with itself, not with the other eye
        ComPtr<ID3D11Texture2D> tex[2]; ComPtr<ID3D11RenderTargetView> rtv[2]; ComPtr<ID3D11ShaderResourceView> srv[2]; int cur = 0; bool ok = false;
        XMMATRIX vpPrev = XMMatrixIdentity(); V3 camPrev{ 0, 0, 0 };
        BloomLevel pHist[2]; int pCur = 0; bool pOk = false; V3 pPrevCam{ 0, 0, 0 }; uint32_t pFrame = 0; ID3D11RenderTargetView* pLastOut = nullptr;   // PrimeScaler's memory
        ComPtr<ID3D11Texture2D> pZ; ComPtr<ID3D11ShaderResourceView> pZSRV; bool pZOk = false;
    } eye2;
    void SwapEyeMemory();
    void EnsureEye2();
    void RenderWorld(ID3D11RenderTargetView* outScreen);
    int drawnChunks = 0;
    bool Project(V3 p, ImVec2& out) const;
    void Line3D(ImDrawList* dl, V3 a, V3 b, ImU32 col);

    // ================================================================== UI
    ImTextureID Icon(int layer) const { return (ImTextureID)(intptr_t)icons[std::max(0, std::min((int)icons.size() - 1, layer))].Get(); }
    static void PointSampling(const ImDrawList*, const ImDrawCmd*) { g_app->ctx->PSSetSamplers(0, 1, g_app->sampPoint.GetAddressOf()); }
    void BlockIcon(ImDrawList* dl, BlockId v, ImVec2 c, float s) { if (v != AIR) ShapeIcon(dl, reg.get(v), v, c, s); }
    // a little 3D picture of a block in its shape: its triangles seen from above-front, painted back to front
    void ShapeIcon(ImDrawList* dl, const BlockDef& d, BlockId v, ImVec2 c, float s);
    void DrawLiftPrompt(ImDrawList* dl, const WorldObject& o, float cw, float ch);
    void DrawHud(ImDrawList* dl);
    void DrawF3();
    void Center(ImVec2 size) { ImGui::SetNextWindowPos(ImVec2(cw * 0.5f, ch * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f)); ImGui::SetNextWindowSize(size, ImGuiCond_Always); }
    // the game's quality presets (projectDir/presets.txt): named by the game maker, shown in the options as "Quality preset"
    std::vector<QualityPreset> presets = defaultPresets();
    void LoadPresets() { presets = defaultPresets(); if (!projectDir.empty()) loadPresets(projectDir + "/presets.txt", presets); gamePresets = &presets; }
    void SavePresets() { if (!projectDir.empty()) savePresets(projectDir + "/presets.txt", presets); }
    void PresetEditor();
    void OptionChanged(const OptionDef& d);
    void SettingsWindow();
    // ================================================================== project manager (the start screen)
    std::string ProjectsRoot() { std::string d = ExeDir() + "projects"; std::error_code ec; fs::create_directories(d, ec); return d; }
    void RefreshProjects() { projects = Projects::list(ProjectsRoot()); if (projSel >= (int)projects.size()) projSel = projects.empty() ? -1 : 0; }
    void OpenProject(const std::string& dir, int firstWorldType = 0);
    void CloseProject();
    static ImU32 NameColor(const std::string& s);
    void ProjectManager();
    // ---- Play mode
    float editClock = -1; float sunSeen = 1;   // (sunSeen: the lens flare's "nothing in front of the sun", eased)
    void StartPlay(bool grabMouse = true);
    void StopPlay(bool quitBuilt = true);   // (quitBuilt false: a built game goes back to its title instead of closing)
    void PlayHud(ImDrawList* dl);
    // ---- blocks & textures window (E in game, "Blocks & textures" on the title screen)
    float GridChildWidth(float s, int cols) { ImGuiStyle& st = ImGui::GetStyle(); return cols * (s + st.ItemSpacing.x) + st.ScrollbarSize + st.WindowPadding.x * 2; }
    bool Tile(const char* id, ImVec2& p, float s, bool selected = false);
    void TextureImage(int layer, ImVec2 p, float s, float pad);
    void MakeBlockFrom(const std::string& tex, ImportAs as);
    void EditBlock(BlockId id);
    void NewBlock();

    // ---- environment: the world's air and zones with their own (Inspector)
    void EnvCombo(const char* label, std::string& key);
    I3 Here() const { return { ifloor(player.feet.x), ifloor(player.feet.y), ifloor(player.feet.z) }; }
    bool ZoneFields(EnvZone& z);
    void AddZoneHere();
    // the lighting style: HUNTERS lights the world block by block (the lamp blocks' spreading light, never through walls) - no real lamps
    int LampBlocks() const { return info.lightStyle == LightStyle::Hunters ? 0 : settings.lampBlocks; }
    void SetLightStyle(LightStyle s);
    void EnvBody();
    // ---- colour looks: pick one, edit it (a preset you change becomes your own; "Back to the preset" undoes that)
    void LookCombo(const char* id, std::string& name, bool allowNone);
    ColorLook* OwnLook(const std::string& name) { for (auto& l : looks.looks) if (l.name == name) return &l; return nullptr; }
    void LookEditor(std::string& name);
    void WeatherBody();

    // ---- shape menu (Q): any block in any shape
    void ShapeMenu();

    // ---- block editor
    void BlockEditor();
    void BlockEditorBody();

    // ================================================================== the editor (G1)
    std::vector<std::string> BlockCategories() const;
    static std::string Lower(std::string t) { for (auto& ch : t) ch = (char)std::tolower((unsigned char)ch); return t; }
    void Select(Sel s, int i = 0);
    void BuildLayout(ImGuiID dock);
    bool PlayButton(bool stop);
    void MenuBar();
    void Toolbar();
    // ---- Outliner: everything in the world and the game, in folders
    bool Leaf(const char* label, Sel s, int i = 0);
    void Outliner();
    // ---- Inspector: the settings of whatever is selected
    void Inspector();
    // ================================================================== helpers for pictures and panels (what the old HUD and menus left behind)
    // a picture the card draws into and reads back (a model's turntable, a 3D view in a panel)
    struct HudTarget { ComPtr<ID3D11Texture2D> tex; ComPtr<ID3D11RenderTargetView> rtv; ComPtr<ID3D11ShaderResourceView> srv; int w = 0, h = 0; };
    void MakeTarget(HudTarget& t, int w, int h, ComPtr<ID3D11DepthStencilView>* dsvOut = nullptr, bool mips = false);
    bool DragV3(const char* label, V3& v, float speed, const char* fmt = "%.2f");
    void FreeDrawLists() {}   // (before ImGui shuts down: the draw lists the app keeps itself - none since the old HUD, menus and screens went)
    bool ColorU32(const char* id, uint32_t& v);   // a colour (0xRRGGBB) with its picker
    // text with thicker letters and an outline: the outline is drawn in rings all around the outside (behind), so the letters
    // stay whole (not a stroke over their edges); thicker letters are the letter drawn a little around itself
    struct TextLook { float weight = 0, outline = 0; uint32_t outlineColor = 0; };
    static void StyledText(ImDrawList* dl, ImFont* font, float size, ImVec2 at, ImU32 col, const char* b, const char* e, const TextLook& lk);
    static void TextInStyled(ImDrawList* dl, ImFont* font, const std::string& s, float size, ImVec2 a, ImVec2 b, int align, ImU32 col, const TextLook& lk);
    static void TextIn(ImDrawList* dl, ImFont* font, const std::string& s, float size, ImVec2 a, ImVec2 b, int align, ImU32 col);
    // a picture of size iw x ih on a W x H screen: where it sits (u0, v0, u1, v1); fit 0 fill, 1 all of it, 2 stretch
    static void FitRect(int iw, int ih, int W, int H, int fit, float* r);
    XMMATRIX skyBase = XMMatrixIdentity(), waterBase = XMMatrixIdentity(); V3 skyCam{ 0, 0, 0 }, waterCam{ 0, 0, 0 }; int skyAge = 1000, waterAge = 1000;   // the rain's and the water's maps from above: kept a few frames, shifted to the camera
    static V3 Norm(V3 v) { double l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); return l > 1e-12 ? v * (1 / l) : V3{ 0, 0, 1 }; }
    double uiClock = 0;   // seconds since the start, also while paused
    ImFont* fontDisplay = nullptr; ImFont* fontBody = nullptr; ImFont* fontMono = nullptr;   // (assets/fonts: the loading screen's, the F3 overlay's)
    // event cards' screen shake and countdown
    float camShake = 0, countdownT = -1, countdownMax = 0; std::string countdownLabel;
    // ---- smooth changes between animations (anim.h): the 3D viewer's and the doors' (anim_blend.txt: each clip's speed and blend times)
    AnimBlends animBlends; PoseBlender viewerBlend; std::map<uint32_t, PoseBlender> doorBlend;
    int viewerPlayId = 0; std::string viewerBlendModel;
    void SaveAnimBlends() { if (!projectDir.empty()) saveAnimBlends(projectDir + "/anim_blend.txt", animBlends); }
    float ClipLenOf(const std::string& model, const std::string& clip);   // seconds, at its own speed
    float ClipSpeed(const std::string& model, int clip);                  // the speed set for one of a model's animations (3D viewer)
    // ---- pictures, GIFs and videos (the asset manager's previews)
    std::string PicturesDir() const { return projectDir + "/screens"; }
    std::vector<std::string> PictureFiles(bool video);   // (the folder the old screens used: pictures stay where they were)
    struct PicTex { media::Frames f; std::vector<ComPtr<ID3D11ShaderResourceView>> tex; bool failed = false, told = false; double failedAt = 0; };   // told: its error shown once (it is looked for again now and then)
    std::map<std::string, PicTex> pics;
    ID3D11ShaderResourceView* PictureAt(const std::string& file, double t, bool loop, int* w = nullptr, int* h = nullptr);
    struct VidTex { media::Video v; ComPtr<ID3D11Texture2D> tex; ComPtr<ID3D11ShaderResourceView> srv; bool failed = false; double lastT = 0; };
    std::map<std::string, std::unique_ptr<VidTex>> vids;
    ID3D11ShaderResourceView* VideoAt(const std::string& file, double t, bool loop, int* w, int* h);
    // ---- the Player window: the hero's body and moves, his health (game.txt)
    bool playerEdOpen = false, focusPlayerEd = false;
    PlayerRules playRules;
    void PlayerEditor();
    void BodyTab();
    // ---- cooking (for export): a top-down map of the world; pick the chunk columns; the engine finds the rooms (test-cook)
    std::vector<uint32_t> layerAvg;
    bool cookOpenW = false, focusCook = false, cookHave = false, cookMapDirty = true, cookLayerView = false, cookDragging = false;
    int cookY0 = 0, cookY1 = 128, cookLayer = 40, cookMapX0 = 0, cookMapZ0 = 0; static constexpr int COOKMAP = 512;
    int cookSel[4] = { 0, 0, -1, -1 }; int cookDrag[2] = { 0, 0 };   // chosen chunk columns (x0, z0, x1, z1); x1 < x0: none
    CookArea cookArea; CookRooms cookRes; std::string cookMsg;
    ComPtr<ID3D11Texture2D> cookTex; ComPtr<ID3D11ShaderResourceView> cookSRV;
    static uint32_t RoomColor(int id, bool outside) { if (outside) return 0x5AB4FF; uint32_t h = (uint32_t)id * 2654435761u; return 0x404040 | (h & 0xBFBFBF); }
    uint32_t BlockMapColor(BlockId v) const;
    void BuildCookMap();
    std::vector<CookDoor> CookDoors() const;
    void TestCook();
    // ---- hiding what is behind other things: the frame's depth made small (160 x 90, the farthest depth in each cell), read back a
    // couple of frames later (never waiting); a chunk or far copy whose nearest point is behind it everywhere it would cover isn't drawn
    static constexpr int HIZW = 160, HIZH = 90;
    ComPtr<ID3D11Texture2D> hizTex, hizStage[3]; ComPtr<ID3D11RenderTargetView> hizRTV; ComPtr<ID3D11PixelShader> psHiZ;
    struct HizMeta { XMFLOAT4X4 vp; V3 cam; bool live = false; } hizMeta[3]; int hizCur = 0;
    std::vector<float> hizCpu; XMFLOAT4X4 hizVP{}; V3 hizCam{ 0, 0, 0 }; bool hizHave = false;
    std::unordered_set<I3, I3Hash> hizHiddenChunks; int hizHidden = 0, hizHiddenShown = 0;
    void HizBuild(const XMMATRIX& vp);
    bool HizVisible(V3 lo, V3 hi) const;
    void HizCull();
    // ---- far copies of the world (levels of detail): past the render distance, groups of 2, 4, 8 chunks a side drawn as blocks of 2, 4, 8
    std::unordered_map<I3, std::shared_ptr<const LodSummary>, I3Hash> lodSum;   // each chunk boiled down (cells of 2 x 2 x 2) - shared and never changed: a far group built in the background reads them
    std::unique_ptr<LodWorkers> lodWorkers;   // the far copies' background work: boiling chunks down, building far groups' meshes
    std::unordered_set<I3, I3Hash> lodSumBusy, lodBuildBusy[4]; uint64_t lodEpoch = 1; std::vector<LodResult> lodResults;   // (in the background now; results not taken in yet)
    std::shared_ptr<const LodSummary> lodAirPtr = std::make_shared<const LodSummary>();
    bool LodIdle() const { bool b = lodSumBusy.empty(); for (int k = 0; k < 4; k++) b = b && lodBuildBusy[k].empty(); return b && lodQueuePos >= lodQueue.size() && lodPending.empty() && !lodMore && lodResults.empty(); }
    struct LodGroup { ComPtr<ID3D11Buffer> vb, ib; UINT n = 0; FaceSort sort; DXGI_FORMAT ix = DXGI_FORMAT_R32_UINT; bool built = false; UINT inst = 0; bool fadeShown = false, fading = false, inSel = false; double fadeT0 = 0; };
    std::unordered_map<I3, LodGroup, I3Hash> lodGroups[4];   // [level]
    std::unordered_set<I3, I3Hash> lodDirty[4];             // groups to build (again)
    std::unordered_map<I3, I3, I3Hash> lodWaitOn[4]; I3 lodBuildScanAt{ INT_MIN, 0, 0 };   // a group not ready yet: the chunk it was missing (looked at first next time); where the build list was last looked through
    std::unordered_set<I3, I3Hash> chunkMeshed;             // chunks whose mesh has arrived (empty or not)
    std::vector<I3> lodQueue; size_t lodQueuePos = 0; I3 lodQueueAt{ INT_MIN, 0, 0 }; int lodQueueR = -1;   // lodQueue: every offset around you, nearest first (made once per reach); lodQueuePos: how far through it this round is
    I3 lodCleanAt{ INT_MIN, 0, 0 }; bool lodRoundMoved = false; bool lodCleaning = false; size_t lodCleanBucket = 0;   // lodCleaning: forgetting far summaries, a slice of the table a frame
    std::vector<I3> lodPending;   // lodPending: chunks that came into reach as you moved (after the first full round)
    struct LodDraw { int k; I3 g; }; std::vector<LodDraw> lodDraw; std::unordered_set<I3, I3Hash> lodCovered;   // this frame: groups drawn far; level-1 groups they cover (their chunks: not drawn)
    // fading (instead of popping): far groups and chunks cross-fade over FADE_TIME with a fixed pixel pattern (block.hlsl fadeOf / fadeClip)
    static constexpr double FADE_TIME = 0.6;
    std::vector<LodDraw> lodShownList, lodFading; uint64_t lodDrawGen = 0, lodFadeGen = ~0ull;
    std::vector<I3> chunkFading, chunkFadeNew; uint64_t chunkFadeGen = ~0ull;   // (chunks mid-fade; chunks just given a mesh: looked at next frame)   // lodFading: far groups in the middle of a fade (the ones going out are still drawn)
    bool noFades = false;         // (the quick look's pictures: everything at once)
    bool fadeDepthPass = false;   // (the solid depth pass: the few fading things get a pixel shader that leaves out their faded pixels)
    double FadeClock() const;       // the fading clock (s; wraps every 50 000 s - gBlocks.z)
    void UpdateFades();           // each frame after LodSelect: who comes in, who goes out
    void InstW(UINT i, float w);  // a chunk's / far group's w in the origins list (1, or how it fades)
    int lodK = 0, lodDrawn = 0, lodDrawnShown = 0; std::unique_ptr<Chunk> lodTmp;
    LodSummary lodAir;   // (above and below the far copies' heights: nothing)
    std::unordered_map<int, std::shared_ptr<const LodSummary>> lodGenMemo; bool lodMore = false; int lodWaiting = 0;   // lodMore: far groups that could be built are still waiting (this frame's time ran out); lodWaiting: how many (where they are shown)   // untouched chunks boiled down, by height (the generator makes the same at every x, z: once per height)
    int LodReach() const { return lodK > 0 ? settings.renderDistance << lodK : settings.renderDistance; }   // chunks, sideways
    int LodVert() const { return settings.verticalDistance * 2 + 2; }                                        // chunks up and down
    void LodClear();
    void LodSetSummary(I3 c, std::shared_ptr<const LodSummary> sm); void LodSetSummary(I3 c, LodSummary&& sm) { LodSetSummary(c, std::make_shared<const LodSummary>(std::move(sm))); }
    void UpdateLod(); void LodTake(LodResult& r);
    struct LodTodo { double d; int k; I3 g; }; std::vector<LodTodo> lodTodo; size_t lodTodoPos = 0; I3 lodTodoAt{ INT_MIN, 0, 0 }; std::chrono::steady_clock::time_point lodTodoNext{};   // the groups that wait, nearest first, and how far through them this round is
    bool LodBuilt(int k, I3 g, I3 cc) const;
    void LodVisit(int k, I3 g, I3 cc);
    bool lodSelForce = true; int lodSelWait = 0;   // lodSelForce: something went (its place must be filled now); lodSelWait: frames since the last choice
    uint64_t lodSelGen = 1, lodSelDone = 0; I3 lodSelAt{ INT_MIN, 0, 0 }; int lodSelKey[3] = { -1, -1, -1 }; std::vector<LodDraw> lodDrawSel;   // the choice is kept while nothing changed
    bool lodSelRun = false; I3 lodSelCC{ 0, 0, 0 }; std::vector<I3> lodSelTodo; size_t lodSelPos = 0; std::vector<LodDraw> lodDrawNext; std::unordered_set<I3, I3Hash> lodCoveredNext;   // a new choice being made, a slice each frame
    void LodSelect();
    // ---- the fog grid (smooth fog): 160 x 90 x 64 cells following the camera, worked out a little more each frame
    static constexpr int FOGW = 160, FOGH = 90, FOGD = 64;
    ComPtr<ID3D11Texture3D> fogCell[2], fogSum; ComPtr<ID3D11UnorderedAccessView> fogCellUAV[2], fogSumUAV; ComPtr<ID3D11ShaderResourceView> fogCellSRV[2], fogSumSRV;
    ComPtr<ID3D11PixelShader> psFogGrid; int fogCur = 0; bool fogHistOk = false; float fogSteady = 1; bool noDrops = false;   // fogSteady: 0 as it flickered before (the quick look compares)
    bool fogGridNow = false;
    void RenderFogGrid();
    V3 fogLastCam{ 0, 0, 0 }, fogLastFwd{ 0, 0, 1 }, camFwdNow{ 0, 0, 1 };   // (camFwdNow: this frame's view direction)
    // ---- the cooked world in use: portals (rooms you can't see aren't drawn), a reflection picture per room, the lamps' light baked
    bool cookUse = false, cookCullOn = false, cookLitOn = false;
    std::unordered_map<I3, std::vector<uint16_t>, I3Hash> cookChunkRooms; std::vector<uint8_t> cookVis;
    int cookHidden = 0, cookHiddenShown = 0, cookCamRoom = 0, cookSeenRooms = 0;
    struct CookProbeInfo { int room = 0; V3 pos; I3 lo, hi; };
    std::vector<CookProbeInfo> cookProbes; int cookProbesReady = 0;   // (ready: how many the pictures have, 0 while they are taken)
    static constexpr int PROBE_RES = 128, PROBE_MIPS = 8;
    std::vector<uint16_t> cookProbePx;   // while taking them: 6 sides per room, RGBA (half floats)
    ComPtr<ID3D11Texture2D> cookCubeTex; ComPtr<ID3D11ShaderResourceView> cookCubeSRV;
    struct CookBake { bool on = false, grab = false, grabbed = false; int i = 0, face = 0, frame = 0, wait = 0; V3 feet; double yaw = 0, pitch = 0; } cookBake;
    I3 cookLitLo{ 0, 0, 0 }, cookLitN{ 0, 0, 0 }; bool cookLitHave = false;
    ComPtr<ID3D11Texture3D> cookLitTex, cookDirTex; ComPtr<ID3D11ShaderResourceView> cookLitSRV, cookDirSRV;
    ComPtr<ID3D11Buffer> cbCook;
    struct alignas(16) CookCB { float cook[4], litO[4], litS[4], fogG[4], fogR[4], fogJ[4], lavaM[4], lavaH[4], ambV[4], ambS[4]; float pos[64][4], lo[64][4], hi[64][4]; };   // (b13: the cooked world and the fog grid)
    CookCB cookCB{};
    void UploadCookCB();
    bool CookInArea(V3 p) const;
    double CookLampFar() const { return std::clamp((double)settings.lampDistance, 16.0, 256.0) * 0.6; }   // past this, the lamps' baked light only (they fade over the 2/3 before)
    void UploadCookLight(const CookLit& L);
    bool CookChunkSeen(I3 c) const;
    // ---- ambient lights (objects): each fills its room (air up to the walls, doors and its reach, spilling a little further). The blocks of air
    // around you (128 x 64 x 128) know whose room they are in (up to two where they blend); the card gets that and each light's colours
    struct AmbRt { std::shared_ptr<const AmbientFill> fill = std::make_shared<AmbientFill>(); uint64_t sig = 0; V3 pos{ 1e30, 0, 0 }; float reach = -1; int blend = -1; int glass = -1; double age = 99; };
    std::unordered_map<uint32_t, AmbRt> ambRt; std::vector<uint32_t> ambOrder; size_t ambBreakN = 0;
    std::future<AmbientFill> ambFut; bool ambBusy = false; uint32_t ambJobId = 0;   // a fill on its own thread (on a copy of the chunks: no stutter)
    static constexpr int AMBX = 128, AMBY = 64, AMBZ = 128;
    I3 ambOrigin{ INT_MIN, 0, 0 }, ambVolOrigin{ INT_MIN, 0, 0 }; std::vector<uint8_t> ambVolCpu; bool ambOn = false; uint32_t ambRoomGen = 0;
    std::future<std::vector<uint8_t>> ambVolFut; bool ambVolBusy = false, ambVolAgain = false; I3 ambVolJobOrigin{ 0, 0, 0 };   // the volume is put together on its own thread (it can take a while)
    ComPtr<ID3D11Texture3D> ambVolTex; ComPtr<ID3D11ShaderResourceView> ambVolSRV, ambObjSRV; ComPtr<ID3D11Buffer> ambObjBuf; size_t ambObjCap = 0;
    struct AmbGpuC { float c[6][4]; float fog[4]; };
    uint64_t AmbSig(const AmbRt& r) const;
    void UpdateAmbient(double dt);
    mutable std::unordered_map<I3, std::unique_ptr<Chunk>, I3Hash> roomPeek;   // chunks that are not loaded, read from disk for the ambient lights' fills (whole rooms, even far ones)
    mutable int peekBudget = 6;   // chunks read from disk a frame (more would stutter: the fills wait for the next frame)
    const AmbientSettings* AmbientAt(V3 p) const;
    // ================================================================== loading: before playing, everything gets ready - the world and its meshes, the far copies,
    // the ambient lights, every lamp's baked shadow
    bool loadingOn = false; int loadStep = 0, loadStable = 0, lshStaticBaked = 0; size_t loadLastLoaded = 0;
    double loadT = 0, loadStepT = 0; std::string loadWhat; float loadFrac = 0, loadShown = 0; int loadLampsDone = 0, loadLampsAll = 0;
    bool Frozen() const { return (playMode || bench.loading || titleWorldOn) && loadingOn; }
    void BeginLoading();
    void NextLoadStep() { loadStep++; loadStepT = 0; loadStable = 0; }
    void FinishLoading();
    void UpdateLoading(double dt);
    void DrawLoading(ImDrawList* dl, float vx, float vy, float cw, float ch);
    BlockId HoleFiller(I3 c) const;
    void FillHole(I3 c);
    void GoNear(I3 c) { player.feet = { c.x + 0.5, c.y + 1.5, c.z + 0.5 - 3 }; player.flying = true; player.yaw = 0; player.pitch = -0.35; }
    void LeakUI(const char* id, int leak, I3 at, const std::vector<I3>& gaps, bool roofless);
    void DrawLeak(ImDrawList* dl, const std::vector<I3>& path, const std::vector<I3>& gaps, I3 at);
    // ---- lava lights what is around it: a top-down map of the lava near you (128 x 128 blocks: how much of each column is lava and how
    // high its top is), blurred by its smaller copies on the graphics card. Made again when you move or every half a second
    static constexpr int LAVAN = 128;
    ComPtr<ID3D11Texture2D> lavaTex; ComPtr<ID3D11ShaderResourceView> lavaSRV; ComPtr<ID3D11RenderTargetView> lavaRTV;
    I3 lavaAt{ INT_MIN, 0, 0 }; int lavaBase = 0; double lavaAge = 99; bool lavaAny = false; std::vector<uint16_t> lavaPx; uint64_t lavaSig = 0;
    struct LavaTops { bool have = false; uint32_t ver = 0; int8_t top[256]; }; std::unordered_map<I3, LavaTops, I3Hash> lavaTops;
    void UpdateLavaMap();
    void CookFrame(const XMMATRIX& vp, FrameCB& fc);
    // ---- taking the rooms' reflection pictures: the camera goes to each room in turn (a few frames per side, so the light settles)
    void StartProbeBake();
    void FinishProbeBake(bool keep);
    void CookBakeStep();
    void GrabProbeFace();
    // ================================================================== the built game: started from its pak (no editor), and the editor's Build window that makes it
    bool gameOnly = false; std::string builtName, savedDir; std::shared_ptr<PakReader> gamePak;
    static std::string U8(const std::wstring& w);
    static std::wstring SelfExeW() { wchar_t p[32768]; DWORD n = GetModuleFileNameW(nullptr, p, 32768); return std::wstring(p, n); }
    // a pak next to the program (its own name first, then any) or glued onto the program itself: this is a built game
    bool DetectBuiltGame();
    void StartBuiltGame();
    std::string SavesHome() const { return gameOnly ? savedDir : projectDir; }   // (its "saves" folder: the journeys. A built game's project sits packed and can't be written)
    std::string SavesRoot() const { return gameOnly ? savedDir + "\\saves" : projectDir + "/saves"; }   // (a built game: Saved Games\<its name>)

    bool buildOpen = false; BuildConfig buildCfg; std::string buildCfgFor;
    struct BuildJob { std::atomic<int> done{ 0 }, total{ 1 }; std::atomic<bool> finished{ false }; std::mutex mx; std::string msg, err, outExe, outDir; uint64_t bytes = 0; double secs = 0; };
    std::shared_ptr<BuildJob> buildJob;
    std::string BuildOutDir() const { return buildCfg.outDir.empty() ? ExeDir() + "builds\\" + safeFileName(buildCfg.exe, "Game") : buildCfg.outDir; }
    static std::string IconPng(const std::string& file);
    static bool SetExeIcon(const std::wstring& exe, const std::string& png);
    void StartBuild();
    void BuildWindow();
    void CookWindow();

    // ================================================================== the hero in play: hurt, his body model
    float playerInvuln = 0; uint32_t enemyRand = 12345;
    float Rand01() { enemyRand = enemyRand * 1664525u + 1013904223u; return (enemyRand >> 8) / 16777216.f; }
    V3 PlayerMiddle() const { return player.feet + V3{ 0, player.height * 0.55, 0 }; }
    Box3 PlayerBox() const;
    bool SolidAt(int x, int y, int z) const;   // a solid block (not loaded yet: solid too, so nothing falls out of the world)
    std::set<std::string> goneForGood;   // "world#id": broken for good this play (breakables that never come back)
    static bool BoxesTouch(const Box3& a, const Box3& b) { return a.lo.x < b.hi.x && a.hi.x > b.lo.x && a.lo.y < b.hi.y && a.hi.y > b.lo.y && a.lo.z < b.hi.z && a.hi.z > b.lo.z; }
    void HurtPlayer(float dmg, V3 from, const std::string& by, uint32_t striker = 0, float feel = 1);
    const WorldObject* ObjById(uint32_t id) const { for (const WorldObject& o : objects) if (o.id == id) return &o; return nullptr; }
    std::string GoneKey(uint32_t id) const { return CurrentWorld() + "#" + std::to_string(id); }
    // ---- the hero's body: the Player window's body model, posed by the hero animator (heroanim.h), shown whole (third person)
    ModelGpu bodyFull; WorldObject bodyAt; bool bodyReady = false;
    void UpdateBody(double dt);
    void DrawBody(int pass, V3 cam, bool cameraView);
    // ---- physics: dynamic objects fall, tip over, roll, bounce, stack, float or sink; the hero pushes them (play only: back where they were put after)
    struct PhysRt { RigidBody b; V3 mid{ 0, 0, 0 }; float hitCool = 0; };
    struct PhysHomeT { V3 pos; double yaw = 0, pitch = 0, roll = 0; };
    std::map<uint32_t, PhysRt> physRt; std::map<uint32_t, PhysHomeT> physHome; double physAcc = 0, physIdle = 0;
    PhysRt* PhysOf(WorldObject& o);
    void PhysWriteBack(WorldObject& o, const PhysRt& r);
    void PhysicsHome();
    WorldObject* PhysBodyAt(V3 at, double g);
    void PhysPush(V3 at, V3 J) { if (!playMode) return; if (WorldObject* o = PhysBodyAt(at, 0.1)) if (PhysRt* r = PhysOf(*o)) physImpulse(r->b, at, J); }
    void PhysBlast(V3 at, double reach, double strength);
    void UpdatePhysics(double dt);
    // ---- breakable objects: hit with what they need, they shake, then shatter (pieces of their own model, a burst, a sound); what was in them comes out
    struct BreakRt { float hp = -1; bool broken = false; float back = -1, shake = 0; };
    std::map<uint32_t, BreakRt> breakRt;
    bool BrokenNow(const WorldObject& o) const;
    WorldObject* BreakableAt(V3 at, double g);
    ParticleSettings BreakBurst(const BreakSettings& B, bool big);
    void HitBreakable(WorldObject& o, const std::string& weapon, bool missile, bool charged, float base, V3 at, V3 dir);
    void SpawnObjectDebris(const WorldObject& o, bool explode, V3 push);
    void BreakObject(WorldObject& o, V3 dir);
    void BreakableState();
    void UpdateBreakables(double dt);
    // ---- broken things: the model in pieces (explode: little cubes; fracture: a few big chunks), flung and tumbling
    struct DebrisSet { std::vector<ModelGpu> pieces; std::vector<V3> centres; };
    std::map<std::string, DebrisSet> debrisSets;
    struct Debris { std::string set, model; int piece; V3 pos, vel, ax, ay, az, spinAxis; double spin, scale; float life, maxLife; };
    std::vector<Debris> debris;
    bool ModelTriangles(const std::string& name, std::vector<Vtx>& out, bool& mesh);
    DebrisSet& DebrisOf(const std::string& model, bool explode);
    void UpdateDebris(double dt);
    // draws a model's mesh (or a piece of it) with any axes: pos is where its pivot goes
    void DrawModelPiece(const std::string& model, int pass, V3 cam, V3 pos, V3 ax, V3 ay, V3 az, const ModelGpu& g);
    void DrawDebris(int pass, V3 cam);
    // ================================================================== sounds (WAV, played with XAudio2, built into Windows)
    IXAudio2* xa = nullptr; IXAudio2MasteringVoice* master = nullptr; bool audioOk = false; int masterChannels = 2;
    std::map<std::string, std::shared_ptr<WavData>> soundCache;
    // sounds read and decoded in the background (a long music file took 290 ms, each footstep ~10 ms - a hitch the first time each played):
    // play starts them all except music; music is read when it is wanted and starts once it is ready
    struct SndBg { std::mutex mx; std::condition_variable cv; std::deque<std::pair<std::string, std::string>> todo; std::map<std::string, std::shared_ptr<WavData>> done;
                   std::set<std::string> asked; bool quit = false; std::thread th;
                   ~SndBg() { { std::lock_guard<std::mutex> lk(mx); quit = true; } cv.notify_all(); if (th.joinable()) th.join(); } } sndBg;   // (the reader only touches this: safe to stop here at the latest)
    void SoundsInBackground(const std::vector<std::string>& files, bool first);   // (first: ahead of the rest)
    bool SoundReady(const std::string& file);   // in memory now (else asked for in the background)
    void StopSoundBackground();
    SoundUse musicPending; float musicPendingFade = 0, musicPendingFrom = 0; bool musicWaiting = false;   // music asked for, still being read
    struct Voice { IXAudio2SourceVoice* v = nullptr; std::shared_ptr<WavData> keep; int tag = 0; std::shared_ptr<WavData> keep2; };   // keep2: a music loop's baked copy
    std::vector<Voice> voices; uint32_t soundSeed = 12345;
    PlayerSounds playerSounds; float stepDist = 0;
    void InitAudio();
    IXAudio2SubmixVoice* gameMix = nullptr; UINT32 mixRate = 48000; float muffleNow = 0;   // (the logarithm of where the filter stands)
   
    void UpdateMuffle(double dt, bool under);
    // ---- echo and reverb from the world (app_echo.cpp, roomsound.h)
    IXAudio2SubmixVoice* roomMixV = nullptr; IUnknown* roomFx = nullptr; RoomProbe roomProbe; RoomSound roomNow; int roomTab = 0; std::string playerTabWant;   // (playerTabWant: the Player window opens on this tab)   roomTab: its settings are open (heard in the editor too)
    void RoomStart(); void RoomStop(); void UpdateRoom(double dt); void RoomTab(); bool RoomSelfTest();
    // ---- sounds on the animations' frames (clipsounds.h): from the project's *sounds*.json
    ClipSounds clipSounds; ClipListener clipListen; std::vector<std::string> clipSoundFiles; std::string clipSoundsError, clipMissingNames; int clipMissing = -1; std::map<std::string, int> clipPlayed;   // (played: counted, for the tests)
    CombatClips heroCombatClips; WeaponDraw::Stage drawStageWas = WeaponDraw::Away; float landWait = 0, landHeard = 0; int hitSoundSwing = -1, hitSounds = 0;
    void LoadClipSounds(); void ClipSoundsTab(); void ImportSoundPacks(); int SoundPackSlots(const SurfaceSet& pack);
    void PlayClipSet(const std::string& set, float vol, float pitch, const V3* at); void PlayClipMark(const ClipMark& k, const V3& at);
    bool ClipEvent(const char* what, const V3& at, float vol = 1);   // something happened (a cut lands, a parry): its sound (false: none for it)
    void BladeSound(bool bash, bool bleeds, const V3& at); bool HeroClipsSound() const; void HeroClipSounds(const MeshModel& m, double dt);
    void ShutdownAudio();
    std::string SoundsDir() const { return projectDir + "/sounds"; }
    std::shared_ptr<WavData> LoadSound(const std::string& file);
    float SoundSeconds(const std::string& file) { auto w = LoadSound(file); return w ? w->seconds() : 0.f; }
    std::vector<std::string> SoundFiles() const;
    // plays a sound; at: a place in the world (quieter far away, from the side it comes from); tag: to stop it later
    IXAudio2SourceVoice* PlaySound(const SoundUse& s, float vol = 1, const V3* at = nullptr, int tag = 0, bool loop = false);
    // ---- music loops (the Audio editor): each track's loop points, baked with its seam crossfaded in (kept while the settings stay)
    mc::MusicLoops musicLoops; UINT32 musicFrom = 0;   // musicFrom: the editor plays from a point (frames)
    struct BakedEntry { mc::MusicLoop L; std::shared_ptr<WavData> src, out; mc::LoopFrames lf; };
    std::map<std::string, BakedEntry> bakedLoops;
    std::shared_ptr<WavData> BakedLoop(const std::string& file, const std::shared_ptr<WavData>& w, const mc::MusicLoop& L, mc::LoopFrames& lf);
    // two buffers, back to back (no gap): the untouched track up to where the loop has been changed, then the baked one, its loop
    // repeating forever. from: the frame to start at (past the loop's end: from its start)
    bool SubmitLoop(IXAudio2SourceVoice* v, const WavData& orig, const WavData& bk, const mc::LoopFrames& lf, UINT32 from);
    // a set of sounds: one of them, at random (never the same twice in a row)
    IXAudio2SourceVoice* PlaySound(const SoundSet& set, float vol = 1, const V3* at = nullptr, int tag = 0);
    // sound groups (Options > Sound): each its own volume, times the master
    enum { SND_WORLD, SND_WEAPONS, SND_MOVEMENT, SND_ENEMIES, SND_MENUS, SND_MUSIC };
    int soundCat = SND_WORLD; float soundPan = 0;   // soundPan: the next sound comes from this side (-1 left .. 1 right)
    float CatVolume(int cat) const;
    // the dark zones (Lorey's): how far he is in one (0 out .. 1 in, quick to change at the wall), how deep (0 its side .. 1 its deepest);
    // Wren's lantern there (true: lit, at); the zones for the final picture
    float heroDarkIn = 0, heroDarkDeep = 0; bool shotLantern = false; V3 shotLanternAt{ 0, 0, 0 };   // (shot...: the test pictures' lantern)
    void DarkZoneStep(double dt);
    bool DarkLantern(V3& at) const;
    void DarkZoneCB(LookCB& lc) const;
    std::vector<EnvZone> DarkZonesNow() const;   // the world's dark zones; the world's own air "dark": all of it one (its edge, far-seeing)
    template <class... A> IXAudio2SourceVoice* PlaySoundIn(int cat, A&&... a) { int k = soundCat; soundCat = cat; IXAudio2SourceVoice* v = PlaySound(std::forward<A>(a)...); soundCat = k; return v; }
    // the editor for a set: each sound with its own settings; add one, or import several at once
    bool SoundSetEdit(const char* id, SoundSet& set);
    void StopSounds(int tag);
    void UpdateAudio();
    std::vector<std::string> PickFiles(const char* filter, const char* title);
    void ImportSounds();
    // picks a sound and sets how it plays: file, play button, volume, pitch, random pitch (and the cut, if asked)
    bool SoundEdit(const char* id, SoundUse& s, bool cut);
    // ---- the soundtrack (OST): music lives in its own list (the project's sounds/music folder; picked as "music/<file>")
    static constexpr int TAG_MUSICPREVIEW = 37; std::string musicPreviewing;
    std::vector<std::string> MusicFiles() const;
    std::set<std::string> musicMarked;   // sounds made music (the Audio editor lists them with the soundtrack): the project's music_list.txt
    // the in-game HUD (app_hud.cpp; hud.h): bars, minimap, quest, lock-on, finisher prompt
    StaminaPool stam; float mana = 100, hudHealthLag = 100, hudHealthWait = 0, hudStaminaLag = 100, hudStaminaWait = 0;
    struct QuestNow { bool on = false; std::string name, objective, marker; } quest;   // the current quest (event actions set it)
    uint32_t heroLockId = 0; bool hudFinisherNow = false; int heroSwingSeen = -1; Move heroMoveSeen = Move::None;
    MinimapImage hudMapBuild, hudMapShown; int hudMapRow = 0, hudMapCX = 0, hudMapCZ = 0; bool hudMapDone = false; double hudMapAt = -10; ComPtr<ID3D11Texture2D> hudMapTx; ComPtr<ID3D11ShaderResourceView> hudMapSRV; std::vector<uint32_t> hudTexAvg;
    void GameHud(ImDrawList* dl); void HudVitals(ImDrawList* dl); void HudMinimap(ImDrawList* dl); void HudQuest(ImDrawList* dl); void HudCombat(ImDrawList* dl);
    void HudLockOn(ImDrawList* dl, float x0, float y0, float x1, float y1); void UiArrow(ImDrawList* dl, ImVec2 c, int dir, bool on, float s, float alpha = 1); void UiThinBar(ImDrawList* dl, ImVec2 a, float w, float v, float px, uint32_t rgb, float alpha = 1); void HudTargetBar(ImDrawList* dl, ImVec2 sp, float hp, float st, bool stunned); void HudFinisherPrompt(ImDrawList* dl, const char* key, const char* label = "Finisher");
    void HudMinimapStep(); uint32_t TexAverage(int layer);   // a texture's average colour (0xAABBGGRR; 0 see-through all over), worked out once
    uint32_t HudColumn(int x, int z, int& h); void HudPickTarget(); bool SeesFrom(V3 eye, V3 at) const; bool HudTargetPos(V3& at) const;
    void HudStaminaStep(float dt, bool sprinting); bool QuestMarkerPos(V3& at) const;
    void LoadProjectData(); void LoadMusicMarked(); void SaveMusicMarked(); void MakeMusic(const std::string& file, bool on);
    static std::string MusicTitle(const std::string& f);
    void ImportMusic();
    void PreviewMusic(const std::string& file);
    bool MusicEdit(const char* id, SoundUse& s);
    void SoundtrackTab();
    // ---- the Audio editor: a piece of music's loop points (an intro once, then a loop), its tempo as a grid to snap them to, the seam
    static constexpr int TAG_AUDIOED = 45;
    bool audioEdOpen = false, focusAudioEd = false; std::string aeFile;
    std::shared_ptr<WavData> aeWav; std::vector<float> aePkMin, aePkMax; static constexpr int AE_BLOCK = 64;   // peaks: min / max of every 64 frames (the waveform)
    float aeV0 = 0, aeVLen = 0, aeCursor = 0; int aeSnap = 2, aeDrag = 0; bool aeRestart = false, aeSave = false;
    IXAudio2SourceVoice* aeVoice = nullptr; UINT32 aeFrom = 0; bool aeLoopPlay = false;
    std::future<mc::BpmGuess> aeBpmFut; bool aeBpmBusy = false; std::string aeBpmFor; std::vector<double> aeTaps;
    mc::MusicLoop aeJumpFor; float aeJump = 0; bool aeJumpKnown = false;
    void OpenAudioEditor(const std::string& file) { audioEdOpen = true; focusAudioEd = true; if (!file.empty() && file != aeFile) { AeStop(); aeFile = file; aeWav = nullptr; } }
    void AeStop() { if (aeVoice) { StopSounds(TAG_AUDIOED); aeVoice = nullptr; } }
    bool AePlaying();
    float AePos();
    void AePlay(float from);
    static std::string AeTime(float s) { if (s < 0) s = 0; int m = (int)(s / 60); char b[32]; snprintf(b, sizeof b, "%d:%06.3f", m, s - m * 60); return b; }
    void AeLoadTrack();
    void AudioEditor();
    void SavePlayerSounds() { if (!projectDir.empty()) savePlayerSounds(projectDir + "/player_sounds.txt", playerSounds); }
    // ---- surfaces: what the block under the hero is made of changes his steps (Surfaces tab)
    SurfaceSet surfaces = defaultSurfaces(); int surfEd = 0;
    void SaveSurfaces() { if (!projectDir.empty()) saveSurfaces(projectDir + "/surfaces.txt", surfaces); }
    Surface* SurfaceUnder();
    void SoundsTab();
    // ---- the Surfaces tab: what blocks are made of, and how the hero sounds on each
    void SurfacesTab();
    // Play mode: steps, jumping, landing
    void UpdatePlayerSounds(double dt, bool landed, float fallSpeed, bool jumped);

    // ---- screenshots: walk with these keys
    // ---- his cockpit (app_cockpit.cpp)
    struct alignas(16) CockpitCB { float vp[16]; float sun[4], sky[4], flash[4], ahead[4], window[4]; };
    ComPtr<ID3D11VertexShader> vsCockpit; ComPtr<ID3D11PixelShader> psCockpit, psCockpitDepth, psHudDepth, psCockpitGlow; ComPtr<ID3D11VertexShader> vsCockpitGlow; ComPtr<ID3D11Buffer> vbCockpitGlow; ComPtr<ID3D11Buffer> cbCockpit; ComPtr<ID3D11ShaderResourceView> cockpitNumSRV;
    // starting him up when play begins: the cockpit's own clip, and his
    CockpitClips cabinClips; std::string cabinClipsFor; std::map<std::string, std::vector<size_t>> cabinSpots; const void* cabinSpotsFor = nullptr; CockpitLights cabinLights; std::vector<PVtx> cabinGlow; float mechBoot = -1; bool demoBoot = false; size_t bootKey = 0; bool bootSaid = false;   // mechBoot: how far into it (seconds), -1: he runs
    void MechBootStart(bool again = false); bool bootAgain = false; void MechBootStep(double dt); void CockpitEvent(const std::string& e, bool heard);
    std::vector<std::string> sayNext; float sayWait = 0; void MechSay(const std::vector<std::string>& lines); void MechSayStep(double dt);   // the system's voice: sounds/voice/sys_<line>.wav, one after the other
    CockpitWindow cabinWindow; Cockpit cabin; ModelGpu cabinGpu, pilotGpu; bool cabinOk = false, pilotOk = false; float pilotT = 0, mechFreeYaw = 0, mechFreePitch = 0, cabinSun = 0, cabinFlash = 0; double cabinYaw = 0, cabinPitch = 0; bool mechFree = false; V3 cabinSunDir{ 0, 1, 0 };   // mechFree: he looks round, the mech keeps its aim
    // what his screens show (app_battle.cpp): three pictures in one texture
    ScreenPic screenPic[3]; CockpitScreen screenGlass[3]; const void* screenFor = nullptr; double screenAt = -1, mechScreenT = 0; MechFace mechFace; std::string mechFaceFor; ComPtr<ID3D11Texture2D> screenTx; ComPtr<ID3D11ShaderResourceView> screenSRV; ScreenNow CockpitScreens(); void CockpitScreensPaint(const MeshModel& cm);
    // what he does to the world: shells, blocks that break, dust
    struct MechShell { std::string gun; V3 at, dir, from{ 0, 0, 0 }; uint32_t by = 0; double speed = 160, range = 220, gone = 0; float t = 0; }; std::vector<MechShell> mechShells; Destruct destruct; float destructT = 0, crumbleT = 0, destructMs = 0; int mechSmashed = 0;
    double MechK() const; uint32_t BlockRgb(BlockId v); void PlayFar(const std::string& file, V3 at, float vol, float pitch, double reach); void MechDust(int foot, float much, bool ring) { MechDustAt(mech, mechDef, mechRig, foot, much, ring); } void MechDustAt(const Mech& a, const MechDef& d, const MechRig& rig, int foot, float much, bool ring); void MechBroke(const std::vector<Broke>& b, V3 at, float force); void DestructStep(double dt); std::string MechBurstSound(); void MechBurst(const MechGun& g, V3 on, V3 dir, const Hit* h, uint32_t by = 0, uint32_t direct = 0xFFFFFFFFu, V3 from = V3{ 0, 0, 0 }); void MechShellsStep(double dt);
    bool CockpitOn() const { return mechOn && mechCockpit && cabinOk && playMode && !player.flying; } void CockpitStep(const CockpitNow& n, double dt); void DrawCockpit(const FrameCB& fc, bool depthOnly); bool CockpitSees(V3 dir) const;
    void CabinAxes(V3& right, V3& back) const { const double h = mech.heading + mech.torso * 3.14159265358979 / 180; right = V3{ std::cos(h), 0, -std::sin(h) }; back = V3{ -std::sin(h), 0, -std::cos(h) }; }
    // ---- the mech (E1; app_mech.cpp)
    struct MechTracer { V3 from, dir; double len = 0; float t = 0; bool heavy = false; float beam = 0; uint32_t color = 0; };   // beam: a laser's, seen all along for so many seconds
    struct MechGlow { V3 at; float t = 0, range = 8, k = 2; V3 tint{ 1.0, 0.72, 0.36 }; };                    // a muzzle's flash, an impact's
    struct MechPicture { bool ok = false; WorldObject at, gunAt[2]; ModelGpu body, gun[2]; bool gunOn[2] = { false, false }; };
    MechBook mechBook; bool mechDirty = false, mechWin = false, mechOn = false, mechCockpit = false, mechCamSet = false, mechDemoFire = false; MechClips mechDemo;   // mechOn: he is driven now, instead of a hero
    MechDef mechDef; MechRig mechRig; MechClips mechClips; std::string mechFor; Mech mech; MechPicture mechPic;
    double mechAimYaw = 0, mechAimPitch = 0, mechAimHeading = 0; V3 mechAim{ 0, 0, 0 }, mechEye{ 0, 0, 0 }; double mechCamY = 0, mechCamAt = 0; float mechHintT = 0; uint32_t mechSeed = 77; int mechStepLast = -1, mechHits = 0; MechCalm mechCalm; Mech mechSeen;
    std::vector<MechTracer> mechTracers; std::vector<MechGlow> mechFlash; IXAudio2SourceVoice* mechGunV[2] = { nullptr, nullptr };
    // mechs on the map, and what shots do to a mech (app_foes.cpp)
    struct FoeMech { MechDef def; MechRig rig; MechClips clips; std::string key, shownAs; Mech m; MechPicture pic; MechBrain brain; MechBody body; bool fresh = false, bodyOk = false, settled = false, sees = false, target = false; V3 at{ 0, 0, 0 }; double yaw = 0; float smokeT = 0, coolT = 0; int tick = 0; IXAudio2SourceVoice* voice[2] = { nullptr, nullptr }; };
    struct MechMet { uint32_t who = 0; int zone = -1; double t = 0; V3 n{ 0, 1, 0 }; };   // who: 0 - the player's own
    std::map<uint32_t, FoeMech> foeMechs; MechBody ownBody; bool ownBodyOk = false; std::map<std::string, int> shotLast; uint32_t foeLook = 0; float foeLookT = 0, mechHitT = 0, foeIncoming = 0, foeMs = 0; std::string placingMech;
    // what breaks off a mech and flies: an arm with its gun; booms that come one after the other; being hit, as the pilot feels it
    struct MechScrap { MechPiece p; Mech snap; MechDef def; ModelGpu gpu[2]; WorldObject at[2]; bool on[2] = { false, false }; std::string model[2]; std::vector<MeshVert> base[2]; std::vector<char> mine[2]; float smokeT = 0; bool drawn = false; };
    struct MechBoomSoon { float in; V3 at; float much; }; std::vector<MechScrap> mechScraps; std::vector<MechBoomSoon> mechBooms; std::map<uint32_t, float> hurtFxT; std::string pilotHit; float pilotHitT = 0, pilotHandT = 20, mechDying = -1, mechAlarmT = 0; V3 mechShove{ 0, 0, 0 }; bool foeWarm = false;
    void FoeStill(FoeMech& f); void FoesReset(); void MechWarm(); void MechLoseArm(uint32_t who, int socket, V3 from); void ScrapsStep(double dt); void ScrapVerts(MechScrap& s); void MechHurtFx(uint32_t who, const Mech& a, const MechDef& d, const MechRig& rig, double dt); void MechCrash(const Mech& a, const MechDef& d, const MechRig& rig, bool less); void PilotHit(V3 from, int feel, bool big); void MechRam(FoeMech& f, uint32_t id);
    float mechOff = -1, mechDenyT = 0; bool mechOffReady = false, mechStartHeld = false, mechDemoStart = false;   // mechOff: how long he has been dark (-1: he isn't)
    static double MechBig(const MechDef& d, const MechRig& rig); bool FoeMake(const WorldObject& o, FoeMech& f); void FoesClear(); void FoesEditor(); void FoesStep(double dt); void FoeDark(FoeMech& f); void DrawFoes(int pass, V3 cam); const MechBody& FoeBody(FoeMech& f); const MechBody& OwnBody();
    V3 MechWalk(V3 at, V3& v, bool& g, const Mech* self, double k, double dt); bool MechGroundAt(double x, double z, double fromY, double k, double& y, V3& n) const; V3 MechMiddle() const; void MechSmoke(V3 at, double k, bool thick); void MechBoom(V3 at, float much);
    bool MechMeets(V3 from, V3 dir, double far1, uint32_t by, MechMet& h); void MechStruck(uint32_t who, int zone, float dmg, V3 at, V3 from, uint32_t by, bool big); void MechSplash(const MechGun& g, V3 on, uint32_t by, uint32_t direct, V3 from); void MechShoot(const MechGun& g, V3 mid, V3 at, V3 dir, uint32_t by);
    void MechDark(bool wreck); void MechDarkStep(double dt); void MechFoeHud(ImDrawList* dl); void PlaceMech(const std::string& name); void MechInspector(WorldObject& o); std::string FoesSelfTest(int& n, int bx, int by, int bz);
    // the mech game's menu (app_hangar.cpp): title, main menu, sandbox with the mech on his turntable, the doors
    struct HgPic { ComPtr<ID3D11ShaderResourceView> lit; int w = 1, h = 1; };
    struct HgSound { std::string name; float vol, pitch, in; };
    struct HangarApp {
        bool enabled = true;
        bool on = false, shaders = false, tried = false, solid = false, dragging = false, mouseWas = false, picking = false, fontTried = false, thumbsDone = false; HgScreen screen = HgScreen::Splash; float screenT = 0, time = 0;
        HangarChoice choice; HangarHall hall; HangarCamera cam; HangarLights lights; HangarDoors doors; float doorT = 0; bool deploying = false, deployed = false, doorsOpening = false;
        std::string shown, next, focus; PrintLine body; float focusT = 0, noteT = 0, xray = 0, backX = 512, mx = 0, my = 0, pressX = 0, pressY = 0; bool settle = false, dragFar = false, padRT = false, padX = false; std::string note, dragId; Mech mech; MechDef def; MechRig rig; MechClips clips; std::string rigFor; MechPicture pic; double yaw = 0.45, vy = 0, tilt = 0, zoom = 1; float spinT = 0, spinV = 0; double top = 38;
        int slot = 0, paintSel = 0; std::string from = "sandbox"; float hsv[3] = { 0, 0, 0 }; std::vector<HgItem> items; std::string ask; std::vector<std::pair<std::string, std::function<void()>>> answers; std::string askFrom;
        std::map<std::string, HgPic> pics; std::map<std::string, ComPtr<ID3D11ShaderResourceView>> thumbs; std::map<std::string, ComPtr<ID3D11ShaderResourceView>> painted; std::vector<std::string> paintedOrder; std::map<std::string, std::pair<int, std::vector<uint8_t>>> masks; std::vector<HgSound> sounds; ImFont* font[4] = {};
        ComPtr<ID3D11VertexShader> vs, vsShadow, vsHolo; ComPtr<ID3D11PixelShader> ps, psShadow, psHolo, psGlow, psThumb; ComPtr<ID3D11Buffer> cb, vb; ComPtr<ID3D11SamplerState> samp;
        ComPtr<ID3D11Texture2D> msTex; ComPtr<ID3D11RenderTargetView> msRTV; ComPtr<ID3D11DepthStencilView> msDSV, shDSV; ComPtr<ID3D11ShaderResourceView> shSRV; int w = 0, h = 0, samples = 4;
    } hg; XMFLOAT4X4 hgVP{};
    bool HgOpen(); void HgClose(); void HgFrame(float dt); void HgRender(); void HgKey(WPARAM k, bool repeat); void HgGo(HgScreen s); void HgDo(const std::string& id); void HgBack(); void HgSnd(const char* name, float vol = 1, float pitch = 1, float in = 0); void HgItems(bool under = false); void HgShow(const std::string& mech); void HgPickMech(const std::string& name); void HgFocus(const std::string& id); void HgWear(const MechDef& d); void HgTryGuns(int only); bool HgPutIn(int place, const std::string& what); bool HgPlaceAt(int place, V3& at) const; void HgInside(const std::function<void(const V3&, const V3&, const V3&, const V3&, float, float, float)>& box); void HgStep(float dt); void HgDraw(ImDrawList* dl); void HgDoorsDraw(ImDrawList* dl); void HgDoorsPlay(float dt); void HgFontStep(); void HgSave(); void HgThumbs(); void HgAsk(const std::string& text, std::vector<std::pair<std::string, std::function<void()>>> answers); void HgStartGame();
    void HgOptField(ImDrawList* dl, ImVec2 a, ImVec2 b, int kind, const char* label, float size, float s, float alpha); float HgOptHint(ImDrawList* dl, ImVec2 at, const std::string& key, const std::string& what, float s, float alpha); void HgOptBack(ImDrawList* dl, float alpha);   // (the Options menu in its look)
    const HgPic& HgPicture(const std::string& name); bool HgReady(); void HgDrawObject(const WorldObject& o, const ModelGpu& g); void HgPut(const V3& at, double turn); std::string HgSelfTest(int& n); std::string HgDeployTest(int& n); uint32_t HgPaintNow(int which);
    ComPtr<ID3D11ShaderResourceView> HgPaintTex(const MeshModel& m, const std::string& mask, const uint32_t c[2]);
    void TakeNewFiles(); bool GuessCockpits(); void TakeMechClips(const std::string& path, const MeshModel& m); void LoadMechs(); void SaveMechs(); bool MechReady(const MechDef& d, MechRig& rig, MechClips& c, std::string& was); bool MechActive(); void MechStart(); void MechStop(); std::string MechSelfTest(int& n); void MechQuiet(); void MechSize();
    void MechDrive(const Controls& c, double dt); const MeshModel* MechGunModel(const MechSocket& s, const MechGun& g);
    void MechPose(const Mech& a, const MechDef& d, const MechRig& rig, MechPicture& p); bool MechMuzzle(int s, const MechGun& g, const MeshModel& gm, V3& at, V3& dir, int barrel = 0) const; void MechDrawPicture(const MechPicture& p, int pass, V3 cam, bool body = true);
    void MechCamera(V3& eye, V3& fwd, double dt); void MechHud(ImDrawList* dl); void MechWindow(); void RenderMechPicture(); std::vector<std::string> MechClipFiles() const;
    int edSel = 0, edGun = -1, edGo = 0, edZone = -1; bool edFire[2] = { false, false }, edMarks = true, mechPicOn = false; float edAimYaw = 0, edAimPitch = 0, edYaw = 0.7f, edPitch = 0.25f, edDist = 1, edFlash[2] = { 0, 0 };
    std::string edFor, edModelWas; Mech edMech; MechRig edRig; MechClips edClips; MechPicture edPic; ImVec2 mechPicWant{ 0, 0 }; int mechPicW = 0, mechPicH = 0; V3 mechPicEye{ 0, 0, 0 }; XMMATRIX mechPicVP = XMMatrixIdentity();
    ComPtr<ID3D11RenderTargetView> mechPicRTV; ComPtr<ID3D11ShaderResourceView> mechPicSRV; ComPtr<ID3D11DepthStencilView> mechPicDSV;

    bool demoDrive = false; Controls demoCtl;   // screenshots: walk with these keys
    static constexpr int TAG_MUSIC = 12;
    // ---- music: one plays, the one before fades out
    IXAudio2SourceVoice* musicV = nullptr; SoundUse musicUse; float musicLevel = 0, musicFadeS = 1;
    struct MusicOut { IXAudio2SourceVoice* v; float level, fade, vol; }; std::vector<MusicOut> musicOut;
    void StopVoice(IXAudio2SourceVoice* v);
    void PlayMusic(const SoundUse& m, float fade, float from = 0);   // from: seconds into it (a track with a loop)
    void StopMusic(float fade);
    void UpdateMusic(double dt);
    // ---- interface sounds: 0 picking something, 1 using it, 2 going back
    double uiSoundAt[5] = { -1, -1, -1, -1, -1 };   // (when each kind last played: not twice at once)
    void PlayUi(int k);
    // ================================================================== the forest tool, flickering lamps, breakable blocks, water
    // the forest tool (slot 10, key 0): paints trees; its presets live in the project (forests.txt)
    ForestSettings forest; std::vector<ForestSettings> forestPresets; std::string forestFor = "\x01"; std::string forestNewName;
    uint32_t forestSeed = 0x2545F491u; bool forestRemoving = false;
    std::vector<TreeSpot> forestPlan; I3 forestPlanAt{ 0, -9999, 0 }; uint32_t forestPlanSeed = 0; double forestPlanAge = 99;   // (the preview: what a click here plants)
    std::string ForestsPath() const { return projectDir + "/forests.txt"; }
    void LoadForestPresets(); void SaveForestPresets();
    void ForestToolClick(double dt, bool L, bool R);
    void ForestBody();
    void DrawForestPreview(ImDrawList* dl);
    FlickerMarks flickers; FlickerMark flickTool;            // flickering lamp blocks (the Flicker tool, slot 7); what it marks with
    ComPtr<ID3D11Buffer> flickBuf; ComPtr<ID3D11ShaderResourceView> flickSRV;
    Breakables breakables; std::string breakTool;            // breakTool: what the "Breakable blocks" tool marks with ("" anything)
    struct Broken { int x, y, z; BlockId was; }; std::vector<Broken> broken;
    struct Flash { V3 pos; float t; V3 col; double range; }; std::vector<Flash> flashes;   // short bright lights (cable sparks ...)   // Play mode: blocks broken (they come back when Play ends)
    // which way a ribbon's width goes at a point: d the way it runs, view from the camera; 0 facing the camera, 1 upright, 2 flat (particles' electric arcs)
    static V3 RibbonSide(int facing, V3 d, V3 view, V3 prev);
    // the nearest spot (a little sideways, or up onto a step) where a body this size fits - never through a wall
    bool FreeSpotNear(V3 feet, double halfW, double height, V3& out);
    // ---- water: splashes (jumping in), rings on the surface, muffled sounds under it
    struct SplashRt { V3 pos; float t; }; std::vector<SplashRt> splashes; bool feetWet = false, headWet = false;
    IXAudio2SourceVoice* underVoice = nullptr; SoundUse underUse; static constexpr int TAG_UNDERWATER = 37;
    void WaterSplash(V3 at, float strength, bool shot);
    void UpdateWater(double dt);
    void BreakBlock(int x, int y, int z);
    std::unordered_set<I3, I3Hash> farDirty;   // (loaded by a shot or for an enemy, too far off to get a mesh: the far copies show them. When you come near they get theirs)
    bool FarChunk(I3 c, I3 pc) const { const int dx = c.x - pc.x, dz = c.z - pc.z, R = settings.renderDistance + 2; return dx * dx + dz * dz > R * R || std::abs(c.y - pc.y) > settings.verticalDistance + 2; }
    bool drawAlways = false;   // (enemies: no distance, no hidden-things check leaves them out)
    void RestoreBroken() { for (auto it = broken.rbegin(); it != broken.rend(); ++it) world->set(it->x, it->y, it->z, it->was); broken.clear(); destruct.clear(); }
    bool TryBreak(int x, int y, int z, const std::string& weapon, bool missile, bool charged);
    // ZS-Engine: the third-person hero. The mouse turns the camera (player.yaw / pitch, as before); walking goes where the camera looks, and the
    // hero turns to face the way he walks (heroYaw). The camera sits behind and above his head and comes in when a wall is in the way.
    double heroYaw = 0; bool heroYawSet = false; V3 heroCamEye{ 0, 0, 0 }; bool heroCamSet = false; float heroCamDist = 3.6f;
    void HeroCamera(V3& eye, V3& fwd);
    // the hero's own moves, played by his body model (heroanim.h): a jump that pushes off when the clip does, crouching, rolling
    HeroClips heroClips; HeroState heroSt; bool heroAnimOn = false;   // heroAnimOn: his body model plays this frame (else the plain jump)
    bool heroJumpPrev = false, heroDodgePrev = false, heroCrouch = false, heroLocked = false, heroSprint = false;
    bool heroCrouchOn = false, heroCrouchKeyPrev = false;
    bool heroTargetOn = false, heroLockKeyPrev = false;   // the target button's state (held, or toggled - Options > Controls > Lock-on button)   // the Crouch key's state (held, or toggled by presses - Options > Controls)
    std::vector<BodyBox> heroBoxes; V3 heroBoxesFeet{ 0, 0, 0 }; bool showHitbox = false;   // his hitbox: his body as it is posed now (bodyshape.h); F4 shows it
    V3 heroMidPrev{ 0, 0, 0 }, heroPull{ 0, 0, 0 }; bool heroEdgePrev = false;               // taking hold of an edge: drawn pulled over to it
    bool HeroTouches(const Box3& b, double grow) const; bool HeroStretched() const; void HeroRoom(const MeshModel& m, double dt); void DrawHitbox(ImDrawList* dl);
    Climber heroClimb; double heroClimbPush = 0; bool heroClimbKeys = false, heroClimbDown = false;   // climbing (heroLedge 4): how long he has walked against it, the keys were let go since, something to climb down at his feet
    ClimbSize HeroClimbSize(const MeshModel& m) const { double k = game.player.bodyScale > 0 ? game.player.bodyScale : std::max(0.3f, game.player.height) / std::max(0.05, m.sy); return { k / 16.0, player.halfW, player.height }; }
    void ClimbDownGo();
    int heroLedge = 0; LedgeSpot heroLedgeAt; double heroLedgeCool = 0; bool heroLedgeUpReady = false;   // on a ledge: 1 hanging, 2 climbing up, 3 climbing out of the water (ledge.h); after letting go, a moment before the next grab
    int heroSwim = 0; double heroSwimLift = 0; float heroSwimPitch = 0; V3 heroDiveVel{ 0, 0, 0 };   // in deep water (v27): 1 on the surface, 2 under it; his swimming box sits this far above the model's origin; tilted up or down under water (degrees); a dive's speed through the air
    V3 heroRollDir{ 0, 0, 1 }, heroRollVel{ 0, 0, 0 }; bool heroRollOn = false;
    HeroClips heroClipsNow; std::string heroSetNow; std::vector<double> heroSetFrom, heroPoseLast; float heroSetXf = 1;   // the clips for what he has drawn (base, ss_, sw_) and the crossfade when that changes
    void HeroControls(Controls& c, bool lockedOn);
    // the block editor: a face glowing on its own, a face varying from block to block
    bool FaceVaryUI(FaceVary& v, const char* label, int baseLayer, const std::string& baseName);
    bool FaceGlowUI(FaceGlow& g, const char* label);
    // a model with its middle at centre (world), turned and sized by the axes (each one block of the model)
    void DrawModelAxes(int pass, const std::string& model, V3 centre, V3 ax, V3 ay, V3 az, V3 cam, const V3* turnAt = nullptr);
    // the editor: marked blocks get a coloured outline (what breaks them: the colour)
    ImU32 BreakerColour(const std::string& b);
    void DrawBreakables(ImDrawList* dl);
    std::vector<std::string> Breakers();
    static std::string BreakerLabel(const std::string& b);
    bool BreakerCombo(const char* id, std::string& v);
    // tool slot 6: fill a hole with water (lava) at once, up to where you click - or empty it again
    int fillKind = 1; std::string fillNote;
    void FillToolClick(bool L, bool R);
    void FillToolInspector();
    // tool slot 7: flicker - lamp blocks marked to flicker (their light and their glow); left marks (sweep to paint), right unmarks
    void FlickToolClick(bool L, bool R);
    void FlickToolInspector();
    uint32_t FlickSeed(int x, int y, int z) const { return (uint32_t)(x * 73856093) ^ (uint32_t)(y * 19349663) ^ (uint32_t)(z * 83492791); }
    float FlickNow(int x, int y, int z) const { const FlickerMark* m = flickers.at(x, y, z); return m ? lampFlicker(*m, GlowTime(), FlickSeed(x, y, z)) : 1.f; }
    void UploadFlickers();
    void DrawFlickers(ImDrawList* dl);
    // ================================================================== cables (tool slot 8): hung from node to node anywhere (off the grid), swaying when touched
    CableSet cables; Cable cableTool; std::vector<V3> cableDraft; uint32_t cableSel = 0;
    Cable looseTool = [] { Cable c; c.length = 2.5f; c.spark = true; c.thick = 0.07f; return c; }();   // (tool slot 9: loose cables)
    std::map<uint32_t, float> cableSparkIn;   // each sparking loose cable: seconds until its next spark
    uint32_t cableRng = 0x9E3779B9u; uint32_t CableRand();   // cableTool: how new ones are made; cableDraft: the nodes clicked so far
    std::map<uint32_t, CableSim> cableSim; std::map<uint32_t, ModelGpu> cableGpu; std::map<uint32_t, V3> cableOrg; std::set<uint32_t> cableDirty;
    CableSim& CableSimOf(const Cable& c);
    void CableEdited(uint32_t id) { cableSim.erase(id); cableDirty.insert(id); lampScanAge = 99; }
    void CablesReset() { cableSim.clear(); for (const Cable& c : cables.cables) cableDirty.insert(c.id); }   // (back as they hang)
    std::string HeldBlockName() const { BlockId b = reg.has(hotbar[hotSel]) ? typeOf(hotbar[hotSel]) : AIR; return b != AIR && reg.has(b) ? reg.get(b).name : std::string("stone"); }
    V3 CablePoint() const;
    uint32_t CableUnderCrosshair(double maxT);
    void CableToolClick(bool L, bool R);
    void LooseToolClick(bool L, bool R);
    bool LooseLook(Cable& c);
    bool CableLook(Cable& c, bool loose = false);
    void CableToolInspector();
    void DrawCablesEditor(ImDrawList* dl);
    void UpdateCables(double dt);
    void CableBlast(V3 at, double reach, double strength);
    void BuildCableMesh(const Cable& c, const std::vector<V3>& pts);
    void DrawCables(int pass, V3 cam);
    void BreakToolClick(bool L, bool R);
    void BreakToolInspector();
    // ---- Events: the game's logic as cards, one card = "when ... only if ... do ..."
    static bool KindFits(const WorldObject& o, const std::string& k);
    std::vector<std::string> NamesOf(const std::string& kind) const;
    std::string FirstName(const std::string& kind) const { auto v = NamesOf(kind); return v.empty() ? "" : v[0]; }
    // names the player can have: keys, counters (pickups), flags (from the cards)
    std::vector<std::string> KnownNames(char what) const;
    bool ObjectPick(const char* id, std::string& v, const char* kind, bool allowAny);
    bool NamePick(const char* id, std::string& v, char what, const char* hint);
    static char NameKind(When w) { return w == When::Pickup ? 'p' : 'c'; }
    static char NameKind(If c) { return c == If::HasKey || c == If::NoKey ? 'k' : c == If::CountAtLeast ? 'c' : c == If::IsAt ? 'm' : 'f'; }
    static char NameKind(Do d);
    static const char* NameHint(char k) { return k == 'k' ? "Red key" : k == 'c' ? "Gem" : k == 'p' ? "Gem (empty: anything)" : k == 'h' ? "Energy" : k == 'm' ? "Stairs" : "door-done"; }
    template <class E> bool KindCombo(const char* id, E& k) {
        int v = (int)k; bool ch = false;
        if (ImGui::BeginCombo(id, needOf(k).label)) {
            for (int i = 0; i < (int)E::COUNT; i++) if ((!mc::retired((E)i) || v == i) && ImGui::Selectable(needOf((E)i).label, v == i)) { k = (E)i; ch = true; }   // (the retired Metroid kinds: not offered)
            ImGui::EndCombo();
        }
        return ch;
    }
    void SectionLabel(const char* t, ImVec4 c) { ImGui::PushStyleColor(ImGuiCol_Text, c); ImGui::TextUnformatted(t); ImGui::PopStyleColor(); }
    EventCard Template(int t);
    void ShowTab(const char* name);
    // the fields one part needs, on the same line as its kind (each field gets an equal share of the rest of the row)
    const char* inlineTextHint = nullptr; const std::vector<std::string>* inlineChoices = nullptr;   // (the next fields: a hint for the text, or a list to choose it from)
    bool InlineFields(const Need& n, std::string& obj, std::string& name, std::string& text, float& num, char nk, bool anyObj, bool isWhen, bool isParticles, float width);
    bool NamePickW(const char* id, std::string& v, char what, const char* hint, float w);
    // one row: [kind | fields ... | buttons]; the kind gets 45% (all of it when there are no fields)
    template <class E> bool KindRow(E& k, float buttons, bool& kindChanged) {
        float avail = ImGui::GetContentRegionAvail().x - buttons; const Need& n = needOf(k);
        bool fields = n.object || n.name || n.text || n.number;
        ImGui::SetNextItemWidth(fields ? std::floor(avail * 0.45f) : avail);
        kindChanged = KindCombo("##k", k);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", needOf(k).label);
        if (fields) ImGui::SameLine();
        return kindChanged;
    }
    int evSel = 0, evShotPose = 0;
    void CardEditor(EventCard& c, bool& ch);
    void EventsPanel();
    // ---- folders you make yourself (textures, models, blocks, objects): only for sorting, the files stay where they are
    AssetFolders assetFolders; std::function<void()> folderAction; std::string folderText;
    void SaveAssetFolders() { if (!projectDir.empty()) saveAssetFolders(projectDir + "/asset_folders.txt", assetFolders); }
    struct FolderKind {
        int kind = 0; FolderTree* tree = nullptr; const char* dragType = "";   // dragType: what can be dropped into its folders
        std::function<int(const std::string&)> count;                          // things inside a folder (and its sub-folders)
        std::function<void(const std::string& item, const std::string& folder)> moveItem;
        std::function<void(const std::string& from, const std::string& to)> renamed;   // a folder got a new path: what is inside goes along
        std::function<void(const std::string& folder)> deleted;                // a folder is gone: what was inside goes up one
        std::string* selected = nullptr;                                        // the folder shown (and a flag: is this kind shown)
        std::function<bool()> showing;
    };
    void FolderDrop(FolderKind& k, const std::string& path);
    void FolderMenu(FolderKind& k, const std::string& path);
    void FolderNodes(FolderKind& k, const std::string& parent);
    void DragItem(const char* type, const std::string& name);
    void RunFolderAction() { if (folderAction) { auto a = folderAction; folderAction = nullptr; a(); SaveAssetFolders(); } }
    std::string BlockFolderOf(BlockId id) const { return FolderTree::clean(reg.get(id).category); }
    void SetBlockFolder(BlockId id, const std::string& folder);
    std::vector<WorldObject> SavedObjects() const;   // the objects as placed (physics moved some: saved where they were put)
    void SaveObjectsNow() { if (world && !worldDir.empty()) saveObjects(worldDir + "/objects.txt", SavedObjects()); }
    FolderKind ObjectFolders();
    std::string objFolderSel;
    FolderKind TextureFolders();
    FolderKind ModelFolders();
    FolderKind BlockFolders();
    void FolderRoot(FolderKind& k, const char* label, int count);
    // ================================================================== the asset manager (the Assets panel, like Unity's Project window)
    // One folder structure for everything (assets.txt: only the editor's; the files stay where the engine keeps them).
    struct AssetEntry { AssetId id; std::string name; bool builtin = false; };
    AssetTree assetTree; bool assetMigrate = false;
    std::vector<AssetEntry> assetList; std::map<std::string, int> assetAt; double assetListT = -100;
    std::string assetDir = "", assetFocus;                 // the folder shown ("\tbuiltin/..." : built in); the picked thing (an asset's str(), or "folder:...")
    std::set<std::string> assetPicks;                      // picked (Ctrl / Shift: several)
    AssetId selAsset;                                       // the Inspector shows it (Sel::Asset)
    std::string assetRename, assetRenameText; bool assetRenameFocus = false;
    std::string assetFilterText; std::set<AssetType> assetKinds; bool assetHere = false;   // search, kinds shown, only in this folder
    const std::string* adoptInto = nullptr; std::map<AssetType, std::string> assetNextIn;   // where new assets go (now / the next of a kind)
    std::vector<std::string> assetAskDelete; std::vector<std::string> assetUses; std::string assetUsesOf;
    std::vector<std::string> assetPicImport; std::string assetPicImportDir;
    std::string placingPrefab;
    std::map<std::string, std::vector<float>> waveCache; std::map<std::string, Prefab> prefabCache;
    std::map<std::string, long long> watchMt; double watchT = 0; bool watchPrimed = false;
    ImVec4 assetsRect{ 0, 0, 0, 0 };                        // where the panel is (files dropped from Explorer onto it are imported there)
    std::string inspRenameOf, inspRenameText;
    std::string AssetsPath() const { return projectDir + "/assets.txt"; }
    std::string PrefabsDir() const { return projectDir + "/prefabs"; }
    std::string TrashDir() { std::string d = projectDir + "/_trash"; std::error_code ec; fs::create_directories(fs::u8path(d), ec); return d; }
    void SaveAssetTree() { if (!projectDir.empty()) saveAssetTree(AssetsPath(), assetTree); }
    void LoadAssetTree();
    static bool IsAudioExt(const std::string& e) { return e == ".wav" || e == ".mp3" || e == ".m4a" || e == ".aac" || e == ".wma" || e == ".flac"; }
    static bool IsPicExt(const std::string& e) { return e == ".png" || e == ".jpg" || e == ".jpeg" || e == ".gif" || e == ".bmp" || e == ".tif" || e == ".tiff"; }
    static bool IsVidExt(const std::string& e) { return e == ".mp4" || e == ".wmv" || e == ".avi" || e == ".mov" || e == ".mkv" || e == ".m4v" || e == ".webm"; }
    static std::string ExtOf(const std::string& f) { return Lower(fs::u8path(f).extension().u8string()); }
    std::vector<std::string> FilesIn(const std::string& dir, bool (*ok)(const std::string&));
    int TextureIndex(const std::string& name) const { for (int t = 1; t < (int)reg.textureCount(); t++) if (reg.image(t).name == name) return t; return 0; }
    void CollectAssets();
    void RefreshAssets(bool force = false);
    void AdoptNow(const std::string& folder) { adoptInto = &folder; RefreshAssets(true); adoptInto = nullptr; }
    const AssetEntry* AssetFind(const std::string& s) const { auto it = assetAt.find(s); return it == assetAt.end() ? nullptr : &assetList[it->second]; }
    static std::string FileOfKey(const AssetId& a);
    std::string AssetPath(const AssetId& a);
    static std::wstring Wide(const std::string& s);
    void ShowInExplorer(const std::string& path);
    const Prefab* PrefabNamed(const std::string& n);
    const std::vector<float>& Wave(const std::string& file);
    // ---- pictures for the tiles
    void FolderIcon(ImDrawList* dl, ImVec2 c, float s, bool open);
    void ImageFit(ImDrawList* dl, ID3D11ShaderResourceView* im, int iw, int ih, ImVec2 p, float s, float pad);
    void AssetThumb(ImDrawList* dl, const AssetEntry& e, ImVec2 p, float s);
    static ImU32 AssetKindColor(AssetType t);
    // ---- doing things with assets
    void AssetSelect(const AssetEntry& e);
    void AssetOpen(const AssetEntry& e);
    bool AssetRenamable(const AssetId& a) const;
    void StartRename(const std::string& what);
    // every project text file where `token` is a whole word: replace it (renaming a file used by name) or count it (finding usages)
    int ProjectTokens(const std::string& token, const std::string* replaceWith, std::vector<std::string>* where);
    std::vector<std::string> AssetUsages(const AssetId& a);
    void ReloadAfterRename();
    bool RenameAsset(const std::string& what, const std::string& newName0);
    void DuplicateAsset(const std::string& what);
    bool DeleteAsset(const AssetId& a, std::string& why);
    // ---- prefabs
    bool MakePrefab(const std::vector<WorldObject>& objs, const std::string& folder, std::string want = "");
    void StartPlacingPrefab(const std::string& n);
    std::vector<std::string> AssetPayload(const std::string& self);
    void DragAssets(const std::string& self, const std::string& label);
    static std::vector<std::string> PayloadLines(const ImGuiPayload* pl);
    void DropIntoFolder(const std::string& folder);
    // a field takes an asset dropped on it (sounds onto sound fields, pictures onto picture fields...)
    bool AcceptAsset(AssetType t, std::string& out);
    void ViewportDrop();
    // ---- importing: any file, into the folder shown
    void ImportInto(const std::vector<std::string>& paths, const std::string& folder);
    bool OverAssets(POINT pt) const;
    // ---- files changed outside (a texture painted, a sound cut): read again
    void WatchAssetFiles();
    // ---- the panel
    void AssetCreateMenu(const std::string& folder);
    void AssetFolderNode(const std::string& path);
    void AssetFolderMenu(const std::string& path);
    void AssetMenu(const AssetEntry& e);
    void Assets();
    void AssetPopups();
    // ---- the Inspector for an asset (the kinds without an inspector of their own)
    void AssetInspector();
    // ================================================================== worldgen (was worldgen_app.inl)
    // ================================================================== the world generator (included inside struct App)
    // Its window: for a new world (then "Create the world") or the open one (then "Make the land again"). The settings on
    // the left, a live map from above and a cut through the land on the right (made on another thread as you change things).
    bool genEdOpen = false, genForNew = false, focusGenEd = false; TerrainSettings genEd; std::string genNewName = "New World";
    std::future<std::pair<std::vector<uint8_t>, std::vector<uint8_t>>> genFut; bool genBusy = false; uint64_t genHaveSig = 0, genBusySig = 0;
    ComPtr<ID3D11Texture2D> genMapTex, genCutTex; ComPtr<ID3D11ShaderResourceView> genMapSRV, genCutSRV; float genZoom = 2.0f;
    static constexpr int GEN_W = 384, GEN_H = 384, GEN_CW = 384, GEN_CH = 128;

    uint64_t GenSig() const { return std::hash<std::string>{}(terrainText(genEd)) ^ ((uint64_t)(genZoom * 1000) << 1); }
    void GenUpload(ComPtr<ID3D11Texture2D>& tex, ComPtr<ID3D11ShaderResourceView>& srv, int w, int h, const std::vector<uint8_t>& px);
    void GenPreviewUpdate();
    std::vector<std::string> GenMissingBlocks(const TerrainSettings& t) const;
    void GenAddBlocks(const TerrainSettings& t);
    void OpenGenerator(bool forNew);
    void CreateGeneratedWorld(const std::string& name, const TerrainSettings& t);
    void RegenerateWorld(const TerrainSettings& t);

    bool GenBlockCombo(const char* id, std::string& name, int what);

    void GeneratorWindow();
    // ================================================================== the asset manager (continued)
    // ---- the viewport: the 3D picture inside a panel
    // ---- the move / turn handles round a selected object (outside place mode): arrows move it along x, y, z; rings turn it round, tilt it, roll it
    // (drag with the mouse free - not flying; Ctrl: whole blocks, 15 degrees)
    int gizHover = -1, gizDrag = -1; V3 gizPos0, gizAx0[3]; double gizT0 = 0, gizA0 = 0, gizYaw0 = 0, gizPitch0 = 0, gizRoll0 = 0; float gizL = 1;
    WorldObject* GizmoTarget();
    bool MouseRay(ImVec2 m, V3& dir);
    void GizmoAxes(const WorldObject& o, V3 ax[3], V3 ringN[3], V3 ringB1[3]);
    double RayLineT(V3 o, V3 d, V3 p, V3 a);
    bool RayPlaneAngle(V3 o, V3 d, V3 p, V3 n, V3 b1, double& ang);
    bool Gizmo(ImDrawList* dl, bool viewHovered);
    void Viewport();
    void EditorUI();

    // ---- questions (import, delete)
    void Popups(); void PopupsWatch(); double popupHeld = 0; bool presentBad = false, asleep = false;   // a question is open: the mouse is free, and it is on the screen

    // ================================================================== screenshot mode (--screenshots <folder>)
    std::string shotDir; bool quickLook = false;
    void SaveDraw(const std::string& path); void SaveShot(const std::string& path, std::vector<uint8_t>* keep = nullptr);
    void RunScreenshots();
    int RunPerfCheck();   // --perfcheck <folder>: the same views drawn the plain way and the fast way (branch expie-perf) - every pixel compared, what is sent counted, timed. 0: the same
    bool perfCheck = false; struct PerfRec { float x, y, z, size, eye[3], edge[6], sway; int have, sides, always, total, sent; bool on, sways; }; std::vector<PerfRec> perfRec;   // (each chunk and far group drawn, and why which sides)
    int RunQuickLook();   // --quicklook <folder>: a few small pictures of the demo place, checked (colour, light, broken pixels, the styles) - 0: all fine

    // ================================================================== frame
    float dynScale = 1.f; double dynT = 0;
    int mirrorCullAxis = -1; float mirrorCullSign = 0, mirrorCullW = 0;   // drawing the mirror view: chunks wholly behind the mirror's plane are left out (they'd only be clipped away)
    bool BehindMirror(float ox, float oy, float oz, float size) const { if (mirrorCullAxis < 0) return false; float o = mirrorCullAxis == 0 ? ox : mirrorCullAxis == 1 ? oy : oz;
        return (mirrorCullSign > 0 ? o + size + 1 : -(o - 1)) + mirrorCullW <= 0; }   // (a block of room: smooth ground's corners move a little)
    float drawMaxDist = 0; bool mirrorFar = false; int lshFacesDrawn = 0, lshFacesShown = 0;   // (drawing chunks: only this near, 0 all)
    ComPtr<ID3D11Texture2D> cascStatic; ComPtr<ID3D11DepthStencilView> cascStaticDSV[4]; bool cascStaticOk[4] = { false, false, false, false };   // every map's blocks and still things, kept (slice c for map c)
    std::vector<I3> cascAdd[4]; bool cascEdit[4] = { false, false, false, false }; uint64_t cascFullAt[4] = { 0, 0, 0, 0 }; uint64_t cascHidSig = 0;   // per map: chunks to draw on top of the kept part at its next beat; blocks changed in it (taken away?) - all again soon; when it was last drawn whole
    struct SunBuild { bool on = false, ready = false, fresh = false; int c = 0; V3 cam{ 0, 0, 0 }, sun{ 0, 1, 0 }; float R = 0, margin = 0; int size = 0; XMFLOAT4X4 vp; std::vector<std::pair<I3, int>> list; size_t at = 0, obj = 0; int objPass = 0; std::vector<I3> add; bool edited = false; } sunBuild;   // the next one of the sun's maps, drawn a slice a frame into cascNext while the old one still shows
    ComPtr<ID3D11Texture2D> cascNext; ComPtr<ID3D11DepthStencilView> cascNextDSV; int sunWhole = 0, sunSwaps = 0; uint64_t sunSliceMost = 0;   // (counted for the test: maps drawn whole in one frame, slices finished, the most triangles in one)
    std::vector<I3> meshesAdded, meshesEdited;   // this frame's new chunk meshes: only added to (a new chunk, or new light / a neighbour came) - or its blocks changed
    const char* sunBlocksMark = "shadows: sun - blocks, near map"; bool perfSplit = false; std::vector<std::map<std::string, double>> perfGpu;   // the perf check: the blocks' passes timed one by one; each finished frame's times as they are
    bool facingRest = false;   // (the perf check: the sides left out drawn after all, behind the rest - they must change nothing)
    bool facingOn = true, shortIndex = true, oneList = true;   // oneList: what the camera sees is worked out once a frame, not in each pass
     uint64_t triMirror = 0, viewDraws = 0;   // facingOn: sides turned away from the eye are not sent (facing.h)
    uint64_t triView = 0, triSun = 0, triViewShown = 0, triSunShown = 0;   // triangles drawn a frame: the camera's view (depth + lit passes), the sun's maps
    XMFLOAT4X4 cascVPs[4]; V3 cascCam[4]; V3 cascSun[4]; float cascR0[4] = { 0, 0, 0, 0 }; bool cascValid[4] = { false, false, false, false }; int cascSize = 0, cascDrawn = 0, cascDrawnShown = 0;   // the sun's maps: when each was drawn
    ComPtr<ID3D11Texture2D> primePrevZ; ComPtr<ID3D11ShaderResourceView> primePrevZSRV; bool primePrevZOk = false;   // PrimeScaler: the frame before's depth   // auto resolution: a share of the render scale, and the time since it last changed
    void FrameBody(double dt);
    void Frame(double dt);
    // ================================================================== the benchmark: the same flight every time (from the spawn point), every frame measured, the result kept
    // (projectDir/benchmarks.txt) so each optimization can be compared with the run before. 0-8 s: a full turn; 8-19 s: flying ahead; 19-30 s: back, rising
    struct Bench { bool on = false, loading = false, vr = false; double t = 0; V3 start{ 0, 0, 0 }, keepFeet{ 0, 0, 0 }; double yaw0 = 0, keepYaw = 0, keepPitch = 0; bool keepFly = false;
                   std::vector<float> ms, gms; std::map<std::string, double> cpuSum, gpuSum; std::string result; bool show = false;
                   std::vector<std::vector<std::pair<const std::string*, float>>> frames;
                   // the cost check: standing still at the start, each effect turned off in turn - what the graphics card and the processor save
                   bool cost = false, measuring = false; int item = -1, frame = 0; Settings keepS; double gAcc = 0, cAcc = 0; int gN = 0, cN = 0;
                   std::vector<std::pair<std::string, std::pair<double, double>>> costRes;
                   double cascSum = 0, upSum = 0, triViewSum = 0, triSunSum = 0; int noteN = 0;
                   bool replay = false; std::string replayPath, replayName; double chunkSum = 0, lodSum = 0, partSum = 0; double costWait = 0;
                   std::map<std::string, std::pair<int, double>> slow; bool driver = false; } bench;   // slow: single things that took long (a hitch's name): how often, the longest
    // the driver test (app_drivertest.cpp)
    struct DriverTest { int variant = 0, phase = -1, frames = 0; bool quick = false, away = false, shot = false; double t = 0, sun = 0, stepT = 99, driver0 = 0, all0 = 0; float hour = 12, light = 12, maps = 12; std::chrono::steady_clock::time_point at0; } drv;
    int driverVariant = -1; std::string drvDir; std::wstring nextStart;
    // the frame's numbers to the card: three blocks (framesplit.h), each only when something in it changed
    ComPtr<ID3D11Buffer> cbRare, tbWorld; ComPtr<ID3D11ShaderResourceView> tbWorldSRV, viewSRV, rareSRV, chunkSRV, clusterNumSRV, meshMatSRV;   // (the shaders' numbers as plain buffers, not constants: framesplit.h)
    void NumberBuffer(size_t size, ComPtr<ID3D11Buffer>& b, ComPtr<ID3D11ShaderResourceView>& v); std::vector<uint8_t> frameWas[3];
    void MakeFrameBlocks(); void SetFrame(const FrameCB& f); void BindFrame(bool vertex = true);   // (app_render.cpp)
    void DriverTestStart(int variant, bool quick = false); void DriverTestStep(double dt); void DriverTestNext(int variant); void DriverTestResume(); void DriverTestDraw(ImDrawList* dl);
    void SlowNote(const std::string& what, double ms) { if (ms >= 60) LogW(what + ": " + std::to_string((int)ms) + " ms"); if (ms < 8 || !bench.on) return; auto& s = bench.slow[what]; s.first++; s.second = std::max(s.second, ms); }
    struct SlowTimer { App* a; std::string what; std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();   // (times its scope: a hitch gets a name in the benchmark's report)
        ~SlowTimer() { a->SlowNote(what, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count()); } };   // replay: a recorded play session played back instead of the flight
    // ---- replays (like Source's demo files): your own play, recorded, played back as a benchmark - the same route and actions every run
    Replay recRep; bool recOn = false; float recT = 0; bool recWeatherAuto = false;
    Replay playRep; double playClock = 0; size_t playIdx = 0, playEv = 0; bool playWeatherAuto = false;
    bool ReplayRunning() const { return bench.replay && (bench.on || bench.loading); }
    std::string ReplayDir() const { return projectDir.empty() ? std::string() : projectDir + "/replays"; }
    std::vector<std::string> ReplayFiles() const;
    void StartRecording(); void StopRecording(bool save); void RecordFrame(double dt);
    void StartReplay(const std::string& path); void ReplayStep(double dt); void ReplayPose(); void ReplayPlace();   // (the sun's shadow maps drawn, chunk meshes taken in: summed over the measured frames)
    int meshUpFrame = 0;   // (chunk meshes taken in this frame)   // frames: each frame's steps (to see what the spikes were made of)
    static constexpr double BENCH_LEN = 30;
    // VR: the same flight drawn as a headset needs it - both eyes (each its own full frame, a little apart), at a headset's size. Not a VR mode: no headset needed
    struct VrHeadset { const char* name; int w, h; float fov; };
    static constexpr VrHeadset VR_SETS[4] = { { "Valve Index (1440 x 1600 per eye)", 1440, 1600, 107 }, { "Quest 3 (2064 x 2208 per eye)", 2064, 2208, 96 },
                                              { "Pimax Crystal Light (2880 x 2880 per eye)", 2880, 2880, 104 }, { "Smaller (1080 x 1200 per eye)", 1080, 1200, 100 } };
    static constexpr int BENCH_RES[4][2] = { { 1280, 720 }, { 1920, 1080 }, { 2560, 1440 }, { 3840, 2160 } };
    int benchRes = 1;   // the normal benchmark: always this size (not the editor's view, which is smaller), so runs compare
    bool FlatBench() const { return !bench.vr && (bench.on || bench.loading); }
    int vrSet = 1; float vrScale = 1.0f, vrIpd = 0.064f, vrDraw = 0.75f; int vrEye = -1;   // vrDraw: each eye drawn at this share, then the PrimeScaler brings it up to full size   // vrScale: like SteamVR's own scale (headsets draw bigger than their panels, for the lens)
    int VrW() const { return std::max(64, (int)std::lround(VR_SETS[vrSet].w * vrScale)); }
    int VrH() const { return std::max(64, (int)std::lround(VR_SETS[vrSet].h * vrScale)); }
    bool VrBench() const { return bench.vr && (bench.on || bench.loading); }
    ComPtr<ID3D11Texture2D> vrTex[2]; ComPtr<ID3D11RenderTargetView> vrRTV[2]; ComPtr<ID3D11ShaderResourceView> vrSRV[2]; int vrTexW = 0, vrTexH = 0;
    void VrTargets();
    void DrawVrEyes();
    void StartBench(bool vr = false, bool cost = false);
    void BenchPlace();
    void BenchNote();
    void FinishBench();
    struct CostItem { const char* name; std::function<bool(Settings&)> off; };   // off: turns it off (false: it is off already - skipped)
    static std::vector<CostItem> CostItems();
    void CostStep();
    void FinishCost();
    void BenchWindow();
    // ---- the frame cap: frames evenly spaced (a high-resolution timer, then a short spin for the last bit)
    std::chrono::steady_clock::time_point capPrev{}; HANDLE capTimer = nullptr;
    void FrameCap(); void ShareCard(); CardCache cardCache; bool cardCacheClear = false; int cardShared = -1; bool logCard = false, EditorRests() const; std::map<std::string, std::string> optWas; double optAt = 0; V3 restCam{ 0, 0, 0 }; double restAt = 0;   // (logCard: the log measures the card for a moment)
    // ---- frame times: the last few seconds as a graph, and the slow frames (spikes) with what took the time
    static constexpr int FRAMEHIST = 240; float frameHist[FRAMEHIST] = {}; int frameHistAt = 0, frameHistN = 0;
    struct Spike { double at = 0, ms = 0; std::vector<std::pair<double, std::string>> top; };
    std::deque<Spike> spikes;
    struct GpuWorst { double at = -99, ms = 0; std::vector<std::pair<double, std::string>> top; } gpuWorst;
    void NoteFrame();
    float DrawFrameGraph(ImDrawList* dl, ImVec2 topRight);
};
