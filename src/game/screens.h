#pragma once
// Screens (the Screens editor): the game's own flat 2D screens outside of play - the main menu, options, the death screen,
// credits and any of your own. Each has a background (a colour, a picture or GIF, a video, a world seen through a camera,
// or the game itself behind), items laid out on a 2D canvas (panels, text, pictures, buttons, the options list, a credits
// roll) and a compositor: post-processing as a node graph, like Blender's, ending in an Output. Plain C++, tested.
#include "sound.h"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace mc {

enum class ScreenRole { Custom, MainMenu, Options, Death, Credits, Files, Intro, NewGameIntro, ItemGet, GameSaved, FileMenu, Codex, DsBottom, Coordinates, COUNT };
// Coordinates: the pop-up when coordinates to a landing site come in ({coordsite}, {coordarea}, {coordhow}); none: a ready-made banner
// DsBottom: the DS render mode's bottom screen (shown under the game while playing); its Minimap, Text pop-ups and HUD element items take those off the top screen
// FileMenu: after picking a file on the Files screen (if the game has one): play it (continue / start), its codex, options; {file} {fileinfo} {fileaction}
// Codex: the picked file's scans (a Scan list item)
// GameSaved: the pop-up after a Save Station saved the game ({savetitle} {savetext}); the game stops behind it
// ItemGet: the item pop-up while playing (the game stops behind it); {itemtitle} {itemtext} {itemname} and an Item model show what was found
// Files: picking a save file; Intro: the splash, shown first (before the main menu); NewGameIntro: the story, after picking an empty file (then the game)
const char* screenRoleName(ScreenRole r);

enum class BgKind { Color, Image, Video, World, Game, Space, COUNT };   // Image: png / jpg / gif (moves); Game: the game as it is, behind; Space: stars and a planet (Planets editor)
const char* bgKindName(BgKind k);
struct ScreenBg {
    BgKind kind = BgKind::Color;
    uint32_t color = 0x050A12, color2 = 0x12304A;        // Color: top and bottom (the same: one colour)
    std::string file;                                    // Image / Video: a file in the game's "screens" folder
    int fit = 0;                                         // 0 fill (cut off what sticks out), 1 all of it (bars), 2 stretch
    float speed = 1; bool loop = true;                   // Video / GIF
    std::string world, camera;                           // World: which world, and the object to look through (a Map Camera...; empty: its spawn point)
    float turn = 0;                                      // World: the view turns slowly (degrees a second)
    float dim = 0;                                       // darker (0..1)
    float tilt = -8, height = 1.0f;                      // World: looking up (+) / down (-), degrees; the eye above the camera object (blocks)
    // Space: a planet from the Planets editor ("": the ready-made Earth-like one), where it sits, how it turns, the sun, the stars
    std::string planet; float planetSize = 0.42f, planetX = 0.7f, planetY = 0.56f;   // its radius (part of the screen's height), its middle (0..1)
    float spin = 5, axisTilt = 15;                       // degrees a second; the axis leaning (degrees)
    float sunYaw = -55, sunPitch = 20;                   // where the light comes from (degrees: left / right, up / down)
    float stars = 0.5f, nebula = 0.35f; uint32_t nebulaColor = 0x2A1A5A;   // how many stars, a coloured haze behind
    float riseFrom = 0, riseTime = 0, riseStartY = 1.4f;
    float sunYaw2 = 0, sunPitch2 = 0, sunFrom = 0, sunTime = 0;   // the light moves: to sunYaw2 / sunPitch2, starting sunFrom seconds in, over sunTime (0: it stays)
    void sunAt(double t, float& yaw, float& pitch) const;   // the planet rises into place: from riseStartY (its middle, 0..1) to where it sits, starting riseFrom seconds in, over riseTime (0: it is there)
    float planetYAt(double t) const;
};

