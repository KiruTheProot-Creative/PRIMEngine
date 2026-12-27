// app_lantern.cpp : part of App (app.h) - the lantern at the hero's hip (hiplantern.h): where it hangs, its light, its settings; shrines, which any model can be
#include "app.h"

void App::LanternStep(const MeshModel& m, const std::vector<double>& pose, const WorldObject& at, const std::vector<char>* ikOn, const std::vector<MeshReach>* reach, double dt) {
        heroLanternOn = false; const HipLantern& l = game.lantern; const int rp = heroRootPart(m); if (l.model.empty() || rp < 0) { heroSwing.hung = false; return; } auto lm = meshModels.find(l.model); if (lm == meshModels.end()) return; const MeshModel& q = lm->second;
        auto W = [&](V3 p) { return objectPoint(at, m.frame(), { (p.x - m.lo.x) * m.unitScale, (p.y - m.lo.y) * m.unitScale, (p.z - m.lo.z) * m.unitScale }); };
        const V3 h0{ l.at[0], l.at[1], l.at[2] }; const std::vector<V3> h = m.partCarry(pose, rp, { h0, h0 + V3{ l.at[0] >= 0 ? 1.0 : -1.0, 0, 0 } }, ikOn, reach); const V3 hip = W(h[0]); V3 side = W(h[1]) - hip; { const double sl = length(side); side = sl > 1e-9 ? side * (1 / sl) : V3{ 1, 0, 0 }; }
        const double px = at.scale / 16, tall = (lanternPivot(q).y - q.lo.y) * q.unitScale * 16 * l.size, wide = std::min(q.sx, q.sz) * 8 * l.size; std::vector<BodyBox> legs; for (const BodyBox& b : heroBoxes) if (b.part >= 0 && b.part < (int)m.parts.size() && (m.parts[b.part].name.find("thigh") != std::string::npos || m.parts[b.part].name.find("leg") != std::string::npos)) legs.push_back(b);
        const double len = std::max(1.0, tall * 0.6) * px; heroSwing.step(dt, hip, len, px, side, legs, wide * px * 0.8, at.pos.y + std::max(0.4 * tall, 1.0) * px); const V3 up = heroSwing.up(hip); GpuModel(l.model); if (!placeLantern(q, hip, up, at.yaw, at.scale * l.size, heroLantern)) return;
        heroLanternMid = hip - up * (tall * 0.62 * px); heroLanternOn = true;
    }
void App::LanternGlows(const std::string& model) {   // nobody has set its material up yet: its bright windows shine
        const std::string key = ModelMatKey(model); if (materials.of(key) != TexMaterial{}) return; TexMaterial t; t.glow = 1.6f; t.glowFrom = 0.72f; materials.put(key, t); matsDirty = true;
    }
void App::LanternUI(bool& ch) {
        HipLantern& l = game.lantern; ImGui::SeparatorText("The lantern at his hip"); Prop("Lantern");
        if (ImGui::BeginCombo("##hipl", l.model.empty() ? "(none)" : l.model.c_str())) {
            if (ImGui::Selectable("(none)", l.model.empty())) { l.model.clear(); ch = true; }
            for (const auto& kv : meshModels) if (!IsBuiltin(kv.first) && kv.second.clips.empty() && kv.second.sy < 2.5 && kv.second.raw.size() < 20000 && ImGui::Selectable(kv.first.c_str(), kv.first == l.model)) { l.model = kv.first; LanternGlows(l.model); heroSwing.hung = false; ch = true; }
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Import it first (Assets > Import). It hangs from its handle: the turning point (pivot) in its Blockbench file.\nIt swings as he moves, gives light, and in a dark zone it is what pushes the fog back.");
        if (l.model.empty()) return; if (!meshModels.count(l.model)) { ImGui::TextColored(ImVec4(1, 0.6f, 0.4f, 1), "That model is gone."); return; }
        auto done = [&] { ch = ch || ImGui::IsItemDeactivatedAfterEdit(); };
        Prop("Size"); ImGui::SliderFloat("##hipz", &l.size, 0.2f, 1.5f, "%.2f"); done(); Prop("Hangs at"); ImGui::DragFloat3("##hipa", l.at, 0.05f, -20, 40, "%.2f"); done(); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Pixels of his model: to his right, up from the floor, behind him.");
        Prop("Its light"); ImGui::SliderFloat("##hipg", &l.light, 0, 3, l.light < 0.01f ? "none" : "%.2f"); done(); float c[3] = { ((l.color >> 16) & 255) / 255.f, ((l.color >> 8) & 255) / 255.f, (l.color & 255) / 255.f }; Prop("Colour"); if (ImGui::ColorEdit3("##hipc", c, ImGuiColorEditFlags_NoInputs)) l.color = ((uint32_t)std::lround(c[0] * 255) << 16) | ((uint32_t)std::lround(c[1] * 255) << 8) | (uint32_t)std::lround(c[2] * 255); done();
        if (ImGui::Button("As it was")) { const std::string m = l.model; l = HipLantern{}; l.model = m; ch = true; }
    }
void App::MakeShrine(WorldObject& o) {   // a place to rest: any model, with a light in its middle
        o.kind = ObjKind::Checkpoint; o.folder = "Shrines"; if (o.model.empty() || o.model[0] == '@') return; LanternGlows(o.model);
        o.lit = true; o.light = LightSettings{}; o.light.color = 0xFFDFA0; o.light.range = 12; o.light.intensity = 2.6f; o.light.shadows = true; o.litAt = { 0, 0, 0 };
    }
