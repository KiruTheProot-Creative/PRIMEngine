// ironkit.h : the stone and iron UI's pictures by name: how big each is, its borders (nineslice.h), and a plain stand-in made in code
// for a project without the picture (flat stone and iron boxes; the real ones are the game's own art, read from the project's ui/iron).
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

struct IronDef { const char* name; int w, h, bx, by; bool middle; uint32_t fill, rim; int look; };   // look: 0 box, 1 edges only, 2 solid, 3 diamond, 4 octagon, 5 round, 6 lantern, 7 corner, 8 beam, 9 arrow, 10 wheel, 11 a lit field of it
inline const std::vector<IronDef>& ironDefs() {
    static const std::vector<IronDef> v = {
        { "frame", 100, 100, 20, 20, false, 0x3E4148, 0x6A6F7A, 1 }, { "frame_thin", 40, 40, 4, 4, false, 0x3E4148, 0x6A6F7A, 1 },
        { "plate", 48, 17, 10, 8, true, 0x3A3D45, 0x6A6F7A, 0 }, { "plate_big", 64, 22, 11, 10, true, 0x3A3D45, 0x6A6F7A, 0 },
        { "button", 52, 20, 7, 8, true, 0x26272B, 0x4D5057, 0 }, { "button_on", 52, 20, 7, 8, true, 0x474B55, 0x8A90A0, 0 },
        { "slot", 24, 24, 3, 3, true, 0x111113, 0x3B3D43, 0 }, { "slot_full", 24, 24, 3, 3, true, 0x35363A, 0x5A5D66, 0 }, { "slot_on", 24, 24, 3, 3, true, 0x474A54, 0xF4EFE2, 0 },
        { "key", 18, 13, 4, 4, true, 0x44464C, 0x70747E, 0 }, { "slab", 80, 80, 10, 10, true, 0x2E2C2D, 0x5A5D66, 0 },
        { "bar", 40, 10, 4, 4, false, 0x2A2C31, 0x6A6F7A, 1 }, { "bar_small", 40, 7, 3, 3, false, 0x2A2C31, 0x6A6F7A, 1 },
        { "fill_health", 32, 6, 0, 0, true, 0x9A2722, 0, 2 }, { "fill_boss", 32, 6, 0, 0, true, 0x8A1C18, 0, 2 }, { "fill_stamina", 32, 3, 0, 0, true, 0xB8B29F, 0, 2 }, { "fill_mana", 32, 3, 0, 0, true, 0x355F9E, 0, 2 },
        { "stone", 192, 192, 0, 0, true, 0x1B1A1B, 0, 2 }, { "wall", 640, 360, 0, 0, true, 0x121213, 0, 2 }, { "wall_dark", 640, 360, 0, 0, true, 0x0B0B0C, 0, 2 },
        { "tabs_0", 640, 49, 0, 0, true, 0x3A3D45, 0x6A6F7A, 8 }, { "tabs_1", 640, 49, 0, 0, true, 0x3A3D45, 0x6A6F7A, 8 }, { "tabs_2", 640, 49, 0, 0, true, 0x3A3D45, 0x6A6F7A, 8 }, { "tabs_3", 640, 49, 0, 0, true, 0x3A3D45, 0x6A6F7A, 8 }, { "tabs_4", 640, 49, 0, 0, true, 0x3A3D45, 0x6A6F7A, 8 },
        { "node_small_0", 13, 13, 0, 0, true, 0x111113, 0x3B3D43, 5 }, { "node_small_1", 13, 13, 0, 0, true, 0x1A1A1C, 0xDCD6C8, 5 }, { "node_small_2", 13, 13, 0, 0, true, 0xEDE6D4, 0x8A90A0, 5 }, { "node_small_3", 13, 13, 0, 0, true, 0x7D7A70, 0x6A6F7A, 5 },
        { "node_big_0", 26, 26, 0, 0, true, 0x111113, 0x3B3D43, 3 }, { "node_big_1", 26, 26, 0, 0, true, 0x1A1A1C, 0xDCD6C8, 3 }, { "node_big_2", 26, 26, 0, 0, true, 0xEDE6D4, 0x8A90A0, 3 }, { "node_big_3", 26, 26, 0, 0, true, 0x7D7A70, 0x6A6F7A, 3 },
        { "node_vow_0", 28, 28, 0, 0, true, 0x111113, 0x3B3D43, 0 }, { "node_vow_1", 28, 28, 0, 0, true, 0x1A1A1C, 0xDCD6C8, 0 }, { "node_vow_2", 28, 28, 0, 0, true, 0xEDE6D4, 0x8A90A0, 0 }, { "node_vow_3", 28, 28, 0, 0, true, 0x7D7A70, 0x6A6F7A, 0 },
        { "node_start_0", 36, 36, 0, 0, true, 0x1A1A1C, 0x4D5057, 4 }, { "node_start_1", 36, 36, 0, 0, true, 0x1A1A1C, 0xDCD6C8, 4 }, { "node_start_2", 36, 36, 0, 0, true, 0xEDE6D4, 0x8A90A0, 4 }, { "node_start_3", 36, 36, 0, 0, true, 0x7D7A70, 0x6A6F7A, 4 },
        { "crest", 96, 72, 0, 0, true, 0xEDE6D4, 0, 6 }, { "crest_b1", 96, 72, 0, 0, true, 0x0D0D0E, 0, 6 }, { "crest_b2", 96, 72, 0, 0, true, 0x262628, 0, 6 }, { "crest_b3", 96, 72, 0, 0, true, 0xACACAC, 0, 6 },
        { "crest_mid", 52, 39, 0, 0, true, 0xEDE6D4, 0, 6 }, { "crest_small", 38, 28, 0, 0, true, 0xEDE6D4, 0, 6 },
        { "paper", 200, 120, 0, 0, true, 0xBFA777, 0x8A7048, 0 }, { "sign", 300, 110, 0, 0, true, 0x6E4F31, 0x4A331E, 0 }, { "wheel", 316, 316, 0, 0, true, 0x1C1B1C, 0x44474E, 10 },
        { "lock_corner", 16, 16, 0, 0, true, 0xDCD6C8, 0, 7 },
        { "mark_done", 13, 13, 0, 0, true, 0x7D7A70, 0, 3 }, { "mark_light", 13, 13, 0, 0, true, 0xFFFFFF, 0, 5 }, { "mark_quest", 13, 13, 0, 0, true, 0xE8D6B0, 0x8A7048, 3 }, { "mark_todo", 13, 13, 0, 0, true, 0x2A2A2C, 0xE8DCC8, 0 }, { "mark_you", 13, 13, 0, 0, true, 0xB02A1E, 0, 9 },
        { "book", 520, 282, 0, 0, true, 0x2B2622, 0x6A6F7A, 0 }, { "mark", 64, 30, 12, 12, true, 0x4A2E22, 0x6A4634, 0 }, { "mark_on", 64, 30, 12, 12, true, 0xBFA777, 0xE8D6B0, 0 },
        { "tabs6_0", 640, 49, 0, 0, true, 0x3A3D45, 0x6A6F7A, 8 }, { "tabs6_1", 640, 49, 0, 0, true, 0x3A3D45, 0x6A6F7A, 8 }, { "tabs6_2", 640, 49, 0, 0, true, 0x3A3D45, 0x6A6F7A, 8 }, { "tabs6_3", 640, 49, 0, 0, true, 0x3A3D45, 0x6A6F7A, 8 }, { "tabs6_4", 640, 49, 0, 0, true, 0x3A3D45, 0x6A6F7A, 8 }, { "tabs6_5", 640, 49, 0, 0, true, 0x3A3D45, 0x6A6F7A, 8 },
        { "wheel_lit_0", 316, 316, 0, 0, true, 0x4A4648, 0x44474E, 11 }, { "wheel_lit_1", 316, 316, 0, 0, true, 0x4A4648, 0x44474E, 11 }, { "wheel_lit_2", 316, 316, 0, 0, true, 0x4A4648, 0x44474E, 11 }, { "wheel_lit_3", 316, 316, 0, 0, true, 0x4A4648, 0x44474E, 11 }, { "wheel_lit_4", 316, 316, 0, 0, true, 0x4A4648, 0x44474E, 11 }, { "wheel_lit_5", 316, 316, 0, 0, true, 0x4A4648, 0x44474E, 11 }, { "wheel_lit_6", 316, 316, 0, 0, true, 0x4A4648, 0x44474E, 11 }, { "wheel_lit_7", 316, 316, 0, 0, true, 0x4A4648, 0x44474E, 11 },
        { "item_mana", 32, 36, 0, 0, true, 0x3F6FB4, 0x1C2C48, 0 },
    };
    return v;
}
inline int ironFind(const char* name) { const auto& v = ironDefs(); for (int i = 0; i < (int)v.size(); i++) if (!std::strcmp(v[i].name, name)) return i; return -1; }

