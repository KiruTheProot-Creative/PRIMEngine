#include <cctype>
#include "game.h"
#include "../core/vfs.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace mc {

// ------------------------------------------------------------------ keys
const char* actName(Act a) {
    static const char* n[] = { "Move forward", "Move back", "Move left", "Move right", "Jump", "Sprint", "Walk slowly", "Attack", "Lock-on", "Use", "Map", "Dodge (roll)", "Crouch", "Block (shield)", "Parry", "Shield bash", "Finisher", "Open the menu", "Magic wheel (hold)", "Cast the readied spell" };
    int i = (int)a; return i >= 0 && i < (int)Act::COUNT ? n[i] : "?";
}
const char* actKey(Act a) {
    static const char* n[] = { "forward", "back", "left", "right", "jump", "sprint", "walk", "attack", "lockon", "use", "map", "dodge", "crouch", "block", "parry", "bash", "finisher", "menu", "wheel", "cast" };
    int i = (int)a; return i >= 0 && i < (int)Act::COUNT ? n[i] : "?";
}
KeyBinds::KeyBinds() {
    static const int d[(int)Act::COUNT][2] = { { 'W', 0x26 }, { 'S', 0x28 }, { 'A', 0x25 }, { 'D', 0x27 }, { 0x20, 0 }, { 0x11, 0 }, { 0x10, 0 }, { 1, 0 },
                                               { 2, 0 }, { 'E', 0 }, { 'M', 0 }, { 'R', 0 }, { 'C', 0 }, { 'Q', 0 }, { 'V', 0 }, { 'G', 0 }, { 'F', 0 }, { 0x09, 0 }, { 'Z', 0 }, { 'X', 0 } };
    for (int i = 0; i < (int)Act::COUNT; i++) { key[i][0] = d[i][0]; key[i][1] = d[i][1]; }
}
void KeyBinds::set(Act a, int slot, int vk) {
    int i = (int)a; if (i < 0 || i >= (int)Act::COUNT || slot < 0 || slot > 1) return;
    if (vk) for (int j = 0; j < (int)Act::COUNT; j++) for (int s = 0; s < 2; s++) if (key[j][s] == vk && !(j == i && s == slot)) key[j][s] = 0;
    key[i][slot] = vk;
    for (auto& k : key) if (!k[0] && k[1]) { k[0] = k[1]; k[1] = 0; }   // the first slot is never empty while the second is not
}
const char* keyNameFallback(int vk) {
    switch (vk) {
    case 0: return "-"; case 1: return "Left mouse"; case 2: return "Right mouse"; case 4: return "Middle mouse"; case 5: return "Mouse 4"; case 6: return "Mouse 5";
    case 0x08: return "Backspace"; case 0x09: return "Tab"; case 0x0D: return "Enter"; case 0x10: return "Shift"; case 0x11: return "Ctrl"; case 0x12: return "Alt";
    case 0x14: return "Caps Lock"; case 0x1B: return "Esc"; case 0x20: return "Space"; case 0x21: return "Page Up"; case 0x22: return "Page Down"; case 0x23: return "End"; case 0x24: return "Home";
    case 0x25: return "Left"; case 0x26: return "Up"; case 0x27: return "Right"; case 0x28: return "Down"; case 0x2D: return "Insert"; case 0x2E: return "Delete";
    case 0xA0: return "Left Shift"; case 0xA1: return "Right Shift"; case 0xA2: return "Left Ctrl"; case 0xA3: return "Right Ctrl"; case 0xA4: return "Left Alt"; case 0xA5: return "Alt Gr";
    default: break;
    }
    static char buf[8][8]; static int at = 0; char* b = buf[at = (at + 1) % 8];
    if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) { b[0] = (char)vk; b[1] = 0; return b; }
    if (vk >= 0x70 && vk <= 0x87) { std::snprintf(b, 8, "F%d", vk - 0x6F); return b; }
    if (vk >= 0x60 && vk <= 0x69) { std::snprintf(b, 8, "Num %d", vk - 0x60); return b; }
    return "";
}

