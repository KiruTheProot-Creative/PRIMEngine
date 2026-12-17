# Map Editor and Terrain Map — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A map editor showing the whole saved world top-down (real ground colours and height, medieval parchment style), where areas, paths and text labels are drawn by hand and then appear on the in-game map.

**Architecture:** The map column gains the top block's colour; `drawParchment` tones it into ink-and-paper colours with hill shading. A new `game/mapnotes` module holds areas, paths and labels (plain text file per world). `RegionStore` lists its saved chunks so the editor can scan the whole world a few chunks a frame. A new `app/app_mapeditor.cpp` draws the editor window; `MenuMap` overlays the notes on the in-game parchment.

**Tech Stack:** C++17, ImGui, the engine's test runners (`game_test`, `world_test`), the `/tmp/hudh` preview harness for the in-game map.

**Spec:** project doc `claude/ZS-npcs-map-design.md`, part 2 "The map editor and the map" (kept out of the public repo). Developer, 2026-12-17: "keep the world map somewhat medieval stylized".

## Global Constraints

- The map keeps the medieval parchment look: real ground colours are toned toward ink and paper, never shown raw.
- Hill shading lights from the north-west; water darkens with depth.
- Area kinds: House, Shop, Inn, Plaza, Field, Forest, Water, Other. Text sizes: region, place, small.
- Notes are saved per world as `mapnotes.txt` in the world's folder, plain text like the engine's other data files.
- On the in-game map, terrain and notes appear only where the hero has explored.
- Old saves' explored maps (columns without colour) still load and draw.

## Review Focus

- A world with thousands of saved chunks: the editor opens at once and fills in progressively (a few chunk columns a frame), never freezing.
- A label or area whose name has spaces, quotes or non-ASCII letters survives saving and loading.
- An area drawn with only 1 or 2 points (cancelled mid-draw) is never saved.
- Editing the world while the map editor is open: changed chunks update on the picture (rescan the chunk columns the edit touched).
- An old save's explored map (format without colour) loads, and its parchment still draws (falls back to the kind colours).

---

### Task 1: The column's ground colour, and a medieval terrain parchment

**Files:**
- Modify: `src/game/worldmap.h`, `src/game/worldmap.cpp`, `src/app/app_map.cpp` (`MapColumnAt`), `src/app/app_hud.cpp` (move the texture-average code into a shared helper)
- Test: `tests/game_test.cpp`