enum class ScreenItemKind { Panel, Text, Image, Button, Options, Credits, SaveSlots, Sound, ItemModel, ScanList, Frame, TargetLines, Rings, Gallery, Veins, CodeCloud, Signal, Flare, Shadow, Dust, Minimap, Messages, HudPart, Grid, COUNT };
// Grid: a terminal's backdrop - faint grid lines drifting slowly, with technical drawings in them (outlines, circles, measuring lines, little code labels)
// Flare: a light (a star) in the middle of its box: a core, a glow and a long flat streak; how bright it is over time ("time:brightness" pairs), flicking up on beats
// Shadow: something vast and dark passing across its box (right to left): a long body, thick in front, a ridge along its back, a faint lit edge
// Dust: specks drifting slowly through its box, twinkling
// Minimap: the minimap around you (mapRange, mapTilt, mapTurns); Messages: the game's text pop-ups (item banners, trigger messages), in its box
// HudPart: one HUD element (text: its name), drawn in its box instead of on the visor
// CodeCloud: made-up code words popping up one at a time in free spots of its box (a word cloud), as fast as its rate says; they can corrupt and burst outward
// Signal: a signal line across the middle of its box: flat and faint, spiking on its beats, clipping hard from a set time
// Veins: glowing veins creeping in from the edges of its box toward its middle, branching; a light pulses through them on set beats, and they burst outward at the end
// Frame: a visor frame around the screen (its text: the title in it) - style 0 the scan visor (ticks, notches, crosshairs), 1 a metal plate (bolts, a title tab)
// TargetLines: scan lines fanning out from its top right corner (a target being scanned), each ending in a dot; Rings: rings turning around its middle, a glow in it
// Gallery: the pictures in a folder (its picture: the folder in "screens"), one at a time, flipped with left / right   // ScanList: the picked file's scans - a list, and the picked one's text beside it   // ItemModel: the found item's 3D model, turning (Item get screen)   // SaveSlots: the save files, one card each; Sound: plays at its time (not seen)
const char* screenItemKindName(ScreenItemKind k);
enum class ScreenAct { None, NewGame, Continue, Options, Credits, Quit, GoTo, Back, Retry, MainMenu, Files, PlayFile, Codex, Title, COUNT };   // Title: the splash, at its end (the title waiting for start)   // PlayFile: the picked file (continue it, or start it if empty); Codex: its scans
const char* screenActName(ScreenAct a);

