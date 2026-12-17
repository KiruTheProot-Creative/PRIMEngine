# Doors: Use to Open, Close Behind You — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Plain doors no longer open when the hero walks up: Use (E) opens the one he faces, and it closes once he has gone through.

**Architecture:** Pure door geometry helpers in `game/objects` (which side of a door a point is on, whether it is in the doorway, whether the opener has passed through, whether the hero can reach and faces it), tested in `game_test`. `App::UpdateDoors` uses them instead of the walk-up rule; the HUD shows an OPEN prompt like REST.

**Tech Stack:** C++17, the engine's own test runner (`tests/game_test.cpp`, `CHECK`), ImGui HUD.

**Spec:** project doc `claude/ZS-npcs-map-design.md`, part 1 "Doors" (kept out of the public repo).

## Global Constraints

- E (Act::Use) opens a door when the hero is within about 2 blocks and facing it; the prompt says "OPEN" in the REST prompt's style.
- The door closes once whoever opened it has crossed through and is about 1.5 blocks past the doorway; while someone stands in the doorway it waits.
- Locked doors still need their key (`o.door.key`); doors held or locked by event cards (`evHeld`, `evLocked`) behave as before.
- Forcefield doors (`o.door.field`) are untouched (Metroid leftovers, still shot to open).

## Review Focus

- The hero opens a door, then walks away on the side he came from: it must still close (after `stayOpen` seconds away from it), never stay open forever.
- The hero stands in the doorway after crossing: the door must not close on him.
- Two doors close together (a double door, a corridor): E opens only the one he faces most directly.
- E near both a shrine and a door: the door in front of him wins; the shrine prompt shows only when no door is in reach.
- A locked door without its key: E shows a "Locked" toast and does nothing else.

---

### Task 1: Door geometry helpers

**Files:**
- Modify: `src/game/objects.h`, `src/game/objects.cpp`
- Test: `tests/game_test.cpp`

**Interfaces:**
- Produces (in `objects.h`, namespace mc):
  - `V3 doorNormal(const WorldObject& o);` — horizontal unit vector `(sin yaw, 0, cos yaw)` from `o.yaw` (degrees).
  - `int doorSide(V3 rel, V3 n);` — `rel` = point minus the door's centre; +1 / -1 by `dot(rel, n)`, 0 within 0.05 of the plane.
  - `bool doorInDoorway(V3 rel, V3 n, double halfWidth);` — `|dot(rel,n)| < 0.6` and the sideways distance `< halfWidth + 0.3`.
  - `bool doorPassedThrough(int openerSide, V3 rel, V3 n, double past = 1.5);` — on the other side from `openerSide` and at least `past` from the plane.
  - `double doorReachScore(V3 rel, V3 heroForward, double reach = 2.0);` — -1 when the horizontal distance is over `reach` or the door is not in front (`dot(heroForward, -rel_flat_normalised) < 0.5`); otherwise that dot (higher = faces it more).

- [ ] **Step 1: Write the failing test** `doors: which side, doorway, passed through, reach` with a door at yaw 0 (n = (0,0,1)), half width 1:
  - `doorSide({0,0,2}, n) == 1`, `doorSide({0,0,-2}, n) == -1`, `doorSide({0.5,0,0.01}, n) == 0`
  - `doorInDoorway({0.4,0,0.3}, n, 1)` true; `doorInDoorway({0,0,1.0}, n, 1)` false; `doorInDoorway({1.6,0,0}, n, 1)` false
  - `doorPassedThrough(-1, {0,0,1.6}, n)` true; `doorPassedThrough(-1, {0,0,1.2}, n)` false; `doorPassedThrough(1, {0,0,1.6}, n)` false
  - hero at rel `{0,0,-1.5}` facing +z (`heroForward {0,0,1}`): `doorReachScore > 0.9`; facing -z: `< 0`; rel `{0,0,-2.5}`: `< 0`
  - `doorNormal` of a door with yaw 90: `(1, 0, ~0)`
- [ ] **Step 2: Run** `cd /tmp/lb && make -j2 game_test && ./game_test | grep -E "FAIL|doors:"` — expect a build error (functions missing).
- [ ] **Step 3: Implement** the five functions in `objects.cpp` (rel and forward are flattened to y = 0 first).
- [ ] **Step 4: Run** the same command — expect the `doors:` check passes and `all passed`.
- [ ] **Step 5: Commit** `git add src/game/objects.h src/game/objects.cpp tests/game_test.cpp && git commit -m "Doors: geometry helpers (side, doorway, passed through, reach)"`

### Task 2: Use opens, the door closes behind him

**Files:**
- Modify: `src/app/app_world.cpp` (`App::UpdateDoors`), `src/app/app_setup.cpp` (the Use key line beside `HeroStartRest`), `src/app/app_hud.cpp` (prompt), `src/app/app.h`

**Interfaces:**
- Consumes: Task 1's five functions.
- Produces (App, `app.h`):
  - `int HeroDoorInReach() const;` — the id of the closed plain door (`!o.door.field`) with the best `doorReachScore` from the hero (`player.feet` at mid height, forward from `heroYaw`), or -1.
  - `bool HeroOpenDoor(int id);` — opens it (`DoorRuntime::open()`), remembers `doorOpenerSide[id] = doorSide(...)`; when `o.door.key` is set and not in `inv.keys`, toasts "Locked" and returns false; refuses when `evLocked.count(id)`.
  - member `std::map<int, int> doorOpenerSide;` (cleared with `doorRt` when leaving play).

- [ ] **Step 1: In `UpdateDoors`,** remove the walk-up `r.open()` for plain doors (forcefield doors keep their old line). Compute `hold` for `r.tick(...)` as: `evHeld.count(o.id)` or `doorInDoorway(...)` for the hero, or (the hero has not `doorPassedThrough(doorOpenerSide[o.id], ...)` and is within `max(w,h)*0.5 + 2.5`). Once passed through and out of the doorway, tick with `hold = false` and a `stayOpen` of 0.25 s so it shuts promptly; otherwise `o.door.stayOpen` as before.
- [ ] **Step 2: Use key** (`app_setup.cpp`, the `pressed(Act::Use)` chain): before the shrine line, `else if (pressed(Act::Use) && !menuOn) if (int d = HeroDoorInReach(); d >= 0) HeroOpenDoor(d);` — so a door in front wins over a shrine.
- [ ] **Step 3: Prompt** (`app_hud.cpp`, beside the REST prompt): when `HeroDoorInReach() >= 0` show `HudFinisherPrompt(dl, key, "OPEN")` with the Use key label; the REST prompt only when no door is in reach.
- [ ] **Step 4: Verify** the app sources with the stub syntax check (`/tmp/stubcheck.sh`), the hidden-code scan, and the Linux tests (`./game_test` all passed).
- [ ] **Step 5: Commit and push;** wait for the Windows build (green). Commit message: `Doors: E opens the one you face, it closes behind you`.