// ------------------------------------------------------------------ settings
bool Settings::load(const std::string& path) {
    VIn f(path); if (!f) return false;
    std::string k; bool hadRes = false; int keysVer = 1;
    while (f >> k) {
        if (k == "render_distance") f >> renderDistance; else if (k == "vertical_distance") f >> verticalDistance; else if (k == "distant_detail") f >> distantDetail; else if (k == "target_fps") f >> targetFps; else if (k == "max_fps") f >> maxFps; else if (k == "hide_hidden") { int v; f >> v; hideHidden = v != 0; }
        else if (k == "fov") f >> fov; else if (k == "mouse_sensitivity") f >> mouseSensitivity; else if (k == "sound_volume") f >> soundVolume; else if (k == "ui_scale") f >> uiScale;
        else if (k == "vsync") { int v; f >> v; vsync = v != 0; }
        else if (k == "share_card") { int v; f >> v; shareCard = v != 0; }
        else if (k == "block_preview") { int v; f >> v; blockPreview = v != 0; }
        else if (k == "time_of_day") f >> timeOfDay;
        else if (k == "day_minutes") f >> dayMinutes;
        else if (k == "day_cycle") { int v; f >> v; dayCycle = v != 0; }
        else if (k == "shadows") f >> shadowQuality;
        else if (k == "shadow_distance") f >> shadowDistance;
        else if (k == "shadow_soft") f >> shadowSoft; else if (k == "shadow_softness") f >> shadowSoftness;
        else if (k == "cloud_cover") f >> cloudCover;
        else if (k == "ground_fog") f >> groundFog;
        else if (k == "cloud_shadows") { int v; f >> v; cloudShadows = v != 0; }
        else if (k == "bloom") f >> bloom;
        else if (k == "cape_physics") { f >> capePhysics; capePhysics = std::clamp(capePhysics, 0, 3); }
        else if (k == "swaying") { int v; f >> v; swaying = v != 0; }
        else if (k == "reflections") f >> reflections;
        else if (k == "reflect_res") { f >> reflectRes; reflectRes = std::clamp(reflectRes, 0, 3); }
        else if (k == "anti_alias") { f >> antiAlias; antiAlias = std::clamp(antiAlias, 0, 2); }
        else if (k == "render_scale") { f >> renderScale; renderScale = std::clamp(renderScale, 0.25f, 2.f); }
        else if (k == "upscaler") { f >> upscaler; upscaler = std::clamp(upscaler, 0, 1); }
        else if (k == "render_mode") { f >> renderMode; renderMode = std::clamp(renderMode, 0, 2); }
        else if (k == "ds_height") { f >> dsHeight; dsHeight = std::clamp(dsHeight, 144, 720); }
        else if (k == "ds_bottom") { f >> dsBottom; dsBottom = std::clamp(dsBottom, 0.3f, 1.f); }
        else if (k == "up_sharpness") { f >> upSharp; upSharp = std::clamp(upSharp, 0.f, 1.f); }
        else if (k == "pixel_shadows") { f >> pixelShadows; if (pixelShadows != 16 && pixelShadows != 32) pixelShadows = 0; }
        else if (k == "probes") { f >> probes; probes = std::clamp(probes, 0, 2); }
        else if (k == "show_fps") { int v = 0; f >> v; showFps = v != 0; }
        else if (k == "ambient_occlusion") f >> ambientOcclusion;
        else if (k == "ao_strength") f >> aoStrength;
        else if (k == "bumps") f >> bumps; else if (k == "coat") f >> coat;
        else if (k == "connect_textures") { int v; f >> v; connectTextures = v != 0; }
        else if (k == "grass_distance") { f >> grassDistance; grassDistance = std::clamp(grassDistance, 0.f, 128.f); }
        else if (k == "materials") { int v; f >> v; materials = v != 0; }
        else if (k == "hud_glow") { int v; f >> v; hudGlow = v != 0; }
        else if (k == "eye_adapt") { int v; f >> v; eyeAdapt = v != 0; }
        else if (k == "film_fx") { int v; f >> v; filmFx = v != 0; }
        else if (k == "ray_tracing") { int v; f >> v; rayTracing = v != 0; }
        else if (k == "rt_reflections") { int v; f >> v; rtReflect = v != 0; }
        else if (k == "rt_objects") { int v; f >> v; rtObjects = v != 0; }
        else if (k == "rt_lamp_shadows") { int v; f >> v; rtShadows = v != 0; }
        else if (k == "lamp_blocks") { f >> lampBlocks; lampBlocks = std::clamp(lampBlocks, 0, 2); }
        else if (k == "lamp_fill") { f >> lampFill; lampFill = std::clamp(lampFill, 0.f, 1.f); }
        else if (k == "caustic_strength") { f >> causticStrength; causticStrength = std::clamp(causticStrength, 0.f, 3.f); }
        else if (k == "godrays") { f >> godrays; godrays = std::clamp(godrays, 0.f, 3.f); }
        else if (k == "water") { int a = 2, b = 1, c = 1, d = 1, e = 1; f >> a >> b >> c >> d >> e; waterCaustics = std::clamp(a, 0, 2); waterCausticsAbove = b != 0; waterShafts = c != 0; waterFoam = d != 0; visorDrops = e != 0; }
        else if (k == "focus_blur") { f >> focusBlur; focusBlur = std::clamp(focusBlur, 0.f, 1.f); }
        else if (k == "motion_blur") { f >> motionBlur; motionBlur = std::clamp(motionBlur, 0.f, 1.f); }
        else if (k == "light_shadows") { f >> lightShadows; lightShadows = std::clamp(lightShadows, 0, 128); }
        else if (k == "light_shadow_distance") { f >> lightShadowDist; lightShadowDist = std::clamp(lightShadowDist, 8.f, 256.f); }
        else if (k == "light_shadow_res") { f >> lightShadowRes; lightShadowRes = lightShadowRes <= 128 ? 128 : lightShadowRes <= 256 ? 256 : lightShadowRes <= 512 ? 512 : 1024; }
        else if (k == "lamp_distance") { f >> lampDistance; lampDistance = std::clamp(lampDistance, 16.f, 256.f); }
        else if (k == "light_fog") { int v; f >> v; lightFog = v != 0; }
        else if (k == "fog_grid") { int v; f >> v; fogGrid = v != 0; }
        else if (k == "lava_light") f >> lavaLight;
        else if (k == "bounce") f >> bounce;
        else if (k == "planar_floors") { int v; f >> v; planarFloors = v != 0; }
        else if (k == "reflect_water_only") { int v; f >> v; reflectWater = v != 0; }
        else if (k == "reflect_reuse") { int v; f >> v; reflectReuse = v != 0; }
        else if (k == "reflect_reach") { int r = 2; f >> r; reflectChunks = r <= 0 ? 5 : 32; reflectFar = r >= 2; }   // (the first way it was saved)
        else if (k == "reflect_chunks") { f >> reflectChunks; reflectChunks = std::clamp(reflectChunks, 1, 32); }
        else if (k == "reflect_far") { int v; f >> v; reflectFar = v != 0; }
        else if (k == "lens_flares") { int v; f >> v; lensFlares = v != 0; }
        else if (k == "guess_materials") { int v; f >> v; guessMaterials = v != 0; }
        else if (k == "shadow_res") { f >> shadowRes; hadRes = true; }
        else if (k == "brightness") f >> brightness;
        else if (k == "fullscreen") { int v; f >> v; fullscreen = v != 0; }
        else if (k == "volumes") f >> volWeapons >> volMovement >> volEnemies >> volWorld;
        else if (k == "volumes2") f >> volMenus >> volMusic;
        else if (k == "invert_y") { int v; f >> v; invertY = v != 0; }
        else if (k == "lock_mode") f >> lockMode;
        else if (k == "crouch_mode") f >> crouchMode;
        else if (k == "cave_culling") { int v; f >> v; caveCulling = v != 0; }
        else if (k == "screen_shake") f >> screenShake;
        else if (k == "flashes") { f >> flashes; flashes = std::max(0.f, std::min(1.f, flashes)); }
        else if (k == "keys_version") { f >> keysVer; }
        else if (k == "pad") { std::string n, b; f >> n >> b; for (int i = 0; i < (int)Act::COUNT; i++) if (n == actKey((Act)i)) pad.btn[i] = b == "-" ? -1 : padButtonFromKey(b); }
        else if (k == "pad_feel") { int inv = 0; f >> padDeadzone >> padLookSpeed >> inv >> padConfirm; padInvertY = inv != 0; padDeadzone = std::clamp(padDeadzone, 0.f, 0.6f); padLookSpeed = std::clamp(padLookSpeed, 0.1f, 4.f); padConfirm = std::clamp(padConfirm, 0, 2); }
        else if (k == "key") {
            std::string n; int a = 0, b = 0; f >> n >> a >> b;
            for (int i = 0; i < (int)Act::COUNT; i++) if (n == actKey((Act)i)) { keys.key[i][0] = a; keys.key[i][1] = b; }
        }
        else { std::string rest; std::getline(f, rest); }
    }
    if (keysVer < 2) {   // (files from before Crouch moved from X to C: an untouched X becomes C, if C is free)
        int ci = (int)Act::Crouch; bool cFree = true;
        for (int i = 0; i < (int)Act::COUNT; i++) if (i != ci && (keys.key[i][0] == 'C' || keys.key[i][1] == 'C')) cFree = false;
        if (cFree && keys.key[ci][0] == 'X' && keys.key[ci][1] == 0) keys.key[ci][0] = 'C';
    }
    if (!hadRes) shadowRes = shadowQuality == 1 ? 1536 : 2048;   // (older files: "normal" shadows were 1536, "high" 2048)
    shadowQuality = std::max(0, std::min(2, shadowQuality)); shadowRes = std::max(512, std::min(8192, shadowRes));
    brightness = std::max(0.3f, std::min(2.5f, brightness)); screenShake = std::max(0.f, std::min(2.f, screenShake)); lockMode = std::max(0, std::min(2, lockMode)); crouchMode = std::max(0, std::min(1, crouchMode));
    renderDistance = std::max(2, std::min(48, renderDistance)); verticalDistance = std::max(1, std::min(16, verticalDistance)); distantDetail = std::max(0, std::min(3, distantDetail));
    return true;
}
bool Settings::save(const std::string& path) const {
    SafeOut f(std::filesystem::u8path(path)); if (!f) return false;
    f << "render_distance " << renderDistance << "\nvertical_distance " << verticalDistance << "\ndistant_detail " << distantDetail << "\ntarget_fps " << targetFps << "\nmax_fps " << maxFps << "\nhide_hidden " << (hideHidden ? 1 : 0) << "\nfov " << fov << "\nmouse_sensitivity " << mouseSensitivity << "\nsound_volume " << soundVolume
      << "\nui_scale " << uiScale << "\nvsync " << (vsync ? 1 : 0) << "\nshare_card " << (shareCard ? 1 : 0) << "\nblock_preview " << (blockPreview ? 1 : 0)
      << "\ntime_of_day " << timeOfDay << "\nday_cycle " << (dayCycle ? 1 : 0) << "\nday_minutes " << dayMinutes << "\nshadows " << shadowQuality << "\nshadow_distance " << shadowDistance << "\nshadow_soft " << shadowSoft << "\nshadow_softness " << shadowSoftness
      << "\ncloud_cover " << cloudCover << "\nground_fog " << groundFog << "\ncloud_shadows " << (cloudShadows ? 1 : 0)
      << "\nbloom " << bloom << "\nswaying " << (swaying ? 1 : 0) << "\nreflections " << reflections << "\nreflect_res " << reflectRes << "\nanti_alias " << antiAlias << "\nrender_scale " << renderScale << "\nupscaler " << upscaler << "\nrender_mode " << renderMode << "\nds_height " << dsHeight << "\nds_bottom " << dsBottom << "\nup_sharpness " << upSharp << "\npixel_shadows " << pixelShadows << "\nprobes " << probes << "\nshow_fps " << (showFps ? 1 : 0)
      << "\nambient_occlusion " << ambientOcclusion << "\nao_strength " << aoStrength
      << "\nconnect_textures " << (connectTextures ? 1 : 0) << "\ngrass_distance " << grassDistance << "\nbumps " << bumps << "\ncoat " << coat << "\nmaterials " << (materials ? 1 : 0) << "\nhud_glow " << (hudGlow ? 1 : 0) << "\nguess_materials " << (guessMaterials ? 1 : 0)
      << "\nshadow_res " << shadowRes << "\nbrightness " << brightness << "\nfullscreen " << (fullscreen ? 1 : 0)
      << "\nreflect_water_only " << (reflectWater ? 1 : 0) << "\ncape_physics " << capePhysics << "\nflashes " << flashes << "\nvolumes " << volWeapons << " " << volMovement << " " << volEnemies << " " << volWorld << "\nvolumes2 " << volMenus << " " << volMusic << "\ninvert_y " << (invertY ? 1 : 0) << "\nlock_mode " << lockMode << "\ncrouch_mode " << crouchMode << "\ncave_culling " << (caveCulling ? 1 : 0) << "\nscreen_shake " << screenShake << "\neye_adapt " << (eyeAdapt ? 1 : 0) << "\nfilm_fx " << (filmFx ? 1 : 0) << "\nlight_shadows " << lightShadows << "\nlight_shadow_distance " << lightShadowDist << "\nlight_shadow_res " << lightShadowRes << "\nlamp_distance " << lampDistance << "\nlight_fog " << (lightFog ? 1 : 0) << "\nfog_grid " << (fogGrid ? 1 : 0) << "\nlava_light " << lavaLight << "\nbounce " << bounce << "\nplanar_floors " << (planarFloors ? 1 : 0) << "\nreflect_reuse " << (reflectReuse ? 1 : 0) << "\nreflect_chunks " << reflectChunks << "\nreflect_far " << (reflectFar ? 1 : 0) << "\nlens_flares " << (lensFlares ? 1 : 0) << "\nmotion_blur " << motionBlur << "\nfocus_blur " << focusBlur << "\nray_tracing " << (rayTracing ? 1 : 0) << "\nrt_reflections " << (rtReflect ? 1 : 0) << "\nrt_objects " << (rtObjects ? 1 : 0) << "\nrt_lamp_shadows " << (rtShadows ? 1 : 0) << "\nlamp_blocks " << lampBlocks << "\nlamp_fill " << lampFill << "\nwater " << waterCaustics << " " << (waterCausticsAbove ? 1 : 0) << " " << (waterShafts ? 1 : 0) << " " << (waterFoam ? 1 : 0) << " " << (visorDrops ? 1 : 0) << "\ncaustic_strength " << causticStrength << "\ngodrays " << godrays << "\n";
    f << "keys_version 2\n";
    for (int i = 0; i < (int)Act::COUNT; i++) f << "key " << actKey((Act)i) << " " << keys.key[i][0] << " " << keys.key[i][1] << "\n";
    for (int i = 0; i < (int)Act::COUNT; i++) if (padActBindable((Act)i)) f << "pad " << actKey((Act)i) << " " << (pad.btn[i] >= 0 ? padButtonKey((PadButton)pad.btn[i]) : "-") << "\n";
    f << "pad_feel " << padDeadzone << " " << padLookSpeed << " " << (padInvertY ? 1 : 0) << " " << padConfirm << "\n";
    return f.done();
}