// ---- transitions: how one screen gives way to the next (the old picture and the new one put together for a moment)
enum class TransKind { None, Fade, Crossfade, Slide, Push, ZoomIn, ZoomOut, Wipe, Iris, Diagonal, VisorScan, Static, Pixelate, Blur, Flash, Dissolve, COUNT };   // Dissolve: the old picture burns away (a glowing edge)
const char* transKindName(TransKind k);
const char* transEaseName(int e);                        // 0 smooth, 1 snappy, 2 bouncy, 3 even
float transEase(int e, float t);                          // t 0..1 -> how far along (bouncy goes a little past 1 before settling)
bool transUsesDir(TransKind k); bool transUsesColor(TransKind k);
struct Transition {
    TransKind kind = TransKind::None;                    // None: a cut (the next screen at once)
    int dir = 1;                                          // Slide / Push / Wipe: where the new screen comes from (0 left, 1 right, 2 top, 3 bottom)
    float time = 0.4f; int ease = 0;                      // seconds; how it moves
    uint32_t color = 0x000000;                            // Fade: through this colour; Flash, Wipe, Iris, Visor scan: their light
};
struct ScreenColors {
    uint32_t text = 0xD8EEF8, accent = 0x6CF0FF, picked = 0xFFFFFF, dim = 0x587888, fill = 0x07121C;
    float fillAlpha = 0.6f;
};
struct ItemKey { float t = 0, x = 0, y = 0, scale = 1, alpha = 1; bool smooth = true; };   // a keyframe: at t seconds the item is here (its top left), this big, this see-through
struct ScreenItem {
    std::string name = "Item";
    ScreenItemKind kind = ScreenItemKind::Text;
    float x = 0.1f, y = 0.1f, w = 0.3f, h = 0.08f;       // on the screen, 0..1 (left to right, top to bottom)
    std::string text;                                    // Text / Button: what it says ({game} {world}); Credits: the whole roll, line by line ("# " a heading)
    std::string image;                                   // Image: a picture or GIF in the "screens" folder
    float textSize = 0.045f;                             // as a part of the screen's height
    int align = 1;                                       // 0 left, 1 middle, 2 right
    int valign = 1;                                      // Text: 0 top, 1 middle, 2 bottom of its box
    float weight = 0;                                    // texts: thicker letters (0 normal .. 1 heavy)
    float outline = 0; uint32_t outlineColor = 0x000000; // texts: a line all around the outside of the letters (0 none .. 1 thick); the letters stay whole
    ScreenColors col; float alpha = 1;
    bool filled = true, frame = true; float rounding = 0.25f, border = 2;   // Panel / Button: a fill, a frame line, round corners (part of the height)
    ScreenAct act = ScreenAct::None; std::string target; // Button: what it does (GoTo: a screen's name)
    std::string group;                                   // Options: "" all three as tabs, or "Sound" / "Graphics" / "Controls"
    float speed = 0.06f;                                 // Credits: screen heights a second
    int slots = 3;                                       // SaveSlots: how many files
    int cards = 0;                                       // SaveSlots: 0 one row each (top to bottom), 1 cards side by side (energy tanks, missiles)
    float pickFill = 0.25f;                              // Button / SaveSlots: how strongly the picked one is filled with the accent (1: a solid bar, its text in the Picked colour)
    bool corners = false;                                // Panel / Button / SaveSlots: bracket corners, like a visor's frame
    std::string tip;                                     // Button: a line about what it does ({tip} in a text shows the picked button's)
    int font = 0;                                        // 0 the engine's, 1 display (Chakra Petch: titles, buttons), 2 text (Barlow: sentences)
    bool ownTrans = false; Transition trans;             // Button: its own transition to where it leads (instead of the screens')
    // timing (splash screens, intros): seconds after the screen appears
    float showAt = 0, hideAt = 0, fade = 0.4f;           // appears at, goes at (0: stays), fading in over this long
    float fadeOut = -1;                                  // fading out over this long (< 0: as long as it fades in)
    float typeSpeed = 0; SoundUse typeSound;             // Text: letters a second as if typed (0: all at once), a sound per letter
    float driftX = 0, driftY = 0, grow = 0;              // moves (screen widths / heights a second), grows (a second), from when it appears
    std::vector<ItemKey> keys;                           // keyframes (sorted by time): where it is, how big, how see-through over time
    SoundUse sound;                                      // Sound: what plays at showAt
    int inFx = 0; float inFxTime = 0.9f;                 // how it comes in (inFxName): 0 a fade, 1 a scan line with glitches, 2 glitching, 3 a scan line; over this long
    bool cursor = false;                                 // Text: a blinking bar after the typed letters
    bool code = false;                                   // Text: made-up scanner code around it (a tag before it, little lines above and under it), typed with it
    float pulse = 0;                                     // breathes (brighter / dimmer) over this many seconds (0: steady) - "press start"
    bool sharp = false;                                  // Picture: sharp pixels when it is drawn bigger (pixel art), not smoothed
    int style = 0;                                       // Frame: 0 scan visor, 1 metal plate; Button / Save files: 0 the visor bar, 1 Corruption (boxes in brackets, the picked one lit with a shimmer)
    float fillFade = 0;                                  // Panel / Button / Save files: the fill fades toward the right (0 even .. 1 gone at the right)
    // Veins (seconds into the screen): they start creeping in, are all the way in, burst outward (0: never); a light runs through them on each beat
    float veinFrom = 4.4f, veinFull = 17.2f, veinBurst = 17.5f;
    int veinCount = 9; float veinThick = 3, veinReach = 0.85f; int veinSeed = 1;   // how many from the edges, how thick (pixels on a 1080-line screen), how far in (0..1), their pattern
    std::string veinPulses;                              // the beats, in seconds, apart by spaces ("8.75 13.05"); before they creep in: a glow in the middle pulses
    // CodeCloud (seconds into the screen): its words ("": the ready-made code words), how fast they come ("time:words a second" pairs, rising and falling
    // between them, "4.4:3 15:16"), beats that each bring one word, when some start corrupting (0: never), when they all burst outward (0: never)
    std::string codeWords, codeRates, codeBeats; float codeCorrupt = 0, codeBurst = 0; int codeSeed = 1; float codeSize = 1;
    // Signal: its beats (seconds apart by spaces): a spike each; from sigClip on it clips hard (0: never); how tall its spikes are (part of its box's height)
    std::string sigBeats; float sigClip = 0, sigAmp = 0.12f;
    // Flare: its brightness over time ("time:brightness" pairs; straight lines between them; 1 bright, 3 blinding), a quick flick up on each beat, the streak (part of the screen's width)
    std::string flareKeys, flareBeats; float flareStreak = 0.5f;
    // Shadow: when it starts coming in (from the right) and how long it takes to pass, its shape
    float shadowFrom = 0, shadowTime = 12; int shadowSeed = 1;
    // Dust: how many specks, how fast they drift (screen heights a second)
    int dustCount = 60; float dustSpeed = 0.008f;
    // Grid: lines across its height, how many drawings in it (0..1), how fast it drifts (cells a second, up-left), their pattern
    int gridCells = 18; float gridSchem = 0.6f, gridDrift = 0.04f; int gridSeed = 1;
    float mapRange = 22, mapTilt = 70; bool mapTurns = true;   // Minimap: how far around you (blocks), how steeply it looks down (90: straight down), turns with you
    float fadeOutTime() const { return fadeOut < 0 ? fade : fadeOut; }
};
// ---- Veins: the pattern (in its box, 0..1), and how it looks t seconds in
struct VeinSeg { float x0, y0, x1, y1; float w; float at0, at1; };   // w: thickness (1 a main vein); at: how far along from the edge (0..1), where it starts and ends
std::vector<VeinSeg> veinTree(const ScreenItem& it);     // always the same for the same seed / count / reach
std::vector<float> veinPulseTimes(const ScreenItem& it);
struct VeinsNow { float grow = 0, burst = 0, glow = 0; };   // how far along they have crept (0..1); after the burst 0..1 (flying out, gone at 1); the glow in the middle (0..1)
VeinsNow veinsAt(const ScreenItem& it, double t);
float veinPulseAt(const ScreenItem& it, double t, float at);   // how bright the light running through them is at that point along (0..)
// ---- CodeCloud: every word it will show, when, where (its box 0..1, the middle of the word), how big (1 small .. 3 big), which colour (0..3), standing up or not
struct CodeWord { std::string text; float t, x, y; int size, color; bool upright, corrupts; };
std::vector<CodeWord> codeCloud(const ScreenItem& it, float boxAspect);   // boxAspect: its box's width / height (so the words don't overlap); the same each time
const std::vector<std::string>& readyCodeWords();
std::string corruptWord(const std::string& w, uint32_t frame);   // its letters partly broken into glyphs (changing with frame)
float signalAt(const ScreenItem& it, double t, float x);
float flareAt(const ScreenItem& it, double t);                   // how bright a Flare is t seconds in
// a Shadow t seconds in: its body as slices from head to tail (top and bottom edge, in its box 0..1; x can be outside while it comes in / leaves) and ridge spikes
struct ShadowSlice { float x, top, bottom; };
struct ShadowSpike { float x0, x1, base, tipX, tipY; };
void shadowAt(const ScreenItem& it, double t, std::vector<ShadowSlice>& body, std::vector<ShadowSpike>& spikes);
struct DustMote { float x, y, size, bright; };
std::vector<DustMote> dustAt(const ScreenItem& it, double t);    // where the specks are (its box 0..1)          // the signal line's height at x (0..1 across its box) t seconds in: -1..1 times its spike height
// a text coming in with "Decode": its letters scrambled, locking in from the left as p goes 0 -> 1 (changing with frame)
std::string decodeText(const std::string& s, float p, uint32_t frame);
// where an item is t seconds into its screen: its keyframes (between two: blended), else where it was put
struct ItemPose { float x, y, scale, alpha; };
ItemPose itemPose(const ScreenItem& it, double t);
void setKey(ScreenItem& it, const ItemKey& k);            // puts a keyframe at k.t (replacing one within 0.02 s), keeps them sorted
float itemEnd(const ScreenItem& it, float screenLength); // when its bar on the timeline ends (staying ones: the screen's length)
// a text broken into lines that fit a width (at spaces; new lines kept): byte ranges [start, end) of the text
struct TextLine { size_t start, end; };
std::vector<TextLine> wrapText(const std::string& s, float width, const std::function<float(const char*, const char*)>& measure);
// how much of an item shows t seconds into its screen (0..1), from its timing
float itemShown(const ScreenItem& it, double t);
const char* inFxName(int fx);                            // "Fade", "Scan + glitch", "Glitch", "Scan"
constexpr int IN_FX_COUNT = 6;   // ... and "Glitch typing" (5): typed with a junk letter as the cursor, letters jittering with a blue / cyan split, "_" at the end, scrambling away as it goes (its inFxTime: how rough, 0..1)   // ... and "Decode" (4): scrambled letters locking in from the left
float inFxProgress(const ScreenItem& it, double t);      // how far its coming in is (0..1; 1: done, or no effect)
struct CodeBits { std::string tag, top, bottom; };        // the made-up scanner code around a text ("nP_0", "(n2H 94cF)", "1v -90 nus-4cr -2304 / ...")
CodeBits codeBits(const std::string& text);               // always the same for the same text
// how many letters of a typed text show t seconds in (whole UTF-8 letters: returns bytes)
size_t typedBytes(const std::string& text, const ScreenItem& it, double t);
struct UiSounds { SoundUse hover, click, back, text, letter; };   // picking something, using it, going back, a text appearing, each letter typing in (empty: none / the game's own)

