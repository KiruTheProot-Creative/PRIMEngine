// title.hlsl : the title screen's moving fog and the light shining through it (ZS-Engine).
// titlescreen.cpp titleFogPixel is the same, line for line (the tests and previews draw with that one) - change both together.

cbuffer TitleCB : register(b0) { float4 gT; float4 gScreen; };   // gT: time (s), fog (0..1), light (0..1), -   gScreen: width, height, -, -
Texture2D gNoise : register(t0);   // three tileable cloud fields (r, g, b)
SamplerState gWrap : register(s0);

struct TitleVOut { float4 pos : SV_Position; };
TitleVOut VS_TitleFog(uint id : SV_VertexID) { TitleVOut o; float2 t = float2((id << 1) & 2, id & 2); o.pos = float4(t * float2(2, -2) + float2(-1, 1), 0, 1); return o; }

float hash12(float2 p) { float3 p3 = frac(p.xyx * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return frac((p3.x + p3.y) * p3.z); }
float sstep(float a, float b, float v) { float t = saturate((v - a) / (b - a)); return t * t * (3 - 2 * t); }
float3 noiseTex(float2 uv) { return gNoise.SampleLevel(gWrap, uv, 0).rgb; }

// where light comes in: middle and half sizes (PC), turn, strength and the light's source above the screen (PP), shaft strength (PR)
static const float4 PC[3] = { float4(-0.287, -0.250, 0.200, 0.085), float4(0.300, -0.235, 0.120, 0.050), float4(0.700, -0.400, 0.230, 0.060) };
static const float4 PP[3] = { float4(0.06, 1.00, 0.19, -1.40), float4(0.00, 0.65, 0.27, -1.50), float4(-0.45, 0.85, 1.00, -1.30) };
static const float PR[3] = { 1.00, 0.55, 0.12 };

float patchAt(int i, float2 x) {   // how much of the opening is here (soft ellipse)
    float2 d = x - PC[i].xy; float cs = cos(PP[i].x), sn = sin(PP[i].x);
    float u = (d.x * cs + d.y * sn) / PC[i].z, v = (-d.x * sn + d.y * cs) / PC[i].w;
    return exp(-2.0 * (u * u + v * v));
}

float4 PS_TitleFog(float4 pos : SV_Position) : SV_Target {
    float t = gT.x, fog = gT.y, light = gT.z;
    float2 q = (pos.xy - gScreen.xy * 0.5) / gScreen.y;
    // the fog: big billows drifting right and slowly turning over (warped), thin wisps drifting left over them
    float3 n = noiseTex(q * 0.35 + float2(0.010 * t, 0.013 * t)); float2 w = n.gb - 0.5;
    float a = noiseTex(q * 0.45 + w * 0.6 + float2(0.022 * t, 0.004 * t)).r;
    float b = noiseTex(q * 1.20 + w * 0.3 - float2(0.050 * t, 0.008 * t) + float2(0.37, 0.37)).b;
    float dens = saturate((a * 0.8 + b * 0.55 - 0.58) * 3.2) * fog;
    float col = 0.018 + 0.05 * dens;
    // the light coming in at the openings, and its shafts through the fog (the fog moving through them: they shimmer and break)
    float jit = hash12(pos.xy + float2(17.3, 5.1)), speck = 0.62 + 0.76 * hash12(pos.xy);
    float lit = 0;
    float breathe = 0.55 + 0.9 * noiseTex(q * 0.9 + float2(0.03 * t, 0.012 * t)).g;   // (the openings brighten and dim as the fog passes)
    [unroll] for (int i = 0; i < 3; i++) {
        float e = patchAt(i, q) * breathe;
        float glow = e * (0.45 + 0.5 * dens) * speck * 0.8;
        float2 d = q - PC[i].xy; float far = sqrt(d.x * d.x / (PC[i].z * PC[i].z) + d.y * d.y / (PC[i].w * PC[i].w));
        float halo = exp(-far * 0.35) * 0.10 * (0.3 + dens);
        // the shaft: along the line from this pixel to the source, the opening it crosses, where the fog lets it through
        float ray = 0;
        float2 toS = PP[i].zw - q; float dy = q.y - PP[i].w;
        if (dy > 0.01) {
            float R = 2.2 * (abs(sin(PP[i].x)) * PC[i].z + abs(cos(PP[i].x)) * PC[i].w);
            float f0 = saturate((q.y - (PC[i].y + R)) / dy), f1 = saturate((q.y - (PC[i].y - R)) / dy);
            if (f1 > f0) {
                float acc = 0;
                [loop] for (int k = 0; k < 24; k++) {
                    float f = f0 + (f1 - f0) * (k + jit) / 24.0; float2 x = q + toS * f;
                    float through = 1 - 0.9 * sstep(0.44, 0.60, noiseTex(x * 3.0 - float2(0.060 * t, 0.010 * t) + float2(0.37, 0.37)).b);   // (wisps passing the opening: streaks along the shaft)
                    acc += patchAt(i, x) * (0.55 + 0.9 * noiseTex(x * 0.9 + float2(0.03 * t, 0.012 * t)).g) * through;
                }
                float len = length(toS) * (f1 - f0);
                ray = PR[i] * acc / 24.0 * len / (1.25 * PC[i].w) * 1.25 * exp(-length(d) * 0.7) * (0.55 + 0.6 * dens);
            }
        }
        lit += PP[i].y * (glow + halo + ray);
    }
    // glints drifting in the mist below the title
    float gl = noiseTex(float2(q.x * 0.9 + 0.006 * t, q.y * 7.0 + 0.3)).b;
    float band = exp(-((q.y - 0.075) / 0.045) * ((q.y - 0.075) / 0.045)) * sstep(0.62, 0.45, abs(q.x));
    lit += band * sstep(0.64, 0.74, gl) * 0.16 * (0.4 + dens);
    float v = col + lit * light * 0.9;
    return float4(saturate(v * 0.97), saturate(v * 0.97), saturate(v), 1);
}