// ------------------------------------------------------------------ player (creative mode)
void Player::applySize(const PlayerRules& r) {
    height = std::clamp((double)r.height, 0.2, 8.0); halfW = std::clamp((double)r.width, 0.1, 8.0) * 0.5;
    eyeH = std::clamp((double)r.eyeHeight, 0.05, height - 0.02); stepH = std::clamp((double)r.stepHeight, 0.0, height * 0.75);
    if (crouched) { double k = std::clamp((double)r.crouchHeight, 0.3, 1.0); height *= k; eyeH *= k; stepH = std::min(stepH, height * 0.5); }
}
void Player::look(double dx, double dy) {
    yaw += dx; pitch = std::max(-1.55, std::min(1.55, pitch - dy));
}

void Player::update(const World& w, const Controls& c, double dt, const PlayerRules& r) {
    V3 fw{ std::sin(yaw), 0, std::cos(yaw) }, rt{ std::cos(yaw), 0, -std::sin(yaw) }, mv{ 0, 0, 0 };
    if (c.forward) mv += fw;
    if (c.back) mv = mv - fw;
    if (c.right) mv += rt;
    if (c.left) mv = mv - rt;
    double stickAmt = 1;
    if (c.stick) { mv = fw * (double)c.stickY + rt * (double)c.stickX; stickAmt = std::min(1.0, length(mv)); }
    double speed = flying ? (c.sprint ? 21.6 : 10.9) : c.crouch ? std::max(0.05f, r.crouchSpeed) : c.targeting ? std::max(0.05f, r.targetSpeed) * c.targetMul : (c.sneak ? r.walkSpeed * 0.3 : (c.sprint && r.canSprint) ? r.sprintSpeed : r.walkSpeed) * std::clamp(c.groundMul, 0.1, 2.0);   // blocks per second
    bool jumpEdge = c.jump && !jumpPrev; jumpPrev = c.jump;
    jumpedOut = false;
    if (length(mv) > 0) mv = normalize(mv) * speed * (c.stick ? std::clamp(stickAmt * 1.25, 0.3, 1.0) : 1.0);   // (a stick pushed a little: slower)
    if (c.orbit && !flying && (c.left != c.right) && !c.forward && !c.back) {   // lock-on: around the target, keeping the distance
        V3 p{ feet.x - c.orbitAround.x, 0, feet.z - c.orbitAround.z }; double rr = std::sqrt(p.x * p.x + p.z * p.z);
        if (rr > 0.3 && dt > 1e-6) {
            double th = (c.right ? 1 : -1) * speed * dt / rr, cs = std::cos(th), sn = std::sin(th);
            V3 q{ p.x * cs - p.z * sn, 0, p.x * sn + p.z * cs };
            mv = (q - p) * (1 / dt);
        }
    }
    if (flying) {
        // flying: quick to start and stop, Space up, Shift down
        double k = std::min(1.0, dt * 12);
        vel.x += (mv.x - vel.x) * k; vel.z += (mv.z - vel.z) * k;
        double vy = (c.jump ? 7.5 : 0) - (c.sneak ? 7.5 : 0);
        vel.y += (vy - vel.y) * k;
    } else if (c.swim) {
        // swimming with the body's swim clips (the game says how fast and where): eases into the strokes, floats at the surface
        double k = std::min(1.0, dt * 3.5);
        vel.x += (c.swimVel.x - vel.x) * k; vel.z += (c.swimVel.z - vel.z) * k;
        if (c.swim == 1) { double want = std::clamp((c.floatFeetY - feet.y) * 5, -3.0, 3.0); vel.y += (want - vel.y) * std::min(1.0, dt * 6); }
        else vel.y += (c.swimVel.y - vel.y) * k;
    } else if (int liq = r.freeInLiquid ? 0 : w.liquidAt({ feet.x, feet.y + 0.6, feet.z })) {   // (the Gravity Suit moves as on land)
        // swimming: slow, you sink a little, Space swims up; lava is much thicker
        double k = liq == 2 ? 0.3 : 0.55;
        vel.x = mv.x * k; vel.z = mv.z * k;
        vel.y = std::max(vel.y - (liq == 2 ? 3.0 : 6.0) * dt, liq == 2 ? -0.8 : -2.2);
        double swimUp = liq == 2 ? 1.2 : 3.2;
        if (c.jump && vel.y < swimUp) vel.y = std::min(vel.y + (liq == 2 ? 10.0 : 22.0) * dt, swimUp);   // (never slows down a jump out)
        if (c.sneak) vel.y = std::max(vel.y - 10.0 * dt, -3.0);
        bool headOut = !w.liquidAt(eye()), wall = false;
        if (c.jump && headOut && length(mv) > 0) {   // swimming into a ledge with Space held: climb out on its own
            V3 d = normalize(mv) * (halfW + 0.2);
            wall = w.solidAt((int)std::floor(feet.x + d.x), (int)std::floor(feet.y + 0.7), (int)std::floor(feet.z + d.z));
        }
        if (c.jump && headOut && (jumpEdge || onGround || wall) && vel.y < 3.5) {   // head above the surface: jump out (onto a ledge, too)
            double h = std::max(0.1f, r.jumpHeight) + 0.75;   // a normal jump, from the feet's depth under the surface (a ledge one block up is in reach)
            vel.y = std::sqrt(2 * r.gravity * h) * (liq == 2 ? 0.7 : 1.0);
            jumpedOut = true;
        }
    } else {
        {   // on foot: gets up to speed and slows down over a moment (not in one frame); in the air you steer less (momentum)
            bool moving = length(mv) > 0;
            double accRate = std::max(speed, 0.1) / std::max(1e-3, (double)r.accelTime), stopRate = std::max((double)r.walkSpeed, 0.1) / std::max(1e-3, (double)r.stopTime);
            double rate = moving ? accRate : stopRate;
            if (moving && vel.x * mv.x + vel.z * mv.z < 0) rate = std::max(accRate, stopRate);   // (turning back: as quick as stopping)
            if ((moving && r.accelTime <= 1e-3) || (!moving && r.stopTime <= 1e-3)) rate = 1e9;   // (0: at once)
            if (!onGround) rate *= std::clamp((double)r.airControl, 0.0, 1.0);
            double dx = mv.x - vel.x, dz = mv.z - vel.z, dl = std::sqrt(dx * dx + dz * dz), most = rate * dt;
            if (dl > most && dl > 1e-9) { dx *= most / dl; dz *= most / dl; }
            vel.x += dx; vel.z += dz;
        }
        if (dashT > 0) { vel.x = dashVel.x + mv.x * 0.15; vel.z = dashVel.z + mv.z * 0.15; dashT -= dt; }   // a dash: sideways until you land
        if (c.push) { vel.x = c.pushVel.x; vel.z = c.pushVel.z; }   // (a roll: it moves you, not the keys)
        vel.y = std::max(vel.y - (double)r.gravity * dt, -78.0);
        int wade = r.freeInLiquid || onGround ? 0 : w.liquidAt({ feet.x, feet.y + 0.15, feet.z });   // bobbing at the surface (between swim strokes)
        if (c.jump && onGround) vel.y = r.jumpSpeed();   // default about 1.25 blocks high
        else if (wade && jumpEdge && vel.y < 3.5 && !w.liquidAt(eye())) {   // a jump out of the water, as when swimming
            vel.y = std::sqrt(2 * r.gravity * (std::max(0.1f, r.jumpHeight) + 0.75)) * (wade == 2 ? 0.7 : 1.0); jumpedOut = true;
        }
    }
    feet = w.moveBox(feet, vel, halfW, height, dt, onGround, flying ? 0.0 : stepH, 0.6);   // walking climbs half blocks and stairs by itself
    if (dashT > 0) { if (!onGround) dashAir = true; else if (dashAir) dashT = 0; }   // the dash ends on landing
    if (flying) dashT = 0;
    if (flying && onGround && c.sneak) flying = false;   // land by flying down onto the ground
}

