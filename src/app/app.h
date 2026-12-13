// app.h : the engine's App - its data, its types, what it can do (the doing is in the app_*.cpp files, by topic)
#pragma once
// PRIMEngine, Windows + Direct3D 11. The world, mesher and player live in src/world and src/game (no Windows code there);
// App is the window, the renderer, the editor and the menus. main.cpp: the window's start (WinMain) and messages.
#include "../world/mesher.h"
#include "../world/lod.h"
#include "../game/game.h"
#include "../world/library.h"
#include "../world/shapes.h"
#include "../game/demo.h"
#include "../game/project.h"
#include "../game/brush.h"
#include "../game/objects.h"
#include "../game/meshmodel.h"
#include "../game/platform.h"
#include "../game/particles.h"
#include "../game/events.h"
#include "../game/hud.h"
#include "../game/weapons.h"
#include "../game/materials.h"
#include "../game/anim.h"
#include "../game/folders.h"
#include "../game/items.h"
#include "../game/map.h"
#include "../game/replay.h"
#include "../game/heroanim.h"
#include "../game/visors.h"
#include "../game/menu.h"
#include "../game/options.h"
#include "../game/cull.h"
#include "../game/screens.h"
#include "../game/savegame.h"
#include "../game/bosses.h"
#include "../game/assets.h"
#include "../game/looks.h"
#include "../game/planets.h"
#include "../game/cook.h"
#include "../game/ambient.h"
#include "../game/rooms.h"
#include <deque>
#include "../game/surfaces.h"
#include "../game/buildmodes.h"
#include "../game/cutscene.h"
#include "../game/shipcuts.h"
#include "../game/crosshair.h"
#include "../game/physics.h"
#include "../game/bodyanim.h"
#include "../game/flicker.h"
#include "../game/forest.h"
#ifndef PRIM_BUILD
#define PRIM_BUILD "local"
#endif
#include "../game/cable.h"
#include "../game/shadowplan.h"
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
#include "../game/enemies.h"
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

inline std::string g_shotLog;   // screenshot mode: errors go to this file instead of a message box
inline void Log(const std::string& line) { if (g_shotLog.empty()) return; std::ofstream f(g_shotLog, std::ios::app); f << line << "\n"; }
[[noreturn]] inline void Fatal(const std::string& what, HRESULT hr = S_OK) {
    char b[160]; snprintf(b, sizeof b, "\n(HRESULT 0x%08X)", (unsigned)hr);
    if (!g_shotLog.empty()) { Log("FATAL: " + what + (hr ? b : "")); ExitProcess(3); }
    MessageBoxA(nullptr, (what + (hr ? b : "")).c_str(), "PRIMEngine", MB_ICONERROR | MB_OK); ExitProcess(1);
}
#define HR(x) do { HRESULT _hr = (x); if (FAILED(_hr)) Fatal("Direct3D call failed: " #x, _hr); } while (0)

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
    float blocks[4];        // x connected textures on, y grass blades: how far (blocks, 0 off), z grass sway
};
struct alignas(16) ChunkCB { float offset[4]; float ax[4] = { 1, 0, 0, 0 }, ay[4] = { 0, 1, 0, 0 }, az[4] = { 0, 0, 1, 0 }; };   // axes: objects are turned and sized

struct GpuChunk { ComPtr<ID3D11Buffer> vbO, ibO, vbC, ibC, vbW, ibW; UINT nO = 0, nC = 0, nW = 0; UINT inst = 0; std::vector<GrassTop> grass; uint32_t ver = 0;   // ver: its blocks' version when this mesh was made (a new mesh, same version: only light or a neighbour changed)
    bool fadeNew = true, fadeShown = false, fading = false, fadeGone = false; double fadeT0 = 0; };   // (fading in / out as far copies take over or give way - App::UpdateFades)   // grass: its grass tops (blades drawn on the ones near you)   // inst: its place in the origins list (its own while it exists)
