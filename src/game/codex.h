// codex.h : the book of every enemy he has fought (the project's codex_pages*.json): its pages by category, which of them he has, whether
// he has looked at them, how many he has beaten; and how a page bends while it turns.
#pragma once
#include <map>
#include <string>
#include <vector>

namespace mc {

struct CodexPage {
    std::string key;                                  // its drawing's name ("p_skeletons"): what a save and enemies.txt call the page
    int cat = 0; std::string paper, name, line, note; // name "": blotted out in the book; note: in the margin
    std::vector<std::string> text;                    // paragraphs
};
struct CodexBook {
    std::vector<std::string> cats; std::vector<CodexPage> pages;
    bool on() const { return !pages.empty(); }
    bool load(const std::string& json, std::string* error = nullptr);
    int find(const std::string& key) const;           // -1: none
    // the page of a kind of enemy: the one set for it (own), else the one whose name (or drawing's name) is in its name, its model or its
    // id - the longest that is. -1: he has none
    int pageOf(const std::string& own, const std::string& name, const std::string& model, const std::string& id) const;
};
struct CodexKnown {                                   // what he has of it (saved with the journey)
    struct Page { int beaten = 0; bool seen = false; };
    std::map<std::string, Page> pages;
    bool has(const std::string& key) const { return pages.count(key) > 0; }
    bool meet(const std::string& key);                // the first fight: true if the page is new
    void beat(const std::string& key) { if (!key.empty()) pages[key].beaten++; }
    std::string text() const; void parse(const std::string& text);
};
struct CodexSpread { int cat = 0, page = -1; };       // two pages lying open; page -1: covered in ink, nothing written yet
// the spreads in order: each category's pages he has, then a dark one while something is missing in it (or nothing is in it yet)
std::vector<CodexSpread> codexSpreads(const CodexBook& b, const CodexKnown& k);

constexpr int kCodexStrips = 12, kCodexSheets = 4; constexpr float kCodexTurn = 0.9f, kCodexApart = 0.13f;
// a sheet of paper turning, as 12 upright strips hinged on each other (u: 0 lies right, 1 lies left; w: a page's width): where each strip's
// inner edge is (x from the spine, z up from the book) and how far it has turned (0 .. pi). The free edge lags behind: the sheet bends
struct CodexBend { float x[kCodexStrips + 1], z[kCodexStrips + 1], a[kCodexStrips]; };
CodexBend codexBend(float u, float w, bool forward);

}