// the stand-in, w x h x 4 (RGBA): flat, lit from the top left, a black rim
inline std::vector<uint8_t> ironPlain(const IronDef& d) {
    std::vector<uint8_t> px((size_t)d.w * d.h * 4, 0); const float cx = (d.w - 1) * 0.5f, cy = (d.h - 1) * 0.5f;
    auto put = [&](int x, int y, uint32_t c) { uint8_t* p = &px[((size_t)y * d.w + x) * 4]; p[0] = (uint8_t)(c >> 16); p[1] = (uint8_t)(c >> 8); p[2] = (uint8_t)c; p[3] = 255; };
    const bool thin = d.w == 100, bar = d.h <= 10; const int wide = thin ? 9 : bar ? 2 : 3, six = d.look == 8 && d.name[4] == '6', open = d.look == 8 ? d.name[six ? 6 : 5] - '0' : d.look == 11 ? d.name[10] - '0' : -1;
    for (int y = 0; y < d.h; y++) for (int x = 0; x < d.w; x++) {
        const int e = std::min(std::min(x, y), std::min(d.w - 1 - x, d.h - 1 - y)); const float dx = std::fabs(x - cx), dy = std::fabs(y - cy), R = std::min(cx, cy); const bool lit = x == 1 || y == 1;
        switch (d.look) {
        case 0: put(x, y, e == 0 ? 0x0B0B0C : e == 1 ? (lit || d.rim == 0xF4EFE2 || d.rim == 0xDCD6C8 ? d.rim : 0x1C1D20) : d.fill); break;
        case 1: { const bool corner = thin && (x < 16 || x >= d.w - 16) && (y < 16 || y >= d.h - 16); if (corner) { const int cxe = std::min(x < 50 ? x : x - 84, x < 50 ? 15 - x : 99 - x), cye = std::min(y < 50 ? y : y - 84, y < 50 ? 15 - y : 99 - y); put(x, y, std::min(cxe, cye) == 0 ? 0x0B0B0C : std::min(cxe, cye) == 1 ? d.rim : 0x4A4E57); } else if (e >= (thin ? 2 : 0) && e < (thin ? 2 + 8 : wide)) { const int q = thin ? e - 2 : e; put(x, y, q == 0 ? (thin ? d.rim : 0x0B0B0C) : q == (thin ? 7 : wide - 1) ? 0x141517 : d.fill); } break; }
        case 2: put(x, y, d.fill); break;
        case 3: { const float q = dx + dy; if (q <= R) put(x, y, q > R - 1.5f ? 0x0B0B0C : d.rim && q > R - 3.5f ? d.rim : d.fill); break; }
        case 4: { const float q = std::max(std::max(dx, dy), (dx + dy) * 0.72f); if (q <= R) put(x, y, q > R - 1 ? 0x0B0B0C : q > R - 4 ? 0x3E4148 : q > R - 5 ? d.rim : d.fill); break; }
        case 5: { const float q = std::sqrt(dx * dx + dy * dy); if (q <= R + 0.2f) put(x, y, q > R - 1 ? 0x0B0B0C : d.rim && q > R - 2.2f ? d.rim : d.fill); break; }
        case 6: { const float u = dx / d.w, t = (float)y / d.h; const bool body = u < 0.11f && t > 0.38f && t < 0.86f, horn = t < 0.5f && std::fabs(u - (0.42f - t * 0.62f)) < 0.028f; if (body || horn) put(x, y, d.fill); break; }
        case 7: if ((x < 3 && y < 14) || (y < 3 && x < 14)) put(x, y, d.fill); break;
        case 8: { const int x0 = six ? 164 : 191, t = (x - x0) / 56, in = (x - x0) % 56; const bool box = x >= x0 && t < (six ? 6 : 5) && in < 32 && y >= 5 && y < 38; if (y >= 29 && y < 39 && !box) put(x, y, y == 29 ? d.rim : y == 38 ? 0x0B0B0C : d.fill); if (box) put(x, y, in < 1 || in > 30 || y == 5 || y == 37 ? 0x0B0B0C : in < 3 || in > 28 || y < 8 || y > 34 ? (t == open ? 0xF4EFE2 : d.rim) : t == open ? 0x474B55 : 0x26272B); break; }
        case 9: { const float t = (float)y / (d.h - 1); if (dx <= t * 5.2f + 0.3f && !(y > 8 && dx < (y - 8) * 0.9f)) put(x, y, d.fill); break; }
        case 11: { const float q = std::sqrt(dx * dx + dy * dy); if (q < 66 || q > cx - 15) break; const float a = std::atan2(y - cy, x - cx) + 1.5707963f - open * 0.78539816f, k = std::fabs(std::remainder(a, 6.2831853f)); if ((0.3926991f - k) * q > 3) put(x, y, d.fill); break; }
        default: { const float q = std::sqrt(dx * dx + dy * dy); if (q > cx) break; uint32_t c = d.fill; if (q > cx - 15 || (q > 57 && q < 66)) c = d.rim; else if (q >= 66) { const float a = std::atan2(y - cy, x - cx), k = (a - 0.3926991f) / 0.78539816f, off = std::fabs(k - std::round(k)) * 0.78539816f * q; if (off < 3) c = 0x33353B; } put(x, y, c); }
        }
    }
    return px;
}