// ------------------------------------------------------------------ undo / redo
void EditHistory::push(std::vector<Edit>&& g) {
    if (g.empty()) return;
    undos.push_back(std::move(g)); if (undos.size() > 1000) undos.erase(undos.begin());
    redos.clear();
}
bool EditHistory::undo(World& w) {
    if (undos.empty()) return false;
    auto g = std::move(undos.back()); undos.pop_back();
    for (auto it = g.rbegin(); it != g.rend(); ++it) { w.keepWet = wetOf(it->before); w.set(it->x, it->y, it->z, it->before); w.keepWet = false; }
    redos.push_back(std::move(g)); return true;
}
bool EditHistory::redo(World& w) {
    if (redos.empty()) return false;
    auto g = std::move(redos.back()); redos.pop_back();
    for (auto& e : g) { w.keepWet = wetOf(e.after); w.set(e.x, e.y, e.z, e.after); w.keepWet = false; }
    undos.push_back(std::move(g)); return true;
}

// ------------------------------------------------------------------ game settings (game/game.txt)
bool GameSettings::save(const std::string& path) const {
    SafeOut f(path); if (!f) return false;
    const PlayerRules& p = player;
    f << "name " << name << "\nstart_world " << (startWorld.empty() ? "-" : startWorld) << "\nlast_world " << (lastWorld.empty() ? "-" : lastWorld)
      << "\nplayer_width " << p.width << "\nplayer_height " << p.height << "\neye_height " << p.eyeHeight << "\nstep_height " << p.stepHeight
      << "\nwalk_speed " << p.walkSpeed << "\nsprint_speed " << p.sprintSpeed << "\nmove_feel " << p.accelTime << " " << p.stopTime << " " << p.airControl << "\njump_height " << p.jumpHeight << "\ngravity " << p.gravity
      << "\nmax_health " << p.maxHealth << "\nlava_damage " << p.lavaDamage << "\nvoid_depth " << p.voidDepth << "\nrespawn_delay " << p.respawnDelay
      << "\nfall_damage " << p.fallDamage << "\ncan_sprint " << (p.canSprint ? 1 : 0) << "\ncrouch " << p.crouchHeight << " " << p.crouchSpeed << "\ntarget_speed " << p.targetSpeed
      ;
    f << "\nstamina " << p.maxStamina << " " << p.staminaRegen << " " << p.staminaDelay << " " << (p.staminaLimits ? 1 : 0) << " " << p.costRoll << " " << p.costBackstep << " " << p.costLight << " " << p.costHeavy << " " << p.costBash << " " << p.costJump << " " << p.costSprint
      << "\nmana " << p.maxMana;
    f << "\nbody " << p.bodyScale << " " << 0 << " " << p.bodyTurn << "\nhead_follow " << p.headFollow << "\nbody_model " << (p.bodyModel.empty() ? "-" : p.bodyModel) << "\nhair_style " << (p.hairStyle.empty() ? "-" : p.hairStyle) << "\n";
    for (const WeaponDef& w : weapons) f << "weapon " << weaponLine(w) << "\n";
    f << "equip " << escText(equipSword.empty() ? "-" : equipSword) << " " << escText(equipShield.empty() ? "-" : equipShield) << "\n";
    f << "hip_lantern " << escText(lantern.model.empty() ? "-" : lantern.model) << " " << lantern.size << " " << lantern.at[0] << " " << lantern.at[1] << " " << lantern.at[2] << " " << lantern.light << " " << lantern.color << "\n";
    f << "play_gear " << playGear.text() << "\n";
    f << "sheathe_after " << sheatheAfter << "\n";
    f << "speeds_version 3\n";
    f << "title_screen " << (titleScreen ? 1 : 0) << " " << titleLoop << " " << escText(titleFont.empty() ? "-" : titleFont) << " " << escText(titleMusic.empty() ? "-" : titleMusic) << "\n";
    f << "title_times " << titleBloom << " " << titleBurnIn << " " << titleMenuIn << "\n";
    f << "title_world " << escText(titleWorld.empty() ? "-" : titleWorld) << " " << titleNight.nightIn << " " << titleNight.lantern << " " << titleNight.series << " " << titleNight.burn << " " << titleNight.menu << " " << titleNight.entry << "\n";
    f << "title_texts " << escText(titleSplash1) << " " << escText(titleSplash2) << " " << escText(titleFranchise) << " " << escText(titleName) << "\n";
    return f.done();
}
bool GameSettings::load(const std::string& path) {
    VIn f(path); if (!f) return false;
    std::string k; PlayerRules& p = player; int speedsVer = 1;
    while (f >> k) {
        if (k == "name") { f >> std::ws; std::getline(f, name); }
        else if (k == "start_world") { f >> std::ws; std::getline(f, startWorld); if (startWorld == "-") startWorld.clear(); }
        else if (k == "last_world") { f >> std::ws; std::getline(f, lastWorld); if (lastWorld == "-") lastWorld.clear(); }
        else if (k == "map_from_cameras") { int v; f >> v; }   // (an old setting: rooms always come from map cameras now)
        else if (k == "player_width") f >> p.width; else if (k == "player_height") f >> p.height; else if (k == "eye_height") f >> p.eyeHeight;
        else if (k == "step_height") f >> p.stepHeight;
        else if (k == "walk_speed") f >> p.walkSpeed; else if (k == "sprint_speed") f >> p.sprintSpeed; else if (k == "jump_height") f >> p.jumpHeight;
        else if (k == "gravity") f >> p.gravity; else if (k == "max_health") f >> p.maxHealth; else if (k == "lava_damage") f >> p.lavaDamage;
        else if (k == "void_depth") f >> p.voidDepth; else if (k == "respawn_delay") f >> p.respawnDelay; else if (k == "fall_damage") f >> p.fallDamage;
        else if (k == "can_sprint") { int v; f >> v; p.canSprint = v != 0; }
        else if (k == "stamina") { int lim = 1; f >> p.maxStamina >> p.staminaRegen >> p.staminaDelay >> lim >> p.costRoll >> p.costBackstep >> p.costLight >> p.costHeavy >> p.costBash >> p.costJump >> p.costSprint; p.staminaLimits = lim != 0; p.maxStamina = std::clamp(p.maxStamina, 1.f, 10000.f); }
        else if (k == "mana") { f >> p.maxMana; p.maxMana = std::clamp(p.maxMana, 0.f, 10000.f); }
        else if (k == "target_speed") { f >> p.targetSpeed; p.targetSpeed = std::clamp(p.targetSpeed, 0.05f, 20.f); }
        else if (k == "crouch") { f >> p.crouchHeight >> p.crouchSpeed; p.crouchHeight = std::clamp(p.crouchHeight, 0.3f, 1.f); p.crouchSpeed = std::clamp(p.crouchSpeed, 0.05f, 20.f); }
        else if (k == "move_feel") { f >> p.accelTime >> p.stopTime >> p.airControl; p.accelTime = std::clamp(p.accelTime, 0.f, 2.f); p.stopTime = std::clamp(p.stopTime, 0.f, 2.f); p.airControl = std::clamp(p.airControl, 0.f, 1.f); }
        else if (k == "head_follow") { f >> p.headFollow; p.headFollow = std::clamp(p.headFollow, 0.f, 1.f); }
        else if (k == "body") { float back; f >> p.bodyScale >> back >> p.bodyTurn; }
        else if (k == "weapon") { std::string rest; std::getline(f, rest); WeaponDef w; if (weaponFromLine(rest, w)) weapons.push_back(w); }
        else if (k == "title_screen") { int on = 1; std::string a, b; f >> on >> titleLoop >> a >> b; titleScreen = on != 0; titleLoop = std::clamp(titleLoop, 0.f, 3600.f); titleFont = unescText(a); titleMusic = unescText(b); if (titleFont == "-") titleFont.clear(); if (titleMusic == "-") titleMusic.clear(); }
        else if (k == "title_times") { f >> titleBloom >> titleBurnIn >> titleMenuIn; titleBloom = std::clamp(titleBloom, 7.f, 120.f); titleBurnIn = std::clamp(titleBurnIn, titleBloom + 0.5f, 180.f); titleMenuIn = std::clamp(titleMenuIn, titleBurnIn + 1.f, 240.f); }
        else if (k == "title_world") { std::string a; TitleNight n; f >> a >> n.nightIn >> n.lantern >> n.series >> n.burn >> n.menu >> n.entry; titleWorld = a == "-" ? std::string() : unescText(a); if (f) titleNight = n; titleNight.tidy(); }
        else if (k == "title_texts") { std::string a, b, c, d; f >> a >> b >> c >> d; auto u = [](const std::string& x) { return x == "-" ? std::string() : unescText(x); }; titleSplash1 = u(a); titleSplash2 = u(b); titleFranchise = u(c); titleName = u(d); }
        else if (k == "speeds_version") f >> speedsVer;
        else if (k == "play_gear") { std::string rest; std::getline(f, rest); playGear.parse(rest); }
        else if (k == "sheathe_after") { f >> sheatheAfter; sheatheAfter = std::clamp(sheatheAfter, 0.f, 600.f); }
        else if (k == "hip_lantern") { std::string a; f >> a >> lantern.size >> lantern.at[0] >> lantern.at[1] >> lantern.at[2] >> lantern.light >> lantern.color; lantern.model = a == "-" ? "" : unescText(a); lantern.size = std::clamp(lantern.size, 0.1f, 3.f); }
        else if (k == "equip") { std::string a, b; f >> a >> b; equipSword = unescText(a); equipShield = unescText(b); if (equipSword == "-") equipSword.clear(); if (equipShield == "-") equipShield.clear(); }
        else if (k == "body_model") { f >> std::ws; std::getline(f, p.bodyModel); if (!p.bodyModel.empty() && p.bodyModel.back() == '\r') p.bodyModel.pop_back(); if (p.bodyModel == "-") p.bodyModel.clear(); }
        else if (k == "hair_style") { f >> p.hairStyle; if (p.hairStyle == "-") p.hairStyle.clear(); }
        else { std::string rest; std::getline(f, rest); }
    }
    if (speedsVer < 2 && std::fabs(p.walkSpeed - 4.32f) < 1e-3f && std::fabs(p.sprintSpeed - 5.61f) < 1e-3f) p.walkSpeed = 3.02f;   // (the first default jog, never changed: the slower new one)
    if (speedsVer < 3 && std::fabs(p.sprintSpeed - 3.93f) < 1e-3f) p.sprintSpeed = 5.61f;   // (the sprint slowed with it for a day: a sprint again)
    return true;
}

