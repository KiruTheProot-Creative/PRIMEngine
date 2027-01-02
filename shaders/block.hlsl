// block.hlsl : world blocks (camera-relative positions), shadows, sky and the final picture.
// Milestone 4 look (towards "Complementary"): linear-light HDR, sunlight with soft shadows, sky light + corner
// shading, an atmospheric sky with a sun disc and glow, fog that takes the sky's colour, filmic tonemapping.

// The frame's numbers in three blocks, sorted by how often they change (src/core/framesplit.h says why; the same order there)
tbuffer Frame : register(t121)   // the camera, the drawing pass
{
    row_major float4x4 gViewProj;                   // camera at the origin (positions are relative to the camera)
    row_major float4x4 gShadowVP;                   // camera-relative position -> shadow map
    float4 gCamF;                                   // camera basis (sky)
    float4 gCamR;                                   // camera basis (sky)
    float4 gCamU;                                   // camera basis (sky)
    float4 gCamPos;                                 // camera position (x and z wrapped every 14400 blocks, so the numbers stay small)
    float4 gClipPlane;                              // geometry with dot(rel, xyz) + w < 0 is cut away (only while drawing a mirror's view)
    float4 gMirror;                                 // the mirror drawn this frame: plane (xyz normal, w); gRefl.w = 1 when there is one
    row_major float4x4 gSkyVP;                      // camera-relative position -> "what is above" map (seen from straight above)
    row_major float4x4 gOccVP;                      // camera-relative position -> the "roofs" map (opaque things seen from straight above)
    row_major float4x4 gWaterVP;                    // camera-relative position -> the water map (the water's surfaces seen from straight above)
    row_major float4x4 gHistVP;                     // the frame before: camera-relative (then) -> its screen (bounce light's memory)
    float4 gHistCam;                                // xyz how far the camera moved since (now - then); w 1 = the memory is usable
    float4 gSkyVolO;                                // the sky light around you (96 x 64 x 96 blocks): xyz its corner relative to the camera, w 1 = ready
    float4 gVoxO;                                   // the blocks around you for reflection rays (256 x 96 x 256): xyz its corner relative to the camera, w most steps
    float4 gVoxM;                                   // xyz where that corner sits in the (wrapping) 3D texture, w 1 = ready
    float4 gPlanar;                                 // x 1: the mirror view is a shiny floor / water (every shiny pixel on that plane uses it), 0: only mirror blocks; y objects for reflection rays; z how much of its picture the mirror view filled (1, or 0.5 in the rain)
    float4 gProbeO;                                 // light probes: xyz the grid's corner (camera-relative), w blocks between two probes
    float4 gProbeB;                                 // xyz the grid's corner in probe steps (world)
    float4 gProbeM;                                 // xyz where that corner sits in the (wrapping) atlas, w this frame's turn
    float4 gAA;                                     // anti-aliasing: x how far along an edge it looks (pixels), y how strong; z a frame number (0..63: noise that changes each frame)
    float4 gLookFog;                                // the look's air: x fog thickness, y height (world Y) it thins above, z over how many blocks (0: everywhere), w lights in the air
};
tbuffer FrameRare : register(t122)   // settings, the look of a place
{
    float4 gProj;                                   // x tan(fov/2), y aspect
    float4 gDepth;                                  // x near, y far plane, z/w picture size in pixels
    float4 gRefl;                                   // reflections: x on (1) / off (0), y ray steps, z how far rays go (blocks)
    float4 gAOSet;                                  // ambient occlusion: x on (1) / off (0), y radius (blocks), z strength, w samples
    float4 gShadow2;                                // shadow edges: x 0 sharp / 1 smooth / 2 soft like sunlight, y softness
    float4 gSurf;                                   // x generated normals (0 off), y coated textures (0 off), z texture materials on (1)
    float4 gGI;                                     // bounce light: x strength (0: off), y how far it reaches (blocks)
    float4 gProbeP;                                 // x 1 on, y rays per side, z frames for a full round, w how far a ray looks (blocks)
    float4 gWater;                                  // x caustics (0 off, 1 low, 2 high), y reflected caustics, z the water map is ready, w light shafts under water
    float4 gEnv;                                    // x air (1) / vacuum (0), y heat shimmer, z -, w haze (dust everywhere)
    float4 gEnvPart;                                // things floating in the air: x kind (2 dust, 3 embers/spores, 4 ice sparkles), y amount
    float4 gEnvPartColor;                           // rgb
    float4 gLookFogCol;                             // rgb its colour (linear), w how much it glows by itself
};
tbuffer FrameWorld : register(t120)   // sun, sky, weather, clocks: a buffer, not constants
{
    float4 gSunDir;                                 // xyz: towards the sun (or the moon at night), w: shadows on (1) / off (0)
    float4 gSunColor;                               // rgb: direct light
    float4 gAmbient;                                // rgb: light from the sky
    float4 gFogRange;                               // x start, y end (blocks), z exposure, w how much thinner the haze is (an enemy stands in it)
    float4 gSkyTop;                                 // rgb
    float4 gSkyHorizon;                             // rgb
    float4 gSunGlow;                                // rgb: colour of the glow around the sun, w: sun disc brightness
    float4 gShadowInfo;                             // x 1/size, y range (blocks), z normal offset, w filter radius (texels)
    float4 gVolume;                                 // x cloud cover (0 = no clouds), y ground fog density, z time (s), w cloud shadows on
    float4 gExtra;                                  // x night (0..1, stars), y bloom amount, z wind (sway), w lamp brightness
    float4 gWeather;                                // x rain, y snow, z storm clouds (dark), w wet surfaces
    float4 gWeather2;                               // x snow cover, y lightning flash, z wind, w "what is above" map ready (1)
    row_major float4x4 gCascVP[4];                  // the four sun shadow maps (cascades): camera-relative position -> that map, nearest first
    float4 gCascR;                                  // how far each reaches (blocks)
    float4 gCascTexel;                              // one shadow pixel in blocks, per cascade
    float4 gPrecip;                                 // falling things: x their own clock (s, steady), yz how far the wind has carried them so far (blocks), w -
    float4 gOcc;                                    // x true darkness on (sky light only where the sky is), y how open the sky is around the camera (0..1), z the light shafts' strength (god rays)
    float4 gSplash[8];                              // splashes on water: xyz where (relative to the camera), w how long ago (s; < 0: none)
    float4 gMinLight;                               // rgb: the least light in closed spaces (true darkness); w: the reflection rays' resolution (1 full .. 0.25)
    float4 gWater2;                                 // x shore foam and soft edges, y drops on the visor (0..1: how wet), z caustics brightness, w rain drops on the visor
    float4 gRainX;                                  // xyz the camera's speed (blocks/s: rain slants toward you when you run), w gusts (multiplies the wind)
    float4 gWet2;                                   // x puddles (0..1: how far they have spread), y drips off edges (0..1), zw -
    float4 gVisFx;                                  // the visor: x fogged up (steam), y frost, z a splat (0..1), w static (electric)
    float4 gVisFx2;                                 // x how far up you look (-1..1), y how fast the view turns sideways (signed), z the face in the glass (0..1), w the splat's clock (s)
    float4 gVisSplat;                               // rgb the splat's colour (linear), w its seed (+ 1000: it glows)
    float4 gHill;                                   // fog in the hills: x how thick (a block), y from, z to which height (world Y), w how much of it is closed (0..1)
    float4 gHill2;                                  // x 1 / the size of its pattern, yz how far it has crept (in patterns), w a low layer (fog on the ground): billows in one pattern (0: a tall band)
    float4 gBlocks;                                 // x connected textures on, y grass blades: how far from you (blocks, 0 off), z the fading clock (s, see fadeOf), w glow animations' clock (s)
};
// pixelated shadows (gAA.w: 16 or 32 a block): the spot a shadow is looked up at snapped to a grid on the surface, like the textures' pixels
float3 pixSnap(float3 rel, float3 n)
{
    if (gAA.w < 0.5) return rel;
    float N = gAA.w; float3 w = gCamPos.xyz + rel;
    float3 s = (floor((w - n * (0.25 / N)) * N) + 0.5) / N;   // the pixel it is on (from just inside the surface)
    s += n * dot(w - s, n);                                    // back on the surface's plane: snapped only along it
    return s - gCamPos.xyz;
}
float3 probeLight(float3 rel, float3 n, bool leakCheck, out float wsum);   // (light probes: further down, next to the blocks' copy they trace through)
// the world's lighting style (gWet2.z): 0 CLASSIC, 1 UE (physically based), 2 PRIME (GameCube: soft painted light), 3 HUNTERS (DS: stepped)
int lightStyle() { return (int)round(gWet2.z); }
float lookFogAt(float y) { return gLookFog.x * (gLookFog.z > 0.01 ? exp(-max(y - gLookFog.y, 0) / gLookFog.z) : 1); }
tbuffer ChunkCB : register(t123)
{
    float4 gOffset;                 // where the mesh's (0,0,0) is, relative to the camera (a chunk's origin)
    float4 gAxisX, gAxisY, gAxisZ;  // the mesh's axes: objects are turned and sized; 1,0,0 / 0,1,0 / 0,0,1 for the world's chunks
};
// lights placed in the world (lamps, strips, glowing emitters, shots ...): hundreds of them, sorted into "clusters" -
// little boxes of the view (a grid across the screen, sliced by distance) - so each pixel only looks at the lights near it
struct LightData
{
    float4 pos;   // xyz relative to the camera, w reach (blocks)
    float4 col;   // rgb colour x brightness, w kind: 0 point, 1 spot, 2 strip; +8: only for objects (blocks have that light already)
    float4 dir;   // spotlights: xyz where it points, w cos(cone)
    float4 ext;   // strips: xyz half the tube (from its middle to one end), w its shadow slot (-1: none)
};
struct ShadowVP { float4 r0, r1, r2, r3; };
SamplerComparisonState gShadowSamp : register(s1);
StructuredBuffer<LightData> gLightBuf : register(t19);
StructuredBuffer<uint2> gClusters : register(t20);      // per cluster: where its list starts, how many
StructuredBuffer<uint> gClusterIdx : register(t21);     // the lists (light numbers)
Texture2DArray<float> gLightShadow : register(t22);     // shadows of a few lights: 6 slices each (a cube; spotlights use the first)
StructuredBuffer<ShadowVP> gLightShadowVP : register(t23);
tbuffer ClusterCB : register(t124)
{
    float4 gCl0;   // x 1 = use the clusters, 0 = just go through a list; y, z grid across / down; w distance slices
    float4 gCl1;   // x list start, y list length; z nearest slice (blocks), w log(farthest / nearest)
};
uint clusterOf(float3 rel)
{
    float z = dot(rel, gCamF.xyz), zz = max(z, 1e-3);
    float2 ndc = float2(dot(rel, gCamR.xyz) / (zz * gProj.x * gProj.y), dot(rel, gCamU.xyz) / (zz * gProj.x));
    float2 uv = saturate(float2(ndc.x, -ndc.y) * 0.5 + 0.5);
    uint gx = (uint)gCl0.y, gy = (uint)gCl0.z, gz = (uint)gCl0.w;
    uint cx = min((uint)(uv.x * gx), gx - 1), cy = min((uint)(uv.y * gy), gy - 1);
    uint cz = (uint)clamp(log(max(z, gCl1.z) / gCl1.z) / gCl1.w * gz, 0, gz - 1);
    return (cz * gy + cy) * gx + cx;
}
static float sPuddle = 0;   // this pixel is in a puddle (0..1): smooth as a mirror (set while a block is lit)
static float sWet = 0;      // how wet this pixel is (0..1): a film of water - shiny, but a soft, blurry reflection
static float sReach = 0;   // how far this pixel's reflection rays go (0: the setting's full reach); rough surfaces don't need far ones (blurred away)
float reflReach() { return sReach > 0 ? sReach : gRefl.z; }
static float sVoxReach = 0;   // how far they go through the blocks (0: 1.5 times that); a sharp mirror shows far things as clearly as near ones
static float sVoxEnd = 0;     // where the last one that hit nothing stopped
static bool sOneLook = false;   // what a reflection shows: its lamps' shadows with one look each, not eight (nobody can tell in there)
float lightShadow(LightData L, float3 p, int type, bool whole = false)   // whole: the map's own answer (not faded out far away)
{
    if (L.ext.w < 0) return 1;
    int slot = (int)floor(L.ext.w); float keep = whole ? 1 : saturate((frac(L.ext.w) - 0.05) / 0.9);   // (the fraction: how much of the shadow, fading out far away)
    int face = 0;
    if (type != 1) {   // a cube: which side
        float3 v = p - (type == 3 ? L.dir.xyz : L.pos.xyz), a = abs(v);   // (a glowing box: its shadow view sits at dir)
        face = a.x >= a.y && a.x >= a.z ? (v.x > 0 ? 0 : 1) : a.y >= a.z ? (v.y > 0 ? 2 : 3) : (v.z > 0 ? 4 : 5);
    }
    int sl = slot * 6 + face; ShadowVP m = gLightShadowVP[sl];
    float4 s = mul(float4(p, 1), float4x4(m.r0, m.r1, m.r2, m.r3));
    if (s.w <= 1e-4) return 1;
    float3 q = s.xyz / s.w; float2 uv = float2(q.x, -q.y) * 0.5 + 0.5;
    if (any(uv < 0) || any(uv > 1) || q.z > 1) return 1;
    float mw, mh, mn; gLightShadow.GetDimensions(mw, mh, mn);
    const float t = 1.0 / mw; float z = q.z - 0.00025, r = 0;
    if (sOneLook || gCl0.x < 0.5 || dot(p - L.pos.xyz, p - L.pos.xyz) > 100) return lerp(1, gLightShadow.SampleCmpLevelZero(gShadowSamp, float3(uv, sl), z), keep);   // far from the light (or the helmet's pass): one look (still smoothed 2 x 2 by the hardware)
    int ls = lightStyle();
    if (ls == 1 || ls == 2)   // UE: soft edges; PRIME: softer still (its lightmaps were soft) - 8 looks on a ring
    {
        float rad = (ls == 2 ? 2.2 : 1.6) * t;
        [unroll] for (int k = 0; k < 8; k++) { float a = k * 0.785398 + 0.39; r += gLightShadow.SampleCmpLevelZero(gShadowSamp, float3(uv + float2(cos(a), sin(a)) * rad * (k & 1 ? 1.0 : 0.55), sl), z); }
        return lerp(1, r * 0.125, keep);
    }
    r += gLightShadow.SampleCmpLevelZero(gShadowSamp, float3(uv + float2(-0.5, -0.5) * t, sl), z);
    r += gLightShadow.SampleCmpLevelZero(gShadowSamp, float3(uv + float2(0.5, -0.5) * t, sl), z);
    r += gLightShadow.SampleCmpLevelZero(gShadowSamp, float3(uv + float2(-0.5, 0.5) * t, sl), z);
    r += gLightShadow.SampleCmpLevelZero(gShadowSamp, float3(uv + float2(0.5, 0.5) * t, sl), z);
    return lerp(1, r * 0.25, keep);
}
// a colour that can't break the picture: NaN -> 0 (min / max return the other value), infinity and huge values capped
float3 hdrSafe(float3 c, float cap = 4096) { return min(max(c, 0), cap); }
float voxShadow(float3 P, float3 lp, bool face, bool far = false);
bool voxLineBlocked(float3 a, float3 b);   // (below, with the light probes)   // (below: a lamp block's shadow, through the blocks; face: the light is a point just outside a glowing face)
// ---- the cooked world (Cook > Test-cook): a reflection picture per room, the lamp blocks' light baked into the air, handed over from real time at a distance
cbuffer CookCB : register(b13)
{
    float4 gCook;        // x reflection pictures (how many), y baked light on, z / w: real time until z blocks away, cooked from w on
    float4 gCookLitO;    // xyz the baked light's corner (camera-relative), w its handing over: real lamps until x blocks ...
    float4 gCookLitS;    // xyz its size (blocks), w ... baked from w on
    float4 gFogG;   // the fog grid (smooth fog): x, y, z its size; w 1 on
    float4 gFogR;   // x how far it reaches (blocks), y this frame's spot in the cell (depth, 0..1), z how much it keeps of what it knew (0: starts fresh), w lights glow this far
    float4 gFogJ;   // xy this frame's spot in the cell (across)
    float4 gLavaM;  // the lava glow map: xy its corner (x, z, camera-relative), z its size (blocks), w how strong (0: none)
    float4 gLavaH;  // x the height its heights count from (camera-relative)
    float4 gAmbV;   // ambient lights: xyz the corner of the blocks around you that know their room's light (camera-relative)
    float4 gAmbS;   // xyz how many blocks that is, w 1 on
    float4 gProbePos[64];   // each room's picture: where it was taken (camera-relative), w its mip count
    float4 gProbeLo[64];    // the room's box (camera-relative), for looking up what a ray hits
    float4 gProbeHi[64];
};
TextureCubeArray gCookProbes : register(t46);
Texture3D gCookLit : register(t47);   // rgb: the baked lamp light in each block of air
Texture3D gCookDir : register(t48);   // xyz: where it mostly comes from
float cookLitFar(float3 rel)   // 0 near (the lamps' own light), 1 far (baked)
{
    if (gCook.y < 0.5) return 0;
    float3 w = rel - gCookLitO.xyz; if (any(w < 0) || any(w >= gCookLitS.xyz)) return 0;
    return saturate((length(rel) - gCookLitO.w) / max(gCookLitS.w - gCookLitO.w, 1));
}
static float3 sFlatN = 0;   // the block's own face direction (before generated bumps), set while a block is lit (0: not known)
// a lamp block's sides with nothing in front of them for 3 blocks (shadowplan.h worked them out): seen from there, nothing can stand in the
// light's first blocks, so nobody has to look (that look, for every lamp at every pixel, was more than half of a lit room's cost)
bool lampSideFree(LightData L, float3 rel, int sides)
{
    int3 hi = int3(rel > L.pos.xyz + L.ext.xyz), lo = int3(rel < L.pos.xyz - L.ext.xyz);
    return (((hi.x | (lo.x << 1)) | ((hi.y | (lo.y << 1)) << 2) | ((hi.z | (lo.z << 1)) << 4)) & sides) != 0;
}
void evalLight(LightData L, float3 rel, float3 n, float3 v, float pw, bool object, inout float3 dif, inout float3 spec)
{
    int kind = (int)round(L.col.w); int freeSides = kind >> 6; kind &= 63; bool cooked = kind >= 32; kind -= cooked ? 32 : 0; bool voxSh = kind >= 16; kind -= voxSh ? 16 : 0; bool objOnly = kind >= 8; int type = kind & 7;
    if (objOnly && !object) return;
    float keepNear = cooked && !object ? 1 - cookLitFar(rel) : 1;   // a lamp block in the cooked world: far away its baked light takes over
    if (keepNear <= 0) return;
    float3 lp = L.pos.xyz;
    if (type == 2) { float3 a = lp - L.ext.xyz, ab = L.ext.xyz * 2; lp = a + ab * saturate(dot(rel - a, ab) / max(dot(ab, ab), 1e-4)); }   // a tube: its nearest point
    if (type == 3) lp = clamp(rel, lp - L.ext.xyz, lp + L.ext.xyz);   // a glowing box (lamp blocks): the nearest point of its surface - its sides shine, not its middle
    float3 Lv = lp - rel; float d = length(Lv); float range = L.pos.w;
    if (d >= range) return;
    Lv /= max(d, 1e-4);
    float att = 1 - d / range; att *= att;
    if (type == 1) { float c = dot(-Lv, L.dir.xyz), c0 = L.dir.w; att *= smoothstep(c0, c0 + (1 - c0) * 0.35, c); }
    if (att <= 0.002) return;   // (too faint to see: no shadow lookups for it)
    if (dot(n, Lv) < -0.18) return;   // (turned away from it: the light below is 0 there - the wrap ends at -0.176, the highlight at 0 - so no shadow lookups either)
    float3 nf = any(sFlatN != 0) ? sFlatN : n;   // shadows ask with the flat face: bumps near an edge would push the test round the corner (a thin line of light)
    if (any(sFlatN != 0) && dot(nf, Lv) < 0.02) return;   // behind the face itself: none (no light wrapping round a wall's edge)
    if (L.ext.w >= 0)   // (a little off the surface: no shadow speckles where the light grazes it)
    {   // its shadow map; toward the end of the shadow distance it hands over to the shadow through the blocks (not to no shadow: no light through walls far away)
        float keep = saturate((frac(L.ext.w) - 0.05) / 0.9);
        float sm = lightShadow(L, pixSnap(rel, nf) + nf * (0.05 + d * 0.02), type, true);
        float fb = 1;   // (an if, not "a ? b : c": that works out both sides - every lamp's whole walk at every pixel, for nothing. && and || do the same)
        [branch] if (voxSh && keep < 0.999 && gCl0.x > 0.5) fb = voxShadow(pixSnap(rel, nf) + nf * 0.04, lp, type == 3, true);
        att *= lerp(fb, sm, keep);
    }
    if (voxSh && att > 0 && gCl0.x > 0.5)   // (the helmet / arm cannon and other small passes: their shadow maps are enough)
    {
        [branch] if (L.ext.w < 0) att *= voxShadow(pixSnap(rel, nf) + nf * 0.04, lp, type == 3, true);   // no shadow map (too far, too many, or not drawn yet): its shadow from the blocks between, all the way
        else [branch] if (type == 3 && (((uint)gVoxM.w) & 5u) == 5u && !lampSideFree(L, rel, freeSides))   // a glowing box with a shadow map: only its first blocks (what the map starts too late to see) - no light along the inside of walls, or out of a side against a block
            att *= voxLineBlocked(lp, lp + (rel - lp) * (min(d - 0.1, 2.9) / max(d, 1e-3))) ? 0 : 1;
    }
    float3 c = L.col.rgb * att * keepNear;
    dif += c * saturate(dot(n, Lv) * 0.85 + 0.15);   // a little light wraps round edges, softer look
    float3 hv = Lv + v; float3 h = hv * rsqrt(max(dot(hv, hv), 1e-8));   // (looking straight into the light: no zero-length normalize - a NaN pixel)
    spec += c * pow(saturate(dot(n, h)), pw) * (pw + 8) / 25 * saturate(dot(n, Lv));
}
float3 dynLightsSpec(float3 rel, float3 n, float3 v, float pw, bool object, out float3 spec)
{
    float3 dif = 0; spec = 0;
    if (gCl0.x > 0.5) {
        uint2 cl = gClusters[clusterOf(rel)];
        [loop] for (uint k = 0; k < cl.y; k++) evalLight(gLightBuf[gClusterIdx[cl.x + k]], rel, n, v, pw, object, dif, spec);
    } else {
        uint s0 = (uint)gCl1.x, e = s0 + (uint)gCl1.y;
        [loop] for (uint k = s0; k < e; k++) evalLight(gLightBuf[k], rel, n, v, pw, object, dif, spec);
    }
    return dif;
}
float3 dynLights(float3 rel, float3 n) { float3 sp; return dynLightsSpec(rel, n, -normalize(rel), 16, true, sp); }
float3 meshToRel(float3 p) { return gOffset.xyz + gAxisX.xyz * p.x + gAxisY.xyz * p.y + gAxisZ.xyz * p.z; }
float3 instRel(float3 inst, float3 pos) { precise float3 w = inst + pos; precise float3 r = w + gOffset.xyz; return r; }   // (origin + mesh first: exact, so chunks' shared edges land on the same spot - then the anchor's step)
#define MESH_REL(i) ((i).inst.w > 0.5 ? instRel((i).inst.xyz, (i).pos) : meshToRel((i).pos))   // a world chunk drawn from the shared origins list, or an object (its ChunkCB)

Texture2DArray gTex : register(t0);
Texture2DArray<float> gShadow : register(t1);   // one slice per cascade
Texture2D<float> gSceneDepth : register(t2);
Texture3D<float2> gNoise : register(t3);       // tiling cloud noise: x soft billows, y puffy cells
SamplerState gSamp : register(s0);
Texture2D gMeshTex : register(t9);              // an imported model's own picture (its vertices use layer 16383)
// materials per texture layer: a = shine, metal, glow, glow only above this brightness; b = bumps, coat, emission map brightness (0: none)
struct TexMat { float4 a; float4 b; float4 c; };   // c.x: roughness (blurry reflections)
StructuredBuffer<TexMat> gMats : register(t10);
float3 glowTint(float w)   // b.w: a glowing face's colour, 0xRRGGBB as a number (0: its own colours)
{
    if (w < 0.5) return float3(1, 1, 1);
    uint c = (uint)round(w);
    return float3((c >> 16) & 255, (c >> 8) & 255, c & 255) / 255.0;
}
Texture2DArray gEmitTex : register(t14);        // emission maps, one per texture layer (black: nothing glows)
Texture2D gMeshEmit : register(t15);            // the emission map of the model being drawn
tbuffer MeshMatCB : register(t125)   // the material of the model being drawn (same numbers as a texture's), and its fake shine
{
    float4 gMM0; float4 gMM1;
    float4 gFS0;          // fake shine: x 0 off / 1 picture / 2 glint lights, y strength, z 1 fixed to the world / 0 to the camera, w a mask picture
    float4 gFSTint;       // rgb tint (linear), w which picture (0..3 built in, 4 your own)
    float4 gGlintDir[3];  // xyz where each glint light shines from, w sharpness (0..1)
    float4 gGlintCol[3];  // rgb colour x brightness, w on
};
Texture2D gShineTex : register(t27);   // your own shine picture (black: nothing, bright: a highlight), looked up by the surface's direction
Texture2D gShineMask : register(t28);  // where it shines, laid out like the model's own picture
float4 albedoAt(float3 uvl) { return uvl.z > 16000 ? gMeshTex.Sample(gSamp, uvl.xy) : gTex.Sample(gSamp, uvl); }
SamplerState gLinear : register(s2);
// a fallen enemy turning into light (lumenlight.h): gMM1.w 0 as he is .. 1 all white, .. 2 dissolved, pixel by pixel of his own picture
float lumenLeft(float3 uvl)   // how far this pixel is from going (below 0: gone); 1 when he isn't dissolving
{
    if (uvl.z < 16000 || gMM1.w == 0) return 1;   // (below 0: the same in fire)
    float2 size; gMeshTex.GetDimensions(size.x, size.y); float2 q = floor(frac(uvl.xy) * min(size, 128));
    return 0.02 + 0.98 * frac(sin(dot(q, float2(12.9898, 78.233))) * 43758.5453) - max(0, abs(gMM1.w) - 1) * 1.02;
}
// ---- lava lights what is around it: a top-down map of the lava near you (how much of each column is lava, and how high), blurred by
// its smaller copies. A surface gets light from the lava below and beside it, more facing it, less the higher above it it is
Texture2D gLavaMap : register(t51);
// ---- ambient lights (objects): each block of air near you knows which ambient light's room it is in (up to two, where they blend)
struct AmbGpu { float4 c[6]; float4 fog; };   // c: the light from +x (east), -x (west), +y (up), -y (down), +z (south), -z (north); c[0].w how much it takes the sky's place; fog: rgb, a thickness
StructuredBuffer<AmbGpu> gAmbObj : register(t53);
Texture3D<uint4> gAmbVol : register(t54);       // r, b: which ambient lights (+1, 0 none), g, a: how much (0..255)
float3 ambCube(uint k, float3 n)
{
    float3 n2 = n * n;
    return n2.x * (n.x > 0 ? gAmbObj[k].c[0].rgb : gAmbObj[k].c[1].rgb) + n2.y * (n.y > 0 ? gAmbObj[k].c[2].rgb : gAmbObj[k].c[3].rgb) + n2.z * (n.z > 0 ? gAmbObj[k].c[4].rgb : gAmbObj[k].c[5].rgb);
}
float4 ambAt(float3 rel, float3 n)   // rgb: its room's light on a face looking along n (times how much it is in that room); a: how much of the sky's light it takes away
{
    if (gAmbS.w < 0.5) return 0;
    int3 c = int3(floor(rel - gAmbV.xyz)); if (any(c < 0) || any(c >= int3(gAmbS.xyz))) return 0;
    uint4 v = gAmbVol.Load(int4(c, 0));
    float wa = v.r > 0 ? v.g / 255.0 : 0, wb = v.b > 0 ? v.a / 255.0 : 0, tot = wa + wb; if (tot < 0.004) return 0;
    float3 col = 0; float mx = 0;
    if (wa > 0) { col += ambCube(v.r - 1, n) * wa; mx += gAmbObj[v.r - 1].c[0].w * wa; }
    if (wb > 0) { col += ambCube(v.b - 1, n) * wb; mx += gAmbObj[v.b - 1].c[0].w * wb; }
    float k = saturate(tot);
    return float4(col / tot * k, mx / tot * k);
}
float4 ambFogAt(float3 rel)   // its room's fog: rgb colour, a thickness
{
    if (gAmbS.w < 0.5) return 0;
    int3 c = int3(floor(rel - gAmbV.xyz)); if (any(c < 0) || any(c >= int3(gAmbS.xyz))) return 0;
    uint4 v = gAmbVol.Load(int4(c, 0));
    float wa = v.r > 0 ? v.g / 255.0 : 0, wb = v.b > 0 ? v.a / 255.0 : 0, tot = wa + wb; if (tot < 0.004) return 0;
    float4 f = 0;
    if (wa > 0) f += gAmbObj[v.r - 1].fog * wa;
    if (wb > 0) f += gAmbObj[v.b - 1].fog * wb;
    return float4(f.rgb / tot, f.a / tot * saturate(tot));
}
static const float3 kLavaLight = float3(1.0, 0.36, 0.07);
float lavaAt(float3 rel, out float above)   // how much lava is near (its blurred copies), and how high above its surface rel is
{
    above = 99; if (gLavaM.w <= 0) return 0;
    float2 uv = (rel.xz - gLavaM.xy) / gLavaM.z; if (any(uv < 0) || any(uv > 1)) return 0;
    float4 s = gLavaMap.SampleLevel(gLinear, uv, 3); if (s.r < 0.002) return 0;
    above = rel.y - gLavaH.x - s.g / s.r; return s.r;
}
float3 lavaGlow(float3 rel, float3 n)   // (n: the face's own direction)
{
    if (gLavaM.w <= 0) return 0;
    float2 uv = (rel.xz - gLavaM.xy) / gLavaM.z; if (any(uv < 0) || any(uv > 1)) return 0;
    float yr = rel.y - gLavaH.x, g = 0, band = 0, hFar = 0;
    [unroll] for (int k = 0; k < 6; k++)
    {
        float4 s = gLavaMap.SampleLevel(gLinear, uv, k); if (s.r < 0.002) continue;
        float dh = yr - s.g / s.r, R = exp2(k);
        g += s.r * exp(-max(dh, 0) / (1.2 * R + 1)) * saturate(dh + 0.6) / (k + 1);
        if (k <= 1) band += s.r * exp(-abs(dh) * 2.5) * 0.5;   // right at the lava: a hot band on what touches it
        if (k == 3) hFar = dh;
    }
    float face = saturate(0.45 - 0.55 * n.y);   // ceilings and sides facing it, not tops
    float3 c = kLavaLight * gLavaM.w * (g * face * 1.3 + band * 2.2);
    if (max(c.r, 0) > 0.01 && hFar > 1 && (((uint)gVoxM.w) & 1u) != 0)   // no glow through a floor: straight down to the lava, is there a block?
        if (voxLineBlocked(rel + n * 0.08, rel + n * 0.08 - float3(0, hFar - 0.3, 0))) c *= 0.06;
    return c;
}
float3 lavaAir(float3 rel)   // (the fog's glow over lava)
{
    if (gLavaM.w <= 0) return 0;
    float2 uv = (rel.xz - gLavaM.xy) / gLavaM.z; if (any(uv < 0) || any(uv > 1)) return 0;
    float yr = rel.y - gLavaH.x, g = 0;
    [unroll] for (int k = 2; k < 6; k++)
    {
        float4 s = gLavaMap.SampleLevel(gLinear, uv, k); if (s.r < 0.002) continue;
        float dh = yr - s.g / s.r; g += s.r * exp(-max(dh, 0) / (1.5 * exp2(k) + 2)) * saturate(dh + 1);
    }
    return kLavaLight * gLavaM.w * g * 0.5;
}
float3 cookLight(float3 rel, float3 nf, float3 n)
{
    float k = cookLitFar(rel); if (k <= 0) return 0;
    float3 uvw = (rel + nf * 0.5 - gCookLitO.xyz) / gCookLitS.xyz;
    float3 c = gCookLit.SampleLevel(gLinear, uvw, 0).rgb, d = gCookDir.SampleLevel(gLinear, uvw, 0).xyz;
    float l = length(d); float nd = l > 0.05 ? saturate(dot(n, d / l) * 0.85 + 0.15) : 0.5;
    return hdrSafe(c * nd * k);
}
bool cookProbe(float3 P, float3 r, float rough, out float3 col)   // the room's reflection picture, P in it: what the ray r sees (box-projected onto the room's walls)
{
    col = 0; int n = (int)gCook.x; if (n <= 0) return false;
    int best = -1; float bv = 1e30;
    [loop] for (int k = 0; k < n; k++)
    {
        float3 lo = gProbeLo[k].xyz - 1.01, hi = gProbeHi[k].xyz + 1.01;
        if (any(P < lo) || any(P > hi)) continue;
        float3 e = hi - lo; float v = e.x * e.y * e.z; if (v < bv) { bv = v; best = k; }
    }
    if (best < 0) return false;
    float3 lo = gProbeLo[best].xyz, hi = gProbeHi[best].xyz + 1;
    float3 rr = abs(r) > 1e-5 ? r : 1e-5;
    float3 t1 = (hi - P) / rr, t0 = (lo - P) / rr; float3 tf = max(t0, t1);
    float t = max(min(tf.x, min(tf.y, tf.z)), 0);
    float3 dir = P + r * t - gProbePos[best].xyz;
    col = gCookProbes.SampleLevel(gLinear, float4(dir, best), rough * (gProbePos[best].w - 1)).rgb;
    return true;
}
Texture2D<float> gSkyMap : register(t4);

// is this point under the open sky? (rain falls on it, snow settles on it)
float skyExposed(float3 rel)
{
    if (gWeather2.w < 0.5) return 1;
    float4 s = mul(float4(rel, 1), gSkyVP);
    float2 uv = float2(s.x, -s.y) * 0.5 + 0.5;
    if (any(uv < 0) || any(uv > 1)) return 1;
    return gSkyMap.SampleCmpLevelZero(gShadowSamp, uv, s.z - 0.003);
}
// does rain reach this surface? Tops: is the sky open straight above. Walls and steep slopes: also the air just outside them
// (slanted rain reaches a wall where the space beside it is open) - else a curved hull, tested only straight up at a quarter
// block per map pixel, found its own top above half its spots: stripes of wet and dry
float rainReaches(float3 rel, float3 nF)
{
    if (gWeather2.w < 0.5) return 1;
    float top = skyExposed(rel + nF * 0.3);
    float side = 1 - saturate((abs(nF.y) - 0.35) * 2.5);   // (from about 70 degrees steep: fully a wall)
    if (side <= 0.01 || top > 0.99) return top;
    float2 o = nF.xz / max(length(nF.xz), 1e-4);
    float beside = 0.5 * skyExposed(rel + float3(o.x, 0, o.y) * 0.75 + float3(0, 0.1, 0)) + 0.5 * skyExposed(rel + float3(o.x, 0, o.y) * 1.25 + float3(0, 0.1, 0));
    return max(top, beside * side);
}
// true darkness: how much sky light reaches a spot. The "roofs" map (opaque things seen from above, around you) says whether
// anything is overhead; a few spots around it too, so light fades in near openings and cave mouths instead of a hard edge
Texture2D<float> gSkyOcc : register(t18);
float skyOpenAt(float3 rel)
{
    float4 s = mul(float4(rel, 1), gOccVP);
    float2 uv = float2(s.x, -s.y) * 0.5 + 0.5;
    if (any(uv < 0) || any(uv > 1)) return 1;
    return gSkyOcc.SampleCmpLevelZero(gShadowSamp, uv, s.z - 0.0015);
}
// near you: sky light worked out block by block (like Minecraft's: around corners and into cave mouths, never through
// walls), 0..15 in a 3D texture; farther out only the roofs map (is anything straight above?)
Texture3D<float> gSkyVol : register(t26);
SamplerState gSkyVolSamp : register(s4);
float skyAt(float3 p)
{
    if (gSkyVolO.w > 0.5)
    {
        float3 q = (p - gSkyVolO.xyz) / float3(96, 64, 96);
        if (all(q > 0.02) && all(q < 0.98))
        {
            float l = gSkyVol.SampleLevel(gSkyVolSamp, q, 0) * 15;
            return saturate((pow(0.8, 15 - l) - 0.035) / 0.965);     // each block farther from the sky: a bit darker, 0 at level 0
        }
    }
    return skyOpenAt(p);
}
float skyVis(float3 rel, float3 n)
{
    if (gOcc.x < 0.5) return 1;
    return skyAt(rel + n * 0.5);
}
// the height (camera-relative) of the first thing under the open sky at rel.xz: where rain lands (known: inside the map)
float groundBelow(float3 rel, out bool known)
{
    known = false;
    if (gWeather2.w < 0.5) return -1e5;
    float4 s = mul(float4(rel, 1), gSkyVP);
    float2 uv = float2(s.x, -s.y) * 0.5 + 0.5;
    if (any(uv < 0.002) || any(uv > 0.998)) return -1e5;
    float d = gSkyMap.Load(int3((int2)(uv * 512), 0));
    if (d >= 0.9999) return -1e5;                                                   // nothing under it (the void)
    known = true;
    return (d - rel.x * gSkyVP[0][2] - rel.z * gSkyVP[2][2] - gSkyVP[3][2]) / gSkyVP[1][2];   // depth back to a height (the map looks straight down)
}
// rain on a surface: little rings spreading from where drops land (slope to bend the normal), wp: world position
float2 rainRipples(float2 wp, float t)
{
    float2 slope = 0;
    [unroll] for (int layer = 0; layer < 2; layer++)
    {
        float2 q = wp * (layer == 0 ? 1.6 : 2.3) + layer * 17.3;
        float2 cell = floor(q);
        [unroll] for (int oy = -1; oy <= 1; oy++) [unroll] for (int ox = -1; ox <= 1; ox++)
        {
            float2 c = cell + float2(ox, oy);
            float3 h = frac(sin(float3(dot(c, float2(127.1, 311.7)), dot(c, float2(269.5, 183.3)), dot(c, float2(419.2, 371.9)))) * 43758.5453);
            float ph = frac(t * (0.9 + h.z * 0.6) + h.x * 7);                       // each cell: a new drop every second or so
            float2 dv = q - (c + 0.15 + h.xy * 0.7); float d = length(dv);
            float r = ph * 0.75, w = d - r;                                          // the ring grows ...
            float ring = sin(w * 38) * exp(-w * w * 160) * (1 - ph) * (1 - ph);       // ... and fades
            slope += (d > 1e-4 ? dv / d : 0) * ring;
        }
    }
    return slope * 0.22;
}

// ---------------------------------------------------------------- clouds (a layer high above the world)
static const float kCloudBottom = 190, kCloudTop = 290;
float3 wind() { return float3(gVolume.z * 3.0, 0, gVolume.z * 1.2); }
float cloudDensity(float3 p, bool detail)   // p: world position
{
    float hf = saturate((p.y - kCloudBottom) / (kCloudTop - kCloudBottom));
    float2 n = gNoise.SampleLevel(gLinear, (p + wind()) / 1600.0, 0);
    float base = n.x * 0.6 + n.y * 0.4;
    float profile = saturate(hf * 6) * saturate((1 - hf) * 2.5);                     // flat bottoms, thinning towards the top
    float cover = gVolume.x;
    float d = saturate((base - (1 - cover) - hf * 0.12) / max(cover, 0.05) * 1.8) * profile;
    if (detail && d > 0)
    {
        float e = gNoise.SampleLevel(gLinear, (p + wind() * 1.6) / 180.0, 0).y;
        d = saturate(d - (1 - e) * 0.5 * (1 - d));                                 // eroded, wispy edges
    }
    return d * 0.06 * (1 + gWeather.z * 1.5);                                     // extinction per block (storm clouds are thicker)
}
float phaseHG(float c, float g) { float g2 = g * g; return (1 - g2) / (12.566 * pow(max(1 + g2 - 2 * g * c, 1e-4), 1.5)); }
// how much sunlight gets through the clouds to a point below them (cloud shadows on the ground)
float cloudShadow(float3 rel)
{
    if (gVolume.x <= 0 || gVolume.w < 0.5 || gSunDir.y < 0.05) return 1;
    float3 p = gCamPos.xyz + rel;
    float t = (kCloudBottom + 35 - p.y) / gSunDir.y;
    return exp(-cloudDensity(p + gSunDir.xyz * t, false) * 90);
}

struct VSIn { float3 pos : POSITION; float2 uv : TEXCOORD0; float layer : TEXCOORD1; uint lit : TEXCOORD2; uint normal : TEXCOORD3; float4 inst : TEXCOORD4; uint3 conn : TEXCOORD5; uint over : TEXCOORD6; };   // inst (per instance): a world chunk's origin from the shared list (w 1), else 0: the ChunkCB's
struct VSOut { float4 pos : SV_Position; float3 uvl : TEXCOORD0; float ao : TEXCOORD1; float3 rel : TEXCOORD2; float3 n : TEXCOORD3; float4 lamp : TEXCOORD4; float3 mat : TEXCOORD5; float kind : TEXCOORD6; nointerpolation uint3 conn : TEXCOORD7; nointerpolation uint over : TEXCOORD8; nointerpolation float fade : TEXCOORD9; float clip : SV_ClipDistance0; };
// what the reflection pass needs per pixel: direction of the surface (rgb) and how shiny it is (a)
// color: the lit picture; surface: direction + shininess (reflections); indirect: the part of the light that
// comes from the sky and lamps (not the sun), which ambient occlusion takes away in corners
struct PSOut { float4 color : SV_Target0; float4 surface : SV_Target1; float4 indirect : SV_Target2; float4 albedo : SV_Target3; };   // albedo: for bounce light

float3 unpackNormal(uint n) { return normalize(float3(n & 255, (n >> 8) & 255, (n >> 16) & 255) / 255.0 * 2 - 1); }

// leaves and plants sway: position relative to the camera in, moved position out (layer carries the sway kind)
float3 sway(float3 rel, float layer, float v, out float realLayer)
{
    float kind = floor(layer / 16384);
    realLayer = layer - kind * 16384;
    if (kind < 0.5 || kind > 2.5 || gExtra.z <= 0) return rel;   // 3 water, 4 lava: they do not sway
    float3 w = rel + gCamPos.xyz;
    float t = gVolume.z;
    float amount = kind > 1.5 ? (1 - v) : 1;                              // plants: only the top moves
    float3 d = float3(sin(t * 1.9 + w.x * 0.6 + w.z * 0.3) + 0.4 * sin(t * 3.7 + w.z * 1.3),
                      0.35 * sin(t * 2.3 + w.x * 0.9 + w.y),
                      sin(t * 1.6 + w.z * 0.6 - w.x * 0.2) + 0.4 * sin(t * 4.1 + w.x * 1.1));
    return rel + d * (kind > 1.5 ? 0.09 : 0.035) * gExtra.z * amount;
}

// fading in and out (far copies and chunks swapping, the world's edge coming in): a chunk's / far group's inst.w says how it shows -
// 1 fully; 2 + t fading in since t (the clock gBlocks.z); 100000 + t fading out since t. Returned: >= 1 all of it; 0..1 fading in
// (that much); below 0 fading out (minus how far). The pixels follow a fixed 4 x 4 pattern, so where one comes in the other goes out -
// each pixel shows exactly one of them (no see-through sorting, and the depth pass keeps working)
#define FADE_TIME 0.6
float fadeOf(float w)
{
    if (w < 1.5) return 1;
    if (w < 99999) { float a = saturate((gBlocks.z - (w - 2)) / FADE_TIME); return a >= 1 ? 1 : a; }
    return -max(saturate((gBlocks.z - (w - 100000)) / FADE_TIME), 0.001);
}
void fadeClip(float f, float2 px)
{
    if (f >= 1) return;
    uint2 q = uint2(px) & 3;
    static const float bayer[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
    float b = (bayer[q.y * 4 + q.x] + 0.5) / 16;
    if (f >= 0) clip(f - b); else clip(b + f);   // in: the pixels below f; out: those at or above how far it has gone
}

VSOut VS_Block(VSIn i)
{
    VSOut o;
    float layer;
    float3 p = sway(MESH_REL(i), i.layer, i.uv.y, layer);
    o.pos = mul(float4(p, 1), gViewProj);
    o.uvl = float3(i.uv, layer);
    o.ao = (i.lit & 255) / 255.0;
    o.rel = p;
    float3 nl = unpackNormal(i.normal);
    o.n = normalize(gAxisX.xyz * nl.x + gAxisY.xyz * nl.y + gAxisZ.xyz * nl.z);
    o.lamp = float4(float3((i.lit >> 8) & 15, (i.lit >> 12) & 15, (i.lit >> 16) & 15) / 15.0, (i.lit >> 20) & 1);
    o.mat = float3(((i.lit >> 21) & 15) / 15.0, (i.lit >> 25) & 1, ((i.lit >> 30) & 1) ? ((i.lit >> 26) & 15) / 15.0 : -1);   // z: the block's own roughness (-1: its textures')
    o.clip = dot(p, gClipPlane.xyz) + gClipPlane.w;
    o.kind = floor(i.layer / 16384);
    o.conn = i.inst.w > 0.5 ? i.conn : uint3(0, 0, 0);   // (connected textures: the world's blocks only)
    o.over = i.over;
    o.fade = fadeOf(i.inst.w);
    return o;
}

// ---------------------------------------------------------------- sky
float3 skyColor(float3 dir)
{
    float h = dir.y;
    float3 c = lerp(gSkyHorizon.rgb, gSkyTop.rgb, pow(saturate(h), 0.45));
    if (h < 0) c = lerp(gSkyHorizon.rgb, gSkyHorizon.rgb * 0.55, saturate(-h * 3));
    float mu = saturate(dot(dir, gSunDir.xyz));
    float horizon = 1 - saturate(abs(h) * 2.5);
    c += gSunGlow.rgb * (pow(mu, 6) * 0.6 + pow(mu, 48) * 1.5) * (0.5 + 0.5 * horizon);   // warm glow around the sun
    return c;
}

// ---------------------------------------------------------------- soft shadows (16 samples spread on a disc)
static const float2 kDisc[16] = {
    float2(-0.94, -0.40), float2(0.95, -0.21), float2(-0.09, -0.93), float2(0.34, 0.29),
    float2(-0.92, 0.46), float2(-0.82, -0.15), float2(-0.38, 0.28), float2(-0.26, -0.83),
    float2(0.54, -0.81), float2(0.45, 0.89), float2(-0.38, -0.32), float2(0.81, 0.59),
    float2(0.02, 0.69), float2(0.05, -0.20), float2(-0.62, 0.79), float2(0.62, 0.05) };

// the first cascade that holds this point (nearest = sharpest), and how close to its edge it is (0..1: blend into the next)
int cascadeFor(float3 rel, out float edge)
{
    edge = 1;
    [unroll] for (int c = 0; c < 4; c++)
    {
        float4 s = mul(float4(rel, 1), gCascVP[c]);
        float m = max(abs(s.x), abs(s.y));
        if (m < 0.94 && s.z < 1) { edge = saturate((m - 0.72) / 0.22); return c; }
    }
    return 4;
}
// filtered samples from one cascade; rB: how soft the edge is, in blocks (0: as sharp as that map is)
float shadowPCF(int c, float3 rel, float3 n, float ndl, float rB, float2 screen)
{
    float tb = gCascTexel[c];
    float3 p = rel + n * tb * 1.5 * (1.5 - ndl);                       // push off the surface by about a shadow pixel: no "shadow acne"
    float4 s = mul(float4(p, 1), gCascVP[c]);
    float2 uv = float2(s.x, -s.y) * 0.5 + 0.5;
    if (any(uv < 0) || any(uv > 1) || s.z > 1) return 1;
    float bias = s.z - (0.02 + tb * 3) / 599;
    float radius = max(0.5, rB / tb), texel = gShadowInfo.x;             // in this map's pixels
    // no random jitter: each map keeps its blur small enough to stay smooth. The nearest map 6 x 6 samples; farther, where a map pixel is
    // already big on screen, fewer (4 x 4, then 3 x 3): the same look for about half the work
    int N = c == 0 ? 6 : c == 1 ? 4 : 3;
    float step = radius * 2 / (N - 1), sum = 0, h = (N - 1) * 0.5;
    [loop] for (int gy = 0; gy < N; gy++) [loop] for (int gx = 0; gx < N; gx++)
        sum += gShadow.SampleCmpLevelZero(gShadowSamp, float3(uv + (float2(gx, gy) - h) * step * texel, c), bias);
    return sum / (N * N);
}
float shadowAt(float3 rel, float3 n, float ndl, float2 screen)
{
    if (gSunDir.w < 0.5) return 1;
    rel = pixSnap(rel, n);
    float edge; int c = cascadeFor(rel, edge);
    if (c > 3) return 1;
    float rB = gShadow2.x < 0.5 ? 0 : 0.0715 * gShadow2.y;              // the soft edge in blocks (the same in every cascade)
    if (gShadow2.x > 1.5)
    {   // like sunlight: look for what casts the shadow; the farther below it, the softer the edge
        float tb = gCascTexel[c];
        float3 p = rel + n * tb * 1.5 * (1.5 - ndl);
        float4 s = mul(float4(p, 1), gCascVP[c]);
        float2 uv = float2(s.x, -s.y) * 0.5 + 0.5;
        float texel = gShadowInfo.x, bias = s.z - (0.02 + tb * 3) / 599, sp = max(1.0, 0.165 / tb);
        int size = int(1 / texel); int2 at = int2(uv / texel); float blk = 0, cnt = 0;
        [unroll] for (int by = 0; by < 4; by++) [unroll] for (int bx = 0; bx < 4; bx++)
        {
            float d = gShadow.Load(int4(clamp(at + int2(round((bx - 1.5) * sp), round((by - 1.5) * sp)), 0, size - 1), c, 0));
            if (d < bias) { blk += d; cnt += 1; }
        }
        if (cnt < 0.5) return 1;                                         // nothing above: lit
        float dz = (s.z - blk / cnt) * 599;                              // blocks from what casts it to here
        rB = clamp(0.033 + dz * 0.03 * gShadow2.y, 0.033, 0.77);
    }
    int cs = c;                                                          // a very soft edge: a coarser map, so its samples stay close together
    [loop] while (cs < 3 && rB / gCascTexel[cs] > 4) cs++;
    float sh = shadowPCF(cs, rel, n, ndl, rB, screen);
    if (edge > 0 && cs == c && c < 3) sh = lerp(sh, shadowPCF(c + 1, rel, n, ndl, rB, screen), edge);   // where two maps meet: a smooth blend
    float fade = saturate((length(rel.xz) / gCascR.w - 0.8) / 0.14);     // full strength until near the end of the last map, then gone over its last bit (the map itself ends at 0.94)
    return lerp(sh, 1, fade * fade * (3 - 2 * fade));
}

float lumOf(float3 c) { return dot(c, float3(0.2126, 0.7152, 0.0722)); }
float hash21(float2 p) { p = frac(p * float2(123.34, 456.21)); p += dot(p, p + 45.32); return frac(p.x * p.y); }
float rnoise(float2 p) { float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);   // smooth value noise (rain curtains, puddles)
    return lerp(lerp(hash21(i), hash21(i + float2(1, 0)), f.x), lerp(hash21(i + float2(0, 1)), hash21(i + float2(1, 1)), f.x), f.y); }
// heavier and lighter bands of rain sweeping across the land with the wind (0 light .. 1 a heavy sheet)
float rainCurtain(float3 rel) { float2 w = gCamPos.xz + rel.xz - gPrecip.yz * 4.0; float n = rnoise(w * 0.012) * 0.65 + rnoise(w * 0.031 + 7.3) * 0.35; return smoothstep(0.38, 0.72, n); }
// what lights a drop: lamps near it (it glitters in their light) and the sun behind it (backlit rain shines)
float3 rainLit(float3 rel)
{
    float3 Ls = 0;
    if (gCl0.x > 0.5)
    {
        uint2 cl = gClusters[clusterOf(rel)];
        [loop] for (uint j = 0; j < min(cl.y, 8u); j++)
        {
            LightData L = gLightBuf[gClusterIdx[cl.x + j]];
            int kind = (int)round(L.col.w) & 63; if (kind >= 32) kind -= 32; if (kind >= 16) kind -= 16; int type = kind & 7;
            float3 lp = L.pos.xyz;
            if (type == 2) { float3 a = lp - L.ext.xyz, ab = L.ext.xyz * 2; lp = a + ab * saturate(dot(rel - a, ab) / max(dot(ab, ab), 1e-4)); }
            if (type == 3) lp = clamp(rel, lp - L.ext.xyz, lp + L.ext.xyz);
            float3 Lv = lp - rel; float d = length(Lv); if (d >= L.pos.w) continue;
            float att = 1 - d / L.pos.w; att *= att;
            if (type == 1) { float c = dot(-Lv / max(d, 1e-4), L.dir.xyz), c0 = L.dir.w; att *= smoothstep(c0, c0 + (1 - c0) * 0.35, c); }
            Ls += L.col.rgb * att;
        }
    }
    float back = pow(saturate(dot(normalize(rel), gSunDir.xyz)), 5) * (1 - gWeather.z * 0.85);
    return Ls * 0.7 + gSunColor.rgb * back * 1.2;
}

// generated normals and the coat (like Complementary's): from the texture's own pixels, nothing extra to paint.
// Each pixel is a little tile: its brightness is its height, so light pixels stand up and dark gaps sink in, with a
// bevel at the pixel's edges; the coat is a fine noise inside each pixel (4 x 4 specks). Both fade out far away.
void surfaceDetail(VSOut i, inout float3 n, inout float3 albedo, TexMat m)
{
    float3 dp1 = ddx(i.rel), dp2 = ddy(i.rel); float2 du1 = ddx(i.uvl.xy), du2 = ddy(i.uvl.xy);   // (before any branch)
    bool mesh = i.uvl.z > 16000;                                                                  // an imported model: its own picture
    uint W, H, L, M;
    if (mesh) gMeshTex.GetDimensions(0, W, H, M); else gTex.GetDimensions(0, W, H, L, M);
    float2 tc = i.uvl.xy * float2(W, H);
    float2 fw = max(abs(du1), abs(du2)) * float2(W, H);
    float near = saturate(1.6 - max(fw.x, fw.y) * 1.2);                                          // a pixel smaller than about a screen pixel: off (no shimmer)
    if (near <= 0) return;
    int layer = (int)round(i.uvl.z); int2 c = int2(floor(tc)); float2 f = frac(tc);   // round: the layer arrives as e.g. 2.9999 (cutting it off gave the texture next to it)
    int2 sz = int2(W, H);
    #define HT(o) sqrt(lumOf(mesh ? gMeshTex.Load(int3(((c + (o)) % sz + sz) % sz, 0)).rgb : gTex.Load(int4(((c + (o)) % sz + sz) % sz, layer, 0)).rgb))
    float h0 = HT(int2(0, 0)), hr = HT(int2(1, 0)), hl = HT(int2(-1, 0)), hd = HT(int2(0, 1)), hu = HT(int2(0, -1));
    #undef HT
    float bump = gSurf.x * m.b.x * near;
    if (bump > 0)
    {
        float e0 = smoothstep(0.5, 1.0, f.x), e1 = smoothstep(0.5, 1.0, 1 - f.x), e2 = smoothstep(0.5, 1.0, f.y), e3 = smoothstep(0.5, 1.0, 1 - f.y);
        float sx = (hr - h0) * e0 + (h0 - hl) * e1 + (hr - hl) * 0.15;                          // the edges toward the neighbours, and a little overall slope
        float sy = (hd - h0) * e2 + (h0 - hu) * e3 + (hd - hu) * 0.15;
        float3 g = normalize(n);                                                                  // the surface's own tangents from the screen derivatives
        float3 p2 = cross(dp2, g), p1 = cross(g, dp1);
        float3 T = p2 * du1.x + p1 * du2.x, B = p2 * du1.y + p1 * du2.y;
        float s = rsqrt(max(1e-12, max(dot(T, T), dot(B, B))));
        T *= s; B *= s;
        float k = bump * 3.5;                                                                     // brighter toward +u: the surface tilts away from +u
        n = normalize(g - (T * sx + B * sy) * k);
        float avg = (hr + hl + hd + hu) * 0.25;                                                   // pixels lower than their neighbours (gaps, cracks) sit in shade
        albedo *= 1 - saturate((avg - h0) * 2.5) * 0.35 * saturate(bump);
    }
    float coat = gSurf.y * m.b.y * near;
    if (coat > 0)
    {
        float speck = hash21(floor(tc * 4) + layer * 17.13) - 0.5;                               // 4 x 4 specks in each pixel
        float tile = hash21(c + layer * 3.7) - 0.5;                                               // and each pixel a touch different
        albedo *= 1 + (speck * 0.22 + tile * 0.06) * coat;
    }
}

// fake shine: highlights that are painted on rather than worked out from lights. The surface's direction - in the world
// (so they slide as you turn, like Metroid Prime's arm cannon) or in the camera's view (a "matcap") - picks a spot in a
// shine picture (built in or your own), or lights up under up to three glint lights that only make highlights
float shinePreset(int p, float2 q)   // q: -1..1 across the "ball" (x right, y up)
{
    if (p == 0) return exp(-pow((q.x + 0.38 - q.y * 0.25) * 7, 2)) * smoothstep(-0.3, 0.55, q.y) + exp(-dot(q - float2(0.45, 0.5), q - float2(0.45, 0.5)) * 90) * 0.8;   // a long streak and a small dot
    if (p == 1) return exp(-dot(q - float2(-0.35, 0.45), q - float2(-0.35, 0.45)) * 70);                                                                           // one sharp dot
    if (p == 2) return exp(-pow((q.y - 0.55) * 5, 2)) * 0.75 * saturate(1.2 - abs(q.x));                                                                           // a soft band across the top
    return smoothstep(0.72, 1.0, length(q)) * 0.8;                                                                                                                 // the edges (rim)
}
float3 fakeShine(VSOut i, float3 n)
{
    float3 v = -normalize(i.rel), add = 0;
    float3 nc = float3(dot(n, gCamR.xyz), dot(n, gCamU.xyz), -dot(n, gCamF.xyz));   // the direction in the camera's view (z: toward you)
    if (gFS0.x < 1.5)
    {
        float2 q = gFS0.z > 0.5 ? float2(n.x, n.y) : nc.xy;                            // fixed to the world: its own directions (like Prime) / to the camera
        int p = (int)round(gFSTint.w);
        add = p >= 4 ? gShineTex.SampleLevel(gLinear, q * float2(0.5, -0.5) + 0.5, 0).rgb : shinePreset(p, q).xxx;
    }
    else
    {
        [unroll] for (int k = 0; k < 3; k++)
        {
            if (gGlintCol[k].w < 0.5) continue;
            float3 d = gGlintDir[k].xyz;
            float3 L = normalize(gFS0.z > 0.5 ? d : gCamR.xyz * d.x + gCamU.xyz * d.y - gCamF.xyz * d.z);
            float pw = lerp(6, 900, gGlintDir[k].w * gGlintDir[k].w);
            float3 h = normalize(L + v);
            add += gGlintCol[k].rgb * pow(saturate(dot(n, h)), pw) * (pw + 8) / 60;
        }
    }
    float mask = gFS0.w > 0.5 && i.uvl.z >= 16000 ? dot(gShineMask.Sample(gSamp, i.uvl.xy).rgb, float3(0.333, 0.333, 0.334)) : 1;
    return add * gFSTint.rgb * gFS0.y * mask;
}
// ---------------------------------------------------------------- water light: caustics (the waves gather sunlight into moving bright lines)
Texture2D<float> gWaterMap : register(t43);   // the water's surfaces seen from straight above (depth: how high the top water is at each spot)
float waterTop(float3 rel, out bool has)       // the top water surface's height over this spot (camera-relative y)
{
    has = false;
    if (gWater.z < 0.5) return 0;
    float4 c = mul(float4(rel, 1), gWaterVP); float2 uv = float2(c.x, -c.y) * 0.5 + 0.5;
    if (any(uv <= 0) || any(uv >= 1)) return 0;
    float d = gWaterMap.Load(int3(uv * 512, 0));
    if (d >= 0.99999) return 0;
    has = true; return 299 - d * 699;          // (seen from 300 above the camera, near plane 1, far 700)
}
float2 cauHash(float2 p) { float3 q = frac(float3(p.xyx) * float3(0.1031, 0.1030, 0.0973)); q += dot(q, q.yzx + 33.33); return frac((q.xx + q.yz) * q.zy); }
float causticCells(float2 p, float t)          // 0 on the lines between moving cells, more inside them
{
    p += 0.32 * float2(sin(p.y * 1.3 + t * 0.7), sin(p.x * 1.1 - t * 0.6));   // wobbly, like light through waves
    float2 i = floor(p), f = frac(p); float d1 = 8, d2 = 8;
    [unroll] for (int y = -1; y <= 1; y++) [unroll] for (int x = -1; x <= 1; x++)
    {
        float2 g = float2(x, y), h = cauHash(i + g);
        float2 o = 0.5 + 0.4 * sin(t * (0.55 + h * 0.45) + h * 6.2832);
        float d = length(g + o - f);
        if (d < d1) { d2 = d1; d1 = d; } else if (d < d2) d2 = d;
    }
    return d2 - d1;
}
float causticAt(float2 p, float t, bool high)  // bright lines 0..~1.6
{
    float a = causticCells(p, t), l = pow(saturate(1 - a * 3.2), 4);
    if (high) { float b = causticCells(p * 1.37 + float2(5.3, 2.1), t * 1.21); l = l * 0.75 + pow(saturate(1 - b * 3.2), 4) * 0.55 + l * pow(saturate(1 - b * 2.5), 2) * 0.8; }
    return l * 1.6;
}
float3 refractedSun()                          // the sun's light bent down by the water's surface (steeper, Snell)
{
    float2 h = gSunDir.xz / 1.33; float y = sqrt(saturate(1 - dot(h, h)));
    return float3(h.x, y, h.y);
}
// under the water: how the sun's light here is spread (rgb: 1 = unchanged; brighter lines, darker between);
// above it: the light the waves throw onto walls and undersides near the water (added). pixel: the screen spot
void waterLight(float3 rel, float3 nFlat, float3 n, float2 pixel, out float3 sunMul, out float3 bounced, out float3 ambMul)
{
    sunMul = 1; bounced = 0; ambMul = 1;   // ambMul: the sky's and the lamps' light under the water (caustics in every pool, even out of the sun - like Prime)
    if (gWater.x < 0.5) return;
    float3 q = pixSnap(rel, nFlat);
    bool has; float top = waterTop(q + nFlat * 0.45, has);
    if (!has) return;
    float depth = top - q.y, t = gVolume.z;
    float3 wp = gCamPos.xyz + q;
    float farK = saturate(1 - length(rel) / 96);
    if (depth > 0.01)
    {
        float3 L = gSunDir.y > 0.05 ? refractedSun() : float3(0, 1, 0);
        float2 p = (wp.xz + L.xz / max(L.y, 0.3) * depth) * 0.85;   // where this light came in through the surface
        bool high = gWater.x > 1.5;
        float3 cc;
        if (high) { float2 e = float2(0.045, 0.03) * (1 + depth * 0.15); cc = float3(causticAt(p + e, t, true), causticAt(p, t, true), causticAt(p - e, t, true)); }
        else cc = causticAt(p, t, false).xxx;
        float k = saturate(depth * 3) * exp(-depth * 0.09) * farK * gWater2.z;   // soft right at the surface, fading deeper down
        sunMul = max(lerp(1, 0.55 + cc, k), 0.15);
        ambMul = max(lerp(1, 0.68 + cc * 0.8, k * 0.9), 0.25);
        return;
    }
    if (depth > -4 && gWater.y > 0.5 && gSunDir.y > -0.05)
    {
        float facing = saturate(-n.y) + 0.55 * saturate(1 - abs(nFlat.y));    // undersides most, walls some, tops none
        if (facing <= 0.01) return;
        float3 at = float3(q.x + nFlat.x * 0.5, top, q.z + nFlat.z * 0.5);  // the patch of water below that throws the light
        float lit = shadowAt(at, float3(0, 1, 0), saturate(gSunDir.y), pixel) * cloudShadow(at);
        float2 p = wp.xz * 0.7 + wp.y * 0.35;
        float c = causticAt(p, t * 1.35, false);
        float k = pow(saturate(1 + depth / 4), 2) * facing * lit * saturate(gSunDir.y * 4) * farK * gWater2.z;
        bounced = gSunColor.rgb * c * k * 0.22;
    }
}

// glow animations (src/game/glowanim.cpp: glowCurve - the same curves): how bright a glow is now, 0..1
float glowCurveH(uint k, float t)
{
    const float TAU = 6.2831853;
    if (k == 1) return 0.5 + 0.5 * sin(t * TAU * 0.3);
    if (k == 2) return 0.5 + 0.5 * sin(t * TAU * 1.2);
    if (k == 3) return frac(t * 0.8) < 0.5 ? 1 : 0;
    if (k == 4) { float p = frac(t * 0.5); return (p < 0.06 || (p > 0.14 && p < 0.2)) ? 1 : 0; }
    if (k == 5) { float q = sin(t * 1.7) + sin(t * 4.3 + 2) + sin(t * 9.1); return q > 1.6 ? 0 : (q > 1.3 ? 0.45 : 1); }
    if (k == 6) return saturate(0.72 + 0.14 * sin(t * 11.3) + 0.09 * sin(t * 23.7 + 1.3) + 0.05 * sin(t * 41.1));
    if (k == 7) return frac(t * 3) < 0.12 ? 1 : 0;
    if (k == 8) { float p = frac(t * 1.1); float a = (p - 0.06) / 0.035, b = (p - 0.24) / 0.04; return min(1, exp(-a * a) + 0.7 * exp(-b * b)); }
    if (k == 9) return 0;
    return 1;
}
StructuredBuffer<float4> gFlick : register(t55);   // flickering lamp blocks near you (the Flicker tool): [0].x how many; then xyz the block (as gCamPos counts it), w how bright now
float flickOf(float3 wpos, float3 nf)
{
    uint n = (uint)gFlick[0].x; if (n == 0) return 1;
    int3 b = (int3)floor(wpos - nf * 0.01);
    [loop] for (uint k = 1; k <= min(n, 32u); k++) { float4 f = gFlick[k]; if (all(int3(round(f.xyz)) == b)) return f.w; }
    return 1;
}
float glowAnimOf(float4 c, float3 wpos, float3 nf)   // a texture's animation (its material: c.y kind (+32: out of step), c.z speed, c.w how dim at its lowest)
{
    uint code = (uint)round(c.y); uint k = code & 31; if (k == 0) return 1;
    float t = gBlocks.w * max(0.01, c.z);
    if (code & 32) { int3 b = (int3)floor(wpos - nf * 0.01); uint h = ((uint)b.x * 73856093u) ^ ((uint)b.y * 19349663u) ^ ((uint)b.z * 83492791u); t += (h % 1000u) * 0.137; }   // (each block at its own moment)
    return c.w + (1 - c.w) * glowCurveH(k, t);
}

float3 lightBlock(VSOut i, float3 albedo, bool front, out float3 n, out float shine, out float3 indirect)
{
    n = front ? i.n : -i.n;
    float3 nFlat = n;                                                                             // the face itself, before the generated bumps
    float3 albedo0 = albedo;                                                                      // the texture's own colour: what glows is decided by it (rain and the bumps' shade darken the rest, never the glow)
    TexMat m = (TexMat)0; m.b = float4(1, 1, 0, 0);
    if (i.uvl.z < 16000) m = gMats[(uint)round(i.uvl.z)]; else { m.a = gMM0; m.b = gMM1; }
    int ls = lightStyle();
    if ((gSurf.x > 0 || gSurf.y > 0) && dot(i.rel, i.rel) < 4096 && ls < 2) surfaceDetail(i, n, albedo, m);   // (PRIME, HUNTERS: smooth, painted - no bumpy pixels)   // (past 64 blocks the bumps are smaller than a pixel: skipped)
    if (gSurf.z < 0.5) { m.a = 0; }                                                               // materials off: plain
    // weather on surfaces: snow settles on tops open to the sky, rain makes things darker and shiny
    float open = (gWeather.w > 0.01 || gWeather2.x > 0.01) ? rainReaches(i.rel, nFlat) : 0;
    float snowy = gWeather2.x * open * smoothstep(0.35, 0.85, nFlat.y);
    albedo = lerp(albedo, float3(0.92, 0.95, 1.0), snowy * 0.95);
    float wet = gWeather.w * open * (1 - snowy);
    albedo *= lerp(1, 0.55, wet);
    n = normalize(lerp(n, nFlat, saturate(snowy + wet * 0.12)));                                  // snow fills the little dents; rain only wets them (a film: the bumps stay, and shine) - only a puddle covers them
    float puddle = 0;
    if (gWet2.x > 0.01 && wet > 0.5 && nFlat.y > 0.7)   // puddles: water gathers in patches that spread in a long rain (from the noise's low spots out) and shrink as they dry
    {   // (on flat and gently sloping ground, fading out by 30 degrees: smooth ground's triangles each tilt a little differently - a hard
        //  "only dead flat" rule put puddles on some triangles and not their neighbours, in triangle shapes)
        // water gathers where the ground is lower than around it (the "what is above" map knows the heights around): dips first, flat ground
        // only in a few patches (a little noise: its small unevenness), never on bumps and hilltops. (It was the noise alone on anything flat:
        // after a long rain half of every flat spot was a mirror of the misty sky - pale smears, and rings round gentle smooth hills where
        // their tops and feet were flat and their sides weren't)
        float2 wp = (gCamPos.xyz + i.rel).xz;
        float pm = rnoise(wp * 0.16) * 0.7 + rnoise(wp * 0.53 + 3.1) * 0.3;
        float around = 0, nAround = 0;
        [unroll] for (int k = 0; k < 12; k++) {
            float a = k < 8 ? k * 0.7854 : (k - 8) * 1.5708 + 0.3927, r = k < 8 ? 2.0 : 4.0;   // (8 around at 2 blocks, 4 at 4)
            bool kn; float g = groundBelow(i.rel + float3(cos(a) * r, 0, sin(a) * r), kn);
            if (kn) { around += clamp(g - i.rel.y, -1.5, 1.0); nAround += 1; }   // (a wall or tree beside it: a little higher, not a deep "dip"; a drop: not all of it)
        }
        float dip = nAround > 0 ? around / nAround : 0;                                       // blocks: how much higher the ground around is
        float score = dip + (pm - 0.5) * 0.25, th = 0.3 - gWet2.x * 0.25;                     // (a long rain: from the deepest dips outward)
        puddle = smoothstep(th, th + 0.1, score) * saturate((wet - 0.5) * 4) * smoothstep(0.7, 0.85, nFlat.y);   // (the dip already keeps them off slopes; a tight cut by
                                                                                                                       //  steepness gave faceted ground's puddles triangle edges)
        albedo *= lerp(1, 0.6, puddle);
        n = normalize(lerp(n, nFlat, puddle));
    }
    sPuddle = puddle; sWet = wet;
    if (gWeather.x > 0.02 && wet > 0.2 && nFlat.y > 0.9)                                          // raining on wet tops: drops land in the film of water
    {
        float2 rip = rainRipples((gCamPos.xyz + i.rel).xz, gVolume.z) * saturate(gWeather.x * 1.5) * saturate((wet - 0.2) * 2) * saturate(1 - length(i.rel) / 40) * (1 + puddle * 0.8);
        n = normalize(n + float3(rip.x, 0, rip.y));
    }
    float ndl = saturate(dot(n, gSunDir.xyz));
    float ndlFlat = saturate(dot(nFlat, gSunDir.xyz));                                            // shadows ask with the flat face: the bumps would push each pixel's test
    float sh = 0; if (ndlFlat > 0) sh = shadowAt(i.rel, nFlat, ndlFlat, i.pos.xy) * cloudShadow(i.rel); // a different way and the face would shadow itself in stripes
    float skyV = skyVis(i.rel, nFlat);                                 // true darkness: no sky light where the sky is not
    if (ls == 2) { ndl = saturate((dot(n, gSunDir.xyz) + 0.3) / 1.3); ndl *= ndl; sh = lerp(0.3, 1, sh) * (ndlFlat > 0 || dot(nFlat, gSunDir.xyz) > -0.3 ? 1 : 0); }   // PRIME: light wraps softly round things, shadows never black
    if (ls == 3) { float d = dot(n, gSunDir.xyz); ndl = d > 0.45 ? 1 : d > 0.05 ? 0.55 : 0; sh = (ndlFlat > 0 ? shadowAt(i.rel, nFlat, max(ndlFlat, 0.2), i.pos.xy) : 1) * step(0.5, skyV); }   // HUNTERS: three steps; only characters cast shadows, roofs keep the sun out
    {   // past the sun's shadow maps (or with shadows off) the roofs map keeps the sun out of caves
        float farOut = gSunDir.w < 0.5 ? 1 : saturate((length(i.rel) - gCascR.w * 0.92) / max(gCascR.w * 0.08, 1));
        sh *= lerp(1, skyV, farOut);
    }
    float sky = 0.55 + 0.45 * n.y;                                     // more sky light on top than on the sides
    float3 ambientNow = gAmbient.rgb * sky * skyV;
    if (gProbeP.x > 0.5)   // light probes: the light really arriving here (bounced, lamps, glowing things - not through walls)
    {
        float pw; float3 pl = probeLight(i.rel + nFlat * 0.05, nFlat, true, pw);
        ambientNow = lerp(ambientNow, pl, saturate(pw * 3));
    }
    float3 sunC = gSunColor.rgb, bounced = 0, ambMul = 1;
    if (gWater.x > 0.5) { float3 sm; waterLight(i.rel, nFlat, n, i.pos.xy, sm, bounced, ambMul); sunC *= sm; }   // caustics under water, their reflection above
    {   // (a slab's or slope's own face: the block of air in front of it may be its own block - then the next one out)
        float4 amb = ambAt(i.rel + nFlat * 0.5, n); if (amb.a <= 0 && dot(amb.rgb, 1) <= 0) amb = ambAt(i.rel + nFlat * 1.3, n);
        ambientNow = ambientNow * (1 - amb.a) + amb.rgb;
    }   // an ambient light's room: its own light from each direction
    float aoK = ls == 2 ? lerp(i.ao, 1, 0.45) : ls == 3 ? lerp(i.ao, 1, 0.3) : i.ao;   // (PRIME, HUNTERS: softer corners)
    if (ls == 2) ambientNow *= 1.2;                                                                 // PRIME: the room's own colour carries the mood
    float3 light = sunC * ndl * sh + ambientNow * aoK * ambMul + bounced;
    light += lavaGlow(i.rel + nFlat * 0.02, nFlat) * lerp(0.5, 1, i.ao) * ambMul;   // lava nearby lights it
    light = max(light, gMinLight.rgb * sky * i.ao * (1 - skyV));                                   // closed spaces: never darker than the world's minimum
    float lamp = max(i.lamp.r, max(i.lamp.g, i.lamp.b));
    float3 hue = lamp > 0 ? i.lamp.rgb / lamp : 0;                                                   // the colour of the lamps nearby
    if (ls == 3) { float lq = floor(lamp * 10 + 0.5) / 10; light += hue * (pow(lq, 1.7) * 2.2) * gExtra.w * lerp(0.7, 1, i.ao) * ambMul; }   // HUNTERS: the lamps' light from block to block is all there is (bright, a little stepped)
    else light += hue * (pow(lamp, 3.2) * 0.9) * gExtra.w * lerp(0.5, 1, i.ao) * ambMul;
    float metal = saturate(m.a.y) * saturate(max(saturate(m.a.x), i.mat.x) * 4);   // (metal only shows when it is shiny at all: matt metal is just its colour)
    float dShine = max(max(max(saturate(m.a.x), i.mat.x), wet * 0.9), puddle);                                  // how shiny for the lights' highlights (wet streets!)
    float3 dSpec;
    sFlatN = nFlat;
    float3 dyn = dynLightsSpec(i.rel, n, -normalize(i.rel), lerp(10, 380, dShine * dShine), gOffset.w < 0.5, dSpec) * lerp(0.6, 1, i.ao) * ambMul;
    sFlatN = 0;   // placed lights, strips, glowing emitters, shots
    if (gCook.y > 0.5 && gOffset.w > 0.5) dyn += cookLight(i.rel, nFlat, n) * lerp(0.6, 1, i.ao) * ambMul;   // the cooked world: the lamps' baked light, far away
    float3 c = albedo * (light + dyn) * (1 - (ls == 1 ? 0.96 : 0.75) * metal);                    // metal: little plain colour (UE: none - metal only reflects) ...
    c += dSpec * lerp(float3(0.04, 0.04, 0.04) + 0.5 * dShine, albedo * 1.4, metal) * max(dShine, 0.12);   // the lights' highlights
    if (gFS0.x > 0.5 && gOffset.w < 0.5) c += fakeShine(i, n);                                    // fake shine (models): painted-on glints, like Prime's arm cannon
    indirect = albedo * (light - sunC * ndl * sh) * (1 - 0.75 * metal);
    float3 v0 = -normalize(i.rel);
    float mshine = saturate(m.a.x);
    if (ls == 1)   // UE: physically based - GGX highlights (rough: wide and soft, polished: small and sharp), Fresnel on everything
    {
        float rough = clamp(1 - max(mshine, wet * 0.85), 0.06, 1), a2 = rough * rough * rough * rough;
        float3 hv = normalize(gSunDir.xyz + v0);
        float nh = saturate(dot(n, hv)), nv = saturate(dot(n, v0)) + 1e-4, vh = saturate(dot(v0, hv)), nl = saturate(dot(n, gSunDir.xyz));
        float D = a2 / (3.14159 * pow(nh * nh * (a2 - 1) + 1, 2)), k = (rough + 1) * (rough + 1) / 8;
        float G = (nl / (nl * (1 - k) + k)) * (nv / (nv * (1 - k) + k));
        float3 F0 = lerp(float3(0.04, 0.04, 0.04), albedo, metal), F = F0 + (1 - F0) * pow(1 - vh, 5);
        c *= 1 - F * (1 - metal) * 0.5;                                                           // (what is reflected isn't also scattered)
        c += gSunColor.rgb * sh * D * G * F / max(4 * nv, 1e-3);
        float3 Fv = F0 + (1 - F0) * pow(1 - nv, 5) * (1 - rough);                                  // the sky in everything at grazing angles (a sheen, less the rougher)
        if (max(max(i.mat.x, mshine), wet * 0.25) < 0.02) c += skyColor(reflect(-v0, n)) * Fv * (1 - rough * 0.7) * skyV * lerp(0.4, 1, i.ao) * 0.6;
    }
    else if ((mshine > 0.01 || metal > 0.01) && ls != 3)                                           // ... and the sun as a highlight, in its own colour for metal (PRIME: metal only; HUNTERS: none)
    {
        float3 hv = normalize(gSunDir.xyz + v0);
        float pw = lerp(12, 500, mshine * mshine);
        float spec = pow(saturate(dot(n, hv)), pw) * (pw + 8) / 60;
        float3 specCol = lerp(float3(0.04, 0.04, 0.04) + 0.3 * mshine, albedo * 1.4, metal);
        c += gSunColor.rgb * sh * ndl * spec * specCol * max(mshine, 0.35) * (ls == 2 ? metal : 1);
    }
    float3 gTint = glowTint(i.uvl.z < 16000 ? m.b.w : 0);                                        // a glowing face's colour (white: its own)
    float gAnim = i.uvl.z < 16000 ? glowAnimOf(m.c, gCamPos.xyz + i.rel, nFlat) : 1;              // pulsing, blinking ... (models: done by the app)
    if (i.uvl.z < 16000 && (i.lamp.a > 0.5 || m.a.z > 0 || m.b.z > 0)) gAnim *= flickOf(gCamPos.xyz + i.rel, nFlat);   // a lamp block marked to flicker
    m.a.z *= gAnim; m.b.z *= gAnim;
    if (m.a.z > 0)                                                                                // glowing pixels (the bright ones, if set)
    {
        float lum = sqrt(lumOf(albedo0));
        float e = m.a.z * smoothstep(m.a.w, m.a.w + 0.08, lum);
        c += albedo0 * gTint * e * (ls == 2 ? 4.8 : 3.0);   // (PRIME: glowing things really glow)
    }
    if (m.b.z > 0)                                                                                // its emission map: what glows, in its own colours
    {
        float3 em = i.uvl.z < 16000 ? gEmitTex.Sample(gSamp, i.uvl).rgb : gMeshEmit.Sample(gSamp, i.uvl.xy).rgb;
        c += em * gTint * m.b.z * (ls == 2 ? 4.0 : 2.5);
    }
    if (i.uvl.z > 16000 && gMM1.w < 0)                                                            // burning up from the inside: dark red, orange, nearly white; black where it is about to go
    {
        float far = -gMM1.w, g = saturate(far), gone = far > 1 ? saturate(1 - lumenLeft(i.uvl) / 0.2) : 0, lum = lumOf(albedo0);
        float3 fire = lerp(float3(0.9, 0.05, 0.01), float3(2.3, 0.42, 0.035), g * g) * (0.35 + 1.3 * lum) + float3(1.2, 0.55, 0.12) * pow(saturate(g), 6) * lum * lum; fire = lerp(fire, float3(2.9, 0.50, 0.03), gone);
        c = lerp(c, fire, saturate(g * 1.15)); indirect *= 1 - g; m.a.xy *= 1 - g; mshine *= 1 - g; metal *= 1 - g;
    }
    if (i.uvl.z > 16000 && gMM1.w > 0)                                                            // turning into light: white, gold where it is about to go
    {
        float gone = gMM1.w > 1 ? saturate(1 - lumenLeft(i.uvl) / 0.22) : 0, g = saturate(gMM1.w);
        c = lerp(c, lerp(float3(1, 0.96, 0.88) * (1.7 + 0.5 * lumOf(albedo0)), float3(1, 0.5, 0.09) * 2.2, gone), g); indirect *= 1 - g; m.a.xy *= 1 - g; mshine *= 1 - g; metal *= 1 - g;
    }
    if (i.lamp.a > 0.5)                                                                               // the lamp itself glows in its colour
    {
        c = (dot(albedo0, float3(0.2126, 0.7152, 0.0722)) * hue * 0.85 + albedo0 * hue * 0.3) * 3.2 * gExtra.w * gAnim;
        indirect = 0;                                                                                 // glowing things are never shaded
    }
    float3 v = -normalize(i.rel);
    n = normalize(lerp(nFlat, n, 0.15));                                                          // reflections see a much calmer surface (else every pixel mirrors something else: noisy streaks)
    shine = max(max(max(i.mat.x, mshine), wet * lerp(0.08, 0.3, saturate(n.y) * saturate(n.y))), puddle * 0.6);   // (puddles 0.92 / wet ground 0.5 made the reflection pass add
                                                                                                                       //  more of the sky than it took of the ground: puddles brighter than the sky itself, white smears; wet fields pale)    // wet ground shines; a puddle mirrors (wet walls only a little: at a low angle they mirrored the misty sky in pale smudges)
    if (i.mat.y > 0.5) { shine = 1; c *= 0.15; indirect *= 0.15; }    // a mirror is (almost) only its reflection
    if (gRefl.x < 0.9 && shine > 0.01)   // reflections off, or only on water (0.75): just a little of the sky mirrored
    {
        float fr = 0.04 + 0.96 * pow(1 - saturate(dot(n, v)), 5);
        c += skyColor(reflect(-v, n)) * fr * shine * 0.9 * lerp(float3(1, 1, 1), albedo * 1.5, metal) * skyV;
    }
    if (metal > 0.01)   // metal mirrors its surroundings in its own colour even when not polished (the sky here; reflections add the rest)
    {
        float3 rv = reflect(-v, n);
        c += skyColor(rv) * albedo * metal * (0.35 + 0.65 * saturate(m.a.x)) * lerp(0.35, 1.0, i.ao) * (gRefl.x < 0.9 ? 1.0 : 0.6) * skyV;
    }
    float d = length(i.rel);
    float f = saturate((d - gFogRange.x) / max(gFogRange.y - gFogRange.x, 1));
    f *= 1 - 0.55 * saturate(gAxisX.w);   // (an enemy: the haze never swallows him)
    if (ls == 3) f = floor(f * 7 + 0.5) / 7;                                                       // HUNTERS: the DS's banded fog
    indirect *= 1 - f * f;
    return lerp(c, skyColor(normalize(i.rel)) * max(skyV, gOcc.y), f * f);   // in a cave the distance fades to dark, not to the sky
}

// lava: plates of cooled, dark crust drifting on it, glowing where they break apart - white hot in the wide cracks, dull red beside them - and
// open where it wells up. In the blocks' pixel grid; falls run down in streaks; hot where it meets blocks
float3 lavaHeat(float h) { h = clamp(h, 0, 1.25); return float3(2.5 * pow(h, 2.0), 1.35 * pow(h, 4.2), 0.42 * pow(h, 8)); }   // how something glows: red, orange, yellow, nearly white
float3 lavaColor(float3 rel, float3 n, float rim)
{
    float3 wp = gCamPos.xyz + rel; float t = gVolume.z, d = length(rel);
    bool side = abs(n.y) < 0.5;
    float2 p = side ? float2(abs(n.x) > 0.5 ? wp.z : wp.x, wp.y) : wp.xz;
    p = (floor(p * 16) + 0.5) / 16;                                                   // the blocks' pixel grid: sharp, like the textures
    float2 q = side ? float2(p.x * 1.5, p.y * 0.4 + t * 0.5) : p + float2(t * 0.035, t * 0.022);
    float2 w = float2(gNoise.SampleLevel(gLinear, float3(q * 0.05 + float2(0.3, 0), 0.13), 0).x, gNoise.SampleLevel(gLinear, float3(q * 0.05 + float2(0, 0.4), 0.57), 0).x) - 0.5;
    float2 f = float2(gNoise.SampleLevel(gLinear, float3(q * 0.21, 0.31), 0).x, gNoise.SampleLevel(gLinear, float3(q * 0.21 + float2(0.5, 0), 0.77), 0).x) - 0.5;
    float2 c = q + w * 2.2 + f * 0.55;                                                // (bent: no neat honeycomb)
    float dim = saturate((d - 20) / 70);                                              // (far away the fine cracks would only flicker: they melt into a dull glow)
    float big = causticCells(c * 0.42, t * 0.12), fine = causticCells(c * 1.25 + float2(5, 0), t * 0.16);   // 0 on the lines between the plates
    float flow = smoothstep(0.5, 0.85, gNoise.SampleLevel(gLinear, float3(q * 0.028 + float2(t * 0.0015, 0), 0.2 + t * 0.003), 0).x);   // where it wells up
    if (side) flow = 0.35 + 0.65 * flow;
    float crack = exp(-big / (0.035 + 0.12 * flow + dim * 0.05)), vein = exp(-fine / (0.035 + 0.10 * flow)) * (0.42 + 0.5 * flow) * (1 - dim);
    float rock = gNoise.SampleLevel(gLinear, float3(p * 0.33, 0.9), 0).x * 0.6 + gNoise.SampleLevel(gLinear, float3(q * 0.11, 0.45), 0).x * 0.4;
    float h = max(crack, vein) * (0.9 + 0.1 * sin(t * 0.8 + w.x * 20)) + flow * 0.24;
    h *= 1 - 0.25 * (rock - 0.4);
    h = max(h, exp(-min(big, fine * 1.6) / 0.16) * 0.16 + 0.03 + dim * 0.08);         // beside a crack the crust still glows a dull red
    h = max(h, saturate(rim) * 0.95);                                                 // where it meets blocks
    float3 crust = float3(1, 0.88, 0.82) * (0.02 + 0.06 * smoothstep(0.3, 0.75, rock)) * (0.25 + gAmbient.rgb * 0.6 + gSunColor.rgb * saturate(gSunDir.y) * 0.15);
    return lavaHeat(h) + crust * (1 - saturate(h * 1.6));
}

// ---------------------------------------------------------------- connected textures: near an edge, a face takes its neighbour's texture
// in its own pixels - a jagged line (the same on both faces: from where it is in the world) and a few speckles. The mesher says which
// neighbours creep over this face (VSOut.conn, see connInfo in mesher.h)
uint hashU(uint4 p) { uint h = p.x * 0x8da6b343u ^ p.y * 0xd8163841u ^ p.z * 0xcb1ab31fu ^ p.w * 0x165667b1u; h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15; return h; }
float hash01(int4 p) { return (hashU(uint4(p)) & 0xFFFFFF) / 16777216.0; }
float3 connectUV(VSOut i)
{
    uint modes = i.conn.z & 255;
    if (modes == 0 || gBlocks.x < 0.5 || i.uvl.z > 16000) return i.uvl;
    uint tw, th, te; gTex.GetDimensions(tw, th, te); float S = tw;
    float3 an = abs(i.n); int a = an.x > an.y && an.x > an.z ? 0 : an.y > an.z ? 1 : 2;
    float3 nf = a == 0 ? float3(sign(i.n.x), 0, 0) : a == 1 ? float3(0, sign(i.n.y), 0) : float3(0, 0, sign(i.n.z));
    int ua = (a + 1) % 3, va = (a + 2) % 3;
    float3 W = i.rel + gCamPos.xyz, inside = W - nf * 0.002; int3 cell = int3(floor(inside));
    float3 l = inside - cell;
    float lu = ua == 0 ? l.x : ua == 1 ? l.y : l.z, lv = va == 0 ? l.x : va == 1 ? l.y : l.z;
    float wu = ua == 0 ? W.x : ua == 1 ? W.y : W.z, wv = va == 0 ? W.x : va == 1 ? W.y : W.z;
    int cu = ua == 0 ? cell.x : ua == 1 ? cell.y : cell.z, cv = va == 0 ? cell.x : va == 1 ? cell.y : cell.z;
    int plane = (int)round(a == 0 ? W.x : a == 1 ? W.y : W.z), fk = a * 2 + (dot(nf, 1) > 0 ? 0 : 1);
    float pu = floor(lu * S), pv = floor(lv * S);
    float dist[4] = { pu + 0.5, S - pu - 0.5, pv + 0.5, S - pv - 0.5 };       // pixels to each edge
    int2 wp = int2(floor(wu * S), floor(wv * S));                              // this pixel in the world (for its speckle)
    float speck = (hash01(int4(wp, plane, fk + 97)) - 0.5) * 1.7;
    int best = -1; float bestScore = 0;
    [unroll] for (int e = 0; e < 4; e++)
    {
        uint m = (modes >> (e * 2)) & 3; if (m == 0) continue;
        float w = ((i.conn.z >> (8 + e * 3)) & 7) + 1;
        int along = e < 2 ? wp.y : wp.x, edgeLine = (e < 2 ? cu : cv) + (e & 1);
        float n = hash01(int4(along, edgeLine, plane, fk * 2 + (e < 2 ? 0 : 1))) * 0.35 + hash01(int4(floor(along / 3.0), edgeLine, plane, fk * 2 + (e < 2 ? 0 : 1) + 40)) * 0.65;   // jagged, in little runs
        float amount = m == 2 ? max(0, ((e & 1) ? 1 : -1) * (n * 2 - 1)) * w * 1.3    // both creep: the edgeLine wanders into one side or the other (the same answer from both faces)
                              : (0.3 + 0.7 * n) * w;                                    // only the neighbour creeps
        float score = amount - (dist[e] + speck);
        if (score > bestScore) { bestScore = score; best = e; }
    }
    if (best < 0) return i.uvl;
    uint layer = ((best < 2 ? i.conn.x : i.conn.y) >> ((best & 1) * 16)) & 0xFFFF;
    return float3(i.uvl.xy, layer);
}

// an overlay: a texture laid over the face (grass over a dirt side), never turned - the face below's turns and mirroring undone for it
float4 withOverlay(float4 t, VSOut i)
{
    uint L = i.over & 0xFFFF; if (L == 0 || i.uvl.z > 16000) return t;
    if ((i.over >> 21) & 1)   // smooth ground: its top texture over its plain one by how flat the surface is here (grass on the flats, dirt on the steep)
    {
        float4 top = gTex.Sample(gSamp, float3(i.uvl.xy, L));
        return lerp(t, top, smoothstep(0.42, 0.74, normalize(i.n).y));
    }
    float2 uv = i.uvl.xy; uint k = (i.over >> 16) & 3;
    [unroll] for (uint q = 0; q < 3; q++) if (q < k) uv = float2(uv.y, 1 - uv.x);   // (back by the quarter turns)
    if ((i.over >> 18) & 1) uv.x = 1 - uv.x;
    uint hand = (i.over >> 19) & 3;   // turned by hand (Ctrl+R on the placed block)
    [unroll] for (uint r = 0; r < 3; r++) if (r < hand) uv = float2(1 - uv.y, uv.x);
    float4 o = gTex.Sample(gSamp, float3(uv, L));
    return float4(lerp(t.rgb, o.rgb, o.a), max(t.a, o.a));
}

PSOut PS_Opaque(VSOut i, bool front : SV_IsFrontFace)
{
    fadeClip(i.fade, i.pos.xy);
    i.uvl = connectUV(i);
    float4 t = withOverlay(albedoAt(i.uvl), i);
    PSOut o; float3 n; float sh;
    o.indirect = 0;
    o.albedo = float4(t.rgb, i.uvl.z < 16000 ? gMats[(uint)round(i.uvl.z)].c.x : 0);
    if (i.mat.z >= 0) o.albedo.a = i.mat.z;   // (the block's own roughness)   // a: how rough (blurry reflections)
    if (i.kind > 3.5) { o.color = float4(lavaColor(i.rel, i.n, 1 - i.ao), 1); o.surface = float4(i.n * 0.5 + 0.5, 0); o.albedo = 0; return o; }
    float3 ind;
    o.color = float4(hdrSafe(lightBlock(i, t.rgb, front, n, sh, ind)), 1);
    o.surface = float4(n * 0.5 + 0.5, i.mat.y > 0.5 ? 1 : min(sh, 0.98));   // 1 = mirror
    o.indirect = float4(ind, 0);
    o.albedo.a = max(o.albedo.a, 0.3 * sWet);           // (wet: a thin film on a rough surface - a soft reflection, not glass)
    o.albedo.a = lerp(o.albedo.a, 0.1, sPuddle);         // (a puddle: clearer, still a little soft - rain stirs it)
    return o;
}

PSOut PS_Cutout(VSOut i, bool front : SV_IsFrontFace)
{
    fadeClip(i.fade, i.pos.xy);
    float4 t = withOverlay(albedoAt(i.uvl), i);
    clip(min(t.a - 0.5, lumenLeft(i.uvl)));
    PSOut o; float3 n; float sh; float3 ind;
    o.albedo = float4(t.rgb, i.uvl.z < 16000 ? gMats[(uint)round(i.uvl.z)].c.x : 0);
    if (i.mat.z >= 0) o.albedo.a = i.mat.z;   // (the block's own roughness)
    o.color = float4(hdrSafe(lightBlock(i, t.rgb, front, n, sh, ind)), 1);
    o.surface = float4(n * 0.5 + 0.5, i.mat.y > 0.5 ? 1 : min(sh, 0.98));
    o.indirect = float4(ind, 0);
    return o;
}

// leaves, glass and other see-through blocks in the depth-only pass: only their holes (so the lit pass after it shades each pixel once,
// not once for every leaf behind another - in a forest that was many layers of full lighting)
void PS_CutoutDepth(VSOut i) { fadeClip(i.fade, i.pos.xy); clip(min(withOverlay(albedoAt(i.uvl), i).a - 0.5, lumenLeft(i.uvl))); }
void PS_FadeDepth(VSOut i) { fadeClip(i.fade, i.pos.xy); }   // (the solid depth pass, for the few chunks / far groups fading this moment)

// the see-through preview of the block you are about to place
float4 PS_Ghost(VSOut i) : SV_Target
{
    float4 t = albedoAt(i.uvl);
    clip(t.a - 0.5);
    float3 c = t.rgb * (gAmbient.rgb + gSunColor.rgb * 0.3) * 1.2;
    if (gOffset.w > 1.5) return float4(lerp(c, float3(1.0, 0.12, 0.08), 0.65), 0.55);   // build modes: blocks about to be broken
    return float4(c, 0.5);
}

// ---------------------------------------------------------------- shadow map
struct ShOut { float4 pos : SV_Position; float3 uvl : TEXCOORD0; };
ShOut VS_Shadow(VSIn i)
{
    float layer; float3 p = sway(MESH_REL(i), i.layer, i.uv.y, layer);
    ShOut o; o.pos = mul(float4(p, 1), gShadowVP); o.uvl = float3(i.uv, layer); return o;
}
void PS_ShadowCutout(ShOut i) { clip(min(albedoAt(i.uvl).a - 0.5, lumenLeft(i.uvl))); }
ShOut VS_WaterMap(VSIn i)   // the water map: only the water's tops, seen from straight above
{
    ShOut o; o.pos = mul(float4(MESH_REL(i), 1), gWaterVP); o.uvl = float3(i.uv, 0);
    if (abs(floor(i.layer / 16384) - 3) > 0.5 || unpackNormal(i.normal).y < 0.5) o.pos = float4(-5, -5, 0.5, 1);   // (anything else: a point off the map)
    return o;
}
ShOut VS_SkyMap(VSIn i)
{
    float layer; float3 p = sway(MESH_REL(i), i.layer, i.uv.y, layer);
    ShOut o; o.pos = mul(float4(p, 1), gSkyVP); o.uvl = float3(i.uv, layer); return o;
}

// ---------------------------------------------------------------- rain and snow: thousands of drops in a box that moves with you
float3 hash3u(uint n)
{
    n = (n << 13U) ^ n; n = n * (n * n * 15731U + 789221U) + 1376312589U;
    uint3 k = uint3(n, n * 16807U, n * 48271U);
    return float3(k & 0x7fffffffU) / 2147483647.0;
}
static const uint kMaxDrops = 14000;
struct RainOut { float4 pos : SV_Position; float2 uv : TEXCOORD0; float3 rel : TEXCOORD1; float fade : TEXCOORD2; float kind : TEXCOORD3; };
// kind: 0 rain, 1 snow, 2 dust, 3 embers / spores (rise and glow), 4 ice sparkles
RainOut particle(uint id, float kind, float amount, uint salt)
{
    RainOut o = (RainOut)0;
    uint drop = id / 6, c = id % 6;
    if (drop >= (uint)(amount * kMaxDrops)) { o.pos = float4(0, 0, -1, 1); return o; }
    float3 h = hash3u(drop * 3 + salt);
    if (kind > 7.5)   // the dark zones' squares (Lorey's concept): each starts on the ground around you and rises a few blocks, fading in and out
    {
        static const float2 q8[6] = { float2(0, 0), float2(1, 0), float2(1, 1), float2(0, 0), float2(1, 1), float2(0, 1) };
        float t = gPrecip.x, span = 3.5 + h.z * 4.5, speed = 0.3 + h.x * 0.35;
        float2 xz = (frac((h.xy * 36 * 7 - gCamPos.xz) / 36) - 0.5) * 36;                     // (a 36-block square around you, staying put in the world)
        xz += float2(sin(t * 0.7 + h.z * 40), cos(t * 0.6 + h.y * 40)) * 0.25;                // (a slight sway, no wind)
        bool known; float g = groundBelow(float3(xz.x, 0, xz.y), known); if (!known || g > 4) g = -1.7;   // (not known, or a roof or treetop over you: from about your feet - they rose on top of it, unseen)
        float life = frac(t * speed / span + h.y), y = g + life * span;
        float3 rel = float3(xz.x, y, xz.y);
        // Twilight Princess's twilight squares: flat tiles tumbling slowly in 3D (seen tilted, sometimes edge-on), different sizes
        float2 k = q8[c]; float dist = length(rel), size = 0.06 + h.z * h.z * 0.16 + dist * 0.0008;
        float ph = t * (0.4 + h.x * 0.5) + h.y * 40, th = t * (0.3 + h.z * 0.4) + h.x * 30;
        float3 n = float3(cos(th) * sin(ph), sin(th), cos(th) * cos(ph));
        float3 u = normalize(cross(n, abs(n.y) < 0.9 ? float3(0, 1, 0) : float3(1, 0, 0))), v = cross(n, u);
        o.pos = mul(float4(rel + (u * (k.x - 0.5) + v * (k.y - 0.5)) * size, 1), gViewProj);
        o.uv = k; o.rel = rel; o.kind = 8 + frac(h.z * 7.13) * 0.4;
        o.fade = saturate(life / 0.12) * saturate((1 - life) / 0.4) * saturate(dist - 0.8) * saturate((22 - dist) / 8);   // (near you: far off they'd be snow)
        return o;
    }
    float3 box = float3(36, 30, 36);
    float t = gPrecip.x;
    float2 wind = float2(1, 0.45) * gWeather2.z * gRainX.w;                        // (gusts: the wind comes in waves)
    float3 vel;
    if (kind < 0.5) vel = float3(wind.x * 4.0, -(15 + h.x * 5), wind.y * 4.0);
    else if (kind < 1.5) vel = float3(wind.x * 2.5, -(1.6 + h.x * 0.8), wind.y * 2.5);
    else if (kind < 2.5) vel = float3(wind.x * 3.0 + 0.6, -(0.15 + h.x * 0.2), wind.y * 3.0 + 0.2);
    else if (kind < 3.5) vel = float3(wind.x * 0.8, 0.5 + h.x * 0.7, wind.y * 0.8);
    else if (kind > 7.5) vel = float3(0, 0.3 + h.x * 0.35, 0);   // black flakes: up, slowly, no wind (the dark zones are still)
    else vel = float3(wind.x * 0.6, -(0.1 + h.x * 0.15), wind.y * 0.6);
    float3 p = h * box * 7 + (vel - float3(wind.x, 0, wind.y) * (kind < 2.5 ? 3.0 : kind < 3.5 ? 0.8 : 0.6)) * t
             + float3(gPrecip.y, 0, gPrecip.z) * (kind < 2.5 ? 3.0 : kind < 3.5 ? 0.8 : 0.6);   // (the wind's part: added up as it went)
    if (kind > 0.5) p.xz += float2(sin(t * 1.3 + h.y * 40), cos(t * 1.1 + h.z * 40)) * (kind > 2.5 ? 0.9 : 0.6);   // drifting
    float3 rel = (frac((p - gCamPos.xyz) / box) - 0.5) * box;
    static const float2 q[6] = { float2(0, 0), float2(1, 0), float2(1, 1), float2(0, 0), float2(1, 1), float2(0, 1) };
    float2 k = q[c];
    float dist = length(rel);
    float size = kind < 1.5 ? 0.07 : kind < 2.5 ? 0.035 : kind < 3.5 ? 0.05 : kind > 7.5 ? 0.05 : 0.03;
    float3 offs;
    if (kind < 0.5) { float3 ax = normalize(vel), side = normalize(cross(ax, rel)); offs = side * (k.x - 0.5) * 2 * (0.01 + dist * 0.0012) + ax * (k.y - 0.5) * 0.6; }
    else offs = (gCamR.xyz * (k.x - 0.5) + gCamU.xyz * (k.y - 0.5)) * (size + dist * 0.002);
    o.pos = mul(float4(rel + offs, 1), gViewProj);
    o.uv = k; o.rel = rel; o.kind = kind + frac(h.z * 7.13) * 0.4;   // the fraction: a random value per particle (sparkle timing)
    o.fade = saturate(dist - 0.6) * saturate((box.x * 0.5 - max(abs(rel.x), abs(rel.z))) / 5) * saturate((box.y * 0.5 - abs(rel.y)) / 4);
    return o;
}
// rain and snow falling from high above: each drop falls until it meets the first thing under the open sky (the "what is above"
// map), then rain makes a ring and a little crown of droplets there, snow lies for a moment; then it falls again from the top.
// far: a second, bigger layer of drops further out (no landing: the world in front hides them), so the rain fills the distance.
static const uint kNearDrops = 16000, kFarDrops = 9000;
RainOut rainDrop(uint id, uint salt, bool far)
{
    RainOut o = (RainOut)0; o.pos = float4(0, 0, -1, 1);
    bool snow = gWeather.y > gWeather.x; float amount = max(gWeather.x, gWeather.y);
    uint per = far ? 6 : 12, drop = id / per, c = id % per;
    if (drop >= (uint)(amount * (far ? kFarDrops : kNearDrops))) return o;
    float3 h = hash3u(drop * 3 + salt);
    float t = gPrecip.x;                                                           // a steady clock (the weather changing never makes them jump)
    float3 box = far ? float3(150, 100, 150) : float3(40, 56, 40);
    float low = far ? -44 : -16;                                                   // the column: from low to low + box.y around the camera
    float2 wind = float2(1, 0.45) * gWeather2.z * gRainX.w;                        // (gusts: the wind comes in waves)
    float speed = snow ? 1.6 + h.x * 0.9 : 13 + h.x * 5, push = snow ? 2.5 : 4.0;
    float3 vel = float3(wind.x * push, -speed, wind.y * push);                     // (now: for the streaks' slant and where a splash was)
    float3 p = h * box * 7 + float3(gPrecip.y * push, -speed * t, gPrecip.z * push); // how far the wind has carried them, added up as it went
    if (snow) p.xz += float2(sin(t * 1.3 + h.y * 40), cos(t * 1.1 + h.z * 40)) * 0.6;   // flakes drift
    float3 rel;
    rel.xz = (frac((p.xz - gCamPos.xz) / box.xz) - 0.5) * box.xz;
    rel.y = frac((p.y - gCamPos.y) / box.y) * box.y + low;
    static const float2 q[6] = { float2(0, 0), float2(1, 0), float2(1, 1), float2(0, 0), float2(1, 1), float2(0, 1) };
    float2 k = q[c % 6];
    float edge = saturate((box.x * 0.5 - max(abs(rel.x), abs(rel.z))) / 6) * saturate((rel.y - low) / 3) * saturate((low + box.y - rel.y) / 6);   // fades at the box's sides, appears at the top
    float rnd = frac(h.z * 7.13) * 0.4;
    float cur = 1;
    if (far && !snow) { cur = rainCurtain(rel); if (frac(h.y * 13.7) > 0.3 + 0.9 * cur) return o; }   // far out: heavier and lighter sheets sweeping by
    bool known = false; float g = far ? -1e5 : groundBelow(rel, known);
    if (known && rel.y < g)
    {   // it has landed
        float tau = (g - rel.y) / speed, life = snow ? 2.5 : 0.38;
        if (tau > life) return o;                                                   // gone until it falls again
        float2 at = rel.xz - vel.xz * tau; bool k2; float g2 = groundBelow(float3(at.x, g, at.y), k2);
        if (!k2 || abs(g2 - g) > 0.6) { at = rel.xz; g2 = g; }                      // (it landed over an edge: keep it where it is)
        float3 base = float3(at.x, g2 + 0.025, at.y), center = base;
        float e = tau / life, fade = (1 - e) * edge;
        float dist = length(base);
        if (snow)
        {
            if (c >= 6) return o;
            float sz = 0.05 + dist * 0.0015;
            o.pos = mul(float4(base + (gCamR.xyz * (k.x - 0.5) + gCamU.xyz * (k.y - 0.5)) * sz * 2, 1), gViewProj);
            o.uv = k; o.rel = base; o.kind = 1 + rnd; o.fade = fade * saturate(dist - 0.6); return o;
        }
        if (c < 6)
        {   // the ring on the surface
            float r = 0.05 + 0.34 * sqrt(e);
            o.pos = mul(float4(base + float3((k.x - 0.5) * 2 * r, 0, (k.y - 0.5) * 2 * r), 1), gViewProj);
            o.uv = k; o.rel = base; o.kind = 5 + rnd; o.fade = fade * saturate(1 - dist / 30);
        }
        else
        {   // a little crown of droplets jumping up (only at first)
            if (e > 0.6) return o;
            float up = 0.05 + 0.14 * sin(e / 0.6 * 3.14159), sz = 0.09 + 0.08 * e;
            center = base + float3(0, up, 0);
            o.pos = mul(float4(center + (gCamR.xyz * (k.x - 0.5) + float3(0, 1, 0) * (k.y - 0.5)) * sz * 2, 1), gViewProj);
            o.uv = k; o.rel = center; o.kind = 6 + rnd; o.fade = (1 - e / 0.6) * edge * saturate(1 - dist / 22);
        }
        return o;
    }
    if (c >= 6) return o;
    float dist = length(rel);
    float3 offs;
    if (!snow)
    {   // a streak along how the drop moves past you: running into the rain tilts it toward you and stretches it
        float3 rv = vel - clamp(gRainX.xyz, -25, 25); float rs = max(length(rv), 1e-3); float3 ax = rv / rs;
        float3 sd = cross(ax, rel); float3 side = dot(sd, sd) > 1e-8 ? normalize(sd) : gCamR.xyz;
        float stretch = clamp(rs / 15, 0.8, 2.5);
        offs = side * (k.x - 0.5) * 2 * (0.01 + dist * 0.0012) * (far ? 1.6 : 1) + ax * (k.y - 0.5) * (far ? 1.5 : 0.6) * stretch;
    }
    else offs = (gCamR.xyz * (k.x - 0.5) + gCamU.xyz * (k.y - 0.5)) * (0.07 + dist * 0.002) * (far ? 1.8 : 1);
    o.pos = mul(float4(rel + offs, 1), gViewProj);
    o.uv = k; o.rel = rel; o.kind = (snow ? 1 : 0) + rnd;
    o.fade = saturate(dist - 0.6) * edge * (far ? saturate((dist - 16) / 10) * (0.55 + 0.45 * cur) : 1);
    return o;
}
// drips off edges while it rains and after: water running to a roof's or a ledge's edge falls from there, drop after drop. Spots on a
// quarter-block grid around you (fixed in the world) look at the "what is above" map: where the next spot over is much lower, the edge drips.
static const uint kDrips = 6000;
RainOut VS_Drips(uint id : SV_VertexID)
{
    RainOut o = (RainOut)0; o.pos = float4(0, 0, -1, 1);
    uint drop = id / 6, c = id % 6;
    if (drop >= (uint)(saturate(gWet2.y) * kDrips) || gWeather2.w < 0.5) return o;
    float3 h = hash3u(drop * 7 + 5);
    float2 box = 32, cam = gCamPos.xz;
    float2 rxz = (frac((h.xy * box * 7 - cam) / box) - 0.5) * box;                   // (fixed in the world, wrapped around you)
    float2 w = floor((cam + rxz) * 4) / 4 + 0.125; rxz = w - cam;
    bool k0; float g0 = groundBelow(float3(rxz.x, 0, rxz.y), k0); if (!k0) return o;
    static const float2 dirs[4] = { float2(0.25, 0), float2(-0.25, 0), float2(0, 0.25), float2(0, -0.25) };
    float best = 1.2, gl = 0; float2 bd = 0;
    [unroll] for (int k = 0; k < 4; k++) { bool kn; float gn = groundBelow(float3(rxz.x + dirs[k].x, 0, rxz.y + dirs[k].y), kn); if (kn && g0 - gn > best) { best = g0 - gn; gl = gn; bd = dirs[k]; } }
    if (best <= 1.2) return o;                                                          // not an edge
    float rate = 0.5 + gWeather.x * 1.5, T = (0.7 + h.z * 1.8) / rate, tc = frac(gPrecip.x / T + h.z * 7.1) * T, hang = 0.35 * T;
    float3 top = float3(rxz.x + bd.x * 0.5, g0 - 0.04, rxz.y + bd.y * 0.5);             // where it hangs: just over the edge
    float dist = length(top); if (dist > 24) return o;
    float near = saturate(1 - dist / 24) * saturate(gWet2.y * 3);
    static const float2 q[6] = { float2(0, 0), float2(1, 0), float2(1, 1), float2(0, 0), float2(1, 1), float2(0, 1) };
    float2 kq = q[c];
    float3 at; float sz = 0.03, len = 0;
    if (tc < hang) { at = top - float3(0, 0.03 * tc / hang, 0); sz = 0.015 + 0.02 * tc / hang; }      // growing on the edge
    else
    {
        float tf = tc - hang, y = top.y - 10 * tf * tf;
        if (y < gl)
        {   // landed: a small ring
            float tl = sqrt((top.y - gl) / 10), tau = tf - tl; if (tau > 0.3) return o;
            float r = 0.04 + 0.16 * sqrt(tau / 0.3); float3 b = float3(top.x, gl + 0.02, top.z);
            o.pos = mul(float4(b + float3((kq.x - 0.5) * 2 * r, 0, (kq.y - 0.5) * 2 * r), 1), gViewProj);
            o.uv = kq; o.rel = b; o.kind = 5.2; o.fade = (1 - tau / 0.3) * near; return o;
        }
        at = float3(top.x, y, top.z); len = 20 * tf * 0.025;                              // falling, a little stretched
    }
    float3 offs = gCamR.xyz * (kq.x - 0.5) * 2 * sz + float3(0, 1, 0) * (kq.y - 0.5) * (2 * sz + len);
    o.pos = mul(float4(at + offs, 1), gViewProj); o.uv = kq; o.rel = at; o.kind = 7.2; o.fade = near;
    return o;
}
RainOut VS_Rain(uint id : SV_VertexID) { return rainDrop(id, 1, false); }
RainOut VS_RainFar(uint id : SV_VertexID) { return rainDrop(id, 13, true); }
RainOut VS_Dust(uint id : SV_VertexID) { return particle(id, gEnvPart.x, gEnvPart.y, 9); }
float4 PS_Rain(RainOut i) : SV_Target
{
    float kind = floor(i.kind), rnd = frac(i.kind) / 0.4;
    if (i.fade <= 0.001 || (kind < 1.5 && skyExposed(i.rel) < 0.5)) discard;      // no rain or snow under a roof (dust floats everywhere)
    float3 lc = gAmbient.rgb * 1.4 + gSunColor.rgb * 0.25 + gWeather2.y * float3(1.6, 1.7, 2.2);
    float boost = 1;
    if (kind < 1.5 || kind > 4.5) { float3 ex = rainLit(i.rel); lc += ex; boost = 1 + saturate(dot(ex, float3(0.3, 0.5, 0.2))) * 2.5 + gWeather2.y * 1.5; }   // drops glitter in the light (lamps, the sun behind them, lightning)
    float2 d = i.uv * 2 - 1; float rd = saturate(1 - dot(d, d));
    if (kind > 7.5)   // the twilight squares: black tiles with a glowing violet border and lines across them; they break into bits as they fade
    {
        float2 u = i.uv; float e = min(min(u.x, 1 - u.x), min(u.y, 1 - u.y));
        float2 cell = floor(u * 4); if (frac(sin(dot(cell, float2(12.9898, 78.233)) + rnd * 91.7) * 43758.5453) > i.fade * 1.35) discard;   // (fading: bit by bit)
        float3 glow = float3(0.3, 0.08, 0.7) * (0.75 + 0.3 * sin(gVolume.z * 2.3 + rnd * 50));   // (not so bright that the picture turns it white)
        if (rnd > 0.88) return float4(glow, 0.9);                                                     // a few glow all over
        float lines = e < 0.09 ? 1 : 0;                                                                     // the border
        float p = rnd * 3; float2 d = u - 0.5;
        lines = max(lines, p < 1 ? (abs(d.x) < 0.05 || abs(d.y) < 0.05 ? 1 : 0)                            // a cross
                         : p < 2 ? (abs(abs(d.x) + abs(d.y) - 0.28) < 0.045 ? 1 : 0)                        // a diamond
                         : (abs(d.x - d.y) < 0.06 && max(abs(d.x), abs(d.y)) < 0.32 ? 1 : 0));              // a slash
        return lines > 0.5 ? float4(glow, 0.95) : float4(gEnvPartColor.rgb, 0.9);
    }
    if (kind > 6.5) return float4(lc * 1.4, saturate(rd * rd * 0.85 * boost) * i.fade);              // a drip: a bead of water
    if (kind > 5.5) { float2 a = i.uv * 2 - 1; float dots = 0;                                       // the crown: a few droplets
        dots += saturate(1 - length(a - float2(-0.45, -0.1)) / 0.22); dots += saturate(1 - length(a - float2(0.1, 0.35)) / 0.2); dots += saturate(1 - length(a - float2(0.5, -0.2)) / 0.18);
        return float4(lc * 1.3, saturate(saturate(dots) * 0.6 * boost) * i.fade); }
    if (kind > 4.5) { float d = length(i.uv * 2 - 1); float ring = exp(-pow((d - 0.78) / 0.12, 2)) + 0.35 * exp(-pow((d - 0.45) / 0.1, 2));   // the ring where a drop landed
        return float4(lc * 1.2, saturate(saturate(ring) * 0.42 * boost) * i.fade); }
    if (kind < 0.5) return float4(lc, saturate((1 - abs(i.uv.x * 2 - 1)) * 0.28 * boost) * i.fade);
    if (kind < 1.5) return float4(lc * 1.2, saturate(rd * rd * 0.9 * boost) * i.fade);
    if (kind < 2.5) return float4(gEnvPartColor.rgb * lc, rd * 0.55 * i.fade);
    if (kind < 3.5) return float4(gEnvPartColor.rgb * (4 + 3 * sin(gVolume.z * 3 + rnd * 40)), rd * rd * i.fade);   // glowing embers / spores
    float tw = pow(saturate(sin(gVolume.z * (4 + rnd * 9) + rnd * 60)), 12);                                      // ice sparkles glint
    return float4(gEnvPartColor.rgb * (lc + gSunColor.rgb * 3 * tw), rd * (0.25 + 0.75 * tw) * i.fade);
}
// a lightning bolt (bright, so it blooms); gOffset.w = brightness
float4 PS_Bolt(VSOut i) : SV_Target { return float4(float3(0.75, 0.8, 1.0) * gOffset.w, 1); }

// ---------------------------------------------------------------- sky: a full-screen triangle behind everything
struct SkyOut { float4 pos : SV_Position; float2 ndc : TEXCOORD0; };
SkyOut VS_Sky(uint id : SV_VertexID)
{
    SkyOut o; float2 p = float2((id << 1) & 2, id & 2);
    o.ndc = p * 2 - 1; o.pos = float4(o.ndc, 1, 1);
    return o;
}
float4 PS_Sky(SkyOut i) : SV_Target
{
    float3 dir = normalize(gCamF.xyz + gCamR.xyz * (i.ndc.x * gProj.x * gProj.y) + gCamU.xyz * (i.ndc.y * gProj.x));
    float3 c = skyColor(dir);
    float mu = dot(dir, gSunDir.xyz);
    c += gSunGlow.w * smoothstep(0.9993, 0.9997, mu) * float3(1.0, 0.95, 0.85);   // the sun (or moon) itself
    if (gExtra.x > 0 && dir.y > 0)                                                // stars: one maybe in each little patch of sky
    {
        float3 g = dir * 90;
        float3 cell = floor(g);
        float h = frac(sin(dot(cell, float3(127.1, 311.7, 74.7))) * 43758.5453);
        if (h > 0.985)
        {
            float3 jit = frac(sin(float3(dot(cell, float3(12.9, 78.2, 37.7)), dot(cell, float3(39.3, 11.1, 83.2)), dot(cell, float3(73.1, 52.3, 9.7)))) * 4375.85);
            float d = length(g - (cell + 0.2 + jit * 0.6));
            float tw = 0.7 + 0.3 * sin(gVolume.z * (2 + h * 30) + h * 100);
            float b = (h - 0.985) / 0.015;
            c += float3(0.9 + 0.1 * jit.x, 0.9, 0.85 + 0.15 * jit.z) * pow(smoothstep(0.22, 0.0, d), 1.5) * (0.6 + 4 * b * b) * tw * gExtra.x * saturate(dir.y * 6);
        }
    }
    return float4(c, 1);
}

// ---------------------------------------------------------------- reflections (screen space): shiny pixels look for what they mirror
// in the finished picture by walking a ray through the depth buffer; where it finds nothing, they mirror the sky.
Texture2D gHdr : register(t0);
Texture2D gSurface : register(t5);
Texture2D gAlbedo : register(t25);   // the surfaces' own colours (bounce light); a: how rough (blurry reflections)
Texture2D gMirrorView : register(t6);   // the world drawn from the mirrored camera (same screen positions as the picture)
SamplerState gClamp : register(s3);
float ignR(float2 px) { return frac(52.9829189 * frac(dot(px, float2(0.06711056, 0.00583715)))); }
float linDepth(float zb) { return gDepth.x * gDepth.y / (gDepth.y - zb * (gDepth.y - gDepth.x)); }

// walks a ray through the picture's depth: small steps first, longer further away; true + where it hit
bool traceScreen(float3 P, float3 n, float3 r, float dist, float2 pixel, out float2 huv, out float travelled)
{
    huv = 0; travelled = 0;
    float3 pos = P + n * (0.03 + dist * 0.002);
    float stepLen = 0.12 + dist * 0.01;
    pos += r * stepLen * ignR(pixel);
    int steps = (int)gRefl.y;
    [loop] for (int k = 0; k < steps && travelled < reflReach(); k++)
    {
        float3 prev = pos;
        pos += r * stepLen; travelled += stepLen;
        float4 c = mul(float4(pos, 1), gViewProj);
        if (c.w <= 0.05) return false;
        float2 ndc = c.xy / c.w;
        if (any(abs(ndc) > 1)) return false;
        float2 uv = ndc * float2(0.5, -0.5) + 0.5;
        float sceneZ = linDepth(gSceneDepth.Load(int3(uv * gDepth.zw, 0)));
        float behind = c.w - sceneZ;
        if (behind > 0 && behind < max(0.5, stepLen * 2.5))
        {
            float3 a = prev, b = pos;   // found it: home in between the last two steps
            [unroll] for (int s = 0; s < 5; s++)
            {
                float3 m = (a + b) * 0.5; float4 cm = mul(float4(m, 1), gViewProj);
                float2 um = cm.xy / cm.w * float2(0.5, -0.5) + 0.5;
                if (cm.w - linDepth(gSceneDepth.Load(int3(um * gDepth.zw, 0))) > 0) b = m; else a = m;
            }
            float4 cb = mul(float4(b, 1), gViewProj);
            huv = cb.xy / cb.w * float2(0.5, -0.5) + 0.5;
            return true;
        }
        stepLen *= 1.12;
    }
    return false;
}

// ---------------------------------------------------------------- ambient occlusion (screen space): works for anything
// in the picture (blocks, and later items, creatures, players). Half size: each pixel throws a few short rays into the
// half ball above its surface and counts how many end up inside something. Then a careful blur takes away only the
// sky and lamp light where it is hidden.
Texture2D gIndirect : register(t7);
Texture2D gAOMap : register(t8);
float3 viewDir(float2 ndc) { return normalize(gCamF.xyz + gCamR.xyz * (ndc.x * gProj.x * gProj.y) + gCamU.xyz * (ndc.y * gProj.x)); }
// ---------------------------------------------------------------- smaller pictures (a half, a third or a quarter of the size: the
// soft things - ambient occlusion, bounce light, fog) brought back to full size without blurring over edges
float lowLz(int2 q, float2 ratio)   // the distance a smaller picture's pixel q stands for (the full-size pixel it was worked out at)
{
    int2 p = min(int2((float2(q) + 0.5) * ratio), int2(gDepth.zw) - 1);
    float z = gSceneDepth.Load(int3(p, 0)); return z >= 1 ? 1e5 : linDepth(z);
}
float4 upLow(Texture2D t, int2 px, float lz)   // the four smaller pixels around, weighted by how near and how alike in distance
{
    float2 ls; t.GetDimensions(ls.x, ls.y); float2 ratio = gDepth.zw / ls;
    float2 f = (float2(px) + 0.5) / ratio - 0.5; int2 q0 = int2(floor(f)); float2 fr = f - floor(f);
    int2 hi = int2(ls) - 1;
    float4 s = 0, best = 0; float w = 0, bestD = 1e9;
    [unroll] for (int k = 0; k < 4; k++)
    {
        int2 o = int2(k & 1, k >> 1); int2 q = clamp(q0 + o, int2(0, 0), hi);
        float bw = (o.x ? fr.x : 1 - fr.x) * (o.y ? fr.y : 1 - fr.y) + 1e-3;
        float dz = abs(lowLz(q, ratio) - lz);
        float4 v = t.Load(int3(q, 0));
        if (dz < bestD) { bestD = dz; best = v; }
        float ww = bw * exp(-dz / (lz * 0.04 + 0.08));
        s += v * ww; w += ww;
    }
    return w > 1e-3 ? s / w : best;   // (nothing alike around: the closest in distance)
}

float4 upLowSoft(Texture2D t, int2 px, float lz)   // the sixteen around, softer: clouds and far fog, whose steps begin at a different spot in each pixel, without that grain
{
    float2 ls; t.GetDimensions(ls.x, ls.y); float2 ratio = gDepth.zw / ls;
    float2 p = (float2(px) + 0.5) / ratio - 0.5, b = floor(p), f = p - b; int2 hi = int2(ls) - 1; float4 s = 0; float w = 0;
    if (gEnvPart.z < 0.5)   // nothing in the air in any of them (most of the ground): done, four looks instead of thirty-two
    {
        float4 a = min(min(t.GatherAlpha(gClamp, b / ls), t.GatherAlpha(gClamp, (b + float2(2, 0)) / ls)), min(t.GatherAlpha(gClamp, (b + float2(0, 2)) / ls), t.GatherAlpha(gClamp, (b + 2) / ls)));
        [branch] if (min(min(a.x, a.y), min(a.z, a.w)) >= 1) return float4(0, 0, 0, 1);
    }
    [loop] for (int k = 0; k < 16; k++)
    {
        int2 o = int2(k & 3, k >> 2) - 1; int2 q = clamp(int2(b) + o, int2(0, 0), hi);
        float2 d = abs(f - float2(o)), c = d < 1 ? (4 - 6 * d * d + 3 * d * d * d) / 6 : pow(max(2 - d, 0), 3) / 6;
        float ww = c.x * c.y * exp(-abs(lowLz(q, ratio) - lz) / (lz * 0.04 + 0.08)); s += t.Load(int3(q, 0)) * ww; w += ww;
    }
    return w > 1e-2 ? s / w : upLow(t, px, lz);
}

float4 PS_AO(SkyOut i) : SV_Target
{
    int2 px = min(int2((i.ndc * float2(0.5, -0.5) + 0.5) * gDepth.zw), int2(gDepth.zw) - 1);   // (whatever the smaller picture's size)
    float zb = gSceneDepth.Load(int3(px, 0));
    if (zb >= 1 || zb < 0.0021) return 1;   // (the sky; a cockpit: lit by itself)
    float2 ndc = ((float2(px) + 0.5) / gDepth.zw) * float2(2, -2) + float2(-1, 1);
    float3 dir = viewDir(ndc);
    float lin = linDepth(zb);
    float3 P = dir * (lin / max(dot(dir, gCamF.xyz), 1e-3));
    float3 n = gSurface.Load(int3(px, 0)).xyz * 2 - 1;
    if (dot(n, n) < 0.25) return 1;
    n = normalize(n);
    float R = gAOSet.y;
    float3 t = normalize(abs(n.y) < 0.9 ? cross(n, float3(0, 1, 0)) : cross(n, float3(1, 0, 0)));
    float3 b = cross(n, t);
    float rnd = ignR(i.pos.xy), rnd2 = frac(rnd * 7.31 + 0.37);
    float3 base = P + n * (0.02 + lin * 0.0015);
    int N = (int)gAOSet.w; float occ = 0;
    [loop] for (int k = 0; k < N; k++)
    {
        float a = rnd * 6.2831853 + k * 2.3999632;                 // golden angle spiral: even spread
        float r = sqrt((k + rnd2) / N), h = sqrt(saturate(1 - r * r));
        float len = R * lerp(0.12, 1, frac((k + 0.5) / N + rnd2 * 0.61));
        len *= len / R;                                             // more short rays (contact shadow) than long ones
        float3 S = base + (t * (cos(a) * r) + b * (sin(a) * r) + n * h) * len;
        float4 c = mul(float4(S, 1), gViewProj);
        if (c.w <= 0.05) continue;
        float2 su = c.xy / c.w * float2(0.5, -0.5) + 0.5;
        if (any(su <= 0) || any(su >= 1)) continue;
        float sz = linDepth(gSceneDepth.Load(int3(su * gDepth.zw, 0)));
        float behind = c.w - sz;
        if (behind > 0.02 + lin * 0.001)
            occ += smoothstep(0, 1, R / max(abs(lin - sz), 1e-3));   // something far in front does not count
    }
    return 1 - occ / max(N, 1);
}
float4 PS_AOBlur(SkyOut i) : SV_Target   // the smaller picture: a careful 5 x 5 blur (only across similar distances)
{
    float2 ls; gAOMap.GetDimensions(ls.x, ls.y); float2 ratio = gDepth.zw / ls;
    int2 q0 = int2(i.pos.xy), hi = int2(ls) - 1;
    float lin = lowLz(q0, ratio); if (lin > 9e4) return 1;
    float sum = 0, wsum = 0;
    [unroll] for (int y = -2; y <= 2; y++)
    [unroll] for (int x = -2; x <= 2; x++)
    {
        int2 q = clamp(q0 + int2(x, y), int2(0, 0), hi);
        float w = saturate(1 - abs(lowLz(q, ratio) - lin) / (lin * 0.04 + 0.08)) * (1.0 / (1 + x * x + y * y)) + 1e-4;
        sum += gAOMap.Load(int3(q, 0)).r * w; wsum += w;
    }
    return sum / wsum;
}
float4 PS_AOApply(SkyOut i) : SV_Target
{
    int2 px = int2(i.pos.xy);
    float zb = gSceneDepth.Load(int3(px, 0));
    if (zb >= 1) return 0;
    float lin = linDepth(zb);
    float ao = saturate(upLow(gAOMap, px, lin).r);
    ao = pow(ao, 2.2 * gAOSet.z);
    float3 ind = gIndirect.Load(int3(px, 0)).rgb;
    return float4(-ind * (1 - ao), 0);   // added on top of the picture: takes the hidden sky light away
}

// ---------------------------------------------------------------- voxel ray tracing: reflection rays step through the blocks around you
// block by block (a copy of them on the graphics card), so they find what is off screen and behind you too - any graphics card
Texture3D<uint> gVox : register(t30);              // palette number per block (0: nothing), wrapping (only changed chunks are sent)
struct VoxType { uint4 faces; uint4 info; uint4 form[4]; };      // faces: texture layer per face, two per number (16 bits each); info: x 1 solid / 2 cut-out, y lamp level, z lamp colour, w 1: smooth ground
StructuredBuffer<VoxType> gVoxPal : register(t31);
Texture2DArray gVoxTex : register(t29);            // the block textures (the same array as t0 in the world pass)
static const int3 VOXN = int3(256, 96, 256);   // (main.cpp VCX, VCY, VCZ x 16: the same)
uint voxAt(int3 q) { int3 s = q + int3(gVoxM.xyz); s -= VOXN * int3(s >= VOXN); s += VOXN * int3(s < 0); return gVox.Load(int4(s, 0)); }   // (the ring's wrap without a division: 96 isn't a power of two - every step of every ray walk paid for one)
// empty space: 4 x 4 x 4 blocks to a cell, 1 where all of them are empty (app.h VOXG). The walks below still step block by block (the same
// blocks, the same edges and corners), they only skip reading the blocks inside an empty cell - each read waits on memory, the stepping doesn't
Texture3D<uint> gVoxEmpty : register(t57);
bool voxEmptyAt(int3 q) { int3 s = q + int3(gVoxM.xyz); s -= VOXN * int3(s >= VOXN); s += VOXN * int3(s < 0); return gVoxEmpty.Load(int4(s >> 2, 0)) != 0; }   // (not bound: 0 - nothing skipped)
// a ray walk's memory of the cell it is in (read once per cell, not once per block)
struct VoxSkip { int3 g; bool empty; };
VoxSkip voxSkipNew() { VoxSkip v; v.g = int3(-1, -1, -1); v.empty = false; return v; }
uint voxAtSkip(int3 cell, inout VoxSkip v) { int3 g = cell >> 2; if (any(g != v.g)) { v.g = g; v.empty = voxEmptyAt(cell); } return v.empty ? 0u : voxAt(cell); }   // (cell inside the copy: checked by the walk first)
// objects (props, doors, platforms, pickups ...): a small voxel copy of each model (32 x 32 x 32, its colours), placed where it is
Texture3D gObjBricks : register(t32);              // 8 x 8 copies side by side (256 x 256 x 32)
struct ObjVox { float4 r0, r1, r2; float4 info; }; // camera-relative position -> 0..1 inside the copy (three rows); info.x which copy
StructuredBuffer<ObjVox> gObjVox : register(t33);
float3 reflLight(float3 hp, float3 hn, float2 pixel, out float sv)   // light at a point a reflection ray found
{
    float ndl = saturate(dot(hn, gSunDir.xyz));
    sv = skyVis(hp, hn);
    float sh = 0; if (ndl > 0) sh = shadowAt(hp, hn, ndl, pixel);
    float farOut = gSunDir.w < 0.5 ? 1 : saturate((length(hp) - gCascR.w * 0.92) / max(gCascR.w * 0.08, 1)); sh *= lerp(1, sv, farOut);
    float3 light = gSunColor.rgb * ndl * sh + gAmbient.rgb * (0.55 + 0.45 * hn.y) * sv;
    light = max(light, gMinLight.rgb * (0.55 + 0.45 * hn.y) * (1 - sv));
    float3 dif = 0, sp = 0; uint nl = (uint)gCl1.y;                 // every one of the nearest lights (glowing blocks around you too), each with its shadows: PRIME leans on real-time lights
    sOneLook = true;
    [loop] for (uint k = 0; k < nl; k++) evalLight(gLightBuf[k], hp, hn, -normalize(hp), 16, true, dif, sp);
    sOneLook = false;
    return light + dif;
}
float3 reflFog(float3 c, float3 hp, float sv)
{
    float d = length(hp), f = saturate((d - gFogRange.x) / max(gFogRange.y - gFogRange.x, 1));
    return lerp(c, skyColor(normalize(hp)) * max(sv, gOcc.y), f * f);
}
float3 voxShade(float3 hp, float3 hn, uint layer, uint id, float2 uv, float t, float2 pixel)
{
    VoxType vt = gVoxPal[id];
    float4 tex = gVoxTex.SampleLevel(gSamp, float3(uv, layer), clamp(log2(max(t, 1) * 0.35), 0, 4));
    float3 albedo = tex.rgb; TexMat m = gMats[layer];
    float sv; float3 c = albedo * reflLight(hp, hn, pixel, sv);
    if (vt.info.y > 0)   // a lamp block glows in its colour
    {
        float3 lc = float3((vt.info.z >> 16) & 255, (vt.info.z >> 8) & 255, vt.info.z & 255) / 255.0;
        c = (dot(albedo, float3(0.2126, 0.7152, 0.0722)) * lc * 0.85 + albedo * lc * 0.3) * 3.2 * gExtra.w;
    }
    float3 gTint = glowTint(m.b.w);
    if (gSurf.z > 0.5 && m.a.z > 0) c += albedo * gTint * m.a.z * smoothstep(m.a.w, m.a.w + 0.08, sqrt(dot(albedo, float3(0.2126, 0.7152, 0.0722)))) * 3.0;
    if (m.b.z > 0) c += gEmitTex.SampleLevel(gSamp, float3(uv, layer), 0).rgb * gTint * m.b.z * 2.5;
    return reflFog(c, hp, sv);
}
// the nearest object a ray meets before maxT: its colour and the side it hit
bool objectTrace(float3 P, float3 r, float maxT, out float tHit, out float3 nHit, out float3 albedo)
{
    tHit = maxT; nHit = 0; albedo = 0; bool found = false;
    uint count = (((uint)gVoxM.w) & 3u) == 3u ? (uint)gPlanar.y : 0;
    [loop] for (uint k = 0; k < count; k++)
    {
        ObjVox ov = gObjVox[k];
        float3 o = float3(dot(ov.r0.xyz, P) + ov.r0.w, dot(ov.r1.xyz, P) + ov.r1.w, dot(ov.r2.xyz, P) + ov.r2.w);
        float3 d = float3(dot(ov.r0.xyz, r), dot(ov.r1.xyz, r), dot(ov.r2.xyz, r));
        float3 inv = 1 / (abs(d) > 1e-8 ? d : 1e-8);
        float3 t0 = (0 - o) * inv, t1 = (1 - o) * inv, tn = min(t0, t1), tf = max(t0, t1);
        float te = max(max(tn.x, tn.y), max(tn.z, 0.02)), tx = min(min(tf.x, tf.y), tf.z);
        if (tx <= te || te >= tHit) continue;
        // step through its 32 x 32 x 32 copy
        float3 g = (o + d * (te + 1e-4)) * 32, gd = d * 32;
        int3 cell = clamp(int3(floor(g)), 0, 31), stp = int3(sign(gd));
        float3 ginv = 1 / (abs(gd) > 1e-8 ? gd : 1e-8);
        float3 tMax = ((float3(cell) + float3(stp > 0)) - g) * ginv + te, tDelta = abs(ginv);
        float t = te; int axis = 0; { float3 a = abs(tn - te); axis = a.x < 1e-4 ? 0 : a.y < 1e-4 ? 1 : 2; }
        int2 base = int2((int)ov.info.x % 8, (int)ov.info.x / 8) * 32;
        [loop] for (int s = 0; s < 96; s++)
        {
            if (any(cell < 0) || any(cell > 31) || t >= tHit) break;
            float4 v = gObjBricks.Load(int4(base.x + cell.x, base.y + cell.y, cell.z, 0));
            if (v.a > 0.5)
            {
                float3 nl = axis == 0 ? float3(-stp.x, 0, 0) : axis == 1 ? float3(0, -stp.y, 0) : float3(0, 0, -stp.z);
                tHit = t; albedo = v.rgb; found = true;
                nHit = normalize(ov.r0.xyz * nl.x + ov.r1.xyz * nl.y + ov.r2.xyz * nl.z);
                break;
            }
            if (tMax.x < tMax.y && tMax.x < tMax.z) { t = tMax.x; tMax.x += tDelta.x; cell.x += stp.x; axis = 0; }
            else if (tMax.y < tMax.z) { t = tMax.y; tMax.y += tDelta.y; cell.y += stp.y; axis = 1; }
            else { t = tMax.z; tMax.z += tDelta.z; cell.z += stp.z; axis = 2; }
        }
    }
    return found;
}
// a lamp block's shadow: from the point toward the lamp, block by block through the copy of the world; any solid block in between
// shades it (the lamp's own block does not). The point is already snapped to the texture pixels when shadows are pixelated.
// a slope, slab or stair on a light ray's way: is it stopped by its real form (8 x 8 x 8 cells; world/shapes.cpp shapeCellsStop: the same)?
bool shapeStops(uint id, float3 o, float3 r, float t0, float t1, bool start)   // o: from the block's corner; t0..t1: where the ray is inside; start: it begins here, on the surface
{
    int3 c = clamp(int3(floor((o + r * (t0 + 1e-4)) * 8)), 0, 7), st = r >= 0 ? int3(1, 1, 1) : int3(-1, -1, -1);
    float3 inv = 1 / max(abs(r), 1e-6), tm = (float3(c + (st > 0 ? int3(1, 1, 1) : int3(0, 0, 0))) / 8 - o) * inv * st, td = inv / 8;
    [loop] for (int k = 0; k < 24; k++)
    {
        uint i = (uint)((c.y * 8 + c.z) * 8 + c.x); bool solid = ((gVoxPal[id].form[i >> 7][(i >> 5) & 3] >> (i & 31)) & 1u) != 0;
        if (solid && !start) return true;
        if (!solid) start = false;
        if (min(tm.x, min(tm.y, tm.z)) >= t1) return false;
        if (tm.x < tm.y && tm.x < tm.z) { c.x += st.x; tm.x += td.x; } else if (tm.y < tm.z) { c.y += st.y; tm.y += td.y; } else { c.z += st.z; tm.z += td.z; }
        if (any(c < 0) || any(c > 7)) return false;
    }
    return false;
}
float voxShadow(float3 P, float3 lp, bool face, bool far)
{
    if ((((uint)gVoxM.w) & 1u) == 0 || (!far && (((uint)gVoxM.w) & 4u) == 0)) return 1;   // (no blocks on the card; near: ray traced lamp shadows off. Far lamps without a map always use it)
    float3 o = P - gVoxO.xyz, e = lp - gVoxO.xyz, r = e - o; float len = length(r);
    if (face) { int3 gc = int3(floor(e)); if (all(gc >= 0) && all(gc < VOXN)) { uint gi = voxAt(gc); if (gi != 0 && gVoxPal[gi].info.x == 1) return 0; } }   // that side of the lamp is against a block: it doesn't shine
    if (len < 0.6) return 1;
    r /= len;
    int3 cell = int3(floor(o)), goal = int3(floor(e)), stp = int3(sign(r));
    float3 inv = 1 / max(abs(r), 1e-6) * sign(r + 1e-9);
    float3 tMax = ((float3(cell) + float3(stp > 0)) - o) * inv, tDelta = abs(inv);
    float stopAt = len - 0.05;   // (a lamp's light sits in front of its open faces, so every block on the way counts: no light leaking through walls)
    VoxSkip vsk = voxSkipNew();
    float tIn = 0;   // where the ray came into this block
    [loop] for (int k = 0; k < 64; k++)
    {
        if (any(cell < 0) || any(cell >= VOXN)) return 1;
        float t = min(tMax.x, min(tMax.y, tMax.z));
        uint id = voxAtSkip(cell, vsk);
        if (all(cell == goal))   // the light's own block: only a slope, slab or stair in it can still be in the way (not if the light sits inside its form)
        {
            if (id == 0 || gVoxPal[id].info.x != 3) return 1;
            float3 inside = e - float3(cell); int3 ec = clamp(int3(floor(inside * 8)), 0, 7); uint ei = (uint)((ec.y * 8 + ec.z) * 8 + ec.x);
            if (((gVoxPal[id].form[ei >> 7][(ei >> 5) & 3] >> (ei & 31)) & 1u) != 0) return 1;
            return shapeStops(id, o - float3(cell), r, tIn, stopAt, k == 0) ? 0 : 1;
        }
        [branch] if (id != 0)
        {
            uint kind = gVoxPal[id].info.x;
            if (kind == 1 && k == 0) return 0;          // the point itself is inside a solid block (a corner): no light leaks through the edge
            if (k > 0 && kind == 1) return 0;           // (see-through blocks let it through)
            [branch] if (kind == 3) { if (shapeStops(id, o - float3(cell), r, tIn, min(t, stopAt), k == 0)) return 0; }   // (stairs used to count as whole blocks: dark patches the size of a block all over a flight of them)
        }
        if (t > stopAt) return 1;
        {   // through an edge or a corner (two sides crossed at almost the same moment): the blocks on both sides of it count, so no light slips between two blocks that only touch at an edge
            const float tie = 0.02;
            #define VSOLID(c) (any((c) != goal) && voxAt(c) != 0 && gVoxPal[voxAt(c)].info.x == 1)
            [branch] if (abs(tMax.x - t) < tie && abs(tMax.y - t) < tie) { if (VSOLID(cell + int3(stp.x, 0, 0)) || VSOLID(cell + int3(0, stp.y, 0))) return 0; }
            [branch] if (abs(tMax.x - t) < tie && abs(tMax.z - t) < tie) { if (VSOLID(cell + int3(stp.x, 0, 0)) || VSOLID(cell + int3(0, 0, stp.z))) return 0; }
            [branch] if (abs(tMax.y - t) < tie && abs(tMax.z - t) < tie) { if (VSOLID(cell + int3(0, stp.y, 0)) || VSOLID(cell + int3(0, 0, stp.z))) return 0; }
            #undef VSOLID
        }
        tIn = t;
        if (tMax.x < tMax.y && tMax.x < tMax.z) { tMax.x += tDelta.x; cell.x += stp.x; }
        else if (tMax.y < tMax.z) { tMax.y += tDelta.y; cell.y += stp.y; }
        else { tMax.z += tDelta.z; cell.z += stp.z; }
    }
    return 1;
}
static float sVoxT = 1e9;   // (how far the last voxelTrace's hit was: the screen's reflection wins where it found something nearer - an object, an enemy)
static bool sVoxSmooth = false;   // the reflection ray's block was smooth ground (as a cube it stands up to a block above the real surface)
bool voxelTrace(float3 P, float3 n, float3 r, float2 pixel, out float3 col)
{
    col = 0; sVoxT = 1e9; sVoxSmooth = false;
    if ((((uint)gVoxM.w) & 3u) != 3u) return false;   // (ray traced reflections off: only the screen, else the sky)
    float3 o = P + n * 0.02 - gVoxO.xyz;                                 // into the volume's own blocks
    int3 cell = int3(floor(o)), stp = int3(sign(r));
    if (all(cell >= 0) && all(cell < VOXN)) { uint s0 = voxAt(cell); if (s0 != 0 && gVoxPal[s0].info.x == 1 && gVoxPal[s0].info.w == 0) return true; }   // (smooth ground: its surface is inside its block - not a seam)   // starting inside a block (the seam of an inside corner): nothing to see - not what lies behind the wall
    float3 inv = 1 / max(abs(r), 1e-6) * sign(r + 1e-9);
    float3 tMax = ((float3(cell) + float3(stp > 0)) - o) * inv, tDelta = abs(inv);
    float t = 0; int axis = 1; int steps = (int)gVoxO.w;
    bool found = false; uint hitId = 0, hitLayer = 0; float2 hitUV = 0; float3 hitN = 0, hitP = 0; const float far1 = sVoxReach > 0 ? sVoxReach : reflReach() * 1.5; float hitT = far1;
    VoxSkip vsk = voxSkipNew();
    [loop] for (int k = 0; k < steps; k++)
    {
        if (any(cell < 0) || any(cell >= VOXN) || t > far1) break;
        uint id = k > 0 ? voxAtSkip(cell, vsk) : 0;                     // (the first block: where the ray starts)
        if (id != 0)
        {
            float3 hpv = o + r * t;
            float3 hn = axis == 0 ? float3(-stp.x, 0, 0) : axis == 1 ? float3(0, -stp.y, 0) : float3(0, 0, -stp.z);
            int face = axis * 2 + ((axis == 0 ? hn.x : axis == 1 ? hn.y : hn.z) > 0 ? 0 : 1);
            float3 f = frac(hpv);
            float2 uv = axis == 0 ? float2(hn.x > 0 ? 1 - f.z : f.z, 1 - f.y) : axis == 1 ? float2(f.x, hn.y > 0 ? f.z : 1 - f.z) : float2(hn.z > 0 ? f.x : 1 - f.x, 1 - f.y);
            VoxType vt = gVoxPal[id];
            uint pair = face < 2 ? vt.faces.x : face < 4 ? vt.faces.y : vt.faces.z;
            uint layer = (face & 1) ? (pair >> 16) : (pair & 0xFFFF);
            bool see = vt.info.x == 2 && gVoxTex.SampleLevel(gSamp, float3(uv, layer), 0).a < 0.5;   // a see-through pixel (glass, leaves): the ray goes on
            if ((vt.info.x == 3 || vt.info.w != 0) && t < 1.75) see = true;   // slopes, slabs, stairs right next to where the ray starts: (as whole blocks) they would reflect themselves
            // (smooth ground too: its sunken surface sits under its blocks' tops - a puddle's rays hit the cubes around it, which ones jumping in block steps
            //  as you turned or walked: the reflections "snapped")
            if (!see) { found = true; hitId = id; hitLayer = layer; hitUV = uv; hitN = hn; hitP = hpv + gVoxO.xyz; hitT = t; sVoxSmooth = vt.info.w != 0; break; }
        }
        if (tMax.x < tMax.y && tMax.x < tMax.z) { t = tMax.x; tMax.x += tDelta.x; cell.x += stp.x; axis = 0; }
        else if (tMax.y < tMax.z) { t = tMax.y; tMax.y += tDelta.y; cell.y += stp.y; axis = 1; }
        else { t = tMax.z; tMax.z += tDelta.z; cell.z += stp.z; axis = 2; }
    }
    float3 Ps = P + n * 0.02; float ot; float3 on, oa;
    if (objectTrace(Ps, r, hitT, ot, on, oa))   // an object before the block: its voxel copy
    {
        float3 hp = Ps + r * ot; float sv;
        col = reflFog(oa * reflLight(hp, on, pixel, sv), hp, sv); sVoxT = ot; sVoxSmooth = false;
        return true;
    }
    sVoxEnd = min(t, far1); if (!found) return false;
    col = voxShade(hitP, hitN, hitLayer, hitId, hitUV, length(hitP - P), pixel); sVoxT = length(hitP - P);
    return true;
}
// ---------------------------------------------------------------- light probes: bounce light everywhere, found by rays through the blocks
// A grid of 32 x 16 x 32 probes around you (wrapping, like the blocks' copy). Each knows the light coming from its six sides (rays through the
// blocks: the sun, the sky, lamps and glowing things, and light that bounced). Surfaces read the probes around them.
// The atlas: x = probe.x * 6 + side (+x -x +y -y +z -z), y = probe.y + probe.z * 16; rgb the light, a the probe's world key (-1: inside a block)
static const int3 PRN = int3(32, 16, 32);
Texture2D<float4> gProbes : register(t39);
float probeKey(int3 k) { uint3 wc = uint3(int3(gProbeB.xyz) + k); return (float)((wc.x & 255u) | ((wc.y & 255u) << 8) | ((wc.z & 255u) << 16)); }
int3 probeSlot(int3 k) { return (k + int3(gProbeM.xyz)) % PRN; }
// the light arriving at a surface (rel, facing n) from the probes around it; w: how sure (0: no probe could say)
bool voxLineBlocked(float3 a, float3 b)   // is there a solid block on the straight line a -> b (camera-relative)? every block it passes, edges and corners too
{
    float3 o = a - gVoxO.xyz, e = b - gVoxO.xyz, r = e - o; float len = length(r); if (len < 1e-3) return false;
    r /= len;
    int3 cell = int3(floor(o)), goal = int3(floor(e)), stp = int3(sign(r));
    float3 inv = 1 / max(abs(r), 1e-6) * sign(r + 1e-9);
    float3 tMax = ((float3(cell) + float3(stp > 0)) - o) * inv, tDelta = abs(inv);
    VoxSkip vsk = voxSkipNew();
    [loop] for (int k = 0; k < 24; k++)
    {
        if (any(cell < 0) || any(cell >= VOXN)) return false;
        uint id = voxAtSkip(cell, vsk); [branch] if (id != 0) { if (gVoxPal[id].info.x == 1) return true; }
        if (all(cell == goal)) return false;
        float t = min(tMax.x, min(tMax.y, tMax.z)); if (t > len) return false;
        const float tie = 0.02;
        #define LSOLID(c) (all((c) >= 0) && all((c) < VOXN) && voxAt(c) != 0 && gVoxPal[voxAt(c)].info.x == 1)
        [branch] if (abs(tMax.x - t) < tie && abs(tMax.y - t) < tie) { if (LSOLID(cell + int3(stp.x, 0, 0)) || LSOLID(cell + int3(0, stp.y, 0))) return true; }
        [branch] if (abs(tMax.x - t) < tie && abs(tMax.z - t) < tie) { if (LSOLID(cell + int3(stp.x, 0, 0)) || LSOLID(cell + int3(0, 0, stp.z))) return true; }
        [branch] if (abs(tMax.y - t) < tie && abs(tMax.z - t) < tie) { if (LSOLID(cell + int3(0, stp.y, 0)) || LSOLID(cell + int3(0, 0, stp.z))) return true; }
        #undef LSOLID
        if (tMax.x < tMax.y && tMax.x < tMax.z) { tMax.x += tDelta.x; cell.x += stp.x; }
        else if (tMax.y < tMax.z) { tMax.y += tDelta.y; cell.y += stp.y; }
        else { tMax.z += tDelta.z; cell.z += stp.z; }
    }
    return false;
}
float3 probeLight(float3 rel, float3 n, bool leakCheck, out float wsum)
{
    wsum = 0; float3 acc = 0;
    if (gProbeP.x < 0.5) return 0;
    float S = gProbeO.w; float3 g = (rel - gProbeO.xyz) / S - 0.5; int3 b = int3(floor(g)); float3 f = g - float3(b);
    int3 sideOf = int3(n.x >= 0 ? 0 : 1, n.y >= 0 ? 2 : 3, n.z >= 0 ? 4 : 5);
    [unroll] for (int c = 0; c < 8; c++)
    {
        int3 o = int3(c & 1, (c >> 1) & 1, c >> 2), k = b + o;
        if (any(k < 0) || any(k >= PRN)) continue;
        // its weight first (no memory needed): a probe that would count for almost nothing is left out before its reads and its leak walk
        // (left out, never let in unchecked: a skipped probe can't bring light through a wall)
        float3 pp = gProbeO.xyz + (float3(k) + 0.5) * S, to = pp - rel; float dist = max(length(to), 1e-3);
        float3 tri = lerp(1 - f, f, float3(o));
        float wt = tri.x * tri.y * tri.z;
        float face = (dot(n, to / dist) + 1) * 0.5; wt *= face * face + 0.05;   // probes behind the surface count little
        if (wt < 0.004) continue;
        int3 sl = probeSlot(k); int2 base = int2(sl.x * 6, sl.y + sl.z * 16); float key = probeKey(k);
        float4 fx = gProbes.Load(int3(base.x + sideOf.x, base.y, 0));
        if (abs(fx.a - key) > 0.5) continue;
        bool shut = false; [branch] if (leakCheck && gVoxM.w > 0.5) shut = voxLineBlocked(rel + n * 0.03, pp);
        if (shut) continue;   // a block between the surface and the probe: it can't see this spot (no light through walls or the seams of corners)
        float4 fy = gProbes.Load(int3(base.x + sideOf.y, base.y, 0)), fz = gProbes.Load(int3(base.x + sideOf.z, base.y, 0));
        float3 L = n.x * n.x * fx.rgb + n.y * n.y * fy.rgb + n.z * n.z * fz.rgb;
        acc += L * wt; wsum += wt;
    }
    return wsum > 1e-5 ? acc / wsum : 0;
}
// one probe ray: the light coming back along it (what it hits, lit - or the sky if it gets out)
float3 probeRay(float3 P, float3 r)
{
    float3 o = P - gVoxO.xyz;
    int3 cell = int3(floor(o)), stp = int3(sign(r));
    float3 inv = 1 / max(abs(r), 1e-6) * sign(r + 1e-9);
    float3 tMax = ((float3(cell) + float3(stp > 0)) - o) * inv, tDelta = abs(inv);
    float t = 0; int axis = 1; float range = gProbeP.w;
    bool found = false; uint hitId = 0, hitLayer = 0; float2 hitUV = 0; float3 hitN = 0;
    VoxSkip vsk = voxSkipNew();
    [loop] for (int k = 0; k < 96; k++)
    {
        if (any(cell < 0) || any(cell >= VOXN) || t > range) break;
        uint id = voxAtSkip(cell, vsk);
        if (id != 0)
        {
            float3 hpv = o + r * t;
            float3 hn = axis == 0 ? float3(-stp.x, 0, 0) : axis == 1 ? float3(0, -stp.y, 0) : float3(0, 0, -stp.z);
            int face = axis * 2 + ((axis == 0 ? hn.x : axis == 1 ? hn.y : hn.z) > 0 ? 0 : 1);
            float3 fr = frac(hpv);
            float2 uv = axis == 0 ? float2(hn.x > 0 ? 1 - fr.z : fr.z, 1 - fr.y) : axis == 1 ? float2(fr.x, hn.y > 0 ? fr.z : 1 - fr.z) : float2(hn.z > 0 ? fr.x : 1 - fr.x, 1 - fr.y);
            VoxType vt = gVoxPal[id];
            uint pair = face < 2 ? vt.faces.x : face < 4 ? vt.faces.y : vt.faces.z;
            uint layer = (face & 1) ? (pair >> 16) : (pair & 0xFFFF);
            if (!(vt.info.x == 2 && gVoxTex.SampleLevel(gSamp, float3(uv, layer), 2).a < 0.5)) { found = true; hitId = id; hitLayer = layer; hitUV = uv; hitN = hn; break; }
        }
        if (tMax.x < tMax.y && tMax.x < tMax.z) { t = tMax.x; tMax.x += tDelta.x; cell.x += stp.x; axis = 0; }
        else if (tMax.y < tMax.z) { t = tMax.y; tMax.y += tDelta.y; cell.y += stp.y; axis = 1; }
        else { t = tMax.z; tMax.z += tDelta.z; cell.z += stp.z; axis = 2; }
    }
    float tHit = found ? t : min(t, range); float ot; float3 on, oa;
    if (objectTrace(P, r, tHit, ot, on, oa))   // an object first (a door, a prop): lit like the blocks
    {
        float3 hp = P + r * ot; float sv; float pw;
        return oa * (reflLight(hp, on, float2(0, 0), sv) + probeLight(hp + on * 0.05, on, false, pw) * 0.6);
    }
    if (!found)   // out in the open (or out of reach): the sky, if this place is under it
    {
        float3 end = P + r * tHit;
        return gAmbient.rgb * (0.55 + 0.45 * r.y) * skyAt(end + float3(0, 0.5, 0)) * 1.15;
    }
    float3 hp = P + r * t;
    VoxType vt = gVoxPal[hitId];
    float3 albedo = gVoxTex.SampleLevel(gSamp, float3(hitUV, hitLayer), 3).rgb; TexMat m = gMats[hitLayer];
    float sv; float pw; float3 c = albedo * (reflLight(hp, hitN, float2(0, 0), sv) + probeLight(hp + hitN * 0.05, hitN, false, pw) * 0.6);   // (the probes' own light: more bounces, over time)
    if (vt.info.y > 0) { float3 lc = float3((vt.info.z >> 16) & 255, (vt.info.z >> 8) & 255, vt.info.z & 255) / 255.0; c = (dot(albedo, float3(0.2126, 0.7152, 0.0722)) * lc * 0.85 + albedo * lc * 0.3) * 3.2; }
    float3 gT = glowTint(m.b.w);
    if (gSurf.z > 0.5 && m.a.z > 0) c += albedo * gT * m.a.z * smoothstep(m.a.w, m.a.w + 0.08, sqrt(dot(albedo, float3(0.2126, 0.7152, 0.0722)))) * 3.0;
    if (m.b.z > 0) c += gEmitTex.SampleLevel(gSamp, float3(hitUV, hitLayer), 2).rgb * gT * m.b.z * 2.5;
    return c;
}
// the probes' update (the whole atlas each frame; only every few frames' turn traces, the rest keep what they know)
Texture2D<float4> gProbeOld : register(t38);
float4 PS_ProbeUpdate(SkyOut i) : SV_Target
{
    int2 tx = int2(i.pos.xy); int side = tx.x % 6; int3 slot = int3(tx.x / 6, tx.y % 16, tx.y / 16);
    int3 k = ((slot - int3(gProbeM.xyz)) % PRN + PRN) % PRN;
    float key = probeKey(k);
    float4 old = gProbeOld.Load(int3(tx, 0));
    bool same = abs(old.a - key) < 0.5;
    uint id = (uint)(slot.x + slot.y * 32 + slot.z * 512);
    bool due = ((id * 7u + (uint)gProbeM.w) % max((uint)gProbeP.z, 1u)) == 0;
    if (same && !due) return old;
    if (gVoxM.w < 0.5) return float4(0, 0, 0, -1);
    float3 P = gProbeO.xyz + (float3(k) + 0.5) * gProbeO.w;
    int3 vc = int3(floor(P - gVoxO.xyz));
    if (any(vc < 0) || any(vc >= VOXN) || voxAt(vc) != 0) return float4(0, 0, 0, -1);   // inside a block (or outside the blocks' copy): it can't see
    float3 fn = side == 0 ? float3(1, 0, 0) : side == 1 ? float3(-1, 0, 0) : side == 2 ? float3(0, 1, 0) : side == 3 ? float3(0, -1, 0) : side == 4 ? float3(0, 0, 1) : float3(0, 0, -1);
    float3 ta = abs(fn.y) > 0.5 ? float3(1, 0, 0) : float3(0, 1, 0), tb = cross(fn, ta); ta = cross(tb, fn);
    int N = max((int)gProbeP.y, 1); float rnd = frac(gProbeM.w * 0.618034 + id * 0.1234567 + side * 0.37);
    float3 sum = 0;
    [loop] for (int j = 0; j < N; j++)   // cosine-weighted around this side (as light falls on a surface facing it)
    {
        float u1 = frac((j + 0.5) / N + rnd), u2 = frac(j * 0.618034 + rnd * 7.31);
        float rr = sqrt(u1), ph = u2 * 6.2831853;
        float3 d = normalize(ta * (rr * cos(ph)) + tb * (rr * sin(ph)) + fn * sqrt(max(1 - u1, 0)));
        sum += probeRay(P, d);
    }
    float3 irr = min(sum / N, 32);
    return float4(same ? lerp(old.rgb, irr, 0.3) : irr, key);
}

// a mirror, or the shiny floor drawn as its own reflected view: everything, even animated things and what is behind you. Only a look into that picture
bool planarRefl(float3 P, float3 n, float2 suv, float shine, out float4 c)
{
    c = 0; bool mirror = shine > 0.999;
    if (!((mirror || gPlanar.x > 0.5) && gRefl.w > 0.5 && abs(dot(P, gMirror.xyz) + gMirror.w) < 0.08 && dot(n, gMirror.xyz) > 0.9)) return false;
    float f0 = mirror ? 0.9 : 0.02 + 0.6 * shine, F = f0 + (1 - f0) * pow(1 - saturate(dot(n, -normalize(P))), 5), amount = mirror ? 1 : saturate(shine * 1.2);
    float2 wob = mirror ? 0 : (n - gMirror.xyz).xz * float2(0.06, -0.06);   // bumps and ripples bend it a little
    float ms = gPlanar.z > 0 ? gPlanar.z : 1;   // (drawn smaller in the rain: only that corner of its picture)
    c = float4(gMirrorView.SampleLevel(gClamp, min(saturate(suv + wob), 0.998) * ms, 0).rgb * F * amount, F * amount * 0.5); return true;
}
// gMinLight.w < 1: drawn smaller (only the reflection: rgb what it adds, a how much of the picture it covers), then PS_ReflComp lays it over
float4 PS_Reflect(SkyOut i) : SV_Target
{
    float rs = gMinLight.w > 0.01 ? gMinLight.w : 1; bool small = true;   // (always into its own picture: PS_ReflComp lays it over, blurred as rough as each surface is)
    // reusing reflections (ChunkCB here: gOffset.z 1 = on, y which colour of the checkerboard this frame, w the picture's width): only one colour
    // is traced, packed side by side into a picture half as wide, so every thread of the card traces (a checkerboard skipped in place leaves half
    // of each group waiting on the other half). PS_ReflTemp unpacks it and fills the other colour from the frame before (or its traced neighbours)
    float2 ppos = i.pos.xy, pndc = i.ndc;
    if (gOffset.z > 0.5)
    {
        float x = floor(i.pos.x) * 2 + ((int(i.pos.y) + int(gOffset.y)) & 1);
        if (x >= gOffset.w) return 0;
        ppos.x = x + 0.5; pndc.x = ppos.x / gOffset.w * 2 - 1;
    }
    int2 px = int2(min(ppos / rs, gDepth.zw - 1));
    float3 scene = gHdr.Load(int3(px, 0)).rgb;
    float4 g = gSurface.Load(int3(px, 0));
    float shine = g.a;
    if (shine < 0.02 || gRefl.x < 0.5) return small ? float4(0, 0, 0, 0) : float4(scene, 1);
    float3 n = normalize(g.xyz * 2 - 1);
    float3 dir = normalize(gCamF.xyz + gCamR.xyz * (pndc.x * gProj.x * gProj.y) + gCamU.xyz * (pndc.y * gProj.x));
    float zb = gSceneDepth.Load(int3(px, 0));
    float dist = linDepth(zb) / max(dot(dir, gCamF.xyz), 1e-3);
    float3 P = dir * dist;                                   // the surface, relative to the camera
    float3 r = reflect(dir, n);
    bool mirror = shine > 0.999;
    float2 suv = (float2(px) + 0.5) / gDepth.zw;
    float NdotV = saturate(dot(n, -dir));
    float f0 = mirror ? 0.9 : 0.02 + 0.6 * shine;
    float F = f0 + (1 - f0) * pow(1 - NdotV, 5);
    float amount = mirror ? 1 : saturate(shine * 1.2);
    { float4 pc; if (planarRefl(P, n, suv, shine, pc)) return pc; }   // no rays needed (they'd be thrown away)
    sReach = gRefl.z * lerp(0.3, 1, shine * shine);   // (rough: blurred anyway, so near things are what shows - the rays stop sooner)
    sVoxReach = lerp(gRefl.z * 1.5, sReach * 1.5, saturate(gAlbedo.Load(int3(px, 0)).a * 5));   // (through the blocks: as rough as it really is. A sharp one's far things stood out: cut off at 60 blocks, out of a hall's door there was a strip of ground and then nothing)

    float2 huv = 0; float travelled = 0;
    bool rtOn = (((uint)gVoxM.w) & 3u) == 3u;   // ray traced reflections: the blocks first; the screen only where they find nothing (models, enemies...)
    bool hit = rtOn ? false : traceScreen(P, n, r, dist, ppos, huv, travelled);

    // where the ray finds nothing on screen: the sky (only if this spot is under the open sky, else a dim guess)
    float open = skyExposed(P + n * 0.3);
    if (gSkyVolO.w > 0.5) open = max(open, saturate(skyAt(P + n * 0.5) * 1.3));                       // block by block: a slope or slab is not a roof over itself
    else if (abs(n.y) < 0.9) open = max(open, skyExposed(P + n * 0.3 + float3(0, 1.05, 0)));          // (no sky light volume: look just above it)
    float3 fallback = (skyColor(r) * lerp(0.15, 1, open * saturate(r.y * 4 + 0.6)) + gAmbient.rgb * 0.15 * (1 - open)) * skyVis(P, n);
    float edge = 0;
    if (hit) { float2 e = min(huv, 1 - huv); edge = saturate(min(e.x, e.y) * 12) * saturate(1 - travelled / reflReach()); }   // fade near the picture's edges
    float3 cooked; bool inRoom = cookProbe(P + n * 0.05, r, saturate(1 - shine), cooked);   // the cooked world: this room's reflection picture
    float farK = inRoom ? saturate((dist - gCook.z) / max(gCook.w - gCook.z, 1)) : 0;          // far away it takes over from the rays
    if (inRoom) fallback = cooked;
    if (edge < 0.99 && farK < 0.999)   // off screen / behind you: the blocks themselves
    {
        // the surface's real (flat) direction from the depth next to it: bumps and slopes must not start the ray inside the block
        int2 pr = min(px + int2(1, 0), int2(gDepth.zw) - 1), pd = min(px + int2(0, 1), int2(gDepth.zw) - 1);
        float2 nr = (float2(pr) + 0.5) / gDepth.zw * float2(2, -2) + float2(-1, 1), nd = (float2(pd) + 0.5) / gDepth.zw * float2(2, -2) + float2(-1, 1);
        float3 dr = normalize(gCamF.xyz + gCamR.xyz * (nr.x * gProj.x * gProj.y) + gCamU.xyz * (nr.y * gProj.x)), dd = normalize(gCamF.xyz + gCamR.xyz * (nd.x * gProj.x * gProj.y) + gCamU.xyz * (nd.y * gProj.x));
        float3 Pr = dr * linDepth(gSceneDepth.Load(int3(pr, 0))) / max(dot(dr, gCamF.xyz), 1e-3), Pd = dd * linDepth(gSceneDepth.Load(int3(pd, 0))) / max(dot(dd, gCamF.xyz), 1e-3);
        float3 ng = cross(Pd - P, Pr - P); ng = dot(ng, ng) > 1e-12 ? normalize(ng) : n;
        if (dot(ng, -dir) < 0) ng = -ng;
        if (dot(ng, n) < 0.3 || length(Pr - P) > dist * 0.05 || length(Pd - P) > dist * 0.05) ng = n;   // (an edge next to it: trust the surface's own)
        float3 rv = r; float rn = dot(rv, ng); if (rn < 0.03) rv = normalize(rv + ng * (0.03 - rn));   // never into the surface
        float3 vc; bool vh = voxelTrace(P + ng * 0.03, ng, rv, ppos, vc); float vt = sVoxT;
        if (vh) fallback = lerp(vc, fallback, farK);
        else if (rtOn && !inRoom && gWeather2.w > 0.5) fallback = lerp(fallback, skyColor(rv), skyExposed(P + rv * sVoxEnd + float3(0, 0.5, 0)));   // it met nothing and ended under the open sky: that is what is there, also seen from inside a hall (it used to be a dim guess, as if of a ceiling)
        if (rtOn)   // the screen too: where it finds something nearer than the blocks (objects, enemies - they aren't in the blocks), or the blocks found nothing
        {
            float keepReach = sReach; if (vh) sReach = min(reflReach(), vt + 1.6);   // (the screen walk stops where the blocks were hit: what it finds past that is thrown away)
            hit = traceScreen(P, n, r, dist, ppos, huv, travelled);
            sReach = keepReach;
            if (hit && vh && travelled >= vt - 0.4 + (sVoxSmooth ? 1.2 : 0)) hit = false;   // (smooth ground: the screen's own, true surface - the cube copy reaches up to a block nearer)
            if (hit) { float2 e = min(huv, 1 - huv); edge = saturate(min(e.x, e.y) * 12) * saturate(1 - travelled / reflReach()); }
        }
    }
    float3 refl = fallback;
    if (hit) refl = lerp(fallback, gHdr.SampleLevel(gClamp, huv, 0).rgb, edge);
    if (small) return float4(refl * F * amount, F * amount * 0.5);
    return float4(scene * (1 - F * amount * 0.5) + refl * F * amount, 1);
}
// the smaller reflections laid over the full picture (only on shiny pixels)
Texture2D gReflLow : register(t34);
float4 PS_ReflComp(SkyOut i) : SV_Target
{
    int2 px = int2(i.pos.xy);
    float3 scene = gHdr.Load(int3(px, 0)).rgb;
    if (gSurface.Load(int3(px, 0)).a < 0.02 || gRefl.x < 0.5) return float4(scene, 1);
    float2 uv = (float2(px) + 0.5) / gDepth.zw;
    float4 r = gReflLow.SampleLevel(gClamp, uv, 0);
    float rough = saturate(gAlbedo.Load(int3(px, 0)).a);
    if (rough > 0.02 && r.a > 0.001)   // rough: the reflection blurred (a disc of samples, only from shiny spots), as blurry as the surface is rough
    {
        float rad = rough * rough * 0.05 + rough * 0.012; float3 s = r.rgb; float wa = r.a;
        [unroll] for (int k = 0; k < 12; k++)
        {
            float ang = k * 2.39996 + frac(52.9829189 * frac(dot(i.pos.xy, float2(0.06711056, 0.00583715)))) * 6.2832, dk = sqrt((k + 0.5) / 12);
            float4 q = gReflLow.SampleLevel(gClamp, uv + float2(cos(ang), sin(ang) * gDepth.z / gDepth.w) * rad * dk, 0);
            s += q.rgb; wa += q.a;
        }
        float3 refl = s / max(wa * 2, 1e-4);   // (rgb is reflection x amount, a half the amount: the reflection itself, averaged)
        float a = r.a * (1 - rough * 0.35);    // rough surfaces show their reflection a little less
        return float4(hdrSafe(scene * (1 - a) + refl * a * 2), 1);
    }
    return float4(hdrSafe(scene * (1 - r.a) + r.rgb), 1);
}

// ---------------------------------------------------------------- the shore's foam
// how close the shore is: 1 right at it, 0 about 1.6 blocks out. From the water map (where the water ends, all round it - your own bank too: two rings of
// eight looks; which way the land lies adds up, so the two banks of a narrow stream do not make it all white), from how shallow it is (slopes), and
// from what stands in it just behind
float shoreAt(float3 rel, float thick, float3 dir, float dist)
{
    float s = max(saturate(1 - thick * abs(dir.y) / 0.55), saturate(1 - thick / 0.5) * 0.85);
    [branch] if (gWater.z > 0.5 && dist < 60)
    {
        float4 w = mul(float4(rel, 1), gWaterVP); float2 uv = float2(w.x, -w.y) * 0.5 + 0.5; const float px = length(float2(gWaterVP[0][0], gWaterVP[2][0])) * 0.5;   // px: a block on the map
        [branch] if (all(uv > px * 2) && all(uv < 1 - px * 2))
        {
            float2 v1 = 0, v2 = 0; const float z = w.z + 0.35 / 699;   // (lower than this: no water here, or it falls)
            [loop] for (int k = 0; k < 8; k++)
            {
                float2 d; sincos((k + 0.25) * 0.78539816, d.y, d.x);   // (a quarter turn off: along the blocks' sides each look counts at another distance - no steps)
                v1 += d * gWaterMap.SampleCmpLevelZero(gShadowSamp, uv + d * px * 0.5, z); v2 += d * gWaterMap.SampleCmpLevelZero(gShadowSamp, uv + d * px * 1.6, z);
            }
            float2 m = saturate(float2(length(v1), length(v2)) / 2.3), e = 1 - sqrt(1 - m * m);   // (a straight shore r x away: m = sqrt(1 - x x))
            s = max(s, (e.x + e.y) * 0.5 * saturate((60 - dist) / 15));
        }
    }
    return saturate(s);
}
// a bright line at the shore that breathes, a thin web of foam farther out, and now and then a little wave rolling in. dens: how much foam is about
float shoreFoam(float2 p, float shore, float t, float dist, out float dens)
{
    float n = gNoise.SampleLevel(gLinear, float3(p.x * 0.03 + t * 0.004, p.y * 0.03, 0.61), 0).x, n2 = smoothstep(0.2, 0.8, gNoise.SampleLevel(gLinear, float3(p.x * 0.11 + 3.1, p.y * 0.11 - t * 0.006, 0.23), 0).x);
    float lap = 0.5 + 0.5 * sin(t * 1.1 + n * 14), edge = smoothstep(0.72 - 0.16 * lap, 1, shore), lace = smoothstep(0, 0.5, shore) * (0.19 + 0.08 * lap);
    float ph = frac(t * 0.10 + n * 2.2), b = (shore - ph) * 6, wave = exp(-b * b) * saturate(ph * 4) * saturate((1 - ph) * 5);
    dens = (edge * 0.36 + lace + wave * 0.15) * (0.6 + 0.8 * n2) * saturate(shore * 8);
    float c = causticCells(p * 1.15, t * 0.45) * 0.6, fine = saturate(1.5 - dist / 24);   // (far away the small web would only flicker)
    float c2 = 0.3; [branch] if (fine > 0) c2 = lerp(0.3, causticCells(p * 3.1 + float2(3.7, 0), t * 0.6), fine);
    return smoothstep(-0.03, 0.2, dens - c - c2 * 0.4) * (0.55 + 0.45 * smoothstep(0, 0.8, shore));
}

// ---------------------------------------------------------------- water: waves, what is under it (bent, and bluer the deeper), reflections
float4 PS_Water(VSOut i, bool front : SV_IsFrontFace) : SV_Target
{
    fadeClip(i.fade, i.pos.xy);
    float3 wp = gCamPos.xyz + i.rel; float t = gVolume.z;
    float3 n = front ? i.n : -i.n;
    if (abs(i.n.y) > 0.5)   // waves on top: two layers of moving noise plus a slow swell
    {
        float2 q1 = gNoise.SampleLevel(gLinear, float3(wp.x * 0.06 + t * 0.025, wp.z * 0.06, t * 0.015), 0).xy - 0.5;
        float2 q2 = gNoise.SampleLevel(gLinear, float3(wp.x * 0.21 - t * 0.04, wp.z * 0.21 + t * 0.03, 0.37 + t * 0.02), 0).xy - 0.5;
        float2 slope = q1 * 0.30 + q2 * 0.16 + float2(sin(wp.x * 0.8 + wp.z * 0.35 + t * 1.5), cos(wp.z * 0.9 - wp.x * 0.3 + t * 1.2)) * 0.035;
        if (gWeather.x > 0.02 && n.y > 0 && front) slope += rainRipples(wp.xz, t) * 1.6 * saturate(gWeather.x * 1.5) * skyExposed(i.rel + float3(0, 0.3, 0)) * saturate(1 - length(i.rel) / 50);   // rain: rings where drops land
        [unroll] for (int k = 0; k < 8; k++)   // shots and splashes: rings spreading from where they hit
        {
            float4 sp = gSplash[k]; if (sp.w < 0 || sp.w > 2.5 || abs(i.rel.y - sp.y) > 0.8) continue;
            float2 d = i.rel.xz - sp.xz; float r = length(d), front0 = sp.w * 2.6;
            float ring = sin((r - front0) * 9) * exp(-pow((r - front0) * 1.6, 2)) * (1 - sp.w / 2.5) * 0.55;
            slope += d / max(r, 1e-3) * ring;
        }
        n = normalize(float3(slope.x, n.y > 0 ? 1 : -1, slope.y));
    }
    float dist = length(i.rel); float3 dir = i.rel / max(dist, 1e-4), v = -dir;
    float2 suv = i.pos.xy / gDepth.zw;
    float waterZ = dot(i.rel, gCamF.xyz);
    // what is under the surface, bent by the waves
    float2 ruv = suv + n.xz * 0.035 * saturate(1 - dist / 90);
    float sceneZ = linDepth(gSceneDepth.Load(int3(ruv * gDepth.zw, 0)));
    if (sceneZ < waterZ) { ruv = suv; sceneZ = linDepth(gSceneDepth.Load(int3(suv * gDepth.zw, 0))); }
    float thick = front ? max(sceneZ - waterZ, 0) / max(dot(dir, gCamF.xyz), 0.2) : 0.4;
    float3 behind = gHdr.SampleLevel(gClamp, ruv, 0).rgb;
    float3 absorb = exp(-thick * float3(0.40, 0.10, 0.065));                        // red goes first: deep water is blue-green
    float3 deep = (gAmbient.rgb * 0.5 + gSunColor.rgb * 0.08) * float3(0.04, 0.22, 0.28);
    float3 refr = behind * absorb + deep * (1 - absorb);
    // what it mirrors
    float3 r = reflect(dir, n);
    if (front && r.y < 0.02) r.y = 0.02;
    float open = skyExposed(i.rel + float3(0, 0.3, 0));
    float wsv = skyVis(i.rel, float3(0, 1, 0)); deep *= wsv; refr = behind * absorb + deep * (1 - absorb);
    float NdotV = saturate(abs(dot(n, v)));
    float F = front ? 0.02 + 0.98 * pow(1 - NdotV, 5) : 0.08;
    float3 refl;
    [branch] if (front && gRefl.w > 0.5 && gPlanar.x > 0.5 && abs(dot(i.rel, gMirror.xyz) + gMirror.w) < 0.2 && gMirror.y > 0.9)   // this water is the reflected floor: everything mirrored (and no rays, which would only be thrown away)
    {
        float2 suvw = (i.pos.xy) / gDepth.zw + (n.xz - gMirror.xz) * float2(0.05, -0.05);
        refl = gMirrorView.SampleLevel(gClamp, min(saturate(suvw), 0.998) * (gPlanar.z > 0 ? gPlanar.z : 1), 0).rgb;
    }
    else
    {
        refl = skyColor(r) * lerp(0.25, 1, open) * wsv;
        const float seen = saturate((F - 0.035) / 0.035);   // (looking down into it, water mirrors 2 to 3 percent: the sky's colour is enough there)
        [branch] if (front && gRefl.x > 0.5 && seen > 0)
        {
            float3 vc, rr = refl; bool vhit = voxelTrace(i.rel, n, r, i.pos.xy, vc);   // the blocks around (ray traced reflections on), off screen too
            float vt = sVoxT; if (vhit) rr = vc;
            float2 huv; float travelled; bool ssr = traceScreen(i.rel, n, r, dist, i.pos.xy, huv, travelled);   // the screen: where the blocks found nothing, or it found something nearer (objects)
            if (ssr && vhit && travelled >= vt - 0.4 + (sVoxSmooth ? 1.2 : 0)) ssr = false;
            if (ssr) { float2 e = min(huv, 1 - huv); rr = lerp(rr, gHdr.SampleLevel(gClamp, huv, 0).rgb, saturate(min(e.x, e.y) * 12) * saturate(1 - travelled / gRefl.z)); }
            refl = lerp(refl, rr, seen);
        }
    }
    float3 c = lerp(refr, refl, F);
    const float glint = front ? pow(saturate(dot(r, gSunDir.xyz)), 600) * 12 : 0;
    [branch] if (glint > 0.0005) c += gSunColor.rgb * glint * shadowAt(i.rel, float3(0, 1, 0), 1, i.pos.xy);   // sun glint (its shadow only where there is one)
    if (front && gWater2.x > 0.5 && i.n.y > 0.5)   // the shore: foam where it gets shallow, lapping in and out; the very edge fades into what is under it
    {
        [branch] if (dist < 80)
        {
            const float shore = shoreAt(i.rel, thick, dir, dist);
            [branch] if (shore > 0.01)
            {
                float2 fp = wp.xz; if (gAA.w > 0.5) fp = (floor(fp * gAA.w) + 0.5) / gAA.w;   // (pixelated shadows: the foam in the same pixel grid)
                float dens; float fm = shoreFoam(fp, shore, t, dist, dens) * saturate((80 - dist) / 30);
                c += (gAmbient.rgb * wsv + gSunColor.rgb * saturate(gSunDir.y) * 0.3 * open) * float3(0.55, 0.8, 0.8) * dens * 0.1;   // (tiny bubbles under it: the water a little milky)
                [branch] if (fm > 0.002)   // (the sun's shadow only where there is foam)
                {
                    float3 foamLit = gSunColor.rgb * saturate(gSunDir.y) * shadowAt(i.rel, float3(0, 1, 0), saturate(gSunDir.y), i.pos.xy) + gAmbient.rgb * wsv;
                    c = lerp(c, foamLit * 0.72, fm * 0.82);
                }
            }
        }
        c = lerp(behind, c, saturate(thick * 6));
    }
    float f = saturate((dist - gFogRange.x) / max(gFogRange.y - gFogRange.x, 1));
    return float4(hdrSafe(lerp(c, skyColor(dir), f * f)), 1);
}

// ---------------------------------------------------------------- volumetrics: clouds and ground fog over the picture
float ign(float2 px) { return frac(52.9829189 * frac(dot(px, float2(0.06711056, 0.00583715)))); }   // even per-pixel noise: no banding

// the helmet's and the arm cannon's depth copied into the world's depth without the water (so effects drawn against it stay behind them)
// hiding what is behind other things: the depth made small (160 x 90), each cell the farthest depth under it. The processor reads it a
// couple of frames later: a chunk whose nearest point is behind the farthest depth everywhere it would cover can't be seen
float PS_HiZ(SkyOut i) : SV_Target
{
    float2 s = gDepth.zw / float2(160, 90);
    int2 o = int2(i.pos.xy), a = int2(floor(o * s)), b = min(int2(ceil((o + 1) * s)), int2(gDepth.zw));
    float m = 0;
    [loop] for (int y = a.y; y < b.y; y++) [loop] for (int x = a.x; x < b.x; x++) m = max(m, gSceneDepth.Load(int3(x, y, 0)));
    return m;
}
void PS_HudDepth(SkyOut i, out float depth : SV_Depth)
{
    float z = gSceneDepth.Load(int3(i.pos.xy, 0));
    if (z > 0.0021) discard;
    depth = z;
}
// ---- the fog grid (smooth fog): a small 3D grid that follows the camera (160 x 90 cells across the screen, 64 deep, finer near you).
// Each frame every cell looks at one spot inside it (a different one each frame) and blends that with what it knew (the cell it was
// in the frame before), then each column is added up front to back. The picture just looks it up at its distance.
// (its numbers: in CookCB, b13)
Texture3D gFogGrid : register(t49);   // added up: rgb what the air adds up to this depth, a what it lets through
Texture3D gFogHist : register(t50);   // the frame before's cells: rgb light given off, a how thick
RWTexture3D<float4> gFogCellW : register(u0);
RWTexture3D<float4> gFogSumW : register(u1);
float fogT(float z) { float k = z / gFogG.z; return gFogR.x * k * k; }            // a slice's start (blocks from the camera)
float fogZ(float t) { return sqrt(saturate(t / gFogR.x)) * gFogG.z; }            // ... and back
float3 fogDir(float2 cell)   // the view ray through this spot of the grid (cell coordinates)
{
    float2 ndc = cell / gFogG.xy * float2(2, -2) + float2(-1, 1);
    return normalize(gCamF.xyz + gCamR.xyz * (ndc.x * gProj.x * gProj.y) + gCamU.xyz * (ndc.y * gProj.x));
}
// ---- fog in the hills: scraps and banks of cloud in a band of heights. The land stands in it and pokes out by itself; its own pass, in front of the clouds
float hillFogAt(float3 p, float eat)   // p: world position; how thick (per block). eat: how much the fine wisps tear out of it
{
    float h = (p.y - gHill.y) / (gHill.z - gHill.y);
    float3 q = float3(p.x + p.y * 0.7, p.y * 1.7, p.z - p.y * 0.4) * gHill2.x + float3(gHill2.y, 0, gHill2.z);   // (leaning and pressed flat: long shreds along the slope)
    float2 n = gNoise.SampleLevel(gLinear, q, 0).rg, f = gNoise.SampleLevel(gLinear, q * 5 + float3(gHill2.y * 3, 0, 0), 0).rg;
    float w = h + (n.y - 0.45) * 0.7 + (f.x - 0.5) * 0.25;   // (its upper and lower side go up and down: no lid, no floor)
    float shape = saturate(h * 5) * saturate((1 - h) * 4) * saturate(w * 2.6) * saturate((1.05 - w) * 2.2);
    float d = saturate((n.x * 0.75 + n.y * 0.25 - (0.66 - 0.5 * gHill.w)) / 0.26) * shape;
    return saturate(d - (1 - f.y) * 0.95 * eat * (1 - d)) * gHill.x;
}
float bankBelow(float x) { x = max(x, 0); return x < 1 ? x * x * x * (1 - 0.5 * x) : x - 0.5; }   // (all of a smoothstep from 0 up to x)
float3 hillLit(float mu, float od, float3 sky, float t)   // its light: the sun through what lies before it (od), the sky; far away it takes the haze's colour, as the land does
{
    float phase = lerp(phaseHG(mu, -0.2), phaseHG(mu, 0.6), 0.6) * 12.566, dark = 1 - gWeather.z * 0.6;
    float3 amb = (lerp(gSkyHorizon.rgb, gSkyTop.rgb, 0.5) * 0.45 + gAmbient.rgb * 0.45) * dark + gWeather2.y * float3(0.8, 0.9, 1.2);
    return lerp(gSunColor.rgb * phase * 0.32 * dark * (exp(-od) + 0.3 * exp(-od * 0.25)) + amb, sky, saturate((t - gFogRange.x) / max(gFogRange.y - gFogRange.x, 1)) * 0.8);
}
// how much of a spot of the air the sun reaches (the light shafts): four looks spread through the whole spot, not one - under leaves a single look
// said sun, shadow, sun, shadow from frame to frame. Past the shadow map's safe reach (it is drawn anew when he has moved a fifth of it) it fades to open sky.
// s0: where the camera is on the map, sd / sx / sy: a block along the column, across it, down it (the map looks straight along the sun: all plain additions)
float fogSun(float3 s0, float3 sd, float3 sx, float3 sy, float t0, float t1, float3 rnd, float open)
{
    float reach = gCascR.w * 0.78, near = saturate((reach - t0) / max(reach * 0.2, 1)), s = 0;
    if (near <= 0) return open;
    [unroll] for (int k = 0; k < 4; k++)
    {
        float3 r = frac(rnd + k * float3(0.8191725, 0.6710436, 0.5497005));   // (spread evenly in all three directions)
        float3 sp = s0 + (sd + sx * r.x + sy * r.y) * lerp(t0, t1, (k + r.z) / 4); float2 uv = float2(sp.x, -sp.y) * 0.5 + 0.5;
        s += all(uv > 0) && all(uv < 1) && sp.z < 1 ? gShadow.SampleCmpLevelZero(gShadowSamp, float3(uv, 3), sp.z - 0.001) : open;
    }
    return lerp(open, s / 4, near);
}
// yc: the camera's height plus this cell's lower end, middle and upper end: the mist is what the whole cell holds, not what one random spot of it does (that was grain)
float4 fogCell(float3 rel, float3 dir, float t, float sunIn, float3 yc)   // sunIn: the sun there (below 0: one look, as it was)   // what one spot of the air gives off (rgb, per block) and how thick it is (a)
{
    float y = gCamPos.y + rel.y;
    float3 E = 0; float sigma = 0;
    if ((gVolume.y > 0 || gEnv.w > 0 || gLookFog.x > 0) && t < 192)
    {
        float dl = (lookFogAt(yc.x) + lookFogAt(yc.y) * 4 + lookFogAt(yc.z)) / 6;
        float d = gVolume.y * dot(exp(-max(yc - 1, 0) / 7), float3(1, 4, 1) / 6) + gVolume.y * 0.06 + gEnv.w + dl;
        float open = gOcc.x > 0.5 ? skyAt(rel) : 1;
        float sun = sunIn < 0 ? open : sunIn;
        if (gSunDir.w > 0.5 && sunIn < 0)
        {
            float4 sp = mul(float4(rel, 1), gCascVP[3]);
            float2 uv = float2(sp.x, -sp.y) * 0.5 + 0.5;
            if (all(uv > 0) && all(uv < 1) && sp.z < 1) sun = gShadow.SampleCmpLevelZero(gShadowSamp, float3(uv, 3), sp.z - 0.001);
        }
        float mu = dot(dir, gSunDir.xyz);
        float phase = lerp(phaseHG(mu, 0.55), phaseHG(mu, 0), 0.4) * 12.566;
        float3 amb = gAmbient.rgb * 0.55 * (1 - gWeather.z * 0.4);
        float3 tint = lerp(float3(1, 1, 1), gLookFogCol.rgb * 1.6, dl / max(d, 1e-4));
        E += ((gSunColor.rgb * sun * phase * 0.18 * gOcc.z + amb * open) * tint) * d + gLookFogCol.rgb * gLookFogCol.w * dl;
        sigma += d;
    }
    if (gHill.x > 0 && gHill2.w < 0.5 && gFogJ.z > 0 && t < 192 && gCamPos.y + rel.y > gHill.y && gCamPos.y + rel.y < gHill.z)   // the fog in the hills, near you: here it is steady and ends exactly at what stands in it (on the small picture every blade of grass made it jump)
    {
        float3 p = gCamPos.xyz + rel; float reach = max(gFogRange.y, 200) * 1.1;
        float d = hillFogAt(p, saturate(1.3 - t / reach)) * saturate((reach - t) / (reach * 0.25)) * lerp(gOcc.x > 0.5 ? gOcc.y : 1, 1, saturate(t / 60));
        if (d > 1e-5) { E += hillLit(dot(dir, gSunDir.xyz), hillFogAt(p + gSunDir.xyz * 16, 0) * 32, lerp(gSkyHorizon.rgb, gSkyTop.rgb, pow(saturate(dir.y), 0.45)), t) * d; sigma += d; }
    }
    if (gWeather.x > 0.02 && t < 192)   // rain in the air: grey sheets sweeping across far away, a spray hanging over the ground where it lands
    {
        float open = gOcc.x > 0.5 ? skyAt(rel) : 1;
        float dr = gWeather.x * (0.0012 + 0.009 * rainCurtain(rel) * saturate((t - 12) / 30)) * open;
        bool kn; float g = groundBelow(rel, kn);
        float hs = gFogJ.z > 0 ? max(0.6, t * gProj.x * 0.016) : 0.6;   // (no thinner than one cell of the grid is high out there: else it was in it one frame and out the next)
        if (kn) dr += gWeather.x * gWeather.x * 0.05 * (0.6 / hs) * exp(-max(rel.y - g, 0) / hs) * open * saturate(1 - t / 90);
        E += (gAmbient.rgb * 0.9 + gSunColor.rgb * 0.1 + gWeather2.y * float3(1.6, 1.7, 2.2)) * dr; sigma += dr;
    }
    E += lavaAir(rel) * (0.02 + sigma * 2);   // hot air over lava glows
    { float4 af = ambFogAt(rel); if (af.a > 0.001) { float d2 = af.a * 0.05; E += af.rgb * d2; sigma += d2; } }   // an ambient light's room: its own fog
    float airLights = max(gLookFog.w, gWeather.x * 0.6 * gEnv.x);   // (rain: wet air - lamps get a halo)
    if (airLights > 0.001 && gCl0.x > 0.5 && t < gFogR.w)   // lights glowing in the air
    {
        float dens = 0.012 + gVolume.y * exp(-max(y - 1, 0) / 7) * 0.5 + gEnv.w + lookFogAt(y) * 2 + gWeather.x * 0.02;
        uint2 cl = gClusters[clusterOf(rel)]; float3 Ls = 0;
        [loop] for (uint j = 0; j < min(cl.y, 12u); j++)
        {
            LightData L = gLightBuf[gClusterIdx[cl.x + j]];
            int kind = (int)round(L.col.w) & 63; if (kind >= 32) kind -= 32; if (kind >= 16) kind -= 16; if (kind >= 8) continue; int type = kind & 7;
            float3 lp = L.pos.xyz;
            if (type == 2) { float3 a = lp - L.ext.xyz, ab = L.ext.xyz * 2; lp = a + ab * saturate(dot(rel - a, ab) / max(dot(ab, ab), 1e-4)); }
            if (type == 3) lp = clamp(rel, lp - L.ext.xyz, lp + L.ext.xyz);
            float3 Lv = lp - rel; float d = length(Lv); if (d >= L.pos.w) continue;
            float att = 1 - d / L.pos.w; att *= att; att /= 1 + d * d * 0.15;
            if (type == 1) { float c = dot(-Lv / max(d, 1e-4), L.dir.xyz), c0 = L.dir.w; att *= smoothstep(c0, c0 + (1 - c0) * 0.35, c) * 2.5; }
            if (att < 0.02) continue;
            if (L.ext.w >= 0) att *= lightShadow(L, rel, type);
            Ls += L.col.rgb * att;
        }
        E += Ls * airLights * 0.8 * dens;
    }
    return float4(E, sigma);
}
void PS_FogGrid(SkyOut i)   // one column of the grid per pixel (the grid's size as the picture)
{
    uint2 xy = uint2(i.pos.xy);
    float3 rnd = float3(gFogJ.xy, gFogR.y);   // this frame's spot in the cell. Each column at its own: all of them shifting together made the whole fog pulse
    if (gFogJ.z > 0) rnd = frac(rnd + float3(frac(dot(float2(xy), float2(0.7548777, 0.5698403))), frac(dot(float2(xy), float2(0.5698403, 0.7548777))), ign(float2(xy))));
    float2 cell = float2(xy) + rnd.xy;
    float3 dir = fogDir(cell);
    float3 S = 0; float T = 1;
    float3 dirC = gFogJ.z > 0 ? fogDir(float2(xy) + 0.5) : dir;   // (the cell's middle)
    bool shafts = gFogJ.z > 0 && gSunDir.w > 0.5 && (gVolume.y > 0 || gEnv.w > 0 || gLookFog.x > 0);
    float3 s0 = mul(float4(0, 0, 0, 1), gCascVP[3]).xyz, d0 = fogDir(float2(xy)), sd = mul(float4(d0, 1), gCascVP[3]).xyz - s0;
    float3 sx = mul(float4(fogDir(float2(xy) + float2(1, 0)), 1), gCascVP[3]).xyz - s0 - sd, sy = mul(float4(fogDir(float2(xy) + float2(0, 1)), 1), gCascVP[3]).xyz - s0 - sd;
    int D = (int)gFogG.z;
    [loop] for (int z = 0; z < D; z++)
    {
        float t0 = fogT(z), t1 = fogT(z + 1), t = lerp(t0, t1, gFogJ.z > 0 ? frac(rnd.z + z * 0.618034) : gFogR.y);
        float3 rel = dir * t;
        float sun = -1; if (shafts && t < 192) sun = fogSun(s0, sd, sx, sy, t0, t1, rnd, gOcc.x > 0.5 ? skyAt(rel) : 1);
        float4 c = fogCell(rel, dirC, t, sun, gFogJ.z > 0 ? gCamPos.y + dirC.y * float3(t0, (t0 + t1) * 0.5, t1) : (gCamPos.y + rel.y).xxx);
        if (gFogR.z > 0)   // what this spot was the frame before: where it was on that frame's grid
        {
            float3 relP = (gFogJ.z > 0 ? dirC * ((t0 + t1) * 0.5) : rel) + gHistCam.xyz;
            float4 h = mul(float4(relP, 1), gHistVP);
            if (h.w > 1e-3)
            {
                float2 uv = float2(h.x, -h.y) / h.w * 0.5 + 0.5;
                float w = fogZ(length(relP)) / gFogG.z;
                if (all(uv > 0) && all(uv < 1) && w < 1)
                {
                    float4 old = gFogHist.SampleLevel(gClamp, float3(uv, w), 0);
                    // what the frame before had here is only kept where it still looks like now: a shadow moving through the fog (a ship flying past,
                    // followed by a cutscene's camera) must not leave its old place behind as a dark, blocky ghost
                    float e0 = dot(max(c.rgb, 0), 0.3333), e1 = dot(max(old.rgb, 0), 0.3333), s0 = max(c.a, 0), s1 = max(old.a, 0);
                    float diff = max(abs(e0 - e1) / (max(e0, e1) + 1e-4), abs(s0 - s1) / (max(s0, s1) + 1e-4));
                    // (never all of it: what differs is mostly this frame's other spot in the cell - leaves' shadows, thin layers - and without any memory it flickered)
                    c = lerp(c, old, gFogR.z * max(saturate(1.6 - diff * 2), gFogJ.z));
                }
            }
        }
        c = max(c, 0);
        gFogCellW[uint3(xy, z)] = c;
        float ds = t1 - t0, a = exp(-c.a * ds);
        S += T * (c.a > 1e-5 ? c.rgb / c.a * (1 - a) : c.rgb * ds); T *= a;
        gFogSumW[uint3(xy, z)] = float4(hdrSafe(S), T);
    }
}
float4 fogGridAt(float2 ndc, float dist)   // the air between the camera and this far along the pixel's ray: rgb added, a let through
{
    float zc = fogZ(min(dist, gFogR.x));
    float2 uv = ndc * float2(0.5, -0.5) + 0.5;
    float4 g;
    if (gFogJ.z > 0)   // smooth in all three directions (a cubic B-spline out of eight looks): the plain look showed the cells as specks and their shells as rings
    {
        float3 p = float3(uv * gFogG.xy, zc - 0.5) - 0.5, b = floor(p), f = p - b, f2 = f * f, f3 = f2 * f;
        float3 w0 = (1 - 3 * f + 3 * f2 - f3) / 6, w1 = (4 - 6 * f2 + 3 * f3) / 6, w3 = f3 / 6, w2 = 1 - w0 - w1 - w3, s0 = w0 + w1, s1 = w2 + w3;
        float3 a0 = (b - 0.5 + w1 / s0) / gFogG.xyz, a1 = (b + 1.5 + w3 / s1) / gFogG.xyz;
        g = 0;
        [unroll] for (int k = 0; k < 8; k++)
        {
            float3 o = float3(k & 1, (k >> 1) & 1, k >> 2), w = lerp(s0, s1, o);
            g += gFogGrid.SampleLevel(gClamp, lerp(a0, a1, o), 0) * (w.x * w.y * w.z);
        }
    }
    else g = gFogGrid.SampleLevel(gClamp, float3(uv, (zc - 0.5) / gFogG.z), 0);   // (a slice holds what is added up to its far end)
    float k = saturate(zc);
    return lerp(float4(0, 0, 0, 1), g, k);
}
float4 PS_VolumeLow(SkyOut i) : SV_Target   // a smaller picture: what the air adds (rgb) and lets through (a)
{
    int2 px = min(int2((i.ndc * float2(0.5, -0.5) + 0.5) * gDepth.zw), int2(gDepth.zw) - 1);   // (the full-size pixel this one stands for)
    float3 dir = normalize(gCamF.xyz + gCamR.xyz * (i.ndc.x * gProj.x * gProj.y) + gCamU.xyz * (i.ndc.y * gProj.x));
    float3 sAll = 0; float tAll = 1;
    float zb = gSceneDepth.Load(int3(px, 0));
    float dist = zb >= 1 ? 1e9 : gDepth.x * gDepth.y / (gDepth.y - zb * (gDepth.y - gDepth.x)) / max(dot(dir, gCamF.xyz), 1e-3);
    float jitter = ign(i.pos.xy);
    float mu = dot(dir, gSunDir.xyz);
    float3 cam = gCamPos.xyz;

    // ---- clouds: march through the layer, light each step by looking a little towards the sun
    if (gVolume.x > 0)
    {
        float t0, t1;
        if (abs(dir.y) < 1e-4) { t0 = 1e9; t1 = 0; }
        else { float a = (kCloudBottom - cam.y) / dir.y, b = (kCloudTop - cam.y) / dir.y; t0 = max(min(a, b), 0); t1 = max(a, b); }
        if (cam.y > kCloudBottom && cam.y < kCloudTop) t0 = 0;
        t1 = min(min(t1, dist), t0 + 6000);
        if (t1 > t0)
        {
            const int N = 32;
            float dt = (t1 - t0) / N, T = 1;
            float3 S = 0;
            float phase = lerp(phaseHG(mu, -0.25), phaseHG(mu, 0.65), 0.6) * 12.566;
            float3 amb = lerp(gSkyHorizon.rgb, gSkyTop.rgb, 0.7) * 0.8;
            [loop] for (int k = 0; k < N && T > 0.02; k++)
            {
                float3 p = cam + dir * (t0 + (k + jitter) * dt);
                float d = cloudDensity(p, true);
                if (d <= 0) continue;
                float od = 0;   // how much cloud is between this point and the sun (far into the march, where little still shows: fewer looks)
                int taps = k < 10 ? 4 : 2;
                [loop] for (int l = 1; l <= taps; l++) od += cloudDensity(p + gSunDir.xyz * (l * l * 6.0), false) * (2 * l - 1) * 6.0;
                if (taps == 2) od *= 2.2;   // (roughly what the two far looks would have added)
                od *= 1.6;
                float hf = saturate((p.y - kCloudBottom) / (kCloudTop - kCloudBottom));
                float powder = 1 - exp(-d * 60);                                       // dark-ish edges facing the sun: puffier look
                float3 light = (gSunColor.rgb * (exp(-od) + 0.25 * exp(-od * 0.25)) * phase * 0.5 * lerp(0.6, 1, powder) + amb * (0.3 + 0.5 * hf)) * (1 - gWeather.z * 0.7)
                             + gWeather2.y * float3(1.2, 1.3, 1.8) * (0.3 + hf);                // storm clouds are dark; lightning lights them up
                float a = exp(-d * dt);
                S += T * light * (1 - a); T *= a;
            }
            float far = saturate((t0 - 1500) / 4500);                                  // far clouds melt into the haze
            float3 haze = skyColor(dir);
            S = lerp(S, haze * (1 - T), far * far);
            sAll = sAll * T + S; tAll *= T;
        }
    }

    // ---- ground fog: thick near the ground, lit by the sun where the shadow map says the sun reaches (light shafts) (the fog grid: in PS_Volume)
    if (gFogG.w < 0.5 && (gVolume.y > 0 || gEnv.w > 0 || gLookFog.x > 0))
    {
        float tMax = min(dist, 192);
        const int N = 20;
        float dt = tMax / N, T = 1;
        float3 S = 0;
        float phase = lerp(phaseHG(mu, 0.55), phaseHG(mu, 0), 0.4) * 12.566;
        float3 amb = gAmbient.rgb * 0.55 * (1 - gWeather.z * 0.4);
        [loop] for (int k = 0; k < N; k++)
        {
            float t = (k + jitter) * dt;
            float3 rel = dir * t;
            float y = cam.y + rel.y;
            float dl = lookFogAt(y);
            float d = gVolume.y * exp(-max(y - 1, 0) / 7) + gVolume.y * 0.06 + gEnv.w + dl;  // a low layer, a thin haze everywhere, dust of the place, the look's fog
            float open = gOcc.x > 0.5 ? skyAt(rel) : 1;   // true darkness: fog under a roof gets no sky light
            float sun = open;
            if (gSunDir.w > 0.5)
            {
                float4 s = mul(float4(rel, 1), gCascVP[3]);                 // the light shafts: the widest map is plenty
                float2 uv = float2(s.x, -s.y) * 0.5 + 0.5;
                if (all(uv > 0) && all(uv < 1) && s.z < 1) sun = gShadow.SampleCmpLevelZero(gShadowSamp, float3(uv, 3), s.z - 0.001);
            }
            float a = exp(-d * dt);
            float3 tint = lerp(float3(1, 1, 1), gLookFogCol.rgb * 1.6, dl / max(d, 1e-4));   // the look's fog in its own colour
            S += T * ((gSunColor.rgb * sun * phase * 0.18 * gOcc.z + amb * open) * tint + gLookFogCol.rgb * gLookFogCol.w * dl / max(d, 1e-4)) * (1 - a); T *= a;
        }
        sAll = sAll * T + S; tAll *= T;
    }
    // ---- lights in the air: every light near you glows in the fog and haze (spotlights make beams, with their shadows)
    if (gLookFog.w > 0.001 && gCl0.x > 0.5)   // (the fog grid on: its lookFog.w is 0 for this pass - a check here makes the shader compiler overflow its stack)
    {
        float tMax = min(dist, 56);
        const int NL = 16;   // (16 steps with a moving jitter: the upscaler / smoothing evens them out)
        float dt = tMax / NL, T = 1;
        float3 S = 0;
        [loop] for (int k = 0; k < NL; k++)
        {
            float t = (k + jitter) * dt;
            float3 rel = dir * t;
            float y = cam.y + rel.y;
            float dens = 0.012 + gVolume.y * exp(-max(y - 1, 0) / 7) * 0.5 + gEnv.w + lookFogAt(y) * 2;   // even clear air glows a little around lights
            uint2 cl = gClusters[clusterOf(rel)]; float3 Ls = 0;
            [loop] for (uint j = 0; j < min(cl.y, 12u); j++)
            {
                LightData L = gLightBuf[gClusterIdx[cl.x + j]];
                int kind = (int)round(L.col.w) & 63; if (kind >= 32) kind -= 32; if (kind >= 16) kind -= 16; if (kind >= 8) continue; int type = kind & 7;
                float3 lp = L.pos.xyz;
                if (type == 2) { float3 a = lp - L.ext.xyz, ab = L.ext.xyz * 2; lp = a + ab * saturate(dot(rel - a, ab) / max(dot(ab, ab), 1e-4)); }
                if (type == 3) lp = clamp(rel, lp - L.ext.xyz, lp + L.ext.xyz);   // a glowing box: its nearest point
                float3 Lv = lp - rel; float d = length(Lv); if (d >= L.pos.w) continue;
                float att = 1 - d / L.pos.w; att *= att; att /= 1 + d * d * 0.15;   // brighter right at the light
                if (type == 1) { float c = dot(-Lv / max(d, 1e-4), L.dir.xyz), c0 = L.dir.w; att *= smoothstep(c0, c0 + (1 - c0) * 0.35, c) * 2.5; }
                if (att <= 0) continue;
                if (att < 0.02) continue;   // (a faint glow: not worth its shadow lookup)
                if (L.ext.w >= 0) att *= lightShadow(L, rel, type);
                Ls += L.col.rgb * att;
            }
            float a = exp(-dens * dt);
            S += T * Ls * gLookFog.w * (1 - a) * 0.8; T *= a;
        }
        sAll += S;
    }
    // ---- under water: beams of sunlight coming down through the waves (walls and overhangs cut them off)
    if (gWater.w > 0.5 && gEnvPart.z > 0.5 && gEnvPart.z < 1.5 && gSunDir.w > 0.5 && gSunDir.y > 0.02)
    {
        float tMax = min(dist, 40);
        const int N = 16;
        float dt = tMax / N; float S = 0;
        float3 L = refractedSun(); float tm = gVolume.z;
        bool has0; float top0 = waterTop(float3(0, 0.2, 0), has0);
        [loop] for (int k = 0; k < N; k++)
        {
            float s = (k + jitter) * dt; float3 rel = dir * s;
            bool h; float top = waterTop(rel, h); if (!h) top = has0 ? top0 : rel.y + 3;
            float depth = top - rel.y; if (depth < 0) continue;
            int cs = s < gCascR.y * 0.9 ? 1 : 3;
            float4 sp = mul(float4(rel, 1), gCascVP[cs]); float2 uv = float2(sp.x, -sp.y) * 0.5 + 0.5;
            float sun = (all(uv > 0) && all(uv < 1) && sp.z < 1) ? gShadow.SampleCmpLevelZero(gShadowSamp, float3(uv, cs), sp.z - 0.002) : 1;
            float2 p = (gCamPos.xz + rel.xz + L.xz / L.y * depth) * 0.32;              // broad beams: the same light pattern, much bigger
            float beam = pow(saturate(1 - causticCells(p, tm * 0.4) * 1.7), 2.5);
            S += sun * beam * exp(-s * 0.1 - depth * 0.07) * dt;
        }
        sAll += S * gSunColor.rgb * float3(0.35, 0.85, 0.95) * phaseHG(dot(dir, L), 0.55) * 12.566 * 0.045 * gOcc.z * cloudShadow(float3(0, 0, 0));
    }
    return float4(sAll, tAll);
}

float4 PS_HillFog(SkyOut i) : SV_Target   // what it adds (rgb) and lets through (a); with the fog grid only what is farther than the grid reaches. (one plain loop, no way out in the middle)
{
    int2 px = min(int2((i.ndc * float2(0.5, -0.5) + 0.5) * gDepth.zw), int2(gDepth.zw) - 1);
    float3 dir = normalize(gCamF.xyz + gCamR.xyz * (i.ndc.x * gProj.x * gProj.y) + gCamU.xyz * (i.ndc.y * gProj.x));
    float zb = gSceneDepth.Load(int3(px, 0)).r;
    float dist = zb >= 1 ? 1e9 : gDepth.x * gDepth.y / (gDepth.y - zb * (gDepth.y - gDepth.x)) / max(dot(dir, gCamF.xyz), 1e-3);
    float reach = max(gFogRange.y, 200) * 1.1, dy = abs(dir.y) < 1e-4 ? 1e-4 : dir.y;   // (no farther than there is land)
    float ta = (gHill.y - gCamPos.y) / dy, tb = (gHill.z - gCamPos.y) / dy;
    float t0 = max(min(ta, tb), gFogG.w > 0.5 && gFogJ.z > 0 ? gFogR.x : 0), len = max(min(min(dist, reach), max(ta, tb)) - t0, 0);
    if (gHill2.w > 0.5) len = 0;   // (a low layer: at full size, lowFog)
    float jitter = ign(i.pos.xy), mu = dot(dir, gSunDir.xyz);
    float3 sky = lerp(gSkyHorizon.rgb, gSkyTop.rgb, pow(saturate(dir.y), 0.45)), S = 0;
    float T = 1, closed = gOcc.x > 0.5 ? gOcc.y : 1, k = 0;
    [loop] while (k < 40 && T * len > 0.02)
    {
        float u = (k + jitter) / 40, t = t0 + len * u * lerp(u, 1, 0.35), dt = len * (0.35 + 1.3 * u) / 40;   // (finer near you)
        float3 p = gCamPos.xyz + dir * t;
        float d = hillFogAt(p, saturate(1.3 - t / reach)) * saturate((reach - t) / (reach * 0.25)) * lerp(closed, 1, saturate(t / 60));   // (thin around him under a roof: none in caves and houses)
        float a = exp(-d * dt); S += T * hillLit(mu, hillFogAt(p + gSunDir.xyz * 16, 0) * 32, sky, t) * (1 - a); T *= a; k += 1;
    }
    return float4(hdrSafe(S), T);
}

// a low layer of fog on the ground, for every pixel of the picture by itself: thinner than the cells of the fog grid it came out as specks, and as rings
// seen from above (the grid's round shells cutting through it). No random spots here: what a step holds is summed up exactly from its lower to its upper end
float4 lowFog(float3 dir, float dist)   // what it adds (rgb) and lets through (a)
{
    float reach = max(gFogRange.y, 200) * 1.1, dy = abs(dir.y) < 1e-4 ? 1e-4 : dir.y, H = gHill.z - gHill.y;
    float ta = (gHill.y - gCamPos.y) / dy, tb = (gHill.z - gCamPos.y) / dy;
    float t0 = max(min(ta, tb), 0), len = max(min(min(dist, reach), max(ta, tb)) - t0, 0);
    if (len <= 0) return float4(0, 0, 0, 1);
    float mu = dot(dir, gSunDir.xyz), T = 1, closed = gOcc.x > 0.5 ? gOcc.y : 1, bend = saturate(len / 24) * 0.65, low = 0.45 + 0.3 * gHill.w;
    float3 sky = lerp(gSkyHorizon.rgb, gSkyTop.rgb, pow(saturate(dir.y), 0.45)), S = 0;
    [loop] for (int k = 0; k < 12; k++)
    {
        float u0 = k / 12.0, u1 = (k + 1) / 12.0; u0 *= lerp(1, u0, bend); u1 *= lerp(1, u1, bend);   // (finer near you)
        float a0 = t0 + len * u0, a1 = t0 + len * u1, t = (a0 + a1) * 0.5, dt = a1 - a0;
        float3 p = gCamPos.xyz + dir * t;
        float3 q = float3(p.x + p.y * 0.7, p.y * 1.7, p.z - p.y * 0.4) * gHill2.x + float3(gHill2.y, 0, gHill2.z);
        float2 n = gNoise.SampleLevel(gLinear, q, 0).rg, f = gNoise.SampleLevel(gLinear, (p * gHill2.x + float3(gHill2.y, 0, gHill2.z)) * gHill2.w, 0).rg;
        float w = lerp(0.5, saturate((f.x * 0.6 + f.y * 0.4 - 0.34) / 0.32), saturate(1.6 - dt / 7));   // billows (a step longer than they are wide: evened out)
        float top = saturate((n.x * 0.75 + n.y * 0.25 - (0.66 - 0.5 * gHill.w)) / 0.26) * (low + (1 - low) * w);   // how high it stands here (of the layer)
        float h0 = (gCamPos.y + dir.y * a0 - gHill.y) / H, h1 = (gCamPos.y + dir.y * a1 - gHill.y) / H, x0 = (top - h0) / 0.4, x1 = (top - h1) / 0.4;
        float d = abs(x0 - x1) > 0.01 ? (bankBelow(x0) - bankBelow(x1)) / (x0 - x1) : smoothstep(0, 1, (x0 + x1) * 0.5);
        d *= gHill.x * saturate((reach - t) / (reach * 0.25)) * lerp(closed, 1, saturate(t / 60));
        float a = exp(-d * dt); S += T * hillLit(mu, gHill.x * max(top - (h0 + h1) * 0.5, 0) * H * 1.4, sky, t) * (1 - a); T *= a; if (T < 0.003) break;   // (nothing shows through any more)
    }
    return float4(hdrSafe(S), T);
}

float lowFogA(float3 dir, float dist)   // the same layer, only how much gets through: half the steps, no light (in front of a dark zone)
{
    float reach = max(gFogRange.y, 200) * 1.1, dy = abs(dir.y) < 1e-4 ? 1e-4 : dir.y, H = gHill.z - gHill.y, ta = (gHill.y - gCamPos.y) / dy, tb = (gHill.z - gCamPos.y) / dy;
    float t0 = max(min(ta, tb), 0), len = max(min(min(dist, reach), max(ta, tb)) - t0, 0); if (len <= 0) return 1;
    float od = 0, closed = gOcc.x > 0.5 ? gOcc.y : 1, bend = saturate(len / 24) * 0.65, low = 0.45 + 0.3 * gHill.w;
    [loop] for (int k = 0; k < 6; k++)
    {
        float u0 = k / 6.0, u1 = (k + 1) / 6.0; u0 *= lerp(1, u0, bend); u1 *= lerp(1, u1, bend); float a0 = t0 + len * u0, a1 = t0 + len * u1, t = (a0 + a1) * 0.5, dt = a1 - a0; float3 p = gCamPos.xyz + dir * t;
        float2 n = gNoise.SampleLevel(gLinear, float3(p.x + p.y * 0.7, p.y * 1.7, p.z - p.y * 0.4) * gHill2.x + float3(gHill2.y, 0, gHill2.z), 0).rg; float w = 0.5, fine = saturate(1.6 - dt / 7);
        [branch] if (fine > 0) { float2 f = gNoise.SampleLevel(gLinear, (p * gHill2.x + float3(gHill2.y, 0, gHill2.z)) * gHill2.w, 0).rg; w = lerp(0.5, saturate((f.x * 0.6 + f.y * 0.4 - 0.34) / 0.32), fine); }
        float top = saturate((n.x * 0.75 + n.y * 0.25 - (0.66 - 0.5 * gHill.w)) / 0.26) * (low + (1 - low) * w), x0 = (top - (gCamPos.y + dir.y * a0 - gHill.y) / H) / 0.4, x1 = (top - (gCamPos.y + dir.y * a1 - gHill.y) / H) / 0.4;
        float d = abs(x0 - x1) > 0.01 ? (bankBelow(x0) - bankBelow(x1)) / (x0 - x1) : smoothstep(0, 1, (x0 + x1) * 0.5);
        od += d * gHill.x * saturate((reach - t) / (reach * 0.25)) * lerp(closed, 1, saturate(t / 60)) * dt; if (od > 6) return 0;
    }
    return exp(-od);
}

Texture2D gVolLow : register(t41);
float4 PS_Volume(SkyOut i) : SV_Target   // full size: the picture seen through the air (the smaller picture brought back up), heat shimmer, murky water
{
    int2 px = int2(i.pos.xy);
    float3 dir = normalize(gCamF.xyz + gCamR.xyz * (i.ndc.x * gProj.x * gProj.y) + gCamU.xyz * (i.ndc.y * gProj.x));
    if (gEnv.y > 0 || gLavaM.w > 0)   // heat shimmer: wobble far, low parts of the picture (and just over lava)
    {
        float z0 = gSceneDepth.Load(int3(px, 0));
        float d0 = z0 >= 1 ? 400 : gDepth.x * gDepth.y / (gDepth.y - z0 * (gDepth.y - gDepth.x));
        float k = gEnv.y * saturate((d0 - 12) / 50) * saturate(1 - abs(dir.y) * 6);
        float above; float cov = lavaAt(dir * (d0 / max(dot(dir, gCamF.xyz), 1e-3)), above);
        k += cov * saturate(1 - above / 5) * saturate(above + 1) * saturate(1 - d0 / 70) * 0.7;
        float2 w = float2(sin(i.pos.y * 0.21 + gVolume.z * 7 + i.pos.x * 0.04), cos(i.pos.x * 0.17 + gVolume.z * 5.3 + i.pos.y * 0.09));
        px = clamp(px + int2(round(w * k * 2.2)), int2(0, 0), int2(gDepth.zw) - 1);
    }
    float3 scene = gHdr.Load(int3(px, 0)).rgb;
    float zb = gSceneDepth.Load(int3(px, 0));
    float dist = zb >= 1 ? 1e9 : gDepth.x * gDepth.y / (gDepth.y - zb * (gDepth.y - gDepth.x)) / max(dot(dir, gCamF.xyz), 1e-3);
    float lz = zb >= 1 ? 1e5 : linDepth(zb);
    float4 air = 0; if (gFogJ.z > 0 || gFogG.w < 0.5) air = upLowSoft(gVolLow, px, lz); else air = upLow(gVolLow, px, lz);
    scene = scene * air.a + (gEnvPart.z > 0.5 ? 0 : air.rgb);
    if (gHill.x > 0 && gHill2.w > 0.5 && gEnvPart.z < 0.5) { float4 lf = lowFog(dir, dist); scene = scene * lf.a + lf.rgb; }   // fog on the ground
    if (gFogG.w > 0.5 && gEnvPart.z < 0.5) { float4 fg = fogGridAt(i.ndc, dist); scene = scene * fg.a + fg.rgb; }   // the fog grid (smooth fog): fog, light shafts and glowing lights, already added up
    // under water / in lava: the view gets murky (and then what the water adds on top: the light shafts)
    if (gEnvPart.z > 0.5)
    {

        float d = min(dist, 400);
        if (gEnvPart.z < 1.5)
        {
            scene *= exp(-min(d, 60) * float3(0.30, 0.06, 0.04));                                  // under water: red fades first
            scene = lerp(scene, (gAmbient.rgb * 0.7 + gSunColor.rgb * 0.12) * float3(0.05, 0.30, 0.36), 1 - exp(-d * 0.16));
        }
        else scene = lerp(scene, float3(1.6, 0.45, 0.08), 1 - exp(-d * 1.4));
        scene += air.rgb;
    }
    return float4(hdrSafe(scene), 1);
}

// ---------------------------------------------------------------- final picture: exposure, filmic curve, gamma
float3 tonemap(float3 x)
{
    // "ACES" fitted curve (Narkowicz): soft highlights, rich mid tones
    x *= 0.6;
    return saturate((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14));
}
// ---------------------------------------------------------------- bloom: a chain of ever smaller, blurrier copies
// gOffset (b1) here: xy = one pixel of the source, z = how much of this level to add
Texture2D gBloomSrc : register(t0);
float4 PS_BloomDown(SkyOut i) : SV_Target
{
    float2 uv = i.ndc * float2(0.5, -0.5) + 0.5, t = gOffset.xy;
    float3 a = gBloomSrc.SampleLevel(gClamp, uv + t * float2(-2, -2), 0).rgb, b = gBloomSrc.SampleLevel(gClamp, uv + t * float2(0, -2), 0).rgb, c = gBloomSrc.SampleLevel(gClamp, uv + t * float2(2, -2), 0).rgb;
    float3 d = gBloomSrc.SampleLevel(gClamp, uv + t * float2(-2, 0), 0).rgb, e = gBloomSrc.SampleLevel(gClamp, uv, 0).rgb, f = gBloomSrc.SampleLevel(gClamp, uv + t * float2(2, 0), 0).rgb;
    float3 g = gBloomSrc.SampleLevel(gClamp, uv + t * float2(-2, 2), 0).rgb, h = gBloomSrc.SampleLevel(gClamp, uv + t * float2(0, 2), 0).rgb, k = gBloomSrc.SampleLevel(gClamp, uv + t * float2(2, 2), 0).rgb;
    float3 j = gBloomSrc.SampleLevel(gClamp, uv + t * float2(-1, -1), 0).rgb, l = gBloomSrc.SampleLevel(gClamp, uv + t * float2(1, -1), 0).rgb;
    float3 m = gBloomSrc.SampleLevel(gClamp, uv + t * float2(-1, 1), 0).rgb, n = gBloomSrc.SampleLevel(gClamp, uv + t * float2(1, 1), 0).rgb;
    float3 r = e * 0.125 + (a + c + g + k) * 0.03125 + (b + d + f + h) * 0.0625 + (j + l + m + n) * 0.125;
    return float4(hdrSafe(r, 64), 1);   // no single fireflies (and a broken pixel never glows: NaN would have become 64)
}
float4 PS_BloomUp(SkyOut i) : SV_Target
{
    float2 uv = i.ndc * float2(0.5, -0.5) + 0.5, t = gOffset.xy;
    float3 r = gBloomSrc.SampleLevel(gClamp, uv, 0).rgb * 4;
    r += (gBloomSrc.SampleLevel(gClamp, uv + float2(t.x, 0), 0).rgb + gBloomSrc.SampleLevel(gClamp, uv - float2(t.x, 0), 0).rgb + gBloomSrc.SampleLevel(gClamp, uv + float2(0, t.y), 0).rgb + gBloomSrc.SampleLevel(gClamp, uv - float2(0, t.y), 0).rgb) * 2;
    r += gBloomSrc.SampleLevel(gClamp, uv + t, 0).rgb + gBloomSrc.SampleLevel(gClamp, uv - t, 0).rgb + gBloomSrc.SampleLevel(gClamp, uv + float2(t.x, -t.y), 0).rgb + gBloomSrc.SampleLevel(gClamp, uv + float2(-t.x, t.y), 0).rgb;
    return float4(r / 16 * gOffset.z, 1);
}

Texture2D gBloom : register(t1);
// the visor's look (Player editor > Visors): over the world picture only, never over the HUD
cbuffer VisorCB : register(b6)
{
    float4 gVTint;    // rgb tint, w how much
    float4 gVGrade;   // x colourfulness, y contrast, z brightness, w dark edges
    float4 gVLines;   // x scan lines, y how many, z how fast they move, w grain
    float4 gVEdge;    // rgb outline colour, w outlines
    float4 gVMisc;    // x colour fringes (pixels), y time (s), z heat colours, w switching flash
    float4 gVHud;     // the helmet's 3D parts sit in this slice of depth (x from, y to): the visor's look leaves them alone
    float4 gVOut;     // scan outlines: x on, y width (pixels), z fill inside, w pulse
};
Texture2D gScanMask : register(t11);   // scannable things, each in its marker colour (alpha: there is one)
// the colour look (Looks): tone curve, exposure, contrast and the grade after it
cbuffer LookCB : register(b10)
{
    float4 gLk0;       // x tone curve (0 Classic, 1 Film, 2 Neutral), y exposure (stops), z contrast, w colourfulness
    float4 gLk1;       // x warmth (-1 cold .. 1 warm), y lens fringes, z grain, w vignette
    float4 gLkShadow;  // rgb: colour in the dark parts (linear), w how much
    float4 gLkHigh;    // rgb: colour in the bright parts, w how much
    float4 gLkAdapt;   // x how much the eye adapts, y seconds since last frame, z how fast, w how many stops it may brighten (dark nights: less)
    float4 gDeath;     // dying: x static in the visor, y the suit shutting down (dark, grey), z the picture switching off (0..1), w the clock
    float4 gDeathCol;  // rgb the static's colour, w black
    float4 gFlare;     // the sun's lens flare: xy where the sun is on screen (-1..1), z how strong (0: none)
    float4 gFlareCol;  // its colour
    float4 gBoot;      // the boot-up: x the helmet (0..1), y how far the outlines have swept (blocks), z the colour (0..1), w on
    float4 gBootCam;   // xyz: where the camera is inside its block (the outlines line up with the blocks)
    float4 gDk0;       // the dark zones (Lorey's): x how many (0..4), y the outline's colour (0 purple, 1 black), z its width (pixels), w the clock (s)
    float4 gDkLant;    // Wren's lantern: xyz where (camera-relative), w how lit (0..1)
    float4 gDkCam;     // x how deep he is in his zone (0 its side .. 1 its deepest), y the pale smudge where the sun should be (0..1), z how many swallowed, w how strong the bolts in the wall may flash
    float4 gDkLo[4];   // each zone's box (camera-relative): its low corner, w blocks from its side to its deepest
    float4 gDkHi[4];   // its high corner
    float4 gDkSw[8];   // the swallowed nearest (gDkCam.z of them): where they stand (camera-relative), how tall
    float4 gLz0;       // loading zones: x how many (0..4), y the clock (s), z how far away the hero is: black nearer than him doesn't count, w how much of that
    float4 gLzPos[4];  // each one's bottom middle (camera-relative), w how far it spills out (blocks)
    float4 gLzSize[4]; // half its width, its height, half its depth
    float4 gLzTurn[4]; // which way its front looks: x, z
    float4 gDkN;       // the dark zones once more: how many corners each one's outline has (0: a plain box)
    float4 gDkFront[4];   // a zone whose beacon is lit: where the beacon is (camera-relative), w how far its light has pushed the dark back (below 0: not lit)
    float4 gDkEdge[64];   // the outlines from above, 32 corners each, two in a row: x z x z (camera-relative)
};
Texture2D gExposure : register(t16);   // 1x1: the eye's adaptation (stops), see PS_Adapt
Texture2D gLumTex : register(t17);     // log brightness of the picture, with mips (PS_LumLog)
// drops on the visor: little lenses that show the view upside down, drying off one by one (wet 0..1), and rain's own (coming and going)
void visorDrops(float2 pos, out float2 off, out float rim)
{
    off = 0; rim = 0;
    float sz = gDepth.w, t = gVolume.z;
    [unroll] for (int L = 0; L < 4; L++)
    {
        if (L == 3)
        {   // rain: drops running down the glass, a thin wet trail above each
            float am = gWater2.w * 0.5; if (am < 0.003) continue;
            float cols = 7; float2 p = pos / sz * float2(cols, 1); float ci = floor(p.x); float2 h = cauHash(float2(ci, 11.3));
            if (h.x > am) continue;
            float spd = 0.06 + 0.1 * h.y, yy = frac(t * spd + h.x * 3.7) * 1.4 - 0.2;            // (screen heights)
            float cx = (ci + 0.3 + 0.4 * h.y) / cols;                                            // (screen heights across, like q)
            float2 q = pos / sz;
            float2 dd = float2((q.x - cx) / (1 + min(abs(gVisFx2.y), 1) * 0.8), q.y - yy) / 0.022; float k = dot(dd, dd);   // (smeared a little when you turn: still inside its column)
            if (k < 1) { float z = sqrt(1 - k); off -= dd * (1 - z * 0.35) * 0.022 * sz * 0.9; rim = max(rim, smoothstep(0.5, 1, k)); }
            else if (abs(q.x - cx) < 0.004 && q.y < yy && q.y > yy - 0.25) rim = max(rim, 0.25 * (1 - (yy - q.y) / 0.25));   // the trail
            continue;
        }
        float amount = L < 2 ? gWater2.y * (L == 0 ? 0.6 : 0.85) : gWater2.w * 0.4;
        if (amount < 0.003) continue;
        float cells = L == 0 ? 6 : L == 1 ? 11 : 9;
        float2 p = pos / sz * cells, ci = floor(p), f = frac(p);
        float gen = L == 2 ? floor(t * 0.3 + cauHash(ci).x * 5) : 0;               // rain: a cell's drop comes and goes
        float2 h = cauHash(ci + L * 17.3 + gen * 3.1); float h3 = cauHash(ci.yx + 3.7 + L + gen).x;
        if (h.x > amount) continue;                                                // (fewer and fewer as they dry)
        float2 c = 0.5 + (h - 0.5) * 0.55;
        float r = (0.14 + 0.2 * h3) * (L == 1 ? 0.7 : 1) * (L < 2 ? 0.55 + 0.45 * saturate(gWater2.y * 1.5) : 0.8);
        float2 ax = float2(r * (L == 2 ? 1 + min(abs(gVisFx2.y), 1) * 0.8 : 1), r / 0.85);   // (a little taller than wide; rain smeared sideways when you turn fast)
        ax = max(min(ax, min(c, 1 - c) - 0.02), 0.01);                                          // (always inside its own cell: never cut off by the cell's edge)
        float2 d = (f - c) / ax;
        float k = dot(d, d);
        if (k < 1) { float z = sqrt(1 - k); off -= d * (1 - z * 0.35) * ax / cells * sz * 0.9; rim = max(rim, smoothstep(0.5, 1, k)); }
    }
}
// "AgX" (Troy Sobotka's film-like curve; polynomial fit by Benjamin Wrensch): very bright colours bleach toward white
// like film instead of turning into flat neon blobs
float3 agxCurve(float3 x)
{
    float3 x2 = x * x, x4 = x2 * x2;
    return 15.5 * x4 * x2 - 40.14 * x4 * x + 31.96 * x4 - 6.868 * x2 * x + 0.4298 * x2 + 0.1191 * x - 0.00232;
}
float3 tonemapAgX(float3 v)
{
    const float3x3 M = float3x3(0.842479062253094, 0.0423282422610123, 0.0423756549057051,
                                0.0784335999999992, 0.878468636469772, 0.0784336,
                                0.0792237451477643, 0.0791661274605434, 0.879142973793104);
    const float3x3 Mi = float3x3(1.19687900512017, -0.0528968517574562, -0.0529716355144438,
                                 -0.0980208811401368, 1.15190312990417, -0.0980434501171241,
                                 -0.0990297440797205, -0.0989611768448433, 1.15107367264116);
    const float lo = -12.47393, hi = 4.026069;
    v = mul(max(v * 0.65, 1e-10), M);
    v = (clamp(log2(v), lo, hi) - lo) / (hi - lo);
    v = mul(agxCurve(v), Mi);
    return pow(saturate(v), 2.2);
}
float3 tonemapNeutral(float3 c)   // Khronos "PBR Neutral": colours stay as they are until they get very bright
{
    const float start = 0.76, desat = 0.15;
    float x = min(c.r, min(c.g, c.b)); float off = x < 0.08 ? x - 6.25 * x * x : 0.04; c -= off;
    float peak = max(c.r, max(c.g, c.b)); if (peak < start) return max(c, 0);
    const float d = 1 - start; float np = 1 - d * d / (peak + d - start);
    c *= np / peak; float g = 1 - 1 / (desat * (peak - np) + 1);
    return saturate(lerp(c, np.xxx, g));
}
float lookExposure() { return exp2(gLk0.y + gLkAdapt.x * gExposure.Load(int3(0, 0, 0)).r); }
float3 postTone(float3 c, float expo)   // exposure, contrast, the tone curve (before gamma)
{
    c *= gFogRange.z * expo;
    float l0 = dot(c, float3(0.2126, 0.7152, 0.0722));
    c *= pow(max(l0, 1e-6) / 0.18, max(gLk0.z, 0.05) - 1);                           // contrast around middle grey
    if (gLk0.x > 1.5) c = tonemapNeutral(c);
    else if (gLk0.x > 0.5) c = tonemapAgX(c);
    else { c = tonemap(c); float l = dot(c, float3(0.2126, 0.7152, 0.0722)); c = lerp(l.xxx, c, 1.02); }
    return max(c, 0);
}
float3 postBase(int2 px, float2 uv, float expo)   // ... of the picture, with its glow
{
    float3 c = hdrSafe(gHdr.Load(int3(px, 0)).rgb);
    return postTone(lerp(c, hdrSafe(gBloom.SampleLevel(gClamp, uv, 0).rgb) / 6, gExtra.y), expo);              // (soft glow around bright things: 6 levels added up)
}
float postLum(int2 px, float2 uv, float expo) { return dot(postBase(px, uv, expo), float3(0.2126, 0.7152, 0.0722)); }
float3 lookGrade(float3 c)   // warmth, colourfulness, colours in the shadows and highlights
{
    const float3 W = float3(0.2126, 0.7152, 0.0722);
    c *= max(1 + gLk1.x * float3(0.2, 0.02, -0.25), 0);
    float l = dot(c, W); c = lerp(l.xxx, c, gLk0.w);
    l = saturate(dot(max(c, 0), W));
    float sw = (1 - smoothstep(0.0, 0.45, l)) * gLkShadow.w, hw = smoothstep(0.3, 1.0, l) * gLkHigh.w;
    float3 st = min(gLkShadow.rgb / max(dot(gLkShadow.rgb, W), 0.02), 4), ht = min(gLkHigh.rgb / max(dot(gLkHigh.rgb, W), 0.02), 4);
    c = lerp(c, c * st, sw) + gLkShadow.rgb * sw * 0.025;    // (a little lift too, so pure black takes the colour)
    c = lerp(c, c * ht, hw);
    return max(c, 0);
}
// auto exposure: 1) the picture's log brightness (weighted to the middle) into a small texture, mips average it
float4 PS_LumLog(SkyOut i) : SV_Target
{
    float2 uv = i.ndc * float2(0.5, -0.5) + 0.5;
    // (a mech's cockpit: the eye goes by the world outside, not by the dark cabin round it)
    int2 dq = int2(uv * gDepth.zw); if (gSceneDepth.Load(int3(dq, 0)) < 0.0021) { uv = 0.5 + (uv - 0.5) * float2(0.45, 0.3); uv.y -= 0.06; }
    float3 c = gHdr.SampleLevel(gClamp, uv, 0).rgb * gFogRange.z;
    float l = clamp(log2(max(dot(c, float3(0.2126, 0.7152, 0.0722)), 1e-4)), -12, 8);
    float w = 1 - 0.75 * saturate(dot(i.ndc, i.ndc) * 0.5);
    return float4(l * w, w, 0, 1);
}
// 2) the eye moves toward "middle grey on average", a bit each frame (1x1 texture, ping-pong); clamped to +-2 stops
float4 PS_Adapt(SkyOut i) : SV_Target
{
    float2 a = gLumTex.SampleLevel(gClamp, float2(0.5, 0.5), 12).rg;
    float avg = a.x / max(a.y, 1e-4);
    float target = clamp(log2(0.18) - avg, -2, max(gLkAdapt.w, 0));
    float prev = gExposure.Load(int3(0, 0, 0)).r; if (!(prev == prev) || abs(prev) > 4) prev = 0;
    return float4(prev + (target - prev) * (1 - exp(-gLkAdapt.y * gLkAdapt.z)), 0, 0, 1);
}
float3 heatPalette(float t)   // cold (dark blue) .. hot (white)
{
    t = saturate(t);
    float3 a = float3(0.02, 0.0, 0.18), b = float3(0.35, 0.0, 0.6), c = float3(0.95, 0.1, 0.3), d = float3(1.0, 0.62, 0.0), e = float3(1.0, 1.0, 0.85);
    if (t < 0.25) return lerp(a, b, t / 0.25);
    if (t < 0.5) return lerp(b, c, (t - 0.25) / 0.25);
    if (t < 0.75) return lerp(c, d, (t - 0.5) / 0.25);
    return lerp(d, e, (t - 0.75) / 0.25);
}
float postHash(float2 p) { float3 p3 = frac(float3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return frac((p3.x + p3.y) * p3.z); }
// dying: static, the suit shutting down, black (applied last, before gamma)
float3 deathFx(float3 c, int2 px, float boost)
{
    const float3 W = float3(0.2126, 0.7152, 0.0722); float t = gDeath.w;
    float a = gDeath.x;
    if (a > 0.001)
    {
        float n = postHash(float2(px) * 0.73 + frac(t * 13.7) * 517);
        c = lerp(c, gDeathCol.rgb * n * 1.4, saturate(a * 0.55));                     // noise in the static's colour
        c *= 1 - a * 0.35 * (float)(px.y & 1);                                          // scanlines
        c *= 1 - a * 0.25 * postHash(float2(floor(t * 30), 7));                         // the whole picture flickering
    }
    float sd = gDeath.y;
    if (sd > 0.001) { float l = dot(c, W); c = lerp(c, l.xxx, sd) * (1 - 0.92 * sd); }   // the colour drains away, it goes dark
    return c * (1 - gDeathCol.w) * boost;
}
// the boot-up: black, then the world as cyan block outlines (and silhouettes) sweeping out from you, then its colour over them
float3 bootFx(float3 c, int2 px, float2 ndc, float zb)
{
    float3 wire = 0;
    if (zb < 0.99999)
    {
        float z = linDepth(zb);
        float3 ray = gCamF.xyz + gCamR.xyz * (ndc.x * gProj.x * gProj.y) + gCamU.xyz * (ndc.y * gProj.x);
        float3 rel = ray * z; float dist = length(rel);
        float3 f = frac(gBootCam.xyz + rel), e = min(f, 1 - f);
        float mn = min(e.x, min(e.y, e.z)), mx = max(e.x, max(e.y, e.z)), second = e.x + e.y + e.z - mn - mx;   // the face it is on, then how near an edge
        float pix = z * 2 * gProj.x / max(gDepth.w, 1);                                                          // a pixel's size there (blocks)
        float edge = 1 - smoothstep(pix * 0.6, pix * 1.7, second);
        float zl = linDepth(gSceneDepth.Load(int3(px + int2(1, 0), 0))), zr = linDepth(gSceneDepth.Load(int3(px - int2(1, 0), 0)));
        float zu = linDepth(gSceneDepth.Load(int3(px + int2(0, 1), 0))), zd = linDepth(gSceneDepth.Load(int3(px - int2(0, 1), 0)));
        float jump = max(max(abs(zl - z), abs(zr - z)), max(abs(zu - z), abs(zd - z))) / max(z, 0.1);
        edge = max(edge, saturate((jump - 0.03) * 25));                                                         // silhouettes (objects, enemies, round things)
        float R = gBoot.y, shown = saturate((R - dist) / 3);
        float front = exp(-abs(dist - R) * 0.5) * step(dist, R + 3);                                             // the bright front of the sweep
        float flick = 0.9 + 0.1 * sin(gBootCam.w * 40 + dist * 3);
        wire = float3(0.15, 0.82, 1.0) * ((edge * (0.6 + 0.8 * front) + 0.05 + front * 0.12) * shown * flick);
    }
    return lerp(wire, c, gBoot.z);
}
// ---- what is on the visor's glass: fogged up (steam), frost from the edges (cold), a splat sliding off, your face in a flash
Texture2D gVisorFace : register(t54);   // your face, shown in the glass in a bright flash (screens/visor_face.png; none: just a glint)
float glassFog(float2 uv)   // how fogged this spot is: it clears from the edges in
{
    if (gVisFx.x < 0.003) return 0;
    float2 asp = float2(gDepth.z / max(gDepth.w, 1), 1);
    float r = length((uv - 0.5) * asp) * 1.4;
    float n = rnoise(uv * asp * 6 + 1.7) * 0.6 + rnoise(uv * asp * 17) * 0.4;
    return saturate(gVisFx.x * 1.7 - r * 0.55 + (n - 0.5) * 0.35);
}
float glassFrost(float2 uv, out float crys)   // frost creeping in from the edges (crys: the crystals' lines)
{
    crys = 0; if (gVisFx.y < 0.003) return 0;
    float2 asp = float2(gDepth.z / max(gDepth.w, 1), 1);
    float ed = min(min(uv.x, 1 - uv.x) * asp.x, min(uv.y, 1 - uv.y));
    float n = rnoise(uv * asp * 9) * 0.6 + rnoise(uv * asp * 23 + 4.1) * 0.4;
    float m = saturate((gVisFx.y * 0.42 - ed + (n - 0.5) * 0.14) / 0.03);
    if (m <= 0) return 0;
    float2 p = uv * asp * 38, ci = floor(p); float best = 9, second = 9;
    [unroll] for (int y = -1; y <= 1; y++) [unroll] for (int x = -1; x <= 1; x++)
    { float2 cc = ci + float2(x, y), o = cc + cauHash(cc); float dd = length(p - o); if (dd < best) { second = best; best = dd; } else if (dd < second) second = dd; }
    crys = 1 - saturate((second - best) / 0.12);
    return m;
}
float glassSplat(float2 uv, out float2 grad)   // a splat: a blob where it hit, drips running down from it (grad: which way its surface leans)
{
    grad = 0; if (gVisFx.z < 0.003) return 0;
    float seed = fmod(gVisSplat.w, 1000); float2 h = cauHash(float2(seed, seed * 1.7 + 3.1));
    float2 asp = float2(gDepth.z / max(gDepth.w, 1), 1);
    float2 c = float2(0.2 + 0.6 * h.x, 0.18 + 0.35 * h.y), d = (uv - c) * asp;
    float r = 0.1 + 0.05 * h.y, ang = atan2(d.y, d.x), len = length(d);
    float wob = 1 + 0.25 * sin(ang * 5 + seed) + 0.12 * sin(ang * 11 + seed * 2.3);
    float m = saturate((r * wob - len) / 0.008); grad = len > 1e-4 ? d / len * saturate(len / max(r * wob, 1e-3)) : 0;
    float slide = min(gVisFx2.w, 12);
    [unroll] for (int k = 0; k < 4; k++)
    {
        float2 hk = cauHash(float2(seed + k * 7.1, k + 1.3));
        float x = c.x + (hk.x - 0.5) * r * 1.6 / asp.x, L = r * 0.6 + slide * 0.035 * (0.4 + hk.y), w = 0.007 + 0.006 * hk.x;
        float dx = (uv.x - x) * asp.x, ys = uv.y - c.y;
        float stream = saturate((w * (1 - 0.4 * saturate(ys / max(L, 1e-3))) - abs(dx)) / 0.003) * step(0, ys) * step(ys, L);
        float bead = saturate((w * 1.7 - length(float2(dx, ys - L))) / 0.003);
        float s2 = max(stream, bead); if (s2 > m) { m = s2; grad = float2(sign(dx) * 0.6, 0.3); }
    }
    return m * saturate(gVisFx.z);
}
// ---------------------------------------------------------------- the dark zones (Lorey's concept): the colour drained, fog that thickens
// toward the middle, a violet-black ceiling for a sky, outlines and a violet rim on everything inside, a wall of fog where they start,
// and Wren's lantern pushing it all back a little (colour comes back in its glow)
float3 dkLin(float3 s) { return pow(max(s, 0), 2.2); }   // (a colour as written, #rrggbb / 255, into light)
bool dkRay(float3 d, int k, out float t0, out float t1)   // where the view ray enters and leaves zone k
{
    float3 inv = 1 / (abs(d) > 1e-6 ? d : 1e-6);
    float3 ta = gDkLo[k].xyz * inv, tb = gDkHi[k].xyz * inv, mn = min(ta, tb), mx = max(ta, tb);
    t0 = max(max(mn.x, mn.y), mn.z); t1 = min(min(mx.x, mx.y), mx.z);
    return t1 > max(t0, 0);
}
float2 dkCorner(int k, int i) { float4 e = gDkEdge[k * 16 + i / 2]; return (i & 1) ? e.zw : e.xy; }
// the same for its real outline: a where the ray first enters it, b where it leaves it for good, gap how much of the way up to there (or to far) is outside
bool dkHit(float3 d, int k, float far1, out float a, out float b, out float gap)
{
    float t0, t1; gap = 0; bool hit = dkRay(d, k, t0, t1); a = max(t0, 0); b = t1; int n = (int)gDkN[k];
    if (!hit || n < 3) return hit;
    if (a >= far1 + 0.13 + far1 * far1 * 4e-6) return false;   // (its box begins behind what is seen here: no need to go round its corners)
    float2 v = d.xz; if (dot(v, v) < 1e-10) v = float2(1e-5, 0);
    float S = a, F = max(min(t1, far1), S), len = 0, first = 1e9, last = -1e9; int in0 = 0;
    float2 p = dkCorner(k, n - 1); float sp = p.x * v.y - p.y * v.x;
    [loop] for (int i = 0; i < n; i++)   // (corners run so that the inside is on the left; each corner is on one side of the ray or the other: no gaps between edges)
    {
        float2 q = dkCorner(k, i); float sq = q.x * v.y - q.y * v.x;
        if ((sp >= 0) != (sq >= 0))
        {
            float2 e = q - p; float den = v.x * e.y - v.y * e.x, t = (p.x * e.y - p.y * e.x) / (abs(den) > 1e-12 ? den : 1e-12); bool into = sq > sp;
            if (t < S) in0 += into ? 1 : -1; else if (into) first = min(first, t);
            if (!into) last = max(last, t);
            len += (into ? -1 : 1) * clamp(t, S, F);
        }
        p = q; sp = sq;
    }
    a = in0 > 0 ? S : first; if (a >= t1) return false;
    b = min(t1, last); gap = max(max(min(b, far1), a) - a - len, 0);
    return b > a;
}
float dkDepth(float3 p, int k)   // -1 outside zone k; 0 at its side .. 1 its deepest (the ground and the top are no edge)
{
    float3 a = p - gDkLo[k].xyz, b = gDkHi[k].xyz - p;
    if (any(a < 0) || any(b < 0)) return -1;
    int n = (int)gDkN[k]; float m = min(min(a.x, a.z), min(b.x, b.z));
    if (n >= 3)
    {
        bool ins = false; m = 1e9; float2 u = dkCorner(k, n - 1);
        [loop] for (int i = 0; i < n; i++)
        {
            float2 w = dkCorner(k, i), e = w - u, r = p.xz - u;
            if ((u.y > p.z) != (w.y > p.z) && r.x < e.x * r.y / e.y) ins = !ins;
            r -= e * saturate(dot(r, e) / max(dot(e, e), 1e-6)); m = min(m, dot(r, r)); u = w;
        }
        if (!ins) return -1; m = sqrt(m);
    }
    return saturate(m / max(gDkLo[k].w, 1));
}
float dkFar(int2 q, float lz)   // the distance at another pixel (the sky: far)
{
    q = clamp(q, int2(0, 0), int2(gDepth.zw) - 1); float z = gSceneDepth.Load(int3(q, 0));
    return z >= 0.99999 ? 1e5 : linDepth(z);
}
float dkBank(float3 w, float t)   // banks of fog creeping over the land: how thick here (about 0.35 .. 1.65, 1 in the middle)
{
    float n = rnoise(w.xz * 0.085 + float2(t * 0.035, t * 0.02) + w.y * 0.05) * 0.62 + rnoise(w.xz * 0.27 + float2(-t * 0.06, t * 0.045) + w.y * 0.21) * 0.38;
    return 0.35 + 1.3 * smoothstep(0.22, 0.78, n);
}
// the air between the camera and a thing drawn after the fog (particles, the zones): rgb what it adds, a what it lets through - the ground fog and
// haze (the fog grid, else a short march), then the far fog into the sky's colour. Under water the view has its own murk: left alone
float4 particleAir(float3 rel, float2 px)
{
    if (gEnvPart.z > 0.5) return float4(0, 0, 0, 1);
    float dist = length(rel); float3 dir = rel / max(dist, 1e-3); float4 air = float4(0, 0, 0, 1);
    if (gFogG.w > 0.5) air = fogGridAt(px / gDepth.zw * float2(2, -2) + float2(-1, 1), dist);
    else if (gVolume.y > 0 || gEnv.w > 0 || gLookFog.x > 0)
    {
        const int N = 6; float dt = min(dist, 192) / N;
        float3 amb = gAmbient.rgb * 0.55 * (1 - gWeather.z * 0.4) + gSunColor.rgb * 0.18 * gOcc.z;
        [unroll] for (int k = 0; k < N; k++)
        {
            float y = gCamPos.y + dir.y * (k + 0.5) * dt, dl = lookFogAt(y);
            float d = gVolume.y * exp(-max(y - 1, 0) / 7) + gVolume.y * 0.06 + gEnv.w + dl, own = dl / max(d, 1e-4), a = exp(-d * dt);
            air.rgb += air.a * (amb * lerp(float3(1, 1, 1), gLookFogCol.rgb * 1.6, own) + gLookFogCol.rgb * gLookFogCol.w * own) * (1 - a); air.a *= a;
        }
    }
    float f = saturate((dist - gFogRange.x) / max(gFogRange.y - gFogRange.x, 1)); f *= f * (1 - gFogRange.w);
    float3 sky = skyColor(dir) * (gOcc.x > 0.5 ? gOcc.y : 1);
    return float4(air.rgb * (1 - f) + sky * f, air.a * (1 - f));
}
// the same with the fog on the ground: what lies in front of a zone. The zones are painted into the finished picture; behind this they stand in the world
float4 zoneAir(float3 dir, float2 px, float dist)
{
    float4 air = particleAir(dir * dist, px);
    if (gHill.x > 0 && gHill2.w > 0.5 && gEnvPart.z < 0.5) { float4 lf = lowFog(dir, dist); air.rgb += air.a * lf.rgb; air.a *= lf.a; }
    return air;
}
float zoneThrough(float3 dir, float2 px, float dist)   // ... only how much gets through it (cheaper: no light, fewer steps - the wall of a zone is soft)
{
    if (gEnvPart.z > 0.5) return 1;
    float f = saturate((dist - gFogRange.x) / max(gFogRange.y - gFogRange.x, 1)), T = 1 - f * f * (1 - gFogRange.w); if (T < 0.004) return 0;
    if (gFogG.w > 0.5) T *= fogGridAt(px / gDepth.zw * float2(2, -2) + float2(-1, 1), dist).a; else T = particleAir(dir * dist, px).a;
    if (T > 0.004 && gHill.x > 0 && gHill2.w > 0.5) T *= lowFogA(dir, dist);
    return T;
}
float2 dkSide(float3 e, int k)   // the outline's side nearest to a place (camera-relative): which way out of the zone, flat
{
    int n = (int)gDkN[k];
    if (n < 3) { float2 a = e.xz - gDkLo[k].xz, b = gDkHi[k].xz - e.xz; float m = min(min(a.x, a.y), min(b.x, b.y)); return m == a.x ? float2(-1, 0) : m == b.x ? float2(1, 0) : m == a.y ? float2(0, -1) : float2(0, 1); }
    float best = 1e9; float2 u = dkCorner(k, n - 1), o = float2(1, 0);
    [loop] for (int i = 0; i < n; i++) { float2 v = dkCorner(k, i), g = v - u, q = e.xz - u; q -= g * saturate(dot(q, g) / max(dot(g, g), 1e-6)); float d = dot(q, q); if (d < best) { best = d; o = float2(g.y, -g.x) / max(length(g), 1e-3); } u = v; }   // (the inside is on the left)
    return o;
}
// The wall of a dark zone, seen from outside: a thick black bank of clouds, a real volume. Its face is carved into billows, violet light from
// inside leaks out where it is thin, now and then a small bolt lights it from within, and toward the top it breaks up into loose pieces.
static float sWallVein = 0; static float3 sWallTop = 0;   // (set before the wall is drawn: the sky's light as it shows on the screen)
float3 dkWallThick(float3 p, float deep, float up, float t, float far1, bool again, inout float3 slow)   // x how thick at a place (world), y how puffy it is there (its crests 1, its hollows 0), z a crack in it (1 in the middle). deep: blocks behind the border; up: 0 low .. 1 at the zone's top
{
    float3 w = p + float3(t * 0.30, -t * 0.16, t * 0.17);
    if (!again) { float2 hu = gNoise.SampleLevel(gLinear, w / float3(223, 151, 223), 0), bi = gNoise.SampleLevel(gLinear, w / float3(83, 61, 83), 0); slow = float3(hu.x * 0.22 + bi.x * 0.16, bi.y, hu.y); sWallVein = hu.x + bi.x * 0.12; }   // (again: a second look close by - the large shapes are the same there)
    float2 mid = gNoise.SampleLevel(gLinear, (w + float3(0, -t * 0.28, 0)) / float3(31, 26, 31), 0);
    float solid = saturate(deep / 9.0);                                                   // the face: hollows reach up to 9 blocks in
    float torn = smoothstep(0.30, 1.0, up + (slow.z - 0.5) * 0.45);                       // toward the top: more and more of it missing
    float bare = lerp(0.62, 0.20, solid) + torn * 0.52 - (1 - up) * 0.03;
    bool air = (slow.y * 0.42 + mid.y * 0.40 + 0.15) * 0.62 + slow.x <= bare, veined = !again && torn < 0.99 && sWallVein > 0.46;   // (open air whatever the fine noise says: most of the way through the torn top - nothing more to look up)
    [branch] if (air && !veined) return float3(0, smoothstep(0.34, 0.66, slow.y * 0.42 + mid.y * 0.40 + 0.09), 0);
    float fine = far1 < 260 ? gNoise.SampleLevel(gLinear, (w + float3(t * 0.25, -t * 0.6, 0)) / 11.3, 0).y : 0.5; float close1 = saturate(1.4 - far1 / 50);
    [branch] if (close1 > 0 && !air) fine = lerp(fine, fine * 0.55 + gNoise.SampleLevel(gLinear, (w + float3(-t * 0.3, -t * 0.9, t * 0.2)) / 4.3, 0).y * 0.45, close1);
    float puff = slow.y * 0.42 + mid.y * 0.40 + fine * 0.18, n = puff * 0.62 + slow.x;
    float crack = 0;
    [branch] if (veined) { float vein = abs(gNoise.SampleLevel(gLinear, (w + (mid.x - 0.5) * 14) / float3(97, 119, 97), 0).x - 0.5); crack = (1 - smoothstep(0.004, 0.030, vein)) * smoothstep(0.46, 0.60, sWallVein) * (1 - torn); }
    float need = bare + crack * 0.34 * (1 - solid * 0.35);
    return float3(smoothstep(0.0, 0.13, n - need), smoothstep(0.34, 0.66, puff), crack);
}
float2 dkBoltAt(float2 q, float seed)   // a bolt's own plane (x along the wall, y up from its foot): x how near its line, y how far along it (0..1)
{
    float len = 11 + 15 * frac(seed * 7.31), v = saturate(q.y / len);
    float path = (rnoise(float2(q.y * 0.32 + seed * 31, seed * 9)) - 0.5) * 7 + (rnoise(float2(q.y * 1.15 + seed * 17, seed * 5)) - 0.5) * 2.6 + (rnoise(float2(q.y * 3.7, seed * 3)) - 0.5) * 0.8;
    float d = abs(q.x - path), fork = 0.35 + 0.3 * frac(seed * 3.77), side = frac(seed * 5.13) > 0.5 ? 1 : -1;
    if (v > fork) d = min(d, abs(q.x - path - side * (v - fork) * len * 0.75 - (rnoise(float2(q.y * 1.6, seed * 23)) - 0.5) * 1.5) + (v - fork) * 0.25);
    float ends = max(-q.y, q.y - len); return float2(max(d, ends * 0.7), v);
}
// rgb what it gives, a what gets through it. a0: where the ray goes in, b1: where it ends (the zone's far side, or a thing), nrm: the border's own direction there (outward, flat)
float4 dkWall(float3 dir, float a0, float b1, int zk, float2 nrm, float2 px)
{
    float t = gDk0.w, ground = gDkLo[zk].y + gCamPos.y, tall = max(gDkHi[zk].y - gDkLo[zk].y, 4), into = max(abs(dir.x * nrm.x + dir.z * nrm.y), 0.12);
    float foot = max(ground, gCamPos.y - 40), high = max(ground + tall - foot, 6);        // (a zone that begins deep under the ground: it starts to tear above him, not down there)
    float thick = 26, len = min(b1 - a0, min(thick / into, 95)); if (len <= 0) return float4(0, 0, 0, 1);
    const int N = a0 < 45 ? 26 : a0 < 110 ? 20 : 15; float dt = len / N, jt = frac(52.9829189 * frac(dot(px, float2(0.06711056, 0.00583715))));
    float low1 = max(ground, floor((gCamPos.y - 6) / 16) * 16) + 6;   // (they start a little above where he stands)
    // the bolts: the wall in pieces of 44 blocks; in each of them, every few seconds, perhaps one
    float2 along = float2(-nrm.y, nrm.x); float3 e0 = dir * (a0 + min(3.5 / into, len)) + gCamPos.xyz; float u = dot(float2(e0.x, e0.z), along), flash = 0; float3 boltAt = 0; float2 bolt = float2(1e3, 0);
    [unroll] for (int s = -1; s <= 1; s++)
    {
        float cell = floor(u / 44 + s + 0.5), slot = floor(t / 4.3 + hash21(float2(cell, 3.1))), when = (t / 4.3 + hash21(float2(cell, 3.1)) - slot) * 4.3, r = hash21(float2(cell * 1.7 + 0.3, slot * 0.61 + 1.9)); if (r > 0.24) continue;
        float seed = r / 0.24, on = gDkCam.w * saturate(when / 0.05) * exp(-max(when - 0.05, 0) * 6.5) * (0.75 + 0.25 * cos(when * 34)); if (on < 0.02) continue;   // (up at once, gone in about half a second; no hard flicker)
        float2 at = float2((cell + (hash21(float2(slot, cell)) - 0.5) * 0.5) * 44, low1 + hash21(float2(cell, slot + 7.7)) * min(high * 0.4, 24));
        float2 q = float2(u - at.x, e0.y - at.y), l = dkBoltAt(q, seed);
        if (l.x < bolt.x) { bolt = l; } float2 c = q - float2(0, 7); float glow = on * exp(-dot(c, c) / 170); flash = max(flash, glow); if (l.x < 3) boltAt = float3(on, seed, 1);
    }
    float line1 = boltAt.x * exp(-max(bolt.x - max(0.05, a0 * 0.0011), 0) * 7.0 / max(1, a0 * 0.02)) * lerp(1, 0.45, bolt.y);
    // through it
    float3 sum = 0; float through = 1; const float3 violet = float3(0.36, 0.10, 0.80); float3 top = sWallTop; float line0 = 3.5 / into;
    float breathe = smoothstep(0.50, 0.72, gNoise.SampleLevel(gLinear, float3(u / 130 + t * 0.004, e0.y / 95, t * 0.006), 0).x);   // where the light inside is strong just now
    bool done = false; float seen = 1;   // seen: how much of the bolt gets out of the cloud
    [loop] for (int i = 0; i < N; i++)
    {
        float x = (i + jt) * dt; float3 p = dir * (a0 + x) + gCamPos.xyz; float up = saturate((p.y - foot) / high), deep = x * into;
        if (!done && x > line0) { seen = through; done = true; }
        float3 slow = 0, k = dkWallThick(p, deep, up, t, a0, false, slow); float d = k.x;
        float inner = smoothstep(1.5, 10, deep) * (0.12 + 0.88 * breathe); sum += violet * (k.z * inner * 0.075 * dt * into) * through;   // (the light stands in the cracks like in fog)
        if (d < 0.004) continue;
        float op = 1 - exp(-d * dt * into * 1.3); if (op * through < 0.012) { through *= 1 - op; continue; }   // (next to nothing here)
        float3 k2 = dkWallThick(p + float3(0, 3.4, 0) + float3(nrm.x, 0, nrm.y) * 1.8, max(deep - 1.8, 0), up, t, a0, true, slow); float d2 = k2.x, relief = saturate((k.y - k2.y) * 1.7 + 0.35);   // toward the open sky: is there cloud, too?
        float open = saturate(1 - d2);
        float3 col = float3(0.0022, 0.0016, 0.0038) + top * (0.055 * relief * relief * k.y + 0.075 * open * (0.2 + 0.8 * k.y)) * lerp(0.35, 1.1, up);   // black; the crests and upper edges take a little of the sky
        col += violet * (0.10 * inner * (1 - d * 0.85) * (1 - smoothstep(0.35, 0.8, up) * 0.8) + 0.5 * k.z * inner + flash * 0.40 * (1 - d * 0.5) * (0.3 + 0.7 * k.y) * saturate(1.2 - abs(deep - 4) * 0.12));   // the light inside, and a bolt's
        sum += col * op * through; through *= 1 - op; if (through < 0.03) { through = 0; break; }
    }
    if (!done) seen = through;
    sum += float3(0.72, 0.42, 1.0) * line1 * 3.2 * seen * smoothstep(0.25, 0.8, 1 - through);   // (only where there is cloud around it: none in the open sky over a gap)
    // what is left of the view through the body of it: the light inside, not the land behind
    float up1 = saturate((e0.y - foot) / high), body = len >= min(thick / into, 95) - 0.5 ? 1 - smoothstep(0.28, 0.62, up1) : 0;
    sum += violet * (0.05 + 0.34 * breathe + flash * 0.5) * through * body; through *= 1 - body;
    return float4(sum, through);
}
static float sSeen = 1;                    // darkZones: how much of the zone shows through the air in front of it
static float sZoneAt = -1;                 // darkZones: how far away the zone it drew begins (0: the camera is in it, -1: none here)
static float sHide = 0, sHideAt = 1e5;     // a loading zone's black in front of what this pixel shows: how much of it, how far away
float3 darkZones(float3 c, int2 px, float2 ndc, float zb)
{
    if (gDk0.x < 0.5) return c;
    float3 dir = normalize(gCamF.xyz + gCamR.xyz * (ndc.x * gProj.x * gProj.y) + gCamU.xyz * (ndc.y * gProj.x));
    bool sky = zb >= 0.99999;
    float lz = sky ? 1e5 : linDepth(zb), dist = sky ? 1e5 : lz / max(dot(dir, gCamF.xyz), 1e-3);
    if (sHide > 0.5) { sky = false; dist = min(dist, sHideAt); lz = dist * max(dot(dir, gCamF.xyz), 1e-3); }   // (the black is what stands here)
    float3 P = dir * dist;
    const float3 c0 = c; int zk = -1; float a = 1e9, b = 0, gap = 0;   // the nearest zone along this pixel's ray
    [loop] for (int k = 0; k < 4; k++) { if (k >= (int)gDk0.x) break; float ta, tb, g; if (dkHit(dir, k, dist, ta, tb, g) && ta < a) { a = ta; b = tb; gap = g; zk = k; } }
    if (zk < 0) return c;
    const float nudge = 0.06 + dist * dist * 2e-6;   // (far off, distances are less exact)
    if (a >= dist + nudge * 2) return c;             // (what this pixel shows is in front of the zone)
    const float3 W = float3(0.2126, 0.7152, 0.0722);
    bool camIn = a <= 0;
    float deep = camIn ? gDkCam.x : 0, pd = camIn ? deep : -1;
    if (!sky)   // in or out goes by the block a face belongs to (a little way in behind it): faces lying exactly on the border would flip back and forth
    {
        float3 bn = gSurface.Load(int3(px, 0)).xyz * 2 - 1;
        pd = dkDepth(P - bn / max(length(bn), 1e-3) * nudge, zk);
    }
    if (a >= dist && pd < 0) return c;
    if (a > 0.01) { sSeen = zoneThrough(dir, float2(px) + 0.5, a); if (sSeen < 0.004) return c0; }   // (far off in the fog: nothing of it to see, nothing to work out)
    sZoneAt = a;
    float4 wall = float4(0, 0, 0, 1);
    [branch] if (!camIn) wall = dkWall(dir, a, min(b, dist), zk, dkSide(dir * a, zk), float2(px) + 0.5);
    [branch] if (wall.a < 0.01) c = wall.rgb;   // (nothing of the inside shows through it: no need to work that out)
    else
    {
    float inside = pd >= 0 ? 1 : 0;
    float3 lant = gDkLant.xyz; float lr = 2.7;   // (Lorey: 48 px)
    float ld = sky ? 1e5 : length(P - lant), inner = gDkLant.w * (ld < lr * 0.67 ? 1 : ld < lr ? 0.4 : 0);
    if (sky && camIn)   // no sun: a flat violet ceiling, lighter toward the horizon (the concept's background)
        c = lerp(lerp(dkLin(float3(0.27, 0.23, 0.33)), dkLin(float3(0.11, 0.085, 0.135)), deep), lerp(dkLin(float3(0.17, 0.11, 0.25)), dkLin(float3(0.07, 0.05, 0.1)), deep), saturate(dir.y * 1.6));
    if (sky && camIn) c *= 0.82 + 0.36 * (rnoise(dir.xz / (abs(dir.y) + 0.25) * 1.3 + gDk0.w * 0.012) * 0.6 + rnoise(dir.xz / (abs(dir.y) + 0.25) * 3.4 - gDk0.w * 0.02) * 0.4);   // (barely: the ceiling hangs low and creeps)
    float sw = 0;   // one of the swallowed: grey even in the lantern's light, a stronger rim, an outline that looms through the fog
    if (!sky) [loop] for (int si = 0; si < (int)gDkCam.z; si++) { float3 v = P - gDkSw[si].xyz; if (v.y > 0.05 && v.y < gDkSw[si].w * 1.08 && dot(v.xz, v.xz) < 0.56) { sw = 1; inner = 0; break; } }
    float edgeOl = 0;   // (the outline: drawn after the fog, so far shapes still show through it)
    if (inside > 0.5)
    {
        float l = dot(c, W), sat = lerp(lerp(0.10, 0.05, pd), 0.6, inner);   // nearly grey (the lantern remembers some colour)
        { float mx = max(c.r, max(c.g, c.b)), chroma = (mx - min(c.r, min(c.g, c.b))) / max(mx, 1e-4);   // (violet keeps its colour: the squares, the flames)
          if (c.b >= mx && c.r > c.g) sat = max(sat, saturate((chroma - 0.35) * 4)); }
        float3 g = lerp(l.xxx, c, sat);
        float sh = 1 - smoothstep(0.0, 0.08, l);                               // the dark parts: toward violet-black (#120819)
        g = lerp(g, dkLin(float3(0.071, 0.031, 0.098)) + l * float3(0.8, 0.65, 1.1), sh * 0.75);
        c = g;
        if (!sky)   // cel light: three flat steps, from where the pale smudge is (there is no sun to shade things), and the lantern's three rings of gold
        {
            float3 n = gSurface.Load(int3(px, 0)).xyz * 2 - 1; n /= max(length(n), 1e-3);
            float3 sm = normalize(float3(gSunDir.x, max(abs(gSunDir.y), 0.55), gSunDir.z)); float nl = dot(n, sm);
            c *= lerp(0.5, 0.78, smoothstep(-0.02, 0.02, nl)) + 0.62 * smoothstep(0.36, 0.40, nl);
            if (gDkLant.w > 0.01)
            {
                float3 tl = lant - P; float fl = 1 + 0.05 * sin(gDk0.w * 7.3) + 0.04 * sin(gDk0.w * 12.7), q = ld / (lr * 1.35 * fl);   // (its flame isn't still)
                float ring = q < 0.42 ? 1 : q < 0.72 ? 0.62 : q < 1 ? 0.3 : 0; ring *= dot(n, tl) > 0 ? 1 : 0.5;
                c = lerp(c, (c * 1.5 + 0.012) * float3(1.55, 1.08, 0.5), ring * gDkLant.w * (1 - 0.65 * sw));
            }
            float nv = saturate(-dot(n, dir)); c += dkLin(float3(0.549, 0.278, 0.922)) * 0.10 * pow(1 - nv, 5) * saturate(1 - lz / 30);   // a touch of violet on faces seen almost from the side
        }
        if (!sky)   // outlines on every edge, a violet rim just inside every silhouette
        {
            float sc = max(1, gDepth.w / 720); int w = max(1, (int)round(gDk0.z * sc * 0.5));
            float3 n = gSurface.Load(int3(px, 0)).xyz * 2 - 1;
            const int2 d4[4] = { int2(1, 0), int2(-1, 0), int2(0, 1), int2(0, -1) };
            float edge = 0, rim = 0;
            [unroll] for (int q = 0; q < 4; q++)
            {
                float l2 = dkFar(px + d4[q] * w, lz);
                if (l2 > lz * 1.04) edge = 1;                                              // a silhouette: what is next to it is farther
                else if (abs(l2 - lz) < lz * 0.04 && dot(n, gSurface.Load(int3(clamp(px + d4[q] * w, int2(0, 0), int2(gDepth.zw) - 1), 0)).xyz * 2 - 1) < 0.707) edge = 1;   // a block's edge
                [branch] if (lz < 40) [unroll] for (int s = 1; s <= 4; s++) if (dkFar(px + d4[q] * (int)round(s * sc), lz) > lz * 1.08) rim = max(rim, 1 - (s - 1) / 4.0);
            }
            rim *= 1 - sHide; edge *= 1 - sHide;   // (no outlines of what is behind the black)
            rim *= saturate(1 - (lz - 18) / 22);   // (near things only: far off, small things would be all rim)
            c = lerp(c, dkLin(float3(0.549, 0.278, 0.922)), lerp(0.3, 0.55, sw) * rim);
            edgeOl = edge * lerp(1, sw > 0.5 ? 0.9 : 0.4, saturate((lz - 12) / 40));   // (far away: fainter, or small things are nothing but lines)
        }
    }
    {   // the fog: only the part of the view inside the zone counts; Wren's lantern keeps a bubble of it thin
        float seg = max(min(b, dist) - a - gap, 0);
        float br = lerp(4.8, 3.3, deep), tc = dot(lant, dir), h2 = br * br - (dot(lant, lant) - tc * tc);   // (85 / 58 px)
        if (h2 > 0 && gDkLant.w > 0.01) { float s0 = tc - sqrt(h2), s1 = tc + sqrt(h2); seg -= max(min(s1, min(b, dist)) - max(s0, a), 0) * 0.88 * gDkLant.w; }
        float start = lerp(0, 4.0, deep), fall = lerp(24, 5.9, deep), fmax = lerp(0.92, 0.985, deep);   // (edge: 430 px; deep: from 70 px, 105 px, up to 98.5 %)
        float bank = 1;
        {   // not an even haze: banks of it creep past, thicker here, thinner there
            float e = min(min(b, dist), a + 56), dt = (e - a) / 7, sum = 0, ws = 0, jt = frac(52.9829189 * frac(dot(float2(px), float2(0.06711056, 0.00583715))));
            [loop] for (int s = 0; s < 7; s++) { float ts = a + (s + jt) * dt, wt = 1 / (1 + s * 0.35); sum += dkBank(dir * ts + gCamPos.xyz, gDk0.w) * wt; ws += wt; }
            bank = sum / ws; seg *= lerp(1, bank, saturate(seg / 5));
        }
        float f = fmax * (1 - exp(-pow(max(seg - start, 0) / fall, 1.2)));
        float feet = lant.y - 1.0, py = sky ? 1e5 : P.y;
        f = 1 - (1 - f) * (1 - fmax * 0.45 * (1 - saturate((py - feet) / (sky ? 2.5 : 1.2 + 2.2 * rnoise((P.xz + gCamPos.xz) * 0.22 + gDk0.w * 0.05)))) * saturate(seg / 6));   // thicker on the ground, its top uneven
        float hk = sky ? saturate(dir.y * 2) : saturate((py - feet) / 14);
        float3 lo = lerp(dkLin(float3(0.26, 0.22, 0.34)), dkLin(float3(0.114, 0.094, 0.145)), deep), hi = lerp(dkLin(float3(0.17, 0.12, 0.24)), dkLin(float3(0.071, 0.055, 0.094)), deep);
        float3 fogC = lerp(lo, hi, hk);
        if (!sky)   // things in the fog: a deeper violet than the haze behind them, and never quite gone - far shapes stay readable as silhouettes
        {
            fogC = lerp(fogC, lerp(dkLin(float3(0.27, 0.18, 0.37)), dkLin(float3(0.094, 0.05, 0.15)), deep), 0.6);
            f = min(f, lerp(0.86, 0.94, deep));
        }
        fogC *= lerp(1, 0.55 + 0.75 * bank, sky ? 0.5 : 0.8) * lerp(1, 1.9, deep * saturate(1 - hk * 0.8));   // (thick banks paler than the gaps between them; deep inside the low fog glows faintly, or it is only dark, not fog)
        c = lerp(c, fogC, saturate(f));
        c = lerp(c, gDk0.y > 0.5 ? dkLin(float3(0.02, 0.012, 0.031)) : dkLin(float3(0.169, 0.051, 0.259)), 0.85 * edgeOl * lerp(1, lerp(0.45, 0.85, sw), saturate(f)));
        if (sky && camIn) { float sd = dot(dir, normalize(gSunDir.xyz)); c += dkLin(float3(0.55, 0.52, 0.58)) * exp(-(1 - sd) * 90) * 0.35 * gDkCam.y; }   // a pale smudge where the sun should be
        if (gDkLant.w > 0.01)   // the lantern's glow in the fog itself: a soft ball of gold, larger where the fog is thick
        {
            float hh = sqrt(max(dot(lant, lant) - tc * tc, 0) + 0.09), e2 = min(min(b, dist), 1e4), gl = (atan((e2 - tc) / hh) - atan((a - tc) / hh)) / hh;
            c += float3(1.0, 0.62, 0.22) * gl * lerp(0.006, 0.013, deep) * gDkLant.w * exp(-hh * 0.45);
        }
        if (camIn)   // the dark closes in from the sides of the picture, the deeper the more (never still)
        {
            float2 e = float2(ndc.x, ndc.y * 0.9); float r = length(e); float2 u = e / max(r, 1e-3);
            float ink = smoothstep(0.95, 1.5, r + (rnoise(u * 2.6 + float2(gDk0.w * 0.09, -gDk0.w * 0.06)) - 0.35) * 0.5) * lerp(0.25, 0.85, deep);
            c = lerp(c, dkLin(float3(0.055, 0.025, 0.085)), saturate(ink));
        }
    }
    if (!camIn)   // seen from outside: the wall in front of it. Toward its top the zone itself ends softly, too (no edge of a box in the sky)
    {
        float y0 = max(gDkLo[zk].y, -40), upE = saturate((dir.y * a - y0) / max(gDkHi[zk].y - y0, 6));
        c = lerp(c, c0, smoothstep(0.30, 0.72, upE)) * wall.a + wall.rgb;
    }
    if (sky && camIn)   // flames with only the sky behind them (they leave no distance): they still burn there (not the sun)
    {
        float3 over = max(c0 - 0.9, 0) * (1 - smoothstep(0.97, 0.985, dot(dir, normalize(gSunDir.xyz)))); c += min(over, 3) * lerp(0.8, 0.35, deep);
    }
    }
    if (gDkFront[zk].w >= 0)   // its beacon is lit: the light runs out from there and the dark burns off before it (what this pixel shows goes by where its ray ends in the zone)
    {
        float3 e = dir * min(min(b, dist), 1e4), wp = e + gCamPos.xyz; float r = length(e - gDkFront[zk].xyz), fr = gDkFront[zk].w;
        float n = rnoise(wp.xz * 0.21 + wp.y * 0.13 + gDk0.w * 0.25) * 0.65 + rnoise(wp.xz * 0.7 - wp.y * 0.4 - gDk0.w * 0.6) * 0.35, x = r - fr + (n - 0.5) * 9;
        c = lerp(c0, c, smoothstep(-1, 5, x));
        c += float3(1.0, 0.78, 0.42) * (0.55 * exp(-abs(x) * 0.8) + 0.10 * exp(-abs(x) * 0.18)) * saturate(fr / 6);   // the edge of the light, gold
        float3 B = gDkFront[zk].xyz; float al = dot(B, dir), h = length(B - dir * al);   // its fire, and a glow around it: through whatever dark is still behind it
        if (al > 0 && al < dist + 1) { c = lerp(c, c0, smoothstep(4.5, 1.5, h) * saturate(max(c0.r, max(c0.g, c0.b)) * 2 - 0.8)); c += float3(1.0, 0.74, 0.36) * 0.16 * exp(-h * 0.8) * saturate(fr / 3); }
    }
    return c;
}

// ---------------------------------------------------------------- loading zones: a doorway full of black, spilling out of its front along the ground
float lzThick(float3 q, float3 h, float spill, float t)   // how thick the black is at a place in the zone (x sideways, y up, z from its middle to its front)
{
    float3 w = floor(q * 16 + 0.5) / 16;   // (in the blocks' own pixels)
    float n = rnoise(float2(w.x * 0.9 + w.z * 0.5 + 5.3, w.y * 0.8 - w.z * 0.6 + t * 0.32)) * 0.6 + rnoise(float2(w.x * 2.3 - t * 0.17, w.z * 2.0 + w.y * 1.7 - t * 0.45)) * 0.4;
    float z = q.z - h.z;
    if (z <= 0) { float e = min(min(h.x - abs(q.x), h.y - q.y), min(q.y + 0.4, q.z + h.z)); return 11 * smoothstep(-0.35, 0.05, e + (n - 0.5) * 0.25); }
    float tong = rnoise(float2(w.x * 1.15 + 3.1, t * 0.16 + w.y * 0.35)) * 0.6 + rnoise(float2(w.x * 2.9 + t * 0.1, w.y * 0.9 - t * 0.3)) * 0.4;   // tongues of it, reaching out and drawing back
    float s = z / (spill * lerp(0.55, 1.25, tong) * lerp(1, 0.42, saturate(q.y / h.y))); if (s >= 1) return 0;
    float side = h.x + 1.3 * z / spill - abs(q.x), top = h.y * lerp(1, 0.15, smoothstep(0, 0.6, z / spill)) - q.y;   // (it sinks as it comes out, and spreads)
    return 7.5 * smoothstep(-0.1, 0.45, side + (n - 0.5) * 0.7) * smoothstep(-0.1, 0.5, top + (n - 0.5) * 0.9) * pow(1 - s, 0.9) * lerp(0.55, 1.3, n);
}
float dkFirst(float3 dir, float dist)   // how far away the nearest dark zone begins that way (1e9: none before `dist`)
{
    float a = 1e9; [loop] for (int k = 0; k < 4; k++) { if (k >= (int)gDk0.x) break; float ta, tb, g; if (dkHit(dir, k, dist, ta, tb, g)) a = min(a, ta); } return a;
}
float loadZones(int2 px, float2 ndc, float zb, out float at)   // how much of the picture gets through them (0: black); at: how far away the black is
{
    at = 0; float got = 0; if (gLz0.x < 0.5) return 1;
    float3 dir = normalize(gCamF.xyz + gCamR.xyz * (ndc.x * gProj.x * gProj.y) + gCamU.xyz * (ndc.y * gProj.x));
    float dist = zb >= 0.99999 ? 1e5 : linDepth(zb) / max(dot(dir, gCamF.xyz), 1e-3), sum = 0;
    float jt = frac(52.9829189 * frac(dot(float2(px), float2(0.06711056, 0.00583715))));
    [loop] for (int k = 0; k < 4; k++)
    {
        if (k >= (int)gLz0.x || sum > 7) break;
        float2 f = gLzTurn[k].xy; float3 h = gLzSize[k].xyz, o = -gLzPos[k].xyz; float spill = gLzPos[k].w;
        float3 ro = float3(o.x * f.y - o.z * f.x, o.y, o.x * f.x + o.z * f.y), rd = float3(dir.x * f.y - dir.z * f.x, dir.y, dir.x * f.x + dir.z * f.y);
        float3 inv = 1 / (abs(rd) > 1e-6 ? rd : 1e-6), ta = (float3(-h.x - 1.8, -0.4, -h.z - 0.5) - ro) * inv, tb = (float3(h.x + 1.8, h.y + 0.6, h.z + spill * 1.25) - ro) * inv, mn = min(ta, tb), mx = max(ta, tb);
        float t0 = max(max(max(mn.x, mn.y), mn.z), 0), t1 = min(min(min(mx.x, mx.y), mx.z), dist); if (t1 <= t0) continue;
        float dt = (t1 - t0) / 32;
        [loop] for (int s = 0; s < 32; s++)
        {
            float ts = t0 + (s + jt) * dt, near_ = lerp(1, smoothstep(0.55, 0.95, ts / max(gLz0.z, 0.1)), gLz0.w);   // (the camera may stand in it while the hero doesn't)
            if (near_ > 0.001) { float q = lzThick(ro + rd * ts, h, spill, gLz0.y) * near_ * dt, w = exp(-sum) * (1 - exp(-q)); at += w * ts; got += w; sum += q; }
            if (sum > 7) break;
        }
    }
    at /= max(got, 1e-4); return saturate(exp(-sum) * 1.006 - 0.006);   // (really black, not nearly)
}

float4 PS_Post(SkyOut i) : SV_Target
{
    float tvBoost = 1;
    if (gDeath.z > 0.001)   // an old TV switching off: the picture squeezes into a bright line, the line into a dot, then black
    {
        float p = gDeath.z;
        if (p >= 0.6)
        {
            float q = saturate((p - 0.6) / 0.4), w = lerp(0.7, 0.0, q * q), lh = 3 / max(gDepth.w, 1);
            float k = saturate(1 - abs(i.ndc.y) / lh) * saturate(1 - abs(i.ndc.x) / max(w, 1e-4)) * (1 - q * 0.6);
            return float4(k.xxx * (1 - gDeathCol.w * 0), 1);
        }
        float band = lerp(1, 0.004, smoothstep(0, 1, p / 0.6));
        if (abs(i.ndc.y) > band) return float4(0, 0, 0, 1);
        i.ndc.y /= band; i.pos.y = (-i.ndc.y * 0.5 + 0.5) * gDepth.w;
        tvBoost = 1 + 4 * (1 - band) * (1 - band);
    }
    if (gDeath.x > 0.01)   // static: rows of the picture torn sideways
    {
        float row = floor(i.pos.y / 7), ft = floor(gDeath.w * 24);
        if (postHash(float2(row, ft)) > 1 - 0.35 * gDeath.x) { float sh = (postHash(float2(row + 3.1, ft)) - 0.5) * 90 * gDeath.x; i.pos.x = clamp(i.pos.x + sh, 0, gDepth.z - 1); i.ndc.x = i.pos.x / gDepth.z * 2 - 1; }
    }
    if (gVisFx.w > 0.01)   // a shock: rows torn sideways for a moment
    {
        float row = floor(i.pos.y / 5), ft = floor(gVMisc.y * 30);
        if (postHash(float2(row, ft + 77)) > 1 - 0.3 * gVisFx.w) { float sh = (postHash(float2(row + 5.3, ft)) - 0.5) * 60 * gVisFx.w; i.pos.x = clamp(i.pos.x + sh, 0, gDepth.z - 1); i.ndc.x = i.pos.x / gDepth.z * 2 - 1; }
    }
    int2 px = int2(i.pos.xy);
    float2 uv = i.ndc * float2(0.5, -0.5) + 0.5;
    float dz = gSceneDepth.Load(int3(px, 0));
    if (dz >= gVHud.x && dz < gVHud.y) {   // the helmet's own parts: no visor look, no grade, no eye adaptation on them (the arm cannon gets it)
        float3 h = postBase(px, uv, 1);
        float2 v0 = i.ndc; h *= 1 - 0.18 * dot(v0, v0) * 0.5;
        if (gBoot.w > 0.5) h *= gBoot.x * gBoot.x;   // the boot-up: the helmet fades in first
        return float4(pow(max(deathFx(h, px, tvBoost), 0), 1 / 2.2), 1);
    }
    float dropRim = 0;
    if (gWater2.y > 0.003 || gWater2.w > 0.003) { float2 o; visorDrops(i.pos.xy, o, dropRim); px = clamp(px + int2(round(o)), int2(0, 0), int2(gDepth.zw) - 1); uv = (float2(px) + 0.5) / gDepth.zw; }
    float fogM = glassFog(uv), frostCrys, frostM = glassFrost(uv, frostCrys); float2 splatG; float splatM = glassSplat(uv, splatG);
    if (frostM > 0.003 || splatM > 0.003)   // frosted glass scatters the view; a splat bends it
    {
        float2 j = (float2(postHash(float2(px) + 3.3), postHash(float2(px) + 9.1)) - 0.5) * 7 * frostM + splatG * 14 * splatM;
        px = clamp(px + int2(round(j)), int2(0, 0), int2(gDepth.zw) - 1); uv = (float2(px) + 0.5) / gDepth.zw;
    }
    float expo = lookExposure();
    float3 c = postBase(px, uv, expo);
    c *= 1 - dropRim * 0.35;   // a drop's dark rim
    if (fogM > 0.003)   // fogged up: the view blurred and milky, tiny beads of water in it
    {
        float3 b = 0;
        [unroll] for (int k = 0; k < 8; k++) { float a = k * 0.785; int2 o = int2(round(float2(cos(a), sin(a)) * 14 * fogM)); b += postBase(clamp(px + o, int2(0, 0), int2(gDepth.zw) - 1), uv + float2(o) / gDepth.zw, expo); }
        b /= 8; float l = dot(b, float3(0.2126, 0.7152, 0.0722)); float3 fcol = (l * 0.55 + 0.1) * float3(0.93, 0.96, 1.0);
        float beads = pow(saturate(rnoise(uv * float2(gDepth.z / max(gDepth.w, 1), 1) * 140) * 1.3 - 0.5), 3) * 0.6;
        c = lerp(c, lerp(b, fcol, 0.6) + beads * fcol * 0.4, fogM * 0.9);
    }
    if (frostM > 0.003) { float l = dot(c, float3(0.2126, 0.7152, 0.0722)); float3 ic = float3(0.72, 0.86, 1.0) * (0.25 + l * 0.8 + frostCrys * 0.35); c = lerp(c, ic, frostM * (0.55 + 0.35 * frostCrys)); }
    if (splatM > 0.003)   // a splat: tints what is behind it (Phazon glows)
    {
        float3 sc = gVisSplat.rgb; c = lerp(c, c * sc * 1.6 + sc * 0.06, splatM * 0.7);
        if (gVisSplat.w >= 1000) c += sc * splatM * (0.5 + 0.3 * sin(gVMisc.y * 5));
    }
    {   // colour fringes: red and blue a little apart - the visor's (sideways) and the lens's (toward the edges)
        float2 rad = i.ndc * float2(1, -1) * gLk1.y * 0.004 * gDepth.z;
        float2 of = float2(gVMisc.x, 0) + rad;
        if (dot(of, of) > 0.25) {
            int2 o = int2(round(of)); float2 ou = of / max(gDepth.zw, 1);
            c.r = postBase(px + o, uv + ou, expo).r; c.b = postBase(px - o, uv - ou, expo).b;
        }
    }
    float lzAt = 0, lz = loadZones(px, i.ndc, dz, lzAt);   // the zones: behind the air that lies in front of them
    {
        float3 dir = normalize(gCamF.xyz + gCamR.xyz * (i.ndc.x * gProj.x * gProj.y) + gCamU.xyz * (i.ndc.y * gProj.x)); float3 black = 0; bool first = false;
        [branch] if (lz < 0.999)   // a loading zone: where it is black one sees the air before it, nothing else
        {
            black = postTone(hdrSafe(zoneAir(dir, float2(px) + 0.5, lzAt).rgb), expo);
            first = gDk0.x < 0.5 || dkFirst(dir, lzAt) <= lzAt;   // (in a dark zone or behind its wall: that lies over it. Else it stands in front of the wall)
            if (first) { c = lerp(black, c, lz); sHide = 1 - lz; sHideAt = lzAt; }
        }
        if (gDk0.x > 0.5) sWallTop = postTone(hdrSafe(gSkyHorizon.rgb * 0.5 + gAmbient.rgb * 0.25), expo);
        float3 seen = darkZones(c, px, i.ndc, dz);
        if (sZoneAt > 0.01) seen = lerp(c, seen, sSeen);   // (seen from outside: far away the fog swallows its wall, too)
        c = seen; if (lz < 0.999 && !first) c = lerp(black, c, lz);
    }
    c = lookGrade(c);
    if (gFlare.z > 0.001)   // lens flare: a glow and a streak around the sun, rings along the line through the middle - only if nothing is in front of the sun
    {
        float2 sp = gFlare.xy, asp = float2(gDepth.z / max(gDepth.w, 1), 1);
        int2 spx = int2((sp * float2(0.5, -0.5) + 0.5) * gDepth.zw); float vis = 0;
        [unroll] for (int y = -2; y <= 2; y++) [unroll] for (int x = -2; x <= 2; x++)
        {
            int2 q = spx + int2(x, y) * 7;
            vis += (all(q >= 0) && all(q < int2(gDepth.zw))) ? (gSceneDepth.Load(int3(q, 0)) >= 0.99999 ? 1 : 0) : 1;   // (off screen: the CPU's look toward the sun, in gFlare.z, decides)
        }
        vis /= 25;
        float k = gFlare.z * vis;
        if (k > 0.001)
        {
            float2 dv = (i.ndc - sp) * asp;
            float3 add = exp(-length(dv) * 5) * 0.35 + exp(-abs(dv.y) * 70) * exp(-abs(dv.x) * 2.2) * 0.14;   // glow and a horizontal streak
            const float at[6] = { 0.45, -0.15, -0.4, -0.65, -0.95, -1.3 }, rad[6] = { 0.05, 0.13, 0.035, 0.22, 0.07, 0.32 };
            const float3 tint[6] = { float3(1, 0.8, 0.5), float3(0.5, 0.8, 1), float3(1, 0.6, 0.9), float3(0.6, 1, 0.7), float3(1, 0.9, 0.6), float3(0.5, 0.6, 1) };
            [unroll] for (int g = 0; g < 6; g++)
            {
                float d = length((i.ndc - sp * at[g]) * asp);
                float disc = smoothstep(rad[g], rad[g] * 0.7, d), rim = exp(-pow((d - rad[g]) * 60, 2));
                add += tint[g] * (disc * 0.035 + rim * 0.05);
            }
            c += add * gFlareCol.rgb * k;
        }
    }
    const float3 W = float3(0.2126, 0.7152, 0.0722);
    if (gVEdge.w > 0.001) {   // outlines where brightness jumps
        float e = abs(postLum(px + int2(1, 0), uv, expo) - postLum(px - int2(1, 0), uv, expo)) + abs(postLum(px + int2(0, 1), uv, expo) - postLum(px - int2(0, 1), uv, expo));
        c += gVEdge.rgb * saturate(e * 3) * gVEdge.w;
    }
    float l = dot(c, W);
    c = lerp(c, heatPalette(pow(saturate(l), 0.8)), gVMisc.z);
    l = dot(c, W); c = lerp(l.xxx, c, gVGrade.x);
    c = (c - 0.5) * gVGrade.y + 0.5; c *= gVGrade.z;
    l = dot(max(c, 0), W); c = lerp(c, l * gVTint.rgb * 1.4, gVTint.w);
    c *= 1 - gVLines.x * (0.5 + 0.5 * sin(uv.y * gVLines.y * 6.2832 + gVMisc.y * gVLines.z));
    c += (postHash(float2(px) + frac(gVMisc.y * 7.13) * 917) - 0.5) * gVLines.w;
    if (gVOut.x > 0.5) {   // the Scan Visor: an outline (and a faint fill) around everything scannable, in its marker's colour
        float4 m = gScanMask.Load(int3(px, 0)); float4 edge = 0; int r = (int)gVOut.y;
        [loop] for (int y = -r; y <= r; y += max(1, r / 2)) [loop] for (int x = -r; x <= r; x += max(1, r / 2)) { float4 n = gScanMask.Load(int3(px + int2(x, y), 0)); if (n.a > edge.a) edge = n; }
        float pulse = 0.75 + 0.25 * sin(gVMisc.y * 4 + gVOut.w);
        if (m.a < 0.5 && edge.a > 0.5) c = lerp(c, edge.rgb, 0.85 * pulse);   // just outside it: the outline
        else if (m.a > 0.5) c = lerp(c, m.rgb, gVOut.z * pulse);             // on it: a faint tint
    }
    {   // film grain (stronger in the dark parts, like film)
        float g = postHash(float2(px) * 1.37 + frac(gVMisc.y * 3.71) * 613) + postHash(float2(px) * 0.71 + frac(gVMisc.y * 5.3) * 271) - 1;
        c += g * gLk1.z * 0.07 * (1.1 - saturate(dot(c, W)));
    }
    if (gVisFx.w > 0.01)   // a shock: snow, flicker, bright lines
    {
        c += (postHash(float2(px) * 0.5 + frac(gVMisc.y * 13) * 311) - 0.5) * gVisFx.w * 0.6;
        c *= 1 + (postHash(float2(floor(gVMisc.y * 20), 1)) - 0.5) * gVisFx.w * 0.6;
        c += float3(0.3, 0.6, 1.0) * gVisFx.w * 0.25 * step(0.97, postHash(float2(floor(i.pos.y / 3), floor(gVMisc.y * 25))));
    }
    if (gVisFx2.z > 0.003)   // your face in the glass (a bright flash): mirrored, where the view behind is dark; and a glint along the glass
    {
        float2 fu = (float2(1 - uv.x, uv.y) - 0.5) * float2(gDepth.z / max(gDepth.w, 1), 1) * 0.9 + 0.5;
        float4 f = (all(fu > 0) && all(fu < 1)) ? gVisorFace.SampleLevel(gClamp, fu, 0) : 0;
        c += f.rgb * f.a * gVisFx2.z * 0.45 * (1 - saturate(dot(c, W)) * 0.7);
        float arc = exp(-pow((length(i.ndc * float2(1.2, 1)) - 0.85) * 9, 2)); c += float3(0.55, 0.7, 0.85) * arc * gVisFx2.z * 0.06;
    }
    float2 v = i.ndc; c *= 1 - gLk1.w * dot(v, v) * 0.5;               // the look's vignette
    c *= 1 - gVGrade.w * dot(v, v) * 0.5;                               // ... and the visor's own
    c = lerp(c, float3(1, 1, 1), saturate(gVMisc.w) * 0.6);             // switching visors: a flash
    if (gBoot.w > 0.5) c = bootFx(c, int2(i.pos.xy), i.ndc, dz);        // the boot-up
    c = max(c, 0) * lerp(smoothstep(0, 0.12, lz), 1, smoothstep(0.012, 0.05, dot(max(c, 0), W)));   // a loading zone near him: really black, whatever the look does (far off the air before it shows)
    return float4(pow(max(deathFx(c, px, tvBoost), 0), 1 / 2.2), 1);
}

// ---------------------------------------------------------------- the 3D viewer: a model alone, with simple light
cbuffer Preview : register(b2)
{
    row_major float4x4 gPrevVP;     // camera at the origin
    float4 gPrevLight;              // xyz: towards the light
    float4 gPrevX;                  // a HUD plane's extrusion slice: x the alpha it needs, y how lit, z 1 = the plane adds light (glow), w 1 = this is a slice (not the front)
};
struct PrevOut { float4 pos : SV_Position; float3 uvl : TEXCOORD0; float3 n : NORMAL; float ao : TEXCOORD1; float glow : TEXCOORD2; };
PrevOut VS_Preview(VSIn i)
{
    PrevOut o;
    float kind = floor(i.layer / 16384);
    o.uvl = float3(i.uv, i.layer - kind * 16384);
    o.pos = mul(float4(meshToRel(i.pos), 1), gPrevVP);
    float3 nl = unpackNormal(i.normal);
    o.n = normalize(gAxisX.xyz * nl.x + gAxisY.xyz * nl.y + gAxisZ.xyz * nl.z);
    o.ao = (i.lit & 255) / 255.0;
    o.glow = (i.lit >> 20) & 1;
    return o;
}
float4 PS_Preview(PrevOut i, bool front : SV_IsFrontFace) : SV_Target
{
    float4 t = albedoAt(i.uvl);
    clip(t.a - 0.5);
    float3 n = normalize(front ? i.n : -i.n);
    float d = saturate(dot(n, normalize(gPrevLight.xyz)));
    float3 c = t.rgb * (0.45 + 0.3 * (0.5 + 0.5 * n.y) + 0.9 * d) * lerp(0.6, 1, i.ao);
    if (i.glow > 0.5) c = t.rgb * 1.3;
    if (gPrevLight.w > 0.5)                                             // (the HUD's 3D parts) emission maps glow here too
    {
        float3 em = 0;
        if (i.uvl.z > 16000) { if (gMM1.z > 0) em = gMeshEmit.Sample(gSamp, i.uvl.xy).rgb * gMM1.z; }
        else { TexMat m = gMats[(uint)round(i.uvl.z)]; em = gEmitTex.Sample(gSamp, i.uvl).rgb * m.b.z; }
        c += em * 2.5;
    }
    return float4(pow(saturate(c), 1 / 2.2), 1);
}

// ---------------------------------------------------------------- door forcefields and the test beam (added on top, glowing)
// ChunkCB here: gOffset.xyz corner (relative to the camera), w 0 field / 1 beam; gAxisX.xyz across (w: hit u), gAxisY.xyz up (w: hit v);
// gAxisZ.rgb colour (linear), w how much of the field is there (1 full, 0 gone)
struct FieldOut { float4 pos : SV_Position; float2 uv : TEXCOORD0; float3 rel : TEXCOORD1; };
FieldOut VS_Field(uint id : SV_VertexID)
{
    static const float2 c[6] = { float2(0, 0), float2(1, 0), float2(1, 1), float2(0, 0), float2(1, 1), float2(0, 1) };
    FieldOut o; o.uv = c[id];
    o.rel = gOffset.xyz + gAxisX.xyz * o.uv.x + gAxisY.xyz * o.uv.y;
    o.pos = mul(float4(o.rel, 1), gViewProj);
    return o;
}
float hexEdge(float2 p)   // 0 in the middle of a hexagon, 1 on its edge
{
    const float2 s = float2(1, 1.7320508);
    float2 a = fmod(p, s) - s * 0.5, b = fmod(p - s * 0.5, s) - s * 0.5;
    a = abs(a); b = abs(b);
    float2 g = dot(a, a) < dot(b, b) ? a : b;
    return saturate(max(dot(g, normalize(s)), g.x) * 2);
}
float4 PS_Field(FieldOut i) : SV_Target
{
    float t = gVolume.z;
    if (gOffset.w > 0.5)   // the beam: a bright core with a soft glow around it
    {
        float a = 1 - abs(i.uv.y * 2 - 1);
        float core = pow(a, 6) * 3 + pow(a, 1.5) * 0.6;
        return float4(gAxisZ.rgb * core * smoothstep(0, 0.25, i.uv.x), 0);
    }
    float w = length(gAxisX.xyz), h = length(gAxisY.xyz);
    float2 p = float2(i.uv.x * w, i.uv.y * h);                         // blocks across the opening
    float hex = hexEdge(p * 3.2 + float2(0, t * 0.15));
    float scan = 0.5 + 0.5 * sin(p.y * 9 - t * 4);
    float pulse = 0.85 + 0.15 * sin(t * 2.3);
    float2 e = min(i.uv, 1 - i.uv) * float2(w, h);
    float rim = 1 - smoothstep(0, 0.12, min(e.x, e.y));                // brighter at the frame
    float n = gNoise.SampleLevel(gLinear, float3(p * 0.6, t * 0.05), 0).x;
    // dissolving: a hole grows from where the shot hit, with a bright burning edge
    float2 hit = float2(gAxisX.w * w, gAxisY.w * h);
    float reach = (1 - gAxisZ.w) * (max(w, h) * 1.4 + 0.5);
    float d = length(p - hit) + (n - 0.5) * 0.6;
    float keep = smoothstep(reach - 0.05, reach + 0.05, d);
    float burn = gAxisZ.w < 0.999 ? (1 - smoothstep(0, 0.18, abs(d - reach))) * keep : 0;
    float glow = (0.10 + 0.55 * pow(hex, 6) + 0.12 * scan + 0.5 * rim) * pulse * keep;
    float fade = gAxisZ.w < 0.999 && gAxisZ.w > 0 && reach < 0.06 ? gAxisZ.w : 1;   // coming back: fades in
    return float4(gAxisZ.rgb * (glow * 1.6 * fade + burn * 4), 0);
}

// ---------------------------------------------------------------- particles: quads facing you (sparks: stretched along their flight)
struct PIn { float3 pos : POSITION; float2 corner : TEXCOORD0; float4 col : COLOR; float4 info : TEXCOORD1; float3 vel : TEXCOORD2; };   // info: size, turn, shape, streak
struct POut { float4 pos : SV_Position; float2 uv : TEXCOORD0; float4 col : COLOR; float3 rel : TEXCOORD1; float shape : TEXCOORD2; float seed : TEXCOORD3; float soft : TEXCOORD4; };
POut VS_Particle(PIn i)
{
    POut o;
    float size = i.info.x;
    float3 view = normalize(i.pos), p;
    int fl = (int)(i.info.w + 0.5);
    bool streak = (fl & 1) != 0;   // info.w: 1 = streak, +2 = soft (smoke) instead of glowing, +4 = a ribbon's corner (already where it goes)
    if ((fl & 4) != 0) p = i.pos;
    else if (streak)
    {
        float3 v = i.vel - dot(i.vel, view) * view; float sp = length(v);
        float3 ax = sp > 1e-4 ? v / sp : gCamU.xyz;
        float3 side = normalize(cross(view, ax));
        float len = size + sp * 0.045;
        p = i.pos + ax * (i.corner.y * len * 0.5) + side * (i.corner.x * size * 0.25);
    }
    else
    {
        float c = cos(i.info.y), s = sin(i.info.y);
        float2 k = float2(c * i.corner.x - s * i.corner.y, s * i.corner.x + c * i.corner.y);
        if (abs(i.info.z - 8) < 0.5) k = i.corner;   // (a wisp stands upright)
        p = i.pos + (gCamR.xyz * k.x + gCamU.xyz * k.y) * size * 0.5;
    }
    o.pos = mul(float4(p, 1), gViewProj); o.uv = i.corner; o.col = i.col; o.rel = p; o.shape = i.info.z; o.seed = i.info.y; o.soft = (fl & 2) != 0 ? 1 : 0;
    return o;
}
float4 PS_Particle(POut i) : SV_Target
{
    float2 q = i.uv; float r = length(q), a;
    int shape = (int)(i.shape + 0.5);
    if (shape == 1) a = exp(-q.x * q.x * 6) * saturate(1 - q.y * q.y);                                  // spark
    else if (shape == 2)                                                                                // smoke puff
    {
        float n = gNoise.SampleLevel(gLinear, float3(q * 0.35 + i.seed * 0.11, i.seed * 0.05), 0).x;
        a = saturate(1 - r) * saturate(1 - r) * (0.45 + 0.9 * n);
    }
    else if (shape == 3) a = max(abs(q.x), abs(q.y)) < 0.75 ? 1 : 0;                                   // pixel
    else if (shape == 4) a = exp(-pow((r - 0.7) * 7, 2));                                                // ring
    else if (shape == 20) a = exp(-q.x * q.x * 3.2) * 0.75 + exp(-q.x * q.x * 28) * 0.6;                    // ribbon: soft edges, a bright line down its middle
    else if (shape == 21) a = (q.x * q.x * 0.75 + exp(-pow((q.x - 0.93) * 16, 2)) * 0.6) * (1 - smoothstep(0.96, 1, q.x)) * pow(saturate(1 - q.y), 1.4);   // a sword's swing: x from the guard to the tip, y how long ago
    else if (shape == 6) { float2 g = q - float2(-0.32, 0.32); a = exp(-pow((r - 0.78) * 9, 2)) * 0.8 + exp(-dot(g, g) * 40) * 0.9 + 0.08 * saturate(1 - r); }   // bubble: a thin rim, a glint
    else if (shape == 7)                                                                                // mist: softer and wider than smoke
    {
        float n = gNoise.SampleLevel(gLinear, float3(q * 0.25 + i.seed * 0.11, i.seed * 0.05 + gVolume.z * 0.02), 0).x;
        a = pow(saturate(1 - r), 1.5) * (0.5 + 0.7 * n);
    }
    else if (shape == 8)                                                                                // wisp: a flame narrowing upward, licking side to side
    {
        float up = saturate((1 - q.y) * 0.5), w = 0.55 * (1 - up * 0.75);
        float x = q.x + sin(q.y * 3 + gVolume.z * 4 + i.seed * 9) * 0.18 * up;
        a = exp(-x * x / max(w * w, 1e-3)) * saturate(1 - abs(q.y)) * (0.75 + 0.25 * sin(gVolume.z * 9 + i.seed * 20));
    }
    else if (shape == 9) a = exp(-r * r * 6) * saturate(1 - r);                                          // mote: a tiny speck
    else if (shape == 5) a = exp(-r * r * 9) + exp(-abs(q.x) * 14) * saturate(1 - abs(q.y)) + exp(-abs(q.y) * 14) * saturate(1 - abs(q.x));   // flare
    else if (shape == 22) a = max(abs(q.x), abs(q.y)) < 0.7 ? 1 : 0;                                    // a spark of a fallen enemy's light: a small square, glowing in its own colour
    else a = exp(-r * r * 4.5) * saturate(1 - r);                                                        // soft dot
    // soft where it meets the world
    float zb = gSceneDepth.Load(int3(i.pos.xy, 0));
    float scene = linDepth(zb), here = dot(i.rel, gCamF.xyz);
    a *= saturate((scene - here) * 3);
    float4 air = particleAir(i.rel, i.pos.xy);
    if (i.soft < 0.5) return float4(i.col.rgb * a * air.a, 0);                                          // glowing: added on top (the fog dims it)
    if (shape == 22) return float4(i.col.rgb * air.a + air.rgb, saturate(a * i.col.a));                  // (laid over what is behind, so it stays gold against a bright sky)
    if (shape == 9)   // a mote: only seen where light falls on it (a sunbeam through a window, a lamp)
    {
        float sun = 0;
        if (gSunDir.w > 0.5) { float4 sp = mul(float4(i.rel, 1), gCascVP[1]); float2 su = float2(sp.x, -sp.y) * 0.5 + 0.5; if (all(su > 0) && all(su < 1) && sp.z < 1) sun = gShadow.SampleCmpLevelZero(gShadowSamp, float3(su, 1), sp.z - 0.002); }
        float3 L = gSunColor.rgb * sun * saturate(gSunDir.y * 4) * 1.6 + dynLights(i.rel, -normalize(i.rel)) * 0.8;
        float vis = saturate(dot(L, float3(0.3, 0.5, 0.2)) * 2 - 0.15);
        return float4(i.col.rgb * (L + gAmbient.rgb * 0.2) * air.a + air.rgb, saturate(a * i.col.a * vis));
    }
    float3 lit = i.col.rgb * (gAmbient.rgb * 1.3 + gSunColor.rgb * 0.35 + dynLights(i.rel, -normalize(i.rel)) * 0.5);   // soft (smoke): lit by the sky, the sun and lights
    if (shape == 7)   // mist: a rainbow where the sun is behind you (about 42 degrees around the point straight opposite the sun; red outside)
    {
        float ang = acos(clamp(dot(normalize(i.rel), -gSunDir.xyz), -1, 1)), t = saturate((ang - 0.70) / 0.066);
        float band = exp(-pow((ang - 0.733) / 0.03, 2)) * saturate(gSunDir.y * 5) * (1 - gWeather.z * 0.8);
        float3 spec = float3(saturate(t * 2 - 0.6), saturate(1 - abs(t - 0.5) * 2.5), saturate(1 - t * 2.2));
        lit += spec * band * gSunColor.rgb * 1.2;
    }
    return float4(lit * air.a + air.rgb, saturate(a * i.col.a));
}

// ---------------------------------------------------------------- the HUD (Player editor): bent planes in camera space, their picture premultiplied
// gPrevVP: camera space -> screen; gPrevLight.x: how much of it shows (opacity)
Texture2D gHudTex : register(t0);
struct HudOut { float4 pos : SV_Position; float2 uv : TEXCOORD0; };
HudOut VS_Hud(float3 p : POSITION, float2 uv : TEXCOORD0)
{
    HudOut o; o.pos = mul(float4(p, 1), gPrevVP); o.uv = uv; return o;
}
// gPrevLight.y: the glow around what is drawn (the plane's smaller copies, blurred, added on top: a bloom)
float4 PS_Hud(HudOut i) : SV_Target
{
    float4 c = gHudTex.Sample(gClamp, i.uv);
    if (gPrevX.w > 0.5)   // a slice of the extrusion (behind the front): the picture's colour, solid where it is solid enough, darker toward the back
    {
        if (c.a < gPrevX.x) discard;
        if (gPrevX.z > 0.5) return float4(c.rgb * gPrevX.y * 0.06, 0) * gPrevLight.x;   // a glowing plane: each slice a little light (a lit volume, not a pile of copies)
        return float4(c.rgb / max(c.a, 1e-3) * gPrevX.y, 1) * gPrevLight.x;
    }
    float bloom = gPrevLight.y;
    if (bloom > 0)
    {
        float tw, th, nl; gHudTex.GetDimensions(0, tw, th, nl); float m = log2(max(tw, 1) / 1024);   // (the same glow size whatever the plane's resolution)
        float3 g = gHudTex.SampleLevel(gClamp, i.uv, 2.5 + m).rgb * 0.45 + gHudTex.SampleLevel(gClamp, i.uv, 4 + m).rgb * 0.45 + gHudTex.SampleLevel(gClamp, i.uv, 5.5 + m).rgb * 0.5;
        c.rgb += g * bloom * 1.6;                                                         // light only: the see-through parts stay see-through
    }
    c.rgb *= 1 + gPrevLight.z;                                                            // a flash (morphing)
    return c * gPrevLight.x;
}
// a picture copied over the whole target (the camera preview's background)
struct BlitOut { float4 pos : SV_Position; float2 uv : TEXCOORD0; };
BlitOut VS_Blit(uint id : SV_VertexID)
{
    BlitOut o; float2 t = float2((id << 1) & 2, id & 2); o.uv = t; o.pos = float4(t * float2(2, -2) + float2(-1, 1), 0, 1); return o;
}
float4 PS_Blit(BlitOut i) : SV_Target { return float4(gHudTex.Sample(gClamp, i.uv).rgb, 1); }

// ---------------------------------------------------------------- a door's forcefield on the door's own parts (a shell just outside them)
// ChunkCB: gOffset.xyz where it was hit (relative to the camera), w how big the door is; gAxisZ.rgb colour, w how much of the field is there
struct FMOut { float4 pos : SV_Position; float3 rel : TEXCOORD0; float3 n : NORMAL; };
FMOut VS_FieldMesh(float3 p : POSITION, float3 n : NORMAL)
{
    FMOut o; o.rel = p; o.n = n; o.pos = mul(float4(p, 1), gViewProj); return o;
}
float4 PS_FieldMesh(FMOut i) : SV_Target
{
    float t = gVolume.z; float3 n = normalize(i.n); float3 w = i.rel + gCamPos.xyz; float3 a = abs(n);
    float2 uv = a.x > a.y && a.x > a.z ? w.zy : (a.y > a.z ? w.xz : w.xy);           // the hexagons lie on the face
    float hex = hexEdge(uv * 3.2 + float2(0, t * 0.15));
    float scan = 0.5 + 0.5 * sin(w.y * 9 - t * 4);
    float pulse = 0.85 + 0.15 * sin(t * 2.3);
    float rim = pow(1 - abs(dot(n, normalize(-i.rel))), 3);                             // brighter where you see it edge-on
    float nz = gNoise.SampleLevel(gLinear, float3(uv * 0.6, t * 0.05), 0).x;
    float reach = (1 - gAxisZ.w) * (gOffset.w * 1.4 + 0.5);
    float d = length(i.rel - gOffset.xyz) + (nz - 0.5) * 0.6;
    float keep = smoothstep(reach - 0.05, reach + 0.05, d);
    float burn = gAxisZ.w < 0.999 ? (1 - smoothstep(0, 0.18, abs(d - reach))) * keep : 0;
    float glow = (0.08 + 0.5 * pow(hex, 6) + 0.1 * scan + 0.6 * rim) * pulse * keep;
    float fade = gAxisZ.w < 0.999 && gAxisZ.w > 0 && reach < 0.06 ? gAxisZ.w : 1;
    return float4(gAxisZ.rgb * (glow * 1.6 * fade + burn * 4), 0);
}

// ---------------------------------------------------------------- impact spheres: a glowing shell of moving plasma (VS_FieldMesh places it)
// ChunkCB: gOffset.xyz its middle (relative to the camera), w how far it has grown (0..1); gAxisX.x radius now, y a seed;
// gAxisZ.rgb colour, w how much is left (fades)
float4 PS_ImpactSphere(FMOut i) : SV_Target
{
    float3 n = normalize(i.n), v = normalize(-i.rel);
    float facing = abs(dot(n, v)), t = gVolume.z, grown = gOffset.w;
    float3 d = normalize(i.rel - gOffset.xyz);                                            // where on the ball (moves with it, not with the world)
    float seed = gAxisX.y;
    // two layers of noise flowing over the ball in different directions: a moving, boiling texture
    float a = gNoise.SampleLevel(gLinear, d * 0.9 + float3(seed, t * 0.55, seed * 0.7), 0).x;
    float b = gNoise.SampleLevel(gLinear, d * 2.3 + float3(-t * 0.8, seed * 0.3, t * 0.35), 0).y;
    float plasma = saturate(a * 1.3 - 0.25) * (0.55 + 0.9 * b);
    float veins = pow(saturate(1 - abs(a - 0.5) * 6), 3);                                // bright thin lines where the noise crosses the middle
    float rim = pow(1 - facing, 2.2);                                                     // bright where you see it edge-on: a bubble
    float core = pow(facing, 2.5) * (1 - grown) * (1 - grown) * 0.5;                      // at first a hot middle
    float glow = rim * 1.3 + 0.03 + plasma * plasma * (0.35 + rim * 0.8) + veins * 0.7 + core;
    float3 col = gAxisZ.rgb * glow + float3(1, 0.95, 0.85) * (core * 0.25 + veins * rim * 0.25);   // a little white where it is hottest
    return float4(col * gAxisZ.w * 0.55, 0);                                              // (each side of the shell adds its light)
}

// ---------------------------------------------------------------- beam shots: a glowing ball of energy (VS_FieldMesh places it)
// ChunkCB: gOffset.xyz its middle (relative to the camera), w its radius; gAxisX.xyz the way it flies, w 1 = charged;
// gAxisY.x a seed, y 1 = the soft halo around it, z its age (s); gAxisZ.rgb colour
float4 PS_BeamOrb(FMOut i) : SV_Target
{
    float3 n = normalize(i.n), v = normalize(-i.rel);
    float facing = saturate(abs(dot(n, v))), t = gVolume.z + gAxisY.x * 7.1, charged = gAxisX.w;
    float3 col = gAxisZ.rgb;
    if (gAxisY.y > 0.5) {                                                                 // the halo: soft light around the ball, strongest in the middle
        float h = pow(facing, 4);
        return float4(col * h * (0.12 + 0.12 * charged), 0);
    }
    float3 d = normalize(i.rel - gOffset.xyz), f = gAxisX.xyz;
    // energy streaming backwards over the ball (along the way it flies) and swirling around it
    float along = dot(d, f);
    float swirl = gNoise.SampleLevel(gLinear, d * (1.6 + charged) + f * (t * 2.2) + float3(0, t * 0.7, 0), 0).x;
    float fine = gNoise.SampleLevel(gLinear, d * 4.0 - f * (t * 3.5) + float3(t * 0.9, 0, gAxisY.x), 0).y;
    float bands = 0.5 + 0.5 * sin((along * 9 - t * 14) + swirl * 6);                      // rings flowing back
    float crackle = pow(saturate(1 - abs(fine - 0.5) * (5 - charged * 2)), 4) * (0.6 + charged * 1.6);   // lightning-like lines (more when charged)
    float core = pow(facing, 3);                                                          // white-hot in the middle
    float rim = pow(1 - facing, 2);                                                       // the colour at the edges
    float energy = 0.6 + 0.8 * swirl * bands;
    // a solid ball of light: saturated colour, a white-hot middle, energy and crackle moving over it (it covers what is behind)
    float3 c = col * (0.55 + energy * 0.55 + crackle * 0.9 + rim * 0.5) * 1.3 + float3(1, 1, 1) * core * (0.7 + charged * 0.5);
    float flicker = 0.92 + 0.08 * sin(t * 40 + gAxisY.x * 13);
    float cover = saturate(0.45 + 0.55 * facing);                                         // the very edge lets a little through: soft, not a hard disc
    return float4(c * flicker * cover, cover);                                            // premultiplied
}

// ---------------------------------------------------------------- the map: a hologram of what has been seen
cbuffer MapCB : register(b5)
{
    row_major float4x4 gMapVP;
    float4 gMapEye;       // xyz where the map camera is (world), w the clock now (s, the same clock as `born`)
    float4 gMapCenter;    // xyz the player (world), w when the map was opened (the build-up sweep starts there)
    float4 gMapMode;      // x 0 solid, 1 see-through edges (added on top); z 1 = the HUD minimap (see-through, fades out at w blocks)
    float4 gMapPulse;     // a room being found by its map camera: xyz where the pulse starts, w when (the map clock)
    float4 gMapPulse2;    // x until when it shows, y how fast it travels (blocks a second)
};
struct MapIn { float3 p : POSITION; float3 n : NORMAL; float2 uv : TEXCOORD0; float2 size : TEXCOORD1; float born : TEXCOORD2; float4 col : COLOR; };
struct MapOut { float4 pos : SV_Position; float3 w : TEXCOORD0; float3 n : NORMAL; float2 uv : TEXCOORD1; float2 size : TEXCOORD2; float born : TEXCOORD3; float4 col : COLOR; };
MapOut VS_Map(MapIn i)
{
    float3 p = i.p;
    if (i.col.a > 2.9) { float3 toEye = gMapEye.xyz - p; p += normalize(toEye) * (0.05 + length(toEye) * 0.002); }   // a line: a touch nearer than the surfaces it lies on (else they hide half of it)
    MapOut o; o.pos = mul(float4(p, 1), gMapVP); o.w = i.p; o.n = i.n; o.uv = i.uv; o.size = i.size; o.born = i.born; o.col = i.col; return o;
}
// col.a: 0 a surface you have seen yourself, 0.25 one only downloaded at a Map Station (rgb its tint), 1 a door (rgb its colour), 2 you, 3 / 3.25 a line
// where the surface bends (yours / downloaded). Surfaces with a size (the Rooms window's panels) get their outline and grid; the map's don't
float4 PS_Map(MapOut i, bool front : SV_IsFrontFace) : SV_Target
{
    float t = gMapEye.w; bool mini = gMapMode.z > 0.5;
    float3 n = normalize(front ? i.n : -i.n), v = normalize(gMapEye.xyz - i.w);
    float facing = saturate(abs(dot(n, v)));
    float2 e2 = min(i.uv, i.size - i.uv); float edge = min(e2.x, e2.y);                 // blocks to the panel's border
    float px = max(fwidth(edge), 1e-4);
    bool panel = i.size.x > 0.01;                                                         // (the Rooms window's panels, doors: outlined; the map's surfaces: not - its lines are its own)
    float outline = panel ? 1 - smoothstep(px * 0.7, px * 2.4, edge) : 0;                // a crisp line around every panel
    float2 gd = abs(frac(i.uv + 0.5) - 0.5) / max(fwidth(i.uv), 1e-4);
    float grid = panel ? (1 - saturate(min(gd.x, gd.y) - 0.25)) * saturate(1.5 - max(fwidth(i.uv.x), fwidth(i.uv.y)) * 3) : 0;   // one line per block (fades out far away)
    float3 d = i.w - gMapCenter.xyz;
    float sweep = (t - gMapCenter.w) * 60 - length(d) * 0.8;                              // the map builds up outward from you when it opens
    float appear = saturate(sweep / 6) * saturate((t - i.born) / 0.7);                    // ... and newly seen parts fade in
    float front_ = saturate(1 - abs(sweep - 3) / 3);                                      // the bright front of that sweep
    float fade = 1;
    if (mini) { fade = (1 - smoothstep(gMapMode.w * 0.7, gMapMode.w, length(d.xz))) * (1 - smoothstep(5, 11, abs(d.y - 1))); front_ = 0; }   // a round window around you, your level
    float kind = i.col.a; float3 base = i.col.rgb;
    if (kind > 1.5) {                                                                     // you: solid, bright, pulsing
        float pulse = 0.85 + 0.15 * sin(t * 6);
        return float4(base * (0.55 + 0.7 * facing) * pulse, 1);
    }
    float3 c;
    if (kind > 2.9) {                                                                     // a line where the surface bends (a floor meeting a wall, a ledge, a cliff's edge)
        bool dl = kind > 3.1;
        c = base * (dl ? 0.6 : 1.5) * appear + float3(0.7, 1, 1) * front_ * 0.5;
        if (gMapMode.x > 0.5) c *= 0.22;                                                  // (through the walls: faint)
        if (mini) { c *= fade * 1.25; return float4(c, saturate(max(c.r, max(c.g, c.b)) * 1.4)); }
        return float4(c, 1);
    }
    if (kind > 0.5) {                                                                     // a door: filled with its colour, the size of the door
        float scan = 0.8 + 0.2 * sin(i.w.y * 7 - t * 3);
        c = base * (0.75 * scan + 1.6 * outline) * appear;
        if (gMapMode.x > 0.5) c *= 0.3;
    } else if (gMapMode.x > 0.5) c = base * outline * 0.16 * appear;                      // through the walls: only the edges, faint
    else {
        bool down = kind > 0.1;                                                           // downloaded, not visited: see-through, no fill, slowly breathing
        float shade = panel ? (n.y > 0.5 ? 1.0 : (n.y < -0.5 ? 0.42 : 0.68))              // floors brightest, ceilings dimmest
                            : 0.3 + 0.7 * pow(saturate(dot(n, normalize(float3(0.35, 1, 0.25)))), 1.2);   // the map: a soft light from above - hills, slopes and caves read by their shading
        float rim = pow(1 - facing, 2);
        float lines = 0.93 + 0.07 * sin(i.w.y * 6.2832 - t * 2.5);                        // slow scan lines
        float fillY = panel ? 0.15 : 0.42, fillD = panel ? 0.05 : 0.12;                   // (the map's surfaces: filled more - they carry the shape now, not lines on every panel)
        c = down ? base * shade * (fillD + 0.15 * rim + 0.1 * grid + 0.75 * outline) * (0.8 + 0.2 * sin(t * 1.7)) * appear
                 : base * shade * (fillY + 0.3 * rim + 0.12 * grid + 1.0 * outline) * lines * appear;
        c += base * front_ * (down ? 0.3 : 0.6) + float3(0.7, 1, 1) * front_ * outline * 0.4;
        if (t >= gMapPulse.w && t < gMapPulse2.x) {                                       // a room being found: its camera's pulse - a bright ring travelling out over its walls and floors
            float pd = length(i.w - gMapPulse.xyz), pf = (t - gMapPulse.w) * gMapPulse2.y;
            float ring = saturate(1 - abs(pd - pf) / 1.8) * saturate((gMapPulse2.x - t) / 0.5);
            c += (base * 0.8 + float3(0.5, 0.9, 1)) * ring * (0.45 + 0.9 * (panel ? outline : 0.5));
        }
    }
    if (mini) { c *= fade * 1.25; return float4(c, saturate(max(c.r, max(c.g, c.b)) * 1.4)); }   // the HUD: premultiplied, see-through where it is dark
    return float4(c, 1);
}

// ---------------------------------------------------------------- a flat colour (the Scan Visor's outline mask)
cbuffer FlatCB : register(b7) { float4 gFlat; };
float4 PS_Flat(VSOut i) : SV_Target { return gFlat; }

// ---------------------------------------------------------------- the screens' compositor (Screens editor): one pass per node (blur and glare take a few)
cbuffer CompCB : register(b8)
{
    float4 gCP0;    // the node's values 0..3
    float4 gCP1;    // x, y values 4..5, z mode, w which operation
    float4 gCC0, gCC1, gCC2;   // its colours
    float4 gCSize;  // w, h, 1 / w, 1 / h
    float4 gCMisc;  // x time (s), y pixels per 1080, zw a blur's step (pixels)
    float4 gCRect;  // a picture's place on the screen (u0, v0, u1, v1)
    float4 gCExtra; // x seconds into the screen (timed nodes), yz the whole picture pushed (shake: uv), w -
};
Texture2D gCompA : register(t12);
Texture2D gCompB : register(t13);
float4 compA(float2 uv) { return gCompA.SampleLevel(gClamp, uv, 0); }
float compLum(float3 c) { return dot(c, float3(0.2126, 0.7152, 0.0722)); }
float3 rgb2hsv(float3 c)
{
    float4 K = float4(0, -1.0 / 3, 2.0 / 3, -1); float4 p = lerp(float4(c.bg, K.wz), float4(c.gb, K.xy), step(c.b, c.g));
    float4 q = lerp(float4(p.xyw, c.r), float4(c.r, p.yzx), step(p.x, c.r)); float d = q.x - min(q.w, q.y);
    return float3(abs(q.z + (q.w - q.y) / (6 * d + 1e-10)), d / (q.x + 1e-10), q.x);
}
float3 hsv2rgb(float3 c) { float3 p = abs(frac(c.xxx + float3(1, 2.0 / 3, 1.0 / 3)) * 6 - 3); return c.z * lerp(1, saturate(p - 1), c.y); }
float compHash(float2 p) { return frac(sin(dot(p, float2(12.9898, 78.233))) * 43758.5453); }
float compNoise(float2 p)
{
    float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
    return lerp(lerp(compHash(i), compHash(i + float2(1, 0)), f.x), lerp(compHash(i + float2(0, 1)), compHash(i + float2(1, 1)), f.x), f.y);
}
float compFbm(float2 p) { float s = 0, a = 0.5; [unroll] for (int k = 0; k < 5; k++) { s += compNoise(p) * a; p = p * 2.07 + 17.3; a *= 0.5; } return s / 0.96875; }
// a timed node: how far along (0..1) between "starts at" and "takes"
float compAlong(float start, float takes) { return saturate((gCExtra.x - start) / max(takes, 0.01)); }
// ---------------------------------------------------------------- screen transitions: the old picture and the new one put together
cbuffer TransCB : register(b12)
{
    float4 gTr;      // x how far (0..1, eased), y which kind, z direction (0 left, 1 right, 2 top, 3 bottom), w 1: going out (the old one leaves toward the direction)
    float4 gTrCol;   // rgb its colour, w a clock (s)
    float4 gTrSize;  // x width / height, y 1 / width, z 1 / height, w how far without easing
};
Texture2D gTrFrom : register(t44);
Texture2D gTrTo : register(t45);
float3 trA(float2 q) { return gTrFrom.SampleLevel(gClamp, q, 0).rgb; }
float3 trB(float2 q) { return gTrTo.SampleLevel(gClamp, q, 0).rgb; }
bool trIn(float2 q) { return all(q >= 0) && all(q <= 1); }
float trHash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
float4 PS_Trans(BlitOut i) : SV_Target
{
    float2 uv = i.uv; float p = gTr.x, pl = gTrSize.w; int k = (int)round(gTr.y), d = (int)round(gTr.z); bool outw = gTr.w > 0.5;
    float2 dv = d == 0 ? float2(-1, 0) : d == 1 ? float2(1, 0) : d == 2 ? float2(0, -1) : float2(0, 1);   // where the new one comes from (going out: where the old one goes)
    float3 col = gTrCol.rgb, c = trB(uv);
    float aspect = gTrSize.x;
    switch (k)
    {
    case 1: c = p < 0.5 ? lerp(trA(uv), col, saturate(p * 2)) : lerp(col, trB(uv), saturate(p * 2 - 1)); break;
    case 2: c = lerp(trA(uv), trB(uv), saturate(p)); break;
    case 3:   // slide: the new one over the old (going out: the old one away, the new one under it)
        if (!outw) { float2 q = uv - dv * (1 - p); c = trIn(q) ? trB(q) : trA(uv) * (1 - 0.35 * p); }
        else { float2 q = uv - dv * p; c = trIn(q) ? trA(q) : trB(uv) * (0.65 + 0.35 * p); }
        break;
    case 4: { float2 qb = uv - dv * (1 - p), qa = uv + dv * p; c = trIn(qb) ? trB(qb) : trA(qa); break; }   // push: both move
    case 5: { float2 qa = 0.5 + (uv - 0.5) / (1 + p * 1.5), qb = 0.5 + (uv - 0.5) * (1 + (1 - p) * 0.25); c = lerp(trA(qa), trB(qb), smoothstep(0.15, 0.85, pl)); break; }   // zoom in
    case 6: { float2 qa = 0.5 + (uv - 0.5) * (1 + p * 2.5), qb = 0.5 + (uv - 0.5) / (1 + (1 - p) * 0.5); float a = trIn(qa) ? 1 - smoothstep(0.3, 1, pl) : 0; c = lerp(trB(qb), trA(qa), a); break; }   // zoom out
    case 7: case 9:   // wipe (a straight line, or slanted): the new one behind a glowing edge
    {
        float s = k == 9 ? (uv.x * aspect + uv.y) / (aspect + 1) : dv.x != 0 ? (dv.x > 0 ? 1 - uv.x : uv.x) : (dv.y > 0 ? 1 - uv.y : uv.y);
        if (outw) s = 1 - s;
        float e = p * 1.1 - 0.05; c = s < e ? trB(uv) : trA(uv);
        c += col * exp(-abs(s - e) * 90) * 1.2 * (1 - pl);
        break;
    }
    case 8:   // iris: a circle opens on the new one (going out: closes on the old)
    {
        float r = length((uv - 0.5) * float2(aspect, 1)), R = (outw ? 1 - p : p) * length(float2(aspect, 1)) * 0.52;
        bool inside = r < R; c = outw ? (inside ? trA(uv) : trB(uv)) : (inside ? trB(uv) : trA(uv));
        c += col * exp(-abs(r - R) * 60) * (1 - abs(pl * 2 - 1));
        break;
    }
    case 10:   // visor scan: a bright line sweeps down; above it the new picture (with scanlines that fade), below it the old
    {
        float y0 = p * 1.15 - 0.075;
        if (uv.y < y0) { c = trB(uv) * (1 - 0.25 * (1 - pl) * step(0.5, frac(uv.y / max(gTrSize.z, 1e-5) * 0.25))); }
        else c = trA(uv);
        c += col * (exp(-abs(uv.y - y0) * 120) * 1.5 + exp(-abs(uv.y - y0) * 18) * 0.25) * (1 - pl * 0.5);
        break;
    }
    case 11:   // static: blocks of the new picture appear among torn rows of noise
    {
        float t = floor(gTrCol.w * 30), w = sin(3.14159 * pl);
        float row = floor(uv.y * 90); float tear = (trHash(float2(row, t)) - 0.5) * 0.08 * w * step(0.6, trHash(float2(row + 7, t)));
        float2 q = float2(uv.x + tear, uv.y);
        float n = trHash(floor(q * float2(48, 90)) + t * 0.37);
        c = n < pl ? trB(q) : trA(q);
        float g = trHash(uv * 731 + t); c = lerp(c, g.xxx, 0.55 * w);
        break;
    }
    case 12:   // pixelate: the old one breaks into big pixels, the new one comes out of them
    {
        float px = lerp(1, 64, sin(3.14159 * saturate(pl))), sx = px * gTrSize.y, sy = px * gTrSize.z;
        float2 q = (floor(uv / float2(sx, sy)) + 0.5) * float2(sx, sy);
        c = pl < 0.5 ? trA(q) : trB(q);
        break;
    }
    case 13:   // blur: the old one blurs into the new one, which sharpens
    {
        float r = sin(3.14159 * saturate(pl)) * 14; float3 s = 0;
        [unroll] for (int j = 0; j < 12; j++) { float a = j * 2.39996, dk = sqrt((j + 0.5) / 12); float2 o = float2(cos(a), sin(a)) * dk * r * gTrSize.yz; s += lerp(trA(uv + o), trB(uv + o), smoothstep(0.3, 0.7, pl)); }
        c = s / 12;
        break;
    }
    case 14: { float w = 1 - abs(pl * 2 - 1); c = (pl < 0.5 ? trA(uv) : trB(uv)) + col * pow(w, 1.5) * 2.2; break; }   // flash
    case 15:   // dissolve: the old picture burns away from the middle, raggedly, a glowing edge before the new one
    {
        float2 d = (uv - 0.5) * float2(aspect, 1);
        float f = compFbm(d * 3.2 + 1.7) * 0.6 + compNoise(d * 16 + 4.1) * 0.15 + (1 - length(d) * 1.1) * 0.35;
        float e = 0.98 - pl * 0.95;   // (the line falls from above the brightest to below the darkest, evenly)
        float gone = smoothstep(e, e + 0.015, f), edge = exp(-abs(f - e) * 55) * (1 - gone * 0.6);
        c = lerp(trA(uv), trB(uv), gone) + col * edge * 1.6 + float3(0.8, 0.9, 1) * pow(edge, 4) * 0.8;
        break;
    }
    default: break;
    }
    return float4(c, 1);
}

float4 PS_Comp(BlitOut i) : SV_Target
{
    int op = (int)round(gCP1.w); float2 uv = i.uv; float4 a = 0;
    if (op != 1 && op != 2 && op != 6 && op != 14 && op != 15 && op != 16 && op != 22 && op != 25) a = compA(uv);
    switch (op)
    {
    case 0: return float4(a.rgb * gCP0.x, a.a);                                                   // copy (with a fade)
    case 1: return float4(lerp(gCC0.rgb, gCC1.rgb, uv.y), 1);                                    // a gradient
    case 2: { float2 q = (uv - gCRect.xy) / max(gCRect.zw - gCRect.xy, 1e-5);                  // a picture where it sits
              if (any(q < 0) || any(q > 1)) return float4(0, 0, 0, 1);
              float4 c = gCompA.SampleLevel(gLinear, q, 0); return float4(c.rgb * c.a, 1); }
    case 3: return float4(a.rgb * (1 - gCP0.x), a.a);                                             // darker
    case 4: { float4 b = gCompB.SampleLevel(gClamp, uv, 0) * gCP0.x; return a * (1 - b.a) + b; }  // alpha over (premultiplied)
    case 5: { float4 b = gCompB.SampleLevel(gClamp, uv, 0); int m = (int)round(gCP1.z); float3 r;
              if (m == 1) r = a.rgb + b.rgb; else if (m == 2) r = a.rgb * b.rgb; else if (m == 3) r = 1 - (1 - a.rgb) * (1 - b.rgb);
              else if (m == 4) r = lerp(2 * a.rgb * b.rgb, 1 - 2 * (1 - a.rgb) * (1 - b.rgb), step(0.5, a.rgb));
              else if (m == 5) r = abs(a.rgb - b.rgb); else if (m == 6) r = max(a.rgb, b.rgb); else if (m == 7) r = min(a.rgb, b.rgb); else r = b.rgb;
              return float4(lerp(a.rgb, r, gCP0.x), max(a.a, b.a * gCP0.x)); }
    case 6: { float4 s = 0; float wsum = 0;                                                        // blur along one direction
              [unroll] for (int k = -12; k <= 12; k++) { float w = exp(-k * k / 50.0); s += compA(uv + gCMisc.zw * gCSize.zw * (k / 12.0)) * w; wsum += w; }
              return s / wsum; }
    case 7: { float l = max(a.r, max(a.g, a.b)); return float4(a.rgb * max(0, l - gCP0.x) / max(l, 1e-3), 1); }   // the bright parts (for glare)
    case 8: { float4 b = gCompB.SampleLevel(gClamp, uv, 0); return float4(a.rgb + b.rgb * gCP0.y * gCC0.rgb, a.a); }  // glare added
    case 9: { float3 c = max(a.rgb * gCP0.z * gCC2.rgb + gCP0.x * gCC0.rgb, 0); return float4(pow(c, 1 / max(gCP0.y * gCC1.rgb, 0.05)), a.a); }   // lift / gamma / gain
    case 10: { float3 h = rgb2hsv(max(a.rgb, 0)); h.x = frac(h.x + gCP0.x); h.y = saturate(h.y * gCP0.y); h.z *= gCP0.z; return float4(hsv2rgb(h), a.a); }
    case 11: { float k = gCP0.y >= 0 ? 1 / max(1 - gCP0.y, 0.02) : 1 + gCP0.y; return float4(max((a.rgb - 0.5) * k + 0.5 + gCP0.x, 0), a.a); }
    case 12: return float4(lerp(a.rgb, 1 - saturate(a.rgb), gCP0.x), a.a);
    case 13: { float2 d = (uv - 0.5) * float2(gCSize.x * gCSize.w, 1); float r = length(d) * 2;   // vignette
               float v = smoothstep(gCP0.y, gCP0.y + gCP0.z, r) * gCP0.x; return float4(lerp(a.rgb, gCC0.rgb, v), a.a); }
    case 14: { float2 d = (uv - 0.5) * gCP0.x * gCMisc.y * gCSize.zw * 2;                           // chromatic fringes
               return float4(compA(uv + d).r, compA(uv).g, compA(uv - d).b, compA(uv).a); }
    case 15: { float2 c = uv - 0.5; float r2 = dot(c, c) * 4;                                      // lens distortion
               float3 k = gCP0.x + float3(-1, 0, 1) * gCP0.y;
               return float4(compA(0.5 + c * (1 + k.r * r2)).r, compA(0.5 + c * (1 + k.g * r2)).g, compA(0.5 + c * (1 + k.b * r2)).b, compA(0.5 + c * (1 + k.g * r2)).a); }
    case 16: { float2 px = max(gCP0.x * gCMisc.y, 1) * gCSize.zw; return compA((floor(uv / px) + 0.5) * px); }   // pixelate
    case 17: { float2 cell = floor(uv * gCSize.xy / max(gCP0.y * gCMisc.y, 1)); float t = floor(gCMisc.x * 24) * gCP0.z;
               return float4(a.rgb + (compHash(cell + t * 17.13) - 0.5) * gCP0.x, a.a); }              // grain
    case 18: { float s = sin((uv.y * gCP0.y + gCMisc.x * gCP0.z * 0.05) * 6.2831853); return float4(a.rgb * (1 - gCP0.x * (0.5 + 0.5 * s)), a.a); }   // scan lines
    case 19: { float2 o = gCSize.zw; float4 n = compA(uv + float2(o.x, 0)) + compA(uv - float2(o.x, 0)) + compA(uv + float2(0, o.y)) + compA(uv - float2(0, o.y));
               return float4(max(a.rgb + (a.rgb * 4 - n.rgb) * gCP0.x, 0), a.a); }                  // sharpen
    case 20: return float4(lerp(a.rgb, lerp(gCC0.rgb, gCC1.rgb, saturate(compLum(a.rgb))), gCP0.x), a.a);   // gradient map
    case 21: {   // lens glow: a soft oval glowing behind (starts, ends, fade, width, height, dark spot)
        float t = gCExtra.x, k = compAlong(gCP0.x, gCP0.z);
        if (gCP0.y > gCP0.x) k *= saturate((gCP0.y - t) / max(gCP0.z * 0.5, 0.01));
        if (k <= 0) return a;
        float2 d = (uv - 0.5) * float2(gCSize.x * gCSize.w, 1);
        d += float2(sin(t * 0.37) * 0.012, cos(t * 0.29) * 0.008);   // (drifts a little, like a lens)
        float2 e = d / float2(max(gCP0.w, 0.05) * 0.5, max(gCP1.x, 0.05) * 0.5);
        float r = length(e) * (1 + (compNoise(d * 3 + t * 0.15) - 0.5) * 0.12);
        float body = smoothstep(1.02, 0.25, r);
        float3 c = lerp(gCC0.rgb, gCC1.rgb, smoothstep(0.95, 0.05, r) * smoothstep(-0.7, 0.45, e.y));   // (brighter in the middle, toward the bottom)
        float2 sc = float2(0.06 * sin(t * 0.21), -0.38); float spot = exp(-dot(e - sc, e - sc) * 5.5) * gCP1.y;   // the dark spot near the top
        spot *= 0.75 + 0.25 * compNoise(e * 4 + t * 0.3);
        c = lerp(c, gCC2.rgb, saturate(spot));
        float edge = step(0.985, uv.x < 0.02 ? 1 - uv.x * 50 : 0) * step(0.8, compHash(float2(floor(t * 10), 3)));   // (a thin line at the left edge, now and then)
        float3 glow = c * body * k + gCC1.rgb * edge * k * 0.5;
        return float4(a.rgb * (1 - body * k * 0.85) + glow, max(a.a, body * k)); }
    case 22: {   // glitch: rows jump sideways now and then, streaks of light run across (amount, starts, ends, bands, shift, speed)
        float t = gCExtra.x; bool on = t >= gCP0.y && (gCP0.z <= gCP0.y || t < gCP0.z); if (!on || gCP0.x <= 0) return compA(uv);   // (off: the picture as it is - 'a' isn't read for this one)
        float amt = gCP0.x, band = floor(uv.y * max(gCP1.x, 1)), tt = floor(t * max(gCP1.y, 1));
        float h = compHash(float2(band, tt)), jump = h > 1 - 0.18 * amt ? (compHash(float2(band * 1.7, tt + 3)) - 0.5) * 2 : 0;
        float2 q = uv + float2(jump * gCP0.w * gCMisc.y * gCSize.z, 0);
        float4 c = compA(q);
        if (jump != 0 && compHash(float2(band, tt + 9)) > 0.5) { c.r = compA(q + float2(3 * gCMisc.y * gCSize.z, 0)).r; c.b = compA(q - float2(3 * gCMisc.y * gCSize.z, 0)).b; }
        float row = floor(uv.y * gCSize.y / max(2 * gCMisc.y, 1)), st = compHash(float2(row, tt * 1.3));
        if (st > 1 - 0.035 * amt) {   // a thin streak across, fading along its length
            float x0 = compHash(float2(row, tt + 5)), len = 0.2 + 0.6 * compHash(float2(row, tt + 7));
            float along = (uv.x - x0) / len; c.rgb += gCC0.rgb * 0.45 * amt * saturate(1 - abs(along * 2 - 1)) * step(0, along);
        }
        return c; }
    case 23: {   // ink spread: blots bloom, deepen, a darkness swallows all (starts, takes, gone at, size, seed, darkness from)
        float t = gCExtra.x; if (t < gCP0.x || (gCP0.z > gCP0.x && t >= gCP0.z)) return a;
        float p = compAlong(gCP0.x, gCP0.y);
        float2 d = (uv - 0.5) * float2(gCSize.x * gCSize.w, 1), q = d * max(gCP0.w, 0.1) * 3 + gCP1.x * 7.31;
        float n = compFbm(q + float2(0, t * 0.04)), n2 = compFbm(q * 1.9 + 31.7 - float2(t * 0.03, 0));
        float thr = lerp(0.84, 0.36, saturate(p / 0.8));   // more and more blots
        float blot = smoothstep(thr, thr + 0.07, n * 0.75 + n2 * 0.35);
        float dk0 = clamp(gCP1.y, 0, 0.95), deep = smoothstep(thr + 0.12, thr + 0.2, n * 0.75 + n2 * 0.35) * saturate((p - dk0 * 0.6) / 0.3);
        float field = n * 0.75 + n2 * 0.2 + (1 - length(d) * 1.25) * 0.5;   // the darkness grows out of the deepest ink, from the middle
        float hThr = lerp(1.3, -0.45, saturate((p - dk0) / max(1 - dk0, 0.05)));
        float hole = smoothstep(hThr, hThr + 0.05, field), rim = smoothstep(hThr - 0.09, hThr, field) * (1 - hole);
        float3 c = a.rgb * lerp(1, gCC0.rgb * 1.15, blot * 0.85);
        c = lerp(c, gCC1.rgb * (0.4 + 0.6 * n2), deep * 0.85);
        c += (gCC0.rgb * 0.8 + float3(0.2, 0.1, 0.5) * 0.3) * rim * 0.9;   // (a glowing purple-blue rim round the dark)
        c = lerp(c, gCC2.rgb, hole);
        return float4(c, a.a); }
    case 24: {   // burn in: the picture burns into view out of the black (starts, takes, size, edge, glow, seed)
        float t = gCExtra.x; if (t < gCP0.x) return float4(0, 0, 0, a.a);
        float p = compAlong(gCP0.x, gCP0.y); if (p >= 1) return a;
        float2 d = (uv - 0.5) * float2(gCSize.x * gCSize.w, 1);
        float f = compFbm(d * max(gCP0.z, 0.2) + gCP1.y * 3.7) * 0.55 + (1 - length(d) * 1.1) * 0.45;   // (from the middle, raggedly)
        float thr = lerp(1.05, -0.35, p), ew = max(gCP0.w, 0.005);
        float shown = smoothstep(thr, thr + 0.015, f), edge = smoothstep(thr - ew, thr, f) * (1 - shown);
        float hot = pow(saturate(edge), 6); edge *= edge;
        float3 c = a.rgb * shown + (gCC0.rgb * edge + gCC1.rgb * hot) * gCP1.x;
        return float4(c, a.a); }
    case 25: { float4 c = compA(uv - gCExtra.yz); return float4(c.rgb * gCP0.x, c.a); }   // the output: pushed (the shake), faded
    }
    return a;
}

// ---- a 3D HUD part's glow behind it: its outline in one colour (small), blurred, then laid around it (not over it)
float4 PS_FlatPrev(PrevOut i) : SV_Target { return gFlat; }
cbuffer GlowCB : register(b9) { float4 gGlowDir; };   // xy: one blur step (uv), z: how bright when laid down
float4 PS_GlowBlur(BlitOut i) : SV_Target
{
    static const float w[5] = { 0.2270, 0.1945, 0.1216, 0.0540, 0.0162 };
    float4 c = gCompA.SampleLevel(gClamp, i.uv, 0) * w[0];
    [unroll] for (int k = 1; k < 5; k++) { float2 o = gGlowDir.xy * k; c += (gCompA.SampleLevel(gClamp, i.uv + o, 0) + gCompA.SampleLevel(gClamp, i.uv - o, 0)) * w[k]; }
    return c;
}
float4 PS_GlowComp(BlitOut i) : SV_Target
{
    float4 b = gCompA.SampleLevel(gClamp, i.uv, 0);
    float inside = gCompB.SampleLevel(gClamp, i.uv, 0).a;      // where the part itself is: no glow on top of it
    return float4(b.rgb * (1 - saturate(inside)) * gGlowDir.z, 0);
}

// ---------------------------------------------------------------- bounce light (screen-space GI): light bouncing off lit and glowing
// surfaces onto the ones near them - a green glow tints the wall beside it, a sunlit floor lights the ceiling a little
Texture2D gGITex : register(t24);
float3 relAt(int2 fp, float zb)
{
    float2 ndc = (float2(fp) + 0.5) / gDepth.zw * float2(2, -2) + float2(-1, 1);
    float3 d = normalize(gCamF.xyz + gCamR.xyz * (ndc.x * gProj.x * gProj.y) + gCamU.xyz * (ndc.y * gProj.x));
    return d * linDepth(zb) / max(dot(d, gCamF.xyz), 1e-3);
}
float4 PS_GI(SkyOut i) : SV_Target   // half size
{
    float2 uv = i.ndc * float2(0.5, -0.5) + 0.5;
    int2 fp = clamp(int2(uv * gDepth.zw), int2(0, 0), int2(gDepth.zw) - 1);
    float zb = gSceneDepth.Load(int3(fp, 0)); if (zb >= 1 || zb < 0.0021) return 0;
    float3 P = relAt(fp, zb); float dist = length(P);
    float3 n = normalize(gSurface.Load(int3(fp, 0)).xyz * 2 - 1);
    float rot = ign(i.pos.xy + gAA.z * float2(5.588238, 3.137)) * 6.2832;   // (a different pattern each frame: the memory averages the dots away)
    float rpx = clamp(gGI.y / max(dist, 0.5) * gDepth.w / (2 * gProj.x), 4, gDepth.w * 0.15);   // the reach, in pixels at this distance
    float3 sum = 0; const int N = 8;   // (8 a frame, a new pattern each frame: the memory averages many frames of them)
    [loop] for (int k = 0; k < N; k++)
    {
        float a = rot + k * 2.39996, r = rpx * sqrt((k + 0.5) / N);
        int2 sp = fp + int2(round(float2(cos(a), sin(a)) * r));
        if (any(sp < 0) || any(sp >= int2(gDepth.zw))) continue;
        float zs = gSceneDepth.Load(int3(sp, 0)); if (zs >= 1 || zs < 0.0021) continue;
        float3 v = relAt(sp, zs) - P; float d = length(v); if (d < 0.05 || d > gGI.y * 2) continue; v /= d;
        float3 nS = normalize(gSurface.Load(int3(sp, 0)).xyz * 2 - 1);
        float w = saturate(dot(n, v)) * saturate(dot(nS, -v) + 0.25);   // facing each other (glowing things shine every way, a bit)
        sum += gHdr.Load(int3(sp, 0)).rgb * w / (1 + d * d / (gGI.y * gGI.y) * 4);
    }
    return float4(min(sum / N * gGI.x * 2.2, 16), 1);
}
// the memory (half size): this frame's bounce light blended into what the frames before found at the same spot (followed as the camera moves);
// a spot that was hidden before, or something else, starts again. rgb: the light, a: how far away (to check next time)
Texture2D gGINew : register(t36);
Texture2D gGIHist : register(t37);
float4 PS_GITemp(SkyOut i) : SV_Target
{
    float2 uv = i.ndc * float2(0.5, -0.5) + 0.5;
    int2 fp = clamp(int2(uv * gDepth.zw), int2(0, 0), int2(gDepth.zw) - 1);
    float zb = gSceneDepth.Load(int3(fp, 0)); if (zb >= 1) return 0;
    float lz = linDepth(zb);
    int2 hp = int2(i.pos.xy);
    float3 cur = gGINew.Load(int3(hp, 0)).rgb;
    // starting again (a camera cut, something new in view): the 3 x 3 around it, not one noisy pixel (no green / white speckles for the first frames)
    float3 fresh = 0; [unroll] for (int fy = -1; fy <= 1; fy++) [unroll] for (int fx = -1; fx <= 1; fx++) fresh += gGINew.Load(int3(hp + int2(fx, fy), 0)).rgb; fresh /= 9;
    if (gHistCam.w < 0.5) return float4(fresh, lz);
    float4 c = mul(float4(relAt(fp, zb) + gHistCam.xyz, 1), gHistVP);   // where it was on the screen a frame ago
    if (c.w <= 0.05) return float4(fresh, lz);
    float2 puv = c.xy / c.w * float2(0.5, -0.5) + 0.5;
    if (any(puv < 0.001) || any(puv > 0.999)) return float4(fresh, lz);
    float4 h = gGIHist.SampleLevel(gClamp, puv, 0);
    if (abs(h.a - c.w) > max(c.w * 0.05, 0.12)) return float4(fresh, lz);   // something else was there: start again
    // keep the memory near what is around it now (so a light that goes out fades fast, not over seconds)
    float3 lo = cur, hi = cur;
    [unroll] for (int y = -1; y <= 1; y++) [unroll] for (int x = -1; x <= 1; x++) { float3 q = gGINew.Load(int3(hp + int2(x, y), 0)).rgb; lo = min(lo, q); hi = max(hi, q); }
    float3 pad = (hi - lo) * 0.5 + 0.02;
    float3 old = clamp(h.rgb, lo - pad, hi + pad);
    return float4(lerp(old, cur, 0.1), lz);
}
// reusing reflections (the reflection's own size): the pixels PS_Reflect traced this frame as they are; the others: the mirror view's from its
// picture (that costs nothing), else from where the same spot was a frame ago, if it was traced then - else their traced neighbours' average.
// Never from a pixel that was itself filled in: that handed light on from frame to frame (every lamp in a floor dragged a pale stripe behind it).
// A reflection doesn't stay with the spot when you walk, so then the old one is held inside what its neighbours see now. Standing still it is
// taken as it is: held to them it was one value when traced and another when not, every other frame (a flicker, worse the finer the bumps: far away).
// Target 1: each pixel's distance, to check against next frame. ChunkCB: gOffset.x 1 = the frame before can be used
Texture2D gReflHist : register(t58);
Texture2D<float> gReflHistZ : register(t59);
struct ReflTempOut { float4 c : SV_Target0; float z : SV_Target1; };
ReflTempOut PS_ReflTemp(SkyOut i)
{
    ReflTempOut o;
    int2 lp = int2(i.pos.xy); uint w, h; gReflLow.GetDimensions(w, h);
    float rs = gMinLight.w > 0.01 ? gMinLight.w : 1;
    int2 fp = int2(min(i.pos.xy / rs, gDepth.zw - 1));                   // (the full-size pixel PS_Reflect read)
    float zb = gSceneDepth.Load(int3(fp, 0));
    o.z = zb < 1 ? linDepth(zb) : -1;
    // PS_Reflect traced one colour of the checkerboard, packed into the left half of its picture: pixel x of a row is at x / 2 there
    o.c = gReflLow.Load(int3(lp.x >> 1, lp.y, 0));
    if (((lp.x + lp.y + int(gOffset.y)) & 1) == 0) return o;            // traced this frame
    o.c = 0; float4 g = gSurface.Load(int3(fp, 0)); if (g.a < 0.02) return o;         // (dull: nothing to reflect)
    float3 P = relAt(fp, zb); { float4 pc; if (zb < 1 && planarRefl(P, normalize(g.xyz * 2 - 1), (float2(fp) + 0.5) / gDepth.zw, g.a, pc)) { o.c = pc; return o; } }
    float4 sum = 0, lo = 1e9, hi = -1e9; float n = 0;
    static const int2 nb4[4] = { int2(1, 0), int2(-1, 0), int2(0, 1), int2(0, -1) };
    [unroll] for (int k = 0; k < 4; k++)
    {
        int2 q = clamp(lp + nb4[k], int2(0, 0), int2(w, h) - 1); if (all(q == lp)) continue;   // (past the picture's edge)
        float4 s = gReflLow.Load(int3(q.x >> 1, q.y, 0)); if (s.a <= 0) continue;   // (only traced, shiny neighbours: a dull one beside a shiny edge would hold this one to black)
        sum += s; n += 1; lo = min(lo, s); hi = max(hi, s);
    }
    o.c = n > 0 ? sum / n : float4(0, 0, 0, 0);
    if (gOffset.x < 0.5 || zb >= 1) return o;
    float4 c = mul(float4(P + gHistCam.xyz, 1), gHistVP);     // where this spot was on the screen a frame ago
    if (c.w <= 0.05) return o;
    float2 puv = c.xy / c.w * float2(0.5, -0.5) + 0.5;
    if (any(puv < 0.001) || any(puv > 0.999)) return o;
    int2 hp = min(int2(puv * float2(w, h)), int2(w, h) - 1);
    if (((hp.x + hp.y + int(gOffset.y)) & 1) == 0) return o;            // (it was filled in itself then: its neighbours now know better)
    float hz = gReflHistZ.Load(int3(hp, 0));
    if (hz < 0 || abs(hz - c.w) > max(c.w * 0.05, 0.12)) return o;      // something else was there
    float4 old = gReflHist.Load(int3(hp, 0));
    if (n > 0) old = lerp(clamp(old, lo, hi), old, saturate(1 - length(gHistCam.xyz) * 40));
    o.c = old;
    return o;
}
float4 PS_GIApply(SkyOut i) : SV_Target   // full size: the smaller picture brought back up (only across similar distances), times the surface's colour
{
    int2 px = int2(i.pos.xy);
    float zb = gSceneDepth.Load(int3(px, 0)); if (zb >= 1) return 0;
    return float4(upLow(gGITex, px, linDepth(zb)).rgb * gAlbedo.Load(int3(px, 0)).rgb, 0);
}

// ---------------------------------------------------------------- paused / reading a scan: the world (and the arm cannon) blurred behind the menu
// t0 the sharp picture, t1 the blurred one, t2 depth; gOffset.x how much (0..1)
float4 PS_BlurComp(SkyOut i) : SV_Target
{
    int2 px = int2(i.pos.xy); float2 uv = i.ndc * float2(0.5, -0.5) + 0.5;
    float3 sharp = gHdr.Load(int3(px, 0)).rgb;
    float dz = gSceneDepth.Load(int3(px, 0));
    if (dz >= gVHud.x && dz < gVHud.y) return float4(sharp, 1);           // the helmet's own parts stay sharp
    float3 b = gBloom.SampleLevel(gClamp, uv, 0).rgb * (1 - 0.2 * gOffset.x);
    return float4(lerp(sharp, b, saturate(gOffset.x)), 1);
}

// ---------------------------------------------------------------- anti-aliasing: jagged edges in the finished picture smoothed along their direction
Texture2D gAASrc : register(t35);
float aaLuma(float3 c) { return dot(c, float3(0.299, 0.587, 0.114)); }
float4 PS_AA(SkyOut i) : SV_Target
{
    float2 px = 1.0 / gDepth.zw, uv = i.pos.xy * px;
    float3 c = gAASrc.SampleLevel(gClamp, uv, 0).rgb;
    float lc = aaLuma(c);
    float lnw = aaLuma(gAASrc.SampleLevel(gClamp, uv + float2(-1, -1) * px, 0).rgb), lne = aaLuma(gAASrc.SampleLevel(gClamp, uv + float2(1, -1) * px, 0).rgb);
    float lsw = aaLuma(gAASrc.SampleLevel(gClamp, uv + float2(-1, 1) * px, 0).rgb), lse = aaLuma(gAASrc.SampleLevel(gClamp, uv + float2(1, 1) * px, 0).rgb);
    float lo = min(lc, min(min(lnw, lne), min(lsw, lse))), hi = max(lc, max(max(lnw, lne), max(lsw, lse)));
    if (hi - lo < max(0.04, hi * 0.15)) return float4(c, 1);                                       // no edge here: as it is
    {   // only the edges of things (where the distance jumps) - the pixels painted inside a texture stay crisp (pixel art!)
        int2 p0 = int2(i.pos.xy), mx = int2(gDepth.zw) - 1;
        float d0 = linDepth(gSceneDepth.Load(int3(p0, 0)));
        float d1 = linDepth(gSceneDepth.Load(int3(clamp(p0 + int2(1, 1), 0, mx), 0))), d2 = linDepth(gSceneDepth.Load(int3(clamp(p0 + int2(-1, -1), 0, mx), 0)));
        float d3 = linDepth(gSceneDepth.Load(int3(clamp(p0 + int2(1, -1), 0, mx), 0))), d4 = linDepth(gSceneDepth.Load(int3(clamp(p0 + int2(-1, 1), 0, mx), 0)));
        float jump = max(max(abs(d1 - d0), abs(d2 - d0)), max(abs(d3 - d0), abs(d4 - d0)));
        if (jump < max(d0 * 0.03, 0.05)) return float4(c, 1);
    }
    // which way the edge runs: across the brightness change
    float2 d = float2((lsw + lse) - (lnw + lne), (lnw + lsw) - (lne + lse));
    float soft = max((lnw + lne + lsw + lse) * 0.03, 1.0 / 128);
    d = clamp(d / (min(abs(d.x), abs(d.y)) + soft), -gAA.x, gAA.x) * px;
    // two samples close by along it, then two further out
    float3 nearC = 0.5 * (gAASrc.SampleLevel(gClamp, uv - d / 6, 0).rgb + gAASrc.SampleLevel(gClamp, uv + d / 6, 0).rgb);
    float3 farC = nearC * 0.5 + 0.25 * (gAASrc.SampleLevel(gClamp, uv - d * 0.5, 0).rgb + gAASrc.SampleLevel(gClamp, uv + d * 0.5, 0).rgb);
    float lf = aaLuma(farC);
    float3 o = (lf < lo || lf > hi) ? nearC : farC;                                                // the far ones crossed another edge: only the near ones
    return float4(lerp(c, o, gAA.y), 1);
}

// ---------------------------------------------------------------- render scale: the world's picture fitted to the screen
// smaller than the screen: enlarged smoothly, then sharpened a little; bigger (supersampled): each screen pixel averages the pixels it covers
Texture2D gUpSrc : register(t40);
float4 PS_Upscale(SkyOut i) : SV_Target
{
    float2 uv = i.ndc * float2(0.5, -0.5) + 0.5; float sw, sh; gUpSrc.GetDimensions(sw, sh);
    float2 du = float2(abs(ddx(uv.x)), abs(ddy(uv.y)));                 // one screen pixel, in the picture's 0..1
    float3 c;
    if (du.x * sw > 1.01)   // supersampled: a small box over the screen pixel
    {
        c = 0.25 * (gUpSrc.SampleLevel(gClamp, uv + du * float2(-0.25, -0.25), 0).rgb + gUpSrc.SampleLevel(gClamp, uv + du * float2(0.25, -0.25), 0).rgb
                  + gUpSrc.SampleLevel(gClamp, uv + du * float2(-0.25, 0.25), 0).rgb + gUpSrc.SampleLevel(gClamp, uv + du * float2(0.25, 0.25), 0).rgb);
    }
    else
    {
        float2 t = 1 / float2(sw, sh); c = gUpSrc.SampleLevel(gClamp, uv, 0).rgb;
        float3 n = gUpSrc.SampleLevel(gClamp, uv + float2(t.x, 0), 0).rgb + gUpSrc.SampleLevel(gClamp, uv - float2(t.x, 0), 0).rgb
                 + gUpSrc.SampleLevel(gClamp, uv + float2(0, t.y), 0).rgb + gUpSrc.SampleLevel(gClamp, uv - float2(0, t.y), 0).rgb;
        if (du.x * sw < 0.99) c = saturate(c + (c - n * 0.25) * 0.45);  // enlarged: sharpened
    }
    return float4(c, 1);
}

float4 PS_UpscalePoint(SkyOut i) : SV_Target   // the DS render mode: each small pixel a hard-edged square (nearest)
{
    float2 uv = i.ndc * float2(0.5, -0.5) + 0.5; float sw, sh; gUpSrc.GetDimensions(sw, sh);
    int2 p = clamp(int2(uv * float2(sw, sh)), int2(0, 0), int2(sw, sh) - 1);
    return float4(gUpSrc.Load(int3(p, 0)).rgb, 1);
}

// ---------------------------------------------------------------- PrimeScaler: the picture rebuilt at the screen's size from several frames.
// Every frame the camera moves a fraction of a pixel (always a different spot), so the frames' pixels land in slightly different places:
// together they hold more detail than one frame. Each screen pixel keeps what it learned (rgb) and how many frames that is (a), follows
// what it shows as the camera moves, and never keeps a colour that is not around it now (no smearing, no ghosts).
// gOffset: xy this frame's shift (world picture pixels), z 1 = start again, w sharpening; gAxisX.zw: the world picture's size;
// gAxisY: x where the helmet's depth ends (it moves with you), y how many frames at most
Texture2D gPrimeHist : register(t42);
Texture2D<float> gPrimePrevZ : register(t52);   // the frame before's depth (no ghosts: where it doesn't match, the past is forgotten)
float3 toYCoCg(float3 c) { return float3(dot(c, float3(0.25, 0.5, 0.25)), dot(c, float3(0.5, 0, -0.5)), dot(c, float3(-0.25, 0.5, -0.25))); }
float3 fromYCoCg(float3 c) { return float3(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z); }
float4 primeHistAt(float2 uv, float2 size)   // the frames before at uv, sharp (Catmull-Rom from five reads)
{
    float2 p = uv * size, c = floor(p - 0.5) + 0.5, f = p - c;
    float2 w0 = f * (-0.5 + f * (1 - 0.5 * f)), w1 = 1 + f * f * (-2.5 + 1.5 * f), w2 = f * (0.5 + f * (2 - 1.5 * f)), w3 = f * f * (-0.5 + 0.5 * f);
    float2 w12 = w1 + w2, o12 = w2 / w12;
    float2 t0 = (c - 1) / size, t3 = (c + 2) / size, t12 = (c + o12) / size;
    float a = w12.x * w0.y, b = w0.x * w12.y, m = w12.x * w12.y, d = w3.x * w12.y, e = w12.x * w3.y;
    float4 r = gPrimeHist.SampleLevel(gClamp, float2(t12.x, t0.y), 0) * a + gPrimeHist.SampleLevel(gClamp, float2(t0.x, t12.y), 0) * b
             + gPrimeHist.SampleLevel(gClamp, t12, 0) * m + gPrimeHist.SampleLevel(gClamp, float2(t3.x, t12.y), 0) * d
             + gPrimeHist.SampleLevel(gClamp, float2(t12.x, t3.y), 0) * e;
    return r / (a + b + m + d + e);
}
float4 PS_PrimeScale(SkyOut i) : SV_Target
{
    float2 D; gPrimeHist.GetDimensions(D.x, D.y);
    float2 S = gAxisX.zw, j = gOffset.xy;
    float2 uv = i.pos.xy / D;                     // this screen pixel's centre, 0..1
    float2 x = uv * S;                            // ... in the world picture's pixels
    int2 q = int2(floor(x + j)), hi = int2(S) - 1; // the nearest of this frame's pixels (each was taken at its centre minus the shift)
    float3 sum = 0, m1 = 0, m2 = 0, cMin = 1e9, cMax = -1e9; float wsum = 0, zClose = 1;
    [unroll] for (int y = -1; y <= 1; y++)
    [unroll] for (int xx = -1; xx <= 1; xx++)
    {
        int2 qq = clamp(q + int2(xx, y), int2(0, 0), hi);
        float3 c = toYCoCg(gUpSrc.Load(int3(qq, 0)).rgb);
        float2 d = x - (float2(qq) + 0.5 - j);
        float w = exp(-2.2 * dot(d, d));
        sum += c * w; wsum += w; m1 += c; m2 += c * c; cMin = min(cMin, c); cMax = max(cMax, c);
        zClose = min(zClose, gSceneDepth.Load(int3(qq, 0)).r);   // (the nearest thing around: edges follow the thing in front)
    }
    float3 cur = sum / max(wsum, 1e-4);
    float2 dn = (x - (float2(q) + 0.5 - j)) * (D / S);            // how far this frame's nearest pixel landed from this pixel's centre (screen pixels)
    float conf = exp(-1.6 * dot(dn, dn));                         // near: this frame tells a lot about this pixel
    float3 mean = m1 / 9, sd = sqrt(max(m2 / 9 - mean * mean, 0));
    // where this was on the screen a frame ago
    float2 puv = uv; float wasAt = -1;   // (wasAt: how far that point was from the camera then)
    if (zClose >= gAxisY.x)   // (the helmet and the arm cannon move with you: they stay put)
    {
        float2 ndc = uv * float2(2, -2) + float2(-1, 1);
        float3 dir = normalize(gCamF.xyz + gCamR.xyz * (ndc.x * gProj.x * gProj.y) + gCamU.xyz * (ndc.y * gProj.x));
        float3 P = zClose >= 1 ? dir * 1e4 : dir * (linDepth(zClose) / max(dot(dir, gCamF.xyz), 1e-3));
        float4 c = mul(float4(P + gHistCam.xyz, 1), gHistVP);
        puv = c.w > 1e-3 ? c.xy / c.w * float2(0.5, -0.5) + 0.5 : float2(-1, -1);
        wasAt = zClose >= 1 ? -1 : c.w;
    }
    bool ok = gOffset.z < 0.5 && all(puv > 0) && all(puv < 1);
    bool moverHere = false;   // something moved there (an enemy, a door, a shot): the frame before showed something else at that spot
    if (ok && gAxisY.z > 0.5)
    {   // (the nearest depth round it, then and now - the same 3 x 3 both times, so still edges always match and never jitter)
        int2 pq = clamp(int2(puv * S), int2(0, 0), hi); float zp = 1;
        [unroll] for (int yy = -1; yy <= 1; yy++) [unroll] for (int xq = -1; xq <= 1; xq++) zp = min(zp, gPrimePrevZ.Load(int3(clamp(pq + int2(xq, yy), int2(0, 0), hi), 0)));
        bool skyNow = wasAt < 0, skyThen = zp >= 1;
        if (skyNow != skyThen) moverHere = true;
        else if (!skyNow) { float lt = linDepth(zp); moverHere = abs(lt - wasAt) > wasAt * 0.08 + 0.35; }
    }
    if (!ok) return float4(hdrSafe(fromYCoCg(cur)), conf);                 // nothing to remember here: this frame alone
    float4 h = primeHistAt(puv, D);
    float3 hc = clamp(toYCoCg(max(h.rgb, 0)), max(cMin, mean - sd * 1.25), min(cMax, mean + sd * 1.25));   // only colours that are around it now
    float moved = length((uv - puv) * D);
    float n = min(h.a, lerp(gAxisY.y, 3, saturate(moved / 48)));  // moving fast: lean on the past less (it is blurrier there)
    if (moverHere) { n = min(n, 1); hc = clamp(toYCoCg(max(h.rgb, 0)), max(cMin, mean - sd * 0.6), min(cMax, mean + sd * 0.6)); }   // (only a little of the past, and only close to what is here now: no trail, no flicker)
    float a = max(conf / (n + conf), 1 / (gAxisY.y + 1));
    return float4(hdrSafe(fromYCoCg(lerp(hc, cur, a))), n + conf);
}
float4 PS_PrimeSharpen(SkyOut i) : SV_Target   // PrimeScaler's picture onto the screen, sharpened (never past its neighbours: no halos)
{
    float2 D; gPrimeHist.GetDimensions(D.x, D.y); int2 p = int2(i.pos.xy), hi = int2(D) - 1;
    float3 c = gPrimeHist.Load(int3(p, 0)).rgb;
    float3 n = gPrimeHist.Load(int3(clamp(p + int2(0, -1), int2(0, 0), hi), 0)).rgb, s = gPrimeHist.Load(int3(clamp(p + int2(0, 1), int2(0, 0), hi), 0)).rgb;
    float3 e = gPrimeHist.Load(int3(clamp(p + int2(1, 0), int2(0, 0), hi), 0)).rgb, w = gPrimeHist.Load(int3(clamp(p + int2(-1, 0), int2(0, 0), hi), 0)).rgb;
    float3 mn = min(c, min(min(n, s), min(e, w))), mx = max(c, max(max(n, s), max(e, w)));
    float3 r = c + (c - (n + s + e + w) * 0.25) * gOffset.w * 1.6;
    return float4(saturate(clamp(r, mn, mx)), 1);
}

// ---------------------------------------------------------------- depth of field: what is out of focus goes soft (focus.h says what is sharp)
// gOffset: x sharp up to here, y sharp from here on, z the widest blur in pixels of the half size, w where the helmet's depth ends (never blurred)
// At half size: PS_FocusDown (the picture; alpha: how blurred, behind the sharp part 0..1, in front of it -0.8..0), PS_FocusBlur; then PS_FocusMix
float focusBlur(float zb)
{
    if (zb < gOffset.w) return 0;
    float z = linDepth(zb);
    return z > gOffset.x ? 1 - gOffset.x / z : -0.8 * saturate((gOffset.y - z) / gOffset.y);
}
float4 PS_FocusDown(SkyOut i) : SV_Target
{
    int2 p = int2(i.pos.xy) * 2, hi = int2(gDepth.zw) - 1; float3 sum = 0; float w = 0, a = 0;
    for (int k = 0; k < 4; k++)
    {
        int3 q = int3(min(p + int2(k & 1, k >> 1), hi), 0); float b = focusBlur(gSceneDepth.Load(q)), v = abs(b) + 0.001;
        sum += min(gHdr.Load(q).rgb, 60) * v; w += v; if (abs(b) > abs(a)) a = b;   // (at an edge the soft side counts: the sharp one keeps its own pixels anyway)
    }
    return float4(sum / w, a);
}
float4 PS_FocusBlur(SkyOut i) : SV_Target
{
    float2 size; gHdr.GetDimensions(size.x, size.y); float2 uv = i.pos.xy / size;
    float4 c = gHdr.SampleLevel(gClamp, uv, 0); const float R = gOffset.z, back = max(c.a, 0);
    float3 farSum = c.rgb, nearSum = c.rgb * saturate(-c.a * 4); float farW = 1, nearW = saturate(-c.a * 4);
    // three rings of 7, 14 and 21, each turned a little: the same for every pixel, so nothing sparkles
    [loop] for (int r = 1; r <= 3; r++)
    {
        const int n = r * 7; const float d = R * r / 3.0;
        [loop] for (int k = 0; k < n; k++)
        {
            float sn, cs; sincos(6.2831853 * (k + 0.37 * r) / n, sn, cs);
            float4 s = gHdr.SampleLevel(gClamp, uv + float2(cs, sn) * d / size, 0);
            float w = s.a > 0 ? saturate(min(s.a, back) * R - d + 1) : 0; farSum += s.rgb * w; farW += w;   // (what is sharp never runs into what is behind it)
            float v = saturate(-s.a * R - d + 1) * saturate(-s.a * 4); nearSum += s.rgb * v; nearW += v;
        }
    }
    const float front = saturate(nearW / 43 * 2);
    float3 o = farSum / farW; if (nearW > 0.001) o = lerp(o, nearSum / nearW, front);
    return float4(o, front > back ? -front : back);
}
float4 PS_FocusMix(SkyOut i) : SV_Target
{
    int3 px = int3(int2(i.pos.xy), 0); float3 sharp = gHdr.Load(px).rgb; float zb = gSceneDepth.Load(px);
    if (zb < gOffset.w) return float4(sharp, 1);
    float2 size; gBloom.GetDimensions(size.x, size.y); float2 uv = i.pos.xy / gDepth.zw; float3 sum = 0; float w = 0, front = 0;
    [unroll] for (int k = 0; k < 4; k++)
    {
        float4 s = gBloom.SampleLevel(gClamp, uv + (float2(k & 1, k >> 1) - 0.5) / size, 0); float v = abs(s.a) + 0.002;
        sum += s.rgb * v; w += v; front += max(-s.a, 0) * 0.25;
    }
    const float b = focusBlur(zb), own = saturate(abs(b) * gOffset.z / 1.5);
    return float4(lerp(sharp, sum / w, max(own, front)), 1);
}

// ---------------------------------------------------------------- motion blur: the picture smeared along how the camera moved it since the frame before
// gOffset: x how long (a share of the frame's movement), y where the helmet's depth ends (it moves with you: never smeared), z the longest smear (0..1 of the picture)
float4 PS_MotionBlur(SkyOut i) : SV_Target
{
    int2 px = int2(i.pos.xy);
    float3 c0 = gHdr.Load(int3(px, 0)).rgb;
    float z = gSceneDepth.Load(int3(px, 0));
    if (z < gOffset.y) return float4(c0, 1);
    float2 uv = (float2(px) + 0.5) / gDepth.zw;
    float3 dir = normalize(gCamF.xyz + gCamR.xyz * (i.ndc.x * gProj.x * gProj.y) + gCamU.xyz * (i.ndc.y * gProj.x));
    float3 P = z >= 1 ? dir * 1e4 : dir * (linDepth(z) / max(dot(dir, gCamF.xyz), 1e-3));
    float4 c = mul(float4(P + gHistCam.xyz, 1), gHistVP);
    if (c.w <= 1e-3) return float4(c0, 1);
    float2 v = (uv - (c.xy / c.w * float2(0.5, -0.5) + 0.5)) * gOffset.x;
    float L = length(v); if (L > gOffset.z) v *= gOffset.z / L;
    if (length(v * gDepth.zw) < 0.75) return float4(c0, 1);   // (less than a pixel: nothing to smear)
    // samples: about one every 3 pixels of the smear (12 to 48) - with too few, a long smear (a fast turn) shows as separate copies of bright edges
    int N = (int)clamp(length(v * gDepth.zw) / 3.0, 12.0, 48.0); float j = ign(i.pos.xy + gAA.z * float2(3.1, 1.7));
    float3 sum = c0; float w = 1;
    [loop] for (int k = 0; k < N; k++)
    {
        float2 su = uv + v * ((k + j) / (float)N - 0.5);
        if (any(su < 0) || any(su > 1)) continue;
        int2 sp = min(int2(su * gDepth.zw), int2(gDepth.zw) - 1);
        if (gSceneDepth.Load(int3(sp, 0)) < gOffset.y) continue;   // (the helmet's parts do not smear into the world)
        sum += gHdr.Load(int3(sp, 0)).rgb; w += 1;
    }
    return float4(sum / w, 1);
}

// ---------------------------------------------------------------- grass blades: on grass tops near you (the mesher lists them), a 16 x 16
// patch of pixel-wide blades each - most pixels of the top grow one, coloured like that pixel of the top texture, of its own height;
// turned to face you, swaying in the wind, the ones at an open edge leaning out over it. Drawn without vertex buffers (vertex / instance id)
struct GrassInst { float4 pos; uint4 info; uint4 quad; uint4 tex; };   // tex: the top texture's u and v at the four corners (as this block's is turned)   (quad: on smooth ground the four corners' x, y, z in the block, -0.5..1.5, and how much grass shows at each: a byte a corner; pos.w which side)
float4 grassBytes(uint v) { return float4(v & 255, (v >> 8) & 255, (v >> 16) & 255, (v >> 24) & 255) / 255.0; }
float grassAcross(float4 c, float2 s) { return lerp(lerp(c.x, c.y, s.x), lerp(c.w, c.z, s.x), s.y); }   // pos.xyz the block's corner (camera-relative); info.x the top texture's layer, y height | density << 8 | open sides << 16, z its lamp light (lit), w smooth ground's top corner heights (0: flat)
StructuredBuffer<GrassInst> gGrass : register(t56);
struct GOut { float4 pos : SV_Position; float3 rel : TEXCOORD0; nointerpolation float3 uvl : TEXCOORD1; float h : TEXCOORD2; nointerpolation uint lit : TEXCOORD3; };   // uvl: the top texture's pixel this blade is coloured by
GOut VS_Grass(uint vid : SV_VertexID, uint iid : SV_InstanceID)
{
    GrassInst g = gGrass[iid + (uint)gOffset.x]; GOut o;   // (gOffset.x: where this lot starts in the list)
    o.rel = 0; o.uvl = 0; o.h = 0; o.lit = g.info.z; o.pos = float4(0, 0, 0, 1);
    uint rank = vid / 6, c = vid % 6;
    int3 wb = int3(round(g.pos.xyz + gCamPos.xyz)); if (g.info.w != 0) wb.y += (int)round(g.pos.w) * 517;   // (each side its own blades)
    uint sd = (uint)(hash01(int4(wb, 5)) * 65535.0), blade = (rank ^ sd) & 255;                      // which of the 256 places this one stands on: shuffled, each once - so the first few are spread all over
    blade = (blade * 37 + (sd >> 8)) & 255; blade ^= blade >> 4; blade = (blade * 93) & 255; blade ^= blade >> 3; uint bx = blade % 16, bz = blade / 16;
    float dist = length(g.pos.xyz + 0.5), maxDist = gBlocks.y;
    float fade = saturate((maxDist - dist) / max(maxDist * 0.3, 1));                                 // toward the end: fewer and shorter, then none
    float density = ((g.info.y >> 8) & 255) / 255.0 * lerp(0.4, 1, fade);
    if (fade <= 0 || rank >= density * 256) return o;   // (no blade here: an empty triangle)
    float hmax = (g.info.y & 255) / 255.0 * 1.5;
    float bh = hmax * (0.35 + 0.65 * hash01(int4(wb.x * 16 + bx, wb.z * 16 + bz, wb.y, 23))) * lerp(0.3, 1, fade);
    float2 jit = float2(hash01(int4(wb.x * 16 + bx, wb.z * 16 + bz, wb.y, 31)), hash01(int4(wb.x * 16 + bx, wb.z * 16 + bz, wb.y, 37))) - 0.5;
    float3 base = g.pos.xyz + float3((bx + 0.5 + jit.x * 0.5) / 16, 1, (bz + 0.5 + jit.y * 0.5) / 16);
    if (g.info.w != 0) {   // on smooth ground: standing on it as it really lies, only where it shows grass (on the steep it is dirt)
        float2 s = saturate((float2(bx, bz) + 0.5 + jit * 0.8) / 16); float flat_ = grassAcross(grassBytes(g.quad.w), s);
        if (hash01(int4(wb.x * 16 + bx, wb.z * 16 + bz, wb.y, 47)) > flat_ * 1.15 - 0.15) return o;
        base = g.pos.xyz + float3(grassAcross(grassBytes(g.quad.x), s), grassAcross(grassBytes(g.quad.y), s), grassAcross(grassBytes(g.quad.z), s)) * 2 - 0.5;
        bh *= lerp(0.55, 1, flat_);
    }
    uint edges = (g.info.y >> 16) & 15; float3 lean = 0;                                      // at an open edge: leaning out over it
    if (bx <= 1 && (edges & 1)) lean.x -= 1; if (bx >= 14 && (edges & 2)) lean.x += 1;
    if (bz <= 1 && (edges & 4)) lean.z -= 1; if (bz >= 14 && (edges & 8)) lean.z += 1;
    float t = gVolume.z, wx = base.x + gCamPos.x, wz = base.z + gCamPos.z;
    float3 sway = float3(sin(t * 1.9 + wx * 0.7 + wz * 0.3) + 0.4 * sin(t * 3.7 + wz * 1.3), 0, sin(t * 1.6 + wz * 0.6 - wx * 0.2) + 0.4 * sin(t * 4.1 + wx * 1.1)) * 0.06 * max(gExtra.z, 0.15);
    float2 v = normalize(base.xz + 1e-4); float3 right = float3(-v.y, 0, v.x);               // facing you
    float2 q = float2(c == 1 || c == 2 || c == 4 ? 0.5 : -0.5, c == 2 || c == 4 || c == 5 ? 1 : 0);
    float3 p = base + right * (q.x / 16) + float3(0, q.y * bh, 0) + (lean * 0.35 * bh + sway * bh) * q.y;
    if (any(lean != 0)) p += lean * (0.5 / 16);
    o.rel = p; o.pos = mul(float4(p, 1), gViewProj); o.h = q.y;
    float2 tc = (g.info.w != 0 ? float2(bx, bz) + 0.5 : float2(bz, bx) + 0.5) / 16;           // (a plain block's corners go round along z first)
    o.uvl = float3(float2(grassAcross(grassBytes(g.tex.x), tc), grassAcross(grassBytes(g.tex.y), tc)) * 2 - 0.5, g.info.x);   // (its colour: read in the pixel shader - the block textures are bound there)
    return o;
}
PSOut PS_Grass(GOut i)
{
    float3 n = float3(0, 1, 0), albedo = gTex.SampleLevel(gSamp, i.uvl, 0).rgb * lerp(0.55, 1.05, i.h);   // (darker toward the ground)
    float sv; float3 light = reflLight(i.rel, n, i.pos.xy, sv);
    float3 lampC = float3((i.lit >> 8) & 15, (i.lit >> 12) & 15, (i.lit >> 16) & 15) / 15.0;
    float lamp = max(lampC.r, max(lampC.g, lampC.b)); float3 hue = lamp > 0 ? lampC / lamp : 0;
    light += hue * (pow(lamp, 3.2) * 0.9) * gExtra.w;
    PSOut o;
    o.color = float4(hdrSafe(albedo * light), 1);
    o.surface = float4(n * 0.5 + 0.5, 0);
    o.indirect = float4(max(albedo * gAmbient.rgb * (0.55 + 0.45 * sv) * lerp(0.5, 1, i.h), 0), 0);   // (only the sky's part: never below 0 - ambient occlusion takes it away again)
    o.albedo = float4(albedo, 1);
    return o;
}

// ---------------------------------------------------------------- a mech's cockpit (app_cockpit.cpp): its own space (20 a block, 0 0 0 the pilot's
// eyes, front -z, his left +x), drawn in the nearest slice of depth. Lit by itself: the sky and the sun through its window, a lamp, his guns' flashes
tbuffer CockpitCB : register(t126)
{
    row_major float4x4 gCpVP;       // that space -> the screen
    float4 gCpSun;                  // xyz towards the sun, w how much of it gets here
    float4 gCpSky;                  // x how open the sky is out there; y the lamp's strength
    float4 gCpFlash;                // rgb light from outside, just now (his guns)
    float4 gCpAhead;                // xyz the world's way out of the window
    float4 gCpWindow;               // half as wide as it is, its top, its bottom, how far ahead (z)
};
struct CpOut { float4 pos : SV_Position; float3 uvl : TEXCOORD0; float3 n : NORMAL; float3 p : TEXCOORD1; };
CpOut VS_Cockpit(VSIn i)
{
    CpOut o; float kind = floor(i.layer / 16384); o.uvl = float3(i.uv, i.layer - kind * 16384);
    o.p = meshToRel(i.pos); o.pos = mul(float4(o.p, 1), gCpVP);
    float3 nl = unpackNormal(i.normal); o.n = normalize(gAxisX.xyz * nl.x + gAxisY.xyz * nl.y + gAxisZ.xyz * nl.z);
    return o;
}
void PS_CockpitDepth(CpOut i) { clip(albedoAt(i.uvl).a - 0.5); }   // its outline first: what is behind it is never lit
float4 PS_Cockpit(CpOut i, bool front : SV_IsFrontFace) : SV_Target
{
    float4 t = albedoAt(i.uvl); clip(t.a - 0.5);
    float3 n = normalize(front ? i.n : -i.n);
    // the sun: only where its ray leaves through the window (eight sided: wide in the middle, narrow at the top and the bottom)
    float sun = 0;
    if (gCpSun.w > 0.001 && gCpSun.z < -0.02 && i.p.z > gCpWindow.w + 0.5)
    {
        float2 h = i.p.xy + gCpSun.xy * ((gCpWindow.w - i.p.z) / gCpSun.z);
        float wide = gCpWindow.x, belt = lerp(gCpWindow.z, gCpWindow.y, 0.45);
        float across = lerp(wide, wide * 0.46, h.y > belt ? saturate((h.y - belt) / (gCpWindow.y - belt)) : saturate((belt - h.y) / (belt - gCpWindow.z)));
        sun = saturate((across - abs(h.x)) * 0.8) * saturate((gCpWindow.y - h.y) * 0.8) * saturate((h.y - gCpWindow.z) * 0.8) * gCpSun.w * saturate(dot(n, gCpSun.xyz));
    }
    // the sky, coming in through the window: from the front, weaker toward the back
    float3 w = float3(clamp(i.p.x, -gCpWindow.x * 0.7, gCpWindow.x * 0.7), clamp(i.p.y, -6, 8), gCpWindow.w - 0.5) - i.p; float d = length(w); w /= max(d, 1e-3);
    float sky = saturate(dot(n, w) * 0.65 + 0.35) / (1 + d * d / 500);
    float3 skyIn = gAmbient.rgb * skyAt(gCpAhead.xyz * 5);
    float3 c = skyIn * (sky * 2.2 + 0.24 * (0.7 + 0.3 * n.y)) + gSunColor.rgb * (sun + gCpSun.w * sky * 0.09);
    // the lamp under the roof, and the guns outside
    float3 l = float3(0, 7.2, -23.5) - i.p; float ld = length(l); l /= max(ld, 1e-3);
    c += float3(1, 0.80, 0.55) * gCpSky.y * (saturate(dot(n, l) * 0.8 + 0.2) / (1 + ld * ld / 160));
    c += gCpFlash.rgb * sky;
    return float4(hdrSafe(t.rgb * c), 1);
}
// what glows in a mech's cockpit by itself: lamps and screens, laid over their faces. info.x 0 a lamp, 1 a screen (corner: 0..1 over it); col.a how far it is switched on
Texture2D<float4> gCpScreens : register(t118);   // the screens' pictures, one above the other, 72 rows each
struct CgOut { float4 pos : SV_Position; float2 uv : TEXCOORD0; float4 col : COLOR; nointerpolation float4 info : TEXCOORD1; };
CgOut VS_CockpitGlow(PIn i) { CgOut o; o.pos = mul(float4(i.pos * 0.998, 1), gCpVP); o.uv = i.corner; o.col = i.col; o.info = i.info; return o; }
float4 PS_CockpitGlow(CgOut i) : SV_Target
{
    if (i.info.x < 0.5) return float4(i.col.rgb * i.col.a, 1);
    float2 px = max(i.info.yz, 1), cell = clamp(floor(i.uv * px), 0, px - 1), q = (cell + 0.5) / px;   // (big pixels)
    float up = 1 - q.y, on = step(up, i.col.a), edge = exp(-abs(up - i.col.a) * 40) * step(i.col.a, 0.999) * step(0.001, i.col.a);   // the picture comes up from the bottom behind a bright line
    float3 pic = gCpScreens.Load(int3((int)cell.x, (int)cell.y + (int)(i.info.w + 0.5) * 72, 0)).rgb; pic *= pic;
    float2 in1 = frac(i.uv * px); float grid = 1 - 0.22 * smoothstep(0.30, 0.5, max(abs(in1.x - 0.5), abs(in1.y - 0.5)));   // (each pixel a little darker at its edge)
    return float4((pic * 1.9 * grid + i.col.rgb * 0.022) * on + float3(0.75, 0.95, 1) * edge * 2 + 0.004, 1);
}
