#include <win/UI/DebugOverlay.hpp>
#include <iomanip>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdint>

namespace win {

DebugOverlay::DebugOverlay() {
    m_fpsHistory.resize(FPS_HISTORY_SIZE, 0.f);
}

void DebugOverlay::toggle() { m_visible = !m_visible; }
void DebugOverlay::setVisible(bool visible) { m_visible = visible; }
bool DebugOverlay::isVisible() const { return m_visible; }

void DebugOverlay::clear() {
    m_entries.clear();
    m_categories.clear();
    m_treeStack.clear();
}

void DebugOverlay::setFontScale(float scale) {
    m_fontScale = scale;
    if (ImGui::GetCurrentContext()) {
        ImGui::GetIO().FontGlobalScale = scale;
        m_fontScaleDirty = false;
    } else {
        m_fontScaleDirty = true;   // appliquee au premier render()
    }
}

// Ajoute une entree : dans l'arbre en cours (beginTree) ou a la racine
void DebugOverlay::pushEntry(const DebugEntry& e) {
    std::vector<DebugEntry>& target = m_treeStack.empty() ? m_entries : m_treeStack.back().children;
    if (target.size() > 400) return;
    target.push_back(e);
}

// Ferme les arbres oublies (beginTree sans endTree)
void DebugOverlay::closeOpenTrees() {
    while (!m_treeStack.empty()) endTree();
}

void DebugOverlay::renderList(std::vector<DebugEntry>& list) {
    for (auto& e : list) renderEntry(e);
}

void DebugOverlay::setWindowSize(float width, float height) {
    m_windowSize = {width, height};
}

bool DebugOverlay::matchesFilter(const std::string& text) const {
    if (m_searchFilter.empty()) return true;
    auto lower = [](std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char ch) { return (char)std::tolower(ch); });
        return s;
    };
    return lower(text).find(lower(m_searchFilter)) != std::string::npos;
}

void DebugOverlay::setSearchFilter(const std::string& filter) {
    m_searchFilter = filter;
}

void DebugOverlay::clearSearch() {
    m_searchFilter.clear();
}

void DebugOverlay::enableCategories(bool enable) {
    m_useCategories = enable;
}

void DebugOverlay::setCategory(const std::string& category) {
    m_currentCategory = category;
}

void DebugOverlay::setCpuUsage(float usage) {
    m_cpuUsage = usage;
}

void DebugOverlay::setMemoryUsage(float usage) {
    m_memoryUsage = usage;
}

void DebugOverlay::update(float dt) {
    m_dt = dt;
    m_frameTime = dt * 1000.f;
    if (dt > 0.f) {
        m_fps = 1.f / dt;
    } else {
        m_fps = 0.f;
    }
    m_fpsHistory.push_back(m_fps);
    while ((int)m_fpsHistory.size() > FPS_HISTORY_SIZE) {
        m_fpsHistory.pop_front();
    }
}