struct ModelGpu { std::vector<std::pair<I3, GpuChunk>> parts; std::vector<Box3> boxes, boxesStill; bool mesh = false; ComPtr<ID3D11ShaderResourceView> tex; };   // boxesStill: without the moving parts (an open door)
struct alignas(16) PreviewCB { float vp[16]; float light[4]; float x[4]; };
struct alignas(16) MapCB { float vp[16]; float eye[4]; float center[4]; float mode[4]; float pulse[4]; float pulse2[4]; };   // the map hologram (pulse: a room being found - where from, when; pulse2.x: until when, y: blocks a second)
struct alignas(16) VisorCB { float tint[4], grade[4], lines[4], edge[4], misc[4], hud[4], outline[4]; };
struct alignas(16) LookCB { float k0[4], k1[4], shadow[4], high[4], adapt[4], death[4], deathCol[4], flare[4], flareCol[4], boot[4], bootCam[4]; };   // the colour look (b10)   // the visor's look (post-processing)   // a block model's meshes (16^3 pieces) and collision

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
    VisorGlass glass; double glassYawLast = 0; bool glassYawKnown = false;   // what else is on the visor's glass: steam, frost, splats, static, your face
    ComPtr<ID3D11PixelShader> psReflect, psAO, psAOApply, psReflComp, psAA;
    ComPtr<ID3D11Texture2D> reflLowTex; ComPtr<ID3D11RenderTargetView> reflLowRTV; ComPtr<ID3D11ShaderResourceView> reflLowSRV; int reflLowW = 0, reflLowH = 0;   // reflections traced smaller
    // reusing reflections (Settings::reflectReuse): what the last frame ended with (each pixel and its distance), two of each, in turn
    ComPtr<ID3D11Texture2D> reflHistTex[2], reflHistZTex[2]; ComPtr<ID3D11RenderTargetView> reflHistRTV[2], reflHistZRTV[2]; ComPtr<ID3D11ShaderResourceView> reflHistSRV[2], reflHistZSRV[2];
    int reflHistCur = 0; bool reflHistOk = false; ComPtr<ID3D11PixelShader> psReflTemp;
    float reflRain = 0;   // how hard it rains where you are (0 under a roof): reflections are blurred by the ripples and the far ones hidden by the rain - cheaper ones then
    float ReflScale() const { static const float k[4] = { 1.f, 0.75f, 0.5f, 0.25f }; float s = k[std::clamp(settings.reflectRes, 0, 3)]; return reflRain > 0.3f ? std::min(s, 0.5f) : s; }
    // ---- grass blades: the grass tops near you, a patch of blades each (VS_Grass makes them from the instance and vertex ids)
    struct GrassInstGpu { float pos[4]; uint32_t info[4]; };
    ComPtr<ID3D11Buffer> grassBuf; ComPtr<ID3D11ShaderResourceView> grassSRV; UINT grassCap = 0; int grassDrawn = 0;
    ComPtr<ID3D11VertexShader> vsGrass; ComPtr<ID3D11PixelShader> psGrass;
    void DrawGrass();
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
    PlanetSet planets; bool planetsDirty = false;   // planets (planets.txt): Space backgrounds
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
    ComPtr<ID3D11PixelShader> psVolumeLow, psAOBlur;
    // PrimeScaler: the picture rebuilt at the screen's size from several frames (the camera moves a fraction of a pixel each frame)
    ComPtr<ID3D11PixelShader> psPrimeScale, psPrimeSharpen, psMotionBlur; double frameDt = 1.0 / 60; V3 blurPrevCam{ 0, 0, 0 }, blurPrevFwd{ 0, 0, 1 }; float jitX = 0, jitY = 0; XMMATRIX jitM = XMMatrixIdentity(); float sampBias = 0;
    static float Halton(uint32_t i, uint32_t b) { float f = 1, r = 0; while (i > 0) { f /= (float)b; r += f * (float)(i % b); i /= b; } return r; }
    bool PrimeOn() const { return !dsFrame && (settings.upscaler == 1 || (VrBench() && vrDraw < 0.999f)); }   // (the DS mode: hard pixels, never rebuilt)
    // ---- render modes: DS (a low top screen, enlarged with hard pixels, and a smaller bottom screen under it), Wee (the world at 720p)
    bool dsFrame = false;            // this frame is drawn as the DS: the world in the top screen, the DS bottom screen below
    float dsTop[4] = { 0, 0, 0, 0 }, dsBot[4] = { 0, 0, 0, 0 };   // the two screens in the window: x, y, width, height
    void SetTextureSharpness(float bias);      // ... with clouds and fog
    ComPtr<ID3D11ShaderResourceView> depthSRV, noiseSRV, depthCopySRV; ComPtr<ID3D11Texture2D> depthCopy; ComPtr<ID3D11DepthStencilView> depthCopyDSV, depthCopyRODSV; bool waterNow = false; ComPtr<ID3D11PixelShader> psWater; ComPtr<ID3D11SamplerState> sampLinear, sampClamp; double cloudTime = 0, precipTime = 0, precipWindX = 0, precipWindZ = 0; float gustNow = 1; V3 rainCamLast{ 0, 0, 0 }; double rainCamT = -1; V3 rainCamVel{ 0, 0, 0 };   // depthCopy: the world's depth without the water (see-through things behind the water test against it)
    struct BloomLevel { ComPtr<ID3D11Texture2D> tex; ComPtr<ID3D11RenderTargetView> rtv; ComPtr<ID3D11ShaderResourceView> srv; int w = 0, h = 0; };
    BloomLevel aaSrc;   // anti-aliasing: the finished picture, before its edges are smoothed
    // render scale: the world drawn at sceneW x sceneH (rw x rh while it is drawn), then fitted to the screen (rw x rh the rest of the time)
    BloomLevel primeHist[2]; int primeCur = 0; bool primeOk = false; V3 primePrevCam{ 0, 0, 0 }; uint32_t primeFrame = 0; ID3D11RenderTargetView* primeLastOut = nullptr;
    int sceneW = 0, sceneH = 0; BloomLevel upSrc; ComPtr<ID3D11PixelShader> psUpscale, psUpscalePoint; ComPtr<ID3D11DepthStencilView> dispDSV; int dispDW = 0, dispDH = 0;
    bool Scaled() const { return sceneW > 0 && (sceneW != rw || sceneH != rh); }
    ID3D11DepthStencilView* DisplayDSV() { return Scaled() && dispDSV ? dispDSV.Get() : dsv.Get(); }   // a depth buffer the screen's size (the HUD over a scaled world)
    void MakeDisplayTargets();
    BloomLevel blurSrc; std::vector<BloomLevel> blurLv; ComPtr<ID3D11PixelShader> psBlurComp; float blurAmt = 0;   // paused: the world blurred behind the menu
    std::vector<BloomLevel> bloomLv; ComPtr<ID3D11BlendState> bsAdd; float nightAmount = 0, nightEyeLimit = 2;
    ComPtr<ID3D11Texture2D> shadowTex; ComPtr<ID3D11DepthStencilView> shadowDSV; ComPtr<ID3D11ShaderResourceView> shadowSRV; int shadowSize = 0;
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
    float viewerYaw = 0.6f, viewerPitch = 0.35f, viewerDist = 8; ImVec2 viewerWant{ 0, 0 }; int viewerW = 0, viewerH = 0; V3 viewerEye{ 0, 0, 0 }; XMMATRIX viewerVP = XMMatrixIdentity();
    ComPtr<ID3D11RenderTargetView> viewerRTV; ComPtr<ID3D11ShaderResourceView> viewerSRV; ComPtr<ID3D11DepthStencilView> viewerDSV;
    ComPtr<ID3D11VertexShader> vsPreview; ComPtr<ID3D11PixelShader> psPreview; ComPtr<ID3D11Buffer> cbPreview;
    ComPtr<ID3D11BlendState> bsNoColor; ComPtr<ID3D11Buffer> cbVisor, cbFlat; ComPtr<ID3D11PixelShader> psFlat; ComPtr<ID3D11VertexShader> vsMap; ComPtr<ID3D11PixelShader> psMap; ComPtr<ID3D11InputLayout> layoutMap; ComPtr<ID3D11Buffer> cbMap;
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
    std::function<void()> pending;                // a big change (open a project or world) done at the start of the next frame, not in the middle of drawing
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
    void UnbindModelMat() { MeshMatCB z{}; ctx->UpdateSubresource(cbMeshMat.Get(), 0, nullptr, &z, 0, 0); ctx->PSSetConstantBuffers(4, 1, cbMeshMat.GetAddressOf()); }
    static std::string ModelMatKey(const std::string& model) { return "model:" + model; }
    // binds a model's own picture (if it is an imported one) and its material
    const ModelEmit& ModelEmitOf(const std::string& model);
    // ---- glow animations (src/game/glowanim.h): the clock (the block shader gets the same), objects, the arm cannon, lamp blocks
    double GlowTime() const { return std::fmod(animTime, 3600.0); }
    GlowAnimSettings ObjGlowAnim(const WorldObject& o) const { return o.ownGlow ? o.glowAnim : materials.of(ModelMatKey(o.model)).anim; }
    float ObjGlow(const WorldObject& o) const { return glowAt(ObjGlowAnim(o), GlowTime(), o.id); }
    double weapShotAt = -99;   // (animTime) the last shot: the cannon's glow flashes
    float CannonGlow();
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
    void Toast(const std::string& s) { toast = s; toastT = 3.5; }
    void CreateWorld(std::string name, int type);
    void OpenWorld(const std::string& folder);
    void SaveWorld();
    void CloseWorld();
    std::string CurrentWorld() const { return world ? fs::path(worldDir).filename().string() : ""; }
    void RenameWorld(const std::string& from, const std::string& to);
    void DeleteWorld(const std::string& folder);

    // ================================================================== input
    void Capture(bool on);
    bool Playing() const;   // (saving: the station's animation first; a cutscene)
    // ZS-Engine (Zelda Souls): the engine for a third-person action RPG, made from PRIMEngine. The Metroid parts are switched off with this
    // (the arm cannon and helmet, the morph ball, beams and missiles, the grapple, switching visors) and stay in the code until ZS's own
    // systems replace them; then they go. Kept as engine features: the map, lock-on, the scan visor (to become "examine"), doors with locks.
    static constexpr bool kZS = true;
    static constexpr const char* kEngineName = "ZS-Engine";
    static inline const ReplayFrame* replayHeld = nullptr;   // a replay playing back: the keys it held now (instead of the keyboard and mouse)
    static bool Down(int vk) { if (replayHeld) return replayHeld->held(vk); return (GetAsyncKeyState(vk) & 0x8000) != 0; }
    bool ActDown(Act a) const { return settings.keys.down(a, &App::Down); }   // the player's keys (Options > Controls)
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
    void UploadMeshVerts(ModelGpu& g, const MeshModel& m, const std::vector<MeshVert>& verts);
    // ---- the 3D viewer: the model on a floor grid next to the player and the morph ball, to see how big it is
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
    struct ShadowCaster { V3 rel; double range; int type; V3 dir; double cosCone; int slot; float nearZ = 0.05f; bool render = false; bool redoStatic = false; };   // render: its map is drawn this frame   // nearZ: a lamp block's view starts outside its own block
    std::vector<ShadowCaster> casters; XMFLOAT4X4 lshVP[LSH_MAX * 6];
    struct LampProxy { V3 p; double range; V3 col; float nearZ = 0.9f; V3 half{ 0, 0, 0 }; V3 eye{ 0, 0, 0 }; GlowAnimSettings anim; uint32_t seed = 0; };   // anim: its blocks' glow animation (the light goes with it)   // nearZ: a lamp block's shadow view starts this far out (outside its own block); half: a glowing box (its surface shines); eye: where its shadow view is
    std::vector<LampProxy> lampProxies, realLamps; V3 lampScanAt{ 1e9, 0, 0 }; double lampScanAge = 99; int lampDropNow = -1;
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
    struct VoxGpuType { uint32_t faces[4]; uint32_t info[4]; };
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
    int BrickFor(const std::string& model);
    // one thing for the reflection rays: drawn as world = pos + [ax ay az] (L - pivot), so L = pivot + [ax ay az]^-1 (world - pos), and its copy is L / size
    bool VoxAxes(std::vector<ObjVoxGpu>& out, const std::string& model, V3 pos, V3 ax, V3 ay, V3 az);
    bool VoxObject(std::vector<ObjVoxGpu>& out, const WorldObject& o);
    void UpdateObjectVoxels();
    void ResetVoxels();
    void UpdateVoxels();
    // ---- the shiny floor (or water) near you, reflected exactly: the height with the most shiny tops (water, polished
    // blocks, wet ground in the rain) in front of you; looked for a few times a second
    MirrorPlane floorPlane; double floorAge = 99; V3 floorAt{ 1e9, 0, 0 };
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
    void CollectLights();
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
    // ================================================================== event cards (G3): "when ... only if ... do ..."
    std::vector<EventCard> events; EventRunner evRun;
    std::set<uint32_t> evHidden, evOff, evLocked, evHeld, evKick, touchNow; bool evSolids = false;
    std::map<int, double> evFlash;   // Play mode: when each card last ran (the panel lights it up)
    bool Hid(uint32_t id) const { return evHidden.count(id) || brkGone.count(id); }   // hidden by an event card, broken, or still inside something breakable
    bool Gone(const WorldObject& o) const { return playMode && Hid(o.id); }
    bool SwitchedOff(const WorldObject& o) const { return playMode && (Hid(o.id) || evOff.count(o.id)); }
    std::set<uint32_t> brkGone;   // breakables broken now, and what is hidden in unbroken ones
    struct EvHost : EventHost {
        App& a; explicit EvHost(App& app) : a(app) {}
        bool hasKey(const std::string& n) override { return a.inv.keys.count(n) > 0; }
        int count(const std::string& n) override { auto it = a.inv.counts.find(n); return it == a.inv.counts.end() ? 0 : it->second; }
        float health() override { return a.play.health; }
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
    struct Shot { V3 pos, dir; float age = 0; ParticleEmitter trail{ particlePreset("Beam trail"), 11 };
                  float speed = 45, size = 0.07f, range = 80, travelled = 0; V3 color{ 0.4, 1.6, 3.0 }; uint32_t tint = 0; std::string weapon, hitLook = "Impact"; bool missile = false, charged = false;
                  int beam = -1, mtype = -1; bool orb = false; float spin = 0; uint32_t homeId = 0; bool bounced = false; };   // bounced: sent back by a door (it can hit you)   // homeId: locked on when it was fired: it steers after that one   // beam / mtype: what fired it (sounds, sphere); orb: drawn as a glowing ball; mtype: drawn as the missile's model
    std::map<uint32_t, DoorRuntime> doorRt;           // Play mode: each door's state, by object id
    std::map<uint32_t, ModelGpu> doorGpu;             // doors in the middle of an animation: their posed meshes
    std::vector<Shot> shots; bool shootPrev = true;
    ComPtr<ID3D11VertexShader> vsField; ComPtr<ID3D11PixelShader> psField;
    ComPtr<ID3D11VertexShader> vsFieldMesh; ComPtr<ID3D11PixelShader> psFieldMesh; ComPtr<ID3D11InputLayout> layoutFieldMesh; ComPtr<ID3D11Buffer> vbFieldMesh; size_t vbFieldMeshCap = 0;
    struct FMVtx { float p[3], n[3]; };
    // ---- impact spheres: glowing shells that grow from explosions and fade
    ComPtr<ID3D11PixelShader> psSphere; ComPtr<ID3D11Buffer> vbSphere; std::vector<ImpactSphere> spheres; std::vector<FMVtx> unitSphere;
    void AddSphere(V3 at, float across, uint32_t col, float life = 0.45f);
    void UpdateSpheres(double dt);
    void EnsureUnitSphere();
    void BeginSphereDraw(ID3D11PixelShader* ps);
    // one ball: c its middle (relative to the camera), stretched along ax / ay / az (their lengths: the radii)
    void DrawSphereMesh(V3 c, V3 ax, V3 ay, V3 az, const ChunkCB& cc);
    void EndSphereDraw();
    void DrawSpheres();
    // beam shots as glowing orbs: a bright ball stretched a little along the way it flies, with a soft halo around it
    ComPtr<ID3D11PixelShader> psOrb;
    void DrawOrbs();
    // missiles fly as their 3D model, nose first, spinning slowly
    void DrawMissiles(int pass, V3 cam);
    // the field as a shell just outside the door's chosen moving parts (closed: as imported)
    bool DrawFieldOnParts(const WorldObject& o, const ModelFrame& f, const DoorRuntime& r);
    static V3 Linear(uint32_t rgb) { auto c = [](uint32_t v) { return std::pow(((v) & 255) / 255.0, 2.2); }; return { c(rgb >> 16), c(rgb >> 8), c(rgb) }; }
    Box3 OpeningOf(const std::string& model);
    int ClipOf(const std::string& model, int which);
    bool CloseIsReversed(const std::string& model) { return ClipOf(model, 1) < 0 && ClipOf(model, 0) >= 0; }   // no "close" animation: play "open" backwards
    float ClipLen(const std::string& model, int which);
    DoorRuntime DoorNow(const WorldObject& o) const { auto it = doorRt.find(o.id); return playMode && it != doorRt.end() ? it->second : DoorRuntime{}; }
    void MakeDoor(WorldObject& o);
    // the door's place in Play mode: animations, forcefield, collision
    void UpdateDoors(double dt);
    // forcefields (and the beam): glowing see-through quads, added on top of the picture
    // weapon doors: once opened with the right weapon they open for any shot (and look like it)
    std::set<std::string> doorsOpened;
    std::string DoorKey(const WorldObject& o) const { return CurrentWorld() + ":" + std::to_string(o.id); }
    bool DoorUnlocked(const WorldObject& o) const { return playMode && !o.door.openedBy.empty() && doorsOpened.count(DoorKey(o)); }
    bool DoorOpens(const WorldObject& o, const std::string& weapon, bool missile) const { return DoorUnlocked(o) || doorOpensFor(o.door, weapon, missile); }
    uint32_t DoorColor(const WorldObject& o) const { return DoorUnlocked(o) ? DoorSettings{}.color : o.door.color; }
    void DrawFields();
    void DoorInspector(WorldObject& o, bool& ch_);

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
    bool GpuOn() const { return settings.showFps || settings.targetFps > 0 || bench.on; }   // (auto resolution goes by the graphics card's time)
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
    void StopPlay();
    void PlayHud(ImDrawList* dl);
    // ---- blocks & textures window (E in game, "Blocks & textures" on the title screen)
    float GridChildWidth(float s, int cols) { ImGuiStyle& st = ImGui::GetStyle(); return cols * (s + st.ItemSpacing.x) + st.ScrollbarSize + st.WindowPadding.x * 2; }
    bool Tile(const char* id, ImVec2& p, float s, bool selected = false);
    void TextureImage(int layer, ImVec2 p, float s, float pad);
    void MakeBlockFrom(const std::string& tex, ImportAs as);
    void EditBlock(BlockId id);
    void NewBlock();
    void InventoryScreen();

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
    // ================================================================== Player editor, part 1: the HUD (planes with 2D elements, 3D helmet parts, Prime sway)
    HudLayout hud; HudSway hudSway, previewSway; HudValues hudVals;
    std::map<std::string, bool> hudShown; std::map<std::string, double> hudFlashAt;   // Play mode: event cards showing / hiding / flashing elements by name
    struct HudTarget { ComPtr<ID3D11Texture2D> tex; ComPtr<ID3D11RenderTargetView> rtv; ComPtr<ID3D11ShaderResourceView> srv; int w = 0, h = 0; };
    HudTarget glowMask, glowA, glowB;   // a HUD part's glow behind it (a quarter of the screen's size)
    std::vector<HudTarget> hudTargets; std::vector<std::unique_ptr<ImDrawList>> hudLists; bool hudListsReady = false;
    ComPtr<ID3D11PixelShader> psFlatPrev, psGlowBlur, psGlowComp; ComPtr<ID3D11Buffer> cbGlow;   // a HUD part's glow behind it
    ComPtr<ID3D11VertexShader> vsHud, vsBlit; ComPtr<ID3D11PixelShader> psHud, psBlit; ComPtr<ID3D11InputLayout> layoutHud; ComPtr<ID3D11Buffer> vbHud; ComPtr<ID3D11BlendState> bsPremul;
    std::map<std::string, ComPtr<ID3D11ShaderResourceView>> hudImages;
    struct HVtx { float p[3], uv[2]; };
    static constexpr int HUD_GX = 40, HUD_GY = 20, HUD_VERTS = HUD_GX * HUD_GY * 6;
    bool playerEdOpen = false, focusPlayerEd = false; int hudSel = 0, hudPlane = 0, hudEl = -1, hudPart = 0;   // hudSel: 0 sway, 1 plane, 2 element, 3 part
    float hudOrbYaw = 2.45f, hudOrbPitch = 0.38f, hudOrbDist = 3.4f; XMMATRIX hudOrbVP = XMMatrixIdentity(); V3 hudOrbEye{ 0, 0, 0 };
    ImVec2 hudViewWant{ 0, 0 }, hudPrevWant{ 0, 0 };
    HudTarget hudView, hudPrev; ComPtr<ID3D11DepthStencilView> hudViewDSV, hudPrevDSV; int hudViewDW = 0, hudViewDH = 0, hudPrevDW = 0, hudPrevDH = 0;
    int hudDrag = 0; ImVec2 hudDragMouse; HudElement hudDragFrom; double hudWiggle = -1; double prevEdYaw = 0, prevEdPitch = 0;
    double prevPlayYaw = 0, prevPlayPitch = 0, prevVelY = 0; bool prevOnGround = true;

    std::string HudPath() const { return projectDir + "/hud.txt"; }
    void LoadHud();
    void SaveHud();
    void InitHud(const std::string& src);
    void PlaneRes(const HudPlane& p, int& w, int& h) const;
    float hudPx = 1;   // lines and gaps drawn on a HUD plane: their width at the plane's size (1 at 1024 wide)
    ID3D11ShaderResourceView* HudImage(const std::string& name);
    std::vector<std::string> HudImageFiles() const;
    // "shows once you have": what an element waits for, and how far its glitchy entrance is
    struct NeedSt { bool have = false; float prog = 1; };   // prog: 0..1 through the glitch (1: done)
    std::map<std::string, NeedSt> needSt; double needClock = 0;
    std::string NeedOf(const HudElement& e) const;
    bool NeedMet(const std::string& n) const;
    float NeedReveal(const std::string& n);
    void TickNeeds();
    static float GlitchHash(uint32_t a, uint32_t b);
    bool ElementShown(const HudElement& e) const;
    // one element drawn into its plane's picture (W x H pixels)
    void DrawHudElement(ImDrawList* dl, const HudElement& e, float W, float H, const HudValues& v);
    void DrawHudBody(ImDrawList* dl, const HudElement& e, float W, float H, const HudValues& v, float a);
    // every plane's picture as an ImGui draw list (inside the ImGui frame: text sizes get baked)
    void BuildHudLists();
    void MakeTarget(HudTarget& t, int w, int h, ComPtr<ID3D11DepthStencilView>* dsvOut = nullptr, bool mips = false);
    // the draw lists -> each plane's picture (premultiplied: see-through where nothing is drawn)
    void RenderHudPlanes();
    // the parts and planes, seen through vp (camera space in); sway on top
    // the HUD's parts and planes, and the arm cannon on its own layer (behind the HUD or in front of it, never cutting into it)
    void DrawHudScene(const XMMATRIX& vp, const HudSway& sw, bool editor, ID3D11DepthStencilView* ds, bool litParts = false);
    // the parts in the HDR picture: positions turned from camera space into the world (so the world's light falls on them),
    // seen with the HUD's own view angle, squeezed into the front 0.2 % of the depth so the world never cuts into them
    void DrawHudPartsLit(const FrameCB& fc, V3 f, V3 r, V3 u, ID3D11ShaderResourceView* const* srvs, ID3D11SamplerState* const* samps);
    XMMATRIX HudProj(float aspect) const;   // its own view angle: the HUD keeps its place whatever the player's field of view
    // Play mode: the HUD over the finished picture
    void DrawHudInGame(ID3D11RenderTargetView* out);
    // the editor's two pictures: around the camera (orbit), and through it (the preview, over the world as the editor camera sees it)
    void RenderHudViews();
    // the sway: Play mode follows the player, the editor's preview follows the editor camera (and the "Wiggle" button)
    void UpdateHudSway(double dt);

    // ---- the Player editor window (HUD tab)
    V3 HudOrbProject(V3 p, ImVec2 o, ImVec2 sz, bool& ok) const;
    std::vector<std::string> PartModels();
    bool HudSelValid();
    void HudDuplicate(bool mirror);
    void HudMirrorInPlace();
    void HudDelete();
    void HudAddElement(HudKind k);
    void HudList();
    bool DragV3(const char* label, V3& v, float speed, const char* fmt = "%.2f");
    bool VisorMaskEdit(uint8_t& m);
    void HudProps();
    // the plane seen flat: drag elements to move them, their corner to size them
    void HudLayoutCanvas(ImVec2 size);
    void PlayerEditor();
    // ================================================================== weapons (Samus controls, part 1): beams on arm cannons, missiles
    WeaponSet weapons; WeaponState weapState; WeaponPose weapPose, previewPose;
    bool chargeTlOn = false; float cannonSpeed = 1;
    ParticleEmitter chargeFx{ particlePreset("Charge"), 77 }; V3 chargeAt{ 0, 0, 0 }; bool holdBeam = false;   // holdBeam: screenshots hold the button
    AnimBlends animBlends; PoseBlender cannonBlend, viewerBlend; std::map<uint32_t, PoseBlender> doorBlend;   // smooth changes between animations
    std::string cannonBlendModel; int cannonPlayId = 0; bool cannonPosed = false; int viewerPlayId = 0; std::string viewerBlendModel;
    void SaveAnimBlends() { if (!projectDir.empty()) saveAnimBlends(projectDir + "/anim_blend.txt", animBlends); }
    ModelGpu cannonGpu; int cannonClip = -1; float cannonT = 0; bool missilePrev = true; float firedPending = 0, previewFired = 0;
    bool selectWeaponsTab = false, selectSoundsTab = false; bool weapTimelineView = false; bool selectBodyTab = false, selectItemsTab = false;
    // ---- Body and movement: the player's size, moves, health (game.txt)
    void BodyTab();
    // ---- Items: everything Samus can find (items.txt); beams and missiles come from the Weapons tab
    ItemSet items = defaultItems(); ItemEffects itemFx; PlayerRules playRules;
    void SaveItems() { if (!projectDir.empty()) saveItems(projectDir + "/items.txt", items); }
    int ItemHave(const std::string& n) const { auto it = inv.counts.find(n); return (it == inv.counts.end() ? 0 : it->second) + (inv.keys.count(n) ? 1 : 0); }
    void UpdateItemRules();
    int MissileMax() const;
    bool MissilesUnlocked() const { if (MissileMax() <= 0) return false; for (const MissileType& t : weapons.missileTypes) if (OwnsMissile(t)) return true; return false; }
    int PowerBombMax() const { return items.powerBombMax + itemFx.powerBombBonus; }
    // ================================================================== the item pop-up ("Item get" screen; banners for small things)
    struct ItemGetNow { std::string name, title, text, model; } itemGetNow;
    struct ItemBanner { std::string title, text; double t = -1; } itemBanner;
    HudTarget itemModelView; ComPtr<ID3D11DepthStencilView> itemModelDSV; int imDW = 0, imDH = 0, imWantW = 0, imWantH = 0; std::string imModel;
    float musicDuckNow = 1; bool itemGetKeyPrev = true;
    static constexpr int TAG_FANFARE = 38; std::set<uint32_t> poppedIds;   // the fanfare (one at a time; stops when the pop-up closes); pickups that already popped up this play
    int PopupHintOf(const std::string& n, int pickupType = -1) const;
    std::string ItemFill(const std::string& s) { return menuFill(s, [&](const std::string& n) { return MenuValue(n); }); }
    void ItemGetShow(const WorldObject& o);
    void ItemGetInput();
    void RenderItemModel();
    void DrawItemBanner(ImDrawList* dl);
    bool PopupEditor(const std::string& name, int hint);
    void PopupButton(const std::string& name, int hint, bool& ch);
    void ItemPicked(const std::string& name);
    void PlaceItemPickup(const std::string& name, bool counted);
    void ItemsTab();

    int weapSel = 0, weapPoint = 1;   // the beam picked in the editor; the point being edited (0 pivot, 1 muzzle, 2 emitter)
    float weapYaw = 2.3f, weapPitch = 0.35f, weapDist = 2.2f; XMMATRIX weapVP = XMMatrixIdentity(); V3 weapEye{ 0, 0, 0 }; ImVec2 weapWant{ 0, 0 };
    HudTarget weapView; ComPtr<ID3D11DepthStencilView> weapDSV; int weapDW = 0, weapDH = 0; int weapDrag = -1; bool playerTabWeapons = false;
    std::string WeaponsPath() const { return projectDir + "/weapons.txt"; }
    bool OwnsBeam(const Beam& b) const { return b.startsOwned || inv.keys.count(b.name) > 0; }
    const Beam* CurrentBeam();
    float ClipLenOf(const std::string& model, const std::string& clip);
    float ClipSpeed(const std::string& model, int clip);
    bool cannonLoop = false;
    float PlayCannonClip(const std::string& clip, bool loop = false);
    void UpdateCannon(double dt);
    // where the cannon is in camera space: a point on the model (blocks from its corner) -> camera space = base + ax * l.x + ay * l.y + az * l.z
    struct CannonXf { V3 base, ax, ay, az; };
    bool CannonPlacement(const Beam& b, const HudSway& sw, const WeaponPose& wp, CannonXf& x);
    V3 CannonPoint(const CannonXf& x, const Beam& b, V3 local);
    static V3 Norm(V3 v) { double l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); return l > 1e-12 ? v * (1 / l) : V3{ 0, 0, 1 }; }
    V3 CannonDir(const CannonXf& x, V3 d) { return Norm(x.ax * d.x + x.ay * d.y + x.az * d.z); }
    // everything fixed to the camera: the HUD's 3D parts and the arm cannon
    struct CamPart { std::string model; V3 base, ax, ay, az; const ModelGpu* gpu = nullptr; bool cannon = false; float glow = 0, glowSize = 1; uint32_t glowColor = 0; };
    std::vector<CamPart> CameraParts(const HudSway& sw, const WeaponPose& wp);
    // Play mode: a shot from the cannon's emitter toward what the crosshair points at; a flash at the muzzle
    // a point on the cannon, in the world (as it shows on screen with the player's field of view)
    bool CannonWorld(const Beam& b, V3 local, V3& out, const V3* dirLocal = nullptr, V3* dirOut = nullptr);
    int shotsLaunched = 0; bool scrollToBeamSounds = false;
    void LaunchShot(const Beam& b, int beamIdx, const MissileType* m, bool charged = false);
    // missiles: the kind picked now (one supply for all beams)
    bool OwnsMissile(const MissileType& m) const { return m.startsOwned || inv.keys.count(m.name) > 0; }
    const MissileType* CurrentMissile();
    // switching mode 1 (no switching): always the best beam and missile you have
    void PickBestWeapons();
    void SwitchMissile(int to, bool quiet = false);
    void NextMissile();
    void FireWeapons(double dt);
    void SwitchBeam(int to);

    // ================================================================== visors (V): Combat, Scan, Thermal, X-Ray
    VisorSettings visors; int visor = 0; float visorFlash = 0; int previewVisor = -1;
    ScanLibrary scanLib;   // the scan entries (scans.txt): objects point to one by ID
    void SaveScans() { if (!projectDir.empty()) saveScanLibrary(projectDir + "/scans.txt", scanLib); }
    void MigrateLegacyScans();
    const ScanDef* ScanDefOf(const WorldObject& o) const;
    int ScanUses(int id) const { int n = 0; for (const WorldObject& o : objects) if (o.scan.on && o.scan.id == id) n++; return n; }
    ScanLog scanLog; uint32_t scanTargetId = 0; float scanProgress = 0; bool scanOpen = false, holdScan = false; ScanEntry scanShown;
    struct ScanSeen { uint32_t id; int scanId; V3 c; double dist, ang, radius; bool done, important; std::string name; };
    std::vector<ScanSeen> scanCands;
    void SaveVisors() { if (!projectDir.empty()) saveVisors(projectDir + "/visors.txt", visors); }
    bool HasItemType(ItemType t) const { for (const ItemDef& d : items.items) if (d.used && d.type == t && (d.startsOwned || ItemHave(d.name) > 0)) return true; return false; }
    bool VisorOwned(int v) const;
    void SetVisor(int v);
    void NextVisor();
    const VisorFx& CurrentVisorFx() const;
    bool ShownInVisor(uint8_t mask) const;
    // what the Scan Visor sees: scannable objects in range, in view, not behind blocks
    void UpdateScanCands();
    void UpdateScan(double dt);
    void OpenScan();   // (its text starts at the top)
    std::string scanSignal, scanSignalEntry;   // (an object was just scanned: "when the player scans" cards run once its text is closed; by the object's name or its scan entry's)
    void CloseScan();
    void ScanTextScroll(int pane);
    void ScanInput();
    HudTarget scanMask;   // the Scan Visor's outlines: scannable things drawn flat in their marker colour
    bool DrawScanMask();
    void DrawScanMarkers(ImDrawList* dl);

    // ================================================================== the pause menu (Player editor > Menu): pages as tabs, made of bent panes
    MenuLayout menu;
    void SaveMenu() { if (!projectDir.empty()) saveMenu(projectDir + "/menu.txt", menu); }
    struct MenuHit { int pane; ImVec4 r; int kind; int arg; MenuAct act; std::string target; bool hidden = false; float vx0 = 0, vx1 = 0; bool noKeys = false; int trans = -1; };   // trans: a screen button's own transition (screenTrans)   // noKeys: only the mouse uses it (the options' big control in the middle)
    // kind: 0 button, 1 tab, 2 beam, 3 missile, 4 scan entry, 5 an option, 6 an options group tab, 7 a key; hidden: scrolled out of view (keys reach it, the mouse does not);
    // vx0 / vx1: an option's value part (a slider's track, a key's two boxes)
    int menuOptGroup = 0, optSelTab = -1, menuBindSlot = 0, optDrag = -1;
    // the options in columns (categories left, their options right, the picked one big in the middle): which hit is the open category,
    // the first option, and the option last picked (the middle shows it while the mouse is on its big control)
    int optColGroupHit = -1, optColFirstRow = -1, optColDef = -1; std::vector<MenuHit>* optColHits = nullptr; int* optColSel = nullptr; double optColAt = -1;
    int optColPicked = -1; bool optColOnCat = false;   // (the options on separate panes: what the list and the categories had picked, for the middle)
    std::vector<std::unique_ptr<ImDrawList>> menuLists; std::vector<HudTarget> menuTargets;
    std::vector<MenuPane> menuPanes; std::vector<bool> menuPaneIsPage; std::vector<MenuHit> menuHits;
    int menuPage = 0, menuSel = -2, menuScan = 0, menuSlideDir = 0, menuEdPage = 0; double menuSlideT = 1; std::vector<int> menuBack;
    bool menuShown = false, menuPreview = false, menuWasOpen = false;
    std::map<int, float> menuScroll;   // a list's / text's scroll (pane * 256 + item)
    std::map<int, int> menuScrollWho;  // which scan entry a text's scroll belongs to (a new one starts at the top)
    HudTarget scanModelView; ComPtr<ID3D11DepthStencilView> scanModelDSV; int smDW = 0, smDH = 0, smWantW = 0, smWantH = 0; std::string smModel;
    const ScanLog& ShownScans();
    std::string MenuValue(const std::string& n);
    MenuPane ScanResultPane() const;
    void GoToPage(int pg, bool remember = true);
    void MenuDo(const MenuHit& h);
    // one pane's picture: its glass, frame and items (and where its buttons and rows are, for the mouse and the keys)
    // ---- the inventory, for the pause menu: everything in the game by kind (what you haven't found: ??????)
    struct InvEntry { std::string name, group; bool have = false; int count = 0, hint = HINT_NONE; };
    std::vector<InvEntry> InventoryEntries() const;
    std::vector<std::string> InventoryGroups() const;
    int menuCat = 0, menuLogCat = 0; std::string menuItemPick;   // the picked kind (items / log) and item
    std::string ItemModelFor(const std::string& n) const;
    void DrawMenuPane(ImDrawList* dl, const MenuPane& pn, int paneIdx);
    // the options list (Sound, Graphics, Controls): on a pause menu pane or a flat screen; hits go into `hits` (sel: the picked one)
    struct OptColors { uint32_t accent, text, picked, dim; float alpha; };
    // text with thicker letters and an outline: the outline is drawn in rings all around the outside (behind), so the letters
    // stay whole (not a stroke over their edges); thicker letters are the letter drawn a little around itself
    struct TextLook { float weight = 0, outline = 0; uint32_t outlineColor = 0; };
    static void StyledText(ImDrawList* dl, ImFont* font, float size, ImVec2 at, ImU32 col, const char* b, const char* e, const TextLook& lk);
    static void TextInStyled(ImDrawList* dl, ImFont* font, const std::string& s, float size, ImVec2 a, ImVec2 b, int align, ImU32 col, const TextLook& lk);
    static void TextIn(ImDrawList* dl, ImFont* font, const std::string& s, float size, ImVec2 a, ImVec2 b, int align, ImU32 col);
    // ---- the options list (Options screen, pause menu): sharp panels - slanted tabs, rows with a bright bar when picked,
    // OFF | ON switches, < value > boxes, segmented sliders, and a panel saying what the picked option does. Texts always fit.
    // the options in three columns (like Metroid Prime): the categories on the left, the open one's options on the right,
    // the picked option big in the middle (its name, its value to change, what it does); the keys at the bottom
    void DrawOptionsColumns(ImDrawList* dl, ImVec2 a, ImVec2 b, float ts, const OptColors& oc, int scrollKey, std::vector<MenuHit>& hits, int sel, int pane, bool pages, int part = 3);
    void DrawOptionsBlock(ImDrawList* dl, ImVec2 a, ImVec2 b, float ts, const OptColors& oc, const std::string& group, int scrollKey, std::vector<MenuHit>& hits, int sel, int pane, bool pages);
    void BuildMenuLists();
    void RenderScanModel();
    void RenderModelSpin(HudTarget& tgt, ComPtr<ID3D11DepthStencilView>& dsvT, int& dw, int& dh, int w, int h, const std::string& model, float br, float bg, float bb2, float ba);
    void RenderMenuPanes();
    // a shown pane's surface right now: a new page slides in and fades up
    HudPlane MenuPlaneNow(size_t i) const;
    ImVec2 PlaneToScreen(const HudPlane& p, float u, float w) const;
    bool PlaneUV(const HudPlane& p, ImVec2 m, float& uo, float& vo) const;
    int MenuHitAt(ImVec2 m, int* paneOut = nullptr, ImVec2* pxOut = nullptr) const;
    void MenuMouseCheck(const char* what);
    void PauseMenu();
    // keys and the mouse over a set of picked things (the pause menu's bent panes, or a flat screen): W / S, A / D, Enter, clicks, drags
    void MenuControl(std::vector<MenuHit>& hits, int& sel, const std::function<int(ImVec2, int*, ImVec2*)>& hitAt, const std::function<void(const MenuHit&)>& doIt, bool pages);

    // ================================================================== screens (Screens editor): main menu, options, death, credits, your own
    ScreenSet screens; std::string screensPath;
    int curScreen = -1, screenSel = -2; std::vector<int> screenBack; double screenT = 0, screenPrevT = -1; bool screenAudible = false;   // audible: sound cues and typing play (in play, or the timeline playing)
    bool menuSession = false; std::string menuEditorWorld; Player menuEditorCam;   // playing from the main menu (and what to go back to)
    std::vector<MenuHit> screenHits; std::unique_ptr<ImDrawList> screenList;
    void LoadScreens();
    void SaveScreens() { if (!projectDir.empty()) saveScreens(screensPath, screens); }
    std::string ScreensDir() { std::string d = projectDir + "/screens"; std::error_code ec; if (!gameOnly) fs::create_directories(fs::u8path(d), ec); return d; }
    mc::Screen* CurScreen() { return curScreen >= 0 && curScreen < (int)screens.screens.size() ? &screens.screens[curScreen] : nullptr; }

    // ---- pictures, GIFs and videos (in the game's "screens" folder)
    struct PicTex { media::Frames f; std::vector<ComPtr<ID3D11ShaderResourceView>> tex; bool failed = false, told = false; double failedAt = 0; };   // told: its error shown once (it is looked for again now and then)
    std::map<std::string, PicTex> pics;
    ID3D11ShaderResourceView* PictureAt(const std::string& file, double t, bool loop, int* w = nullptr, int* h = nullptr);
    struct VidTex { media::Video v; ComPtr<ID3D11Texture2D> tex; ComPtr<ID3D11ShaderResourceView> srv; bool failed = false; double lastT = 0; };
    std::map<std::string, std::unique_ptr<VidTex>> vids;
    ID3D11ShaderResourceView* VideoAt(const std::string& file, double t, bool loop, int* w, int* h);

    // ---- the compositor: one full-screen pass per node, into float pictures
    struct CompRT { ComPtr<ID3D11Texture2D> t; ComPtr<ID3D11RenderTargetView> rtv; ComPtr<ID3D11ShaderResourceView> srv; int w = 0, h = 0; };
    struct alignas(16) CompCB { float p0[4], p1[4], c0[4], c1[4], c2[4], size[4], misc[4], rect[4], extra[4]; };   // extra: x seconds into the screen, yz the shake (uv)
    std::map<int, CompRT> compRT; CompRT compBg, compBg2, compUi, compA, compB, compC, screenPreview;
    ComPtr<ID3D11PixelShader> psComp; ComPtr<ID3D11Buffer> cbComp; ComPtr<ID3D11ShaderResourceView> blackSRV;
    void MakeCompRT(CompRT& r, int w, int h, DXGI_FORMAT f = DXGI_FORMAT_R16G16B16A16_FLOAT);
    void InitCompositor();
    static void CompColor(float* o, uint32_t c) { o[0] = ((c >> 16) & 255) / 255.f; o[1] = ((c >> 8) & 255) / 255.f; o[2] = (c & 255) / 255.f; o[3] = 1; }
    void CompPass(ID3D11RenderTargetView* dst, int w, int h, int op, ID3D11ShaderResourceView* a, ID3D11ShaderResourceView* b, CompCB cb);
    // a picture of size iw x ih on a W x H screen: where it sits (u0, v0, u1, v1); fit 0 fill, 1 all of it, 2 stretch
    static void FitRect(int iw, int ih, int W, int H, int fit, float* r);
    // a screen into `out` (W x H): background, its items (ui: an ImDrawList at W x H), then the node graph; fade 0..1
    // ---- planets: one shader draws the stars, a haze and the planet in its layers (Space backgrounds, the Planets editor's preview)
    struct alignas(16) PlanetCB { float a[4], pos[4], sun[4], axis[4], neb[4], ocean[4], deep[4], land[4], band[8][4], ice[4], cloud[4], cloud2[4], atmo[4], atmo2[4], night[4], ring[4], ring2[4], ring3[4], cor[4], vein[4], cor2[4], tend[4], sp0[4], sp1[4], sp2[4]; };
    ComPtr<ID3D11PixelShader> psPlanet, psHudDepth, psSkySpace; ComPtr<ID3D11Buffer> cbPlanet;
    bool spaceMode = false;   // (RenderWorld: a cutscene is out in space this frame - the world hidden)
    Planet PlanetFor(const std::string& name) const;
    void DrawPlanet(ID3D11RenderTargetView* dst, int W, int H, const Planet& pl, const ScreenBg& v, double t);
    // a cutscene out in space: the planet's numbers for the sky - where it hangs in the world (as seen from anywhere), lit by the world's sun
    void SetSpaceSky(const CutSpace& s, const FrameCB& fc);
    PlanetCB MakePlanetCB(const Planet& pl, const ScreenBg& v, double t, float aspectWH);
    // the Planets editor
    bool planetsEdOpen = false, focusPlanetsEd = false; int planetSel = 0; CompRT planetPreview; float planetPrevSpin = 12, planetPrevSun = -55;
    void RenderPlanetPreview();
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
    struct LodGroup { ComPtr<ID3D11Buffer> vb, ib; UINT n = 0; bool built = false; UINT inst = 0; bool fadeShown = false, fading = false, inSel = false; double fadeT0 = 0; };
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
    void UpdateLod();
    bool LodBuilt(int k, I3 g, I3 cc) const;
    void LodVisit(int k, I3 g, I3 cc);
    bool lodSelForce = true; int lodSelWait = 0;   // lodSelForce: something went (its place must be filled now); lodSelWait: frames since the last choice
    uint64_t lodSelGen = 1, lodSelDone = 0; I3 lodSelAt{ INT_MIN, 0, 0 }; int lodSelKey[3] = { -1, -1, -1 }; std::vector<LodDraw> lodDrawSel;   // the choice is kept while nothing changed
    bool lodSelRun = false; I3 lodSelCC{ 0, 0, 0 }; std::vector<I3> lodSelTodo; size_t lodSelPos = 0; std::vector<LodDraw> lodDrawNext; std::unordered_set<I3, I3Hash> lodCoveredNext;   // a new choice being made, a slice each frame
    void LodSelect();
    // ---- the fog grid (smooth fog): 160 x 90 x 64 cells following the camera, worked out a little more each frame
    static constexpr int FOGW = 160, FOGH = 90, FOGD = 64;
    ComPtr<ID3D11Texture3D> fogCell[2], fogSum; ComPtr<ID3D11UnorderedAccessView> fogCellUAV[2], fogSumUAV; ComPtr<ID3D11ShaderResourceView> fogCellSRV[2], fogSumSRV;
    ComPtr<ID3D11PixelShader> psFogGrid; int fogCur = 0; bool fogHistOk = false; bool fogGridNow = false;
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
    const AmbientSettings* AmbientAt(V3 p) const;
    // ================================================================== rooms (the Room Manager): found by the map cameras - the air closed in by walls and doors round each
    // and doors (a room without a roof: by its floor) - or marked by hand. Each has a name, its own ambient light and music; the map shows a room
    // once you walk in, and Map Stations reveal the rooms they are set to
    RoomSet rooms; bool roomsOpenW = false, focusRooms = false, showRooms = true; int roomSel = -1; double roomCheckT = 0, roomSeedT = 0; size_t roomHist = 0;
    uint32_t curRoom = 0; double roomNameAt = -99; std::string roomNameText;
    struct RoomReveal { uint32_t id = 0; bool own = true; std::vector<I3> cells; size_t at = 0; V3 from{ 0, 0, 0 }; double t0 = -1; };   // (from, t0: the pulse - cells nearest first)
    static constexpr double PULSE_SPEED = 26;   // blocks a second
    V3 pulseFrom{ 0, 0, 0 }; double pulseT0 = -1000, pulseEnd = -1000;   // the last pulse (the map draws its ring)
    std::deque<RoomReveal> roomReveals;
    void SaveRooms() { if (world && !worldDir.empty()) saveRooms(worldDir + "/rooms.txt", rooms.list); }
    void LoadRooms() { roomPeek.clear(); rooms = RoomSet{}; if (!worldDir.empty()) loadRooms(worldDir + "/rooms.txt", rooms.list); curRoom = 0; roomSel = -1; roomReveals.clear(); }
    mutable std::unordered_map<I3, std::unique_ptr<Chunk>, I3Hash> roomPeek;   // chunks that are not loaded, read from disk for the room search (whole rooms, even far ones)
    mutable int peekBudget = 6;   // chunks read from disk a frame (more would stutter: the searches wait for the next frame)
    RoomWorld RoomWorldNow() const;
    I3 RoomProbe() const { V3 p = playMode && !cutRun.on ? player.eye() : camPos; return { ifloor(p.x), ifloor(p.y), ifloor(p.z) }; }   // (a cutscene: the room its camera is in)
    uint32_t RoomHere() const;   // (the room you are in: found by itself)
    // ---- map cameras: what a Map Station fires (same ID): each looks all around and puts what it sees on the map (downloaded), its room whole
    I3 CameraBlock(const WorldObject& o) const;
    std::vector<I3> CameraSeeds() const { std::vector<I3> v; for (const WorldObject& o : objects) if (o.kind == ObjKind::MapCamera) v.push_back(CameraBlock(o)); return v; }
    bool CameraRoom(uint32_t id) const;
    const WorldObject* CameraOf(uint32_t id) const;
    void UpdateRooms(double dt);
    // ---- in play: walking into a room - its name, its music, the map shows it
    std::string RoomFlag(const char* kind, uint32_t id) const { return std::string(kind) + ":" + CurrentWorld() + ":" + std::to_string(id); }
    void QueueRoomReveal(uint32_t id, bool own);
    void UpdateRoomReveals();
    bool RoomRevealed(uint32_t id) const { return evRun.flags.count(RoomFlag("roomseen", id)) > 0; }
    void RoomsInPlay();
    void ApplyRoomMusic(const RoomDef* d);
    // ---- Samus appears (a new game, a loaded file): her fanfare once; the room's music after it
    static constexpr int TAG_SPAWNFAN = 38; double spawnUntil = -1; uint32_t roomMusicLater = 0;
    void SpawnFanfare();
    // ================================================================== loading: before playing, everything gets ready - the world and its meshes, the far copies, the
    // rooms, the ambient lights, every lamp's baked shadow - then the visor boots up (black, the helmet, cyan outlines, colour, the HUD)
    bool loadingOn = false, bootOn = false, loadBoot = true, fanfareLater = false; int loadStep = 0, loadStable = 0, lshStaticBaked = 0; size_t loadLastLoaded = 0;
    double loadT = 0, loadStepT = 0, bootT = 0; std::string loadWhat; float loadFrac = 0, loadShown = 0; int loadLampsDone = 0, loadLampsAll = 0;
    bool Frozen() const { return (playMode || bench.loading) && (loadingOn || bootOn); }
    void BeginLoading(bool boot);
    void NextLoadStep() { loadStep++; loadStepT = 0; loadStable = 0; }
    double BootLen() const { return std::max(0.f, screens.bootHelmet) + std::max(0.f, screens.bootWire) + std::max(0.f, screens.bootColor) + std::max(0.f, screens.bootHud); }
    void FinishLoading();
    void UpdateLoading(double dt);
    void DrawLoading(ImDrawList* dl, float vx, float vy, float cw, float ch);
    float BootPhase(int k) const;
    void UpdateSpawnFanfare();
    void DrawRoomName(ImDrawList* dl, float vx, float vy, float cw);
    void DrawRoomsInWorld(ImDrawList* dl);
    int leakShow = -1;   // a door's leak drawn in the world (rooms.leaks)
    BlockId HoleFiller(I3 c) const;
    void FillHole(I3 c);
    void GoNear(I3 c) { player.feet = { c.x + 0.5, c.y + 1.5, c.z + 0.5 - 3 }; player.flying = true; player.yaw = 0; player.pitch = -0.35; }
    void LeakUI(const char* id, int leak, I3 at, const std::vector<I3>& gaps, bool roofless);
    void DrawLeak(ImDrawList* dl, const std::vector<I3>& path, const std::vector<I3>& gaps, I3 at);
    std::string RoomStatus(const RoomDef& d) const;
    void RoomsWindow();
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
    void PlanetsEditor();
    void RenderScreenPicture(const mc::Screen& sc, ID3D11RenderTargetView* out, int W, int H, ImDrawList* ui, float fade, bool sceneReady);

    // ---- the Corruption look's items: a visor frame (the scan visor or a metal plate), rings turning, scan target lines, a picture gallery, the visor pointer
    static ImU32 CorCol(uint32_t c, float a) { return IM_COL32((c >> 16) & 255, (c >> 8) & 255, c & 255, (int)(std::clamp(a, 0.f, 1.f) * 255)); }
    static uint32_t CorMix(uint32_t a, uint32_t b, float k);
    static float CorHash(uint32_t v) { v ^= v * 0x9E3779B9u; v ^= v >> 15; v *= 0x85EBCA6Bu; v ^= v >> 13; return (v & 0xFFFF) / 65535.f; }
    static void CorHatch(ImDrawList* dl, ImVec2 p0, ImVec2 p1, ImU32 c, float step, float th);
    void DrawFrame(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al);
    void DrawCodeCloud(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al);
    void DrawFlare(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al);
    void DrawShadow(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al);
    void DrawDust(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al);
    void DrawSignal(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al);
    void DrawVeins(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al);
    void DrawRings(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al);
    void DrawTargetLines(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al);
    std::map<std::string, std::pair<double, std::vector<std::string>>> galleryFiles;   // a gallery's folder -> when it was looked at, its pictures (sorted)
    int galleryPick = 0;   // the picture the gallery on the shown screen shows
    const std::vector<std::string>& GalleryFiles(const std::string& folder);
    void DrawGallery(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float ts, float al, bool live);
    double pointerMovedAt = -100; ImVec2 pointerLast{ -1, -1 };
    void DrawPointer(ImDrawList* dl, int W, int H);
    // ---- the items of a screen: drawn into screenList (W x H), buttons and options into screenHits
    std::string pickedTip;   // the picked button's tip (a text's {tip})
    // ---- screen transitions: the last picture is kept; when the screen changes (another screen, the game, a pop-up) the old and the new are put together for a moment
    struct alignas(16) TransCB { float tr[4], col[4], size[4]; };
    ComPtr<ID3D11PixelShader> psTrans; ComPtr<ID3D11Buffer> cbTrans; CompRT transFromRT, transToRT;
    bool transHave = false, transOn = false, transOut = false, pendingTransSet = false; float transT = 0; int transPrev = -2; Transition transNow, pendingTrans;
    std::vector<Transition> screenTrans;   // the shown screen's buttons' own transitions (MenuHit::trans)
    void TransitionStep(double dt, bool ev);
    ImFont* fontDisplay = nullptr; ImFont* fontBody = nullptr; ImFont* fontMono = nullptr;   // Chakra Petch (titles, buttons), Barlow (sentences), Liberation Mono (terminals); null: not found next to the program
    ImFont* FontOf(int k) const { return k == 1 && fontDisplay ? fontDisplay : k == 2 && fontBody ? fontBody : k == 3 && fontMono ? fontMono : ImGui::GetIO().Fonts->Fonts[0]; }
    // the save files as cards side by side: FILE k and its %, where it was saved, energy tanks, time and missiles (an empty one: a new game)
    void SaveCards(ImDrawList* dl, ImFont* font, const ScreenItem& it, ImVec2 a, ImVec2 b, float ts, float al, bool live);
    void BuildScreenList(const mc::Screen& sc, int W, int H, bool live);
    // an item coming in with an effect: drawn several times, each through its own window (a scan line, glitch slices)
    void ItemComeIn(ImDrawList* dl, const ScreenItem& it, float p, ImVec2 a, ImVec2 b, float al, const std::function<void(ImVec2, ImVec2, float)>& draw);
    // a typed text's extras: the blinking cursor after its letters, the made-up scanner code around it
    void TextExtras(ImDrawList* dl, const ScreenItem& it, int ii, ImVec2 a, ImVec2 b, float al, ImVec2 typedEnd, float ts);
    int ScreenHitAt(ImVec2 m, ImVec2* px) const;

    // ---- moving between screens
    void PlaceScreenCamera(const mc::Screen& sc);
    void ShowScreen(int idx, bool remember);
    void CloseScreens() { curScreen = -1; screenBack.clear(); bindCapture = -1; inNewGameIntro = false; }
    void PlayFromMenu();
    void LeaveMenuSession();
    void BackToMainMenu();
    void ScreenAction(ScreenAct a, const std::string& target);
    void ScreenBack();
    void ScreenInput();
    std::map<int, size_t> typed;   // typed texts: how much has shown (for the letter sound)
    std::set<int> appeared, scrAppeared;   // texts that have appeared on the shown screen (its "text appears" sound once each); the editor's preview's own
    void ScreenNext();
    void UpdateScreens(double dt);
    // ---- the death sequence (Player > Rules > Health and dying): the hit, static, the suit shutting down, the picture switching off
    struct DeathFx { float slow = 1, stat = 0, shut = 0, tv = 0, black = 0, drop = 0, roll = 0, hud = 1, hudGlitch = 0; float statPhase = -1; };
    DeathFx DeathNow() const;
    float DeathHudAlpha(const HudElement& e) const;
    int deathPhaseWas = -1; IXAudio2SourceVoice* deathStaticVoice = nullptr; SoundUse deathStaticUse; IXAudio2SourceVoice* powerVoice = nullptr; SoundUse powerUse;
    static constexpr int TAG_DEATHSTATIC = 34, TAG_POWERDOWN = 35;
    void UpdateDeathSounds();
    bool deathSkipHeld = true;
    void DeathSkip();
    void CheckDeathScreen();

    // ================================================================== save files (Prime style: only at Save Stations)
    int curSlot = -1;          // the file being played (1, 2, 3...; 0: the editor's own test file when playing with F5; -1: none yet)
    double playTime = 0;       // seconds played in this file
    bool savePrompt = false; uint32_t saveStationId = 0;
    std::map<int, SaveGame> slotInfo; int eraseArm = 0; double eraseArmT = 0;
    std::string SlotDir(int slot) const { return SavesRoot() + "/" + (slot <= 0 ? std::string("editor") : "file" + std::to_string(slot)); }
    int SlotCount() const { for (const mc::Screen& s : screens.screens) for (const ScreenItem& i : s.items) if (i.kind == ScreenItemKind::SaveSlots) return i.slots; return 3; }
    void RefreshSlots() { slotInfo.clear(); for (int k = 1; k <= std::max(SlotCount(), 12); k++) { SaveGame g; if (loadGame(SlotDir(k), g)) slotInfo[k] = g; } }
    int NewestSlot() const;
    // the items found (pickups that stay taken: keys, collectibles) of all there are, in every world
    float Completion(int* found = nullptr, int* total = nullptr);
    static std::string SaveTitle(const WorldObject* st) { return st && !st->save.title.empty() ? st->save.title : std::string("Game Saved!"); }
    static std::string SaveText(const WorldObject* st);
    void RefillAmmo();
    double savedBannerAt = -10; std::string savedBannerTitle, savedBannerText;
    void ShowSaved(const WorldObject* st);
    void DrawSavedBanner(ImDrawList* dl);
    void UseSaveStation(const WorldObject& st);
    uint32_t saveSeqId = 0; float saveSeqT = 0;   // a Save Station at work: its animation, then saving and the pop-up (you can't move meanwhile)
    void UpdateSaveSequence(double dt);
    void CloseSavePrompt() { savePrompt = false; paused = false; Capture(true); }
    // after saving: the station plays its animation (from its model), and only then can you move again
    uint32_t saveAnimId = 0; int saveAnimClip = -1; float saveAnimT = 0, saveAnimLen = 0;
    int SaveClipOf(const WorldObject& st);
    void StartSaveAnim(const WorldObject& st);
    void UpdateSaveAnim(double dt);
    MenuPane SavePromptPane();
    bool quickSaving = false;
    bool WriteSave(bool quiet = false);
    void GoToWorld(const std::string& w);
    void StartSlot(int slot);
    bool LoadSlot(int slot);
    int fileMenuSlot = 0, codexPick = 0; float codexScroll = 0;   // the file picked on the Files screen (its menu and codex), the codex entry shown
    void SlotPicked(int slot);
    // ---- starting a file: the game-start sound, the screen fades to black, then the game (a new one: its intro first, if there is one)
    bool startOn = false, inNewGameIntro = false; double startT = 0, startLen = 1.5; int startSlotN = 0, pendingSlot = 0; bool startLoad = false; float blackIn = 0;
    float BlackLevel() const { return startOn ? (float)std::clamp(startT / std::max(0.05, startLen), 0.0, 1.0) : blackIn; }
    void BeginStart(int slot, bool load);
    void UpdateStart(double dt);
    void SlotErase(int slot);

    // ================================================================== the Screens editor: screens, their items on a 2D canvas, background, compositor
    bool screensEdOpen = false, focusScreensEd = false; int scrEd = 0, scrItem = -1, scrNode = 0; float scrPrevW = 0, scrPrevH = 0;
    // the timeline (Screens > Layout): the playhead, playing, zoom; dragging bars, edges, keyframes, the playhead, the screen's end
    double scrPlayT = 0, scrPrevT = -1, scrClock = -1; bool scrPlaying = true, scrAudible = false, tlSnap = true; std::map<int, size_t> scrTyped;
    float tlPps = 60, tlScroll = 0, tlRowScroll = 0; int stDrag = 0, tlDragItem = -1, tlDragKey = -1, tlKeySel = -1; float tlGrabT = 0, tlOrigA = 0, tlOrigB = 0; std::vector<float> tlOrigKeys;
    float scrDragX = 0, scrDragY = 0, scrOrig[6] = {}; int scrDragMode = 0;   // 1 move, 2 resize; where the mouse took it, and what it was (x y w h scale alpha)
    ImVec2 nodePan{ 40, 40 }; float nodeZoom = 1; int linkFrom = 0, linkTo = 0, linkSlot = -1; bool linkDragging = false;
    mc::Screen* EdScreen() { return scrEd >= 0 && scrEd < (int)screens.screens.size() ? &screens.screens[scrEd] : nullptr; }
    std::vector<std::string> ScreenFiles(bool video);
    std::string ImportScreenFile(bool video);
    bool FileCombo(const char* id, std::string& file, bool video);
    // ---- the DS render mode's bottom screen: a screen (role "DS bottom screen", else a ready-made one), drawn under the game in its own picture
    // the private draw lists (HUD, menus, screens, DS) belong to ImGui's context: let go of them before ImGui::DestroyContext - each one
    // takes itself off the context's list when destroyed, and after the context is gone that read freed memory (a crash on closing)
    void FreeDrawLists() { hudLists.clear(); hudListsReady = false; menuLists.clear(); screenList.reset(); dsList.reset(); }
    std::unique_ptr<ImDrawList> dsList; CompRT dsBotRT; double dsT = 0, dsPrevT = -1; std::map<int, size_t> dsTyped; std::set<int> dsAppeared;
    mc::Screen dsDefault; bool dsDefaultMade = false, dsBotReady = false;
    float ScrAspect(const mc::Screen* sc);   // (the editor's canvas: the DS bottom screen is 4:3)
    const mc::Screen& DsScreen();
    bool DsTakes(ScreenItemKind k, const std::string& name = "");
    bool DsTakesHud(const HudElement& e) { return dsFrame && (DsTakes(ScreenItemKind::HudPart, e.name) || (e.kind == HudKind::Minimap && DsTakes(ScreenItemKind::Minimap))); }
    void DsLayout();
    void BuildDsBottom(double dt);
    void RenderDsBottom();
    void DsShow(ImDrawList* dl);
    static ImU32 ScrCol(uint32_t c, float a) { return IM_COL32((c >> 16) & 255, (c >> 8) & 255, c & 255, (int)(std::clamp(a, 0.f, 1.f) * 255)); }
    void ScrPlaceholder(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al, const std::string& label);
    void DrawScreenMinimap(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al);
    void DrawScreenMessages(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, ImFont* font, float ts, float al);
    void DrawScreenHudPart(ImDrawList* dl, const ScreenItem& it, ImVec2 a, ImVec2 b, float al);
    void BuildScreenPreview();
    void RenderScreenPreview();
    bool TransEdit(const char* label, Transition& t);
    void ApplyLayoutNow(ScreenLayout l);
    static void ApplyReadyLook(mc::Screen& sc);
    void ScreensEditor();
    void ScreenPreviewImage(float w, float h);
    // ---- the timeline: one row per item (back to front), its bar from when it appears to when it goes, fades as slopes,
    // keyframes as diamonds; the playhead (what the canvas shows), the screen's end. Drag bars, their ends, keys, the playhead.
    static ImU32 TlKindColor(ScreenItemKind k, int a);
    void ScreenTimeline(mc::Screen& sc, bool& ch, float height);
    // ---- the stack (intros): steps one after another - a picture (stays / zooms in), a text typed, a wait, a sound, clear
    int stackSel = -1;
    static ImU32 StepColor(StepKind k);
    std::string StepSummary(const StackStep& s);
    StackStep NewStep(const mc::Screen& sc, StepKind k, int after);
    void StackChanged(mc::Screen& sc, bool& ch) { sc.duration = buildStack(sc.stack).length; ch = true; }
    void ScreenStack(mc::Screen& sc, bool& ch, float height);
    bool TextLookUI(float& weight, float& outline, uint32_t& outlineColor, int* font = nullptr);
    void StepProps(mc::Screen& sc, StackStep& s, bool& ch);
    void ScreenLayoutTab(mc::Screen& sc, bool& ch);
    int ch_() const { return ch; }
    void ScreenItemProps(ScreenItem& it, bool& ch);
    void ScreenSoundTab(mc::Screen& sc, bool& ch);
    void ScreenBgTab(mc::Screen& sc, bool& ch);

    // ---- the compositor's node editor (like Blender's): drag nodes, drag from an output to an input, right click to add
    void NodeEditor(mc::Screen& sc, bool& ch);

    // ---- Player editor > Menu: pages (tabs), their panes, the panes' items
    bool menuEdAlways = false; int menuEdPane = 0, menuEdItem = -1; bool selectMenuTab = false, selectVisorsTab = false; int visorEd = 1;
    float menuDragX = 0, menuDragY = 0; int menuDragMode = 0;   // 1 move, 2 resize
    std::vector<MenuPane>* MenuEdPanes();
    MenuPane* MenuEdPane() { auto* v = MenuEdPanes(); return v && menuEdPane >= 0 && menuEdPane < (int)v->size() ? &(*v)[menuEdPane] : nullptr; }
    MenuItem* MenuEdItem() { MenuPane* p = MenuEdPane(); return p && menuEdItem >= 0 && menuEdItem < (int)p->items.size() ? &p->items[menuEdItem] : nullptr; }
    static bool ColorU32(const char* id, uint32_t& v);
    void MenuList(bool& ch);
    void MenuCanvas(ImVec2 avail, bool& ch);
    void MenuProps(bool& ch);
    void MenuTab();
    // ---- Player editor > Visors: each visor's look (over the world picture, never the HUD) and the Scan Visor's settings
    void VisorsTab();
    // ---- coordinates: a landing site that needs them is hidden on the gunship's map until they come in (a terminal scanned, a data disc, a signal, an event card)
    std::string coordSite, coordArea, coordHow;
    bool GiveCoords(const std::string& site, const std::string& how);
    void CoordsInspector(WorldObject& o, bool& ch_);
    void PhysicsInspector(WorldObject& o, bool& ch_);
    void BreakableInspector(WorldObject& o, bool& ch_);
    void ScanInspector(WorldObject& o);
    // ================================================================== enemies (Player editor > Enemies): types by ID, placed as Enemy objects
    EnemySet enemies;
    void SaveEnemies() { if (!projectDir.empty()) saveEnemies(projectDir + "/enemies.txt", enemies); }
    std::map<uint32_t, EnemyState> enemyRt;                 // Play mode: each enemy's state, by object id
    std::set<std::string> enemyGone;                        // "world#id": defeated for good (respawn: never)
    std::set<std::string> zonesCleared;                     // "world#id": the zone's "cleared" card has fired
    std::map<uint32_t, float> enemyAnimT; std::map<uint32_t, int> enemyAnimClip;
    struct EnemyShot { V3 pos, dir; float speed, damage, life; uint32_t color; std::string from; float gravity = 0, homing = 0, size = 0.22f; };
    std::vector<EnemyShot> enemyShots;
    struct EnemyDropRt { V3 pos; std::string what; int amount; float life; uint32_t id; V3 vel{ 0, 0, 0 }; };
    std::vector<EnemyDropRt> enemyDrops; uint32_t dropSeq = 0;
    float playerInvuln = 0; uint32_t enemyRand = 12345;
    float Rand01() { enemyRand = enemyRand * 1664525u + 1013904223u; return (enemyRand >> 8) / 16777216.f; }
    // the model, fitted to the type's size (its largest side)
    double EnemyFit(const EnemyType& t);
    void ApplyEnemyType(WorldObject& o);
    bool EnemySolid(int x, int y, int z) const;
    V3 PlayerMiddle() const { return player.ball ? BallCentreC() : player.feet + V3{ 0, player.height * 0.55, 0 }; }
    V3 BallCentreC() const { return player.feet + V3{ 0, std::max(0.05f, game.player.ballSize * 0.5f), 0 }; }
    Box3 PlayerBox() const;
    static bool BoxesTouch(const Box3& a, const Box3& b) { return a.lo.x < b.hi.x && a.hi.x > b.lo.x && a.lo.y < b.hi.y && a.hi.y > b.lo.y && a.lo.z < b.hi.z && a.hi.z > b.lo.z; }
    void HurtPlayer(float dmg, V3 from, const std::string& by);
    const WorldObject* ObjById(uint32_t id) const { for (const WorldObject& o : objects) if (o.id == id) return &o; return nullptr; }
    std::string GoneKey(uint32_t id) const { return CurrentWorld() + "#" + std::to_string(id); }
    // a hit on an enemy: what it does depends on its weaknesses
    void DamageEnemy(uint32_t id, float base, const std::string& weapon, bool missile, bool charged, bool bomb, V3 from, const std::string& part = "");
    void KillEnemy(const WorldObject& o, EnemyState& s, const EnemyType& t, bool drops = true);
    // ---- her own body in first person: looking down you see her legs and torso; shadows and mirrors show all of her (the camera's own view leaves out
    // the head, shoulders and arms). Walks, runs, falls, lands with the model's animations; the jump and morphing are poses made here
    BodyState bodySt; ModelGpu bodyFull, bodyFp; WorldObject bodyAt; bool bodyReady = false, bodyFpView = false; double bodyYawOff = 0, bodyMorphIn = -10, bodyMorphOut = -10;
    void UpdateBody(double dt);
    void DrawBody(int pass, V3 cam, bool cameraView);
    // ---- physics: dynamic objects fall, tip over, roll, bounce, stack, float or sink; shots, bombs and Samus push them (play only: back where they were put after)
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
    struct BreakRt { float hp = -1; bool broken = false; float back = -1, shake = 0; uint32_t room = 0; };
    std::map<uint32_t, BreakRt> breakRt;
    bool BrokenNow(const WorldObject& o) const;
    WorldObject* BreakableAt(V3 at, double g);
    ParticleSettings BreakBurst(const BreakSettings& B, bool big);
    void HitBreakable(WorldObject& o, const std::string& weapon, bool missile, bool charged, float base, V3 at, V3 dir);
    void BombBreakables(V3 at, double reach, float dmg, bool power);
    void SpawnObjectDebris(const WorldObject& o, bool explode, V3 push);
    void BreakObject(WorldObject& o, V3 dir);
    void BreakableState();
    // every door of a room closed: nothing in it can be seen from outside (a door is in a room's wall: the air beside its opening is that room's)
    bool RoomShut(uint32_t room, std::map<uint32_t, bool>& known);
    void UpdateBreakables(double dt);
    // ---- dying: the model in pieces (explode: little cubes; fracture: a few big chunks), flung and tumbling
    struct DebrisSet { std::vector<ModelGpu> pieces; std::vector<V3> centres; };
    std::map<std::string, DebrisSet> debrisSets;
    struct Debris { std::string set, model; int piece; V3 pos, vel, ax, ay, az, spinAxis; double spin, scale; float life, maxLife; };
    std::vector<Debris> debris;
    bool ModelTriangles(const std::string& name, std::vector<Vtx>& out, bool& mesh);
    DebrisSet& DebrisOf(const std::string& model, bool explode);
    void SpawnDebris(const WorldObject& o, const EnemyState& s, const EnemyType& t, bool explode);
    // ---- block chips: little cubes of the block a shot hits, knocked off its face (a beam: a few, slow; charged: more, faster; a missile: a burst)
    struct Chip { V3 pos, vel, ax, ay, az, spinAxis; double spin, size; float life, maxLife; BlockId block; };
    std::vector<Chip> chips; std::map<BlockId, ModelGpu> chipGpu;
    const ModelGpu* ChipMesh(BlockId b);
    void ChipsFrom(int x, int y, int z, V3 at, V3 dir, float strength);
    void BombChips(V3 at, float strength, int faces);
    float ShotChips(const Shot& s);
    void UpdateChips(double dt);
    void DrawChips(int pass, V3 cam);
    void UpdateDebris(double dt);
    // draws a model's mesh (or a piece of it) with any axes: pos is where its pivot goes
    void DrawModelPiece(const std::string& model, int pass, V3 cam, V3 pos, V3 ax, V3 ay, V3 az, const ModelGpu& g);
    bool EnemyDrawable(const WorldObject& o);
    void DrawEnemy(const WorldObject& o, int pass, V3 cam);
    void DrawDebris(int pass, V3 cam);
    void DrawEnemyDrops(int pass, V3 cam);
    void EnemyAnimate(const WorldObject& o, const EnemyState& s, const EnemyType& t, double dt, const std::string* force = nullptr);
    void UpdateEnemies(double dt);
    void DrawEnemyShots();
    // the hurt flash: hit enemies drawn once more, bright, over themselves
    void DrawEnemyFlashes();
    // ================================================================== bosses (Player editor > Bosses): an enemy type made a boss
    BossSet bosses; int bossEd = 0; bool selectBossesTab = false; int bossPhaseEd = 0;
    void SaveBosses() { if (!projectDir.empty()) saveBosses(projectDir + "/bosses.txt", bosses); }
    std::map<uint32_t, BossState> bossRt;                   // Play mode: each boss's fight, by object id
    std::map<uint32_t, std::map<std::string, Box3>> bossPose;   // its model parts where the animation has them now (model blocks)
    std::map<std::string, Box3> bossRest;                   // "model#part": where the part is without animation
    uint32_t bossShown = 0, fightNowId = 0; float bossBarLag = 1, bossBarFade = 0;   // the boss bar: whose; its white part catching up; fading out
    std::set<uint32_t> bossSealed;                          // doors the fight locked
    std::set<uint32_t> spawnedIds;                          // enemies a boss called in (not saved with the world)
    std::vector<std::pair<int, V3>> spawnQueue;
    float camShake = 0, countdownT = -1, countdownMax = 0; std::string countdownLabel;
    std::vector<WorldObject> SavedObjects() const;
    void ClearSpawned();
    std::string BossTitle(const BossDef& d) const { if (!d.title.empty()) return d.title; const EnemyType* t = enemies.find(d.enemyType); return t ? t->name : "Boss"; }
    static Box3 ZoneBox(const WorldObject& z) { Box3 zb{ z.pos - z.size * 0.5, z.pos + z.size * 0.5 }; zb.lo.y = z.pos.y; zb.hi.y = z.pos.y + z.size.y; return zb; }
    static V3 Mid(const Box3& b) { return (b.lo + b.hi) * 0.5; }
    void StartBossFight(const WorldObject& o);
    void UnsealDoors() { for (uint32_t id : bossSealed) evLocked.erase(id); bossSealed.clear(); }
    void ResetBossFights();
    void UpdateBoss(const WorldObject& o, EnemyState& s, const EnemyType& t, const BossDef& d, const SolidFn& solid, V3 you, bool sees, double dt);
    void HitBoss(const WorldObject& o, EnemyState& s, const EnemyType& t, const BossDef& d, float dmg, const std::string& part, V3 from);
    void BossPoseBoxes(uint32_t id, const MeshModel& m, const std::vector<MeshVert>& posed, const BossDef& d);
    bool BossPartWorld(uint32_t id, const EnemyState& s, const EnemyType& t, const BossPart& p, Box3& out);
    bool BossGlow(uint32_t id, float gl[3]);
    void SpawnQueued();
    void UpdateBossBar(double dt);
    void DrawBossBar(ImDrawList* dl);
    void DrawCountdown(ImDrawList* dl);
    // ---- Player editor > Bosses
    void FightNow(int type);
    bool PartCombo(const char* id, const BossDef& d, std::string& v, bool weakOnly, const char* none);
    bool BossMoveEdit(BossMove& m, const BossDef& d, const EnemyType* t, PickOrder order);
    void BossesTab();
    // ---- Player editor > Enemies: the enemy types
    int enemyEd = 1; bool selectEnemiesTab = false;
    HudTarget enemyView; ComPtr<ID3D11DepthStencilView> enemyViewDSV; int evDW = 0, evDH = 0; ImVec2 enemyViewWant{ 0, 0 }; std::string enemyViewModel;
    int EnemyUses(int id) const { int n = 0; for (const WorldObject& o : objects) if (o.kind == ObjKind::Enemy && o.enemyType == id) n++; return n; }
    void RenderEnemyView();
    std::vector<std::string> WeaponNames();
    bool ClipField(const char* id, const std::string& model, std::string& v);
    bool SoundFileField(const char* id, std::string& file);
    void DropSound(const EnemyDropRt& d, SoundSet PlayerSounds::* fallback);
    std::vector<std::string> DropKinds() const;
    bool enemyDropsPage = false;
    void DropLooksUI(bool& ch);
    void EnemiesTab();
    void EnemyInspector(WorldObject& o);
    // ================================================================== the map (M): a hologram of what you have seen
    // Seen blocks come from your eyes (a few hundred rays a frame), the floor you walk on, and Map Stations: touching one
    // wakes every map camera with the same ID, and each looks all around from where it is. Seen doors show in their own
    // colour and size. The seen blocks are kept per world for this play session.
    struct MapVert { float p[3], n[3], uv[2], size[2], born, col[4]; };
    struct MapGpuChunk { ComPtr<ID3D11Buffer> vb; UINT count = 0, mine = 0, lineFirst = 0, lineCount = 0, lineMine = 0; };   // surfaces (yours first, then downloaded: count), then lines from lineFirst (yours first)
    std::unordered_map<std::string, SeenMap> seenMaps;
    std::set<std::string> stationsUsed;
    std::unordered_map<I3, MapGpuChunk, I3Hash> mapGpu; std::string mapGpuWorld;
    ComPtr<ID3D11Buffer> mapMarks; UINT mapMarksCap = 0;
    HudTarget mapView; ComPtr<ID3D11DepthStencilView> mapDSV; int mapDW = 0, mapDH = 0; ImVec2 mapWant{ 0, 0 };
    bool mapOpen = false; float mapYaw = 0, mapPitch = 0.8f, mapDist = 40; V3 mapCenter{ 0, 0, 0 }; double mapOpenT = 0; uint32_t mapFrame = 0;
    static constexpr uint32_t MAP_TINT = 0x3AC8FF, MAP_DOWN = 0xFFB040, MAP_YOU = 0xFF4A6A;   // seen yourself, downloaded (not visited yet), you
    SeenMap& Seen() { return seenMaps[CurrentWorld()]; }
    struct MapLook { V3 eye{ 0, 0, 0 }; double range = 48; uint32_t seq = 0; int left = 0; };   // a map camera looking all around (a Map Station fired it)
    static constexpr uint32_t MAP_LOOK_DIRS = 65536;   // (its rays: enough that walls 48 blocks off are hit about every block)
    std::deque<MapLook> mapLooks; uint32_t sightSeq = 0, nearSeq = 0;
    XMMATRIX skyBase = XMMatrixIdentity(), waterBase = XMMatrixIdentity(); V3 skyCam{ 0, 0, 0 }, waterCam{ 0, 0, 0 }; int skyAge = 1000, waterAge = 1000;   // the rain's and the water's maps from above: kept a few frames, shifted to the camera
    MapPulse mapPulse; I3 mapChunkIn{ INT_MIN, 0, 0 };   // mapPulse: only its list of chunks already on the map (the radar pulse itself is off); mapChunkIn: the chunk Samus is in (entering one maps the chunks around it)   // the radar pulse in play: every few seconds a ring from Samus puts what it reaches on the map (map.h)   // sightSeq, nearSeq: where your own looking's rays carry on
    void UpdateMapLooks();
    double uiClock = 0;   // seconds since the start, also while paused (the map's fade-ins)
    double MapClock() const { return uiClock; }
    bool DoorRect(const WorldObject& o, V3& c, V3& across);
    void UpdateMapSight();
    WorldObject* StationInReach();
    void UseMapStation(const WorldObject& st);
    void OpenMap();
    void CloseMap() { if (!mapOpen) return; mapOpen = false; paused = false; Capture(true); GameSnd(&PlayerSounds::mapClose); }
    void BuildMapChunk(I3 cp, const SeenMap& m);
    void MapMarkQuad(std::vector<MapVert>& v, V3 c, V3 u, V3 w, double hu, double hw, uint32_t rgb, float kind);
    void MapMarkTri(std::vector<MapVert>& v, V3 a, V3 b, V3 c, uint32_t rgb);
    void UpdateMapGpu();
    // the doors you have seen (their colour, their size) and you: into the marks buffer; returns how many are doors (the rest is you)
    UINT UploadMapMarks(UINT& total, double youSize = 1.1);
    void RenderMap();
    void RenderMapScreen(ID3D11RenderTargetView* out);
    void MapScreen();
    // ---- the radar on the HUD (a Radar element): enemies around you as dots, straight ahead up
    std::set<int> radarIn; double radarSoundAt = -1;
    void DrawRadarElement(ImDrawList* dl, const HudElement& e, ImVec2 p0, ImVec2 p1, float a);
    // ---- the minimap on the HUD (a Minimap element): the same map, around you, see-through
    HudTarget miniView; ComPtr<ID3D11DepthStencilView> miniDSV; int miniDW = 0, miniDH = 0, miniWantW = 0, miniWantH = 0; bool miniUsed = false; HudElement miniEl;
    static void PremulBlend(const ImDrawList*, const ImDrawCmd*) { g_app->ctx->OMSetBlendState(g_app->bsPremul.Get(), nullptr, 0xFFFFFFFF); }
    void DrawMinimapElement(ImDrawList* dl, const HudElement& e, ImVec2 p0, ImVec2 p1, float a);
    void RenderMinimap();
    // ---- the Rooms window's 3D view: every room's walls, floors and ceilings in its colour (the map's look). Drag: turn, right-drag: move,
    // wheel: zoom, double-click: pick the room under the mouse
    SeenMap rvMap; std::unordered_map<I3, MapGpuChunk, I3Hash> rvGpu; uint32_t rvGen = UINT32_MAX; int rvSelBuilt = -2; std::deque<RoomReveal> rvJobs;
    HudTarget rvTarget; ComPtr<ID3D11DepthStencilView> rvDSV; int rvW = 0, rvH = 0; ImVec2 rvWant{ 0, 0 }; bool rvOn = true, rvShown = false;
    float rvYaw = 0.7f, rvPitch = 0.75f, rvDist = 90; V3 rvCenter{ 0, 0, 0 }; bool rvCentered = false;
    void RoomViewUpdate();
    void RoomViewCamera(V3& eye, V3& fwd) const;
    void RenderRoomView();
    void RoomViewCenterOn(uint32_t id);
    void RoomViewUI(float height);
    void MapInspector(WorldObject& o);

    // ---- the Weapons tab: the cannon in its own 3D view, its three points (drag them), what it shoots
    void RenderWeaponView();
    bool WeapPointEdit(const char* label, WeaponPoint& p, bool dir);
    bool LookCombo(const char* id, std::string& v);
    bool ClipCombo(const char* id, const std::string& model, std::string& v);
    void WeaponsTab();
    int weapMis = -1;   // the missile kind picked in the Weapons tab (-1: a beam is picked)
    bool MissilePanel(MissileType& m);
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
    SoundUse musicPending; float musicPendingFade = 0; bool musicWaiting = false;   // music asked for, still being read
    struct Voice { IXAudio2SourceVoice* v = nullptr; std::shared_ptr<WavData> keep; int tag = 0; std::shared_ptr<WavData> keep2; };   // keep2: a music loop's baked copy
    std::vector<Voice> voices; uint32_t soundSeed = 12345;
    PlayerSounds playerSounds; float stepDist = 0;
    void InitAudio();
    IXAudio2SubmixVoice* gameMix = nullptr; UINT32 mixRate = 48000; float muffleNow = 0;
    void UpdateMuffle(double dt, bool under);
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
    IXAudio2SourceVoice* PlaySound(SoundSet& set, float vol = 1, const V3* at = nullptr, int tag = 0);
    // sound groups (Options > Sound): each its own volume, times the master
    enum { SND_WORLD, SND_WEAPONS, SND_MOVEMENT, SND_ENEMIES, SND_MENUS, SND_MUSIC };
    int soundCat = SND_WORLD;
    float CatVolume(int cat) const;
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
    // ---- surfaces: what the block under Samus is made of changes her steps (Surfaces tab)
    SurfaceSet surfaces = defaultSurfaces(); int surfEd = 0;
    void SaveSurfaces() { if (!projectDir.empty()) saveSurfaces(projectDir + "/surfaces.txt", surfaces); }
    Surface* SurfaceUnder();
    IXAudio2SourceVoice* surfRollVoice = nullptr; SoundUse surfRollUse; std::string surfRollOf; static constexpr int TAG_SURFROLL = 36;
    void StopSurfRoll() { if (surfRollVoice) StopSounds(TAG_SURFROLL); surfRollVoice = nullptr; surfRollOf.clear(); }
    void SoundsTab();
    // the game's own sounds (Player editor > Sounds): visors, scanning, the menus, pickups, alerts
    void GameSnd(SoundSet PlayerSounds::* which, int cat = SND_MENUS, float vol = 1) { if (playMode) PlaySoundIn(cat, playerSounds.*which, vol); }
    IXAudio2SourceVoice* scanVoice = nullptr; SoundUse scanUse; float lowHealthT = 0;
    static constexpr int TAG_SCAN = 31;
    void StopScanLoop() { if (scanVoice) StopSounds(TAG_SCAN); scanVoice = nullptr; }
    IXAudio2SourceVoice* lowVoice = nullptr; SoundUse lowUse; float lowLastHealth = 0; static constexpr int TAG_LOWALARM = 33;
    void StopLowAlarm() { if (lowVoice) StopSounds(TAG_LOWALARM); lowVoice = nullptr; }
    IXAudio2SourceVoice* visorVoice = nullptr; SoundUse visorUse; int visorLoopOf = -1; float visorLoopVol = 0;
    static constexpr int TAG_VISORLOOP = 32;
    void StopVisorLoop() { if (visorVoice) StopSounds(TAG_VISORLOOP); visorVoice = nullptr; visorLoopOf = -1; visorLoopVol = 0; }
    void UpdateVisorLoop(double dt);
    void UpdateGameSounds(double dt);
    // ---- the Surfaces tab: what blocks are made of, and how Samus sounds on each
    void SurfacesTab();
    // Play mode: steps, jumping, landing
    bool scrollToRoll = false;
    IXAudio2SourceVoice* rollVoice = nullptr; SoundUse rollUse; float rollVol = 0; int rollTests = 0;   // the morph ball's rolling loop
    void StopRoll() { if (rollVoice) StopSounds(TAG_ROLL); rollVoice = nullptr; rollVol = 0; }
    void UpdateRoll(double dt, bool replaced = false);
    void UpdatePlayerSounds(double dt, bool landed, float fallSpeed, bool jumped);

    // ---- free aim (Wii style)
    FreeAim freeAim; float aimYaw = 0, aimPitch = 0;   // aimYaw / aimPitch: how far the cannon has turned toward the cursor (degrees)

    // ---- lock-on (right mouse, like Prime's L): the view stays on the target, strafing circles it, shots go to it
    uint32_t lockId = 0, lockHint = 0;   // locked onto (an object id: an enemy, or in the Scan Visor what is being scanned); what a press would pick
    float lockLost = 0, lockAge = 0; bool lockBtnPrev = false, lockToggled = false, lockHeld = false, holdLock = false, lockJumpPrev = false;   // holdLock: screenshots hold the button
    bool demoDrive = false; Controls demoCtl;   // screenshots: walk with these keys
    bool LockPoint(uint32_t id, V3& c, double* radius = nullptr) const;
    uint32_t PickLock();
    bool UpdateLockOn(double dt);
    void DrawLockMarkers(ImDrawList* dl);
    bool FreeAiming() const { return playMode && !weapons.empty() && weapons.aimMode == 1; }
    V3 AimDir();
    void UpdateAimCannon(double dt);

    // ---- timelines: what a beam does over time (its animation's speed, its sounds, when the shot leaves)
    struct ActiveTl { TimelinePlay play; int beam = 0, kind = 0; double until = 0; };
    std::vector<ActiveTl> activeTl;
    static constexpr int TAG_CHARGE = 7;
    static constexpr int TAG_ROLL = 8;
    static constexpr int TAG_CHARGED = 9;
    static constexpr int TAG_MUSIC = 12;
    // ---- music (screens: the main menu...): one plays, the one before fades out
    IXAudio2SourceVoice* musicV = nullptr; SoundUse musicUse; float musicLevel = 0, musicFadeS = 1;
    struct MusicOut { IXAudio2SourceVoice* v; float level, fade, vol; }; std::vector<MusicOut> musicOut;
    void StopVoice(IXAudio2SourceVoice* v);
    void PlayMusic(const SoundUse& m, float fade);
    void StopMusic(float fade);
    void UpdateMusic(double dt);
    // ---- interface sounds: 0 picking something, 1 using it, 2 going back (a screen's own, else the game's)
    double uiSoundAt[5] = { -1, -1, -1, -1, -1 };   // (when each kind last played: not twice at once)
    void PlayUi(int k);
    float AnimLen(const Beam& b, int kind);
    float TimelineLen(const Beam& b, int kind);
    void StartTimeline(int beam, int kind);
    void UpdateTimelines(double dt, bool shoot);
    void StopChargeTimeline();
    // full charge: the charging sounds stop, a "done" sound plays once and a loop hums (and the cannon's "charged" animation loops) until you let go
    bool chargedOn = false, forceMissile = false;   // forceMissile: screenshots press the missile button
    void StartCharged(const Beam& b);
    void StopCharged() { if (!chargedOn) return; StopSounds(TAG_CHARGED); if (cannonLoop) { cannonClip = -1; cannonLoop = false; } chargedOn = false; }

    // ---- the timeline editor (Weapons tab): drag the animation's end (its speed), the shot marker and the sounds
    int tlKind = 0, tlSel = -1, tlDrag = 0; float tlZoom = 220; float tlDragFrom[3] = {}; ImVec2 tlDragMouse;
    void TimelineEditor(Beam& b, ImVec2 size, bool& ch);
    // ================================================================== the morph ball, bombs, breakable blocks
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
    Breakables breakables; std::string breakTool;            // breakTool: what the "Breakable blocks" tool marks with ("" any shot)
    struct Broken { int x, y, z; BlockId was; }; std::vector<Broken> broken;   // Play mode: blocks broken (they come back when Play ends)
    struct Bomb { V3 pos; float fuse; ParticleEmitter fx; bool power = false; }; std::vector<Bomb> bombsOut;
    struct Flash { V3 pos; float t; V3 col; double range; }; std::vector<Flash> flashes;
    V3 ballAx{ 1, 0, 0 }, ballAy{ 0, 1, 0 }, ballAz{ 0, 0, 1 }; V3 ballCamEye{ 0, 0, 0 }; bool ballCamSet = false;
    bool HasMorphBall() const { int m = game.player.morphBall; return m == 1 || (m == 2 && inv.keys.count("Morph Ball")); }
    bool HasBombs() const { int m = game.player.bombs; return HasMorphBall() && (m == 1 || (m == 2 && inv.keys.count("Bombs"))); }
    void BoostBallFx(double dt);
    bool diveOn = false; double diveT = 0; float diveAimX = -1, diveAimY = -1;   // (the dive's aim: the planet's impact point on the screen, -1: the screen's own spot)
    bool ImpactOnScreen(const mc::Screen& sc, double t, float aspect, float& x, float& y);   // where a space background's planet shows its impact point (false: none, or round the back)   // (press start on a title with a dive: diving into the planet, this far in - seconds)
    bool bbWasCharging = false; float bbChargeFx = 0; std::unordered_set<uint32_t> bbHitIds;   // (the Boost Ball: charging last frame; the next charge sparkle; what this boost has hit)
    V3 BallCentre() const { return { player.feet.x, player.feet.y + player.height * 0.5, player.feet.z }; }
    // the nearest spot (a little sideways, or up onto a step) where a body this size fits - never through a wall
    bool FreeSpotNear(V3 feet, double halfW, double height, V3& out);
    float morphFlash = -10;   // when you last morphed (the HUD's glow)
    void MorphFx(bool in);
    float MorphHudGlow() const;
    // ---- water: splashes (shots, jumping in), rings on the surface, muffled sounds under it
    struct SplashRt { V3 pos; float t; }; std::vector<SplashRt> splashes; bool feetWet = false, headWet = false;
    IXAudio2SourceVoice* underVoice = nullptr; SoundUse underUse; static constexpr int TAG_UNDERWATER = 37;
    void WaterSplash(V3 at, float strength, bool shot);
    void UpdateWater(double dt);
    // ---- the Grapple Beam (out of the arm cannon, like the 2D games): hold its key. It latches onto grapple points (swing: a pendulum, jump
    // lets go flying on; pull: it pulls you there), onto enemies (light ones are pulled to you and stunned, heavy ones pull you to them), and
    // onto blocks marked breakable by "Grapple" (they are torn out)
    struct GrappleRt {
        int state = 0;          // 0 off, 1 flying out, 2 latched, 3 coming back
        int what = 0;           // latched: 1 swing point, 2 pull point, 3 an enemy pulled to you, 4 an enemy pulling you, 5 a block torn out
        V3 dir{ 0, 0, 1 }, tip{ 0, 0, 0 }, anchor{ 0, 0, 0 }; double out = 0, len = 0, rope = 0, t = 0;
        uint32_t obj = 0; int bx = 0, by = 0, bz = 0; bool has = false;   // has: flying at a target it found (else straight)
    } grap;
    std::unordered_map<uint32_t, float> grapStun;   // enemies held / stunned by it (seconds left)
    bool grapPrev = false, grapJumpPrev = false; IXAudio2SourceVoice* grapVoice = nullptr; SoundUse grapUse;
    static constexpr int TAG_GRAPPLE = 39;
    static constexpr double GRAP_SPEED = 70, GRAP_RANGE = 22, GRAP_CONE = 0.9877;   // blocks a second out, how far, the auto-aim cone (about 9 degrees)
    V3 GrappleFrom();
    V3 GrappleTargetPos(const GrappleRt& g);
    bool GrappleFind(GrappleRt& g);
    uint32_t grapHintObj = 0; V3 grapHintAt{ 0, 0, 0 }; double grapHintAge = 0;
    void DrawGrappleMarker(ImDrawList* dl);
    void GrappleLetGo(bool fling);
    void UpdateGrapple(double dt, const Controls& c);
    void ToggleBall();
    void BreakBlock(int x, int y, int z);
    void RestoreBroken() { for (auto it = broken.rbegin(); it != broken.rend(); ++it) world->set(it->x, it->y, it->z, it->was); broken.clear(); }
    bool TryBreak(int x, int y, int z, const std::string& weapon, bool missile, bool charged);
    void DropBomb();
    void DropPowerBomb();
    void BombEnemies(V3 at, double reach, float dmg, const char* what);
    void Explode(V3 at, bool power);
    void UpdateBall(double dt);
    V3 ballHeading{ 0, 0, 1 }; ParticleEmitter ballTrailFx{ ParticleSettings{}, 77 };
    struct RibbonPt { V3 pos; double age; }; std::vector<RibbonPt> ballRibbon;   // the ribbon trail: where the trail point was, newest last
    // one step of rolling: turn around the axis across the way it goes; then the axle is pulled onto that axis (balancing)
    static void RollBall(V3& ax, V3& ay, V3& az, V3 heading, double speed, double dt, const PlayerRules& r);
    static V3 BallTrailPoint(const PlayerRules& r, V3 centre, V3 heading);
    static ParticleSettings BallTrailLook(const PlayerRules& r, double speed);
    // which way a ribbon's width goes at a point: d the way it runs, view from the camera; 0 facing the camera, 1 upright, 2 flat
    static V3 RibbonSide(int facing, V3 d, V3 view, V3 prev);
    // the ball model's point it turns around: its middle, moved by the pivot (in ball sizes)
    V3 BallPivotIn(const ModelFrame& m) const;
    // the third-person camera behind the ball (it does not go through walls)
    void BallCamera(V3& eye, V3& fwd);
    // ZS-Engine: the third-person hero. The mouse turns the camera (player.yaw / pitch, as before); walking goes where the camera looks, and the
    // hero turns to face the way he walks (heroYaw). The camera sits behind and above his head and comes in when a wall is in the way.
    double heroYaw = 0; bool heroYawSet = false; V3 heroCamEye{ 0, 0, 0 }; bool heroCamSet = false; float heroCamDist = 3.6f;
    void HeroCamera(V3& eye, V3& fwd);
    // the hero's own moves, played by his body model (heroanim.h): a jump that pushes off when the clip does, crouching, rolling
    HeroClips heroClips; HeroState heroSt; bool heroAnimOn = false;   // heroAnimOn: his body model plays this frame (else the plain jump)
    bool heroJumpPrev = false, heroDodgePrev = false, heroCrouch = false, heroLocked = false;
    V3 heroRollDir{ 0, 0, 1 }, heroRollVel{ 0, 0, 0 }; bool heroRollOn = false;
    void HeroControls(Controls& c, bool lockedOn);
    void DrawBall(int pass, V3 cam);
    // ---- the Morph Ball 3D editor: the ball rolls on the spot (the floor runs past), with handles for its axle, its turning point and the trail
    HudTarget ballEdView; ComPtr<ID3D11DepthStencilView> ballEdDSV; int beDW = 0, beDH = 0; int beWantW = 0, beWantH = 0; bool beShown = false;
    float beYaw = 2.3f, bePitch = 0.32f, beZoom = 1; float beSpeedK = 0.6f; bool bePause = false; double beScroll = 0;
    V3 beAx{ 1, 0, 0 }, beAy{ 0, 1, 0 }, beAz{ 0, 0, 1 }; int beDrag = 0;   // 1 axle, 2 turning point, 3 trail point, 4 orbit
    struct BeDot { V3 pos; float age, life, seed; }; std::vector<BeDot> beTrail; float beAcc = 0; std::vector<RibbonPt> beRibbon;
    V3 BeCentre() const { return V3{ 0, std::max(0.05f, game.player.ballSize * 0.5f), 0 }; }
    void BeCamera(int w, int h, V3& eye, XMMATRIX& vp, V3& right, V3& up, V3& fwd) const;
    bool BallEditorUI(PlayerRules& r);
    void RenderBallEditor();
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
    static char NameKind(If c) { return c == If::HasKey || c == If::NoKey ? 'k' : c == If::CountAtLeast ? 'c' : 'f'; }
    static char NameKind(Do d);
    static const char* NameHint(char k) { return k == 'k' ? "Red key" : k == 'c' ? "Gem" : k == 'p' ? "Gem (empty: anything)" : k == 'h' ? "Energy" : "door-done"; }
    template <class E> bool KindCombo(const char* id, E& k) {
        int v = (int)k; bool ch = false;
        if (ImGui::BeginCombo(id, needOf(k).label)) {
            for (int i = 0; i < (int)E::COUNT; i++) if (ImGui::Selectable(needOf((E)i).label, v == i)) { k = (E)i; ch = true; }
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
    std::string placingPrefab; int placingEnemy = 0;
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
    int EnemyUsesAll(int id);
    // ---- prefabs
    bool MakePrefab(const std::vector<WorldObject>& objs, const std::string& folder, std::string want = "");
    void StartPlacingPrefab(const std::string& n);
    void StartPlacingEnemy(int type);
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
    // ================================================================== cutscenes (was cutscenes_app.inl)
    // ================================================================== cutscenes (src/game/cutscene.h): playing them, their actors, the editor
    // (included inside struct App)
    std::vector<Cutscene> cutscenes; bool cutsDirty = false;
    struct CutRun {
        bool on = false; Cutscene c; double t = 0, prevT = -1;
        bool ending = false; double endT = 0; CamPose endFrom;            // after the end: the view glides back to the player's
        double skipHeld = 0; float lookYaw = 0, lookPitch = 0;              // holding skip; looking around (Visor)
        std::map<int, size_t> typed;                                        // readouts: letters typed so far (a sound each)
    } cutRun;
    std::vector<ParticleEmitter> cutFx;                                    // the cutscene's effects (one emitter each), following their actors
    std::vector<IXAudio2SourceVoice*> cutVoices;                           // sounds the cutscene started (stopped when it is skipped)
    bool cutSpaceWas = false, cutEdSounding = false; std::string cutMovedWas;                                             // (the last frame was out in space)
    std::string cutQueued, cutAfterLoad; bool cutBootAfter = false, cutHoldKeys = false;   // a cutscene asked for (after this one / once loaded); the HUD boots up after it; skip keys still held
    struct CutActorRt { ModelGpu gpu; PoseBlender blend; bool posed = false; ActorPose pose; std::string model; };
    std::vector<CutActorRt> cutRt;   // per actor of the cutscene the world shows

    // ---- which cutscene the world shows now: the one playing, else the editor's (its window open)
    bool CutEdValid() const { return cutEd >= 0 && cutEd < (int)cutscenes.size(); }
    const Cutscene* CutShowing(float& t) const;
    bool CutBlocksInput() const { return cutRun.on || cutHoldKeys; }
    bool CutHidesHud() const { return cutRun.on && cutRun.c.view == CutView::Camera; }
    CamPose PlayerPose() const;
    CamPose CutPoseRaw() const;
    bool CutLooking() const { return !playMode && cutLook && cutsEdOpen && CutEdValid() && !cutscenes[cutEd].cam.empty(); }
    bool CutCamera(CamPose& out) const;
    const CutSpace* CutSpaceNow() const { float t; const Cutscene* c = CutShowing(t); return c ? spaceAt(*c, t) : nullptr; }   // out in space now (the world hidden)
    void StopCutVoices() { for (IXAudio2SourceVoice* v : cutVoices) StopVoice(v); cutVoices.clear(); }
    I3 CutStreamCenter() const;

    // ---- playing
    bool PlayCutscene(const std::string& name);
    bool PlayCutsceneData(const Cutscene& from);
    void CutAction(const EventDo& d);
    void EndCutscene();
    void SkipCutscene();
    void UpdateCutscene(double dt);

    // ---- actors: posed every frame (the clip playing, blended when it changes)
    std::string CutActorModel(const CutActor& a) const;
    void UpdateCutActors(double dt);
    // the effects: each an emitter following its actor (from a spot on it), making particles during its time
    void UpdateCutEffects(const Cutscene& c, float t, double dt);
    // a world object a cutscene moves: where it is now (false: draw it as it is)
    const CutActorRt* CutObjectActor(const WorldObject& o, WorldObject& at, bool& hidden) const;
    bool CutControls(const WorldObject& o) const { WorldObject at; bool h; return CutObjectActor(o, at, h) != nullptr; }
    void DrawCutModels(int pass);

    // ---- over the picture: black bars, texts, fades, "hold to skip". True: nothing else of the HUD (a film camera)
    bool CutOverlay(ImDrawList* dl, float x0, float y0, float W, float H);

    // ================================================================== the Cutscenes editor
    bool cutsEdOpen = false, focusCutsEd = false, cutLook = false, cutPlaying = false, cutAudible = true;
    int cutEd = 0; double cutT = 0, cutPrevT = -1;
    int cutSelKind = 0, cutSelRow = 0, cutSelIdx = -1;   // 1 camera key, 2 actor key, 3 actor clip, 4 text, 5 sound, 6 fade, 7 action, 8 an actor (row: which actor)
    float cutPps = 40, cutScroll = 0, cutRowScroll = 0; int cutDrag = 0; float cutGrabT = 0, cutOrigT = 0, cutOrigLen = 0;
    void CutSelect(int kind, int row, int idx) { cutSelKind = kind; cutSelRow = row; cutSelIdx = idx; }
    void SaveCutscenes();
    void LoadCutscenesFile();
    CamKey CamKeyFromView(float t) const;
    bool PointedSpot(V3& at) const;
    std::vector<std::string> CutsceneNames() const { std::vector<std::string> v; for (const Cutscene& c : cutscenes) v.push_back(c.name); return v; }
    void CutsceneSettings(Cutscene& c, bool& ch);
    void CutscenesEditor();
    void CutTransport(Cutscene& c, bool& ch);
    // the rows of the timeline: the camera, each actor (its keys, its clips), texts, sounds, fades, actions
    struct CutRow { int kind; int actor; const char* label; };
    std::vector<CutRow> CutRows(const Cutscene& c) const;
    void CutTimeline(Cutscene& c, bool& ch, float height);
    // the picked thing's settings
    void CutPicked(Cutscene& c, bool& ch);
    // the editor's guides in the viewport: the camera's path (and each actor's), the keys, the camera at the playhead
    void CutGuides(ImDrawList* dl);
    void UpdateCutEditor(double dt);
    // ================================================================== ship (was ship_app.inl)
    // ================================================================== the gunship: landing sites, boarding, the ship's menu, travel
    // (included inside struct App)
    // A landing site is a world object (the gunship) with "This is a landing site" ticked (ShipSettings). Interact with it: you step
    // onto its lift (a short shot from outside), the ship's menu opens: Save, Travel, Leave. Leave: you are where you stood before.
    // Travel: the sites of every world that are unlocked; the ship lifts you in, takes off, hops to the edge of space and lands there.
    // The take-off and landing are made here (ready-made, fitted to each pad), unless the site names cutscenes of its own.
    std::set<std::string> sitesOpen, sitesClosed, sitesVisited;   // (saved with the game)
    struct SiteRef { std::string world, object, name; AreaKind area = AreaKind::Plain; float mapX = 0.5f, mapY = 0.5f; bool open = true, here = false; };
    enum class ShipStep { None, Boarding, Menu, Leaving, Departing, Arriving };
    struct ShipRun { ShipStep step = ShipStep::None; uint32_t id = 0; bool map = false; std::vector<SiteRef> sites; SiteRef dest; std::string arriveAt; bool arriveShort = false; } shipRun;
    bool shipMenu = false;

    static std::string SiteName(const WorldObject& o, const std::string& world) { return o.ship.siteName.empty() ? world : o.ship.siteName; }
    bool SiteIsOpen(const std::string& name, bool byDefault) const { if (sitesClosed.count(name)) return false; return byDefault || sitesOpen.count(name); }
    std::vector<SiteRef> AllSites();
    V3 ShipSpot(const WorldObject& o, V3 local) const { return shipSpot(o, local); }
    const MeshModel* ShipModel(const WorldObject& o) const { auto it = meshModels.find(o.model); return it == meshModels.end() ? nullptr : &it->second; }
    SolidAt CamSolid() const;
    WorldObject* ShipInReach();

    // ---- the steps
    void BoardShip(WorldObject& o);
    void OpenShipMenu() { shipRun.step = ShipStep::Menu; shipRun.map = false; shipMenu = true; paused = true; menuSel = -2; Capture(false); }
    void CloseShipMenu() { shipMenu = false; paused = false; Capture(true); }
    void LeaveShip();
    void DepartTo(const SiteRef& d);
    void ArriveNow();
    void UpdateShip();

    // ---- the editor: a model that is the gunship at a landing site
    void ShipInspector(WorldObject& o);
    // ---- the ship's menu (a pane like the Save Station's question)
    MenuPane ShipMenuPane();
    bool ShipMenuDo(const std::string& tg);
    // ================================================================== crosshair (was crosshair_app.inl)
    // ================================================================== crosshairs (src/game/crosshair.h): drawing them in play, their editor
    // (included inside struct App)
    CrosshairSet xh; XhRun xhMain, xhLock, xhHint, xhPrev; uint32_t xhLockWas = 0, xhHintWas = 0;
    bool xhEdOpen = false; int xhSel = 0, xhLayerSel = 0, xhPrevState = 0; float xhPrevCharge = 0, xhPrevKick = 0; bool xhPrevCharging = false;
    void LoadCrosshairs() { xh = defaultCrosshairs(); loadCrosshairs(projectDir + "/crosshairs.txt", xh); xhMain = xhLock = xhHint = xhPrev = XhRun{}; }
    void SaveCrosshairs() { saveCrosshairs(projectDir + "/crosshairs.txt", xh); }

    // ---- one layer, its look now, round c
    void DrawXhLayer(ImDrawList* dl, const XhLayer& L, const XhNow& n, float turnDeg, ImVec2 c, float ui);
    void DrawXh(ImDrawList* dl, const Crosshair& c, const XhRun& run, ImVec2 at, float ui);
    float XhUi(float screenH) const { return std::max(0.5f, screenH / 1080.f) * settings.uiScale; }

    // ---- play: the crosshair of the visor in use, in its state now
    bool DrawPlayCrosshair(ImDrawList* dl, ImVec2 m, float screenH);
    // ---- the lock-on reticle on the target (true: drawn - else the built-in one)
    bool DrawLockReticle(ImDrawList* dl, ImVec2 p, float screenH, bool hint);

    // ---- the editor
    void CrosshairEditor();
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
    void Popups();

    // ================================================================== screenshot mode (--screenshots <folder>)
    std::string shotDir; bool quickLook = false;
    void SaveShot(const std::string& path, std::vector<uint8_t>* keep = nullptr);
    void RunScreenshots();
    int RunQuickLook();   // --quicklook <folder>: a few small pictures of the demo place, checked (colour, light, broken pixels, the styles) - 0: all fine

    // ================================================================== frame
    float dynScale = 1.f; double dynT = 0;
    int mirrorCullAxis = -1; float mirrorCullSign = 0, mirrorCullW = 0;   // drawing the mirror view: chunks wholly behind the mirror's plane are left out (they'd only be clipped away)
    bool BehindMirror(float ox, float oy, float oz, float size) const { if (mirrorCullAxis < 0) return false; float o = mirrorCullAxis == 0 ? ox : mirrorCullAxis == 1 ? oy : oz;
        return (mirrorCullSign > 0 ? o + size + 1 : -(o - 1)) + mirrorCullW <= 0; }   // (a block of room: smooth ground's corners move a little)
    float drawMaxDist = 0; bool mirrorFar = false; int lshFacesDrawn = 0, lshFacesShown = 0;   // (drawing chunks: only this near, 0 all)
    ComPtr<ID3D11Texture2D> cascStatic; ComPtr<ID3D11DepthStencilView> cascStaticDSV[4]; bool cascStaticOk[4] = { false, false, false, false };   // every map's blocks and still things, kept (slice c for map c)
    std::vector<I3> cascAdd[4]; bool cascEdit[4] = { false, false, false, false }; uint64_t cascFullAt[4] = { 0, 0, 0, 0 }; uint64_t cascHidSig = 0;   // per map: chunks to draw on top of the kept part at its next beat; blocks changed in it (taken away?) - all again soon; when it was last drawn whole
    std::vector<I3> meshesAdded, meshesEdited;   // this frame's new chunk meshes: only added to (a new chunk, or new light / a neighbour came) - or its blocks changed
    const char* sunBlocksMark = "shadows: sun - blocks, near map"; uint64_t triView = 0, triSun = 0, triViewShown = 0, triSunShown = 0;   // triangles drawn a frame: the camera's view (depth + lit passes), the sun's maps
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
                   std::map<std::string, std::pair<int, double>> slow; } bench;   // slow: single things that took long (a hitch's name): how often, the longest
    void SlowNote(const std::string& what, double ms) { if (ms < 8 || !bench.on) return; auto& s = bench.slow[what]; s.first++; s.second = std::max(s.second, ms); }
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
    void FrameCap();
    // ---- frame times: the last few seconds as a graph, and the slow frames (spikes) with what took the time
    static constexpr int FRAMEHIST = 240; float frameHist[FRAMEHIST] = {}; int frameHistAt = 0, frameHistN = 0;
    struct Spike { double at = 0, ms = 0; std::vector<std::pair<double, std::string>> top; };
    std::deque<Spike> spikes;
    struct GpuWorst { double at = -99, ms = 0; std::vector<std::pair<double, std::string>> top; } gpuWorst;
    void NoteFrame();
    float DrawFrameGraph(ImDrawList* dl, ImVec2 topRight);
};
