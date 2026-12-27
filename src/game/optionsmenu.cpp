// optionsmenu.cpp : see optionsmenu.h
#include "optionsmenu.h"
#include <algorithm>
#include <cmath>

namespace mc {

const char* optTabName(int tab) {
    static const char* n[OPT_TABS] = { "SOUND", "DISPLAY", "GRAPHICS", "CONTROLS" };
    return tab >= 0 && tab < OPT_TABS ? n[tab] : "";
}
const std::vector<std::string>& optTabGroups(int tab) {
    static const std::vector<std::string> g[OPT_TABS] = {
        { "Sound" }, { "Display" }, { "World", "Lighting", "Shadows", "Water", "Voxel tracing", "Post-processing" }, { "Controls" } };
    static const std::vector<std::string> none;
    return tab >= 0 && tab < OPT_TABS ? g[tab] : none;
}
static std::string upper(std::string s) { for (char& c : s) if (c >= 'a' && c <= 'z') c = (char)(c - 32); return s; }

std::vector<OptRow> optionRows(const Settings& s, int tab) {
    std::vector<OptRow> rows; const auto& defs = optionDefs(); const auto& groups = optTabGroups(tab);
    bool groupHeads = groups.size() > 1;
    for (const std::string& g : groups) {
        bool headDone = false; std::string sec = "\x01";
        for (int i = 0; i < (int)defs.size(); i++) {
            const OptionDef& d = defs[i];
            if (d.group != g || d.type == OptType::Reset || !optionShown(s, d, true)) continue;
            if (groupHeads && !headDone) { rows.push_back({ OptRow::Heading, upper(g), -1 }); headDone = true; }
            if (d.section != sec) { sec = d.section; if (!sec.empty()) rows.push_back({ OptRow::SubHeading, sec, -1 }); }
            rows.push_back({ OptRow::Option, "", i });
        }
    }
    return rows;
}

static bool inMenu(const OptionDef& d) { return d.inGame && d.type != OptType::Reset && d.type != OptType::Preset; }

void copyMenuOptions(const Settings& from, Settings& to) {
    for (const OptionDef& d : optionDefs()) {
        if (!inMenu(d)) continue;
        if (d.type == OptType::Key) { to.keys.key[d.act][0] = from.keys.key[d.act][0]; to.keys.key[d.act][1] = from.keys.key[d.act][1]; }
        else if (d.type == OptType::Pad) to.pad.btn[d.act] = from.pad.btn[d.act];
        else optionSet(to, d, optionGet(from, d));
    }
}
int menuDifferences(const Settings& a, const Settings& b) {
    int n = 0;
    for (const OptionDef& d : optionDefs()) {
        if (!inMenu(d)) continue;
        if (d.type == OptType::Key) { if (a.keys.key[d.act][0] != b.keys.key[d.act][0] || a.keys.key[d.act][1] != b.keys.key[d.act][1]) n++; }
        else if (std::fabs(optionGet(a, d) - optionGet(b, d)) > 1e-4f) n++;
    }
    return n;
}

void OptionsMenu::open(const Settings& live) {
    pending = live; applied = live; tab = 0; row = 0; keySlot = 0; rebinding = -1; rebindingPad = -1; lostAct = -1; ask = Ask::None; askSel = 0; scroll = 0;
    refresh(); move(0);
}
void OptionsMenu::refresh() {
    int keepDef = row >= 0 && row < (int)rows.size() ? rows[row].def : -1;
    rows = optionRows(pending, tab);
    row = -1; for (int i = 0; i < (int)rows.size(); i++) if (rows[i].kind == OptRow::Option && rows[i].def == keepDef) row = i;
    if (row < 0) { row = 0; move(0); }
}
const OptionDef* OptionsMenu::picked() const {
    if (row < 0 || row >= (int)rows.size() || rows[row].kind != OptRow::Option) return nullptr;
    return &optionDefs()[rows[row].def];
}
void OptionsMenu::move(int dir) {
    int n = (int)rows.size(); follow = true; if (n == 0) { row = 0; return; }
    if (dir == 0) { for (int i = std::clamp(row, 0, n - 1); i < n; i++) if (rows[i].kind == OptRow::Option) { row = i; return; } return; }
    for (int k = 1; k <= n; k++) {   // (wraps round)
        int i = ((row + dir * k) % n + n) % n;
        if (rows[i].kind == OptRow::Option) { row = i; keySlot = 0; return; }
    }
}
void OptionsMenu::pickRow(int i) { if (i >= 0 && i < (int)rows.size() && rows[i].kind == OptRow::Option && i != row) { row = i; keySlot = 0; } }
void OptionsMenu::setTab(int t) { tab = ((t % OPT_TABS) + OPT_TABS) % OPT_TABS; rows = optionRows(pending, tab); row = 0; keySlot = 0; move(0); scroll = 0; follow = true; }
void OptionsMenu::scrollStep(float wheel, int shown) {
    if (wheel != 0) { scroll -= wheel * 3; follow = false; }
    else if (follow) {
        if (row < (int)scroll + 1) scroll = (float)std::max(0, row - 1);
        else if (row > (int)scroll + shown - 2) scroll = (float)(row - shown + 2);
        follow = false;
    }
    scroll = std::clamp(scroll, 0.f, (float)std::max(0, (int)rows.size() - shown));
}
void OptionsMenu::tabStep(int dir) { setTab(tab + dir); }
void OptionsMenu::change(int dir) {
    const OptionDef* d = picked(); if (!d || dir == 0) return;
    if (d->type == OptType::Key) { keySlot = dir > 0 ? 1 : 0; return; }
    optionStep(pending, *d, dir);
    refresh();
}
void OptionsMenu::resetTab() {
    for (const std::string& g : optTabGroups(tab)) optionReset(pending, g);
    refresh();
}
void OptionsMenu::startRebind() { const OptionDef* d = picked(); if (d && d->type == OptType::Key) { rebinding = d->act; lostAct = -1; } }
void OptionsMenu::startPadRebind() { const OptionDef* d = picked(); if (d && d->type == OptType::Pad) { rebindingPad = d->act; lostAct = -1; } }
void OptionsMenu::rebindPadTo(int button) {
    if (rebindingPad < 0) return;
    lostAct = -1;
    if (button >= 0) for (int a = 0; a < (int)Act::COUNT; a++) if (a != rebindingPad && pending.pad.uses((Act)a, button)) lostAct = a;
    pending.pad.set((Act)rebindingPad, button); rebindingPad = -1;
}
void OptionsMenu::rebindTo(int vk) {
    if (rebinding < 0) return;
    lostAct = -1;
    if (vk) for (int a = 0; a < (int)Act::COUNT; a++) if (a != rebinding && pending.keys.uses((Act)a, vk)) {
        lostAct = a;
        // (it keeps its other key, if it has one; with none left it simply has none - shown in the menu)
    }
    if (vk) pending.keys.set((Act)rebinding, keySlot, vk); else pending.keys.key[rebinding][keySlot] = 0;
    rebinding = -1;
}
void OptionsMenu::apply(Settings& live) { copyMenuOptions(pending, live); applied = pending; copyMenuOptions(live, applied); ask = Ask::None; }
void OptionsMenu::discard() { pending = applied; ask = Ask::None; refresh(); }
bool OptionsMenu::back() {
    if (rebinding >= 0 || rebindingPad >= 0) { rebinding = rebindingPad = -1; return false; }
    if (ask == Ask::Leave) { ask = Ask::None; return false; }   // (Esc on the question: keep editing)
    if (dirty()) { ask = Ask::Leave; askSel = 0; return false; }
    return true;
}

}