void DebugOverlay::renderEntry(DebugEntry& e) {
    // Les conteneurs et les tooltips ne sont pas filtres eux-memes (leur contenu l'est)
    bool container = e.type == DebugEntryType::Tree || e.type == DebugEntryType::CollapsingHeader
                  || e.type == DebugEntryType::Tooltip;
    if (!container && !matchesFilter(e.label) && !matchesFilter(e.valueStr)) return;

    switch (e.type) {
        case DebugEntryType::Text:
            ImGui::Text("%s : %s", e.label.c_str(), e.valueStr.c_str());
            break;
        case DebugEntryType::TextWrapped:
            ImGui::TextWrapped("%s", e.label.c_str());
            break;
        case DebugEntryType::TextColored:
            ImGui::TextColored(e.textColor, "%s", e.label.c_str());
            break;
        case DebugEntryType::Float:
            ImGui::Text("%s : %.2f", e.label.c_str(), e.valueFloat);
            break;
        case DebugEntryType::Int:
            ImGui::Text("%s : %d", e.label.c_str(), e.valueInt);
            break;
        case DebugEntryType::Bool:
            ImGui::Text("%s : %s", e.label.c_str(), e.valueBool ? "true" : "false");
            break;
        case DebugEntryType::Vec2:
            ImGui::Text("%s : %.2f, %.2f", e.label.c_str(), e.valueFloat, e.min);
            break;
        case DebugEntryType::Separator:
            ImGui::Separator();
            break;
        case DebugEntryType::Header:
            ImGui::SeparatorText(e.label.c_str());
            break;
        case DebugEntryType::Spacing:
            ImGui::Spacing();
            break;
        case DebugEntryType::ProgressBar: {
            float fraction = (e.max > 0.f) ? (e.valueFloat / e.max) : 0.f;
            fraction = std::min(1.f, std::max(0.f, fraction));
            char buf[32];
            snprintf(buf, sizeof(buf), "%.0f/%.0f", e.valueFloat, e.max);
            ImGui::ProgressBar(fraction, ImVec2(-1, 0), buf);
            ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
            ImGui::Text("%s", e.label.c_str());
            break;
        }
        case DebugEntryType::FpsGraph: {
            std::vector<float> history(m_fpsHistory.begin(), m_fpsHistory.end());
            ImGui::PlotLines("FPS", history.data(), (int)history.size(), 0, nullptr, 0.f, 120.f, ImVec2(0, 60));
            break;
        }
        case DebugEntryType::PlotLines:
            ImGui::PlotLines(e.label.c_str(), e.plotData.data(), (int)e.plotData.size(), 0, nullptr, e.min, e.max, ImVec2((float)e.plotSize, e.valueFloat > 0.f ? e.valueFloat : 60.f));
            break;
        case DebugEntryType::PlotHistogram:
            if (e.pFloat)
                ImGui::PlotHistogram(e.label.c_str(), e.pFloat, (int)e.valueFloat, 0, nullptr, e.min, e.max, ImVec2(0, 60));
            break;
        case DebugEntryType::Image:
            if (e.texture) {
                ImGui::Text("%s", e.label.c_str());
                ImGui::Image(*e.texture, sf::Vector2f(e.valueFloat, e.min));
            }
            break;
        case DebugEntryType::SliderFloat:
            if (e.pFloat) ImGui::SliderFloat(e.label.c_str(), e.pFloat, e.min, e.max);
            break;
        case DebugEntryType::SliderInt:
            if (e.pInt) ImGui::SliderInt(e.label.c_str(), e.pInt, (int)e.min, (int)e.max);
            break;
        case DebugEntryType::DragFloat:
            if (e.pFloat) ImGui::DragFloat(e.label.c_str(), e.pFloat, e.dragSpeed);
            break;
        case DebugEntryType::DragInt:
            if (e.pInt) ImGui::DragInt(e.label.c_str(), e.pInt, e.dragSpeed);
            break;
        case DebugEntryType::InputFloat:
            if (e.pFloat) ImGui::InputFloat(e.label.c_str(), e.pFloat);
            break;
        case DebugEntryType::InputInt:
            if (e.pInt) ImGui::InputInt(e.label.c_str(), e.pInt);
            break;
        case DebugEntryType::InputText:
            if (e.pStr) {
                // Texte de longueur quelconque (avant : tronque a 255 caracteres) : le std::string est
                // redimensionne par ImGui via le callback CallbackResize (meme principe que imgui_stdlib).
                auto resizeCb = [](ImGuiInputTextCallbackData* data) -> int {
                    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
                        std::string* s = static_cast<std::string*>(data->UserData);
                        s->resize((size_t)data->BufTextLen);
                        data->Buf = const_cast<char*>(s->c_str());
                    }
                    return 0;
                };
                std::string& str = *e.pStr;
                if (ImGui::InputText(e.label.c_str(), const_cast<char*>(str.c_str()), str.capacity() + 1,
                                     ImGuiInputTextFlags_CallbackResize, resizeCb, &str)) {
                    if (e.onTextChange) e.onTextChange(str);
                }
            }
            break;
        case DebugEntryType::Checkbox:
            if (e.pBool) ImGui::Checkbox(e.label.c_str(), e.pBool);
            break;
        case DebugEntryType::ColorEdit:
            if (ImGui::ColorEdit3(e.label.c_str(), e.rgb)) {
                if (e.onColorChange) e.onColorChange(e.rgb[0], e.rgb[1], e.rgb[2]);
            }
            break;
        case DebugEntryType::ColorPicker:
            if (ImGui::ColorPicker3(e.label.c_str(), e.rgb)) {
                if (e.onColorChange) e.onColorChange(e.rgb[0], e.rgb[1], e.rgb[2]);
            }
            break;
        case DebugEntryType::ComboBox:
            if (!e.comboItems.empty()) {
                // Correction de la signature du lambda pour ImGui 1.9x
                auto getter = [](void* data, int idx) -> const char* {
                    auto* items = static_cast<std::vector<std::string>*>(data);
                    if (idx < 0 || idx >= static_cast<int>(items->size())) return nullptr;
                    return (*items)[idx].c_str();
                };

                if (ImGui::Combo(e.label.c_str(), &e.comboSelected, getter, &e.comboItems, static_cast<int>(e.comboItems.size()))) {
                    if (e.onComboChange) e.onComboChange(e.comboSelected);
                }
            }
            break;
        case DebugEntryType::Button:
            if (ImGui::Button(e.label.c_str())) {
                if (e.onClick) e.onClick();
            }
            break;
        case DebugEntryType::CollapsingHeader:
            if (ImGui::CollapsingHeader(e.label.c_str())) {
                if (e.onClick) {
                    // Le contenu ajoute des entrees : on les capte puis on les affiche ici
                    std::vector<DebugEntry> saved;
                    saved.swap(m_entries);
                    e.onClick();
                    std::vector<DebugEntry> sub;
                    sub.swap(m_entries);
                    m_entries.swap(saved);
                    renderList(sub);
                }
            }
            break;
        case DebugEntryType::Tree: {
            bool open = ImGui::TreeNode(e.label.c_str());
            m_treeOpen[e.label] = open;
            if (open) {
                renderList(e.treeChildren);
                ImGui::TreePop();
            }
            break;
        }
        case DebugEntryType::Tooltip:
            if (ImGui::IsItemHovered()) {
                ImGui::BeginTooltip();
                ImGui::Text("%s", e.valueStr.c_str());
                ImGui::EndTooltip();
            }
            break;
    }
}