// ---- the compositor: nodes wired together. Background and UI give pictures; the rest change them; Output is what shows.
enum class NodeType { Background, UI, Output, AlphaOver, Mix, Blur, Glare, ColorBalance, HueSat, BrightContrast, Invert,
                      Vignette, Chromatic, LensDistort, Pixelate, Grain, Scanlines, Sharpen, Gradient,
                      LensGlow, Glitch, InkSpread, BurnIn, COUNT };   // (the last four are timed: seconds into the screen)
constexpr int NODE_PARAMS = 6, NODE_COLORS = 3;
struct NodeInfo {
    const char* name; const char* group;                 // group: "Input", "Output", "Color", "Filter", "Distort", "Stylize"
    int inputs; const char* inName[2];
    int params; const char* pName[NODE_PARAMS]; float pDef[NODE_PARAMS], pMin[NODE_PARAMS], pMax[NODE_PARAMS];
    int colors; const char* cName[NODE_COLORS]; uint32_t cDef[NODE_COLORS];
    int modes; const char* modeName[8];                  // Mix: how the two are put together
    const char* tip;
};
const NodeInfo& nodeInfo(NodeType t);
struct CompNode {
    int id = 0; NodeType type = NodeType::Output;
    float x = 0, y = 0;                                  // where it sits in the node editor
    float p[NODE_PARAMS] = {}; uint32_t c[NODE_COLORS] = { 0xFFFFFF, 0xFFFFFF, 0xFFFFFF }; int mode = 0;
    int in[2] = { 0, 0 };                                // the node feeding each input (0: nothing)
    bool mute = false;                                   // passes its first input through untouched
};
struct Compositor {
    std::vector<CompNode> nodes; int nextId = 1;
    CompNode* find(int id); const CompNode* find(int id) const;
    int add(NodeType t, float x, float y);               // with its starting values; returns its id
    void remove(int id);                                  // and any wires to it
    bool connect(int from, int to, int slot);            // false (and nothing changes) if that would make a loop
    void disconnect(int to, int slot);
    int output() const;                                   // the Output node (0: none)
    std::vector<int> order() const;                       // the nodes the Output needs, each after what feeds it (empty: no Output)
};
Compositor defaultCompositor();                           // Background + UI -> Alpha Over -> Glare -> Vignette -> Output

