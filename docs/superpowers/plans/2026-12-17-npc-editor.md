# NPC Editor and NPCs at Their Places — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** An NPCs window where the developer makes characters (look, home and bed, a daily routine, lines to say), Bed and Spot objects to place in the world, and NPCs that stand, work or lie in bed where their routine puts them at the current hour.

**Architecture:** Portable data in a new `game/npcs` module (`NpcDef`, `NpcBook` saved as the project's `npcs.txt`, routine lookup by hour, beds inside a map area, bed assignment), tested in `game_test`. Two new object kinds, Bed and Spot, saved with the world's objects. A new `app/app_npcs.cpp` holds the editor window and the play-mode NPC runtime, which places, poses (the hero animator) and draws each NPC the way training dummies are drawn, with its own outfit texture.

**Tech Stack:** C++17, ImGui, the engine's test runner (`tests/game_test.cpp`), the hero animator (`game/heroanim`), the outfit composer (`game/armor`).

**Spec:** project doc `claude/ZS-npcs-map-design.md`, part 3 "NPCs" (kept out of the public repo). This plan covers the editor and NPCs standing at their routine's place; walking between places, finding the way, doors, talking and freezing come in the next plan.

## Global Constraints

- NPCs are made in an **NPCs** window on the editor's toolbar and saved in the project's `npcs.txt` (plain text, read through the VFS like the other project files).
- An NPC's look: a body model (any imported character model, e.g. animated_M / animated_F), a hair style by name (the model's `hair_<style>_*` looks; "" = the file's own; "none"), one outfit picture from the project's armor folder (64 × 64, put on through the masks as for the hero; the picture's see-through parts show the body), and "hair hidden" (a hood or helmet).
- Home: a House, Shop or Inn area from the map editor; a house holds as many NPCs as it has Bed objects inside its outline (any height).
- A routine is a list of (start time, place, activity). Places: an area (from the map editor) or a Spot object. Activities: sleep, stand, work, wander, sit. An entry lasts until the next entry's time and wraps past midnight.
- Bed object: where the sleeper lies (an offset from the bed and a facing), set in the inspector with a ghost figure showing it. Spot object: a marker with an activity and a facing ("stand here and work").
- Until Lorey's sleeping clips exist, a sleeping NPC lies (the idle pose turned onto its back); the clip names are settings with defaults `sleep_enter`, `sleep_loop`, `sleep_exit`.

## Review Focus

- Two NPCs pointing at the same bed: only the first keeps it; the other is reassigned to a free bed or shown "no free bed" in the editor, and never both lie in one bed.
- A routine with a single entry, or entries out of order, or an entry exactly at the current minute: the right entry is in effect (sorted by time, wrapping past midnight).
- An NPC whose body model, outfit picture, home area, bed or spot was deleted or renamed: the editor shows it as missing, and in play the NPC still appears (at its home's middle, or not at all when it has no place) instead of crashing.
- A name, a line or an outfit file name with spaces, quotes or accents survives saving and loading.
- Many NPCs (50) in play: posing and drawing stay cheap (only NPCs within view distance are posed each frame; the others keep their place).

---

### Task 1: NPC data and the NPC book

**Files:**
- Create: `src/game/npcs.h`, `src/game/npcs.cpp` (add to the game sources in `CMakeLists.txt` beside `mapnotes.cpp`)
- Test: `tests/game_test.cpp`

**Interfaces:**
- Produces (namespace mc):
  - `enum class NpcActivity { Sleep, Stand, Work, Wander, Sit, COUNT }; const char* npcActivityName(NpcActivity);`
  - `struct NpcPlace { int areaId = 0; uint32_t spotId = 0; };` (one of the two set; both 0 = home)
  - `struct NpcRoutineEntry { int minute = 0; NpcPlace place; NpcActivity act = NpcActivity::Stand; };` (minute of the day, 0–1439)
  - `struct NpcLine { std::string text; int fromMinute = 0, toMinute = 1440; std::string quest; int questStep = -1; bool firstMeeting = false; };`
  - `enum class NpcFear { Fleeing, LookingBack, Flinching, Own, COUNT }; const char* npcFearName(NpcFear);` (the swallowed's frozen moment; Own: held in whatever they were doing)
  - `struct NpcDef { std::string id, name, bodyModel, hairStyle, outfit; bool hairHidden = false; int homeArea = 0; uint32_t bedId = 0; std::vector<NpcRoutineEntry> routine; std::vector<NpcLine> lines; NpcFear fear = NpcFear::Fleeing; std::string fearClip; float fearAt = 0; };` (fearClip / fearAt: the clip and the moment in it that holds the pose; "" = a default per fear, chosen with the swallowed plan)
  - `struct NpcBook { std::vector<NpcDef> npcs; bool save(const std::string& path) const; bool load(const std::string& path); NpcDef* find(const std::string& id); std::string newId(const std::string& name) const; };` (load: missing file = empty, true; through `VIn`)
  - `const NpcRoutineEntry* routineAt(const NpcDef& n, int minuteOfDay);` (the entry in effect: the last one at or before the minute, else the last of the day; nullptr when the routine is empty)
- [ ] **Step 1: Write the failing tests**
  - `npcs: saved and loaded` — two NPCs, one named `Brother "Ald" Rüd` with outfit `Travelers Clothes.png`, hair `swept`, hairHidden, home 4, bed 77, three routine entries, two lines (one with quest `the_mill` step 2 and firstMeeting) and fear LookingBack with fearClip `run` at 0.42; round trip through a temp file keeps every field; `load` of a missing file gives an empty book.
  - `npcs: the routine entry in effect` — entries at 22:00 sleep, 06:30 work, 12:00 stand, given out of order: 07:00 → work, 06:30 → work, 23:59 → sleep, 03:00 → sleep (wraps from the night before), 12:00 → stand; one entry: always that entry; empty: nullptr.
  - `npcs: new ids are unique` — `newId("Old Tom")` gives `old_tom`, and `old_tom_2` once `old_tom` exists.
- [ ] **Step 2: Run** `cd /tmp/lb && cmake . && make -j2 game_test` — expect build errors.
- [ ] **Step 3: Implement** the module. Text format, one item per line: `npc <id>` then indented `name`, `body`, `hair`, `outfit`, `hairhidden`, `home <area> <bed>`, `at <minute> <act> <area> <spot>`, `line <from> <to> <quest> <step> <first> <text>`, `fear <kind> <clip> <at>`, `end` (strings through `escText` / `unescText`; `-` for empty single tokens). Routines are kept sorted by minute on load and on save.
- [ ] **Step 4: Run** `./game_test` — the three checks pass; all passed.
- [ ] **Step 5: Commit** `NPCs: the NPC book (look, home, routine, lines)`.

### Task 2: Bed and Spot objects

**Files:**
- Modify: `src/game/objects.h`, `src/game/objects.cpp` (kinds, settings, save/load), `src/app/app_world.cpp` (presets, kind list, inspector, names), `src/app/app_world.cpp` `DrawObjectGuides` (the ghost and the arrow)
- Test: `tests/game_test.cpp`

**Interfaces:**
- Produces: `ObjKind::Bed = 16`, `ObjKind::Spot = 17` (`COUNT = 18`; `objKindUsed` accepts them); `struct BedSettings { V3 lie{ 0, 0.55, 0 }; float lieYaw = 0; };` and `struct SpotSettings { int act = 2; float faceYaw = 0; };` (act: an `NpcActivity` as a number, 2 = Work — `objects.h` must not include `npcs.h`, which includes `objects.h`) as `WorldObject::bed` / `WorldObject::spot`; `V3 bedLieWorld(const WorldObject& bed);` and `double bedLieYawDeg(const WorldObject& bed);` (the offset turned by the object's yaw, added to its position; its yaw plus lieYaw).
- [ ] **Step 1: Write the failing test** `objects: beds and spots are saved, with where the sleeper lies` — a Bed at (10, 64, -3) yaw 90 with lie (0.2, 0.5, -0.4) and lieYaw 15, and a Spot with act 4 (Sit) and faceYaw 200, saved and loaded with `saveObjects`/`loadObjects`; `bedLieWorld` of the loaded bed is (10 - 0.4, 64.5, -3 - 0.2) within 1e-9 for yaw 90 (the engine's yaw turns +z toward +x); `bedLieYawDeg` is 105.
- [ ] **Step 2: Run** — expect build errors.
- [ ] **Step 3: Implement** the kinds and their save/load (`bed <x> <y> <z> <yaw>`, `spot <act> <yaw>` lines in the object's block, as the other kinds do). In the app:
  - a `@spot` preset (a marker with no model, like a zone, `collide None`);
  - Bed and Spot in the kind list, so a placed bed model can become a Bed;
  - the inspector: the lie offset and facing sliders for a Bed, with the names of the NPCs who sleep there; the activity and facing for a Spot;
  - `DrawObjectGuides`: a Bed draws a lying stick figure at `bedLieWorld` facing `bedLieYawDeg`; a Spot draws a standing figure with an arrow.
- [ ] **Step 4: Run** the tests; stub syntax check; hidden-code scan.
- [ ] **Step 5: Commit** `Objects: Bed (where the sleeper lies) and Spot`.

### Task 3: Homes and beds

**Files:**
- Modify: `src/game/npcs.h`, `src/game/npcs.cpp`
- Test: `tests/game_test.cpp`

**Interfaces:**
- Consumes: Task 1 (`NpcBook`, `NpcDef`), Task 2 (`ObjKind::Bed`), `mapnotes.h` (`MapNotes`, `areaContains`).
- Produces:
  - `std::vector<uint32_t> bedsInArea(const MapArea& a, const std::vector<WorldObject>& objects);` (Bed objects whose position is inside the outline, by object id, in id order)
  - `struct BedReport { int beds = 0, residents = 0; std::vector<std::string> homeless; };` and `BedReport assignBeds(NpcBook& book, const MapNotes& notes, const std::vector<WorldObject>& objects);` — for each NPC with a home area: keep its bed if it is a Bed inside that area and no earlier NPC (book order) has it; otherwise give it the first free bed there; none free: `bedId = 0` and its id goes in `homeless`. NPCs with no home keep `bedId = 0`. The report counts all homes together.
- [ ] **Step 1: Write the failing tests** `npcs: beds inside a house` (an L-shaped area, beds inside and outside and in the notch: only the inside ones, in id order) and `npcs: everyone gets their own bed` (a house with 2 beds and 3 residents, two of them pointing at the same bed: the first keeps it, the second gets the other bed, the third is homeless; a resident whose bed lies outside its home is moved to a free one inside).
- [ ] **Step 2: Run** — expect build errors.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** — pass.
- [ ] **Step 5: Commit** `NPCs: homes and beds`.

### Task 4: The NPCs window

**Files:**
- Create: `src/app/app_npcs.cpp`
- Modify: `src/app/app.h`, `src/app/app_ui.cpp` (toolbar button "NPCs"), `src/app/app_frame.cpp` (call the window beside `MapEditorWindow()`), project loading (load `npcs.txt` with the project's other files)

**Interfaces:**
- Consumes: Tasks 1–3; `mapNotes` (the open world's areas); `objects` (beds and spots); `meshModels` (body models and their `looks`); the armor folder (`ArmorDir()`); the shared model viewer (`viewerModel`, `viewerOpen`, `viewerSkinSRV`, `ModelViewer()`).
- Produces (App): `NpcBook npcs; bool npcWin = false; int npcSel = -1;`, `void NpcsWindow();`, `void NpcsSave();`, `ComPtr<ID3D11ShaderResourceView> NpcSkin(const NpcDef& n);` (the body texture with the outfit through the masks, all five parts from the one picture; nullptr: none or unreadable; cached by model, outfit file and its time stamp), and `int viewerLook = -1;` (the viewer's hair style, -1 = the file's own).
- [ ] **Step 1: The list:** New (named "New villager", id from `newId`), Duplicate, Delete (asks first), sorted by name; a red dot by an NPC with a missing model, outfit, home, bed or spot.
- [ ] **Step 2: Look:** body model (the imported models with parts), hair (the model's looks plus "as the file shows it" and "none"), outfit (the armor folder's pictures plus "none"), hair hidden; **Show in the viewer** opens the model viewer with `NpcSkin` and `viewerLook` (the viewer draws `viewerLook` through `UploadMeshVerts`' look argument).
- [ ] **Step 3: Home:** area (House, Shop and Inn areas of this world's map notes, by name), bed (its beds from `bedsInArea`, "first free" by default), and "N beds, M living here" with the homeless named. Changing home runs `assignBeds`.
- [ ] **Step 4: Day:** the routine as rows (time as hour and minute, place: home / an area / a Spot by name, activity), add, remove; kept sorted by time.
- [ ] **Step 5: Words:** lines as rows (text, from–to time, quest and step, first meeting only), add, remove.
- [ ] **Step 5b: Swallowed:** the frozen moment (Fleeing / Looking back / Flinching / Their own), the clip and the moment in it (a combo of the body model's clips and a time slider), and "Show the pose in the viewer"; a line under it: "When the dark takes their place they freeze like this. Twitching, moving while unseen and the flames come with the swallowed plan."
- [ ] **Step 6: Saving:** `npcs.txt` after each finished edit (`IsItemDeactivatedAfterEdit` for text and sliders; at once for combos and buttons), not on every keystroke.
- [ ] **Step 7: Verify** — stub syntax check, hidden-code scan, all tests; commit `NPCs window: look, home and bed, the day, lines`; push; Windows build green.

### Task 5: NPCs at their places in play

**Files:**
- Modify: `src/app/app_npcs.cpp`, `src/app/app.h`, `src/app/app_render.cpp` (draw them where the dummies are drawn), `src/app/app_update.cpp` or the play update (step them), `src/game/npcs.h/.cpp` (placing)
- Test: `tests/game_test.cpp`

**Interfaces:**
- Consumes: Tasks 1–3; `routineAt`; `bedLieWorld`/`bedLieYawDeg`; the hero animator (`heroPose`, `HeroClips`, `HeroState`, `HeroInput`) and `UploadMeshVerts(gpu, model, verts, look)`; `DrawObject(at, pass, camPos, &gpu)`; the clock `settings.timeOfDay` (hours).
- Produces:
  - (game) `struct NpcSpot { bool ok = false; V3 pos; double yawDeg = 0; NpcActivity act = NpcActivity::Stand; bool lying = false; };` and `NpcSpot npcPlaceAt(const NpcDef& n, int minute, const MapNotes& notes, const std::vector<WorldObject>& objects);` — sleep with a bed: the bed's lie point and yaw, lying; a Spot: its position and facing; an area: its outline's middle (y from the caller's ground lookup: `pos.y` is NaN to ask for it); home with no entry: the home area's middle; nothing usable: `ok = false`.
  - (app) `struct NpcRt { std::string id; ModelGpu gpu; HeroState anim; NpcSpot at; V3 pos; double yaw = 0; bool posed = false; };`, `std::vector<NpcRt> npcRt;`, `void NpcsStep(double dt);` (play only: places each NPC by its routine, the ground found by a downward raycast for area places; poses NPCs within the render distance), `void DrawNpcs(int pass);`.
- [ ] **Step 1: Write the failing test** `npcs: where an NPC is at an hour` — a house area with a bed (lie point known) and a Spot: at 23:00 (sleep, home) → the bed's lie point, lying; at 08:00 (work at the Spot) → the Spot, its facing; at 13:00 (stand in a Plaza area) → the plaza's middle with `pos.y` NaN; with the bed deleted, 23:00 → the home area's middle, not lying; with no routine and no home → `ok == false`.
- [ ] **Step 2: Run** — expect build errors.
- [ ] **Step 3: Implement `npcPlaceAt`;** run — pass.
- [ ] **Step 4: Implement the runtime:** on entering play, one `NpcRt` per NPC with a usable place; each frame, `NpcsStep` re-places an NPC when its routine entry changes (a jump to the new place; walking comes with the next plan), poses it with `heroPose` (idle; lying: the idle pose turned onto its back, or the `sleep_loop` clip when the model has it), uploads with its hair look (none when `hairHidden`) and its `NpcSkin`; `DrawNpcs` draws them in the passes the dummies are drawn in. Leaving play clears `npcRt`.
- [ ] **Step 5: Verify** — stub syntax check, hidden-code scan, all tests; commit `NPCs stand, work and sleep where their day puts them`; push; Windows build green.