void DebugOverlay::render() {
    closeOpenTrees();

    // Si l'overlay n'est pas visible, on vide et on sort
    if (!m_visible) {
        m_entries.clear();
        m_categories.clear();
        return;
    }

    if (m_fontScaleDirty && ImGui::GetCurrentContext()) {
        ImGui::GetIO().FontGlobalScale = m_fontScale;
        m_fontScaleDirty = false;
    }

    // Securite anti-explosion
    if (m_entries.size() > 500) {
        std::cerr << "[DebugOverlay] Too many entries (" << m_entries.size() << "), clearing!" << std::endl;
        m_entries.clear();
        m_categories.clear();
        return;
    }

    // On travaille sur des copies locales : le contenu des en-tetes peut ajouter des entrees pendant le rendu
    std::vector<DebugEntry> entries;
    entries.swap(m_entries);
    std::unordered_map<std::string, std::vector<DebugEntry>> categories;
    categories.swap(m_categories);

    ImGui::SetNextWindowSize(m_windowSize, ImGuiCond_FirstUseEver);
    ImGui::Begin("Debug Overlay", &m_visible);

    if (m_showDefaultMetrics) {
        ImGui::Text("FPS : %.1f (%.2f ms)", m_fps, m_frameTime);
        ImGui::Text("DT  : %.4f", m_dt);
        if (m_cpuUsage > 0.f) ImGui::Text("CPU : %.1f%%", m_cpuUsage);
        if (m_memoryUsage > 0.f) ImGui::Text("RAM : %.1f MB", m_memoryUsage);
        ImGui::Separator();
    }

    if (m_useCategories) {
        if (m_showSearch) {
            char buf[128];
            snprintf(buf, sizeof(buf), "%s", m_searchFilter.c_str());
            if (ImGui::InputText("Recherche", buf, sizeof(buf))) m_searchFilter = buf;
        }
        std::vector<std::string> names;
        for (auto& kv : categories) names.push_back(kv.first);
        std::sort(names.begin(), names.end());
        if (ImGui::BeginTabBar("##dbgcats")) {
            if (ImGui::BeginTabItem("All")) {
                m_currentCategory = "All";
                renderList(entries);
                for (auto& n : names) {
                    ImGui::SeparatorText(n.c_str());
                    renderList(categories[n]);
                }
                ImGui::EndTabItem();
            }
            for (auto& n : names) {
                if (ImGui::BeginTabItem(n.c_str())) {
                    m_currentCategory = n;
                    renderList(categories[n]);
                    ImGui::EndTabItem();
                }
            }
            ImGui::EndTabBar();
        }
    } else {
        renderList(entries);
        for (auto& kv : categories) renderList(kv.second);   // sans onglets : tout a la suite
    }

    ImGui::End();

    // Les entrees ajoutees pendant ce rendu (contenu d'un en-tete) appartiennent a l'image courante : on les jette
    m_entries.clear();
}