// ---- the stack (intros, like Super Metroid's): steps played one after another, the timing worked out by itself.
// A picture starts a new page (the page before fades away); a text replaces the text before it; Clear fades all away.
enum class StepKind { Picture, Text, Wait, Sound, Clear, COUNT };
const char* stepKindName(StepKind k);
struct StackStep {
    StepKind kind = StepKind::Text;
    std::string file;                                    // Picture: a picture / GIF in the "screens" folder
    bool zoom = false; float zoomTo = 1.2f, zoomTime = 4;   // Picture: zooms in slowly (to this size, over this long; then the next step), or stays (the next step right after it faded in)
    int place = 0;                                       // Picture: 0 the whole screen, 1 the top part (text under it), 2 the middle (a logo); Text: 0 bottom, 1 middle, 2 top, 3 under the middle (a line under a title)
    std::string text;                                    // Text: what it says ({game} {world})
    float typeSpeed = 22; SoundUse sound;                // Text: letters a second (0: all at once), a sound per letter; Sound: what plays
    float hold = 2;                                      // Text: seconds it stays once typed; Wait: seconds; Sound: seconds to wait after it starts
    float fade = 0.8f;                                   // Picture: fading in; Clear: fading out
    float textSize = 0.036f; uint32_t color = 0xD8EEF8; int align = 1;
    float weight = 0, outline = 0; uint32_t outlineColor = 0x000000;   // Text: thicker letters, an outline around them
    float textFade = 0.15f;                              // Text: fading in over this long
    int font = 0;                                        // Text: 0 the engine's, 1 display, 2 text (as screen items)
    bool keep = false;                                   // Text: comes with the text before (instead of replacing it: a title and a line under it)
};
struct StackBuild { std::vector<ScreenItem> items; std::vector<float> starts; float end = 0, length = 0; };   // its items, when each step starts, when the last is done, how long it all takes
StackBuild buildStack(const std::vector<StackStep>& steps);
// a timeline's texts, pictures and sounds as steps (taken out of `items`; what can't be a step stays there), timed about the same
std::vector<StackStep> stepsFromItems(std::vector<ScreenItem>& items);

