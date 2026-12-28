#pragma once
#include <imgui.h>
#include <imgui-SFML.h>
#include <SFML/Graphics.hpp>
#include <string>
#include <vector>
#include <functional>
#include <deque>
#include <unordered_map>

namespace win {

enum class DebugEntryType {
    Text, TextColored, Float, Int, Bool, Vec2,
    Separator, Header, Spacing,
    SliderFloat, SliderInt,
    DragFloat, DragInt,
    InputFloat, InputInt, InputText,
    Checkbox, ProgressBar, FpsGraph, Image, PlotHistogram,
    ColorEdit, ColorPicker,
    ComboBox,
    Button,
    Tree,
    CollapsingHeader,
    Tooltip,
    PlotLines,
    TextWrapped
};

struct DebugEntry {
    DebugEntryType type;
    std::string label;
    std::string valueStr;
    float valueFloat  = 0.f;
    int valueInt      = 0;
    bool valueBool    = false;
    float min         = 0.f;
    float max         = 1.f;
    float* pFloat     = nullptr;
    int* pInt         = nullptr;
    bool* pBool       = nullptr;
    std::string* pStr = nullptr;
    sf::Color color;
    sf::Texture* texture = nullptr;
    ImVec4 textColor  = {1.f, 1.f, 1.f, 1.f};
    float dragSpeed   = 1.f;

    std::vector<std::string> comboItems;
    int comboSelected = 0;
    std::function<void()> onClick;
    std::function<void(int)> onComboChange;
    std::function<void(const std::string&)> onTextChange;
    std::function<void(float, float, float)> onColorChange;
    std::vector<float> plotData;
    int plotSize = 100;
    bool treeOpen = false;
    std::vector<DebugEntry> treeChildren;
    float rgb[3] = {0.f, 0.f, 0.f};   // copie de travail des couleurs (ColorEdit/ColorPicker)
};

class DebugOverlay {
private:
    bool m_visible      = true;
    float m_fps         = 0.f;
    float m_dt          = 0.f;
    float m_fontScale   = 1.5f;
    ImVec2 m_windowSize = {400.f, 500.f};
    std::vector<DebugEntry> m_entries;
    std::deque<float> m_fpsHistory;
    static const int FPS_HISTORY_SIZE = 100;

    bool m_showDefaultMetrics = true;
    bool m_useCategories = false;
    std::string m_searchFilter;
    bool m_showSearch = true;

    float m_frameTime = 0.f;
    float m_cpuUsage = 0.f;
    float m_memoryUsage = 0.f;

    std::unordered_map<std::string, std::vector<DebugEntry>> m_categories;
    std::string m_currentCategory = "All";

    // Arbres : beginTree()/endTree() empilent des noeuds, remplis jusqu'a endTree()
    struct TreeFrame { std::string label; std::vector<DebugEntry> children; };
    std::vector<TreeFrame> m_treeStack;
    std::unordered_map<std::string, bool> m_treeOpen;   // etat ouvert/ferme memorise par libelle
    bool m_fontScaleDirty = false;

    void pushEntry(const DebugEntry& e);
    void renderList(std::vector<DebugEntry>& list);
    void closeOpenTrees();

    void renderEntry(DebugEntry& entry);
    bool matchesFilter(const std::string& text) const;

public:
    DebugOverlay();

    void toggle();
    void setVisible(bool visible);
    bool isVisible() const;
    void update(float dt);
    void render();
    void clear();
    void setFontScale(float scale);
    void setWindowSize(float width, float height);

    // Getters
    float getFPS() const { return m_fps; }
    float getDeltaTime() const { return m_dt; }
    float getFrameTime() const { return m_frameTime; }
    size_t getEntryCount() const { return m_entries.size(); }

    // Options
    void showDefaultMetrics(bool show) { m_showDefaultMetrics = show; }
    bool isShowingDefaultMetrics() const { return m_showDefaultMetrics; }

    void enableCategories(bool enable);
    void addToCategory(const std::string& category, const DebugEntry& entry);
    void setCategory(const std::string& category);
    void setSearchFilter(const std::string& filter);
    void clearSearch();

    void setCpuUsage(float usage);
    void setMemoryUsage(float usage);

    // =========================================================
    // AFFICHAGE SIMPLE
    // =========================================================
    void addText(const std::string& label, const std::string& value);
    void addTextColored(const std::string& text, float r, float g, float b, float a = 1.f);
    void addFloat(const std::string& label, float value);
    void addInt(const std::string& label, int value);
    void addBool(const std::string& label, bool value);
    void addVec2(const std::string& label, float x, float y);
    void addSeparator();
    void addHeader(const std::string& label);
    void addSpacing();
    void addProgressBar(const std::string& label, float value, float max);
    void addFpsGraph();
    void addPlotHistogram(const std::string& label, std::vector<float>& values, float min, float max);
    void addImage(const std::string& label, sf::Texture& texture, float width, float height);

    // =========================================================
    // AFFICHAGE AVANCÉ
    // =========================================================
    void addTextWrapped(const std::string& text);
    void addPlotLines(const std::string& label, const std::vector<float>& values,
                      float min = 0.f, float max = 100.f, int width = 300, int height = 100);
    void addColorEdit(const std::string& label, sf::Color& color);
    void addColorPicker(const std::string& label, sf::Color& color,
                        std::function<void(float, float, float)> onChange = nullptr);
    void addComboBox(const std::string& label, std::vector<std::string>& items, int& selected,
                     std::function<void(int)> onChange = nullptr);
    void addButton(const std::string& label, std::function<void()> onClick);
    void addCollapsingHeader(const std::string& label, std::function<void()> content);
    void beginTree(const std::string& label, bool& open);
    void endTree();
    void addTooltip(const std::string& label, const std::string& tooltip);
    void addMetrics();
    void addPerformanceGraph();

    // =========================================================
    // MODIFIABLE
    // =========================================================
    void addSliderFloat(const std::string& label, float& value, float min, float max);
    void addSliderInt(const std::string& label, int& value, int min, int max);
    void addDragFloat(const std::string& label, float& value, float speed = 1.f);
    void addDragInt(const std::string& label, int& value, float speed = 1.f);
    void addInputFloat(const std::string& label, float& value);
    void addInputInt(const std::string& label, int& value);
    void addInputText(const std::string& label, std::string& value,
                      std::function<void(const std::string&)> onChange = nullptr);
    void addCheckbox(const std::string& label, bool& value);
};

}