void DebugOverlay::addToCategory(const std::string& category, const DebugEntry& entry) {
    auto& v = m_categories[category];
    if (v.size() > 400) return;
    v.push_back(entry);
}

// =========================================================
// AFFICHAGE SIMPLE
// =========================================================

void DebugOverlay::addText(const std::string& label, const std::string& value) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::Text; e.label = label; e.valueStr = value;
    pushEntry(e);
}

void DebugOverlay::addTextColored(const std::string& text, float r, float g, float b, float a) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::TextColored; e.label = text;
    e.textColor = {r, g, b, a};
    pushEntry(e);
}

void DebugOverlay::addFloat(const std::string& label, float value) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::Float; e.label = label; e.valueFloat = value;
    pushEntry(e);
}

void DebugOverlay::addInt(const std::string& label, int value) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::Int; e.label = label; e.valueInt = value;
    pushEntry(e);
}

void DebugOverlay::addBool(const std::string& label, bool value) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::Bool; e.label = label; e.valueBool = value;
    pushEntry(e);
}

void DebugOverlay::addVec2(const std::string& label, float x, float y) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::Vec2; e.label = label; e.valueFloat = x; e.min = y;
    pushEntry(e);
}

void DebugOverlay::addSeparator() {
    if (m_entries.size() > 400) return;
    pushEntry({DebugEntryType::Separator});
}

void DebugOverlay::addHeader(const std::string& label) {
    if (m_entries.size() > 400) return;
    pushEntry({DebugEntryType::Header, label});
}

void DebugOverlay::addSpacing() {
    if (m_entries.size() > 400) return;
    pushEntry({DebugEntryType::Spacing});
}

void DebugOverlay::addProgressBar(const std::string& label, float value, float max) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::ProgressBar; e.label = label;
    e.valueFloat = value; e.max = max;
    pushEntry(e);
}

void DebugOverlay::addFpsGraph() {
    if (m_entries.size() > 400) return;
    pushEntry({DebugEntryType::FpsGraph});
}

void DebugOverlay::addPlotHistogram(const std::string& label, std::vector<float>& values, float min, float max) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::PlotHistogram; e.label = label;
    e.pFloat = values.data(); e.valueFloat = (float)values.size();
    e.min = min; e.max = max;
    pushEntry(e);
}

void DebugOverlay::addImage(const std::string& label, sf::Texture& texture, float width, float height) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::Image; e.label = label;
    e.texture = &texture; e.valueFloat = width; e.min = height;
    pushEntry(e);
}

// =========================================================
// AFFICHAGE AVANCÉ
// =========================================================

void DebugOverlay::addMetrics() {}

void DebugOverlay::addPerformanceGraph() {
    if (m_entries.size() > 400) return;
    std::vector<float> history(m_fpsHistory.begin(), m_fpsHistory.end());
    addPlotLines("FPS History", history, 0.f, 120.f, 300, 80);
}

void DebugOverlay::addTextWrapped(const std::string& text) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::TextWrapped; e.label = text;
    pushEntry(e);
}

void DebugOverlay::addPlotLines(const std::string& label, const std::vector<float>& values, float min, float max, int width, int height) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::PlotLines; e.label = label;
    e.plotData = values; e.min = min; e.max = max; e.plotSize = width; e.valueFloat = (float)height;
    pushEntry(e);
}

void DebugOverlay::addColorEdit(const std::string& label, sf::Color& color) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::ColorEdit; e.label = label;
    e.rgb[0] = color.r / 255.f; e.rgb[1] = color.g / 255.f; e.rgb[2] = color.b / 255.f;
    e.onColorChange = [&color](float r, float g, float b) {
        color.r = (std::uint8_t)(r * 255.f + 0.5f);
        color.g = (std::uint8_t)(g * 255.f + 0.5f);
        color.b = (std::uint8_t)(b * 255.f + 0.5f);
    };
    pushEntry(e);
}

