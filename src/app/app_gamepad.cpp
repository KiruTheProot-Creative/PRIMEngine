// app_gamepad.cpp : part of App (app.h) - controllers through SDL3 (Xbox, PlayStation, the Switch Pro Controller and more):
// reading the one plugged in, the actions its buttons do, the sticks moving the hero and the camera, and moving through the menus.
// gamepad.h has the plain parts (names, bindings, the menus' repeats). Without SDL (PRIM_GAMEPADS off) there are no controllers.
#include "app.h"
#ifdef PRIM_GAMEPADS
#include <SDL3/SDL.h>
#endif

void App::PadInit() {
#ifdef PRIM_GAMEPADS
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");   // (SDL has no window of its own here: the app checks that it is in front)
        padOk = SDL_InitSubSystem(SDL_INIT_GAMEPAD);
        Log(padOk ? "controllers: ready (SDL " + std::to_string(SDL_MAJOR_VERSION) + "." + std::to_string(SDL_MINOR_VERSION) + ")" : std::string("controllers: SDL didn't start: ") + SDL_GetError());
#endif
    }
void App::PadShutdown() {
#ifdef PRIM_GAMEPADS
        if (padDev) SDL_CloseGamepad((SDL_Gamepad*)padDev); padDev = nullptr;
        if (padOk) SDL_QuitSubSystem(SDL_INIT_GAMEPAD); padOk = false;
#endif
    }

