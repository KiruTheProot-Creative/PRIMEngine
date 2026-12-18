# NPCs talking (the dialogue box) and wandering: design

2026-12-18. ZS-Engine. Builds on the NPC editor (docs/superpowers/plans/2026-12-17-npc-editor.md): NPCs stand, work and sleep where their day puts them, but there is no way to talk to them, and "wander" does nothing.

## Intent

The developer walks up to a villager, sees a TALK prompt, presses E, and the villager speaks in the game's dialogue box (the designer's accepted mockups: a Twilight Princess style box with a name tag). Answers can be picked, and an answer can start a quest or tick off a quest's step. Villagers whose day says "wander" stroll around inside their area instead of standing still.

## Decided by the developer

- The Twilight Princess box, with a name tag on the box (the designer's concept and mockups, accepted as a whole).
- Text only. Sounds: a small sound for every letter as it appears; text confirm (pressing next); choice confirm (picking an answer). The developer makes the sounds.
- The design below was approved as proposed ("would good"), including answers that can start a quest or tick off a step.
- Wandering inside their own area should work (reported missing).

## Goals

1. **The TALK prompt.** In play, when the hero is on the ground within about 2 blocks of an NPC and facing them (about 60 degrees either side), the HUD shows TALK with the Use key cap, in the style of the doors' OPEN prompt. A door in reach comes first; talking comes before shrines.
2. **Talking.** Use opens the conversation:
   - the hero stops: no moving, attacking or jumping, and the camera stays;
   - the NPC turns to face the hero (and stops wandering);
   - the HUD fades out over about 0.25 s and fades back after.
3. **The box** (sizes for 1920 x 1080, scaled with the screen height):
   - 1260 x 236, centred, 66 px above the bottom;
   - rounded 22 px, fill rgba(9,9,11,0.78), with a soft shadow;
   - a thin inner line (#acacac at 38 %) 9 px inside it, with small grey diamonds on its left and right edges.
4. **The name tag:** an iron plate with pointed ends (1 px #acacac edge, a #2f2f31 to #151517 gradient), on the box's top edge 50 px from its left end, half above the box. The name is in spaced capitals, #ececec. The game font is used for all the box's text; there is no italic.
5. **The text:**
   - 40 px, line height 1.36, #d4d4d4, up to 3 rows, 84 px padding left and right.
   - Words written between stars in the editor (`*the old mill*`) show bright white and bold. Bold is drawn by repeating the text 1 px to the side. The stars are not shown.
   - The text types in at about 45 letters a second. Each letter that appears plays the letter sound; spaces and punctuation make none, and at most one sound plays per 2 letters.
   - A line longer than 3 rows continues in the next box (a page), split between words.
6. **Next:**
   - While a page types, nothing shows. Pressing Use finishes the page at once.
   - Once the page is done, a pulsing diamond (white edge, soft glow) sits centred on the box's bottom edge, with the key cap and NEXT at the box's lower right.
   - Pressing Use then plays text confirm and goes to the next page; after the last page of the last line, the conversation ends.
   - Escape or the pause key also ends it (as if every page was read; choices are not picked).
7. **Choices:**
   - A line can have up to 4 answers. Once its last page has typed, the answers stack on the right, as in the mockup: 500 x 70 each, 18 px apart, starting 330 px from the top and 150 px from the right edge. The corner hint reads CHOOSE.
   - Up and down (W/S, the arrow keys, the mouse wheel) move between answers with the "Every menu" moving sound; the mouse hovers them.
   - The picked answer has a white edge with a soft glow, bold white text and a diamond on each side. The others have a dim line (#acacac at 45 %) and grey text #a6a6a6.
   - Use or a click picks one and plays choice confirm. Its reply, if it has one, is then said in the box like a line (its own pages). Its quest action happens when it is picked:
     - start a quest (it shows in the quest log, as an event's "set the quest" does);
     - or tick off step N of a quest (as an event's "next objective" does). N is set with the answer (by default the line's own quest step).
   - *(Builder's call)* An answer whose action can't apply is not shown: "start" once the quest is in the log; "tick off step N" unless the quest is at step N and not done. So an answer acts once, and nothing more needs saving.
8. **Which line they say.** The lines whose conditions fit now:
   - the hour is inside the line's time range;
   - its quest condition (if it has a quest) fits. *(Builder's call, keeping what the editor already saves: -1 stays "any step".)* The step box gets three named choices besides the step numbers:
     - "any step" (-1, as now): the quest is started and not done;
     - "not started" (-2): the quest isn't in the log yet;
     - "done" (-3): the quest is done.
     - A number N: the quest is started, not done, and at step N.
   - first-meeting lines fit only before the first talk; the others fit any time.
   - The first talk says the first fitting first-meeting line if there is one; otherwise the fitting lines take turns: each talk says the next one in the list after the last one said, wrapping around.
   - No fitting line: no TALK prompt for that NPC.
   - *(Builder's call)* Asleep NPCs (in their bed) can't be talked to: no TALK prompt. Sitting and working NPCs can, but they don't turn (their body stays at their spot; turning heads comes later). Standing and wandering NPCs turn to face the hero.
   - "Met" (talked to at least once) is saved with the save game, per NPC id. Which line was said last is not saved; it starts again at the first fitting line after loading.
9. **Wandering.** An NPC whose current activity is Wander and whose place is an area (or Home) walks inside that area's outline:
   - it picks a spot inside the outline on the floor it stands on;
   - it walks there in a straight line at walking speed (about 1.4 blocks a second), turning smoothly, with the hero's animator walking;
   - it stops when the next block ahead is not floor with two free blocks above it, or is not inside the outline, or would be a step of more than half a block;
   - then it waits 2 to 6 seconds idle and picks a new spot.
   - Door objects block them (opening doors comes with the later walking plan).
   - Only NPCs within the view distance wander; the others stay where they are. When their day moves on, they jump to the new place as now.
   - Talking stops a wanderer until the conversation ends.
10. **The editor.**
    - Each line in the NPCs window gets up to 4 answers. An answer has its text, a reply text, and a quest action: none, "start" a quest, or "tick off step N of" a quest. The quest comes from the quest book, as for the line's own quest.
    - The window shows a preview of how a line breaks into pages: "2 boxes" next to a long line.
    - The Screens window gets a **Dialogue** page with three sound slots: letter, text confirm and choice confirm. Each slot holds several sounds that play at random, like the other slots.

## Non-goals

- Wren's floating words, the hollowed's barks, signs and inscriptions, the legend, items and tutorials boxes: later.
- The camera framing over the shoulder: later.
- A text speed option in Options: later (the concept leaves it open).
- The swallowed: they never speak. Their state doesn't exist yet; this plan changes nothing about them.
- Walking between places, finding the way and opening doors: the later walking plan.
- Controller buttons in the key caps: the key caps show the keyboard key, as the rest of the HUD does.

## Anti-goals

- Talking that can get stuck: no way out of the box, or the hero unable to move after it.
- Wanderers walking through walls, out of their house, or into the air.
- The box covering the text badly at other screen sizes: it scales with the screen height and is never wider than the screen minus a margin.

## Approaches considered

- **The box as ImGui drawing on the HUD's draw list** (chosen): the HUD, menus and title screen are all drawn this way, with the existing helpers (diamonds, key caps, the game font, spaced text, glows). Cheap, and consistent with the menus' look.
- A separate textured UI layer: would need a new pipeline for nothing the draw list can't do.
- Pre-rendered box art from the project's ui folder: the concept's box is simple shapes; the plain drawing matches it exactly. (The ui folder's art can be added later the way the menus allow.)

For wandering:
- **Straight-line strolls inside the area, checked block by block** (chosen): small, no pathfinding, can't leave the outline or walk through walls.
- A grid search inside the area: belongs to the later walking plan, which needs it for whole routes anyway.

## Left to the builder

- The exact shapes of the name tag's points, the diamonds' sizes and the shadow.
- How the letter-sound limit is counted at other speeds.
- Where the conversation's code lives and how talking state is kept, as long as play, the HUD and saving use it as above.
- The NPC's collision size while wandering (about the hero's width).
- Tests: the portable parts (which line is said, pages, stars, the save's met list, the wander step check, answer actions on the quest log) get unit tests; the drawing is checked by the Windows build and a preview picture.
