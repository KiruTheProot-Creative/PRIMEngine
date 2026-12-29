#include "codex.h"
#include "../core/json.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>

namespace mc {
static std::string low(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }

bool CodexBook::load(const std::string& text, std::string* error) {
    *this = CodexBook{}; Json j; if (!parseJson(text, j, error)) return false;
    for (const Json& c : j["categories"].a) cats.push_back(c.str());
    for (const Json& q : j["pages"].a) {
        CodexPage p; p.key = q["pic"].str(); if (p.key.empty() || find(p.key) >= 0) continue;
        p.cat = std::clamp((int)q["c"].num(), 0, std::max(0, (int)cats.size() - 1)); p.paper = q["pap"].str(); p.name = q["n"].str(); p.line = q["s"].str(); p.note = q["m"].str(); for (const Json& t : q["t"].a) p.text.push_back(t.str()); pages.push_back(p);
    }
    if (cats.empty() || pages.empty()) { *this = CodexBook{}; if (error) *error = "no \"categories\" and \"pages\" in it"; return false; }
    return true;
}
int CodexBook::find(const std::string& key) const { for (int i = 0; i < (int)pages.size(); i++) if (pages[i].key == key) return i; return -1; }
int CodexBook::pageOf(const std::string& own, const std::string& name, const std::string& model, const std::string& id) const {
    if (own == "none") return -1; if (!own.empty()) if (const int i = find(own); i >= 0) return i;   // ("none": on purpose)
    const std::string who = low(name + "|" + model + "|" + id); int best = -1; size_t bl = 0;
    for (int i = 0; i < (int)pages.size(); i++) for (std::string w : { low(pages[i].name), low(pages[i].key.rfind("p_", 0) == 0 ? pages[i].key.substr(2) : pages[i].key) }) {
        if (w.size() > 3 && w.back() == 's') w.pop_back();   // (Skeletons: a skeleton)
        if (w.size() > 3 && w.size() > bl && who.find(w) != std::string::npos) { best = i; bl = w.size(); }
    }
    return best;
}
bool CodexKnown::meet(const std::string& key) { if (key.empty() || has(key)) return false; pages[key] = Page{}; return true; }
std::string CodexKnown::text() const { std::ostringstream o; for (const auto& kv : pages) o << (o.tellp() > 0 ? " " : "") << kv.first << " " << kv.second.beaten << " " << (kv.second.seen ? 1 : 0); return o.str(); }
void CodexKnown::parse(const std::string& t) { pages.clear(); std::istringstream f(t); std::string k; int n = 0, s = 0; while (f >> k >> n >> s) pages[k] = Page{ std::max(0, n), s != 0 }; }

std::vector<CodexSpread> codexSpreads(const CodexBook& b, const CodexKnown& k) {
    std::vector<CodexSpread> v;
    for (int c = 0; c < (int)b.cats.size(); c++) { int all = 0, got = 0; for (int i = 0; i < (int)b.pages.size(); i++) if (b.pages[i].cat == c) { all++; if (k.has(b.pages[i].key)) { got++; v.push_back({ c, i }); } } if (!all || got < all) v.push_back({ c, -1 }); }
    return v;
}
CodexBend codexBend(float u, float w, bool forward) {
    auto ease = [](float q) { q = std::clamp(q, 0.f, 1.f); return q * q * (3 - 2 * q); };
    CodexBend b{}; const float sw = w / kCodexStrips; float x = 0, z = 0;
    for (int k = 0; k < kCodexStrips; k++) { const float lag = 0.26f * k / (kCodexStrips - 1), v = forward ? ease(u * 1.26f - lag) : 1 - ease((1 - u) * 1.26f - lag); b.a[k] = v * 3.14159265f; b.x[k] = x; b.z[k] = z; x += std::cos(b.a[k]) * sw; z += std::sin(b.a[k]) * sw; }
    b.x[kCodexStrips] = x; b.z[kCodexStrips] = z; return b;
}
}