struct Screen {
    std::string name = "Screen";
    ScreenRole role = ScreenRole::Custom;
    ScreenBg bg;
    std::vector<ScreenItem> items;
    Compositor comp;
    float fadeIn = 0.35f;                                 // seconds it takes to appear
    UiSounds sounds;                                      // its own interface sounds (empty: the game's)
    int musicMode = 0; SoundUse music; float musicFade = 1;   // 0 keeps what plays, 1 plays this (loops), 2 silence; fading over musicFade seconds
    float duration = 0; bool untilVideoEnds = false;      // goes on by itself after this long (0: stays) / when its video ends
    std::string next; bool skippable = true;              // the screen after it (empty: the main menu); a key or click goes on early
    bool useStack = false; std::vector<StackStep> stack;  // made as a stack (its items come from the steps; it lasts as long as they take)
    float holdMin = 0.8f;                                 // Item get / Game saved: seconds before a button closes it (so a held jump doesn't skip it)
    Transition in, out;                                   // how it comes in (from the screen or the game before), how it goes (when the next one has none of its own)
    float shakeAt = 0, shakeTime = 0, shakeAmount = 0.012f;   // the whole picture shakes from shakeAt for shakeTime seconds (amount: part of the height); 0 long: never
    bool pressStart = false;                              // waits at its end for a key ("press start"); a key before that skips to the end
    bool pointer = false;                                 // a visor pointer (a glowing arrow) instead of the mouse's own
    // press start with a Space background: the view dives into the planet first (this long; 0: no dive) - toward diveX / diveY (where on the screen, 0..1:
    // a glowing spot on the planet), diveZoom times closer at the end; its items fade away as it starts. Then the next screen (its "in" transition: static, say)
    float dive = 0, diveX = 0.5f, diveY = 0.5f, diveZoom = 14;
};
// the dive: the background's planet at p (0..1 of the way): bigger, and the dive's spot moving to the middle of the screen
void diveBg(const Screen& s, float p, ScreenBg& bg, float aimX = -1, float aimY = -1);   // aim: the spot on the screen instead of diveX / diveY (the planet's impact point)
// Grid's drawings, in its box (0..1): kind 0 an outline box, 1 a circle, 2 a measuring line (ends ticked), 3 a crosshair, 4 a code label (text)
struct SchemPart { int kind; float x0, y0, x1, y1; std::string text; };
std::vector<SchemPart> gridSchematics(const ScreenItem& it);
// Glitch typing: how a letter shows at t (jitter: pushed sideways, part of the letter's height; split: the blue / cyan copies show)
struct GlitchLetter { float dx = 0; bool split = false; };
GlitchLetter glitchLetter(const ScreenItem& it, size_t i, double t);
char glitchJunk(uint32_t n);                              // a junk letter (the typing cursor, scrambling)
void shakeOffset(const Screen& s, double t, float out[2]);   // how far the picture is pushed t seconds in (parts of the height; 0 0 when still)
float screenLength(const Screen& s);                     // its duration, or (staying) a little past its last item's times, at least 10 s
Screen presetScreen(ScreenRole r);                        // ready-made: main menu, options, death, credits, files, splash (and an empty one)
Screen presetStory();                                     // ready-made: an intro of typed text (like Super Metroid's)
// ready-made: the signal intro, timed to the menu theme (one bar 1.094 s; the logo on the choir, bar 49 = 52.5 s): a signal and the credits decoding out of
// the static (the quiet opening), the planet rising and veins creeping in (the strings, 17.5 s), the title and the corruption (35 s), the burst and the logo
Screen presetSignalIntro();
void applySignalIntro(Screen& s);                         // makes a Phazon-intro-like screen the signal intro (its own items kept, re-timed; the new ones put in or replaced)
Screen presetPhazonIntro();
// ready-made, made from nothing: the Eclipse intro, timed to the menu theme (one bar 1.094 s, the choir on bar 49 = 52.5 s). The quiet opening: black, drifting
// dust, one far star, the credits spelled out slowly; the strings (17.5 s): a planet rises black against its sun, only a thin lit rim, the light turning round to a
// crescent, a glint on every 4-bar hit; the dark part (35 s): something vast passes in front of the sun, the light flickers and dies, a rumble; the choir:
// the sun bursts out from behind it, blinding white, and the logo is there; "press start". Its logo pictures: logo, logo4, logoSub (files in "screens")
Screen presetDsBottom();                                                                    // ready-made: a DS bottom screen - a frame, the minimap, the text pop-ups
Screen presetEclipseIntro(const std::string& planet = "", const std::string& logo = "", const std::string& logo4 = "", const std::string& logoSub = "");                               // ready-made: the Phazon splash - code typing in over a glow, ink swallowing it, a corrupted planet burning in, the title, "press start"
// ---- layouts: a whole menu at once, in one look
enum class ScreenLayout { Visor, Corruption, Terminal, COUNT };   // Terminal: the glitch-typed intro, a Phazon planet title diving in on start, then terminal menus (grid, mono letters, blue)   // Visor: PRIMEngine's own; Corruption: like Metroid Prime 3's menus (a scan seen through a visor frame, choices in [ brackets ], metal plates, turning rings)
const char* screenLayoutName(ScreenLayout l);
Screen presetScreen(ScreenRole r, ScreenLayout l);        // one screen of a layout (roles the layout has no own look for: the Visor one)
std::vector<Screen> layoutOwnScreens(ScreenLayout l);    // the layout's screens beyond the roles (Corruption: Extras, Concept Gallery)
std::vector<ScreenRole> layoutRoles(ScreenLayout l);     // the roles a layout gives its look to (Corruption: main menu, files, file menu, codex, options, credits)
// puts a layout in: each of its roles' screens gets its look (keeping its name, music and sounds; missing ones are added), its own screens
// are added (or replaced, by name), and the splash goes on to its main menu. Returns how many screens it changed or added.
struct ScreenSet; int applyLayout(ScreenSet& set, ScreenLayout l);
struct ScreenSet {
    std::vector<Screen> screens;
    int find(const std::string& name) const;              // -1: none
    int byRole(ScreenRole r) const;                       // the first screen with that role (-1: none)
    UiSounds sounds;                                      // the game's interface sounds (every screen and the pause menu)
    SoundUse startSound; float startFade = 1.5f; bool fadeWithSound = true;
    // getting into the game (after loading): the helmet fades in, the world shows as cyan block outlines sweeping out, colour fades in, the HUD glitches in (seconds each; 0: that step is left out)
    bool bootOn = true; float bootHelmet = 1.0f, bootWire = 2.0f, bootColor = 1.2f, bootHud = 1.2f;   // picking a file: this sound, and the screen fades to black (as long as the sound, or startFade s)
};
ScreenSet defaultScreens();                               // Main menu, Files, Options, Death, Credits
bool saveScreens(const std::string& path, const ScreenSet& s);
bool loadScreens(const std::string& path, ScreenSet& s);

} // namespace mc
