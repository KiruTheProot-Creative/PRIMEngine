// optionsmenu.h : the game's Options menu (the title screen, the pause menu): tabs, the rows of each, moving and changing,
// changes waiting for Apply, rebinding keys. What it shows comes from options.h; the app draws it (app_options.cpp).
#pragma once
#include "options.h"
#include <string>
#include <vector>

namespace mc {

enum OptTab { TabSound, TabDisplay, TabGraphics, TabControls, OPT_TABS };
const char* optTabName(int tab);                          // "SOUND", "DISPLAY", "GRAPHICS", "CONTROLS"
const std::vector<std::string>& optTabGroups(int tab);     // which option groups each tab shows

struct OptRow {
    enum Kind { Heading, SubHeading, Option } kind = Option;
    std::string text;                                      // a heading's words
    int def = -1;                                          // an option: its index in optionDefs()
};
std::vector<OptRow> optionRows(const Settings& s, int tab);   // the tab's rows (the game's options only; ones that need another one on: while it is)

// copying the menu's options from one Settings to another (only those: what else changes while playing stays)
void copyMenuOptions(const Settings& from, Settings& to);
int menuDifferences(const Settings& a, const Settings& b);   // how many of the menu's options differ

struct OptionsMenu {
    Settings pending;                // what the menu shows and changes
    Settings applied;                // what the game uses (as it was when opened / last applied)
    int tab = 0, row = 0;            // the picked row (an option, never a heading)
    int keySlot = 0;                 // on a key's row: its first or second key
    int rebinding = -1;              // a key being set: the Act (-1: none)
    int rebindingPad = -1;           // a controller button being set: the Act
    int lostAct = -1;                // the last key set was another action's: that one has none now (shown once)
    enum class Ask { None, Leave } ask = Ask::None; int askSel = 0;   // leaving with changes: Apply / Discard / Keep editing
    std::vector<OptRow> rows;
    float scroll = 0; bool follow = true;   // the first row shown; follow: the keys moved, the list goes along with the picked row (never after the wheel or the mouse)

    void scrollStep(float wheel, int shown);               // each frame: the wheel, or following the picked row; `shown` rows fit
    void open(const Settings& live);                       // from the game's settings, on its first tab
    void refresh();                                        // the rows again (an option turned on / off shows / hides others)
    bool dirty() const { return menuDifferences(pending, applied) > 0; }
    const OptionDef* picked() const;                       // the picked row's option (null: none)
    void move(int dir);                                    // up / down to the next option (headings skipped)
    void pickRow(int i);                                   // (the mouse)
    void tabStep(int dir);                                 // the next / previous tab (wraps)
    void setTab(int t);
    void change(int dir);                                  // left / right: the picked option one step (a key's row: its first / second key)
    void resetTab();                                       // the tab's options back to how they start (pending)
    void startRebind();                                    // on a key's row: the next key pressed sets it
    void rebindTo(int vk);                                 // that key (0: none)
    void startPadRebind();                                 // on a controller button's row: the next button pressed sets it
    void rebindPadTo(int button);                          // that button (-1: none)
    void apply(Settings& live);                            // the changes into the game
    void discard();                                        // forget them
    // Esc: back out of a rebind, the leave question, or (no changes) leave. True: the menu closes now.
    bool back();
};

}