// ------------------------------------------------------------------ play mode
void PlayState::start(Player& p, const PlayerRules& r, V3 spawn, double spawnYaw) {
    health = r.maxHealth; deadFor = -1; hurtFlash = 0; falling = false; cause = "";
    p.feet = spawn; p.vel = { 0, 0, 0 }; p.yaw = spawnYaw; p.pitch = 0; p.flying = false; p.onGround = false;
}
PlayState::Event PlayState::tick(const World& w, Player& p, const PlayerRules& r, V3 spawn, double spawnYaw, double dt) {
    hurtFlash = std::max(0.0, hurtFlash - dt);
    if (dead()) {
        deadFor += dt;
        if (deadFor >= r.respawnDelay) { start(p, r, spawn, spawnYaw); return Respawned; }
        return Nothing;
    }
    float before = health;
    if (w.liquidAt({ p.feet.x, p.feet.y + 0.3, p.feet.z }) == 2) { health -= r.lavaDamage * (float)dt; cause = "burned in lava"; }
    // falling: remember where it started, hurt on landing
    if (!p.onGround && p.vel.y < 0 && !w.liquidAt({ p.feet.x, p.feet.y + 0.3, p.feet.z })) { if (!falling) { falling = true; fallStart = p.feet.y; } }
    else if (falling) {
        falling = false; double h = fallStart - p.feet.y;
        if (p.onGround && r.fallDamage > 0 && h > 4) { health -= r.fallDamage * r.damageTaken * (float)(h - 4); cause = "fell too far"; }
    }
    if (p.feet.y < r.voidDepth) { health = 0; cause = "fell out of the world"; }
    if (health < before) hurtFlash = 0.4;
    if (health <= 0) { health = 0; deadFor = 0; deaths++; p.vel = { 0, 0, 0 }; return Died; }
    return health < before ? Hurt : Nothing;
}

