// app_itemmaker.cpp : part of App (app.h) - the Item maker: every item of the game (the project's items.txt) in one window. Player > Weapons
// moved in: a weapon or shield item carries its own model, where it sits in his hand and put away, its grip and blade, seen on him in
// the 3D viewer; an armor item its set's picture, seen on him too. The numbers (damage, scaling, armor, block, weight ...) are the ones
// play uses.
#include "app.h"
#include "uikit.h"

static const char* kItemFilters[] = { "Everything", "Weapons", "Shields and supports", "Armor", "Rings", "Things to use", "Ammo", "Materials", "Other" };
static bool itemInFilter(const ItemDef& d, int f) {
    switch (f) {
        case 1: return d.kind == ItemKind::Weapon;
        case 2: return d.kind == ItemKind::Support;
        case 3: return d.kind >= ItemKind::Helmet && d.kind <= ItemKind::Feet;
        case 4: return d.kind == ItemKind::Ring;
        case 5: return d.kind == ItemKind::Potion || d.kind == ItemKind::Food || d.kind == ItemKind::Tool || d.kind == ItemKind::Scroll;
        case 6: return d.kind == ItemKind::Ammo;
        case 7: return d.kind == ItemKind::Material;
        case 8: return d.kind == ItemKind::Key || d.kind == ItemKind::Misc;
        default: return true;
    }
}
static ItemKind filterKind(int f) { const ItemKind k[] = { ItemKind::Misc, ItemKind::Weapon, ItemKind::Support, ItemKind::Chest, ItemKind::Ring, ItemKind::Potion, ItemKind::Ammo, ItemKind::Material, ItemKind::Misc }; return k[std::clamp(f, 0, 8)]; }

// the 3D viewer: him wearing an armor set (this picture through the masks of every slot that an item with it covers)
void App::ViewerWearSet(const std::string& skin) {
        if (viewerSkinSRV) { titleOld.push_back(viewerSkinSRV); viewerSkinSRV.Reset(); } viewerSkinFor.clear(); viewerSkinModel.clear(); viewerLook = -1;
        if (skin.empty()) return;
        auto mi = meshModels.find(game.player.bodyModel); if (mi == meshModels.end()) { Toast("Pick his body model first (Player > Body and movement)"); return; }
        const MeshModel& m = mi->second; ArmorPicture body; body.w = m.tw; body.h = m.th; body.rgba = m.tex; if (!body.ok()) { Toast("His model has no texture to put the set on"); return; }
        std::array<ArmorPicture, ArmorParts> masks; int found = 0;
        for (int p = 0; p < ArmorParts; p++) { int w = 0, h = 0; if (readImage(ArmorDir() + "/" + armorMaskFile(p), w, h, masks[p].rgba)) { masks[p].w = w; masks[p].h = h; found++; } }
        if (found < ArmorParts) { Toast("The armor folder needs the masks (mask_helmet.png ... mask_feet.png): " + std::to_string(found) + " of 5 there"); }
        ArmorPicture set; { int w = 0, h = 0; if (!readImage(ArmorDir() + "/" + skin, w, h, set.rgba)) { Toast("Couldn't read armor/" + skin); return; } set.w = w; set.h = h; }
        std::array<const ArmorPicture*, ArmorParts> use{};
        for (const ItemDef& d : items.defs) if (d.skin == skin && d.kind >= ItemKind::Helmet && d.kind <= ItemKind::Feet) {   // (the slots this set's items cover)
            int p = d.kind == ItemKind::Helmet ? ArmorHelmet : d.kind == ItemKind::Chest ? ArmorChest : d.kind == ItemKind::Hands ? ArmorHands : d.kind == ItemKind::Legs ? ArmorLegs : ArmorFeet; use[p] = &set; }
        ArmorPicture out; if (composeArmor(body, masks, use, out) == 0) { Toast("Nothing of the set lands on him (are the masks right?)"); return; }
        D3D11_TEXTURE2D_DESC d{}; d.Width = (UINT)out.w; d.Height = (UINT)out.h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA sd{ out.rgba.data(), (UINT)out.w * 4, 0 };
        ComPtr<ID3D11Texture2D> t; if (SUCCEEDED(dev->CreateTexture2D(&d, &sd, &t))) dev->CreateShaderResourceView(t.Get(), nullptr, &viewerSkinSRV);
        viewerSkinFor = skin;
        viewerModel = game.player.bodyModel; viewerOpen = true; viewerFit = true; viewerWeaponOn = false; viewerPause = false;
        if (viewerClip < 0) { viewerClip = m.findClip("idle"); viewerTime = 0; viewerLoop = true; viewerPlayId++; }
    }

