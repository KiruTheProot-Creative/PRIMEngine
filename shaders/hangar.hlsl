// hangar.hlsl : the mech game's menu (app_hangar.cpp): the hall with its four lamps, the mech as steel below the line of light and as a
// hologram above it, the light cone over his turntable. The hall's space: one unit is a pixel of the mech. Written straight to the screen's colours.
tbuffer Chunk : register(t123) { float4 gOffset; float4 gAxisX; float4 gAxisY; float4 gAxisZ; };
cbuffer Hangar : register(b2)
{
    row_major float4x4 gVP; row_major float4x4 gShadowVP;
    float4 gEye;        // xyz, w: seconds
    float4 gTint;       // rgb: the picture's tint, w: shines by itself this strong
    float4 gCut;        // x: the line's height, y: flashing lights 0..1, z: exposure, w: the cone's strength
    float4 gLampAt[4];  // xyz, w: 1 casts shadows
    float4 gLampCol[4];
    float4 gMore;       // x: sky light, y: the light from the front, z: the hologram's light, w: the warm one on the door
};
Texture2D gPic : register(t0);
Texture2D<float> gShadow : register(t1);
SamplerState gSamp : register(s0);
struct VSIn { float3 pos : POSITION; float2 uv : TEXCOORD0; float layer : TEXCOORD1; uint lit : TEXCOORD2; uint normal : TEXCOORD3; };
struct VSOut { float4 pos : SV_Position; float3 w : TEXCOORD0; float3 n : TEXCOORD1; float2 uv : TEXCOORD2; };
float3 unpackNormal(uint n) { return normalize(float3(n & 255, (n >> 8) & 255, (n >> 16) & 255) / 255.0 * 2 - 1); }
VSOut place(VSIn i)
{
    VSOut o; o.w = gOffset.xyz + gAxisX.xyz * i.pos.x + gAxisY.xyz * i.pos.y + gAxisZ.xyz * i.pos.z; const float3 n = unpackNormal(i.normal);
    o.n = normalize(gAxisX.xyz * n.x + gAxisY.xyz * n.y + gAxisZ.xyz * n.z); o.uv = i.uv; o.pos = mul(float4(o.w, 1), gVP); return o;
}
VSOut VS_Hangar(VSIn i) { return place(i); }
VSOut VS_HangarShadow(VSIn i) { VSOut o = place(i); o.pos = mul(float4(o.w, 1), gShadowVP); return o; }
void PS_HangarShadow(VSOut i) { clip(gPic.Sample(gSamp, i.uv).a - 0.4); clip(gCut.x - i.w.y); }
float gone(float d, float far1, float fall) { const float q = saturate(1 - pow(d / far1, 4)); return q * q / max(pow(d, fall), 0.01); }
float sunlit(float3 w, float3 n)
{
    const float4 p = mul(float4(w + n * 0.35, 1), gShadowVP); const float3 q = p.xyz / p.w; const float2 uv = float2(q.x * 0.5 + 0.5, 0.5 - q.y * 0.5) * 2048 - 0.5; const int2 b = int2(floor(uv)); const float2 f = uv - b; float s = 0;
    [unroll] for (int y = -1; y <= 2; y++) [unroll] for (int x = -1; x <= 2; x++) { const float wx = x == -1 ? 1 - f.x : x == 2 ? f.x : 1, wy = y == -1 ? 1 - f.y : y == 2 ? f.y : 1; const int2 at = b + int2(x, y); const bool out1 = any(at < 0) || any(at > 2047); s += wx * wy * ((out1 || gShadow.Load(int3(at, 0)) >= q.z - 0.0006) ? 1 : 0); }
    return s / 9;
}
// light c from way l onto a surface: its dull part and a broad shine
float3 lit(float3 c, float3 l, float3 n, float3 v, float3 dull, float3 shine, float rough)
{
    const float nl = saturate(dot(n, l)); const float3 h = normalize(l + v); const float nh = saturate(dot(n, h)), nv = max(dot(n, v), 1e-3), a = rough * rough, a2 = a * a, d = nh * nh * (a2 - 1) + 1;
    const float D = a2 / (3.14159 * d * d), V = 0.5 / max(nl * sqrt(nv * nv * (1 - a2) + a2) + nv * sqrt(nl * nl * (1 - a2) + a2), 1e-4); const float3 F = shine + (1 - shine) * pow(1 - saturate(dot(v, h)), 5); return c * nl * (dull / 3.14159 + D * V * F);
}
float3 film(float3 c)   // the usual film curve (ACES), then the screen's own
{
    c *= gCut.z / 0.6; c = float3(dot(c, float3(0.59719, 0.35458, 0.04823)), dot(c, float3(0.07600, 0.90834, 0.01566)), dot(c, float3(0.02840, 0.13383, 0.83777)));
    c = (c * (c + 0.0245786) - 0.000090537) / (c * (0.983729 * c + 0.4329510) + 0.238081);
    c = saturate(float3(dot(c, float3(1.60475, -0.53108, -0.07367)), dot(c, float3(-0.10208, 1.10813, -0.00605)), dot(c, float3(-0.00327, -0.07276, 1.07602)))); return pow(c, 1 / 2.2);
}
float4 PS_Hangar(VSOut i) : SV_Target
{
    const float4 t = gPic.Sample(gSamp, i.uv); clip(t.a - 0.4); clip(gCut.x - i.w.y); const float3 base = t.rgb * gTint.rgb;
    if (gTint.w > 0.5) return float4(gTint.rgb, 1);                                          // (a lamp's glass, the ring: as they are)
    const float metal = 0.35 - gTint.w * 2, rough = 0.62; const float3 v = normalize(gEye.xyz - i.w); float3 n = normalize(i.n); n = dot(n, v) < 0 ? -n : n; const float3 dull = base * (1 - metal), shine = lerp(0.04, base, metal);
    float3 c = base * gTint.w + lerp(float3(0.0232, 0.0203, 0.0176), float3(0.521, 0.631, 0.791), n.y * 0.5 + 0.5) * gMore.x * (dull + shine * 0.3) / 3.14159;
    const float sh = sunlit(i.w, normalize(i.n));
    [unroll] for (int k = 0; k < 4; k++)
    {
        const float3 to = gLampAt[k].xyz - i.w; const float d = length(to); const float3 l = to / d, aim = normalize(gLampAt[k].xyz - float3(0, 12, 0)); const float cone = smoothstep(0.8139, 0.9694, dot(l, aim));
        c += lit(gLampCol[k].rgb * (gone(d, 260, 2) * cone * (gLampAt[k].w > 0.5 ? sh : 1)), l, n, v, dull, shine, rough);
    }
    c += lit(float3(0.738, 0.815, 1) * gMore.y, normalize(float3(-30, 46, -90)), n, v, dull, shine, rough);
    { const float3 to = float3(0, 16, -22) - i.w; const float d = length(to); c += lit(float3(0.202, 0.578, 1) * (gMore.z * gone(d, 120, 1.3)), to / d, n, v, dull, shine, rough); }
    { const float3 to = float3(0, 30, 74) - i.w; const float d = length(to); c += lit(float3(1, 0.456, 0.102) * (gMore.w * gone(d, 110, 1.4)), to / d, n, v, dull, shine, rough); }
    c = lerp(c, float3(0.0021, 0.0027, 0.0037), saturate((length(gEye.xyz - i.w) - 90) / 240)); return float4(film(c), 1);
}
// the hologram: light, added. Its lines run up him, now and then a line jumps aside
VSOut VS_Holo(VSIn i)
{
    VSOut o = place(i); const float b = floor(o.w.y * 1.5), g = step(0.985, frac(sin(floor(gEye.w * 9) * 12.99 + b * 4.1) * 437.5)) * gCut.y; o.w.x += g * 1.1; o.pos = mul(float4(o.w, 1), gVP); return o;
}
void PS_HoloDepth(VSOut i) { clip(i.w.y - gCut.x); clip(gPic.Sample(gSamp, i.uv).a - 0.4); }
float4 PS_Holo(VSOut i) : SV_Target
{
    clip(i.w.y - gCut.x); const float4 t = gPic.Sample(gSamp, i.uv); clip(t.a - 0.4);
    const float l = dot(t.rgb, float3(0.4, 0.5, 0.3)), e = 1 - abs(dot(normalize(i.n), normalize(gEye.xyz - i.w))), s = 0.62 + 0.38 * step(0.5, frac(i.w.y * 2.2 - gEye.w * 0.7)), f = 1 - gCut.y * 0.1 * step(0.8, frac(sin(floor(gEye.w * 14) * 7.7) * 91)), b = smoothstep(1.1, 0, i.w.y - gCut.x);
    return float4(lerp(float3(0.26, 0.58, 0.84), float3(0.72, 0.92, 1), e) * (0.3 + l * 3.4 + e * e * 0.8) * s * f + float3(0.9, 1, 1) * b, 1);
}
float4 PS_Thumb(VSOut i) : SV_Target   // his small picture in the list: white, as bright as he would be as light
{
    const float4 t = gPic.Sample(gSamp, i.uv); clip(t.a - 0.4); const float l = dot(t.rgb, float3(0.4, 0.5, 0.3)), e = 1 - abs(dot(normalize(i.n), normalize(gEye.xyz - i.w))), s = 0.62 + 0.38 * step(0.5, frac(i.w.y * 2.2)); const float3 c = lerp(float3(0.26, 0.58, 0.84), float3(0.72, 0.92, 1), e) * (0.3 + l * 3.4 + e * e * 0.8) * s; return float4(1, 1, 1, saturate(max(c.r, max(c.g, c.b)) * 1.3));
}
struct ConeOut { float4 pos : SV_Position; float h : TEXCOORD0; };
ConeOut VS_Cone(uint id : SV_VertexID)   // 16 sides, 2 triangles each
{
    const uint side = id / 6, k = id % 6; const bool right1 = k == 1 || k == 2 || k == 4, top = k == 0 || k == 1 || k == 3; const float a = (side + (right1 ? 1 : 0)) * 6.2831853 / 16, r = top ? 23 : 21.5;
    ConeOut o; o.h = top ? 1 : 0; o.pos = mul(float4(gOffset.xyz + (gAxisX.xyz * sin(a) + gAxisZ.xyz * cos(a)) * r + float3(0, top ? 46 : 0, 0), 1), gVP); return o;
}
float4 PS_Cone(ConeOut i) : SV_Target { return float4(float3(0.32, 0.62, 0.85) * (pow(1 - saturate(i.h), 2.2) * 0.34 * gCut.w), 1); }