void App::PadPoll(float dt) {
#ifdef PRIM_GAMEPADS
        if (!padOk) return;
        SDL_Event e;
        auto openFirst = [&] {
            int n = 0; SDL_JoystickID* ids = SDL_GetGamepads(&n);
            for (int i = 0; i < n && !padDev; i++) padDev = SDL_OpenGamepad(ids[i]);
            SDL_free(ids);
            if (padDev) { const char* nm = SDL_GetGamepadName((SDL_Gamepad*)padDev); Toast(std::string(nm ? nm : "A controller") + " connected"); }
        };
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_GAMEPAD_ADDED && !padDev) openFirst();
            else if (e.type == SDL_EVENT_GAMEPAD_REMOVED && padDev && SDL_GetGamepadID((SDL_Gamepad*)padDev) == e.gdevice.which) {
                SDL_CloseGamepad((SDL_Gamepad*)padDev); padDev = nullptr; Toast("Controller disconnected"); openFirst();
            }
        }
        PadState s; SDL_Gamepad* g = (SDL_Gamepad*)padDev;
        if (g && SDL_GamepadConnected(g)) {
            s.connected = true; const char* nm = SDL_GetGamepadName(g); s.name = nm ? nm : "";
            switch (SDL_GetGamepadType(g)) {
            case SDL_GAMEPAD_TYPE_XBOX360: case SDL_GAMEPAD_TYPE_XBOXONE: s.kind = PadKind::Xbox; break;
            case SDL_GAMEPAD_TYPE_PS3: case SDL_GAMEPAD_TYPE_PS4: case SDL_GAMEPAD_TYPE_PS5: s.kind = PadKind::PlayStation; break;
            case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: case SDL_GAMEPAD_TYPE_GAMECUBE: s.kind = PadKind::SwitchPro; break;
            default: s.kind = PadKind::Other; break;
            }
            const SDL_GamepadButton map[] = { SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_BUTTON_BACK, SDL_GAMEPAD_BUTTON_START,
                                              SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_RIGHT_STICK, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
                                              SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT };
            for (int i = 0; i < 14; i++) s.b[i] = SDL_GetGamepadButton(g, map[i]);
            auto ax = [&](SDL_GamepadAxis a) { return std::clamp(SDL_GetGamepadAxis(g, a) / 32767.f, -1.f, 1.f); };
            s.b[(int)PadButton::LeftTrigger] = ax(SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 0.5f; s.b[(int)PadButton::RightTrigger] = ax(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 0.5f;
            s.lx = ax(SDL_GAMEPAD_AXIS_LEFTX); s.ly = ax(SDL_GAMEPAD_AXIS_LEFTY); s.rx = ax(SDL_GAMEPAD_AXIS_RIGHTX); s.ry = ax(SDL_GAMEPAD_AXIS_RIGHTY);
        }
        bool fg = GetForegroundWindow() == hwnd;
        if (!fg) s = PadState{};   // (another window in front: the controller is its)
        bool anyNew = false; for (int i = 0; i < (int)PadButton::COUNT; i++) if (s.b[i] && !pad.b[i]) anyNew = true;
        float mx, my; padStick(s.lx, s.ly, 0.3f, mx, my); float lx2, ly2; padStick(s.rx, s.ry, 0.3f, lx2, ly2);
        if (anyNew || mx != 0 || my != 0 || lx2 != 0 || ly2 != 0) padLast = true;
        padPrev = pad; pad = s;
        PadMenuStep(dt);
#else
        (void)dt;
#endif
    }

bool App::PadActDown(Act a) const {   // the controller's part of an action being held (the four ways of moving: the left stick)
        if (!pad.connected) return false;
        float x, y; padStick(pad.lx, pad.ly, std::max(0.3f, settings.padDeadzone), x, y);
        switch (a) {
        case Act::Forward: return y < -0.45f; case Act::Back: return y > 0.45f; case Act::Left: return x < -0.45f; case Act::Right: return x > 0.45f;
        default: { int b = settings.pad.of(a); return b >= 0 && pad.b[b]; }
        }
    }

void App::PadMove(Controls& c, double dt) {   // the left stick: which way and how far (a little: walking); the right stick: the camera
        if (!pad.connected) return;
        float x, y; padStick(pad.lx, pad.ly, settings.padDeadzone, x, y);
        if (x != 0 || y != 0) { c.stick = true; c.stickX = x; c.stickY = -y; }
        float rx, ry; padStick(pad.rx, pad.ry, settings.padDeadzone, rx, ry);
        if ((rx != 0 || ry != 0) && !wheelOn) {   // (a curve: small pushes aim finely, a full push turns fast)
            double k = settings.padLookSpeed * dt;
            player.look(rx * (0.35 + 0.65 * std::fabs(rx)) * 2.8 * k, ry * (0.35 + 0.65 * std::fabs(ry)) * 1.9 * k * (settings.padInvertY ? -1 : 1));
        }
    }

void App::PadMenuStep(float dt) {   // the controller in the title screen, the pause menu and Options: the same as the keys there
        bool menus = titleOn || optOn || (playMode && paused);
        bool press[(int)PadButton::COUNT] = {}; for (int i = 0; i < (int)PadButton::COUNT; i++) press[i] = pad.b[i] && !padPrev.b[i];
        if (optOn && optMenu.rebindingPad >= 0) {   // setting a button: the next one pressed (Start: never mind)
            for (int i = 0; i < (int)PadButton::COUNT; i++) if (press[i]) {
                if (i == (int)PadButton::Start) { optMenu.back(); UiSnd(&PlayerSounds::optionsBack, &PlayerSounds::uiBack); break; }
                int act = optMenu.rebindingPad; optMenu.rebindPadTo(i);
                optTip = std::string(actName((Act)act)) + ": " + padButtonLabel((PadButton)i, pad.kind) + (optMenu.lostAct >= 0 ? std::string(" (") + actName((Act)optMenu.lostAct) + " has no button now)" : "");
                UiSnd(&PlayerSounds::optionsConfirm, &PlayerSounds::uiClick); break;
            }
            padNav = PadMenuNav{}; for (int i = 0; i < (int)PadButton::COUNT; i++) padNav.prev[i] = pad.b[i];
            return;
        }
        if (!menus) {   // playing: Start pauses (the rest are the actions)
            if (playMode && press[(int)PadButton::Start]) OnKey(VK_ESCAPE, false);
            if (playMode && !paused && talk.on) {   // talking: up and down (the d-pad, the stick) move between answers; the menu waits
                PadNav ev[8]; int n = padNav.step(pad, dt, settings.padConfirm, ev);
                for (int k = 0; k < n; k++) { if (ev[k] == PadNav::Up) { padLast = true; TalkKey(VK_UP, false); } else if (ev[k] == PadNav::Down) { padLast = true; TalkKey(VK_DOWN, false); } }
                return;
            }
            if (playMode && !paused) {   // the game menu's button, the map's (its tab); the quick items on the d-pad's left and right
                int mb = settings.pad.of(Act::Menu), mp = settings.pad.of(Act::Map);
                if (mb >= 0 && press[mb]) { padLast = true; OpenGameMenu(menuTab); }
                else if (mp >= 0 && press[mp]) { padLast = true; OpenGameMenu(2); }
            }
            padNav = PadMenuNav{}; for (int i = 0; i < (int)PadButton::COUNT; i++) padNav.prev[i] = pad.b[i];
            return;
        }
        if (menuOn && !optOn && press[(int)PadButton::West]) { padLast = true; OnKey('F', false); }   // (the game menu: equip / use)
        PadNav ev[8]; int n = padNav.step(pad, dt, settings.padConfirm, ev);
        for (int i = 0; i < n; i++) {
            WPARAM k = 0;
            switch (ev[i]) {
            case PadNav::Up: k = VK_UP; break; case PadNav::Down: k = VK_DOWN; break; case PadNav::Left: k = VK_LEFT; break; case PadNav::Right: k = VK_RIGHT; break;
            case PadNav::Confirm:
                if (optOn) { const OptionDef* d = optMenu.picked(); if (d && d->type == OptType::Pad) { optMenu.startPadRebind(); UiSnd(&PlayerSounds::optionsConfirm, &PlayerSounds::uiClick); padNav = PadMenuNav{}; for (int j = 0; j < (int)PadButton::COUNT; j++) padNav.prev[j] = pad.b[j]; return; } }
                k = VK_RETURN; break;
            case PadNav::Back: k = VK_ESCAPE; break;
            case PadNav::TabLeft: if (optOn || menuOn || hg.on || flow == TitleStep::Creator) k = 'Q'; break;
            case PadNav::TabRight: if (optOn || menuOn) k = VK_NEXT; else if (hg.on || flow == TitleStep::Creator) k = 'E'; break;
            case PadNav::Reset: if (optOn || menuOn) k = 'R'; else if (flow == TitleStep::Creator) k = 'Z'; break;
            case PadNav::Start: if (playMode && paused && !optOn) k = VK_ESCAPE; break;   // (Start again: back into the game)
            default: break;
            }
            if (k) { padLast = true; OnKey(k, false); }
        }
    }
