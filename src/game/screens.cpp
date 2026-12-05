#include "screens.h"
#include "../core/vfs.h"
#include "visors.h"   // escText / unescText
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <sstream>

namespace mc {

const char* screenRoleName(ScreenRole r) {
    static const char* n[] = { "Custom", "Main menu", "Options", "Death screen", "Credits", "Files (save files)", "Splash (shown first)", "Intro of a new game (after an empty file)", "Item get (pop-up while playing)", "Game saved (pop-up after a Save Station)",
                                  "File menu (after picking a file)", "Codex (the picked file's scans)", "DS bottom screen (DS render mode)", "Coordinates received (pop-up)" };
    int i = (int)r; return i >= 0 && i < (int)ScreenRole::COUNT ? n[i] : "?";
}
const char* bgKindName(BgKind k) {
    static const char* n[] = { "Colour", "Picture / GIF", "Video", "A world (through a camera)", "The game behind", "Space (a planet)" };
    int i = (int)k; return i >= 0 && i < (int)BgKind::COUNT ? n[i] : "?";
}
const char* screenItemKindName(ScreenItemKind k) {
    static const char* n[] = { "Panel", "Text", "Picture", "Button", "Options", "Credits roll", "Save files", "Sound", "Item model", "Scan list (codex)", "Visor frame", "Scan target lines", "Turning rings", "Picture gallery", "Corruption veins", "Code word cloud", "Signal line", "Light flare", "Passing shadow", "Drifting dust", "Minimap", "Text pop-ups", "HUD element", "Terminal grid" };
    int i = (int)k; return i >= 0 && i < (int)ScreenItemKind::COUNT ? n[i] : "?";
}
const char* screenActName(ScreenAct a) {
    static const char* n[] = { "Nothing", "New game", "Continue", "Options", "Credits", "Quit", "Go to a screen", "Back (the screen before)", "Try again", "Main menu", "Files (pick a save file)", "Play the picked file", "Codex (the picked file's scans)", "Title (the splash, waiting for start)" };
    int i = (int)a; return i >= 0 && i < (int)ScreenAct::COUNT ? n[i] : "?";
}

// ------------------------------------------------------------------ transitions
const char* transKindName(TransKind k) {
    static const char* n[] = { "Cut (none)", "Fade (through a colour)", "Crossfade", "Slide in", "Push", "Zoom in", "Zoom out", "Wipe", "Iris (a circle)", "Diagonal wipe", "Visor scan", "Static", "Pixelate", "Blur", "Flash", "Dissolve (burning away)" };
    int i = (int)k; return i >= 0 && i < (int)TransKind::COUNT ? n[i] : "?";
}
const char* transEaseName(int e) { static const char* n[] = { "Smooth", "Snappy", "Bouncy", "Even" }; return e >= 0 && e < 4 ? n[e] : "?"; }
float transEase(int e, float t) {
    t = std::clamp(t, 0.f, 1.f);
    if (e == 1) { float u = 1 - t; return 1 - u * u * u; }                                   // quick, then settles
    if (e == 2) { const float c1 = 1.70158f, c3 = c1 + 1; float u = t - 1; return 1 + c3 * u * u * u + c1 * u * u; }   // a little past, then back
    if (e == 3) return t;
    return t * t * (3 - 2 * t);
}
bool transUsesDir(TransKind k) { return k == TransKind::Slide || k == TransKind::Push || k == TransKind::Wipe; }
bool transUsesColor(TransKind k) { return k == TransKind::Dissolve || k == TransKind::Fade || k == TransKind::Flash || k == TransKind::Wipe || k == TransKind::Iris || k == TransKind::VisorScan || k == TransKind::Diagonal; }
static std::string transText(const Transition& t) { std::ostringstream o; o << (int)t.kind << " " << t.dir << " " << t.time << " " << t.ease << " " << t.color; return o.str(); }
static void transFrom(std::istringstream& l, Transition& t) {
    int k = 0, d = 1, e = 0; float tm = 0.4f; uint32_t c = 0; if (!(l >> k >> d >> tm >> e >> c)) return;
    t.kind = (TransKind)std::clamp(k, 0, (int)TransKind::COUNT - 1); t.dir = std::clamp(d, 0, 3); t.time = std::clamp(tm, 0.f, 5.f); t.ease = std::clamp(e, 0, 3); t.color = c;
}

// ------------------------------------------------------------------ nodes
const NodeInfo& nodeInfo(NodeType t) {
    static const NodeInfo info[] = {
        { "Background", "Input", 0, {}, 0, {}, {}, {}, {}, 0, {}, {}, 0, {}, "The screen's background: its colour, picture, video or world." },
        { "UI", "Input", 0, {}, 0, {}, {}, {}, {}, 0, {}, {}, 0, {}, "The screen's items: panels, text, buttons... (see-through where there are none)." },
        { "Output", "Output", 1, { "Image" }, 0, {}, {}, {}, {}, 0, {}, {}, 0, {}, "What shows on the screen." },
        { "Alpha Over", "Color", 2, { "Back", "Front" }, 1, { "Factor" }, { 1 }, { 0 }, { 1 }, 0, {}, {}, 0, {}, "Puts the front picture over the back one, where it is not see-through." },
        { "Mix", "Color", 2, { "A", "B" }, 1, { "Factor" }, { 0.5f }, { 0 }, { 1 }, 0, {}, {},
          8, { "Mix", "Add", "Multiply", "Screen", "Overlay", "Difference", "Lighten", "Darken" }, "Two pictures put together." },
        { "Blur", "Filter", 1, { "Image" }, 1, { "Size" }, { 8 }, { 0 }, { 80 }, 0, {}, {}, 0, {}, "Soft and smudged (size: pixels on a 1080 tall screen)." },
        { "Glare", "Filter", 1, { "Image" }, 3, { "Threshold", "Strength", "Size" }, { 0.75f, 0.8f, 24 }, { 0, 0, 2 }, { 1.5f, 4, 120 },
          1, { "Tint" }, { 0xFFFFFF }, 0, {}, "Bright parts glow." },
        { "Color Balance", "Color", 1, { "Image" }, 3, { "Lift", "Gamma", "Gain" }, { 0, 1, 1 }, { -0.5f, 0.2f, 0 }, { 0.5f, 3, 3 },
          3, { "Lift tint", "Gamma tint", "Gain tint" }, { 0xFFFFFF, 0xFFFFFF, 0xFFFFFF }, 0, {}, "Lift: the darks, gamma: the middle, gain: the brights (each can be tinted)." },
        { "Hue / Saturation", "Color", 1, { "Image" }, 3, { "Hue", "Saturation", "Value" }, { 0, 1, 1 }, { -0.5f, 0, 0 }, { 0.5f, 2, 2 }, 0, {}, {}, 0, {}, "Turn the colours, make them stronger or greyer, brighter or darker." },
        { "Bright / Contrast", "Color", 1, { "Image" }, 2, { "Bright", "Contrast" }, { 0, 0 }, { -1, -1 }, { 1, 1 }, 0, {}, {}, 0, {}, "" },
        { "Invert", "Color", 1, { "Image" }, 1, { "Factor" }, { 1 }, { 0 }, { 1 }, 0, {}, {}, 0, {}, "" },
        { "Vignette", "Stylize", 1, { "Image" }, 3, { "Amount", "Size", "Softness" }, { 0.5f, 0.75f, 0.45f }, { 0, 0.1f, 0.01f }, { 1, 1.5f, 1 },
          1, { "Colour" }, { 0x000000 }, 0, {}, "Darker (or coloured) edges." },
        { "Chromatic", "Distort", 1, { "Image" }, 1, { "Amount" }, { 2 }, { 0 }, { 20 }, 0, {}, {}, 0, {}, "Red and blue fringes toward the edges (pixels)." },
        { "Lens Distort", "Distort", 1, { "Image" }, 2, { "Distortion", "Dispersion" }, { 0.1f, 0 }, { -0.5f, 0 }, { 0.5f, 0.1f }, 0, {}, {}, 0, {}, "Bulges (or pinches) the picture like a lens." },
        { "Pixelate", "Stylize", 1, { "Image" }, 1, { "Size" }, { 4 }, { 1 }, { 64 }, 0, {}, {}, 0, {}, "Big pixels (size on a 1080 tall screen)." },
        { "Grain", "Stylize", 1, { "Image" }, 3, { "Amount", "Size", "Moving" }, { 0.08f, 1.5f, 1 }, { 0, 1, 0 }, { 1, 8, 1 }, 0, {}, {}, 0, {}, "Film grain." },
        { "Scanlines", "Stylize", 1, { "Image" }, 3, { "Amount", "Lines", "Speed" }, { 0.25f, 240, 0 }, { 0, 20, -100 }, { 1, 1080, 100 }, 0, {}, {}, 0, {}, "Lines across like an old screen." },
        { "Sharpen", "Filter", 1, { "Image" }, 1, { "Amount" }, { 0.5f }, { 0 }, { 3 }, 0, {}, {}, 0, {}, "" },
        { "Gradient Map", "Color", 1, { "Image" }, 1, { "Factor" }, { 1 }, { 0 }, { 1 }, 2, { "Dark", "Bright" }, { 0x000814, 0x9FF6FF }, 0, {}, "Dark to bright becomes one colour to the other." },
        { "Lens Glow", "Stylize", 1, { "Image" }, 6, { "Starts at", "Ends at", "Fade", "Width", "Height", "Dark spot" }, { 0.5f, 0, 1.5f, 1.55f, 0.85f, 0.6f }, { 0, 0, 0.01f, 0.1f, 0.1f, 0 }, { 120, 120, 10, 3, 2, 1 },
          3, { "Edge", "Middle", "Dark spot" }, { 0x1A5CFF, 0xA8D6FF, 0x0630A8 }, 0, {}, "A soft glowing oval behind everything, like looking through a visor out of focus. Timed: seconds into the screen (ends at 0: stays)." },
        { "Glitch", "Distort", 1, { "Image" }, 6, { "Amount", "Starts at", "Ends at", "Bands", "Shift", "Speed" }, { 0.6f, 0, 0, 48, 24, 14 }, { 0, 0, 0, 4, 0, 1 }, { 1, 120, 120, 200, 200, 60 },
          1, { "Streaks" }, { 0x6FC4FF }, 0, {}, "Rows of the picture jump sideways now and then, thin streaks of light run across. Timed (ends at 0: stays)." },
        { "Ink Spread", "Stylize", 1, { "Image" }, 6, { "Starts at", "Takes", "Gone at", "Size", "Seed", "Darkness from" }, { 16, 8, 25, 1.2f, 1, 0.66f }, { 0, 0.1f, 0, 0.2f, 0, 0 }, { 120, 30, 120, 5, 100, 0.95f },
          3, { "Ink", "Deep ink", "Darkness" }, { 0x2A6BFF, 0x0A1A8C, 0x000000 }, 0, {}, "Ink blots bloom over the picture, deepen, and a darkness swallows it all. Timed; gone at: the picture is back (0: stays dark)." },
        { "Burn In", "Stylize", 1, { "Image" }, 6, { "Starts at", "Takes", "Size", "Edge", "Glow", "Seed" }, { 25.5f, 4, 2.5f, 0.05f, 1.3f, 3 }, { 0, 0.1f, 0.2f, 0.01f, 0, 0 }, { 120, 30, 8, 0.5f, 4, 100 },
          2, { "Edge", "Hot" }, { 0x2E78FF, 0xA8DCFF }, 0, {}, "The picture burns into view out of the black, a glowing edge eating the dark. Before it starts: black. Timed." },
    };
    static_assert(sizeof(info) / sizeof(info[0]) == (size_t)NodeType::COUNT, "one entry per node type");
    int i = (int)t; return info[i >= 0 && i < (int)NodeType::COUNT ? i : 2];
}

CompNode* Compositor::find(int id) { for (CompNode& n : nodes) if (n.id == id) return &n; return nullptr; }
const CompNode* Compositor::find(int id) const { for (const CompNode& n : nodes) if (n.id == id) return &n; return nullptr; }
int Compositor::add(NodeType t, float x, float y) {
    CompNode n; n.id = nextId++; n.type = t; n.x = x; n.y = y;
    const NodeInfo& in = nodeInfo(t);
    for (int i = 0; i < in.params; i++) n.p[i] = in.pDef[i];
    for (int i = 0; i < in.colors; i++) n.c[i] = in.cDef[i];
    nodes.push_back(n); return n.id;
}
void Compositor::remove(int id) {
    nodes.erase(std::remove_if(nodes.begin(), nodes.end(), [&](const CompNode& n) { return n.id == id; }), nodes.end());
    for (CompNode& n : nodes) for (int& i : n.in) if (i == id) i = 0;
}
bool Compositor::connect(int from, int to, int slot) {
    CompNode* a = find(from); CompNode* b = find(to);
    if (!a || !b || from == to || a->type == NodeType::Output || slot < 0 || slot >= nodeInfo(b->type).inputs) return false;
    std::function<bool(int, int)> feeds = [&](int n, int depth) -> bool {   // does node n (or what feeds it) come from `to`?
        if (n == to) return true; if (depth > 256) return true;
        const CompNode* c = find(n); if (!c) return false;
        for (int i : c->in) if (i && feeds(i, depth + 1)) return true;
        return false;
    };
    if (feeds(from, 0)) return false;   // `to` already feeds `from`: a loop
    b->in[slot] = from; return true;
}
void Compositor::disconnect(int to, int slot) { if (CompNode* b = find(to)) if (slot >= 0 && slot < 2) b->in[slot] = 0; }
int Compositor::output() const { for (const CompNode& n : nodes) if (n.type == NodeType::Output) return n.id; return 0; }
std::vector<int> Compositor::order() const {
    std::vector<int> out; int o = output(); if (!o) return out;
    std::vector<int> state;   // ids being visited (loop guard) / done
    std::function<void(int)> visit = [&](int id) {
        if (!id || std::find(out.begin(), out.end(), id) != out.end() || std::find(state.begin(), state.end(), id) != state.end()) return;
        const CompNode* n = find(id); if (!n) return;
        state.push_back(id);
        for (int i = 0; i < nodeInfo(n->type).inputs; i++) visit(n->in[i]);
        out.push_back(id);
    };
    visit(o); return out;
}
Compositor defaultCompositor() {
    Compositor c;
    int bg = c.add(NodeType::Background, 40, 60), ui = c.add(NodeType::UI, 40, 220);
    int over = c.add(NodeType::AlphaOver, 300, 120), glare = c.add(NodeType::Glare, 520, 120), vig = c.add(NodeType::Vignette, 740, 120), out = c.add(NodeType::Output, 960, 120);
    c.find(glare)->p[0] = 0.85f; c.find(glare)->p[1] = 0.6f; c.find(vig)->p[0] = 0.35f;
    c.connect(bg, over, 0); c.connect(ui, over, 1); c.connect(over, glare, 0); c.connect(glare, vig, 0); c.connect(vig, out, 0);
    return c;
}

// ------------------------------------------------------------------ presets
static ScreenItem text(const std::string& name, const std::string& t, float x, float y, float w, float h, float size, int align = 1) {
    ScreenItem i; i.name = name; i.kind = ScreenItemKind::Text; i.text = t; i.x = x; i.y = y; i.w = w; i.h = h; i.textSize = size; i.align = align; return i;
}
static ScreenItem button(const std::string& t, ScreenAct a, float x, float y, float w = 0.3f) {
    ScreenItem i; i.name = t; i.kind = ScreenItemKind::Button; i.text = t; i.act = a; i.x = x; i.y = y; i.w = w; i.h = 0.07f; i.textSize = 0.036f; i.align = 0; return i;
}
static const uint32_t VISOR_CYAN = 0x6CF0FF, VISOR_DARK = 0x03070C, DEATH_RED = 0xFF5A4A, SAVE_AMBER = 0xFFC85A;
static ScreenItem rule(const std::string& name, float x, float y, float w, uint32_t c, float a) {   // a thin line (or a small bar)
    ScreenItem i; i.name = name; i.kind = ScreenItemKind::Panel; i.x = x; i.y = y; i.w = w; i.h = 0.0025f; i.frame = false; i.col.fill = c; i.col.fillAlpha = a; i.rounding = 0; return i;
}
static void visorButton(ScreenItem& b) {   // the visor look: no box until picked, then a solid lit bar with dark letters
    b.font = 1; b.weight = 0; b.filled = false; b.frame = false; b.rounding = 0; b.pickFill = 1; b.col.picked = VISOR_DARK; b.col.text = 0x9FC2D2; b.col.accent = VISOR_CYAN;
}
static ScreenItem visorPanel(const std::string& name, float x, float y, float w, float h) {   // a framed pane of dark glass with bracket corners
    ScreenItem p; p.name = name; p.kind = ScreenItemKind::Panel; p.x = x; p.y = y; p.w = w; p.h = h; p.col.fill = 0x08182A; p.col.fillAlpha = 0.8f; p.col.accent = VISOR_CYAN; p.col.picked = 0xB8F8FF;
    p.rounding = 0; p.border = 1; p.corners = true; return p;
}
static void hintBar(Screen& s, const std::string& left, const std::string& right) {   // a dark strip along the bottom: the keys on the left, a note on the right
    ScreenItem bar = rule("Hint bar", 0, 0.938f, 1, VISOR_DARK, 0.7f); bar.h = 0.062f; s.items.push_back(bar);
    s.items.push_back(rule("Hint bar line", 0, 0.938f, 1, VISOR_CYAN, 0.25f));
    ScreenItem l = text("Keys", left, 0.075f, 0.938f, 0.5f, 0.062f, 0.0167f, 0); l.col.text = 0x9FC2D2; l.font = 1; s.items.push_back(l);
    ScreenItem r = text("Note", right, 0.5f, 0.938f, 0.425f, 0.062f, 0.0167f, 2); r.col.text = 0x5E8193; r.font = 1; s.items.push_back(r);
}
static void visorFonts(Screen& s) {   // the ready-made screens' letters: Chakra Petch for titles, buttons and labels, Barlow for sentences
    auto pick = [](const std::string& name) { return name == "Tip" || name == "Text" || name == "Credits roll" ? 2 : 1; };
    for (ScreenItem& i : s.items) if (i.font == 0 && (i.kind == ScreenItemKind::Text || i.kind == ScreenItemKind::Button || i.kind == ScreenItemKind::Credits || i.kind == ScreenItemKind::SaveSlots)) {
        i.font = pick(i.name); if (i.font == 1) i.weight = std::min(i.weight, 0.15f);
    }
    for (StackStep& st : s.stack) if (st.kind == StepKind::Text && st.font == 0) { st.font = st.textSize >= 0.06f || st.text == "MADE WITH PRIMENGINE" ? 1 : 2; if (st.font == 1) st.weight = std::min(st.weight, 0.15f); }
}
static void visorComp(Screen& s, float scan) {   // Background + UI -> Alpha Over -> Glare -> Scanlines -> Vignette -> Output
    s.comp = Compositor{};
    int bg = s.comp.add(NodeType::Background, 40, 60), ui = s.comp.add(NodeType::UI, 40, 220), over = s.comp.add(NodeType::AlphaOver, 300, 120), gl = s.comp.add(NodeType::Glare, 520, 120);
    int sl = s.comp.add(NodeType::Scanlines, 740, 120), vig = s.comp.add(NodeType::Vignette, 960, 120), out = s.comp.add(NodeType::Output, 1180, 120);
    s.comp.find(gl)->p[0] = 0.8f; s.comp.find(gl)->p[1] = 0.7f; s.comp.find(sl)->p[0] = scan; s.comp.find(sl)->p[1] = 300; s.comp.find(vig)->p[0] = 0.45f;
    s.comp.connect(bg, over, 0); s.comp.connect(ui, over, 1); s.comp.connect(over, gl, 0); s.comp.connect(gl, sl, 0); s.comp.connect(sl, vig, 0); s.comp.connect(vig, out, 0);
}
Screen presetScreen(ScreenRole r) {
    Screen s; s.role = r; s.comp = defaultCompositor();
    switch (r) {
    case ScreenRole::MainMenu: {   // the title: the game's name top left, a list of buttons where the picked one is a lit bar, what it does under it, a hint bar at the bottom
        s.name = "Main menu"; s.bg.color = 0x0C2533; s.bg.color2 = 0x03070C; s.bg.kind = BgKind::Space;   // (a planet turning behind the title)
        ScreenItem k = text("Kicker", "A PRIMENGINE GAME", 0.075f, 0.15f, 0.5f, 0.03f, 0.0156f, 0); k.col.text = VISOR_CYAN; k.weight = 0.3f; s.items.push_back(k);
        ScreenItem t = text("Title", "{game}", 0.075f, 0.18f, 0.85f, 0.13f, 0.1f, 0); t.weight = 0.6f; t.valign = 0; s.items.push_back(t);
        s.items.push_back(rule("Line", 0.075f, 0.32f, 0.26f, VISOR_CYAN, 0.8f));
        const char* tips[] = { "Go on from your newest save: {continue}", "Pick a file and start from the beginning.", "Sound, picture, controls.", "Who made this game.", "Back to the desktop." };
        float y = 0.46f; int n = 0;
        for (auto b : { std::make_pair("Continue", ScreenAct::Continue), std::make_pair("New game", ScreenAct::NewGame), std::make_pair("Options", ScreenAct::Options),
                        std::make_pair("Credits", ScreenAct::Credits), std::make_pair("Quit", ScreenAct::Quit) }) {
            ScreenItem bt = button(b.first, b.second, 0.06f, y, 0.35f); bt.h = 0.062f; bt.textSize = 0.029f; bt.weight = 0.25f; visorButton(bt); bt.tip = tips[n++]; s.items.push_back(bt); y += 0.069f;
        }
        ScreenItem tp = text("Tip", "{tip}", 0.075f, 0.82f, 0.6f, 0.04f, 0.019f, 0); tp.col.text = 0x9FC2D2; s.items.push_back(tp);
        hintBar(s, "ENTER  select       W / S  move", "made with PRIMEngine");
        ScreenItem ro = text("Readout", "SYSTEM ONLINE", 0.6f, 0.13f, 0.325f, 0.03f, 0.0144f, 2); ro.col.text = VISOR_CYAN; ro.alpha = 0.75f; s.items.push_back(ro);
        for (int i = 0; i < 4; i++) { ScreenItem p = rule("Readout bar", 0.865f + i * 0.0165f, 0.17f, 0.0138f, VISOR_CYAN, i < 3 ? 0.75f : 0.2f); p.h = 0.0067f; s.items.push_back(p); }
        visorComp(s, 0.1f);
        break; }
    case ScreenRole::Options: {   // the options list in a framed visor panel
        s.name = "Options"; s.bg.color = 0x0C2533; s.bg.color2 = 0x03070C;
        ScreenItem t = text("Title", "OPTIONS", 0.06f, 0.05f, 0.5f, 0.08f, 0.044f, 0); t.weight = 0.4f; s.items.push_back(t);
        ScreenItem p = visorPanel("Backing", 0.0375f, 0.16f, 0.925f, 0.7f); s.items.push_back(p);
        ScreenItem o; o.name = "Options"; o.kind = ScreenItemKind::Options; o.x = 0.055f; o.y = 0.18f; o.w = 0.89f; o.h = 0.66f; o.textSize = 0.028f; s.items.push_back(o);
        ScreenItem bk = button("Back", ScreenAct::Back, 0.06f, 0.895f, 0.12f); bk.h = 0.053f; bk.textSize = 0.02f; bk.align = 1; visorButton(bk); bk.frame = true; s.items.push_back(bk);
        ScreenItem h = text("Hint", "Q / E  group       A / D  change       ESC  back", 0.3f, 0.895f, 0.64f, 0.053f, 0.0167f, 2); h.col.text = 0x9FC2D2; s.items.push_back(h);
        visorComp(s, 0.1f);
        break; }
    case ScreenRole::Death: {   // red: the game grey and blurred behind, "ENERGY DEPLETED" with its colours torn apart, three ways back
        s.name = "Death screen"; s.bg.kind = BgKind::Game; s.bg.dim = 0.45f;
        ScreenItem tanks = text("Tanks", "", 0.37f, 0.27f, 0.26f, 0.025f, 0.02f); tanks.kind = ScreenItemKind::Panel; tanks.filled = false; tanks.frame = true; tanks.col.accent = DEATH_RED; tanks.rounding = 0; tanks.border = 2; s.items.push_back(tanks);
        ScreenItem t = text("Title", "ENERGY DEPLETED", 0.05f, 0.31f, 0.9f, 0.11f, 0.089f); t.col.text = DEATH_RED; t.weight = 0.6f; s.items.push_back(t);
        ScreenItem sub = text("Subtitle", "SUIT INTEGRITY LOST", 0.1f, 0.425f, 0.8f, 0.035f, 0.0167f); sub.col.text = 0xC08880; sub.showAt = 0.6f; s.items.push_back(sub);
        const char* tips[] = { "From the last checkpoint.", "From the last Save Station you used.", "Leave this game." };
        float y = 0.56f; int n = 0;
        for (auto b : { std::make_pair("TRY AGAIN", ScreenAct::Retry), std::make_pair("LOAD LAST SAVE", ScreenAct::Continue), std::make_pair("MAIN MENU", ScreenAct::MainMenu) }) {
            ScreenItem bt = button(b.first, b.second, 0.38f, y, 0.24f); bt.h = 0.062f; bt.textSize = 0.022f; bt.align = 1; bt.weight = 0.25f; visorButton(bt);
            bt.frame = true; bt.border = 1.5f; bt.col.accent = DEATH_RED; bt.col.text = 0xE8B8B0; bt.tip = tips[n++]; bt.showAt = 0.9f + n * 0.08f; s.items.push_back(bt); y += 0.075f;
        }
        ScreenItem tp = text("Tip", "{tip}", 0.1f, 0.92f, 0.8f, 0.035f, 0.0167f); tp.col.text = 0xA87872; s.items.push_back(tp);
        s.comp = Compositor{};
        int bg = s.comp.add(NodeType::Background, 40, 60), ui = s.comp.add(NodeType::UI, 40, 240), hs = s.comp.add(NodeType::HueSat, 260, 60);
        int bl = s.comp.add(NodeType::Blur, 480, 60), over = s.comp.add(NodeType::AlphaOver, 700, 140), ch = s.comp.add(NodeType::Chromatic, 920, 140), sl = s.comp.add(NodeType::Scanlines, 1140, 140);
        int vig = s.comp.add(NodeType::Vignette, 1360, 140), out = s.comp.add(NodeType::Output, 1580, 140);
        s.comp.find(hs)->p[1] = 0.15f; s.comp.find(bl)->p[0] = 8; s.comp.find(ch)->p[0] = 3; s.comp.find(sl)->p[0] = 0.18f; s.comp.find(sl)->p[1] = 300; s.comp.find(sl)->p[2] = 12;
        s.comp.find(vig)->p[0] = 0.85f; s.comp.find(vig)->c[0] = 0x6E0000;
        s.comp.connect(bg, hs, 0); s.comp.connect(hs, bl, 0); s.comp.connect(bl, over, 0); s.comp.connect(ui, over, 1); s.comp.connect(over, ch, 0); s.comp.connect(ch, sl, 0); s.comp.connect(sl, vig, 0); s.comp.connect(vig, out, 0);
        s.fadeIn = 1.2f;
        break; }
    case ScreenRole::Credits: {   // the roll between the visor's edges, fading at the top and bottom
        s.name = "Credits"; s.bg.color = s.bg.color2 = 0x02040A;
        ScreenItem c; c.name = "Credits roll"; c.kind = ScreenItemKind::Credits; c.x = 0.25f; c.y = 0.12f; c.w = 0.5f; c.h = 0.76f; c.textSize = 0.031f;
        c.text = "# {game}\n\n# Made by\nYou\n\n# Made with\nPRIMEngine\n\n\nTHANK YOU FOR PLAYING";
        s.items.push_back(c);
        for (float x : { 0.1875f, 0.8125f }) { ScreenItem e = rule("Edge", x, 0.22f, 0.0008f, VISOR_CYAN, 0.25f); e.h = 0.56f; s.items.push_back(e); }
        ScreenItem bk = button("Back", ScreenAct::Back, 0.06f, 0.895f, 0.12f); bk.h = 0.053f; bk.textSize = 0.02f; bk.align = 1; visorButton(bk); bk.frame = true; s.items.push_back(bk);
        visorComp(s, 0.06f);
        break; }
    case ScreenRole::Files: {   // the save files as cards side by side
        s.name = "Files"; s.bg.color = 0x0C2533; s.bg.color2 = 0x03070C;
        ScreenItem t = text("Title", "SELECT FILE", 0.075f, 0.065f, 0.6f, 0.07f, 0.049f, 0); t.weight = 0.4f; s.items.push_back(t);
        ScreenItem sub = text("Subtitle", "PICK WHERE YOUR GAME IS KEPT", 0.075f, 0.135f, 0.6f, 0.03f, 0.0144f, 0); sub.col.text = 0x7FA3B5; s.items.push_back(sub);
        ScreenItem f; f.name = "Save files"; f.kind = ScreenItemKind::SaveSlots; f.x = 0.075f; f.y = 0.2f; f.w = 0.85f; f.h = 0.58f; f.textSize = 0.028f; f.slots = 3;
        f.cards = 1; f.corners = true; f.pickFill = 0.15f; f.border = 1.5f; f.col.fill = 0x08182A; f.col.fillAlpha = 0.78f; f.col.dim = 0x7FA3B5; f.col.picked = VISOR_CYAN; s.items.push_back(f);
        ScreenItem bk = button("Back", ScreenAct::Back, 0.075f, 0.87f, 0.12f); bk.h = 0.053f; bk.textSize = 0.02f; bk.align = 1; visorButton(bk); bk.frame = true; s.items.push_back(bk);
        ScreenItem hint = text("Hint", "A / D  pick a file       ENTER  play       DELETE twice  erase       ESC  back", 0.25f, 0.87f, 0.675f, 0.053f, 0.0167f, 2); hint.col.text = 0x9FC2D2; s.items.push_back(hint);
        visorComp(s, 0.1f);
        break; }
    case ScreenRole::FileMenu: {   // after picking a file: a scanner frame, bracketed choices down the left, the file beside them
        s.name = "File menu"; s.bg.color = 0x06162E; s.bg.color2 = 0x01040C;
        const uint32_t PB = 0x5AB4FF;
        ScreenItem fr = visorPanel("Frame", 0.03f, 0.05f, 0.94f, 0.88f); fr.col.accent = PB; fr.col.fill = 0x041026; fr.col.fillAlpha = 0.55f; s.items.push_back(fr);
        ScreenItem t = text("Title", "{FILE}", 0.06f, 0.075f, 0.5f, 0.06f, 0.036f, 0); t.col.text = 0xCFE8FF; t.font = 1; t.weight = 0.4f; s.items.push_back(t);
        s.items.push_back(rule("Line", 0.06f, 0.14f, 0.88f, PB, 0.6f));
        const char* lbl[] = { "[ {FILEACTION} ]", "[ CODEX ]", "[ OPTIONS ]", "[ BACK ]" }; ScreenAct acts[] = { ScreenAct::PlayFile, ScreenAct::Codex, ScreenAct::Options, ScreenAct::Back };
        const char* tips[] = { "Into the game.", "What this file has scanned.", "Sound, picture, controls.", "Pick another file." };
        float y = 0.24f;
        for (int i = 0; i < 4; i++) {
            ScreenItem b = button(lbl[i], acts[i], 0.06f, i == 3 ? 0.76f : y, 0.38f); b.name = i == 0 ? "Play" : i == 1 ? "Codex" : i == 2 ? "Options" : "Back"; b.h = 0.075f; b.textSize = 0.03f;
            visorButton(b); b.frame = true; b.border = 1.5f; b.col.accent = PB; b.col.text = 0xCFE8FF; b.pickFill = 0.25f; b.col.picked = 0xFFFFFF; b.corners = true; b.tip = tips[i];
            b.showAt = 0.1f + i * 0.08f; b.inFx = 3; b.inFxTime = 0.35f; s.items.push_back(b); y += 0.1f;
        }
        ScreenItem info = visorPanel("File", 0.5f, 0.24f, 0.42f, 0.3f); info.col.accent = PB; info.col.fill = 0x061A38; s.items.push_back(info);
        ScreenItem it = text("File info", "{fileinfo}", 0.53f, 0.27f, 0.36f, 0.24f, 0.024f, 0); it.col.text = 0xA8D8FF; it.font = 2; it.valign = 0; it.typeSpeed = 90; it.showAt = 0.3f; s.items.push_back(it);
        ScreenItem tp = text("Tip", "{tip}", 0.06f, 0.87f, 0.6f, 0.04f, 0.019f, 0); tp.col.text = 0x7FA8D0; s.items.push_back(tp);
        visorComp(s, 0.12f);
        s.in.kind = TransKind::Fade; s.in.time = 0.5f; s.in.color = 0x000000;
        break; }
    case ScreenRole::Codex: {   // the picked file's scans: a list on the left, the picked one's text on the right
        s.name = "Codex"; s.bg.color = 0x06162E; s.bg.color2 = 0x01040C;
        const uint32_t PB = 0x5AB4FF;
        ScreenItem fr = visorPanel("Frame", 0.03f, 0.05f, 0.94f, 0.88f); fr.col.accent = PB; fr.col.fill = 0x041026; fr.col.fillAlpha = 0.55f; s.items.push_back(fr);
        ScreenItem t = text("Title", "CODEX  -  {FILE}", 0.06f, 0.075f, 0.6f, 0.06f, 0.036f, 0); t.col.text = 0xCFE8FF; t.font = 1; t.weight = 0.4f; s.items.push_back(t);
        s.items.push_back(rule("Line", 0.06f, 0.14f, 0.88f, PB, 0.6f));
        ScreenItem l; l.name = "Scans"; l.kind = ScreenItemKind::ScanList; l.x = 0.06f; l.y = 0.17f; l.w = 0.88f; l.h = 0.66f; l.textSize = 0.024f; l.font = 1;
        l.col.text = 0xCFE8FF; l.col.accent = PB; l.col.dim = 0x5A7FA8; l.col.picked = 0xFFFFFF; l.col.fill = 0x061A38; l.col.fillAlpha = 0.6f; s.items.push_back(l);
        ScreenItem bk = button("[ BACK ]", ScreenAct::Back, 0.06f, 0.86f, 0.16f); bk.name = "Back"; bk.h = 0.055f; bk.textSize = 0.022f; visorButton(bk); bk.col.accent = PB; bk.frame = true; s.items.push_back(bk);
        visorComp(s, 0.12f);
        break; }
    case ScreenRole::Intro: {   // a splash: the game's name fades in and out, then on to the story
        s.name = "Splash"; s.bg.color = s.bg.color2 = 0x000000; s.comp = Compositor{}; s.fadeIn = 0.6f; s.duration = 4; s.next = "";
        { int bg = s.comp.add(NodeType::Background, 40, 60), ui = s.comp.add(NodeType::UI, 40, 220), over = s.comp.add(NodeType::AlphaOver, 300, 120), gl = s.comp.add(NodeType::Glare, 520, 120), sl = s.comp.add(NodeType::Scanlines, 740, 120), out = s.comp.add(NodeType::Output, 960, 120);
          s.comp.find(sl)->p[0] = 0.08f; s.comp.find(sl)->p[1] = 300;
          s.comp.connect(bg, over, 0); s.comp.connect(ui, over, 1); s.comp.connect(over, gl, 0); s.comp.connect(gl, sl, 0); s.comp.connect(sl, out, 0); }
        s.useStack = true;   // (a stack: the name, then a line under it, then on)
        StackStep t; t.kind = StepKind::Text; t.text = "{game}"; t.place = 1; t.textSize = 0.093f; t.weight = 0.6f; t.typeSpeed = 0; t.textFade = 0.8f; t.hold = 0.6f; s.stack.push_back(t);
        StackStep m; m.kind = StepKind::Text; m.text = "MADE WITH PRIMENGINE"; m.keep = true; m.place = 3; m.textSize = 0.018f; m.color = 0x7FA3B5; m.typeSpeed = 0; m.textFade = 0.6f; m.hold = 1.6f; s.stack.push_back(m);
        s.duration = buildStack(s.stack).length;
        break; }
    case ScreenRole::ItemGet: {   // the item pop-up: the game frozen and blurred behind a framed visor panel, the item turning on the left
        s.name = "Item get"; s.bg.kind = BgKind::Game; s.bg.dim = 0.3f; s.fadeIn = 0.25f; s.holdMin = 0.8f;
        ScreenItem p = visorPanel("Panel", 0.169f, 0.278f, 0.6625f, 0.444f); p.col.fill = 0x04101A; p.col.fillAlpha = 0.86f; p.border = 2;
        p.keys = { { 0, 0.169f, 0.31f, 0.96f, 0, true }, { 0.25f, 0.169f, 0.278f, 1, 1, true } }; s.items.push_back(p);
        ScreenItem m; m.name = "Item model"; m.kind = ScreenItemKind::ItemModel; m.x = 0.19f; m.y = 0.31f; m.w = 0.19f; m.h = 0.34f; m.showAt = 0.1f; m.fade = 0.3f; s.items.push_back(m);
        ScreenItem k = text("Kicker", "ITEM ACQUIRED", 0.41f, 0.315f, 0.38f, 0.03f, 0.0156f, 0); k.col.text = VISOR_CYAN; k.weight = 0.3f; k.showAt = 0.1f; s.items.push_back(k);
        ScreenItem t = text("Title", "{itemtitle}", 0.41f, 0.345f, 0.38f, 0.08f, 0.056f, 0); t.col.text = VISOR_CYAN; t.weight = 0.6f; t.showAt = 0.1f; t.fade = 0.25f; s.items.push_back(t);
        ScreenItem l = rule("Line", 0.41f, 0.435f, 0.36f, VISOR_CYAN, 0.6f); l.showAt = 0.15f; s.items.push_back(l);
        ScreenItem x = text("Text", "{itemtext}", 0.41f, 0.455f, 0.38f, 0.16f, 0.0245f, 0); x.col.text = 0xC8E2EE; x.valign = 0; x.showAt = 0.2f; x.typeSpeed = 70; s.items.push_back(x);
        ScreenItem h = text("Continue", "{key:jump}: continue", 0.41f, 0.645f, 0.38f, 0.04f, 0.0178f, 0); h.col.text = 0x9FC2D2; h.showAt = 0.8f; h.fade = 0.4f; s.items.push_back(h);
        s.comp = Compositor{};
        int bg = s.comp.add(NodeType::Background, 40, 60), ui = s.comp.add(NodeType::UI, 40, 240), bl = s.comp.add(NodeType::Blur, 260, 60);
        int over = s.comp.add(NodeType::AlphaOver, 480, 140), gl = s.comp.add(NodeType::Glare, 700, 140), sl = s.comp.add(NodeType::Scanlines, 920, 140), vig = s.comp.add(NodeType::Vignette, 1140, 140), out = s.comp.add(NodeType::Output, 1360, 140);
        s.comp.find(bl)->p[0] = 8; s.comp.find(sl)->p[0] = 0.1f; s.comp.find(sl)->p[1] = 300; s.comp.find(vig)->p[0] = 0.5f;
        s.comp.connect(bg, bl, 0); s.comp.connect(bl, over, 0); s.comp.connect(ui, over, 1); s.comp.connect(over, gl, 0); s.comp.connect(gl, sl, 0); s.comp.connect(sl, vig, 0); s.comp.connect(vig, out, 0);
        break; }
    case ScreenRole::GameSaved: {   // after a Save Station: "GAME SAVED!" in an amber visor panel, the game frozen and blurred behind
        s.name = "Game saved"; s.bg.kind = BgKind::Game; s.bg.dim = 0.35f; s.fadeIn = 0.25f; s.holdMin = 0.8f;
        ScreenItem p = visorPanel("Panel", 0.25f, 0.3f, 0.5f, 0.4f); p.col.fill = 0x1A1204; p.col.fillAlpha = 0.88f; p.col.accent = SAVE_AMBER; p.col.picked = 0xFFE6B0; p.border = 2;
        p.keys = { { 0, 0.25f, 0.33f, 0.96f, 0, true }, { 0.25f, 0.25f, 0.3f, 1, 1, true } }; s.items.push_back(p);
        ScreenItem k = text("Kicker", "{savefile}", 0.27f, 0.34f, 0.46f, 0.03f, 0.0144f, 1); k.col.text = 0xC9A970; k.weight = 0.3f; k.showAt = 0.1f; s.items.push_back(k);
        ScreenItem t = text("Title", "{savetitle}", 0.27f, 0.38f, 0.46f, 0.09f, 0.071f, 1); t.col.text = SAVE_AMBER; t.weight = 0.6f; t.showAt = 0.1f; t.fade = 0.25f; s.items.push_back(t);
        ScreenItem l = rule("Line", 0.37f, 0.48f, 0.26f, SAVE_AMBER, 0.7f); l.showAt = 0.15f; s.items.push_back(l);
        ScreenItem x = text("Text", "{savetext}", 0.27f, 0.5f, 0.46f, 0.05f, 0.0245f, 1); x.col.text = 0xF2DDB6; x.showAt = 0.25f; x.typeSpeed = 70; s.items.push_back(x);
        ScreenItem h = text("Continue", "{key:jump}: continue", 0.27f, 0.63f, 0.46f, 0.04f, 0.0167f, 1); h.col.text = 0xC9A970; h.showAt = 0.8f; h.fade = 0.4f; s.items.push_back(h);
        s.comp = Compositor{};
        int bg = s.comp.add(NodeType::Background, 40, 60), ui = s.comp.add(NodeType::UI, 40, 240), bl = s.comp.add(NodeType::Blur, 260, 60);
        int over = s.comp.add(NodeType::AlphaOver, 480, 140), gl = s.comp.add(NodeType::Glare, 700, 140), sl = s.comp.add(NodeType::Scanlines, 920, 140), vig = s.comp.add(NodeType::Vignette, 1140, 140), out = s.comp.add(NodeType::Output, 1360, 140);
        s.comp.find(bl)->p[0] = 8; s.comp.find(sl)->p[0] = 0.1f; s.comp.find(sl)->p[1] = 300; s.comp.find(vig)->p[0] = 0.55f; s.comp.find(vig)->c[0] = 0x140C00;
        s.comp.connect(bg, bl, 0); s.comp.connect(bl, over, 0); s.comp.connect(ui, over, 1); s.comp.connect(over, gl, 0); s.comp.connect(gl, sl, 0); s.comp.connect(sl, vig, 0); s.comp.connect(vig, out, 0);
        break; }
    case ScreenRole::Coordinates: {   // coordinates came in: a signal locks on, the site's name decodes, "added to the gunship's map"
        s.name = "Coordinates received"; s.bg.kind = BgKind::Game; s.bg.dim = 0.3f; s.fadeIn = 0.2f; s.holdMin = 1.2f;
        ScreenItem p = visorPanel("Panel", 0.22f, 0.28f, 0.56f, 0.44f); p.col.fill = 0x03121A; p.col.fillAlpha = 0.88f; p.border = 2;
        p.keys = { { 0, 0.25f, 0.33f, 0.96f, 0, true }, { 0.25f, 0.25f, 0.3f, 1, 1, true } }; s.items.push_back(p);
        ScreenItem g; g.name = "Signal"; g.kind = ScreenItemKind::Signal; g.x = 0.24f; g.y = 0.31f; g.w = 0.52f; g.h = 0.1f; g.col.accent = VISOR_CYAN; g.alpha = 0.7f; g.sigBeats = "0.15 0.45 0.6"; g.sigClip = 0.9f; g.sigAmp = 0.25f; g.showAt = 0; s.items.push_back(g);
        ScreenItem k = text("Kicker", "COORDINATES RECEIVED", 0.24f, 0.42f, 0.52f, 0.035f, 0.0167f, 1); k.col.text = VISOR_CYAN; k.weight = 0.4f; k.showAt = 0.55f; k.inFx = 4; k.inFxTime = 0.5f; s.items.push_back(k);
        ScreenItem t = text("Site", "{coordsite}", 0.24f, 0.47f, 0.52f, 0.08f, 0.058f, 1); t.col.text = 0xDDF8FF; t.weight = 0.6f; t.showAt = 0.8f; t.inFx = 4; t.inFxTime = 0.8f; s.items.push_back(t);
        ScreenItem l = rule("Line", 0.36f, 0.56f, 0.28f, VISOR_CYAN, 0.7f); l.showAt = 1.0f; s.items.push_back(l);
        ScreenItem x = text("Area", "{coordarea}", 0.24f, 0.575f, 0.52f, 0.04f, 0.022f, 1); x.col.text = 0x9FD8E8; x.showAt = 1.1f; x.typeSpeed = 60; s.items.push_back(x);
        ScreenItem w = text("How", "{coordhow}", 0.24f, 0.615f, 0.52f, 0.035f, 0.0175f, 1); w.col.text = 0x7FB8C8; w.showAt = 1.3f; w.typeSpeed = 70; s.items.push_back(w);
        ScreenItem h = text("Continue", "{key:jump}: continue", 0.24f, 0.665f, 0.52f, 0.03f, 0.0150f, 1); h.col.text = 0x7FB8C8; h.showAt = 1.4f; h.fade = 0.4f; s.items.push_back(h);
        s.comp = Compositor{};
        int bg = s.comp.add(NodeType::Background, 40, 60), ui = s.comp.add(NodeType::UI, 40, 240), bl = s.comp.add(NodeType::Blur, 260, 60);
        int over = s.comp.add(NodeType::AlphaOver, 480, 140), gl = s.comp.add(NodeType::Glare, 700, 140), sl = s.comp.add(NodeType::Scanlines, 920, 140), vig = s.comp.add(NodeType::Vignette, 1140, 140), out = s.comp.add(NodeType::Output, 1360, 140);
        s.comp.find(bl)->p[0] = 8; s.comp.find(sl)->p[0] = 0.12f; s.comp.find(sl)->p[1] = 300; s.comp.find(vig)->p[0] = 0.55f; s.comp.find(vig)->c[0] = 0x00101A;
        s.comp.connect(bg, bl, 0); s.comp.connect(bl, over, 0); s.comp.connect(ui, over, 1); s.comp.connect(over, gl, 0); s.comp.connect(gl, sl, 0); s.comp.connect(sl, vig, 0); s.comp.connect(vig, out, 0);
        break; }
    default: s.name = "Screen"; break;
    }
    auto tr = [](TransKind k, float t, int dir = 1, int ease = 0, uint32_t col = 0x000000) { Transition x; x.kind = k; x.time = t; x.dir = dir; x.ease = ease; x.color = col; return x; };
    switch (r) {   // how each comes and goes
    case ScreenRole::MainMenu: s.in = tr(TransKind::Fade, 0.6f); break;
    case ScreenRole::Options: case ScreenRole::Files: s.in = tr(TransKind::Slide, 0.35f, 1, 1); s.out = tr(TransKind::Slide, 0.3f, 1, 1); break;
    case ScreenRole::Credits: s.in = tr(TransKind::Fade, 0.8f); break;
    case ScreenRole::Death: s.in = tr(TransKind::Static, 1.0f, 1, 3); break;
    case ScreenRole::ItemGet: s.in = tr(TransKind::VisorScan, 0.45f, 1, 0, VISOR_CYAN); s.out = tr(TransKind::Crossfade, 0.25f); break;
    case ScreenRole::GameSaved: s.in = tr(TransKind::Flash, 0.45f, 1, 0, 0xFFE6B0); s.out = tr(TransKind::Crossfade, 0.3f); break;
    case ScreenRole::Coordinates: s.in = tr(TransKind::Static, 0.4f, 1, 0); s.out = tr(TransKind::Crossfade, 0.3f); break;
    case ScreenRole::Intro: s.in = tr(TransKind::Fade, 0.6f); s.out = tr(TransKind::Fade, 0.8f); break;
    default: break;
    }
    visorFonts(s);
    return s;
}
static Screen storyScreen() {   // an intro like Super Metroid's: a stack of steps - text typed over the dark, page after page, then the game
    Screen s; s.name = "Story"; s.role = ScreenRole::NewGameIntro; s.comp = defaultCompositor(); s.bg.color = 0x02040A; s.bg.color2 = 0x0A1B28; s.fadeIn = 1; s.useStack = true;
    for (const char* page : { "The research station on planet Zebes\nhas gone silent.", "The last message spoke of creatures\nthat drain the life from anything they touch.", "One hunter is sent to find out why." }) {
        StackStep st; st.kind = StepKind::Text; st.text = page; st.place = 1; st.hold = 2.5f; st.textSize = 0.04f; st.weight = 0.2f; s.stack.push_back(st);
    }
    s.duration = buildStack(s.stack).length;
    ScreenItem k = text("Skip", "ANY KEY: SKIP", 0.7f, 0.9f, 0.24f, 0.04f, 0.0156f, 2); k.col.text = 0x7FA3B5; k.showAt = 2; s.items.push_back(k);
    s.in.kind = TransKind::Fade; s.in.time = 0.8f; s.out.kind = TransKind::Fade; s.out.time = 1.0f;
    visorFonts(s);
    return s;
}
Screen presetStory() { return storyScreen(); }
void applySignalIntro(Screen& s) {
    // Timed to the menu theme (one bar 1.094 s): its quiet opening (0 - 17.5 s), the strings (17.5 s, hits every 4 bars), the darker part (35 s, hits in pairs)
    // and the choir (bar 49 = 52.5 s), where the logo lands. Three movements:
    //  1 static (0 - 17.5): a faint signal line, one code word on each quiet hit, the credits decoding slowly, gone in the hush before the strings
    //  2 contact (17.5 - 35): the planet rises out of the dark, veins creep in, a light runs through them on every 4-bar hit; "signal locked"
    //  3 corruption (35 - 52.5): the title decodes, words corrupt, "corruption detected", LEVIATHAN; from 48 the shake, the ink, a soft flood of words
    //  then the choir: a white flash, everything bursts outward, the logo; its pieces a bar apart, "press start"
    const float BAR = 1.09375f, HIT = 52.5f;
    s.musicMode = 1; s.musicFade = 0; s.music.file = "music/MP4L-S-M-0-menu.wav";   // (it plays the theme from its first second: the timing is the music's)
    s.duration = HIT + 4 * BAR + 10.f; s.untilVideoEnds = false; if (s.next.empty()) s.next = "Main menu";
    s.shakeAt = 48.1f; s.shakeTime = 4.6f;
    if (s.bg.kind == BgKind::Space) { s.bg.riseFrom = 17.5f; s.bg.riseTime = 8.75f; s.bg.riseStartY = s.bg.planetY + 0.75f; }   // the planet rises with the strings (8 bars)
    struct T { const char* name; float at, decode, gone, out; };
    const T credits[] = { { "Kiru presents", 8.7f, 1.6f, 16.3f, 1.2f }, { "A fan game", 13.05f, 1.4f, 16.3f, 1.2f }, { "Based on", 13.6f, 1.4f, 16.3f, 1.2f },   // (gone in the hush before the strings)
                          { "Metroid Prime 4", 35.0f, 1.8f, HIT, 0.05f }, { "Leviathan", 43.7f, 2.4f, HIT, 0.05f } };
    struct L { const char* name; float at, fade; };
    const L logos[] = { { "Logo: Metroid Prime", HIT, 0.15f }, { "Logo: 4", HIT + BAR, 0.05f }, { "Logo: Leviathan", HIT + 2 * BAR, 0.05f }, { "Press start", HIT + 4 * BAR, 1.4f } };
    std::vector<ScreenItem> keep;
    for (ScreenItem it : s.items) {
        if (it.name.rfind("Signal line", 0) == 0 || it.name == "Code words" || it.name == "Corruption veins" || it.name == "Signal locked" || it.name == "Corruption detected" || it.name.rfind("Flash ", 0) == 0) continue;   // (put in again below)
        for (const T& c : credits) if (it.name == c.name) { it.showAt = c.at; it.hideAt = c.gone; it.fadeOut = c.out; it.inFx = 4; it.inFxTime = c.decode; it.typeSpeed = 0; }
        for (const L& l : logos) if (it.name == l.name) { it.showAt = l.at; it.fade = l.fade; it.hideAt = 0; }
        if (it.name == "Logo: 4") it.inFxTime = 0.8f;
        if (it.name == "Logo: Leviathan") it.inFxTime = 1.4f;
        keep.push_back(it);
    }
    for (CompNode& n : s.comp.nodes) {   // the timed effects, on the same beats
        if (n.type == NodeType::BurnIn) { n.p[0] = HIT; n.p[1] = 3.0f; }
        if (n.type == NodeType::LensGlow) { n.p[0] = 0.3f; n.p[1] = HIT - 0.2f; }
        if (n.type == NodeType::Glitch) { n.p[0] = std::min(n.p[0], 0.35f); n.p[1] = 35.0f; n.p[2] = HIT; }   // (glitching only once the corruption comes)
        if (n.type == NodeType::InkSpread) { n.p[0] = 48.1f; n.p[1] = 4.2f; n.p[2] = HIT + 0.05f; }
    }
    auto signal = [&](const char* name, float t0, float t1, const char* beats, float clip, float out) { ScreenItem g; g.name = name; g.kind = ScreenItemKind::Signal; g.x = 0; g.y = 0.4f; g.w = 1; g.h = 0.2f;
        g.col.accent = 0x6FD8FF; g.alpha = 0.6f; g.sigBeats = beats; g.sigClip = clip; g.sigAmp = 0.1f; g.showAt = t0; g.hideAt = t1; g.fade = 0.8f; g.fadeOut = out; return g; };
    ScreenItem sig = signal("Signal line", 0, 21.85f, "1.05 2.9 4.0 5.15 6.95 8.7 13.05 17.5", 0, 3.0f);     // the faint signal of the opening, fading as the planet comes
    ScreenItem sig2 = signal("Signal line 2", 47.6f, HIT, "48.1 49.2", 50.3f, 0.05f);                        // ... and back, clipping hard, before the choir
    ScreenItem cc; cc.name = "Code words"; cc.kind = ScreenItemKind::CodeCloud; cc.x = 0.02f; cc.y = 0.03f; cc.w = 0.96f; cc.h = 0.94f; cc.alpha = 0.75f; cc.codeSize = 1.2f;
    cc.col.accent = 0x6FD8FF; cc.col.text = 0xE6F6FF; cc.col.picked = 0x2E78FF; cc.col.dim = 0xFFB050; cc.col.fill = 0x8E7BFF;
    cc.codeBeats = "1.05 2.9 4.0 5.15 6.95 8.7 21.85 26.2 30.6 35.0 39.35 40.45 43.7 44.8";   // one word on each hit
    cc.codeRates = "17.5:0.35 35:0.35 35.1:0.45 48:0.45 50:1.4 52.4:3"; cc.codeCorrupt = 39.35f; cc.codeBurst = HIT; cc.codeSeed = 3;   // (and a few between; a soft flood only in the last seconds)
    ScreenItem v; v.name = "Corruption veins"; v.kind = ScreenItemKind::Veins; v.x = 0; v.y = 0; v.w = 1; v.h = 1; v.col.accent = 0x2E78FF; v.col.picked = 0xBFE8FF; v.fade = 0;
    v.veinFrom = 17.5f; v.veinFull = HIT - 0.3f; v.veinBurst = HIT; v.veinPulses = "1.05 2.9 4.0 5.15 6.95 8.7 13.05 21.85 26.2 30.6 35.0 39.35 40.45 43.7 44.8 48.1 49.2";
    auto tag = [&](const char* name, const char* text, float x, float t0, float t1, uint32_t col, float pulse) { ScreenItem t; t.name = name; t.kind = ScreenItemKind::Text; t.text = text;
        t.x = x; t.y = 0.06f; t.w = 0.4f; t.h = 0.04f; t.textSize = 0.022f; t.align = 0; t.font = 1; t.col.text = col; t.col.accent = col; t.showAt = t0; t.hideAt = t1; t.fade = 0.05f; t.fadeOut = 0.8f; t.inFx = 4; t.inFxTime = 1.0f; t.pulse = pulse; return t; };
    auto flash = [&](float t, float alpha, float out) { ScreenItem f; f.name = "Flash " + std::to_string((int)std::lround(t * 100)); f.kind = ScreenItemKind::Panel; f.x = -0.02f; f.y = -0.02f; f.w = 1.04f; f.h = 1.04f;
        f.filled = true; f.frame = false; f.rounding = 0; f.col.fill = 0xE6F6FF; f.col.fillAlpha = alpha; f.showAt = t; f.hideAt = t + 0.06f; f.fade = 0.02f; f.fadeOut = out; return f; };
    std::vector<ScreenItem> items = { sig, sig2, cc, v };   // (under everything)
    for (ScreenItem& it : keep) items.push_back(it);
    items.push_back(tag("Signal locked", "SIGNAL LOCKED", 0.04f, 26.2f, 34.0f, 0xFFB050, 0));
    items.push_back(tag("Corruption detected", "!! CORRUPTION DETECTED", 0.36f, 39.35f, HIT, 0xFF8A5C, 0.8f));
    items.push_back(flash(26.2f, 0.2f, 0.9f)); items.push_back(flash(35.0f, 0.35f, 1.0f)); items.push_back(flash(HIT, 1.f, 1.0f));
    s.items = items;
}
Screen presetSignalIntro() { Screen s = presetPhazonIntro(); s.name = "Signal intro"; applySignalIntro(s); return s; }
Screen presetDsBottom() {
    Screen s; s.name = "DS bottom screen"; s.role = ScreenRole::DsBottom; s.fadeIn = 0.01f; s.comp = defaultCompositor();
    s.bg.kind = BgKind::Color; s.bg.color = 0x04101A; s.bg.color2 = 0x0B2333;
    ScreenItem fr; fr.name = "Frame"; fr.kind = ScreenItemKind::Panel; fr.x = 0.025f; fr.y = 0.035f; fr.w = 0.95f; fr.h = 0.93f; fr.filled = false; fr.frame = true; fr.corners = true; fr.rounding = 0.03f; fr.border = 1.5f; fr.col.accent = 0x3C8CA8; fr.col.picked = 0x8CE6FF;
    ScreenItem msg; msg.name = "Text pop-ups"; msg.kind = ScreenItemKind::Messages; msg.x = 0.06f; msg.y = 0.07f; msg.w = 0.88f; msg.h = 0.2f; msg.textSize = 0.07f; msg.font = 2; msg.align = 1; msg.valign = 1;
    msg.col.text = 0xD8EEF8; msg.col.accent = 0x6CF0FF; msg.col.fill = 0x061622; msg.col.fillAlpha = 0.75f;
    ScreenItem map; map.name = "Minimap"; map.kind = ScreenItemKind::Minimap; map.x = 0.06f; map.y = 0.3f; map.w = 0.88f; map.h = 0.62f; map.mapRange = 26; map.mapTilt = 70;
    ScreenItem lbl; lbl.name = "Map label"; lbl.kind = ScreenItemKind::Text; lbl.text = "AREA MAP"; lbl.x = 0.06f; lbl.y = 0.3f; lbl.w = 0.4f; lbl.h = 0.06f; lbl.textSize = 0.045f; lbl.font = 1; lbl.align = 0; lbl.col.text = 0x6CC8E0; lbl.alpha = 0.8f;
    s.items = { fr, msg, map, lbl };
    return s;
}
Screen presetEclipseIntro(const std::string& planet, const std::string& logo, const std::string& logo4, const std::string& logoSub) {
    const float BAR = 1.09375f, HIT = 52.5f;
    Screen s; s.name = "Eclipse intro"; s.role = ScreenRole::Intro; s.fadeIn = 0.01f;
    s.musicMode = 1; s.musicFade = 0; s.music.file = "music/MP4L-S-M-0-menu.wav";
    s.duration = HIT + 4 * BAR + 10.f; s.skippable = true; s.next = "Main menu";
    s.shakeAt = 48.1f; s.shakeTime = 4.4f; s.shakeAmount = 0.005f;   // (a low rumble before the choir)
    ScreenBg& b = s.bg; b.kind = BgKind::Space; b.planet = planet; b.planetSize = 0.62f; b.planetX = 0.5f; b.planetY = 1.02f; b.spin = 1.2f; b.axisTilt = 12;
    b.sunYaw = 179; b.sunPitch = 4; b.sunYaw2 = 145; b.sunPitch2 = 16; b.sunFrom = 21.85f; b.sunTime = 13.15f;   // behind it (a thin rim) -> round to the side (a crescent)
    b.stars = 0.35f; b.nebula = 0.12f; b.nebulaColor = 0x10203A;
    b.riseFrom = 17.5f; b.riseTime = 13.1f; b.riseStartY = 1.75f;   // it rises with the strings, until the 4-bar hit at 30.6 s
    auto text = [&](const char* name, const std::string& t, float y, float size, float at, float speed, float gone, uint32_t col) {
        ScreenItem i; i.name = name; i.kind = ScreenItemKind::Text; i.text = t; i.x = 0.1f; i.y = y; i.w = 0.8f; i.h = size * 1.6f; i.textSize = size; i.align = 1; i.font = 1;
        i.col.text = col; i.showAt = at; i.hideAt = gone; i.fade = 0.8f; i.fadeOut = 1.4f; i.typeSpeed = speed; i.weight = 0.1f; return i; };
    auto flare = [&](const char* name, float x, float y, float sz, const char* keys, const char* beats, float streak, uint32_t col) {
        ScreenItem f; f.name = name; f.kind = ScreenItemKind::Flare; f.x = x - sz / 2; f.y = y - sz / 2; f.w = sz; f.h = sz; f.flareKeys = keys; f.flareBeats = beats; f.flareStreak = streak; f.col.accent = col; return f; };
    auto picture = [&](const char* name, const std::string& file, float x, float y, float w, float h, float at, float fade) {
        ScreenItem p; p.name = name; p.kind = ScreenItemKind::Image; p.image = file; p.x = x; p.y = y; p.w = w; p.h = h; p.showAt = at; p.fade = fade; return p; };
    ScreenItem dust; dust.name = "Dust"; dust.kind = ScreenItemKind::Dust; dust.x = 0; dust.y = 0; dust.w = 1; dust.h = 1; dust.col.accent = 0xA8C4D8; dust.dustCount = 70; dust.dustSpeed = 0.006f;
    dust.alpha = 0.55f; dust.showAt = 0; dust.fade = 4;
    s.items.push_back(dust);
    // the opening: one far star, flickering on the quiet hits
    s.items.push_back(flare("Far star", 0.74f, 0.24f, 0.04f, "0:0 1.05:0.35 16.3:0.35 19:0", "1.05 2.9 4.0 5.15 6.95 8.7 13.05", 0.12f, 0xBFE4FF));
    // the sun behind the planet's rim: comes up with the planet, glints on the 4-bar hits, flickers in the dark part, dies, then bursts out on the choir
    s.items.push_back(flare("Sun", 0.5f, 0.42f, 0.06f, "26:0 30.6:0.5 35:0.85 39.35:0.6 44.8:0.35 48.1:0.12 51.9:0 52.45:0 52.5:3 54:1.2 58:0.7", "21.85 26.2 30.6 39.35 40.45 43.7 44.8", 0.9f, 0xBFE4FF));
    // something vast passes in front of the sun in the dark part
    ScreenItem sh; sh.name = "Leviathan"; sh.kind = ScreenItemKind::Shadow; sh.x = -0.15f; sh.y = 0.18f; sh.w = 1.3f; sh.h = 0.42f; sh.col.fill = 0x020306; sh.col.accent = 0x5E8FBF;
    sh.shadowFrom = 35.0f; sh.shadowTime = 16.0f; sh.shadowSeed = 7; sh.showAt = 34; sh.hideAt = HIT; sh.fade = 0.1f; sh.fadeOut = 0.05f;
    s.items.push_back(sh);
    // the credits, spelled out slowly in the opening, gone in the hush before the strings; a whisper of the name in the dark part
    s.items.push_back(text("Credit 1", "K I R U   P R E S E N T S", 0.44f, 0.026f, 8.7f, 9, 16.3f, 0xE6F2FA));
    s.items.push_back(text("Credit 2", "A   F A N   G A M E", 0.5f, 0.018f, 13.05f, 9, 16.3f, 0xA8C4D8));
    s.items.push_back(text("Credit 3", "based on NINTENDO", 0.535f, 0.014f, 14.2f, 0, 16.3f, 0x7E98AC));
    s.items.push_back(text("Whisper", "L E V I A T H A N", 0.72f, 0.02f, 43.7f, 5, 48.1f, 0x7E98AC));
    // the choir: the logo, its pieces a bar apart, "press start"
    float A = 16.f / 9;
    s.items.push_back(picture("Logo", logo, 0.16f, 0.26f, 0.5f, 0.5f * A / 3.49f, HIT, 1.4f));
    s.items.push_back(picture("Logo 4", logo4, 0.68f, 0.26f, 0.2f, 0.2f * A / 1.38f, HIT + BAR, 0.5f));
    s.items.push_back(picture("Logo subtitle", logoSub, 0.19f, 0.56f, 0.62f, 0.62f * A / 8.24f, HIT + 2 * BAR, 1.0f));
    s.items.back().inFx = 3; s.items.back().inFxTime = 1.2f;   // (scanned in)
    ScreenItem ps = text("Press start", "PRESS {START}", 0.82f, 0.022f, HIT + 4 * BAR, 0, 0, 0xE6F2FA); ps.fade = 1.4f; ps.pulse = 2.2f; s.items.push_back(ps);
    return s;
}
Screen presetPhazonIntro() {
    // 1 (0-16 s): a Phazon-blue glow fades in; code types in over it (dark letters, a cursor, made-up scanner lines), glitch streaks run across
    // 2 (16-25 s): ink blots bloom, deepen, a darkness swallows it all; the picture shakes
    // 3 (25.5-29.5 s): a corrupted planet burns in out of the black
    // 4 (30.5 s on): the title fades in, the subtitle scans in with glitches, "press start" breathes; it waits there for a key
    Screen s; s.name = "Phazon intro"; s.role = ScreenRole::Intro; s.fadeIn = 0.2f; s.next = ""; s.skippable = true;
    s.bg.kind = BgKind::Space; s.bg.planet = "Corrupted world"; s.bg.planetSize = 0.62f; s.bg.planetX = 0.5f; s.bg.planetY = 0.98f;
    s.bg.spin = 2.5f; s.bg.axisTilt = 18; s.bg.sunYaw = -35; s.bg.sunPitch = 28; s.bg.stars = 0.55f; s.bg.nebula = 0.3f; s.bg.nebulaColor = 0x081A4A;
    const uint32_t INK = 0x041640, DIM = 0x0A3480;
    auto code = [&](const char* name, const char* t, float x, float y, float w, float size, float at, float speed, float weight) {
        ScreenItem i = text(name, t, x, y, w, size * 1.4f, size, 0); i.col.text = INK; i.col.dim = DIM; i.font = 1; i.weight = weight;
        i.showAt = at; i.fade = 0.05f; i.typeSpeed = speed; i.cursor = true; i.code = true; i.hideAt = 25.0f; i.fadeOut = 0.4f; s.items.push_back(i);
    };
    code("Kiru presents", "KIRU PRESENTS", 0.24f, 0.36f, 0.6f, 0.042f, 3.0f, 12, 0.5f);
    code("A fan game", "A FAN GAME", 0.24f, 0.43f, 0.6f, 0.036f, 6.2f, 12, 0.4f);
    { ScreenItem n = text("Based on", "based on NINTENDO", 0.52f, 0.475f, 0.3f, 0.026f, 0.017f, 0); n.col.text = DIM; n.font = 1; n.weight = 0.3f;
      n.showAt = 8.6f; n.fade = 0.05f; n.typeSpeed = 20; n.hideAt = 25.0f; n.fadeOut = 0.4f; s.items.push_back(n); }
    code("Metroid Prime 4", "METROID PRIME 4", 0.24f, 0.52f, 0.6f, 0.046f, 10.4f, 11, 0.6f);
    code("Leviathan", "LEVIATHAN", 0.3f, 0.595f, 0.6f, 0.058f, 13.6f, 9, 0.75f);
    // the title: three pictures in the "screens" folder, put back together where they sat in the whole logo (a picture that isn't there yet: its text instead)
    auto logo = [&](const char* name, const char* file, const char* stand, float x, float y, float w, float h, float at, int fx, float fxTime, uint32_t textCol, uint32_t accent, float size) {
        ScreenItem i; i.name = name; i.kind = ScreenItemKind::Image; i.image = file; i.text = stand; i.x = x; i.y = y; i.w = w; i.h = h;
        i.textSize = size; i.font = 1; i.weight = 0.8f; i.sharp = true; i.col.text = textCol; i.col.accent = accent; i.showAt = at; i.fade = fx ? 0.05f : 1.6f; i.inFx = fx; i.inFxTime = fxTime;
        s.items.push_back(i);
    };
    logo("Logo: Metroid Prime", "MPL_logo_metroid_prime.png", "METROID PRIME", 0.109f, 0.100f, 0.591f, 0.301f, 30.5f, 0, 0.9f, 0xE8F3FF, 0x9FD0FF, 0.075f);
    logo("Logo: 4", "MPL_logo_4.png", "4", 0.665f, 0.096f, 0.230f, 0.295f, 31.8f, 2, 0.9f, 0x5AB4FF, 0x9FD0FF, 0.2f);
    logo("Logo: Leviathan", "MPL_logo_leviathan.png", "L E V I A T H A N", 0.102f, 0.373f, 0.799f, 0.172f, 32.8f, 1, 1.4f, 0xA070FF, 0xE0C8FF, 0.05f);
    { ScreenItem t = text("Press start", "PRESS {START} TO START", 0.2f, 0.85f, 0.6f, 0.04f, 0.022f, 1); t.col.text = 0xA8D8FF; t.font = 1; t.weight = 0.3f;
      t.showAt = 35.0f; t.fade = 1.0f; t.pulse = 2.2f; s.items.push_back(t); }
    s.duration = 35.6f; s.pressStart = true; s.next = "Files";   // (then the save files)
    s.out.kind = TransKind::Dissolve; s.out.time = 1.6f; s.out.color = 0x2E78FF; s.out.ease = 3;   // (pressing start: it burns away)
    s.shakeAt = 20.5f; s.shakeTime = 4.5f; s.shakeAmount = 0.014f;
    // the pictures: background -> burn in -> the glow -> the items over it -> glitches -> the ink -> glare -> vignette -> out
    s.comp = Compositor{};
    int bg = s.comp.add(NodeType::Background, 40, 60), ui = s.comp.add(NodeType::UI, 40, 260), burn = s.comp.add(NodeType::BurnIn, 260, 60), glow = s.comp.add(NodeType::LensGlow, 480, 60);
    int over = s.comp.add(NodeType::AlphaOver, 700, 160), gl = s.comp.add(NodeType::Glitch, 920, 160), ink = s.comp.add(NodeType::InkSpread, 1140, 160);
    int glare = s.comp.add(NodeType::Glare, 1360, 160), vig = s.comp.add(NodeType::Vignette, 1580, 160), out = s.comp.add(NodeType::Output, 1800, 160);
    { CompNode& n = *s.comp.find(glow); n.p[0] = 0.5f; n.p[1] = 24.6f; n.p[2] = 2.0f; }
    { CompNode& n = *s.comp.find(gl); n.p[0] = 0.55f; n.p[1] = 2.5f; n.p[2] = 25.0f; }
    { CompNode& n = *s.comp.find(ink); n.p[0] = 16.0f; n.p[1] = 8.5f; n.p[2] = 25.2f; }
    { CompNode& n = *s.comp.find(burn); n.p[0] = 25.5f; n.p[1] = 4.0f; }
    { CompNode& n = *s.comp.find(glare); n.p[0] = 0.75f; n.p[1] = 0.8f; n.c[0] = 0x8CC8FF; }
    { CompNode& n = *s.comp.find(vig); n.p[0] = 0.6f; n.c[0] = 0x000208; }
    s.comp.connect(bg, burn, 0); s.comp.connect(burn, glow, 0); s.comp.connect(glow, over, 0); s.comp.connect(ui, over, 1); s.comp.connect(over, gl, 0);
    s.comp.connect(gl, ink, 0); s.comp.connect(ink, glare, 0); s.comp.connect(glare, vig, 0); s.comp.connect(vig, out, 0);
    return s;
}
// ------------------------------------------------------------------ the Corruption layout (like Metroid Prime 3's menus)
// The scan screens (main menu, files, a file's menu, codex): the planet seen as a scan - a negative, toned cyan to white - through a visor
// frame (double lines, notches, ticks, crosshairs), choices in [ brackets ] in boxes whose fill fades to the right, scan lines fanning out
// from the planet. The plate screens (extras, options, credits, the gallery): rings turning in the dark behind a metal frame with a title tab.
static const uint32_t CR_TEXT = 0xEAF6F8, CR_LINE = 0xD2F0F6, CR_FILL = 0x072029, CR_PICK = 0x2E9ED0, CR_DIM = 0x8CB4C0, CR_BEZEL = 0x12303A;
static const uint32_t CR_METAL = 0x2A3238, CR_MLINE = 0xC8D4DA, CR_MFILL = 0x0A1216;
static ScreenItem crFrame(const std::string& title, int style) {
    ScreenItem f; f.name = "Frame"; f.kind = ScreenItemKind::Frame; f.x = 0; f.y = 0; f.w = 1; f.h = 1; f.text = title; f.style = style; f.font = 1; f.weight = 0.1f;
    f.textSize = style ? 0.04f : 0.036f; f.col.text = CR_TEXT; f.col.accent = style ? CR_MLINE : CR_LINE; f.col.fill = style ? CR_METAL : CR_BEZEL; f.col.fillAlpha = style ? 1.f : 0.86f;
    f.col.dim = CR_DIM; f.col.picked = style ? 0x0C1418 : CR_PICK; f.rounding = 0; f.border = 2; return f;
}
static ScreenItem crButton(const std::string& label, ScreenAct a, float x, float y, float w, float h, bool plate = false) {
    ScreenItem b; b.name = label; b.kind = ScreenItemKind::Button; b.text = "[ " + label + " ]"; b.act = a; b.x = x; b.y = y; b.w = w; b.h = h;
    b.textSize = std::min(0.036f, h * 0.45f); b.align = 0; b.font = 1; b.weight = 0.1f; b.outline = 0.25f; b.outlineColor = 0x03121A;
    b.style = 1; b.filled = true; b.frame = true; b.rounding = 0; b.border = 1.5f; b.fillFade = plate ? 0.25f : 0.92f; b.pickFill = 0.5f;
    b.col.text = CR_TEXT; b.col.accent = plate ? CR_MLINE : CR_LINE; b.col.picked = CR_PICK; b.col.fill = plate ? CR_MFILL : CR_FILL; b.col.fillAlpha = plate ? 0.62f : 0.72f; b.col.dim = CR_DIM;
    return b;
}
static void crScan(Screen& s) {   // the planet as a scan: a negative, toned from deep teal to white, softened, grainy; the items over it; a little glare, faint lines, darker edges
    s.bg = ScreenBg{}; s.bg.kind = BgKind::Space; s.bg.planet = "Corrupted world"; s.bg.planetSize = 0.46f; s.bg.planetX = 0.66f; s.bg.planetY = 0.52f;
    s.bg.spin = 3; s.bg.axisTilt = 20; s.bg.sunYaw = -60; s.bg.sunPitch = 25; s.bg.stars = 0.3f; s.bg.nebula = 0.5f; s.bg.nebulaColor = 0x1A3A5A;
    s.comp = Compositor{};
    int bg = s.comp.add(NodeType::Background, 40, 60), ui = s.comp.add(NodeType::UI, 40, 260), inv = s.comp.add(NodeType::Invert, 260, 60), gm = s.comp.add(NodeType::Gradient, 480, 60);
    int bl = s.comp.add(NodeType::Blur, 700, 60), gr = s.comp.add(NodeType::Grain, 920, 60), over = s.comp.add(NodeType::AlphaOver, 1140, 160), gl = s.comp.add(NodeType::Glare, 1360, 160);
    int sl = s.comp.add(NodeType::Scanlines, 1580, 160), vig = s.comp.add(NodeType::Vignette, 1800, 160), out = s.comp.add(NodeType::Output, 2020, 160);
    { CompNode& n = *s.comp.find(gm); n.c[0] = 0x0B2633; n.c[1] = 0xE9FCFF; }
    s.comp.find(bl)->p[0] = 1.5f;
    { CompNode& n = *s.comp.find(gr); n.p[0] = 0.07f; n.p[1] = 1.5f; n.p[2] = 1; }
    { CompNode& n = *s.comp.find(gl); n.p[0] = 0.9f; n.p[1] = 0.45f; n.p[2] = 18; n.c[0] = 0xBFF4FF; }
    { CompNode& n = *s.comp.find(sl); n.p[0] = 0.05f; n.p[1] = 360; }
    { CompNode& n = *s.comp.find(vig); n.p[0] = 0.45f; n.p[1] = 0.8f; n.p[2] = 0.5f; }
    s.comp.connect(bg, inv, 0); s.comp.connect(inv, gm, 0); s.comp.connect(gm, bl, 0); s.comp.connect(bl, gr, 0); s.comp.connect(gr, over, 0); s.comp.connect(ui, over, 1);
    s.comp.connect(over, gl, 0); s.comp.connect(gl, sl, 0); s.comp.connect(sl, vig, 0); s.comp.connect(vig, out, 0);
}
static void crPlate(Screen& s, float rings = 1) {   // the dark behind a metal plate: rings turning in it (an item, under everything)
    s.bg = ScreenBg{}; s.bg.kind = BgKind::Color; s.bg.color = 0x1A2227; s.bg.color2 = 0x05080B;
    ScreenItem r; r.name = "Rings"; r.kind = ScreenItemKind::Rings; r.x = -0.1f; r.y = -0.32f; r.w = 1.2f; r.h = 1.56f; r.speed = 0.035f; r.alpha = rings;
    r.col.fill = 0x161E23; r.col.accent = 0x7E8E98; r.col.picked = 0xE6FAFF; r.col.dim = 0x2E3A42; s.items.push_back(r);
    s.comp = Compositor{};
    int bg = s.comp.add(NodeType::Background, 40, 60), ui = s.comp.add(NodeType::UI, 40, 260), over = s.comp.add(NodeType::AlphaOver, 300, 160), gl = s.comp.add(NodeType::Glare, 520, 160);
    int gr = s.comp.add(NodeType::Grain, 740, 160), vig = s.comp.add(NodeType::Vignette, 960, 160), out = s.comp.add(NodeType::Output, 1180, 160);
    { CompNode& n = *s.comp.find(gl); n.p[0] = 0.8f; n.p[1] = 0.6f; n.p[2] = 22; n.c[0] = 0xD8F6FF; }
    { CompNode& n = *s.comp.find(gr); n.p[0] = 0.05f; n.p[1] = 1.5f; n.p[2] = 1; }
    s.comp.find(vig)->p[0] = 0.5f;
    s.comp.connect(bg, over, 0); s.comp.connect(ui, over, 1); s.comp.connect(over, gl, 0); s.comp.connect(gl, gr, 0); s.comp.connect(gr, vig, 0); s.comp.connect(vig, out, 0);
}
static void crCommon(Screen& s, bool mainMenu) {   // how they come and go: a quick crossfade (the main menu takes the splash's own way out), the visor pointer
    s.pointer = true; s.fadeIn = mainMenu ? 0.15f : 0.35f;
    s.in = Transition{}; s.out = Transition{}; s.out.kind = TransKind::Crossfade; s.out.time = 0.3f;
    if (!mainMenu) { s.in.kind = TransKind::Crossfade; s.in.time = 0.3f; }
}
static Screen presetCorruption(ScreenRole r) {
    Screen s; s.role = r;
    const float L = 0.105f, W = 0.79f;   // the scan screens' boxes: inside the frame's inner lines
    switch (r) {
    case ScreenRole::MainMenu: {   // "Main Menu": play, options, extras; back to the title
        s.name = "Main menu"; crScan(s);
        s.items.push_back(crFrame("Main Menu", 0));
        ScreenItem t; t.name = "Scan lines"; t.kind = ScreenItemKind::TargetLines; t.x = 0.25f; t.y = 0.33f; t.w = 0.19f; t.h = 0.4f; t.slots = 7; t.showAt = 0.3f; t.fade = 0.2f;
        t.col.accent = 0x0E2630; t.col.picked = 0x0E2630; t.alpha = 0.85f; s.items.push_back(t);
        const char* lbl[] = { "Play Game", "Options", "Extras", "Back" }; ScreenAct act[] = { ScreenAct::Files, ScreenAct::Options, ScreenAct::GoTo, ScreenAct::Title };
        const float ys[] = { 0.215f, 0.31f, 0.405f, 0.6f };
        for (int i = 0; i < 4; i++) { ScreenItem b = crButton(lbl[i], act[i], L, ys[i], W, 0.08f); if (act[i] == ScreenAct::GoTo) b.target = "Extras"; b.showAt = 0.05f + i * 0.06f; b.fade = 0.25f; s.items.push_back(b); }
        break; }
    case ScreenRole::Files: {   // "Select File": the three files in rows like the buttons
        s.name = "Files"; crScan(s);
        s.items.push_back(crFrame("Select File", 0));
        ScreenItem f; f.name = "Save files"; f.kind = ScreenItemKind::SaveSlots; f.x = L; f.y = 0.205f; f.w = W; f.h = 0.5f; f.slots = 3; f.cards = 0; f.style = 1; f.fillFade = 0.85f; f.pickFill = 0.5f;
        f.textSize = 0.03f; f.font = 1; f.border = 1.5f; f.rounding = 0; f.outline = 0.25f; f.outlineColor = 0x03121A;
        f.col.text = CR_TEXT; f.col.accent = CR_LINE; f.col.picked = CR_PICK; f.col.fill = CR_FILL; f.col.fillAlpha = 0.72f; f.col.dim = 0xB8D6DE; s.items.push_back(f);
        s.items.push_back(crButton("Back", ScreenAct::Back, L, 0.74f, 0.24f, 0.075f));
        break; }
    case ScreenRole::FileMenu: {   // the picked file: play it, its codex, options; what is in it on the right
        s.name = "File menu"; crScan(s);
        s.items.push_back(crFrame("{file}", 0));
        const char* lbl[] = { "{fileaction}", "Codex", "Options", "Back" }; ScreenAct act[] = { ScreenAct::PlayFile, ScreenAct::Codex, ScreenAct::Options, ScreenAct::Back };
        const float ys[] = { 0.215f, 0.31f, 0.405f, 0.6f };
        for (int i = 0; i < 4; i++) { ScreenItem b = crButton(lbl[i], act[i], L, ys[i], 0.4f, 0.08f); if (i == 0) b.name = "Play"; b.showAt = 0.05f + i * 0.06f; b.fade = 0.25f; s.items.push_back(b); }
        ScreenItem p; p.name = "File"; p.kind = ScreenItemKind::Panel; p.x = 0.54f; p.y = 0.215f; p.w = 0.355f; p.h = 0.37f; p.rounding = 0; p.border = 1.5f; p.fillFade = 0.35f;
        p.col.fill = CR_FILL; p.col.fillAlpha = 0.78f; p.col.accent = CR_LINE; p.showAt = 0.2f; p.inFx = 3; p.inFxTime = 0.4f; s.items.push_back(p);
        ScreenItem it = text("File info", "{fileinfo}", 0.56f, 0.235f, 0.315f, 0.33f, 0.025f, 0); it.col.text = CR_TEXT; it.font = 2; it.valign = 0; it.typeSpeed = 90; it.showAt = 0.45f;
        it.outline = 0.2f; it.outlineColor = 0x03121A; s.items.push_back(it);
        break; }
    case ScreenRole::Codex: {   // the scans: a list on the left, the picked one's text on the right
        s.name = "Codex"; crScan(s);
        s.items.push_back(crFrame("Codex", 0));
        ScreenItem l; l.name = "Scans"; l.kind = ScreenItemKind::ScanList; l.x = L; l.y = 0.2f; l.w = W; l.h = 0.55f; l.textSize = 0.024f; l.font = 1;
        l.col.text = CR_TEXT; l.col.accent = CR_LINE; l.col.dim = CR_DIM; l.col.picked = 0xFFFFFF; l.col.fill = CR_FILL; l.col.fillAlpha = 0.8f; s.items.push_back(l);
        s.items.push_back(crButton("Back", ScreenAct::Back, L, 0.775f, 0.24f, 0.075f));
        break; }
    case ScreenRole::Options: {   // on a metal plate over the rings
        s.name = "Options"; crPlate(s);
        s.items.push_back(crFrame("Options", 1));
        ScreenItem o; o.name = "Options"; o.kind = ScreenItemKind::Options; o.x = 0.05f; o.y = 0.17f; o.w = 0.9f; o.h = 0.65f; o.textSize = 0.028f; o.font = 1;
        o.col.text = CR_TEXT; o.col.accent = CR_PICK; o.col.picked = 0xFFFFFF; o.col.dim = 0x8A9CA6; s.items.push_back(o);
        s.items.push_back(crButton("Back", ScreenAct::Back, 0.05f, 0.85f, 0.2f, 0.075f, true));
        break; }
    case ScreenRole::Credits: {   // the roll on a metal plate, the rings dim behind
        s.name = "Credits"; crPlate(s, 0.6f);
        s.items.push_back(crFrame("Credits", 1));
        ScreenItem c; c.name = "Credits roll"; c.kind = ScreenItemKind::Credits; c.x = 0.25f; c.y = 0.16f; c.w = 0.5f; c.h = 0.66f; c.textSize = 0.031f; c.font = 2;
        c.text = "# {game}\n\n# Made by\nYou\n\n# Made with\nPRIMEngine\n\n\nTHANK YOU FOR PLAYING"; c.col.text = CR_TEXT; c.col.accent = CR_PICK; s.items.push_back(c);
        s.items.push_back(crButton("Back", ScreenAct::Back, 0.05f, 0.85f, 0.2f, 0.075f, true));
        break; }
    default: return presetScreen(r);
    }
    crCommon(s, r == ScreenRole::MainMenu);
    return s;
}
static Screen crExtras() {   // "Extras": a row each, across the plate (like the galleries and the rest in Metroid Prime 3)
    Screen s; s.name = "Extras"; crPlate(s);
    s.items.push_back(crFrame("Extras", 1));
    const char* lbl[] = { "Concept Gallery", "Credits", "Back" }; ScreenAct act[] = { ScreenAct::GoTo, ScreenAct::Credits, ScreenAct::Back };
    const float ys[] = { 0.17f, 0.295f, 0.795f };
    for (int i = 0; i < 3; i++) { ScreenItem b = crButton(lbl[i], act[i], 0.035f, ys[i], 0.93f, 0.095f, true); if (i == 0) b.target = "Concept Gallery"; b.showAt = 0.05f + i * 0.06f; b.fade = 0.25f; s.items.push_back(b); }
    crCommon(s, false);
    return s;
}
static Screen crGallery() {   // "Concept Gallery": the pictures in screens/gallery, one at a time
    Screen s; s.name = "Concept Gallery"; crPlate(s, 0.5f);
    s.items.push_back(crFrame("Concept Gallery", 1));
    ScreenItem g; g.name = "Gallery"; g.kind = ScreenItemKind::Gallery; g.image = "gallery"; g.x = 0.05f; g.y = 0.15f; g.w = 0.9f; g.h = 0.67f; g.textSize = 0.026f; g.font = 1;
    g.col.text = CR_TEXT; g.col.accent = CR_MLINE; g.col.picked = CR_PICK; g.col.dim = 0x8A9CA6; g.col.fill = CR_MFILL; g.col.fillAlpha = 0.7f; s.items.push_back(g);
    s.items.push_back(crButton("Back", ScreenAct::Back, 0.05f, 0.85f, 0.2f, 0.075f, true));
    crCommon(s, false);
    return s;
}
// ---- the Terminal layout: a glitch-typed intro over black, the planet with its Phazon glow and the title through a faint CRT, start dives into the glow;
// then menus on a terminal - a drifting grid with technical drawings, mono letters, blue Phazon accents, panels drawing in line by line as it boots
static const uint32_t TM_TEXT = 0xF2F8FD, TM_ACC = 0x3A8CFF, TM_PICK = 0xC8EEFF, TM_DIM = 0xB4D3EA, TM_FILL = 0x06101C, TM_WHITE = 0xE8ECEF, TM_REQ = 0x8FD4FF;
static void tmCrt(Screen& s, float scan, float grain, float glitch, float bulge, float vignette = 0.55f) {   // the faint CRT: glare, colour fringes, scanlines, grain, a little row-glitching, a slight bulge, darker edges
    s.comp = Compositor{};
    int bg = s.comp.add(NodeType::Background, 40, 60), ui = s.comp.add(NodeType::UI, 40, 260), over = s.comp.add(NodeType::AlphaOver, 300, 160);
    int gl = s.comp.add(NodeType::Glare, 520, 160), ch = s.comp.add(NodeType::Chromatic, 740, 160), sl = s.comp.add(NodeType::Scanlines, 960, 160), gr = s.comp.add(NodeType::Grain, 1180, 160);
    int gt = s.comp.add(NodeType::Glitch, 1400, 160), ld = s.comp.add(NodeType::LensDistort, 1620, 160), vig = s.comp.add(NodeType::Vignette, 1840, 160), out = s.comp.add(NodeType::Output, 2060, 160);
    { CompNode& n = *s.comp.find(gl); n.p[0] = 0.7f; n.p[1] = 0.7f; n.p[2] = 26; n.c[0] = 0xBFE0FF; }
    s.comp.find(ch)->p[0] = 1.2f;
    { CompNode& n = *s.comp.find(sl); n.p[0] = scan; n.p[1] = 360; n.p[2] = 6; }
    { CompNode& n = *s.comp.find(gr); n.p[0] = grain; n.p[1] = 1.5f; n.p[2] = 1; }
    { CompNode& n = *s.comp.find(gt); n.p[0] = glitch; n.p[1] = 0; n.p[2] = 0; n.p[3] = 64; n.p[4] = 10; n.p[5] = 5; n.c[0] = 0x6FB4FF; n.mute = glitch <= 0; }
    s.comp.find(ld)->p[0] = bulge; s.comp.find(ld)->mute = bulge <= 0;
    { CompNode& n = *s.comp.find(vig); n.p[0] = vignette; n.p[1] = 0.8f; n.p[2] = 0.5f; }
    s.comp.connect(bg, over, 0); s.comp.connect(ui, over, 1); s.comp.connect(over, gl, 0); s.comp.connect(gl, ch, 0); s.comp.connect(ch, sl, 0); s.comp.connect(sl, gr, 0);
    s.comp.connect(gr, gt, 0); s.comp.connect(gt, ld, 0); s.comp.connect(ld, vig, 0); s.comp.connect(vig, out, 0);
}
static ScreenItem tmText(const std::string& name, const std::string& t, float x, float y, float w, float h, float size, int align, uint32_t col) {
    ScreenItem i = text(name, t, x, y, w, h, size, align); i.font = 3; i.col.text = col; return i;
}
static ScreenItem tmPanel(const std::string& name, float x, float y, float w, float h, float at) {   // a terminal panel: dark, a thin blue line, bracket corners, drawn in by a scan line
    ScreenItem p; p.name = name; p.kind = ScreenItemKind::Panel; p.x = x; p.y = y; p.w = w; p.h = h; p.rounding = 0; p.border = 1.5f; p.corners = true; p.fillFade = 0.25f;
    p.col.fill = 0x0B1A2C; p.col.fillAlpha = 0.72f; p.col.accent = TM_ACC; p.col.picked = TM_PICK; p.showAt = at; p.inFx = 3; p.inFxTime = 0.45f; return p;
}
static ScreenItem tmButton(const std::string& label, ScreenAct a, float x, float y, float w, float h, float at) {
    ScreenItem b; b.name = label; b.kind = ScreenItemKind::Button; b.text = label; b.act = a; b.x = x; b.y = y; b.w = w; b.h = h;
    b.textSize = std::min(0.042f, h * 0.52f); b.align = 0; b.font = 3; b.style = 0; b.filled = true; b.frame = false; b.corners = true; b.rounding = 0; b.border = 1.5f;
    b.fillFade = 0.7f; b.pickFill = 1.0f;   // (picked: a solid lit bar with a soft glow, its letters dark on it)
    b.col.text = TM_TEXT; b.col.accent = 0x5AA8FF; b.col.picked = 0x02101E; b.col.fill = TM_FILL; b.col.fillAlpha = 0.5f; b.col.dim = TM_DIM;
    b.showAt = at; b.fade = 0.2f; return b;
}
static void tmBase(Screen& s, const std::string& title, bool hints = true) {   // every terminal screen: the dark, the grid, a title bar typed in with its code, the hints along the bottom
    s.bg = ScreenBg{}; s.bg.kind = BgKind::Color; s.bg.color = 0x0C2036; s.bg.color2 = 0x03080F;
    ScreenItem g; g.name = "Grid"; g.kind = ScreenItemKind::Grid; g.x = 0; g.y = 0; g.w = 1; g.h = 1; g.col.accent = TM_ACC; g.col.dim = TM_DIM; g.gridCells = 22; g.gridSchem = 0.6f;
    g.gridSeed = 1 + (int)(title.size() * 37 % 97); g.showAt = 0; g.fade = 0.6f; s.items.push_back(g);
    s.items.push_back(tmPanel("Title bar", 0.04f, 0.05f, 0.92f, 0.075f, 0.05f));
    ScreenItem h = tmText("Title", title, 0.06f, 0.055f, 0.6f, 0.065f, 0.038f, 0, TM_PICK); h.showAt = 0.25f; h.fade = 0.05f; h.typeSpeed = 40; h.code = true; h.cursor = true; s.items.push_back(h);
    ScreenItem st = tmText("Status", "SYS ONLINE  //  PHAZON SIGNAL: TRACE", 0.4f, 0.055f, 0.54f, 0.065f, 0.025f, 2, TM_DIM); st.showAt = 0.5f; st.inFx = 4; st.inFxTime = 0.6f; st.fade = 0.05f; s.items.push_back(st);
    if (hints) { ScreenItem k = tmText("Hints", "{START}: SELECT     ESC: BACK", 0.06f, 0.895f, 0.88f, 0.055f, 0.031f, 0, TM_DIM); k.showAt = 0.6f; k.fade = 0.3f; s.items.push_back(k); }
    tmCrt(s, 0.06f, 0.035f, 0.0f, 0.03f, 0.22f);   // (light scanlines, edges barely darkened: the hints and status stay readable, also in VR)
    s.fadeIn = 0.2f; s.in = Transition{}; s.out = Transition{}; s.in.kind = TransKind::Crossfade; s.in.time = 0.25f; s.out.kind = TransKind::Crossfade; s.out.time = 0.25f;
    s.pointer = true;
}
static void tmTitleIntro(Screen& s) {   // the intro: the typed lines over black, then the planet, the title, press start (and the dive on start)
    s.name = "Title"; s.role = ScreenRole::Intro; s.fadeIn = 0.01f; s.skippable = true; s.pressStart = true; s.useStack = false; s.stack.clear(); s.items.clear();
    s.bg = ScreenBg{}; s.bg.kind = BgKind::Space; s.bg.planet = "Veyra"; s.bg.planetSize = 0.24f; s.bg.planetX = 0.5f; s.bg.planetY = 0.645f; s.bg.spin = 0.5f; s.bg.axisTilt = 18;
    s.bg.sunYaw = -70; s.bg.sunPitch = 18; s.bg.stars = 0.55f; s.bg.nebula = 0.35f; s.bg.nebulaColor = 0x0E2050;
    // the typed lines: ~95 ms a letter, held 1.6 s, scrambling away over 0.35 s, 0.5 s of black between; rougher each line
    struct L { const char* t; float size; uint32_t col; float rough; };
    const L lines[] = { { "KIRU PRESENTS", 0.036f, TM_WHITE, 0.35f }, { "A FAN GAME BASED ON NINTENDO'S METROID", 0.03f, TM_WHITE, 0.45f },
                        { "METROID PRIME 4", 0.04f, TM_WHITE, 0.6f }, { "REQUIEM", 0.075f, TM_REQ, 0.85f } };
    float t = 0.8f;
    for (const L& l : lines) {
        size_t n = 0; for (const char* c = l.t; *c; c++) if (((unsigned char)*c & 0xC0) != 0x80) n++;
        float typed = n / 10.5f, out = &l == &lines[3] ? 0.5f : 0.35f;
        ScreenItem i = tmText(l.t, l.t, 0.05f, 0.45f, 0.9f, 0.1f, l.size, 1, l.col); i.inFx = 5; i.inFxTime = l.rough; i.typeSpeed = 10.5f;
        i.showAt = t; i.fade = 0.02f; i.hideAt = t + typed + 1.6f + out; i.fadeOut = out; if (&l == &lines[3]) i.weight = 0.2f; s.items.insert(s.items.begin() + (s.items.empty() ? 0 : s.items.size()), i);
        t = i.hideAt + 0.5f;
    }
    // black over the planet until the words are done, then it fades away (the planet appears first)
    ScreenItem k; k.name = "Black"; k.kind = ScreenItemKind::Panel; k.x = -0.05f; k.y = -0.05f; k.w = 1.1f; k.h = 1.1f; k.frame = false; k.rounding = 0; k.col.fill = 0x000000; k.col.fillAlpha = 1;
    k.showAt = 0; k.fade = 0.01f; k.hideAt = t + 2.2f; k.fadeOut = 2.2f; s.items.insert(s.items.begin(), k);
    float title = t + 2.0f;
    // the logo: two pictures in the screens folder (logo_top.png: METROID PRIME 4, logo_bottom.png: REQUIEM; a soft glow behind them is part of the
    // picture); not there: their words stand in
    const float A = 16.f / 9;
    ScreenItem m; m.name = "Logo"; m.kind = ScreenItemKind::Image; m.image = "logo_top.png"; m.text = "METROID PRIME 4"; m.font = 1; m.weight = 0.35f; m.textSize = 0.06f; m.col.text = 0xE8F2FA;
    m.x = 0.28f; m.w = 0.44f; m.h = m.w * A / 3.114f; m.y = 0.03f; m.showAt = title; m.fade = 1.2f; m.inFx = 1; m.inFxTime = 1.0f; s.items.push_back(m);
    ScreenItem r; r.name = "Logo subtitle"; r.kind = ScreenItemKind::Image; r.image = "logo_bottom.png"; r.text = "REQUIEM"; r.font = 3; r.textSize = 0.05f; r.col.text = TM_REQ;
    r.x = 0.3f; r.w = 0.4f; r.h = r.w * A / 7.149f; r.y = m.y + m.h - 0.005f; r.showAt = title + 0.9f; r.fade = 0.3f; r.inFx = 2; r.inFxTime = 0.8f; s.items.push_back(r);
    ScreenItem p = tmText("Press start", "PRESS START", 0.2f, 0.895f, 0.6f, 0.065f, 0.036f, 1, 0xF4FAFF); p.weight = 0.3f; p.showAt = title + 2.2f; p.fade = 0.8f; p.pulse = 2.2f; s.items.push_back(p);
    s.duration = title + 2.4f;
    tmCrt(s, 0.12f, 0.05f, 0.12f, 0.f);   // (no bulge: diving in, the picture's edges would smear)
    s.in = Transition{}; s.out = Transition{};
    s.dive = 1.6f; s.diveX = 0.47f; s.diveY = 0.54f; s.diveZoom = 18;   // (start: into a glowing patch up-left of its middle)
}
static Screen presetTerminal(ScreenRole r) {
    Screen s; s.role = r;
    const float L = 0.06f;
    switch (r) {
    case ScreenRole::Intro: tmTitleIntro(s); return s;
    case ScreenRole::MainMenu: {   // the list on the left, the files on the right
        s.name = "Main menu"; tmBase(s, "MAIN MENU");
        s.items.push_back(tmPanel("Menu", L - 0.015f, 0.17f, 0.34f, 0.68f, 0.15f));
        const char* lbl[] = { "PLAY", "OPTIONS", "EXTRAS", "BACK" }; ScreenAct act[] = { ScreenAct::Files, ScreenAct::Options, ScreenAct::GoTo, ScreenAct::Title };
        const float ys[] = { 0.2f, 0.295f, 0.39f, 0.74f };
        for (int i = 0; i < 4; i++) { ScreenItem b = tmButton(lbl[i], act[i], L, ys[i], 0.3f, 0.08f, 0.45f + i * 0.08f); if (act[i] == ScreenAct::GoTo) b.target = "Extras"; s.items.push_back(b); }
        s.items.push_back(tmPanel("Files panel", 0.42f, 0.17f, 0.54f, 0.68f, 0.3f));
        ScreenItem fh = tmText("Files heading", "FILES", 0.445f, 0.18f, 0.3f, 0.045f, 0.03f, 0, TM_DIM); fh.showAt = 0.55f; fh.fade = 0.05f; fh.typeSpeed = 30; s.items.push_back(fh);
        ScreenItem f; f.name = "Save files"; f.kind = ScreenItemKind::SaveSlots; f.x = 0.445f; f.y = 0.24f; f.w = 0.49f; f.h = 0.56f; f.slots = 3; f.cards = 0; f.style = 0; f.fillFade = 0.6f; f.pickFill = 0.45f;
        f.textSize = 0.032f; f.font = 3; f.border = 1.5f; f.rounding = 0; f.corners = true; f.showAt = 0.6f; f.fade = 0.3f; f.pickFill = 0.7f;
        f.col.text = TM_TEXT; f.col.accent = TM_ACC; f.col.picked = TM_PICK; f.col.fill = TM_FILL; f.col.fillAlpha = 0.6f; f.col.dim = TM_DIM; s.items.push_back(f);
        s.in.kind = TransKind::Static; s.in.time = 0.7f;   // (from the dive: a burst of static)
        return s; }
    case ScreenRole::Files: {
        s.name = "Files"; tmBase(s, "SELECT FILE");
        s.items.push_back(tmPanel("Files panel", L - 0.015f, 0.17f, 0.9f, 0.6f, 0.15f));
        ScreenItem f; f.name = "Save files"; f.kind = ScreenItemKind::SaveSlots; f.x = L; f.y = 0.2f; f.w = 0.87f; f.h = 0.54f; f.slots = 3; f.cards = 0; f.style = 0; f.fillFade = 0.6f; f.pickFill = 0.45f;
        f.textSize = 0.036f; f.font = 3; f.border = 1.5f; f.rounding = 0; f.corners = true; f.showAt = 0.35f; f.fade = 0.3f; f.pickFill = 0.7f;
        f.col.text = TM_TEXT; f.col.accent = TM_ACC; f.col.picked = TM_PICK; f.col.fill = TM_FILL; f.col.fillAlpha = 0.6f; f.col.dim = TM_DIM; s.items.push_back(f);
        s.items.push_back(tmButton("BACK", ScreenAct::Back, L, 0.8f, 0.22f, 0.065f, 0.5f));
        return s; }
    case ScreenRole::FileMenu: {
        s.name = "File menu"; tmBase(s, "{FILE}");
        s.items.push_back(tmPanel("Menu", L - 0.015f, 0.17f, 0.34f, 0.68f, 0.15f));
        const char* lbl[] = { "{FILEACTION}", "CODEX", "OPTIONS", "BACK" }; ScreenAct act[] = { ScreenAct::PlayFile, ScreenAct::Codex, ScreenAct::Options, ScreenAct::Back };
        const float ys[] = { 0.2f, 0.295f, 0.39f, 0.74f };
        for (int i = 0; i < 4; i++) { ScreenItem b = tmButton(lbl[i], act[i], L, ys[i], 0.3f, 0.08f, 0.4f + i * 0.08f); if (i == 0) b.name = "Play"; s.items.push_back(b); }
        s.items.push_back(tmPanel("File panel", 0.42f, 0.17f, 0.54f, 0.68f, 0.3f));
        ScreenItem it = tmText("File info", "{fileinfo}", 0.445f, 0.2f, 0.49f, 0.6f, 0.03f, 0, TM_TEXT); it.valign = 0; it.typeSpeed = 90; it.showAt = 0.6f; it.fade = 0.05f; s.items.push_back(it);
        return s; }
    case ScreenRole::Codex: {
        s.name = "Codex"; tmBase(s, "CODEX");
        ScreenItem l; l.name = "Scans"; l.kind = ScreenItemKind::ScanList; l.x = L; l.y = 0.17f; l.w = 0.88f; l.h = 0.66f; l.textSize = 0.028f; l.font = 3; l.showAt = 0.3f; l.fade = 0.3f;
        l.col.text = TM_TEXT; l.col.accent = TM_ACC; l.col.dim = TM_DIM; l.col.picked = TM_PICK; l.col.fill = TM_FILL; l.col.fillAlpha = 0.75f; s.items.push_back(l);
        s.items.push_back(tmButton("BACK", ScreenAct::Back, L, 0.85f, 0.22f, 0.05f, 0.5f));
        return s; }
    case ScreenRole::Options: {
        s.name = "Options"; tmBase(s, "OPTIONS");
        s.items.push_back(tmPanel("Options panel", L - 0.015f, 0.16f, 0.9f, 0.68f, 0.15f));
        ScreenItem o; o.name = "Options"; o.kind = ScreenItemKind::Options; o.x = L; o.y = 0.18f; o.w = 0.87f; o.h = 0.64f; o.textSize = 0.03f; o.font = 3; o.showAt = 0.35f; o.fade = 0.3f;
        o.col.text = TM_TEXT; o.col.accent = TM_ACC; o.col.picked = TM_PICK; o.col.dim = TM_DIM; s.items.push_back(o);
        s.items.push_back(tmButton("BACK", ScreenAct::Back, L, 0.85f, 0.22f, 0.05f, 0.5f));
        return s; }
    case ScreenRole::Credits: {
        s.name = "Credits"; tmBase(s, "CREDITS");
        ScreenItem c; c.name = "Credits roll"; c.kind = ScreenItemKind::Credits; c.x = 0.25f; c.y = 0.16f; c.w = 0.5f; c.h = 0.68f; c.textSize = 0.032f; c.font = 3;
        c.text = "# {game}\n\n# Made by\nYou\n\n# Made with\nPRIMEngine\n\n\nTHANK YOU FOR PLAYING"; c.col.text = TM_TEXT; c.col.accent = TM_PICK; s.items.push_back(c);
        s.items.push_back(tmButton("BACK", ScreenAct::Back, L, 0.85f, 0.22f, 0.05f, 0.5f));
        return s; }
    default: return presetScreen(r);
    }
}
static Screen tmExtras() {
    Screen s; s.name = "Extras"; tmBase(s, "EXTRAS");
    s.items.push_back(tmPanel("Menu", 0.045f, 0.17f, 0.34f, 0.68f, 0.15f));
    const char* lbl[] = { "CONCEPT GALLERY", "CREDITS", "BACK" }; ScreenAct act[] = { ScreenAct::GoTo, ScreenAct::Credits, ScreenAct::Back };
    const float ys[] = { 0.2f, 0.295f, 0.74f };
    for (int i = 0; i < 3; i++) { ScreenItem b = tmButton(lbl[i], act[i], 0.06f, ys[i], 0.3f, 0.08f, 0.4f + i * 0.08f); if (i == 0) b.target = "Concept Gallery"; s.items.push_back(b); }
    return s;
}
static Screen tmGallery() {
    Screen s; s.name = "Concept Gallery"; tmBase(s, "CONCEPT GALLERY");
    ScreenItem g; g.name = "Gallery"; g.kind = ScreenItemKind::Gallery; g.image = "gallery"; g.x = 0.06f; g.y = 0.16f; g.w = 0.88f; g.h = 0.67f; g.textSize = 0.028f; g.font = 3; g.showAt = 0.3f; g.fade = 0.3f;
    g.col.text = TM_TEXT; g.col.accent = TM_ACC; g.col.picked = TM_PICK; g.col.dim = TM_DIM; g.col.fill = TM_FILL; g.col.fillAlpha = 0.7f; s.items.push_back(g);
    s.items.push_back(tmButton("BACK", ScreenAct::Back, 0.06f, 0.85f, 0.22f, 0.05f, 0.5f));
    return s;
}
const char* screenLayoutName(ScreenLayout l) { static const char* n[] = { "Visor (PRIMEngine's own)", "Corruption (like Metroid Prime 3)", "Terminal (typed intro, planet dive, terminal menus)" }; int i = (int)l; return i >= 0 && i < (int)ScreenLayout::COUNT ? n[i] : "?"; }
std::vector<ScreenRole> layoutRoles(ScreenLayout l) {
    std::vector<ScreenRole> r{ ScreenRole::MainMenu, ScreenRole::Files, ScreenRole::FileMenu, ScreenRole::Codex, ScreenRole::Options, ScreenRole::Credits };
    if (l == ScreenLayout::Terminal) r.insert(r.begin(), ScreenRole::Intro);   // (the Terminal brings its intro and title too)
    return r;
}
std::vector<Screen> layoutOwnScreens(ScreenLayout l) { if (l == ScreenLayout::Corruption) return { crExtras(), crGallery() }; if (l == ScreenLayout::Terminal) return { tmExtras(), tmGallery() }; return {}; }
Screen presetScreen(ScreenRole r, ScreenLayout l) { return l == ScreenLayout::Corruption ? presetCorruption(r) : l == ScreenLayout::Terminal ? presetTerminal(r) : presetScreen(r); }
int applyLayout(ScreenSet& set, ScreenLayout l) {
    int n = 0;
    auto adopt = [](Screen& dst, const Screen& p) {   // the layout's look; its name (buttons lead there by name), role, music and sounds stay
        std::string name = dst.name; ScreenRole role = dst.role; UiSounds snd = dst.sounds; int mm = dst.musicMode; SoundUse mu = dst.music; float mf = dst.musicFade;
        dst = p; dst.name = name; dst.role = role; dst.sounds = snd; dst.musicMode = mm; dst.music = mu; dst.musicFade = mf;
    };
    for (const Screen& p : layoutOwnScreens(l)) { int i = set.find(p.name); if (i >= 0) adopt(set.screens[i], p); else set.screens.push_back(p); n++; }
    for (ScreenRole r : layoutRoles(l)) {
        Screen p = presetScreen(r, l); int i = set.byRole(r);
        if (i >= 0) adopt(set.screens[i], p);
        else { std::string base = p.name; int k = 2; while (set.find(p.name) >= 0) p.name = base + " " + std::to_string(k++); set.screens.push_back(p); }
        n++;
    }
    int sp = set.byRole(ScreenRole::Intro), mm = set.byRole(ScreenRole::MainMenu);   // the splash goes on to the main menu (not straight to the files)
    if (sp >= 0 && mm >= 0) {
        Screen& s = set.screens[sp]; int nx = s.next.empty() ? -1 : set.find(s.next);
        if (nx < 0 || set.screens[nx].role == ScreenRole::Files || set.screens[nx].role == ScreenRole::MainMenu) s.next = set.screens[mm].name;
    }
    return n;
}
ScreenSet defaultScreens() {
    ScreenSet s;
    for (ScreenRole r : { ScreenRole::MainMenu, ScreenRole::Files, ScreenRole::Options, ScreenRole::Death, ScreenRole::Credits }) s.screens.push_back(presetScreen(r));
    s.screens.push_back(presetScreen(ScreenRole::Intro)); s.screens.push_back(storyScreen());   // a splash before the main menu; the story after picking an empty file
    s.screens.push_back(presetScreen(ScreenRole::ItemGet));   // the item pop-up
    s.screens.push_back(presetScreen(ScreenRole::GameSaved)); // after a Save Station
    return s;
}
int ScreenSet::find(const std::string& name) const { for (int i = 0; i < (int)screens.size(); i++) if (screens[i].name == name) return i; return -1; }
int ScreenSet::byRole(ScreenRole r) const { for (int i = 0; i < (int)screens.size(); i++) if (screens[i].role == r) return i; return -1; }

// ------------------------------------------------------------------ timing
const char* stepKindName(StepKind k) {
    static const char* n[] = { "Picture", "Text", "Wait", "Sound", "Clear" };
    int i = (int)k; return i >= 0 && i < (int)StepKind::COUNT ? n[i] : "?";
}
StackBuild buildStack(const std::vector<StackStep>& steps) {
    StackBuild b; float t = 0.4f; int pic = -1, txt = -1; std::vector<int> kept;   // kept: texts staying along with the newest one
    auto letters = [](const std::string& s) { size_t n = 0; for (unsigned char c : s) if ((c & 0xC0) != 0x80) n++; return n; };
    auto fadeAway = [&](int& i, float at, float over) { if (i < 0) return; b.items[i].hideAt = at + over; b.items[i].fadeOut = over; i = -1; };
    auto textsAway = [&](float at, float over) { for (int k : kept) { int j = k; fadeAway(j, at, over); } kept.clear(); fadeAway(txt, at, over); };
    for (size_t k = 0; k < steps.size(); k++) {
        const StackStep& s = steps[k]; b.starts.push_back(t);
        switch (s.kind) {
        case StepKind::Picture: {   // a new page: the one before fades as this one comes
            float f = std::max(0.05f, s.fade);
            textsAway(t, 0.5f); fadeAway(pic, t, f);
            ScreenItem it; it.name = "Picture " + std::to_string(k + 1); it.kind = ScreenItemKind::Image; it.image = s.file; it.showAt = t; it.fade = f;
            if (s.place == 1) { it.x = 0.15f; it.y = 0.06f; it.w = 0.7f; it.h = 0.58f; } else if (s.place == 2) { it.x = 0.3f; it.y = 0.2f; it.w = 0.4f; it.h = 0.42f; } else { it.x = 0; it.y = 0; it.w = 1; it.h = 1; }
            if (s.zoom) {   // slowly closer, from when it starts to show
                ItemKey a; a.t = t; a.x = it.x; a.y = it.y; a.smooth = false; ItemKey z = a; z.t = t + f + std::max(0.1f, s.zoomTime); z.scale = std::max(0.1f, s.zoomTo); z.smooth = true;
                it.keys = { a, z };
            }
            b.items.push_back(it); pic = (int)b.items.size() - 1;
            t += f + (s.zoom ? std::max(0.1f, s.zoomTime) : 0.f);
            break; }
        case StepKind::Text: {   // the text before goes first
            if (s.keep) { if (txt >= 0) kept.push_back(txt); txt = -1; }
            else if (txt >= 0 || !kept.empty()) { textsAway(t, 0.4f); t += 0.45f; }
            ScreenItem it; it.name = "Text " + std::to_string(k + 1); it.kind = ScreenItemKind::Text; it.text = s.text; it.showAt = t; it.fade = std::max(0.02f, s.textFade);
            it.typeSpeed = s.typeSpeed; it.typeSound = s.sound; it.textSize = s.textSize; it.col.text = s.color; it.align = s.align;
            it.weight = s.weight; it.outline = s.outline; it.outlineColor = s.outlineColor; it.font = s.font;
            it.x = 0.1f; it.w = 0.8f;
            if (s.place == 2) { it.y = 0.05f; it.h = 0.22f; it.valign = 0; } else if (s.place == 1) { it.y = 0.32f; it.h = 0.36f; it.valign = 1; } else if (s.place == 3) { it.y = 0.6f; it.h = 0.1f; it.valign = 0; } else { it.y = 0.68f; it.h = 0.26f; it.valign = 0; }
            b.items.push_back(it); txt = (int)b.items.size() - 1;
            t += std::max(s.typeSpeed > 0 ? letters(s.text) / s.typeSpeed : 0.f, s.typeSpeed > 0 ? 0.f : std::max(0.02f, s.textFade)) + std::max(0.f, s.hold);   // (shown at once: once it has faded in)
            break; }
        case StepKind::Wait: t += std::max(0.f, s.hold); break;
        case StepKind::Sound: {
            ScreenItem it; it.name = "Sound " + std::to_string(k + 1); it.kind = ScreenItemKind::Sound; it.sound = s.sound; it.showAt = t; b.items.push_back(it);
            t += std::max(0.f, s.hold); break; }
        case StepKind::Clear: { float f = std::max(0.05f, s.fade); textsAway(t, f); fadeAway(pic, t, f); t += f; break; }
        default: break;
        }
    }
    float end = steps.empty() ? 0 : 1.f; b.end = t; textsAway(t, end); fadeAway(pic, t, end);   // at the end all of it fades away
    b.length = t + end + (steps.empty() ? 0 : 0.3f);
    return b;
}
std::vector<StackStep> stepsFromItems(std::vector<ScreenItem>& items) {
    std::vector<ScreenItem> moving, rest;
    for (const ScreenItem& it : items) (it.kind == ScreenItemKind::Text || it.kind == ScreenItemKind::Image || it.kind == ScreenItemKind::Sound) ? moving.push_back(it) : rest.push_back(it);
    std::stable_sort(moving.begin(), moving.end(), [](const ScreenItem& a, const ScreenItem& b) { return a.showAt < b.showAt; });
    std::vector<StackStep> st; const ScreenItem* prevText = nullptr;
    for (size_t i = 0; i < moving.size(); i++) {
        const ScreenItem& it = moving[i];
        float next = buildStack(st).end; if (st.empty()) next = 0.4f;
        if (it.showAt > next + 0.05f) { StackStep w; w.kind = StepKind::Wait; w.hold = it.showAt - next; st.push_back(w); }   // (a pause, so it comes at about its time)
        StackStep s;
        if (it.kind == ScreenItemKind::Text) {
            s.kind = StepKind::Text; s.text = it.text; s.typeSpeed = it.typeSpeed; s.sound = it.typeSound; s.textSize = it.textSize; s.color = it.col.text; s.align = it.align;
            s.weight = it.weight; s.outline = it.outline; s.outlineColor = it.outlineColor; s.font = it.font; s.textFade = std::max(0.02f, it.fade);
            float cy = it.y + it.h * 0.5f; s.place = cy < 0.3f ? 2 : cy > 0.66f ? 0 : cy >= 0.53f ? 3 : 1;
            s.keep = prevText && (prevText->hideAt <= 0 || prevText->hideAt > it.showAt);   // (still there when this one comes)
            s.hold = 0; prevText = &it;
        } else if (it.kind == ScreenItemKind::Image) {
            s.kind = StepKind::Picture; s.file = it.image; s.fade = std::max(0.05f, it.fade);
            s.place = it.w >= 0.95f && it.h >= 0.95f ? 0 : it.y < 0.12f && it.w >= 0.6f ? 1 : 2;
            if (it.grow > 0) { s.zoom = true; s.zoomTime = 3; s.zoomTo = 1 + it.grow * 3; }
        } else { s.kind = StepKind::Sound; s.sound = it.sound; s.hold = 0; }
        st.push_back(s);
        if (s.kind == StepKind::Text) {   // it stays until the next one comes (or until it goes)
            float typed = buildStack(st).end;   // (when this one is done showing, with no stay)
            float until = i + 1 < moving.size() ? moving[i + 1].showAt : it.hideAt > 0 ? it.hideAt : typed + 1.5f;
            st.back().hold = std::max(0.f, until - typed);
        }
    }
    items = rest;
    return st;
}
static float vHash(uint32_t x);
// ---- the planet rising into place
float ScreenBg::planetYAt(double t) const {
    if (riseTime <= 0) return planetY;
    double k = std::clamp((t - riseFrom) / riseTime, 0.0, 1.0); k = 1 - (1 - k) * (1 - k) * (1 - k);   // (slowing as it arrives)
    return (float)(riseStartY + (planetY - riseStartY) * k);
}
void ScreenBg::sunAt(double t, float& yaw, float& pitch) const {
    yaw = sunYaw; pitch = sunPitch; if (sunTime <= 0) return;
    double k = std::clamp((t - sunFrom) / sunTime, 0.0, 1.0); k = k * k * (3 - 2 * k);
    yaw = (float)(sunYaw + (sunYaw2 - sunYaw) * k); pitch = (float)(sunPitch + (sunPitch2 - sunPitch) * k);
}
// ---- Flare, Shadow, Dust
static std::vector<std::pair<float, float>> timePairs(const std::string& s) {
    std::vector<std::pair<float, float>> R; std::istringstream l(s);
    for (std::string p; l >> p;) { size_t c = p.find(':'); if (c == std::string::npos) continue; try { R.push_back({ std::stof(p.substr(0, c)), std::stof(p.substr(c + 1)) }); } catch (...) {} }
    std::sort(R.begin(), R.end()); return R;
}
float flareAt(const ScreenItem& it, double t) {
    std::vector<std::pair<float, float>> R = timePairs(it.flareKeys); double v = 0;
    if (!R.empty()) {
        if (t <= R.front().first) v = R.front().second; else if (t >= R.back().first) v = R.back().second;
        else for (size_t i = 1; i < R.size(); i++) if (t < R[i].first) { double k = (t - R[i - 1].first) / std::max(1e-4f, R[i].first - R[i - 1].first); k = k * k * (3 - 2 * k); v = R[i - 1].second + (R[i].second - R[i - 1].second) * k; break; }
    }
    std::istringstream l(it.flareBeats); for (double b; l >> b;) if (t >= b && t < b + 1.5) v += 0.9 * std::exp(-(t - b) * 4.0);   // a quick flick up on each beat
    return (float)std::max(0.0, v);
}
void shadowAt(const ScreenItem& it, double t, std::vector<ShadowSlice>& body, std::vector<ShadowSpike>& spikes) {
    body.clear(); spikes.clear(); if (t < it.shadowFrom) return;
    float L = 1.7f, k = (float)((t - it.shadowFrom) / std::max(0.1f, it.shadowTime));   // its length: 1.7 widths of the box; k 0 -> 1: its head from the right edge until its tail has left on the left
    float head = 1.f - k * (1.f + L) ; if (head + L < 0) return;
    float sw = 0.37f + 0.13f * vHash((uint32_t)it.shadowSeed * 17u), ph = 6.28f * vHash((uint32_t)it.shadowSeed * 31u + 5u), tt = (float)t;
    const int N = 90;
    for (int i = 0; i <= N; i++) {
        float u = (float)i / N, x = head + u * L;                          // u: 0 its head .. 1 its tail
        float mid = 0.5f + 0.14f * std::sin(u * 5.2f + ph + tt * 0.35f) + 0.05f * std::sin(u * 13.f + tt * 0.6f);   // a slow wave along it
        float thick = sw * (u < 0.08f ? std::sqrt(u / 0.08f) : 1.f) * std::pow(1.f - u, 0.9f) * (0.85f + 0.15f * std::sin(u * 31.f + ph));
        body.push_back({ x, mid - thick * 0.55f, mid + thick * 0.45f });
        if (i > 3 && i < N - 8 && i % 4 == 0) {   // the ridge along its back
            float tall = thick * (0.35f + 0.5f * vHash((uint32_t)i * 13u + (uint32_t)it.shadowSeed));
            spikes.push_back({ x - 0.012f, x + 0.012f, mid - thick * 0.55f + 0.004f, x + 0.03f, mid - thick * 0.55f - tall * 0.45f });
        }
    }
}
std::vector<DustMote> dustAt(const ScreenItem& it, double t) {
    std::vector<DustMote> v; int n = std::clamp(it.dustCount, 0, 400);
    for (int i = 0; i < n; i++) {
        float x0 = vHash((uint32_t)i * 7u + 1u), y0 = vHash((uint32_t)i * 13u + 2u), s = vHash((uint32_t)i * 19u + 3u), sp = 0.4f + vHash((uint32_t)i * 23u + 4u);
        float x = std::fmod(x0 + (float)t * it.dustSpeed * sp * 0.6f + 10.f, 1.f), y = std::fmod(y0 - (float)t * it.dustSpeed * sp + 10.f, 1.f);
        float tw = 0.55f + 0.45f * std::sin((float)t * (0.8f + s * 1.7f) + i);
        v.push_back({ x, y, 0.6f + s * s * 2.2f, tw * (0.25f + 0.75f * s) });
    }
    return v;
}
// ---- CodeCloud
const std::vector<std::string>& readyCodeWords() {
    static const std::vector<std::string> w = { "sig.lock()", "0x4F5359", "decode(frame)", "while(!contact)", "uplink.open()", "trace(ROOT)", "ACK", "if(gain>0x7F)", "ossyra.scan()",
        "veins++", "mem.corrupt", "fn breach()", "ret -1", "#def LEVIATHAN", "sync(bar,9)", "null_ptr", ">> orbit", "assert(alive)", "goto 17", "hz=109.98", "--override", "halt?",
        "0b1101", "lattice[7]", "ping 4.4s", "PHZ_THRESH", "await signal", "rx.buf[256]", "xor 0xA9", "seed=1", "lock_vec", "drift.y", "emit(pulse)", "core.warm", "deorbit()",
        "dump 0x00FF", "checksum", "ANOMALY", "e_ret:", "unsafe {", "};", "mov r3,phz", "fft(wave)", "bar%17", "jmp burst", "verify()", "ttl=0", "rx.listen()", "carrier--",
        "noise.floor", "map(ossyra)", "heap[0x2E]", "bind(core)", "sweep()", "depth>>2", "spawn()", "ALIVE?", "0xDEAD", "frame++", "if(!veil)", "wake()", "abyss.read",
        "pulse=1.094", "scan.ok", "lock = true", "grid.on()", "mass>1e9", "signal::raw", "{ }", "err 404", "sub_7F3A" };
    return w;
}
std::vector<CodeWord> codeCloud(const ScreenItem& it, float aspect) {
    std::vector<std::string> pool; { std::istringstream l(it.codeWords); for (std::string w; l >> w;) pool.push_back(w); }
    if (pool.empty()) pool = readyCodeWords();
    uint32_t seed = (uint32_t)it.codeSeed * 2654435761u + 99u; auto rnd = [&]() { seed = seed * 1664525u + 1013904223u; return vHash(seed); };
    // when: the beats, and the rate (words a second, straight lines between "time:rate" points; before the first and after the last: as they are)
    std::vector<std::pair<float, float>> R; { std::istringstream l(it.codeRates); for (std::string p; l >> p;) { size_t c = p.find(':'); if (c != std::string::npos) R.push_back({ std::stof(p.substr(0, c)), std::stof(p.substr(c + 1)) }); } }
    std::sort(R.begin(), R.end());
    std::vector<float> times;
    { std::istringstream l(it.codeBeats); for (float t; l >> t;) times.push_back(t); }
    if (!R.empty()) {
        auto rate = [&](float t) { if (t <= R.front().first) return R.front().first < t ? R.front().second : 0.f; if (t >= R.back().first) return R.back().second;
            for (size_t i = 1; i < R.size(); i++) if (t < R[i].first) { float k = (t - R[i - 1].first) / std::max(1e-4f, R[i].first - R[i - 1].first); return R[i - 1].second + (R[i].second - R[i - 1].second) * k; } return R.back().second; };
        float end = it.codeBurst > 0 ? it.codeBurst : R.back().first + 30, acc = 0;
        for (float t = R.front().first; t < end && times.size() < 600; t += 0.01f) { acc += rate(t) * 0.01f; while (acc >= 1) { times.push_back(t); acc -= 1; } }
    }
    std::sort(times.begin(), times.end());
    // where: a free spot each (its box measured in heights: x * aspect), in the order they come
    struct Box { float x0, y0, x1, y1; }; std::vector<Box> taken; std::vector<CodeWord> out;
    std::vector<std::string> bag;
    for (float t : times) {
        if (bag.empty()) { bag = pool; for (size_t i = bag.size(); i > 1; i--) std::swap(bag[i - 1], bag[(size_t)(rnd() * i) % i]); }   // (no word again until all have come)
        CodeWord w; w.text = bag.back(); bag.pop_back(); w.t = t;
        float r = rnd(); w.size = r < 0.06f ? 3 : r < 0.2f ? 2 : 1; w.upright = rnd() < 0.14f && w.size < 3;
        float c = rnd(); w.color = c < 0.42f ? 0 : c < 0.67f ? 1 : c < 0.92f ? 2 : 3; w.corrupts = rnd() < 0.35f;
        float hgt = (w.size == 3 ? 0.062f : w.size == 2 ? 0.042f : 0.024f) * it.codeSize, len = hgt * 0.6f * (float)w.text.size();   // (in heights of the box)
        float bw = w.upright ? hgt : len, bh = w.upright ? len : hgt; bool ok = false;
        for (int tries = 0; tries < 80 && !ok; tries++) {
            float x = bw / 2 + rnd() * std::max(0.f, aspect - bw), y = bh / 2 + rnd() * std::max(0.f, 1 - bh);
            Box b{ x - bw / 2 - 0.006f, y - bh / 2 - 0.004f, x + bw / 2 + 0.006f, y + bh / 2 + 0.004f }; ok = true;
            for (const Box& o : taken) if (b.x0 < o.x1 && b.x1 > o.x0 && b.y0 < o.y1 && b.y1 > o.y0) { ok = false; break; }
            if (ok) { taken.push_back(b); w.x = x / std::max(0.01f, aspect); w.y = y; }
        }
        if (ok) out.push_back(w);   // (no room left: it doesn't come)
    }
    return out;
}
std::string corruptWord(const std::string& w, uint32_t frame) {
    static const char* g = "#%&@!?/\\|<>*~=+$";
    std::string s = w; for (size_t i = 0; i < s.size(); i++) if (vHash((uint32_t)i * 7919u + frame * 31u + (uint32_t)s.size()) < 0.32f) s[i] = g[(size_t)(vHash((uint32_t)i * 131u + frame * 17u) * 17) % 17];
    return s;
}
float signalAt(const ScreenItem& it, double t, float x) {
    double v = std::sin(x * 600.0 + t * 2.0) * 0.015;   // (flat: a faint wobble)
    std::istringstream l(it.sigBeats);
    for (double b; l >> b;) { double e = t - b; if (e < 0 || e > 0.9) continue; double env = std::exp(-std::pow((x - 0.5) / 0.22, 2)) * std::exp(-e * 4.5);
        v += std::sin(x * 120.0 - e * 40) * env * (1 + 0.6 * std::sin(x * 340.0)); }
    if (it.sigClip > 0 && t >= it.sigClip) { double env = std::exp(-std::pow((x - 0.5) / 0.3, 2)); v += std::clamp(std::sin(x * 90.0 + t * 30) * 3.0, -1.0, 1.0) * env; }
    return (float)std::clamp(v, -1.0, 1.0);
}
std::string decodeText(const std::string& s, float p, uint32_t frame) {
    static const char* g = "ABCDEFGHJKLMNPQRSTUVWXYZ0123456789#%&@!?";
    std::string o = s; size_t n = s.size(), lock = (size_t)(std::clamp(p, 0.f, 1.f) * n);
    for (size_t i = lock; i < n; i++) { unsigned char c = (unsigned char)s[i]; if (c >= 0x80 || std::isspace(c)) continue; o[i] = g[(size_t)(vHash((uint32_t)i * 977u + frame * 13u) * 40) % 40]; }
    return o;
}
// ---- the dive into the planet
void diveBg(const Screen& s, float p, ScreenBg& bg, float aimX, float aimY) {
    p = std::clamp(p, 0.f, 1.f);
    const float sx0 = aimX >= 0 ? aimX : s.diveX, sy0 = aimY >= 0 ? aimY : s.diveY;
    float e = p * p * (3 - 2 * p), z = std::pow(std::max(1.f, s.diveZoom), p * p);   // (slow at first, rushing in at the end)
    float tx = sx0 + (0.5f - sx0) * e, ty = sy0 + (0.5f - sy0) * e;   // (the spot glides to the middle)
    bg.planetX = tx + (bg.planetX - sx0) * z;
    bg.planetY = ty + (bg.planetY - sy0) * z; bg.riseTime = 0;   // (no more rising: it is where it is)
    bg.planetSize *= z;
    bg.stars *= 1 - e * 0.7f;
}
// ---- Terminal grid: its drawings
static float gHash(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return (x & 0xFFFFFF) / 16777216.f; }
std::vector<SchemPart> gridSchematics(const ScreenItem& it) {
    std::vector<SchemPart> v; uint32_t s = (uint32_t)it.gridSeed * 7919u + 17u; int k = 0;
    auto r = [&]() { return gHash(s + (uint32_t)(k++) * 2654435761u); };
    int n = (int)std::lround(std::clamp(it.gridSchem, 0.f, 1.f) * 16);
    static const char* tag[] = { "SEC-", "VX/", "nP_", "ARC ", "Rn-", "LVL ", "CH.", "PZN " };
    for (int i = 0; i < n; i++) {
        float x = 0.04f + r() * 0.82f, y = 0.05f + r() * 0.8f, w = 0.05f + r() * 0.16f, h = 0.04f + r() * 0.14f;
        int kind = (int)(r() * 4.999f);
        SchemPart p{ kind, x, y, std::min(0.98f, x + w), std::min(0.97f, y + h), "" };
        if (kind == 1) { p.x1 = x + h * 0.6f; p.y1 = y + h; }   // (a circle: x0 y0 its middle, x1 - x0 its radius across, y1 - y0 down)
        if (kind == 4) { char b[24]; std::snprintf(b, sizeof b, "%s%02d%c", tag[(int)(r() * 7.999f)], (int)(r() * 99), "ABCDEFKRX"[(int)(r() * 8.999f)]); p.text = b; }
        v.push_back(p);
    }
    return v;
}
// ---- Glitch typing
char glitchJunk(uint32_t n) { static const char* g = "#%&@$?!<>/\\|=+*~^[]{}0123456789ABDEFGHKMNPQRSTUVWXZ"; return g[n % (uint32_t)std::strlen(g)]; }
GlitchLetter glitchLetter(const ScreenItem& it, size_t i, double t) {
    float rough = std::clamp(it.inFxTime, 0.f, 1.f);
    uint32_t beat = (uint32_t)std::floor(t * 9);   // (a new look 9 times a second)
    GlitchLetter g;
    if (gHash((uint32_t)i * 7907u + beat * 104729u + 3u) < 0.24f * rough) {   // (at roughness 0.5: about 12% of the letters)
        g.dx = (gHash((uint32_t)i * 31u + beat * 977u) - 0.5f) * 2 * (0.06f + 0.1f * rough);
        g.split = std::fmod(t * 9, 1.0) < 0.35;   // (the colour split only for a moment of it: letters stay readable)
    }
    return g;
}
// ---- Veins
static float vHash(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return (x & 0xFFFFFF) / 16777216.f; }
std::vector<VeinSeg> veinTree(const ScreenItem& it) {
    std::vector<VeinSeg> out; uint32_t seed = (uint32_t)it.veinSeed * 7919u + 17u; int n = std::clamp(it.veinCount, 1, 40);
    auto rnd = [&]() { seed = seed * 1664525u + 1013904223u; return vHash(seed); };
    // one vein from (x, y) heading at angle a for `steps` steps of `len` each; at: how far along it starts; w: thickness; depth: branches of branches
    std::function<void(float, float, float, int, float, float, float, float, int)> grow = [&](float x, float y, float a, int steps, float len, float at, float dat, float w, int depth) {
        for (int s = 0; s < steps; s++) {
            float toC = std::atan2(0.5f - y, 0.5f - x), d = toC - a; while (d > 3.14159f) d -= 6.28318f; while (d < -3.14159f) d += 6.28318f;
            a += d * (depth == 0 ? 0.25f : 0.08f) + (rnd() - 0.5f) * 0.7f;   // wandering, drawn toward the middle
            float nx = x + std::cos(a) * len, ny = y + std::sin(a) * len;
            out.push_back({ x, y, nx, ny, w, at, at + dat }); x = nx; y = ny; at += dat; w *= 0.96f;
            if (depth < 2 && s > 0 && rnd() < (depth == 0 ? 0.34f : 0.2f)) {   // a branch off to one side
                float side = rnd() < 0.5f ? -1.f : 1.f;
                grow(x, y, a + side * (0.5f + rnd() * 0.6f), 3 + (int)(rnd() * 4), len * 0.8f, at, dat, w * 0.55f, depth + 1);
            }
        }
    };
    for (int i = 0; i < n; i++) {
        float ang = (i + 0.3f + rnd() * 0.4f) / n * 6.28318f, cx = std::cos(ang), cy = std::sin(ang), k = 0.5f / std::max(std::fabs(cx), std::fabs(cy));
        float x = 0.5f + cx * k, y = 0.5f + cy * k;   // on the edge of the box
        int steps = 14; float dist = std::sqrt((x - 0.5f) * (x - 0.5f) + (y - 0.5f) * (y - 0.5f)), len = dist * std::clamp(it.veinReach, 0.05f, 1.f) / steps;
        grow(x, y, std::atan2(0.5f - y, 0.5f - x), steps, len, 0, 1.f / steps, 1, 0);
    }
    return out;
}
std::vector<float> veinPulseTimes(const ScreenItem& it) {
    std::vector<float> v; std::istringstream l(it.veinPulses); for (float t; l >> t;) v.push_back(t); std::sort(v.begin(), v.end()); return v;
}
VeinsNow veinsAt(const ScreenItem& it, double t) {
    VeinsNow n; std::vector<float> P = veinPulseTimes(it);
    double span = std::max(0.1f, it.veinFull - it.veinFrom), lin = std::clamp((t - it.veinFrom) / span, 0.0, 1.0); lin = lin * lin * (3 - 2 * lin);
    int inRange = 0; double kicks = 0;
    for (float p : P) if (p > it.veinFrom && p <= it.veinFull) { inRange++; double k = std::clamp((t - p) / 0.25, 0.0, 1.0); kicks += k * k * (3 - 2 * k); }
    n.grow = t < it.veinFrom ? 0.f : (float)std::min(1.0, inRange ? lin * 0.72 + 0.28 * kicks / inRange : lin);   // creeping, jumping closer on each beat
    if (it.veinBurst > 0 && t >= it.veinBurst) n.burst = (float)std::clamp((t - it.veinBurst) / 0.7, 0.0, 1.0);
    double g = 0; for (float p : P) if (t >= p) g += std::exp(-(t - p) * 2.6) * (p < it.veinFrom ? 0.9 : 0.8);   // the glow in the middle: a throb on each beat
    g += n.grow * 0.35; if (it.veinBurst > 0 && t >= it.veinBurst) g = 1.4 * std::exp(-(t - it.veinBurst) * 2.2);   // ... flaring on the burst, then gone
    n.glow = (float)std::clamp(g, 0.0, 1.5);
    return n;
}
float veinPulseAt(const ScreenItem& it, double t, float at) {
    float v = 0; for (float p : veinPulseTimes(it)) { if (t < p || p < it.veinFrom) continue; double e = t - p; if (e > 1.2) continue;
        double front = e / 0.55; v += (float)(std::exp(-std::pow((at - front) / 0.12, 2)) * (1 - e / 1.2) * 1.6); }
    return v;
}
const char* inFxName(int fx) { static const char* n[IN_FX_COUNT] = { "Fade", "Scan + glitch", "Glitch", "Scan", "Decode", "Glitch typing" }; return n[fx >= 0 && fx < IN_FX_COUNT ? fx : 0]; }
float inFxProgress(const ScreenItem& it, double t) {
    if (it.inFx <= 0 || it.inFx >= IN_FX_COUNT || it.inFx == 5) return 1.f;   // (glitch typing: the typing is its coming in)
    return (float)std::clamp((t - it.showAt) / std::max(0.05, (double)it.inFxTime), 0.0, 1.0);
}
CodeBits codeBits(const std::string& text) {   // made-up, but always the same for the same text: a tag, a line above, a line under
    uint32_t h = 2166136261u; for (unsigned char c : text) h = (h ^ c) * 16777619u;
    auto rnd = [&](uint32_t n) { h ^= h << 13; h ^= h >> 17; h ^= h << 5; return h % n; };
    const char* low = "nmpkxvrt", * up = "PHKXRT", * al = "abcdefhknrsuvx0123456789";
    CodeBits b;
    b.tag = std::string(1, low[rnd(8)]) + up[rnd(6)] + "_" + char('0' + rnd(10));
    b.top = "(" + std::string(1, low[rnd(8)]) + char('0' + rnd(10)) + up[rnd(6)] + " " + char('1' + rnd(9)) + char('0' + rnd(10)) + al[rnd(24)] + up[rnd(6)] + ")";
    char t[96]; std::snprintf(t, sizeof t, "%dv -%d %s%s-%d%s -%d / %c%d%d  sync -%d  s-%d", 1 + (int)rnd(9), 10 + (int)rnd(90), "nu", rnd(2) ? "s" : "x", (int)rnd(9), rnd(2) ? "cr" : "kv",
                  1000 + (int)rnd(9000), up[rnd(6)], (int)rnd(10), (int)rnd(10), (int)rnd(10), 100 + (int)rnd(900));
    b.bottom = t;
    return b;
}
void shakeOffset(const Screen& s, double t, float out[2]) {
    out[0] = out[1] = 0;
    if (s.shakeTime <= 0 || s.shakeAmount <= 0 || t < s.shakeAt || t > s.shakeAt + s.shakeTime) return;
    double u = (t - s.shakeAt) / s.shakeTime, env = std::sin(u * 3.14159265) * (0.6 + 0.4 * u);   // (swells, strongest near the end, settles)
    uint32_t k = (uint32_t)(t * 30);   // (a new push 30 times a second)
    auto hs = [](uint32_t v) { v ^= v * 0x9E3779B9u; v ^= v >> 15; v *= 0x85EBCA6Bu; v ^= v >> 13; return (v & 0xFFFF) / 65535.0 * 2 - 1; };
    out[0] = (float)(hs(k * 2 + 1) * s.shakeAmount * env); out[1] = (float)(hs(k * 2 + 7) * s.shakeAmount * env);
}
float itemShown(const ScreenItem& it, double t) {
    double f = std::max(0.01f, it.fade), fo = std::max(0.01f, it.fadeOutTime());
    double in = (t - it.showAt) / f; double k = std::clamp(in, 0.0, 1.0);
    if (it.showAt <= 0 && t >= 0) k = 1;
    if (it.hideAt > 0) k = std::min(k, std::clamp((it.hideAt - t) / fo, 0.0, 1.0));
    return (float)k;
}
ItemPose itemPose(const ScreenItem& it, double t) {
    if (it.keys.empty()) return { it.x, it.y, 1, 1 };
    const std::vector<ItemKey>& k = it.keys;
    auto pose = [](const ItemKey& a) { return ItemPose{ a.x, a.y, a.scale, a.alpha }; };
    if (t <= k.front().t) return pose(k.front());
    if (t >= k.back().t) return pose(k.back());
    size_t i = 1; while (i < k.size() && k[i].t < t) i++;
    const ItemKey& a = k[i - 1]; const ItemKey& b = k[i];
    float u = b.t - a.t > 1e-5f ? (float)((t - a.t) / (b.t - a.t)) : 1.f; u = std::clamp(u, 0.f, 1.f);
    if (b.smooth) u = u * u * (3 - 2 * u);   // eases in and out
    return { a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u, a.scale + (b.scale - a.scale) * u, a.alpha + (b.alpha - a.alpha) * u };
}
void setKey(ScreenItem& it, const ItemKey& k) {
    for (ItemKey& e : it.keys) if (std::fabs(e.t - k.t) < 0.02f) { e = k; return; }
    it.keys.push_back(k);
    std::sort(it.keys.begin(), it.keys.end(), [](const ItemKey& a, const ItemKey& b) { return a.t < b.t; });
}
float itemEnd(const ScreenItem& it, float len) {
    if (it.kind == ScreenItemKind::Sound) return it.showAt + std::max(0.3f, it.sound.length > 0 ? it.sound.length : 0.6f);
    return it.hideAt > 0 ? it.hideAt : std::max(len, it.showAt + 0.5f);
}
float screenLength(const Screen& s) {
    if (s.duration > 0) return s.duration;
    float e = 0;
    for (const ScreenItem& it : s.items) { e = std::max(e, it.showAt + it.fade); e = std::max(e, it.hideAt); for (const ItemKey& k : it.keys) e = std::max(e, k.t); }
    return std::max(10.f, e + 2);
}
std::vector<TextLine> wrapText(const std::string& s, float width, const std::function<float(const char*, const char*)>& measure) {
    std::vector<TextLine> out; const char* d = s.data(); size_t n = s.size(), p = 0;
    while (true) {   // one paragraph (up to a new line) at a time
        size_t pe = s.find('\n', p); if (pe == std::string::npos) pe = n;
        size_t ls = p, le = p, i = p;   // the line so far: [ls, le)
        while (i < pe) {
            size_t ws = i; while (ws < pe && s[ws] == ' ') ws++;          // the next word: [ws, we)
            if (ws >= pe) break;
            size_t we = ws; while (we < pe && s[we] != ' ') we++;
            if (le > ls && measure(d + ls, d + we) > width) { out.push_back({ ls, le }); ls = ws; }   // doesn't fit: a new line from this word
            le = we; i = we;
        }
        if (le < ls) le = ls;
        out.push_back({ ls, le });
        if (pe >= n) break;
        p = pe + 1;
    }
    return out;
}
size_t typedBytes(const std::string& text, const ScreenItem& it, double t) {
    if (it.typeSpeed <= 0) return text.size();
    double n = (t - it.showAt) * it.typeSpeed; if (n <= 0) return 0;
    size_t letters = (size_t)n, i = 0, seen = 0;
    while (i < text.size() && seen < letters) { i++; while (i < text.size() && ((unsigned char)text[i] & 0xC0) == 0x80) i++; seen++; }   // whole UTF-8 letters
    return i;
}

// ------------------------------------------------------------------ files
bool saveScreens(const std::string& path, const ScreenSet& set) {
    std::ofstream f(path); if (!f) return false;
    f << "screens 4\n";
    auto snd = [&](const char* k, const UiSounds& u) { f << k << " " << soundUseText(u.hover) << " " << soundUseText(u.click) << " " << soundUseText(u.back) << " " << soundUseText(u.text) << " " << soundUseText(u.letter) << "\n"; };
    snd("uisounds", set.sounds);
    f << "boot " << (set.bootOn ? 1 : 0) << " " << set.bootHelmet << " " << set.bootWire << " " << set.bootColor << " " << set.bootHud << "\n";
    f << "start " << set.startFade << " " << (set.fadeWithSound ? 1 : 0) << " " << soundUseText(set.startSound) << "\n";
    for (const Screen& s : set.screens) {
        f << "screen " << escText(s.name) << " " << (int)s.role << " " << s.fadeIn << "\n";
        const ScreenBg& b = s.bg;
        f << "bg " << (int)b.kind << " " << b.color << " " << b.color2 << " " << escText(b.file) << " " << b.fit << " " << b.speed << " " << (b.loop ? 1 : 0) << " "
          << escText(b.world) << " " << escText(b.camera) << " " << b.turn << " " << b.dim << " " << b.tilt << " " << b.height << "\n";
        if (b.kind == BgKind::Space || !b.planet.empty())
            f << "space " << escText(b.planet) << " " << b.planetSize << " " << b.planetX << " " << b.planetY << " " << b.spin << " " << b.axisTilt << " " << b.sunYaw << " " << b.sunPitch << " " << b.stars << " " << b.nebula << " " << b.nebulaColor << "\n";
            if (b.riseTime > 0) f << "rise " << b.riseFrom << " " << b.riseTime << " " << b.riseStartY << "\n";
            if (b.sunTime > 0) f << "sunmove " << b.sunYaw2 << " " << b.sunPitch2 << " " << b.sunFrom << " " << b.sunTime << "\n";
        snd("ssounds", s.sounds);
        f << "music " << s.musicMode << " " << s.musicFade << " " << soundUseText(s.music) << "\n";
        f << "seq " << s.duration << " " << (s.untilVideoEnds ? 1 : 0) << " " << (s.skippable ? 1 : 0) << " " << escText(s.next) << "\n";
        if (s.useStack) f << "usestack 1\n";
        if (s.in.kind != TransKind::None || s.out.kind != TransKind::None) f << "trans " << transText(s.in) << " " << transText(s.out) << "\n";
        if (s.role == ScreenRole::ItemGet || s.role == ScreenRole::GameSaved || s.role == ScreenRole::Coordinates) f << "hold " << s.holdMin << "\n";
        if (s.pointer) f << "pointer 1\n";
        if (s.dive > 0) f << "dive " << s.dive << " " << s.diveX << " " << s.diveY << " " << s.diveZoom << "\n";
        if (s.shakeTime > 0 || s.pressStart) f << "shake " << s.shakeAt << " " << s.shakeTime << " " << s.shakeAmount << " " << (s.pressStart ? 1 : 0) << "\n";
        for (const StackStep& st : s.stack) {
            f << "step " << (int)st.kind << " " << escText(st.file) << " " << (st.zoom ? 1 : 0) << " " << st.zoomTo << " " << st.zoomTime << " " << st.place << " " << escText(st.text) << " "
              << st.typeSpeed << " " << st.hold << " " << st.fade << " " << st.textSize << " " << st.color << " " << st.align << " " << st.weight << " " << st.outline << " " << st.outlineColor << " " << st.textFade << " " << (st.keep ? 1 : 0) << "\n";
            if (!st.sound.empty()) f << "stsound " << soundUseText(st.sound) << "\n";
            if (st.font) f << "stfont " << st.font << "\n";
        }
        for (const ScreenItem& i : s.items) {
            const ScreenColors& c = i.col;
            f << "item " << escText(i.name) << " " << (int)i.kind << " " << i.x << " " << i.y << " " << i.w << " " << i.h << " " << escText(i.text) << " " << escText(i.image) << " "
              << i.textSize << " " << i.align << " " << c.text << " " << c.accent << " " << c.picked << " " << c.dim << " " << c.fill << " " << c.fillAlpha << " " << i.alpha << " "
              << (i.filled ? 1 : 0) << " " << (i.frame ? 1 : 0) << " " << i.rounding << " " << i.border << " " << (int)i.act << " " << escText(i.target) << " " << escText(i.group) << " " << i.speed << " " << i.slots << "\n";
            f << "anim " << i.showAt << " " << i.hideAt << " " << i.fade << " " << i.typeSpeed << " " << i.driftX << " " << i.driftY << " " << i.grow << " " << soundUseText(i.typeSound) << "\n";
            f << "anim2 " << i.fadeOut << " " << i.valign << "\n";
            if (i.weight > 0 || i.outline > 0) f << "tstyle " << i.weight << " " << i.outline << " " << i.outlineColor << "\n";
            if (i.ownTrans) f << "itrans " << transText(i.trans) << "\n";
            if (i.cards || i.pickFill != 0.25f || i.corners || !i.tip.empty() || i.font) f << "look2 " << i.cards << " " << i.pickFill << " " << (i.corners ? 1 : 0) << " " << escText(i.tip) << " " << i.font << "\n";
            for (const ItemKey& k : i.keys) f << "key " << k.t << " " << k.x << " " << k.y << " " << k.scale << " " << k.alpha << " " << (k.smooth ? 1 : 0) << "\n";
            if (!i.sound.empty()) f << "isound " << soundUseText(i.sound) << "\n";
            if (i.sharp) f << "isharp 1\n";
            if (i.kind == ScreenItemKind::CodeCloud) f << "codecloud " << escText(i.codeWords) << " " << escText(i.codeRates) << " " << escText(i.codeBeats) << " " << i.codeCorrupt << " " << i.codeBurst << " " << i.codeSeed << " " << i.codeSize << "\n";
            if (i.kind == ScreenItemKind::Flare) f << "flare " << escText(i.flareKeys) << " " << escText(i.flareBeats) << " " << i.flareStreak << "\n";
            if (i.kind == ScreenItemKind::Shadow) f << "shadow " << i.shadowFrom << " " << i.shadowTime << " " << i.shadowSeed << "\n";
            if (i.kind == ScreenItemKind::Minimap) f << "minimap " << i.mapRange << " " << i.mapTilt << " " << (i.mapTurns ? 1 : 0) << "\n";
            if (i.kind == ScreenItemKind::Dust) f << "dust " << i.dustCount << " " << i.dustSpeed << "\n";
            if (i.kind == ScreenItemKind::Grid) f << "grid " << i.gridCells << " " << i.gridSchem << " " << i.gridDrift << " " << i.gridSeed << "\n";
            if (i.kind == ScreenItemKind::Signal) f << "signal " << escText(i.sigBeats) << " " << i.sigClip << " " << i.sigAmp << "\n";
            if (i.kind == ScreenItemKind::Veins) f << "veins " << i.veinFrom << " " << i.veinFull << " " << i.veinBurst << " " << i.veinCount << " " << i.veinThick << " " << i.veinReach << " " << i.veinSeed << " " << escText(i.veinPulses) << "\n";
            if (i.style || i.fillFade > 0) f << "look3 " << i.style << " " << i.fillFade << "\n";
            if (i.inFx || i.cursor || i.code || i.pulse > 0) f << "ifx " << i.inFx << " " << i.inFxTime << " " << (i.cursor ? 1 : 0) << " " << (i.code ? 1 : 0) << " " << i.pulse << "\n";
        }
        f << "comp " << s.comp.nextId << "\n";
        for (const CompNode& n : s.comp.nodes) {
            f << "node " << n.id << " " << (int)n.type << " " << n.x << " " << n.y;
            for (float p : n.p) f << " " << p;
            for (uint32_t c : n.c) f << " " << c;
            f << " " << n.mode << " " << n.in[0] << " " << n.in[1] << " " << (n.mute ? 1 : 0) << "\n";
        }
    }
    return (bool)f;
}
bool loadScreens(const std::string& path, ScreenSet& set) {
    VIn f(path); if (!f) return false;
    set = ScreenSet{}; std::string line; Screen* cur = nullptr; int version = 1;
    while (std::getline(f, line)) {
        std::istringstream l(line); std::string k; l >> k;
        auto readSnd = [&](UiSounds& u) { std::string rest; std::getline(l, rest); std::istringstream r(rest); std::string tok[30];
            for (int q = 0; q < 30; q++) r >> tok[q];
            auto one = [&](int at, SoundUse& su) { if (tok[at].empty()) return; std::string t6; for (int q = 0; q < 6; q++) t6 += tok[at + q] + " "; soundUseFrom(t6, su); };
            one(0, u.hover); one(6, u.click); one(12, u.back); one(18, u.text); one(24, u.letter); };   // (older files: the first three)
        if (k == "screens") l >> version;
        else if (k == "uisounds") readSnd(set.sounds);
        else if (k == "boot") { int on = 1; l >> on >> set.bootHelmet >> set.bootWire >> set.bootColor >> set.bootHud; set.bootOn = on != 0; }
        else if (k == "start") { int ws = 1; std::string rest; l >> set.startFade >> ws; std::getline(l, rest); soundUseFrom(rest, set.startSound); set.fadeWithSound = ws != 0; }
        else if (k == "screen") {
            Screen s; std::string n; int role = 0; l >> n >> role >> s.fadeIn; s.name = unescText(n);
            s.role = (ScreenRole)std::clamp(role, 0, (int)ScreenRole::COUNT - 1); s.comp = Compositor{};
            set.screens.push_back(s); cur = &set.screens.back();
        } else if (!cur) continue;
        else if (k == "bg") {
            ScreenBg& b = cur->bg; int kind = 0, loop = 1; std::string file, world, cam;
            l >> kind >> b.color >> b.color2 >> file >> b.fit >> b.speed >> loop >> world >> cam >> b.turn >> b.dim;
            { float tl, ht; if (l >> tl >> ht) { b.tilt = tl; b.height = ht; } }
            b.kind = (BgKind)std::clamp(kind, 0, (int)BgKind::COUNT - 1); b.file = unescText(file); b.world = unescText(world); b.camera = unescText(cam); b.loop = loop != 0;
        } else if (k == "space") {
            ScreenBg& b = cur->bg; std::string pl; l >> pl >> b.planetSize >> b.planetX >> b.planetY >> b.spin >> b.axisTilt >> b.sunYaw >> b.sunPitch >> b.stars >> b.nebula >> b.nebulaColor; b.planet = unescText(pl);
        } else if (k == "sunmove") {
            ScreenBg& b = cur->bg; l >> b.sunYaw2 >> b.sunPitch2 >> b.sunFrom >> b.sunTime;
        } else if (k == "rise") {
            ScreenBg& b = cur->bg; l >> b.riseFrom >> b.riseTime >> b.riseStartY;
        } else if (k == "item") {
            ScreenItem i; ScreenColors& c = i.col; std::string n, t, im, tg, gr; int kind = 1, fl = 1, fr = 1, act = 0;
            l >> n >> kind >> i.x >> i.y >> i.w >> i.h >> t >> im >> i.textSize >> i.align >> c.text >> c.accent >> c.picked >> c.dim >> c.fill >> c.fillAlpha >> i.alpha
              >> fl >> fr >> i.rounding >> i.border >> act >> tg >> gr >> i.speed;
            if (!l) continue;
            { int sl; if (l >> sl) i.slots = std::clamp(sl, 1, 12); }
            i.name = unescText(n); i.text = unescText(t); i.image = unescText(im); i.target = unescText(tg); i.group = unescText(gr);
            i.kind = (ScreenItemKind)std::clamp(kind, 0, (int)ScreenItemKind::COUNT - 1); i.act = (ScreenAct)std::clamp(act, 0, (int)ScreenAct::COUNT - 1);
            i.filled = fl != 0; i.frame = fr != 0; cur->items.push_back(i);
        } else if (k == "ssounds") readSnd(cur->sounds);
        else if (k == "music") { std::string rest; l >> cur->musicMode >> cur->musicFade; std::getline(l, rest); soundUseFrom(rest, cur->music); cur->musicMode = std::clamp(cur->musicMode, 0, 2); }
        else if (k == "trans") { transFrom(l, cur->in); transFrom(l, cur->out); }
        else if (k == "itrans" && !cur->items.empty()) { cur->items.back().ownTrans = true; transFrom(l, cur->items.back().trans); }
        else if (k == "usestack") { int u = 0; l >> u; cur->useStack = u != 0; }
        else if (k == "step") {
            StackStep st; int kd = 1, z = 0; std::string fl, tx;
            if (l >> kd >> fl >> z >> st.zoomTo >> st.zoomTime >> st.place >> tx >> st.typeSpeed >> st.hold >> st.fade >> st.textSize >> st.color >> st.align) {
                st.kind = (StepKind)std::clamp(kd, 0, (int)StepKind::COUNT - 1); st.file = unescText(fl); st.text = unescText(tx); st.zoom = z != 0;
                { float w = 0, o = 0; uint32_t oc = 0; if (l >> w >> o >> oc) { st.weight = w; st.outline = o; st.outlineColor = oc; } }   // (older files: plain letters)
                { float tf = 0.15f; int kp = 0; if (l >> tf >> kp) { st.textFade = tf; st.keep = kp != 0; } }
                cur->stack.push_back(st);
            }
        }
        else if (k == "stfont" && !cur->stack.empty()) { int fo = 0; l >> fo; cur->stack.back().font = std::clamp(fo, 0, 3); }
        else if (k == "stsound" && !cur->stack.empty()) { std::string rest; std::getline(l, rest); soundUseFrom(rest, cur->stack.back().sound); }
        else if (k == "hold") l >> cur->holdMin;
        else if (k == "seq") { int uv = 0, sk = 1; std::string nx; l >> cur->duration >> uv >> sk >> nx; cur->untilVideoEnds = uv != 0; cur->skippable = sk != 0; cur->next = unescText(nx); }
        else if (k == "anim" && !cur->items.empty()) {
            ScreenItem& i = cur->items.back(); std::string rest;
            l >> i.showAt >> i.hideAt >> i.fade >> i.typeSpeed >> i.driftX >> i.driftY >> i.grow; std::getline(l, rest); soundUseFrom(rest, i.typeSound);
        }
        else if (k == "look2" && !cur->items.empty()) { ScreenItem& i = cur->items.back(); int co = 0; std::string tp; l >> i.cards >> i.pickFill >> co >> tp; i.corners = co != 0; i.tip = unescText(tp); i.pickFill = std::clamp(i.pickFill, 0.f, 1.f); int fo; if (l >> fo) i.font = std::clamp(fo, 0, 3); }
        else if (k == "tstyle" && !cur->items.empty()) { ScreenItem& i = cur->items.back(); l >> i.weight >> i.outline >> i.outlineColor; }
        else if (k == "anim2" && !cur->items.empty()) { ScreenItem& i = cur->items.back(); l >> i.fadeOut >> i.valign; i.valign = std::clamp(i.valign, 0, 2); }
        else if (k == "key" && !cur->items.empty()) { ItemKey kk; int sm = 1; if (l >> kk.t >> kk.x >> kk.y >> kk.scale >> kk.alpha >> sm) { kk.smooth = sm != 0; setKey(cur->items.back(), kk); } }
        else if (k == "ifx" && !cur->items.empty()) { ScreenItem& i = cur->items.back(); int cu = 0, co = 0; l >> i.inFx >> i.inFxTime >> cu >> co >> i.pulse; i.inFx = std::clamp(i.inFx, 0, IN_FX_COUNT - 1); i.cursor = cu != 0; i.code = co != 0; }
        else if (k == "codecloud" && !cur->items.empty()) { ScreenItem& i = cur->items.back(); std::string w, r, b;
            if (l >> w >> r >> b >> i.codeCorrupt >> i.codeBurst >> i.codeSeed >> i.codeSize) { i.codeWords = unescText(w); i.codeRates = unescText(r); i.codeBeats = unescText(b); i.codeSize = std::clamp(i.codeSize, 0.2f, 5.f); } }
        else if (k == "flare" && !cur->items.empty()) { ScreenItem& i = cur->items.back(); std::string a, b; if (l >> a >> b >> i.flareStreak) { i.flareKeys = unescText(a); i.flareBeats = unescText(b); } }
        else if (k == "shadow" && !cur->items.empty()) { ScreenItem& i = cur->items.back(); l >> i.shadowFrom >> i.shadowTime >> i.shadowSeed; i.shadowTime = std::max(0.1f, i.shadowTime); }
        else if (k == "minimap" && !cur->items.empty()) { ScreenItem& i = cur->items.back(); int t = 1; l >> i.mapRange >> i.mapTilt >> t; i.mapTurns = t != 0; i.mapRange = std::clamp(i.mapRange, 4.f, 200.f); i.mapTilt = std::clamp(i.mapTilt, 10.f, 90.f); }
        else if (k == "grid" && !cur->items.empty()) { ScreenItem& i = cur->items.back(); l >> i.gridCells >> i.gridSchem >> i.gridDrift >> i.gridSeed; i.gridCells = std::clamp(i.gridCells, 2, 200); }
        else if (k == "dive") l >> cur->dive >> cur->diveX >> cur->diveY >> cur->diveZoom;
        else if (k == "dust" && !cur->items.empty()) { ScreenItem& i = cur->items.back(); l >> i.dustCount >> i.dustSpeed; i.dustCount = std::clamp(i.dustCount, 0, 400); }
        else if (k == "signal" && !cur->items.empty()) { ScreenItem& i = cur->items.back(); std::string b; if (l >> b >> i.sigClip >> i.sigAmp) i.sigBeats = unescText(b); }
        else if (k == "veins" && !cur->items.empty()) { ScreenItem& i = cur->items.back(); std::string p;
            if (l >> i.veinFrom >> i.veinFull >> i.veinBurst >> i.veinCount >> i.veinThick >> i.veinReach >> i.veinSeed >> p) { i.veinPulses = unescText(p); i.veinCount = std::clamp(i.veinCount, 1, 40); i.veinReach = std::clamp(i.veinReach, 0.05f, 1.f); } }
        else if (k == "isharp" && !cur->items.empty()) { int v = 0; l >> v; cur->items.back().sharp = v != 0; }
        else if (k == "look3" && !cur->items.empty()) { ScreenItem& i = cur->items.back(); l >> i.style >> i.fillFade; i.style = std::clamp(i.style, 0, 1); i.fillFade = std::clamp(i.fillFade, 0.f, 1.f); }
        else if (k == "pointer") { int v = 0; l >> v; cur->pointer = v != 0; }
        else if (k == "shake") { int ps = 0; l >> cur->shakeAt >> cur->shakeTime >> cur->shakeAmount >> ps; cur->pressStart = ps != 0; }
        else if (k == "isound" && !cur->items.empty()) { std::string rest; std::getline(l, rest); soundUseFrom(rest, cur->items.back().sound); }
        else if (k == "comp") l >> cur->comp.nextId;
        else if (k == "node") {
            CompNode n; int type = 2, mute = 0;
            l >> n.id >> type >> n.x >> n.y; for (float& p : n.p) l >> p; for (uint32_t& c : n.c) l >> c; l >> n.mode >> n.in[0] >> n.in[1] >> mute;
            if (!l || n.id <= 0) continue;
            n.type = (NodeType)std::clamp(type, 0, (int)NodeType::COUNT - 1); n.mute = mute != 0;
            cur->comp.nodes.push_back(n); cur->comp.nextId = std::max(cur->comp.nextId, n.id + 1);
        }
    }
    for (Screen& s : set.screens) for (CompNode& n : s.comp.nodes) for (int& i : n.in) if (i && !s.comp.find(i)) i = 0;   // (wires to nodes that are gone)
    for (Screen& s : set.screens) if (s.useStack) s.duration = buildStack(s.stack).length;   // (a stack lasts as long as its steps)
    if (version < 3) {   // (the story used to come right after the splash: now it comes after picking an empty file)
        int sp = set.byRole(ScreenRole::Intro), st = set.find("Story");
        if (sp >= 0 && st >= 0 && set.screens[sp].next == "Story" && set.screens[st].role == ScreenRole::Custom && set.byRole(ScreenRole::NewGameIntro) < 0) { set.screens[sp].next.clear(); set.screens[st].role = ScreenRole::NewGameIntro; }
    }
    if (version < 2 && set.byRole(ScreenRole::Files) < 0) set.screens.insert(set.screens.begin() + std::min<size_t>(1, set.screens.size()), presetScreen(ScreenRole::Files));   // (from before save files)
    return true;
}

} // namespace mc