// a weapon or shield item: the model he holds for it (Player > Weapons' settings, now here)
void App::ItemHandsSection(ItemDef& d, bool& ch) {
        bool chGame = false; const PlayerRules& r = game.player; auto& ws = game.weapons;
        auto body = meshModels.find(r.bodyModel);
        if (r.bodyModel.empty() || body == meshModels.end()) Hint("Pick his body model first (Player > Body and movement): weapons hang on its bones.");
        int wi = -1; for (int i = 0; i < (int)ws.size(); i++) if (ws[i].name == d.weapon) wi = i;
        bool focus = d.kind == ItemKind::Support && d.icon == ItemIcon::Focus;
        auto prop = [&](const char* l) { Prop(l); };
        if (wi < 0) {
            ImGui::TextDisabled(focus ? "A focus can go without a model (he holds nothing for it)." : "No model yet: in play he holds nothing for it.");
            WeaponKind k = d.kind == ItemKind::Support ? WeaponKind::Shield : d.icon == ItemIcon::Bow ? WeaponKind::Bow : d.icon == ItemIcon::Staff ? WeaponKind::Staff : WeaponKind::Sword;
            if (ImGui::Button("Give it a model")) {
                std::string nm = d.name; for (int n = 2; std::any_of(ws.begin(), ws.end(), [&](const WeaponDef& w) { return w.name == nm; }); n++) nm = d.name + " " + std::to_string(n);
                WeaponDef w = defaultWeapon(k, nm, "");
                if (body != meshModels.end()) {   // (Lorey's grip points, when his model has them: the sword in the left hand's, the bow in the right's)
                    auto has = [&](const char* b) { for (const MeshPart& p : body->second.parts) if (p.name == b) return true; return false; };
                    if ((k == WeaponKind::Sword || k == WeaponKind::Staff || k == WeaponKind::Wand) && has("l_grip")) { w.hand.bone = "l_grip"; w.hand.pos = { 0, 0, 0 }; }
                    if (k == WeaponKind::Bow && has("r_grip")) { w.hand.bone = "r_grip"; w.hand.pos = { 0, 0, 0 }; }
                }
                ws.push_back(w); d.weapon = nm; wi = (int)ws.size() - 1; ch = chGame = true;
            }
            if (!ws.empty()) {
                ImGui::SameLine(); ImGui::SetNextItemWidth(-1);
                if (ImGui::BeginCombo("##iuse", "or use one there is ...")) {
                    for (const WeaponDef& w : ws) if ((d.kind == ItemKind::Support) == (w.kind == WeaponKind::Shield) && ImGui::Selectable((w.name + "  (" + weaponKindName(w.kind) + ")").c_str())) { d.weapon = w.name; ch = true; }
                    ImGui::EndCombo();
                }
            }
            if (wi < 0) { if (chGame) game.save(gamePath); return; }
        }
        WeaponDef& w = ws[wi]; weaponSel = wi;   // (the 3D viewer shows this one)
        {   // others sharing it
            std::string also; for (const ItemDef& o : items.defs) if (&o != &d && o.weapon == w.name) also += (also.empty() ? "" : ", ") + o.name;
            if (!also.empty()) Hint("Shared with %s: a change here changes it for them too.", also.c_str());
        }
        if (d.kind == ItemKind::Weapon) {
            prop("Type");
            if (ImGui::RadioButton("Sword (or any blade)", w.kind == WeaponKind::Sword)) { w.kind = WeaponKind::Sword; chGame = true; } ImGui::SameLine();
            if (ImGui::RadioButton("Bow", w.kind == WeaponKind::Bow)) { w.kind = WeaponKind::Bow; chGame = true; } ImGui::SameLine();
            if (ImGui::RadioButton("Staff", w.kind == WeaponKind::Staff)) { w.kind = WeaponKind::Staff; chGame = true; } ImGui::SameLine();
            if (ImGui::RadioButton("Wand", w.kind == WeaponKind::Wand)) { w.kind = WeaponKind::Wand; chGame = true; }
            if (w.kind == WeaponKind::Shield) { w.kind = WeaponKind::Sword; chGame = true; }
            if (w.kind == WeaponKind::Bow) Hint("A bow shoots the pack's Ammo items (arrows): hold Attack to draw and aim, let go to loose.");
            if (w.kind == WeaponKind::Staff) Hint("Held at l_grip (Lorey: 10 px from its tip, along the left hand's -z; the right hand 12 px further back). Attack casts the readied spell; its own attacks come later.");
            if (w.kind == WeaponKind::Wand) Hint("Held at l_grip along the left hand's -z. Attack casts the readied spell, from the left hand (the casts' _l copies).");
        } else if (w.kind != WeaponKind::Shield) { w.kind = WeaponKind::Shield; chGame = true; }
        prop("Model");
        if (ImGui::BeginCombo("##wm", w.model.empty() ? "(pick an imported model)" : w.model.c_str())) {
            for (auto& kv : meshModels) if (!IsBuiltin(kv.first) && kv.first != r.bodyModel && ImGui::Selectable(kv.first.c_str(), w.model == kv.first)) { w.model = kv.first; chGame = true; }
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Import it like any model: Assets > Import. Made in Blockbench at the hero's pixel size, it fits at size 1.");
        if (ImGui::SmallButton("Take the model off this item")) { d.weapon.clear(); ch = true; if (chGame) game.save(gamePath); return; }
        ImGui::SeparatorText("Where it sits");
        if (ImGui::RadioButton("In his hand", !weaponSheathEdit)) weaponSheathEdit = false;
        ImGui::SameLine(); if (ImGui::RadioButton("Put away", weaponSheathEdit)) weaponSheathEdit = true;
        WeaponMount& mt = weaponSheathEdit ? w.sheath : w.hand;
        prop("On the bone");
        if (ImGui::BeginCombo("##wb", mt.bone.empty() ? "(none)" : mt.bone.c_str())) {
            if (body != meshModels.end()) for (const MeshPart& pt : body->second.parts) if (ImGui::Selectable(pt.name.c_str(), mt.bone == pt.name)) { mt.bone = pt.name; chGame = true; }
            ImGui::EndCombo();
        }
        if (body != meshModels.end() && !mt.bone.empty() && std::none_of(body->second.parts.begin(), body->second.parts.end(), [&](const MeshPart& p) { return p.name == mt.bone; }))
            ImGui::TextColored(ImVec4(1, 0.6f, 0.4f, 1), "His body model has no bone \"%s\": pick one.", mt.bone.c_str());
        chGame |= DragV3("Moved (pixels)", mt.pos, 0.05f, "%.2f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("From the bone's turning point, along the body's own axes (x: his right, y: up, z: behind him). 16 pixels = 1 block of the model.");
        chGame |= DragV3("Turned (degrees)", mt.rot, 0.5f, "%.1f");
        prop("Size"); chGame |= ImGui::SliderFloat("##ws", &mt.scale, 0.1f, 4, "%.2f", ImGuiSliderFlags_Logarithmic);
        if (ImGui::Button("Same as the other one")) { WeaponMount& o = weaponSheathEdit ? w.hand : w.sheath; std::string b = mt.bone; mt = o; if (!weaponSheathEdit) mt.bone = b.empty() ? o.bone : b; chGame = true; }
        ImGui::SeparatorText("The model itself");
        chGame |= DragV3("Grip (its pixels)", w.grip, 0.05f, "%.2f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("The point his hand holds - the yellow dot in the 3D viewer. Both places put this point on their bone.");
        if (w.kind == WeaponKind::Sword) {
            chGame |= DragV3("Blade from", w.bladeBase, 0.05f, "%.2f");
            chGame |= DragV3("Blade to (tip)", w.bladeTip, 0.05f, "%.2f");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("The red line in the 3D viewer: what hits, and where the swing trail is drawn.");
        }
        if (auto wm = meshModels.find(w.model); wm != meshModels.end()) {
            const MeshModel& m = wm->second; Hint("%s is %.1f x %.1f x %.1f pixels (its own pixels run from 0 to those).", m.name.c_str(), m.sx * 16, m.sy * 16, m.sz * 16);
            if (ImGui::Button("Grip: middle of the bottom")) { w.grip = { m.sx * 8, 0, m.sz * 8 }; chGame = true; }
            if (w.kind == WeaponKind::Bow) { ImGui::SameLine(); if (ImGui::Button("Grip: its middle")) { w.grip = { m.sx * 8, m.sy * 8, m.sz * 8 }; chGame = true; } }
            if (w.kind == WeaponKind::Sword) { ImGui::SameLine(); if (ImGui::Button("Blade: along its length")) {
                double L[3] = { m.sx, m.sy, m.sz }; int a = L[1] >= L[0] && L[1] >= L[2] ? 1 : L[0] >= L[2] ? 0 : 2; V3 c{ m.sx * 8, m.sy * 8, m.sz * 8 };
                V3 lo = c, hi = c; (&lo.x)[a] = 0; (&hi.x)[a] = L[a] * 16;
                bool gripLow = (&w.grip.x)[a] < L[a] * 8; w.bladeBase = gripLow ? lo : hi; w.bladeTip = gripLow ? hi : lo;
                (&w.bladeBase.x)[a] = (&w.grip.x)[a] + (gripLow ? 1 : -1) * L[a] * 16 * 0.2; chGame = true;
            } }
        }
        ImGui::SeparatorText("See it on him");
        if (ImGui::Button("Show it in the 3D viewer") && body != meshModels.end()) {
            ViewerWearSet(""); viewerModel = r.bodyModel; viewerOpen = true; viewerFit = true; viewerWeaponOn = true; viewerPause = false;
            const MeshModel& bm = body->second; int c = bm.findClip(w.kind == WeaponKind::Bow ? (weaponSheathEdit ? "idle" : "bow_aim") : weaponSheathEdit ? "idle" : "ss_guard"); viewerClip = c; viewerTime = 0; viewerLoop = true; viewerPlayId++;
        }
        ImGui::SameLine();
        if (ImGui::Button("Watch him draw it") && body != meshModels.end()) {
            ViewerWearSet(""); viewerModel = r.bodyModel; viewerOpen = true; viewerWeaponOn = true; viewerDrawDemo = true; viewerDraw = WeaponDraw{}; viewerDraw.draw(); viewerDrawHold = 0;
            if (viewerClip < 0) { viewerClip = body->second.findClip("idle"); viewerTime = 0; viewerLoop = true; viewerPlayId++; }
            viewerPause = false;
        }
        Hint("In the 3D viewer pick any animation (a strike, a roll, the bow's aim), pause it and slide through it: it should sit right in every pose.");
        if (chGame) game.save(gamePath);
    }

void App::ItemsWindow() {
        if (!itemsWin) return;
        const ImGuiViewport* mv = ImGui::GetMainViewport();
        ImGui::SetNextWindowSize(ImVec2(mv->WorkSize.x * 0.6f, mv->WorkSize.y * 0.78f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImVec2(mv->WorkPos.x + mv->WorkSize.x * 0.5f, mv->WorkPos.y + mv->WorkSize.y * 0.5f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
        if (!ImGui::Begin("Item maker", &itemsWin)) { ImGui::End(); return; }
        bool ch = false; float ui = settings.uiScale;
        // ---- the list: a kind to show, a search, new / copy / delete
        ImGui::BeginChild("##itemlist", ImVec2(260 * ui, 0), ImGuiChildFlags_Borders);
        ImGui::SetNextItemWidth(-1); ImGui::Combo("##ifilter", &itemsFilter, kItemFilters, 9);
        ImGui::SetNextItemWidth(-1); ImGui::InputTextWithHint("##isearch", "search", &itemsSearch);
        if (ImGui::Button("New")) { ItemDef d; d.kind = filterKind(itemsFilter); d.name = itemsFilter == 0 ? "New item" : std::string("New ") + Lower(itemKindName(d.kind)); d.id = items.uniqueId(d.name);
            if (d.kind == ItemKind::Weapon) { d.icon = ItemIcon::Sword; d.w = 1; d.h = 3; } else if (d.kind == ItemKind::Support) { d.icon = ItemIcon::Shield; d.w = 2; d.h = 2; } else if (d.kind == ItemKind::Chest) { d.icon = ItemIcon::Coat; d.w = 2; d.h = 3; }
            else if (d.kind == ItemKind::Ring) d.icon = ItemIcon::Ring; else if (d.kind == ItemKind::Potion) { d.icon = ItemIcon::Potion; d.stack = 10; } else if (d.kind == ItemKind::Ammo) { d.icon = ItemIcon::Arrows; d.stack = 99; d.h = 3; } else if (d.kind == ItemKind::Material) { d.icon = ItemIcon::Ore; d.stack = 20; }
            items.defs.push_back(d); itemsSel = (int)items.defs.size() - 1; ch = true; }
        ImGui::SameLine(); ImGui::BeginDisabled(itemsSel < 0 || itemsSel >= (int)items.defs.size());
        if (ImGui::Button("Copy")) { ItemDef d = items.defs[itemsSel]; d.name += " (copy)"; d.id = items.uniqueId(d.name); items.defs.push_back(d); itemsSel = (int)items.defs.size() - 1; ch = true; }
        ImGui::SameLine(); if (ImGui::Button("Delete")) { items.defs.erase(items.defs.begin() + itemsSel); itemsSel = std::min(itemsSel, (int)items.defs.size() - 1); ch = true; }
        ImGui::EndDisabled();
        ImGui::Separator();
        std::string q = Lower(itemsSearch);
        for (int i = 0; i < (int)items.defs.size(); i++) {
            const ItemDef& d = items.defs[i]; if (!itemInFilter(d, itemsFilter)) continue; if (!q.empty() && Lower(d.name).find(q) == std::string::npos && d.id.find(q) == std::string::npos) continue;
            ImVec2 p = ImGui::GetCursorScreenPos(); float h = ImGui::GetTextLineHeight() * 1.6f;
            ImGui::PushID(i); if (ImGui::Selectable("##it", i == itemsSel, 0, ImVec2(0, h))) itemsSel = i; ImGui::PopID();
            ImDrawList* dl = ImGui::GetWindowDrawList(); MenuItemIcon(dl, d, ImVec2(p.x + 2, p.y + 2), ImVec2(p.x + h - 2, p.y + h - 2));
            dl->AddText(ImVec2(p.x + h + 6, p.y + (h - ImGui::GetTextLineHeight()) * 0.5f), ImGui::GetColorU32(ImGuiCol_Text), d.name.c_str());
            dl->AddText(ImVec2(p.x + 175 * ui, p.y + (h - ImGui::GetTextLineHeight()) * 0.5f), ImGui::GetColorU32(ImGuiCol_TextDisabled), itemKindName(d.kind));
        }
        ImGui::EndChild(); ImGui::SameLine();
        // ---- the chosen item
        ImGui::BeginChild("##itemedit", ImVec2(0, 0));
        auto prop = [&](const char* l) { ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(l); ImGui::SameLine(150 * ui); ImGui::SetNextItemWidth(-1); };
        if (itemsSel >= 0 && itemsSel < (int)items.defs.size()) {
            ItemDef& d = items.defs[itemsSel];
            {   // how it looks in the pack: its spaces, its icon
                ImDrawList* dl = ImGui::GetWindowDrawList(); ImVec2 p = ImGui::GetCursorScreenPos(); float c = 34 * ui;
                dl->AddRectFilled(p, ImVec2(p.x + d.w * c, p.y + d.h * c), IM_COL32(38, 38, 38, 255));
                for (int x = 0; x <= d.w; x++) dl->AddLine(ImVec2(p.x + x * c, p.y), ImVec2(p.x + x * c, p.y + d.h * c), IM_COL32(172, 172, 172, 70));
                for (int y = 0; y <= d.h; y++) dl->AddLine(ImVec2(p.x, p.y + y * c), ImVec2(p.x + d.w * c, p.y + y * c), IM_COL32(172, 172, 172, 70));
                MenuItemIcon(dl, d, ImVec2(p.x + 5, p.y + 5), ImVec2(p.x + d.w * c - 5, p.y + d.h * c - 5));
                ImGui::Dummy(ImVec2(6 * c, std::max(d.h, 1) * c + 6));
            }
            prop("Name"); if (ImGui::InputText("##iname", &d.name)) ch = true;
            prop("Id"); ImGui::TextDisabled("%s", d.id.c_str()); ImGui::SameLine(); if (ImGui::SmallButton("From the name")) { std::string old = d.id; d.id.clear(); d.id = items.uniqueId(d.name); for (auto& s0 : items.start) if (s0.first == old) s0.first = d.id; ch = true; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Pickups and events find items by their id. Changing it: pickups that gave the old id give nothing.");
            int k = (int)d.kind; prop("Kind"); if (ImGui::BeginCombo("##ikind", itemKindLabel(d.kind))) { for (int i = 0; i < (int)ItemKind::Count; i++) if (ImGui::Selectable(itemKindLabel((ItemKind)i), i == k)) { d.kind = (ItemKind)i; ch = true; } ImGui::EndCombo(); }
            prop("Line under its name"); if (ImGui::InputTextWithHint("##iline", itemKindLabel(d.kind), &d.line)) ch = true;
            if (d.kind == ItemKind::Weapon) { ImGui::SetCursorPosX(150 * ui); ImGui::TextDisabled("(\"Two-handed\" in it: its hits train Two-handed and use its skills)"); }
            if (ImGui::CollapsingHeader("Looks and size", ImGuiTreeNodeFlags_DefaultOpen)) {
                int sz[2] = { d.w, d.h }; prop("Spaces (across, down)"); if (ImGui::SliderInt2("##isize", sz, 1, 6)) { d.w = sz[0]; d.h = sz[1]; ch = true; }
                prop("Stack"); if (ImGui::SliderInt("##istack", &d.stack, 1, 99, d.stack == 1 ? "1 (doesn't stack)" : "%d")) ch = true;
                int ic = (int)d.icon; prop("Icon"); if (ImGui::BeginCombo("##iicon", itemIconName(d.icon))) { for (int i = 0; i < (int)ItemIcon::Count; i++) if (ImGui::Selectable(itemIconName((ItemIcon)i), i == ic)) { d.icon = (ItemIcon)i; ch = true; } ImGui::EndCombo(); }
                float tc[3] = { ((d.tint >> 16) & 255) / 255.f, ((d.tint >> 8) & 255) / 255.f, (d.tint & 255) / 255.f };
                prop("Its colour"); if (ImGui::ColorEdit3("##itint", tc)) { d.tint = ((uint32_t)(tc[0] * 255 + 0.5f) << 16) | ((uint32_t)(tc[1] * 255 + 0.5f) << 8) | (uint32_t)(tc[2] * 255 + 0.5f); ch = true; }
                prop("Or a picture"); if (ImGui::InputTextWithHint("##ipic", "a file in the pictures folder (instead of the icon)", &d.picture)) ch = true;
            }
            if ((d.kind == ItemKind::Weapon || d.kind == ItemKind::Support) && ImGui::CollapsingHeader("In his hands (its model)", ImGuiTreeNodeFlags_DefaultOpen)) { ImGui::PushID("hands"); ItemHandsSection(d, ch); ImGui::PopID(); }
            if (d.kind >= ItemKind::Helmet && d.kind <= ItemKind::Feet && ImGui::CollapsingHeader("On his body (armor is texture)", ImGuiTreeNodeFlags_DefaultOpen)) {
                prop("Its set's picture");
                std::vector<std::string> files; { std::error_code ec; for (auto& e : std::filesystem::directory_iterator(ArmorDir(), ec)) { std::string n = e.path().filename().string(); if (e.is_regular_file() && Lower(n).size() > 4 && Lower(n).substr(Lower(n).size() - 4) == ".png" && Lower(n).rfind("mask_", 0) != 0) files.push_back(n); } }
                std::sort(files.begin(), files.end());
                if (ImGui::BeginCombo("##iskin", d.skin.empty() ? "(none: he wears no picture for it)" : d.skin.c_str())) {
                    if (ImGui::Selectable("(none)", d.skin.empty())) { d.skin.clear(); ch = true; }
                    for (const std::string& f : files) if (ImGui::Selectable(f.c_str(), f == d.skin)) { d.skin = f; ch = true; }
                    ImGui::EndCombo();
                }
                ImGui::SetCursorPosX(150 * ui);
                if (ImGui::SmallButton("Start one from his own texture")) {   // (his bare texture, to paint the set over in a paint program)
                    auto mi = meshModels.find(game.player.bodyModel);
                    if (mi == meshModels.end() || mi->second.tex.size() != (size_t)mi->second.tw * mi->second.th * 4) Toast("Pick his body model first (Player > Body and movement)");
                    else {
                        std::error_code ec; std::filesystem::create_directories(ArmorDir(), ec);
                        std::string base = d.id + "_set"; std::string f = base + ".png"; for (int n = 2; std::filesystem::exists(ArmorDir() + "/" + f, ec); n++) f = base + "_" + std::to_string(n) + ".png";
                        int sw = mi->second.tw, sh = mi->second.th; std::vector<uint8_t> px = mi->second.tex;
                        if (sw > 64 && sh > 64 && sw % 64 == 0 && sh % 64 == 0) {   // (sets stay 64 x 64 on a bigger body - Lorey's 128 bodies: his texture scaled down to the set's layout)
                            const int fx = sw / 64, fy = sh / 64; std::vector<uint8_t> shrunk((size_t)64 * 64 * 4);
                            for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) std::memcpy(&shrunk[((size_t)y * 64 + x) * 4], &px[((size_t)y * fy * sw + (size_t)x * fx) * 4], 4);
                            px.swap(shrunk); sw = sh = 64;
                        }
                        if (writePng(ArmorDir() + "/" + f, sw, sh, px)) { d.skin = f; ch = true; Toast("Made armor/" + f + ": paint the set over his body in it"); } else Toast("Couldn't write the picture");
                    }
                }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Saves his bare texture into the armor folder as a new picture to paint the set over\n(64 x 64: a bigger body texture is scaled down to the sets' size).\nOnly this slot's part of it is used (the slot's mask): one picture can hold a whole set.");
                if (!d.skin.empty()) {
                    ImGui::SameLine(); if (ImGui::SmallButton(viewerSkinFor == d.skin && viewerOpen ? "Showing him in it" : "See him wearing the set")) ViewerWearSet(d.skin);
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("In the 3D viewer: his texture with this picture on every slot an item of the set covers.\nPress again after painting to see the new version.");
                    if (viewerSkinSRV) { ImGui::SameLine(); if (ImGui::SmallButton("Take it off")) ViewerWearSet(""); }
                    std::string set; for (const ItemDef& o : items.defs) if (o.skin == d.skin) set += (set.empty() ? "" : ", ") + o.name;
                    ImGui::SetCursorPosX(150 * ui); ImGui::TextDisabled("The set: %s", set.c_str());
                }
                int found = 0; for (int p2 = 0; p2 < ArmorParts; p2++) { std::error_code ec; found += std::filesystem::exists(ArmorDir() + "/" + armorMaskFile(p2), ec); }
                if (found < ArmorParts) ImGui::TextColored(ImVec4(1, 0.7f, 0.4f, 1), "The armor folder needs the masks (mask_helmet.png ... mask_feet.png): %d of 5 there.", found);
                else ImGui::TextDisabled("Worn in play, his texture takes the %s mask's part of this picture.", Lower(itemKindLabel(d.kind)).c_str());
            }
            if (ImGui::CollapsingHeader("Numbers", ImGuiTreeNodeFlags_DefaultOpen)) {
                auto num = [&](const char* l, float& v, float hi, const char* fmt = "%.0f", const char* tip = nullptr) { prop(l); ImGui::PushID(l); if (ImGui::SliderFloat("##n", &v, 0, hi, fmt)) ch = true; if (tip && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tip); ImGui::PopID(); };
                if (d.kind == ItemKind::Weapon) {
                    num("Damage", d.st.damage, 200, "%.0f", "A light hit's damage (the third light hit: x1.25, a heavy one: x1.7; a bow: at full draw).");
                    num("Stagger", d.st.stagger, 100, "%.0f", "How much a light hit fills the stun bar (20: as much as a plain light hit).");
                    num(d.icon == ItemIcon::Bow ? "Stamina per draw" : "Stamina per swing", d.st.swingStamina, 60, "%.0f", "A heavy swing takes 1.8 times this. 0: the Player window's attack costs.");
                    ImGui::SeparatorText("Scaling (E low .. S high)");
                    for (int a : { mc::STR, mc::DEX, mc::INT, mc::WIS, mc::CHA, mc::CON }) {
                        ImGui::PushID(200 + a); char lab[48]; std::snprintf(lab, sizeof lab, "%s  %s", attrName(a), scaleGrade(d.st.scale[a]));
                        prop(lab); if (ImGui::SliderFloat("##sc", &d.st.scale[a], 0, 1.5f, d.st.scale[a] > 0 ? "%.2f" : "none")) ch = true;
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Each point of %s over 10 adds this much of the damage, divided by 40\n(1.0: +100%% at %s 50). Below its needs the weapon hits at 60%%.", attrName(a), attrName(a));
                        ImGui::PopID();
                    }
                    Bag test; test.attrs = { 10, 10, 10, 10, 10, 10 }; float d10 = test.weaponDamage(items, d); test.attrs = { 30, 30, 30, 30, 30, 30 }; float d30 = test.weaponDamage(items, d);
                    ImGui::SetCursorPosX(150 * ui); ImGui::TextDisabled("Hits for %.0f with every attribute at 10, %.0f at 30.", d10, d30);
                }
                if (d.kind == ItemKind::Ammo) num("Damage added", d.st.damage, 60, "%.0f", "Added to the bow's damage for each arrow.");
                if (itemKindWorn(d.kind) && d.kind != ItemKind::Weapon) num("Armor", d.st.armor, 100, "%.0f", "All he wears adds up; a hit lets 100 / (100 + armor) through (50: two thirds, 100: half).");
                if (d.kind == ItemKind::Support) num("Block", d.st.block, 100, "%.0f %%", "Behind the raised shield, a hit from in front loses this much; the part kept off costs stamina.");
                num("Weight", d.st.weight, 30, "%.2f", "Everything he carries (pack and worn) adds up against his carry limit (60, +3 a point of Constitution over 10).");
                if (itemKindWorn(d.kind)) { num("Health +", d.st.health, 200); num("Stamina +", d.st.stamina, 200); num("Mana +", d.st.mana, 200); }
                else { num("Restores health", d.st.health, 400); num("Restores stamina", d.st.stamina, 200); num("Restores mana", d.st.mana, 200); }
                prop("Value (gold)"); if (ImGui::InputInt("##ival", &d.value)) { d.value = std::max(0, d.value); ch = true; }
            }
            if (itemKindWorn(d.kind) && ImGui::CollapsingHeader("Attributes it gives and needs")) {
                for (int a = 0; a < AttrCount; a++) { ImGui::PushID(a); prop((std::string(attrName(a)) + " +").c_str()); if (ImGui::SliderInt("##ab", &d.st.attrs[a], 0, 20)) ch = true; ImGui::PopID(); }
                for (int a = 0; a < AttrCount; a++) { ImGui::PushID(100 + a); prop((std::string("Needs ") + attrName(a)).c_str()); if (ImGui::SliderInt("##an", &d.needs[a], 0, 60, d.needs[a] ? "%d" : "nothing")) ch = true; ImGui::PopID(); }
            }
            if (ImGui::CollapsingHeader("Its story", ImGuiTreeNodeFlags_DefaultOpen)) { prop("Flavour text"); if (ImGui::InputTextMultiline("##iflav", &d.flavour, ImVec2(-1, ImGui::GetTextLineHeight() * 3))) ch = true; }
        } else ImGui::TextDisabled("Pick an item on the left, or make a new one.");
        if (ImGui::CollapsingHeader("Every new game starts with")) {
            for (int i = 0; i < (int)items.start.size(); i++) {
                auto& st = items.start[i]; const ItemDef* d = items.find(st.first); ImGui::PushID(1000 + i);
                ImGui::SetNextItemWidth(220 * ui); if (ImGui::BeginCombo("##sid", d ? d->name.c_str() : st.first.c_str())) { for (const ItemDef& o : items.defs) if (ImGui::Selectable(o.name.c_str(), &o == d)) { st.first = o.id; ch = true; } ImGui::EndCombo(); }
                ImGui::SameLine(); ImGui::SetNextItemWidth(90 * ui); if (ImGui::InputInt("##sn", &st.second)) { st.second = std::clamp(st.second, 1, 999); ch = true; }
                ImGui::SameLine(); if (ImGui::SmallButton("x")) { items.start.erase(items.start.begin() + i); ch = true; ImGui::PopID(); break; }
                ImGui::PopID();
            }
            if (ImGui::Button("Add a starting item") && !items.defs.empty()) { items.start.push_back({ items.defs[std::clamp(itemsSel, 0, (int)items.defs.size() - 1)].id, 1 }); ch = true; }
            ImGui::TextDisabled("Weapons and armor in the list are worn at the start; the rest goes into the pack. The talents add their own on top.");
        }
        if (ImGui::CollapsingHeader("All weapons")) {
            prop("Puts them away after"); if (ImGui::SliderFloat("##sheathe", &game.sheatheAfter, 0, 30, game.sheatheAfter <= 0 ? "never" : "%.0f s")) game.save(gamePath);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("In play, Attack or the target button draws his weapons: his hand reaches back for the grip and pulls it out.\nWith nothing to fight for this long, he puts them away the same way.");
            std::string loose; for (const WeaponDef& w : game.weapons) if (std::none_of(items.defs.begin(), items.defs.end(), [&](const ItemDef& o) { return o.weapon == w.name; })) loose += (loose.empty() ? "" : ", ") + w.name;
            if (!loose.empty()) Hint("Models no item uses yet: %s. Pick one with \"or use one there is\" on a weapon or shield item.", loose.c_str());
        }
        ImGui::EndChild();
        if (ch) SaveItems();
        ImGui::End();
    }