// ------------------------------------------------------------------ world info (world.txt)
static std::string escLook(std::string s) { for (size_t p; (p = s.find(' ')) != std::string::npos;) s.replace(p, 1, "%20"); return s.empty() ? "-" : s; }
static std::string unescLook(std::string s) { if (s == "-") return ""; for (size_t p; (p = s.find("%20")) != std::string::npos;) s.replace(p, 3, " "); return s; }
const char* lightStyleName(LightStyle s) {
    switch (s) { case LightStyle::UE: return "UE"; case LightStyle::Prime: return "PRIME"; case LightStyle::Hunters: return "HUNTERS"; default: return "CLASSIC"; }
}
const char* lightStyleHint(LightStyle s) {
    switch (s) {
    case LightStyle::UE: return "Realistic, Unreal-like: physically based shine (rough and polished metal, a sheen on everything at grazing angles),\nsoft shadows, deeper corner shading and the film tone curve. The heaviest.";
    case LightStyle::Prime: return "Metroid Prime (GameCube): soft painted light without bumpy pixels, the rooms' ambient colour in charge,\nbig glow on glowing things. Lamp shadows are baked once (blocks only) - cheaper than CLASSIC.";
    case LightStyle::Hunters: return "Metroid Prime Hunters (DS): lamps light the world block by block (never through walls), stepped shading,\nonly characters cast shadows, banded fog. The cheapest. Goes well with the DS mode.";
    default: return "The engine's own light: real-time lamp shadows, everything as it is now.";
    }
}
bool WorldInfo::save(const std::string& dir) const {
    std::error_code ec; std::filesystem::create_directories(dir, ec);
    SafeOut f(dir + "/world.txt"); if (!f) return false;
    f.precision(17);
    f << "name " << name << "\ngenerator " << genKind << "\nlayers " << layers.size();
    for (auto& l : layers) f << " " << escText(l.first) << " " << l.second;   // (names with a space were read back wrong)
    if (genKind == Generator::Terrain) f << "\n" << terrainText(terrain);
    f << "\nplayer " << player.feet.x << " " << player.feet.y << " " << player.feet.z << " " << player.yaw << " " << player.pitch << " " << (player.flying ? 1 : 0) << "\nhotbar " << hotSel;
    for (auto& h : hotbar) { std::string e = h; for (size_t p; (p = e.find(' ')) != std::string::npos;) e.replace(p, 1, "%20"); f << " " << (e.empty() ? "-" : e); }   // names may have spaces
    f << "\nweather " << weather << " " << (autoWeather ? 1 : 0) << "\nenvironment " << environment << "\ntrue_dark " << (trueDark ? 1 : 0) << "\nnight_dark " << nightDark << "\n";
    if (lightStyle != LightStyle::Classic) f << "light_style " << (int)lightStyle << "\n";
    if (!smoothFaceted) f << "smooth_look rounded\n";
    f << "dark_outline " << darkOutline << "\n";
    f << "hill_fog " << hillFog.amount << " " << hillFog.low << " " << hillFog.high << " " << hillFog.cover << " " << hillFog.patch << " " << hillFog.drift << " " << (hillFog.comes ? 1 : 0) << "\n";
    f << "min_light " << minLight << " " << minLightColor << "\nstart_hour " << startHour << " " << (keepClock ? 1 : 0) << "\n";
    if (hasSpawn) f << "spawn " << spawn.x << " " << spawn.y << " " << spawn.z << " " << spawnYaw << "\n";
    f << "look " << escLook(look) << "\n";
    for (auto& z : zones) { f << "zone " << z.env << " " << z.lo.x << " " << z.lo.y << " " << z.lo.z << " " << z.hi.x << " " << z.hi.y << " " << z.hi.z << " " << z.name << "\n"; if (!z.look.empty()) f << "zonelook " << escLook(z.look) << "\n"; if (z.dark) f << "zonedark " << z.deep << "\n"; if (z.drawn()) { f << "zonepts " << z.pts.size(); for (const MapPt& p : z.pts) f << " " << p.x << " " << p.z; f << "\n"; } if (z.beacon) f << "zonebeacon " << z.beacon << "\n"; if (z.shifter) f << "zoneshifter 1\n"; }
    packRulesSave(f, packs);
    return f.done();
}
float HillFog::now(float hour, float rain, float wet, float weatherFog) const {
    if (!comes) return std::clamp(amount, 0.f, 1.f);
    const float m = std::exp(-std::pow((hour - 7) / 2.f, 2.f)), e = std::exp(-std::pow((hour - 20.5f) / 1.5f, 2.f));
    return std::clamp(amount, 0.f, 1.f) * std::clamp(std::max({ m, e * 0.7f, rain * 0.9f, wet * 0.8f, (weatherFog - 1) / 3 }), 0.f, 1.f);
}
float HillFog::billows() const { return high - low < 24 ? std::max(1.f, std::round(period() / 48)) : 0.f; }
float HillFog::denser() const { return std::clamp(15.f / std::max(high - low, 2.f), 1.f, 5.f); }
float HillFog::period() const { return 14400.f / std::max(1.f, std::round(14400.f / (std::clamp(patch, 20.f, 400.f) * 4))); }
bool WorldInfo::load(const std::string& dir) {
    VIn f(dir + "/world.txt"); if (!f) return false;
    zones.clear(); packs.clear();
    std::string k;
    while (f >> k) {
        if (k == "name") { f >> std::ws; std::getline(f, name); }
        else if (k == "generator") f >> genKind;
        else if (k == "tg") { std::string sub, rest; f >> sub; std::getline(f, rest); std::istringstream in(rest); terrainLine(terrain, sub, in); }
        else if (k == "layers") { size_t n = 0; f >> n; layers.clear(); for (size_t i = 0; i < n && i < 64; i++) { std::string b; int t; f >> b >> t; layers.push_back({ unescText(b), t }); } }
        else if (k == "player") { int fl = 1; f >> player.feet.x >> player.feet.y >> player.feet.z >> player.yaw >> player.pitch >> fl; player.flying = fl != 0; }
        else if (k == "hotbar") { f >> hotSel; for (auto& h : hotbar) { f >> h; if (h == "-") h.clear(); for (size_t p; (p = h.find("%20")) != std::string::npos;) h.replace(p, 3, " "); } hotSel = std::max(0, std::min(8, hotSel)); }
        else if (k == "weather") { int a = 0; f >> weather >> a; autoWeather = a != 0; }
        else if (k == "environment") f >> environment;
        else if (k == "true_dark") { int v; f >> v; trueDark = v != 0; }
        else if (k == "smooth_look") { std::string v; f >> v; smoothFaceted = v != "rounded"; }
        else if (k == "light_style") { int v = 0; f >> v; lightStyle = v > 0 && v < (int)LightStyle::COUNT ? (LightStyle)v : LightStyle::Classic; }
        else if (k == "night_dark") { f >> nightDark; nightDark = std::clamp(nightDark, 0.f, 1.f); }
        else if (k == "hill_fog") { HillFog h; int c = 0; if (f >> h.amount >> h.low >> h.high >> h.cover >> h.patch >> h.drift >> c) { h.comes = c != 0; h.amount = std::clamp(h.amount, 0.f, 1.f); h.cover = std::clamp(h.cover, 0.f, 1.f); h.patch = std::clamp(h.patch, 20.f, 400.f); h.high = std::max(h.high, h.low + 2); hillFog = h; } }
        else if (k == "dark_outline") { f >> darkOutline; darkOutline = std::clamp(darkOutline, 0, 1); }
        else if (k == "min_light") { f >> minLight >> minLightColor; minLight = std::clamp(minLight, 0.f, 1.f); }
        else if (k == "start_hour") { int kc = 0; f >> startHour >> kc; keepClock = kc != 0; startHour = std::clamp(startHour, 0.f, 23.99f); }
        else if (k == "look") { std::string l; f >> l; look = unescLook(l); }
        else if (k == "zonedark") { float d = 24; f >> d; if (!zones.empty()) { zones.back().dark = true; zones.back().deep = std::clamp(d, 1.f, 1000.f); } }
        else if (k == "zonepts") { std::string rest; std::getline(f, rest); std::istringstream in(rest); size_t n = 0; std::vector<MapPt> v; in >> n; for (MapPt p; v.size() < n && v.size() < 4096 && in >> p.x >> p.z;) v.push_back(p); outlineTidy(v); if (!zones.empty() && v.size() >= 3) { zones.back().pts = v; zones.back().fit(); } }
        else if (k == "pack") { std::string rest; std::getline(f, rest); PackRule r; if (packs.size() < 64 && packRuleLine(rest, r)) packs.push_back(r); }
        else if (k == "zoneshifter") { int on = 0; f >> on; if (!zones.empty()) zones.back().shifter = on != 0; }
        else if (k == "zonebeacon") { uint32_t b = 0; f >> b; if (!zones.empty()) zones.back().beacon = b; }
        else if (k == "zonelook") { std::string l; f >> l; if (!zones.empty()) zones.back().look = unescLook(l); }
        else if (k == "spawn") { f >> spawn.x >> spawn.y >> spawn.z >> spawnYaw; hasSpawn = true; }
        else if (k == "zone") { EnvZone z; f >> z.env >> z.lo.x >> z.lo.y >> z.lo.z >> z.hi.x >> z.hi.y >> z.hi.z >> std::ws; std::getline(f, z.name); zones.push_back(z); }
        else { std::string rest; std::getline(f, rest); }
    }
    return true;
}
void WorldInfo::applyGenerator(Generator& g, const BlockRegistry& r) const {
    g.kind = genKind; g.layers.clear(); g.terrain.reset();
    if (genKind == Generator::Terrain) g.terrain = std::make_shared<TerrainGen>(terrain, r);
    for (auto& l : layers) { BlockId id = r.find(l.first); if (l.second > 0) g.layers.push_back({ id, l.second }); }
}


// text in a one-line file field: spaces, % and line breaks escaped ("-": empty)
std::string escText(const std::string& s) {
    std::string o;
    for (char c : s) { if (c == '%') o += "%25"; else if (c == ' ') o += "%20"; else if (c == '\n') o += "%0A"; else if (c == '\r') {} else if (c == '\t') o += "%09"; else o += c; }
    return o.empty() ? "-" : o;
}
std::string unescText(const std::string& s) {
    if (s == "-") return "";
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '%' && i + 2 < s.size() && std::isxdigit((unsigned char)s[i + 1]) && std::isxdigit((unsigned char)s[i + 2])) { o += (char)std::stoi(s.substr(i + 1, 2), nullptr, 16); i += 2; }
        else o += s[i];
    }
    return o;
}

} // namespace mc
