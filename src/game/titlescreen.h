// titlescreen.h : ZS-Engine's title screen (Legends of Teneram: Lightkeeper) - the splash, the fog with light breaking through,
// the title blooming and burning in, the menu, and the screen burning away into a new game. Everything is made of pictures drawn
// in layers (the app draws them with ImGui, the tests and previews with drawTitle), so it can be checked without a graphics card.
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>
#include "titleworld.h"

namespace mc {

struct Rgba {   // a picture: w x h, 4 bytes a pixel (straight alpha)
    int w = 0, h = 0; std::vector<uint8_t> px;
    void make(int W, int H, uint32_t fill = 0) { w = W; h = H; px.assign((size_t)W * H * 4, 0); for (size_t i = 0; i < px.size(); i += 4) { px[i] = fill & 255; px[i + 1] = (fill >> 8) & 255; px[i + 2] = (fill >> 16) & 255; px[i + 3] = (uint8_t)(fill >> 24); } }
    uint8_t* at(int x, int y) { return &px[((size_t)y * w + x) * 4]; }
    const uint8_t* at(int x, int y) const { return &px[((size_t)y * w + x) * 4]; }
};

// letters from a .ttf / .otf (TrueType or CFF outlines), white with the letters' coverage as alpha
struct TitleFont {
    std::vector<uint8_t> data; void* info = nullptr;
    bool load(const std::string& path);
    bool loadBytes(std::vector<uint8_t> bytes);
    // a line of text `px` pixels tall (the em), letter-spaced by `track` (in em), with `pad` empty pixels around it
    Rgba text(const std::string& s, float px, float track, int pad = 0) const;
    float capHeight(float px) const;   // how tall a capital is at that size (pixels)
    ~TitleFont();
    TitleFont() = default; TitleFont(const TitleFont&) = delete; TitleFont& operator=(const TitleFont&) = delete;
};

// what the title screen says (the developer's; settings later)
struct TitleTexts {
    std::string splash1 = "Made by Kiru", splash2 = "Powered by Claude Code's ZS-Engine";
    std::string franchise = "LEGENDS OF TENERAM", title = "LIGHTKEEPER";
    std::vector<std::string> buttons = { "NEW GAME", "OPTIONS", "QUIT" };
    bool left = false;   // over a world: the words on the left, silver turning to the lantern's gold
};

// the pictures the screen is made of; made once for a screen size (the text sharp at that size)
struct TitleArt {
    enum Pic { Noise, Vignette, Grain, Splash1, Splash2, Franchise, FranchiseGlow, Title, TitleGlow, Diamond, Dot, ButtonFirst, COUNT_FIXED = ButtonFirst };
    std::vector<Rgba> pics;            // by Pic; the buttons after ButtonFirst (each twice: plain, then its glow)
    int screenW = 0, screenH = 0; float scale = 1;   // made for this size (1: 1080 lines tall)
    int buttons = 0; bool left = false;
    static constexpr int FogPass = -2;   // a layer that is the moving fog and its light (a shader in the app; titleFogPixel here)
};
bool makeTitleArt(const TitleFont& font, const TitleTexts& texts, int screenW, int screenH, TitleArt& art);

// when things happen (seconds from the start; the music is in step with it)
struct TitleTimes {
    float splash1In = 0.5f, splash1Out = 2.4f, splash2In = 3.3f, splash2Out = 5.6f, fade = 0.75f;
    float fogFrom = 6.3f, breakThrough = 9.6f;   // the fog comes up; the light breaks through (the music comes in at 9.6 s)
    float franchiseIn = 9.6f, franchiseLen = 1.4f;   // blooms in
    float titleIn = 11.0f, titleLen = 2.0f;   // burns in
    float menuIn = 13.2f, menuLen = 1.0f;
    float done = 14.2f;                // everything is in (skipping jumps here)
    float musicLength = 240.f, loopTo = 9.6f;   // the music's length; where it starts again (straight into the theme)
    float burnOut = 1.6f, black = 0.4f;   // New Game: the screen burns away, then black
    // timed to the music: the series blooms in (the light breaks through with it), LIGHTKEEPER starts burning in, the menu appears
    void timeTo(float bloom, float burnIn, float menu) { franchiseIn = breakThrough = bloom; titleIn = burnIn; menuIn = menu; done = menu + menuLen; fogFrom = std::min(6.3f, bloom - 2.5f); }
    void night(const TitleNight& n) {   // over a world (titleworld.h)
        splash1In = 0.4f; splash1Out = 2.75f; splash2In = 3.7f; splash2Out = 6.25f; breakThrough = franchiseIn = n.series; franchiseLen = 1.5f; titleIn = n.burn; titleLen = 2.3f; menuIn = n.menu; menuLen = 1.2f; done = menuIn + menuLen;
    }
};

// the screen's state: time, the menu, the burn out into a new game
struct TitleState {
    float t = 0;                       // seconds since it started (the timeline)
    float musicT = 0;                  // where the music is
    bool skippable = false;            // seen once already: any key jumps to the finished title
    int selected = 0;                  // the button picked
    float hover[8] = {};               // each button's highlight (0..1, eased)
    bool leaving = false; float leaveT = 0; int chosen = -1;   // a button was pressed: New Game burns the screen away
    bool musicRestart = false;         // the app should (re)start the music at musicT
    void update(float dt);
    void skip();                       // any key during the intro (when skippable)
    bool introDone() const { return t >= times.done; }
    float burn() const;                // 0..1 how much of the screen has burned away (New Game)
    bool finished() const;             // the burn and the black are over: start the game
    TitleTimes times;
    float night = 0;                   // over a world: how black it still is (0..1)
};

// one layer to draw: a picture on a four-cornered shape, its corners' picture places, a colour (multiplied; alpha too)
struct TitleQuad { int pic; float x[4], y[4], u[4], v[4]; uint32_t col; bool add = false; float time = 0, fog = 0, light = 0; };   // add: added light (else blended); time / fog / light: the fog pass's
// the moving fog and the light shining through it, one pixel (what shaders/title.hlsl PS_TitleFog does - kept the same):
// q: the place (screen heights from the middle, y down), t: seconds, fog / light: how far each has come up (0..1), px / py: the pixel
void titleFogPixel(const Rgba& noise, float qx, float qy, float t, float fog, float light, float px, float py, float out[3]);
// this moment's layers, back to front (the burn mask comes separately: burnMask)
std::vector<TitleQuad> titleFrame(const TitleArt& art, const TitleState& s);
// the pause menu in the title's look (art made with title "PAUSED" and the pause buttons): the game dimmed, the word, the rule, the buttons
// fade: 0..1 as it opens; hover: each button's highlight (0..1)
std::vector<TitleQuad> pauseFrame(const TitleArt& art, const float hover[8], float fade);
float pauseButtonY(const TitleArt& art, int i);   // a pause button's middle (screen pixels, from the top)
// burning: a field says when each pixel catches (0..1, made once - burning is then cheap every frame)
std::vector<float> screenBurnField(int w, int h, uint32_t seed);   // the edges first, raggedly (New Game)
std::vector<float> wordBurnField(int w, int h, uint32_t seed);     // left to right, raggedly (the title burning in)
// the burn: black where the screen has burned, glowing embers along the edge, clear elsewhere (a small picture, stretched over the screen)
void burnMask(float progress, const std::vector<float>& field, int w, int h, Rgba& out);
// a word burning in: its letters where they have caught, embers at the edge (`out`: the word's picture as it is now)
void burnIn(const Rgba& word, float progress, const std::vector<float>& field, Rgba& out);

// software drawing of the layers (tests, previews): into an RGB picture the screen's size
void drawTitle(const TitleArt& art, const std::vector<TitleQuad>& quads, Rgba& screen, const Rgba* burn = nullptr, const Rgba* titleNow = nullptr);
bool savePng(const Rgba& img, const std::string& path);

}