**Interfaces:**
- Produces: `struct MapColumn { MapKind kind; int16_t h; uint32_t rgb = 0; };` (rgb: the top block's average colour, 0xBBGGRR; 0 unknown); `WorldMapData::bytes()` writes format 2 (with rgb), `fromBytes` reads format 1 and 2.
- Produces (App): `uint32_t TexAverage(int layer);` — the cached average colour of a texture layer (the code now inside `HudColumn`), used by `HudColumn` and `MapColumnAt`.

- [ ] **Step 1: Write the failing tests**
  - `world map: colour survives saving; old format still reads` — a WorldMapData with one chunk whose column 0 has rgb 0x2E8B3A round-trips through `bytes()/fromBytes()`; a hand-built format-1 byte blob (as the old `bytes()` wrote it) loads with rgb 0.
  - `parchment: terrain toned and shaded` — a 3 × 3 chunk map, all Land with rgb pure green 0x00C000, height 10, except a ridge (height 14) along one row: in `drawParchment`'s output the green pixel's saturation is below 0.55 and its red channel at least 40 % of its green (toned toward paper); the ridge's north-west-facing side is lighter than its south-east-facing side.
- [ ] **Step 2: Run** `./game_test | grep -E "FAIL|world map:|parchment:"` — expect failures.
- [ ] **Step 3: Implement.** `drawParchment`: where `rgb != 0`, start from the column's colour mixed 55 % with the paper colour, quantised to 6 levels per channel (painted look), times a hillshade from the height difference to the north-west neighbour (0.8 … 1.15). Water keeps the parchment's water colour, darkened by its distance to the nearest non-water column (up to 6 blocks: the map stores the water's surface, not its floor, so distance from the shore stands in for depth); add a test pixel for it in Step 1 (a water column 6 blocks from shore is darker than one beside the shore). Ink outlines, hatching and the burnt edge stay as they are. `MapColumnAt` fills `rgb` from `TexAverage(d.tex[F_PY])`.
- [ ] **Step 4: Run** the tests — pass; all passed.
- [ ] **Step 5: Commit** `Map: the ground's own colours and hill shading, toned into the parchment`.

### Task 2: Map notes (areas, paths, labels)

**Files:**
- Create: `src/game/mapnotes.h`, `src/game/mapnotes.cpp` (add to `CMakeLists.txt` game sources)
- Test: `tests/game_test.cpp`

**Interfaces:**
- Produces (namespace mc):
  - `enum class AreaKind { House, Shop, Inn, Plaza, Field, Forest, Water, Other, COUNT }; const char* areaKindName(AreaKind);`
  - `struct MapPt { double x, z; };`
  - `struct MapArea { std::string name; AreaKind kind = AreaKind::House; std::vector<MapPt> pts; bool onMap = true; int id = 0; };`
  - `struct MapPath { std::string name; std::vector<MapPt> pts; float width = 2; int id = 0; };`
  - `enum class LabelSize { Region, Place, Small }; struct MapLabel { std::string text; MapPt at; LabelSize size = LabelSize::Place; int id = 0; };`
  - `struct MapNotes { std::vector<MapArea> areas; std::vector<MapPath> paths; std::vector<MapLabel> labels; int nextId = 1; bool save(const std::string& path) const; bool load(const std::string& path); };` (load of a missing file: empty, true)
  - `bool areaContains(const MapArea& a, double x, double z);` (even-odd point in polygon)
  - `uint32_t areaKindColor(AreaKind);` (0xBBGGRR, parchment-friendly tints)
- [ ] **Step 1: Write the failing tests** `map notes: saved and loaded` (an area "Old Mill" with 4 points, a path with 3 points and width 3, a label `Twin "Bridges" — Süd` at size Region; areas with fewer than 3 points and paths with fewer than 2 are dropped on save) and `map notes: inside an area` (an L-shaped 6-point area: a point in the notch is outside, points in both arms inside).
- [ ] **Step 2: Run** — expect build errors.
- [ ] **Step 3: Implement** the module; text format one item per line (`area <id> <kind> <onMap> <escaped name> <n> x z ...`, `path ...`, `label ...`), using the engine's existing `escText`/`unescText`.
- [ ] **Step 4: Run** — pass.
- [ ] **Step 5: Commit** `Map notes: areas, paths and labels, saved per world`.

### Task 3: Listing the saved chunks

**Files:**
- Modify: `src/world/storage.h`, `src/world/storage.cpp`, `src/world/world.h`, `src/world/world.cpp`
- Test: `tests/world_test.cpp`

**Interfaces:**
- Produces: `std::vector<I3> RegionStore::savedChunks();` (every chunk position with a saved blob, from the region files on disk and the cache); `std::vector<I3> World::savedChunks();` and `bool World::loadSaved(I3 cpos, Chunk& out);` (null store: empty / false).
- [ ] **Step 1: Write the failing test** `storage: lists its saved chunks` — save chunks at (0,0,0), (9,1,-3) and (-17,0,5) into a RegionStore in a temp folder, flush, open a second RegionStore on the folder: `savedChunks()` holds exactly those three.
- [ ] **Step 2: Run** `./world_test | grep -E "FAIL|storage:"` — expect a build error.
- [ ] **Step 3: Implement** by listing `r.X.Y.Z.mcr` files in the folder (std::filesystem) plus cached regions, reading each region's blob table.
- [ ] **Step 4: Run** — pass.
- [ ] **Step 5: Commit** `Storage: list the saved chunks`.

### Task 4: The map editor window

**Files:**
- Create: `src/app/app_mapeditor.cpp` (add to the app sources in `CMakeLists.txt`)
- Modify: `src/app/app.h`, the editor toolbar (where "Quests", "Crafting" … buttons are made), the world load/save code (load and save `mapnotes.txt` with the world)

**Interfaces:**
- Consumes: Task 1 (`MapColumn.rgb`, `drawParchment`), Task 2 (`MapNotes`, `areaContains`, `areaKindColor`), Task 3 (`World::savedChunks`, `World::loadSaved`).
- Produces (App): `MapNotes mapNotes;` (the open world's), `WorldMapData mapEdTerrain;`, `void MapEditorWindow();`, `void MapEditorScanStep();` (up to 24 chunk columns a frame: for each (cx, cz) the saved chunks from the highest cy down, the top solid or liquid block per column → `MapColumn`), `bool mapEdOpen;`.
- [ ] **Step 1: Toolbar button "Map"** opens the window; on open, `world->saveAll()`, list the saved chunk columns, and start the scan; the picture redraws (`drawParchment` over the scanned bounds) every half second while scanning, with "Reading the world… n %".
- [ ] **Step 2: View:** centred on the hero (play) or editor camera; drag pans, wheel zooms (1–16 px a block), an arrow for where he faces.
- [ ] **Step 3: Tools** Select / Area / Path / Text:
  - Area: click corners, Enter or double-click closes it (3+ points), Esc cancels; Shift-drag draws a rectangle.
  - Path: click points, Enter ends (2+ points), width slider.
  - Text: click to place, type the text, size Region / Place / Small.
  - Select: click picks the top item; drag moves it, drag a corner moves the corner; Delete removes it.
- [ ] **Step 4: Inspector** for the selected item: name, kind (areas), shown on the map (areas), width (paths), text and size (labels). Every change saves `mapnotes.txt` and goes on the undo stack the editor already has, if its stack takes generic actions; otherwise saving only.
- [ ] **Step 5: Draw the notes over the picture:** areas filled with `areaKindColor` at 35 % with an ink outline, paths as a double ink line with a dotted centre, labels in Ferrum spaced capitals (Region 28 px, Place 18 px, Small 12 px at zoom 4, scaled with zoom).
- [ ] **Step 6: Verify** with the stub syntax check, the hidden-code scan and the tests; commit `Map editor: the whole world, areas, paths and labels`; push; Windows build green.

### Task 5: The notes on the in-game map

**Files:**
- Modify: `src/app/app_map.cpp` (`App::MenuMap`), `/tmp/hudh/fake/app.h` (stand-in members) for the preview

**Interfaces:**
- Consumes: Task 2's `MapNotes` (the current world's `mapNotes`), the explored `WorldMapData` (`explored(cx, cz)`).
- [ ] **Step 1: Draw** areas (only `onMap` ones) whose centroid's chunk is explored, paths where each segment's midpoint chunk is explored, labels whose point is explored; in the parchment's ink colours (areas a faint tint by kind with an ink outline, paths dotted double lines, labels in spaced capitals, Region labels larger and letter-spaced wider).
- [ ] **Step 2: Preview** with `/tmp/hudh`: `./hudh map out.png` with a fake map holding two houses, a path between them and a Place label; look at the picture.
- [ ] **Step 3: Verify, commit** `Map: areas, paths and labels on the in-game map`, push, Windows build green.
