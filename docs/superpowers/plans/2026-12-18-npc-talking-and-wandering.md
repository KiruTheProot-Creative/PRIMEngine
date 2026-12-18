# NPCs talking and wandering Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Walk up to an NPC, see TALK, press E: they speak in the designer's dialogue box (name tag, typing text with letter sounds, pages, answers that can start or tick a quest). NPCs whose day says "wander" stroll inside their area.

**Architecture:** The rules (which line, which answers, page layout, the met list, wander steps) are portable code in `src/game/talk.*` and `src/game/npcs.*` with unit tests. The app gets one new file, `src/app/app_talk.cpp`: the conversation state, the prompt and keys, the box drawn on the HUD's draw list with the menus' helpers. Wandering extends the NPC runtime in `app_npcs.cpp`.

**Tech Stack:** C++17, ImGui draw lists (HUD), DX11 (Windows only for `src/app`), the repo's `tests/game_test.cpp` (Linux).

**Spec:** `docs/superpowers/specs/2026-12-18-npc-talking-and-wandering-design.md`

## Global Constraints

- Never commit the developer's own assets (art, rigs, sounds, music, fonts) to the public repo; tests use synthetic data.
- Story names stay out of the repo's code, plans and tests (use sample names like "Old Tom").
- `src/app` builds only on Windows (MSVC): `small`, `near`, `far` are macros there; split `"\xNN"` escapes followed by hex letters (`"\xBC" "d"`).
- No code after a mid-line `//` comment (the recurring bug): run the hidden-code scan on every diff.
- App files are syntax-checked one at a time with `/tmp/stubcheck.sh /tmp/now src/app/<file>.cpp` (a missing `.err` means not checked), and every pushed commit's Windows CI run is checked before the next task.
- Sizes are for 1920 x 1080 and scale with `s = rh / 1080.f` (the HUD's `HUD_FRAME`).
- Colours, sizes and timings are the spec's: box 1260 x 236, 66 px from the bottom, radius 22, fill rgba(9,9,11,0.78); inner line #acacac 38 % at 9 px; name tag 50 px in, edge #acacac, fill #2f2f31 → #151517, name #ececec spaced capitals; text 40 px, line height 1.36, #d4d4d4, 3 rows, padding 84; answers 500 x 70, gap 18, top 330, right 150, picked white + glow, others #acacac 45 % line and #a6a6a6 text; typing 45 letters/s; HUD fade 0.25 s; talk reach 2 blocks, ±60°.

## Review Focus

- Ending a conversation in every way (last page, Escape, the NPC's place changing, leaving play, loading a save) leaves the hero able to move, the HUD back and the mouse captured again.
- A line of one very long word, an empty line, a line that is only stars, or a star never closed: the layout never loops forever or drops text.
- An NPC whose lines all stop fitting while you talk (the hour passes): the conversation finishes what it started.
- Answers all hidden by their quest state: the line ends like a line without answers.
- A wanderer in a 1 x 1 area, in an area whose floor isn't loaded, or standing on a different floor than the area's: it never walks out or falls, it just stands.

---

### Task 1: Lines with answers, quest conditions and the met list (portable)

**Files:**
- Create: `src/game/talk.h`, `src/game/talk.cpp` (add to `CMakeLists.txt` after `npcs.cpp`)
- Modify: `src/game/npcs.h`, `src/game/npcs.cpp`, `src/game/savegame.h`, `src/game/savegame.cpp`
- Test: `tests/game_test.cpp`

**Interfaces:**
- Produces (npcs.h):
  ```cpp
  constexpr int kQuestAnyStep = -1, kQuestNotStarted = -2, kQuestDone = -3;   // NpcLine::questStep besides 0..N
  enum class NpcAnswerDo { None, StartQuest, NextStep };
  struct NpcAnswer { std::string text, reply; NpcAnswerDo act = NpcAnswerDo::None; std::string quest; int step = 0; };   // quest: the quest book's id
  // NpcLine gains: std::vector<NpcAnswer> answers;   (up to 4)
  ```
  File rows: right after its ` line ...` row, each answer is ` answer <none|start|next> <quest> <step> <text> <reply>` (tok/untok as the other strings). An `answer` row with no line before it is ignored.
- Produces (talk.h):
  ```cpp
  bool npcQuestFits(const std::string& quest, int step, const QuestLog& log);   // "" fits always; kQuestNotStarted: not in the log; kQuestAnyStep: in it, not done; kQuestDone: done; N: in it, not done, step == N
  bool npcLineFits(const NpcLine& l, int minute, const QuestLog& log, bool met);   // hour in [from, to) (to < from wraps midnight), quest fits, first-meeting lines only while !met
  int npcPickLine(const NpcDef& n, int minute, const QuestLog& log, bool met, int lastSaid);   // index into n.lines or -1
  bool npcAnswerShown(const NpcAnswer& a, const QuestLog& log);   // None: yes; StartQuest: quest not in the log; NextStep: in it, not done, at a.step
  ```
- Produces (savegame.h): `SaveGame::met` — `std::set<std::string>`, rows `met <npc id>`.

- [ ] **Step 1: Write the failing tests** in `tests/game_test.cpp` (next to the other `npcs:` tests):
  - `"talk: quest conditions"` — with a `QuestLog` where quest "ring" is at step 1 and "bread" is done: `npcQuestFits("", 5, log)`; `npcQuestFits("ring", 1, log)`; `!npcQuestFits("ring", 0, log)`; `npcQuestFits("ring", kQuestAnyStep, log)`; `!npcQuestFits("ring", kQuestDone, log)`; `npcQuestFits("bread", kQuestDone, log)`; `!npcQuestFits("bread", kQuestAnyStep, log)`; `npcQuestFits("well", kQuestNotStarted, log)`; `!npcQuestFits("ring", kQuestNotStarted, log)`.
  - `"talk: which line"` — lines: 0 first-meeting "Hello stranger"; 1 "Morning" 6:00–12:00; 2 "Any time"; 3 "Night" 22:00–4:00. Not met at 8:00 → 0. Met at 8:00, lastSaid -1 → 1; lastSaid 1 → 2; lastSaid 2 → 1 (wraps, skipping 0 and 3). Met at 23:00, lastSaid 2 → 3. Met at 2:00 → the "Night" line also fits (wrap). An NPC with no lines → -1. Not met, no first-meeting line → takes turns as if met.
  - `"talk: answers shown by quest"` — Start "ring" hidden once "ring" is in the log; NextStep "ring" step 1 shown at step 1, hidden at step 0 and once done; None always shown.
  - `"npcs: answers survive saving"` — a line with 2 answers (one `"Yes, I'll find it"` / reply `"Thank you!"` / StartQuest "ring"; one None with an accented reply `"Gr\xC3\xBC" "\xC3\x9F" "e"`) saved and loaded back equal; an `answer` row before any line is ignored.
  - `"save: the met list"` — `SaveGame` with `met = {"old_tom", "mira"}` written with `writeSave` and read with `readSave` gives the same set.
- [ ] **Step 2: Run** `cd /tmp/lb && cmake . >/dev/null && make -j2 game_test 2>&1 | grep -E " error" | head`. Expected: compile errors naming `talk.h`, `NpcAnswer`, `kQuestNotStarted`, `SaveGame::met`.
- [ ] **Step 3: Implement** the interfaces above. `npcPickLine`: if `!met` and a fitting first-meeting line exists, the first one; otherwise among the fitting lines that are not first-meeting lines, the first whose index is greater than `lastSaid`, else the first (wrap); none → -1. Quest ids are compared with `QuestLog::find`.
- [ ] **Step 4: Run** `make -j2 game_test && ./game_test > /tmp/gt.log; grep -E "FAIL" /tmp/gt.log; tail -1 /tmp/gt.log`. Expected: no FAIL, `all passed`.
- [ ] **Step 5: Commit** "Talking rules: which line, answers and their quest actions, the met list".

### Task 2: Text in the box: stars, pages, typing (portable)

**Files:**
- Modify: `src/game/talk.h`, `src/game/talk.cpp`
- Test: `tests/game_test.cpp`

**Interfaces:**
- Produces:
  ```cpp
  struct TalkRun { std::string text; bool key = false; };   // key: written *between stars* (bright, bold)
  using TalkRow = std::vector<TalkRun>; using TalkPage = std::vector<TalkRow>;
  // the text in rows no wider than maxWidth (width(run text, key) in pixels), split between words; a word wider than a row is split by letters;
  // `rows` rows a page. Stars are not shown; a star never closed makes the rest key. Empty or only stars: one empty page.
  std::vector<TalkPage> talkLayout(const std::string& text, const std::function<float(const std::string&, bool)>& width, float maxWidth, int rows = 3);
  int talkLetters(const TalkPage& p);                 // its letters (UTF-8 code points, spaces counted)
  TalkPage talkTyped(const TalkPage& p, int letters); // only its first `letters` letters
  bool talkLetterSounds(uint32_t codepoint);          // letters and digits (any script): yes; spaces and punctuation: no
  ```

- [ ] **Step 1: Write the failing tests**, with `width = 10 px per code point` (key runs 11 px):
  - `"talk: stars mark key words"` — `"Go to *the old mill* now"` at width 1000 → one page, one row, runs `"Go to "`, `"the old mill"` (key), `" now"`.
  - `"talk: rows and pages"` — 12 words of 5 letters (`"aaaaa bbbbb ..."`) at maxWidth 120 → rows of 2 words, 2 pages (3 rows + 3 rows); no row wider than 120; joining all runs gives back the text without the stars (spaces between rows dropped at the break).
  - `"talk: a word wider than a row"` — `"abcdefghijklmnopqrstuvwxyz"` at maxWidth 100 → rows of 10, 10, 6 letters; nothing lost.
  - `"talk: odd text"` — `""` → 1 page with no letters; `"**"` → 1 page with no letters; `"a *b c"` → `"b c"` is key; a key phrase broken over two rows stays key on both.
  - `"talk: typing"` — `talkLetters` of the mill page is 22; `talkTyped(p, 8)` joined is `"Go to th"` with `"th"` key; `"\xC3\xBC"` counts as 1 letter.
  - `"talk: which letters make a sound"` — `'a'`, `'Z'`, `'7'`, `0xFC` yes; `' '`, `','`, `'!'`, `'*'` no.
- [ ] **Step 2: Run** `make -j2 game_test 2>&1 | grep -E " error" | head`. Expected: errors naming `talkLayout`, `TalkRun`.
- [ ] **Step 3: Implement** them in `talk.cpp`. Words are split on spaces; a row break drops the space at the break.
- [ ] **Step 4: Run** the suite as in Task 1. Expected: all passed.
- [ ] **Step 5: Commit** "Talking text: key words, rows and pages, typing".

### Task 3: Talking in play (the prompt, the keys, the lines, the quests, the met list)

**Files:**
- Create: `src/app/app_talk.cpp` (add to the app's source list in `CMakeLists.txt`)
- Modify: `src/app/app.h`, `src/app/app_hud.cpp` (the prompt chain at the door's OPEN), `src/app/app_setup.cpp` (the Use chain at line ~959; `OnKey`), `src/app/app_update.cpp` (controls and mouse look), `src/app/app_tools_cables.cpp` (`act`), `src/app/app_spells.cpp` (`can`), `src/app/app_world.cpp` (the quest actions), `src/app/app_titleflow.cpp` (save and load `met`), `src/app/app_ui.cpp` (new game and leaving play), `src/app/app_npcs.cpp` (a talking NPC turns and holds)

**Interfaces:**
- Consumes: Task 1 and 2's functions; `npcRt`, `npcs`, `questLog`, `questBook`, `QuestSync`, `QuestReward`, `HudFinisherPrompt`, `GameSnd`, `Capture`.
- Produces (app.h):
  ```cpp
  struct TalkState { bool on = false; int npc = -1, line = -1; bool reply = false; std::vector<TalkPage> pages; int page = 0; float typed = 0; int sounded = 0;
                     bool choosing = false; std::vector<int> answers; int choice = 0; float fade = 0; } talk;   // fade: 0..1, the box in / the HUD out
  std::set<std::string> npcMet; std::map<std::string, int> npcLastSaid;
  int NpcTalkInReach() const;   // the npcRt / npcs index the hero can talk to now, or -1
  void TalkStart(int npc); void TalkSay(const std::string& text); void TalkUse(); bool TalkKey(WPARAM k); void TalkStep(double dt); void TalkEnd();
  void TalkPick(int shownIndex);   // an answer: choice confirm, its quest action, its reply (or the end)
  float TalkTextWidth(const std::string& s, bool key) const;   // in 1080p pixels: the game font at 40 px (key: + 1 px for the bold); layout is in 1080p units, drawing scales by s
  void QuestStartBy(const std::string& id); void QuestNextBy(const std::string& id);   // the events' SetQuest / QuestNext bodies, moved out (toasts, reward, QuestSync)
  ```

- [ ] **Step 1: Move** the bodies of `Do::SetQuest` and `Do::QuestNext` (app_world.cpp ~110 and ~116) into `QuestStartBy(id)` / `QuestNextBy(id)`, and have the event cases call them. The events behave as before.
- [ ] **Step 2: Write `NpcTalkInReach`**: in play, hero on the ground, not resting, not on a ledge, not talking; the nearest placed NPC within 2 blocks (horizontal, feet within 1.5 blocks up or down) whose direction is within 60° of `player.yaw`; not lying in bed (`at.lying`); with `npcPickLine(...) >= 0` for the world's minute, `npcMet`, `npcLastSaid`.
- [ ] **Step 3: The prompt and the key.** In `app_hud.cpp`'s prompt chain, after the door's branch and before the shrine's: `HudFinisherPrompt(dl, key, "TALK")` when `NpcTalkInReach() >= 0`. In the Use chain (app_setup.cpp ~959): first `if (talk.on) { if (pressed(Act::Use)) TalkUse(); }`, then the door, then `NpcTalkInReach() >= 0` → `TalkStart`, then the shrine.
- [ ] **Step 4: Write the conversation** in `app_talk.cpp`:
  - `TalkStart`: pick the line, mark met, remember `npcLastSaid`, `TalkSay(line text)`.
  - `TalkSay`: `talkLayout(text, TalkTextWidth, 1260 - 2 * 84)` (1092, in 1080p units), page 0, typed 0, `choosing = false`.
  - `TalkStep(dt)`: the fade toward 1 (or 0 after the end) over 0.25 s; typing at 45 letters/s; every new letter for which `talkLetterSounds` is true plays `talkLetter`, but only if at least 2 letters passed since the last sound; when the last page of a line with shown answers (`npcAnswerShown`) has typed, `choosing = true`, and the mouse is released (`Capture(false)`); the conversation ends if its NPC stops being placed (their place changed) or play stops.
  - `TalkUse`: page still typing → show it all; else if choosing → `TalkPick(choice)`; else `talkNext` sound, next page; past the last page → a reply line ends; a line ends unless it has shown answers (then choosing).
  - `TalkPick`: `talkChoose` sound; `StartQuest` → `QuestStartBy`, `NextStep` → `QuestNextBy`; non-empty reply → `reply = true; TalkSay(reply)`; else `TalkEnd`.
  - `TalkKey(k)` (called first in `OnKey` while `talk.on`, returns true when it used the key): Escape → `TalkEnd`; while choosing, W / Up and S / Down move the choice with the "Every menu" moving sound (`UiSnd(&PlayerSounds::uiHover)`). The mouse wheel moves the choice too.
  - `TalkEnd`: `talk.on = false` (the fade runs out on its own), `Capture(true)`.
- [ ] **Step 5: Hold the hero and the NPC.** While `talk.on`: no `Controls` and no mouse look (app_update.cpp ~11–13), `act` false (app_tools_cables.cpp ~98), no spells (`can` in app_spells.cpp), Escape doesn't pause. The talking NPC (`NpcsStep`): standing and wandering ones turn toward the hero at up to 270°/s (yaw); sitting and working ones don't; their place doesn't jump while talking.
- [ ] **Step 6: The met list.** Saving puts `npcMet` into `g.met`; loading sets `npcMet = g.met` and clears `npcLastSaid`; starting play from the editor or a new game clears both; `TalkEnd` runs when play stops or a save loads.
- [ ] **Step 7: Check** with `/tmp/stubcheck.sh /tmp/now` on each changed app file (one at a time), the hidden-code scan, and the Linux suite. Expected: no new errors; scan prints nothing; all passed.
- [ ] **Step 8: Commit** "Talking to NPCs: TALK, their lines, answers that start or tick a quest, the met list", push, and check the Windows run is green.

### Task 4: The dialogue box, its sounds, the HUD fading

**Files:**
- Modify: `src/app/app_talk.cpp` (`TalkDraw`), `src/app/app_hud.cpp` (`GameHud`), `src/app/app.h`, `src/game/sound.h`, `src/game/sound.cpp`, the Screens window code (the page list), `src/app/app_ui.cpp` (`DrawHud` calls `TalkDraw` in play)
- Test: `tests/game_test.cpp`

**Interfaces:**
- Produces: `PlayerSounds::talkLetter, talkNext, talkChoose`; `ScreenDialogue` in `ScreenPage` before `SCREEN_PAGES`, named "Dialogue"; slot keys `talk_letter` ("Every letter as it appears"), `talk_next` ("Text confirm (next)"), `talk_choose` ("Choice confirm"), group "Dialogue". `void App::TalkDraw(ImDrawList* dl)`; `void App::HudFade(ImDrawList* dl, int fromVtx, float alpha)` (multiplies the alpha of the vertices added since `fromVtx`).

- [ ] **Step 1: Write the failing test** `"sounds: the Dialogue page"`: `gameSoundSlots()` has `talk_letter`, `talk_next`, `talk_choose`, each on `ScreenDialogue`; a `PlayerSounds` with a file in `talkLetter` written and read back (the existing sounds text) keeps it.
- [ ] **Step 2: Run** the build. Expected: errors naming `talkLetter` / `ScreenDialogue`.
- [ ] **Step 3: Add** the three sets, the slots and the page (its name in the page names array).
- [ ] **Step 4: Run** the suite. Expected: all passed.
- [ ] **Step 5: Draw the box** (`TalkDraw`, alpha = `talk.fade`, everything scaled by `s`): the shadow, the box, the inner line with its two side diamonds (`UiDiamond`), the name tag (pointed plate, the name with `SpacedText` in the game font), the typed rows (`talkTyped`; key runs white #ffffff drawn twice, 1 px apart), and:
  - typed and not choosing: the pulsing diamond (`UiGlow` + `UiDiamond`, pulse 1.2 s) centred on the bottom edge, and `UiKeyCap` + NEXT at the lower right;
  - choosing: CHOOSE at the lower right and the answer plates on the right (picked: white edge, `UiGlow`, bold white text, a `UiDiamond` on each side; others: the dim line and grey text); the mouse hovering a plate picks it, a click is `TalkPick`.
  - The box is never wider than the screen minus 2 x 40 px.
- [ ] **Step 6: Fade the HUD.** `GameHud` records `dl->VtxBuffer.Size` at its start and calls `HudFade(dl, start, 1 - talk.fade)` at its end; the prompts are not drawn while `talk.on`.
- [ ] **Step 7: Preview** (local, not committed): add `TalkDraw` to `/tmp/hudh/build.sh`'s extract list and a `talk` mode to `/tmp/hudh/main.cpp` that fills `talk` with a sample line ("Old Tom", `"The *old mill* is past the bridge. Mind the geese, they bite."`) typed halfway, and a second picture choosing between 3 answers. Look at both pictures against the spec's sizes.
- [ ] **Step 8: Check** (stub check per file, scan, suite), commit "The dialogue box: name tag, typing, NEXT, answers; the HUD fades while talking", push, Windows green.

### Task 5: The NPCs window: answers, quest choices, boxes

**Files:**
- Modify: `src/app/app_npcs.cpp`

**Interfaces:**
- Consumes: Task 1's `NpcAnswer`, constants; Task 3's `TalkTextWidth`.

- [ ] **Step 1: The step box** of a line's quest becomes a combo: "any step", "not started", "done", then "step 0" … "step N-1" (N = that quest's objective count in `questBook`); it stores `kQuestAnyStep`, `kQuestNotStarted`, `kQuestDone` or the number.
- [ ] **Step 2: Answers** under each line (up to 4, "+ Add an answer" hidden at 4): the answer's text, its reply (multiline), its action combo (Nothing / Starts a quest / Ticks off a step of), its quest combo (the book's quests) and, for "ticks off", its step combo; new answers default to the line's quest and step (step 0 if the line's step is not a number). Each answer has an "x". Saves as the other fields do.
- [ ] **Step 3: Boxes:** after each line's text, "N boxes" (greyed) when `talkLayout(text, TalkTextWidth, 1092).size() > 1`. Remove the "Talking comes with the next NPC step" note.
- [ ] **Step 4: Check** (stub check, scan, suite), commit "NPCs window: answers with quest actions, quest step choices, box count", push, Windows green.

### Task 6: Wandering inside their area

**Files:**
- Modify: `src/game/npcs.h`, `src/game/npcs.cpp`, `src/app/app.h` (`NpcRt`), `src/app/app_npcs.cpp` (`NpcsStep`)
- Test: `tests/game_test.cpp`

**Interfaces:**
- Produces (npcs.h):
  ```cpp
  MapPt npcWanderTarget(const MapArea& a, uint32_t seed);   // a point inside the outline (areaContains), from the seed
  // can an NPC stand at (x, z) on the floor at floorY: inside the outline, the block under it solid, floorY and floorY + 1 free
  bool npcStepOk(const MapArea& a, double x, double z, int floorY, const std::function<bool(int, int, int)>& solid);
  ```
- `NpcRt` gains: `bool walking = false; double waitT = 0; MapPt target{}; uint32_t seed = 0; int floorY = 0;`

- [ ] **Step 1: Write the failing tests:**
  - `"npcs: wander targets are inside"` — the L-shaped area from the earlier test: 50 seeds all inside; at least 2 different points.
  - `"npcs: a wander step"` — ground solid at y ≤ 63, a wall at x = 5 (y 64–65): `npcStepOk(sq, 2.5, 2.5, 64, solid)`; `!npcStepOk(sq, 5.5, 2.5, 64, solid)` (wall); `!npcStepOk(sq, 12, 2, 64, solid)` (outside); `!npcStepOk(sq, 2.5, 2.5, 66, solid)` (no floor under it: air at 65); a 1-block ceiling at y 65 → not ok.
- [ ] **Step 2: Run** the build. Expected: errors naming `npcWanderTarget`, `npcStepOk`.
- [ ] **Step 3: Implement** them.
- [ ] **Step 4: Run** the suite. Expected: all passed.
- [ ] **Step 5: Wander in `NpcsStep`** for placed NPCs whose activity is Wander, whose place is an area (or home), within the view distance and not talking:
  - waiting: `waitT` counts down (a new wait is 2–6 s from the seed), then a target (`npcWanderTarget` with the next seed);
  - walking: turn toward the target at up to 270°/s, move at 1.4 blocks/s along the facing, and before each move check `npcStepOk` for the point 0.4 blocks ahead on `floorY` with a solid function that is `SolidAt` plus the cells inside any Door object's bounds; not ok, or within 0.3 blocks of the target → wait again;
  - the pose: `heroPose` with `fwd = 1.4` while walking, `0` while waiting (the same `HeroState`);
  - `floorY` is the floor they were placed on; they never change floors.
- [ ] **Step 6: Check** (stub check, scan, suite), commit "NPCs wander inside their area", push, Windows green.

### Task 7: The editor fixes set aside earlier

**Files:**
- Modify: `src/game/npcs.h`, `src/game/npcs.cpp`, `src/app/app_npcs.cpp`
- Test: `tests/game_test.cpp`

**Interfaces:**
- Produces: `NpcDef::bedPicked` (bool, saved in the `home` row as a third number, old files read as false). `assignBeds` keeps a picked bed (when free and in the home); an unpicked one may be reassigned, and the window shows "(the first free one)" for it.

- [ ] **Step 1: Write the failing tests:** `"npcs: a picked bed is remembered"` (saved and loaded; an old `home a b` row loads unpicked); `"npcs: a new villager's day is in order"` (the window's new-villager default comes from `npcNewVillager(name)` in npcs.cpp, its routine sorted by minute).
- [ ] **Step 2: Run** the build. Expected: errors naming `bedPicked`, `npcNewVillager`.
- [ ] **Step 3: Implement** them, and in the window: the bed combo shows "(the first free one)" for an unpicked bed; `NpcProblem` reports a hair style the body model doesn't have; an NPC whose body model is missing appears in play with the hero's body model; the day rows of an NPC from another world show their place numbers ("area 3"), not this world's names.
- [ ] **Step 4: Run** the suite. Expected: all passed.
- [ ] **Step 5: Check** (stub check, scan, suite), commit "NPCs window: picked beds remembered, missing hair flagged, small fixes", push, Windows green.

## After the last task

- Run the whole Linux suite: `cd /tmp/lb && make -j2 && for t in game_test world_test mesher_test library_test shapes_test terrain_test; do ./$t > /tmp/$t.log 2>&1; echo "$t $(tail -1 /tmp/$t.log)"; done`. Expected: every line `all passed`.
- Check the last commit's Windows run is green.