void DebugOverlay::addColorPicker(const std::string& label, sf::Color& color, std::function<void(float,float,float)> onChange) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::ColorPicker; e.label = label;
    e.rgb[0] = color.r / 255.f; e.rgb[1] = color.g / 255.f; e.rgb[2] = color.b / 255.f;
    e.onColorChange = [&color, onChange](float r, float g, float b) {
        color.r = (std::uint8_t)(r * 255.f + 0.5f);
        color.g = (std::uint8_t)(g * 255.f + 0.5f);
        color.b = (std::uint8_t)(b * 255.f + 0.5f);
        if (onChange) onChange(r, g, b);
    };
    pushEntry(e);
}

void DebugOverlay::addComboBox(const std::string& label, std::vector<std::string>& items, int& selected, std::function<void(int)> onChange) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::ComboBox; e.label = label;
    e.comboItems = items; e.comboSelected = selected;
    e.onComboChange = [&selected, onChange](int idx) { selected = idx; if (onChange) onChange(idx); };
    pushEntry(e);
}

void DebugOverlay::addButton(const std::string& label, std::function<void()> onClick) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::Button; e.label = label; e.onClick = onClick;
    pushEntry(e);
}

// En-tete repliable : le contenu (lambda) n'est execute que s'il est deplie, pendant le rendu
void DebugOverlay::addCollapsingHeader(const std::string& label, std::function<void()> content) {
    DebugEntry e; e.type = DebugEntryType::CollapsingHeader; e.label = label; e.onClick = content;
    pushEntry(e);
}

// Noeud d'arbre : tout ce qui est ajoute jusqu'a endTree() devient son contenu.
// 'open' recoit l'etat de l'image precedente (permet d'eviter un calcul couteux si ferme).
void DebugOverlay::beginTree(const std::string& label, bool& open) {
    auto it = m_treeOpen.find(label);
    open = (it != m_treeOpen.end()) && it->second;
    TreeFrame f; f.label = label;
    m_treeStack.push_back(std::move(f));
}

void DebugOverlay::endTree() {
    if (m_treeStack.empty()) return;   // endTree en trop : ignore (avant : TreePop sans noeud = assert ImGui)
    TreeFrame f = std::move(m_treeStack.back());
    m_treeStack.pop_back();
    DebugEntry e; e.type = DebugEntryType::Tree; e.label = f.label; e.treeChildren = std::move(f.children);
    pushEntry(e);
}

// S'applique a l'element affiche juste avant dans la liste
void DebugOverlay::addTooltip(const std::string& label, const std::string& tooltip) {
    DebugEntry e; e.type = DebugEntryType::Tooltip; e.label = label; e.valueStr = tooltip;
    pushEntry(e);
}

// =========================================================
// MODIFIABLE
// =========================================================

void DebugOverlay::addSliderFloat(const std::string& label, float& value, float min, float max) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::SliderFloat; e.label = label; e.pFloat = &value; e.min = min; e.max = max;
    pushEntry(e);
}

void DebugOverlay::addSliderInt(const std::string& label, int& value, int min, int max) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::SliderInt; e.label = label; e.pInt = &value; e.min = (float)min; e.max = (float)max;
    pushEntry(e);
}

void DebugOverlay::addDragFloat(const std::string& label, float& value, float speed) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::DragFloat; e.label = label; e.pFloat = &value; e.dragSpeed = speed;
    pushEntry(e);
}

void DebugOverlay::addDragInt(const std::string& label, int& value, float speed) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::DragInt; e.label = label; e.pInt = &value; e.dragSpeed = speed;
    pushEntry(e);
}

void DebugOverlay::addInputFloat(const std::string& label, float& value) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::InputFloat; e.label = label; e.pFloat = &value;
    pushEntry(e);
}

void DebugOverlay::addInputInt(const std::string& label, int& value) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::InputInt; e.label = label; e.pInt = &value;
    pushEntry(e);
}

void DebugOverlay::addInputText(const std::string& label, std::string& value, std::function<void(const std::string&)> onChange) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::InputText; e.label = label; e.pStr = &value; e.onTextChange = onChange;
    pushEntry(e);
}

void DebugOverlay::addCheckbox(const std::string& label, bool& value) {
    if (m_entries.size() > 400) return;
    DebugEntry e; e.type = DebugEntryType::Checkbox; e.label = label; e.pBool = &value;
    pushEntry(e);
}

} // namespace win
