#include "win/Animation/AnimationSystem.hpp"
#include "win/Core/Window.hpp"
#include "win/Tools/WinToolsAssets.hpp"
#include "FrameExporter.hpp"
#include "editors/AnimEditor.hpp"
#include "editors/AudioConnector.hpp"
#include "editors/DataStudioWorkspace.hpp"
#include "editors/EntityWorkspace.hpp"
#include "editors/FightingCharacterWorkspace.hpp"
#include "editors/ParticleConnector.hpp"
#include "editors/WinToolsFileDialog.hpp"
#include "editors/WinToolsHistory.hpp"
#include "editors/TiledMapWorkspace.hpp"
#include "editors/WinToolsNavigation.hpp"
#include "editors/WinToolsViewportGrid.hpp"

#include <SFML/Window/Keyboard.hpp>
#include <imgui-SFML.h>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cwchar>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#endif

namespace {

constexpr const char* CutterModes[] = {
    "Grid", "RowByRow", "ColumnByColumn", "Free", "ConnectedComponents"
};
constexpr const char* ShapeSemantics[] = {
    "hitbox", "hurtbox", "pushbox", "platform_collision",
    "interactive_zone", "custom"
};
constexpr const char* PhysicsShapeTypes[] = {
    "Box", "Circle", "Capsule", "Polygon", "Line", "Point"
};

void syncPhysicsShape(win::tools::FrameShape& shape) {
    auto& collision = shape.collision;
    collision.offset = shape.bounds.position;
    collision.size = shape.bounds.size;
    const float width = shape.bounds.size.x;
    const float height = shape.bounds.size.y;
    switch (collision.type) {
    case win::Physics::CollisionShape::Box:
        break;
    case win::Physics::CollisionShape::Circle:
        collision.radius = std::min(width, height) * 0.5f;
        break;
    case win::Physics::CollisionShape::Capsule:
        collision.capsuleRadius = std::min(width, height) * 0.5f;
        collision.capsuleHeight = height;
        break;
    case win::Physics::CollisionShape::Polygon:
        collision.vertices = {
            {0.f, 0.f}, {width, 0.f}, {width, height}, {0.f, height}
        };
        break;
    case win::Physics::CollisionShape::Line:
        collision.start = {0.f, height * 0.5f};
        collision.end = {width, height * 0.5f};
        break;
    case win::Physics::CollisionShape::Point:
        collision.point = {width * 0.5f, height * 0.5f};
        break;
    }
}

#ifdef _WIN32
constexpr wchar_t ImageFileFilters[] =
    L"Image files (*.png;*.bmp;*.jpg;*.jpeg;*.tga;*.gif;*.psd;*.hdr;*.pic)\0"
    L"*.png;*.bmp;*.jpg;*.jpeg;*.tga;*.gif;*.psd;*.hdr;*.pic\0"
    L"All files (*.*)\0*.*\0\0";
constexpr wchar_t AnimationFileFilters[] =
    L"WinTools animation (*.wta.json)\0*.wta.json\0"
    L"JSON files (*.json)\0*.json\0\0";
constexpr wchar_t ProjectFileFilters[] =
    L"WinTools project (*.wtproject.json)\0*.wtproject.json\0"
    L"JSON files (*.json)\0*.json\0\0";
constexpr wchar_t EntityFileFilters[] =
    L"WinTools entity (*.wtentity.json)\0*.wtentity.json\0"
    L"JSON files (*.json)\0*.json\0\0";
constexpr wchar_t PaletteFileFilters[] =
    L"WinTools palette (*.wtpal.json)\0*.wtpal.json\0"
    L"JSON files (*.json)\0*.json\0\0";
constexpr wchar_t TiledMapFileFilters[] =
    L"Tiled maps (*.tmx)\0*.tmx\0All files (*.*)\0*.*\0\0";
constexpr wchar_t AnimationClipFileFilters[] =
    L"WinEngine animation clips (*.anim.json)\0*.anim.json\0"
    L"JSON files (*.json)\0*.json\0\0";
constexpr wchar_t CutterFileFilters[] =
    L"JSON files (*.json)\0*.json\0All files (*.*)\0*.*\0\0";
constexpr wchar_t PngFileFilters[] =
    L"PNG image (*.png)\0*.png\0\0";
constexpr wchar_t CharacterFileFilters[] =
    L"FightingCharacter JSON (*.fighter.json;*.json)\0*.fighter.json;*.json\0All files (*.*)\0*.*\0\0";
constexpr wchar_t AudioFileFilters[] =
    L"Audio files (*.wav;*.ogg;*.flac;*.mp3)\0*.wav;*.ogg;*.flac;*.mp3\0All files (*.*)\0*.*\0\0";
constexpr wchar_t AudioBankFileFilters[] =
    L"WinTools audio bank (*.audiobank.json;*.json)\0*.audiobank.json;*.json\0All files (*.*)\0*.*\0\0";
constexpr wchar_t ParticleFileFilters[] =
    L"Particle config (*.json;*.ini)\0*.json;*.ini\0All files (*.*)\0*.*\0\0";
constexpr wchar_t AudioExportFileFilters[] =
    L"WAV audio (*.wav)\0*.wav\0OGG Vorbis (*.ogg)\0*.ogg\0FLAC audio (*.flac)\0*.flac\0All files (*.*)\0*.*\0\0";
constexpr wchar_t LayoutFileFilters[] =
    L"WinTools Tiled layout (*.wtlayout.json;*.json)\0*.wtlayout.json;*.json\0All files (*.*)\0*.*\0\0";
constexpr wchar_t DataStudioFileFilters[] =
    L"WinTools Data Studio (*.wtdata.json;*.json)\0*.wtdata.json;*.json\0All files (*.*)\0*.*\0\0";

std::optional<std::filesystem::path> chooseFile(
    HWND owner,
    bool save,
    const wchar_t* title,
    const wchar_t* filters,
    const wchar_t* defaultExtension,
    const std::filesystem::path& initialPath,
    std::string& error,
    bool confirmOverwrite = true) {
    std::array<wchar_t, 32768> selectedPath{};
    if (!initialPath.empty()) {
        const std::wstring initial = initialPath.wstring();
        if (initial.size() >= selectedPath.size()) {
            error = "The initial file path is too long for the Windows file picker.";
            return std::nullopt;
        }
        std::copy(initial.begin(), initial.end(), selectedPath.begin());
    }

    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = owner;
    dialog.lpstrFilter = filters;
    dialog.lpstrFile = selectedPath.data();
    dialog.nMaxFile = static_cast<DWORD>(selectedPath.size());
    dialog.lpstrTitle = title;
    dialog.lpstrDefExt = defaultExtension;
    dialog.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR |
                   OFN_HIDEREADONLY |
                   (save
                       ? (confirmOverwrite ? OFN_OVERWRITEPROMPT : 0)
                       : OFN_FILEMUSTEXIST);
    const BOOL selected = save ? GetSaveFileNameW(&dialog) : GetOpenFileNameW(&dialog);
    if (selected) {
        return std::filesystem::path(selectedPath.data());
    }
    const DWORD dialogError = CommDlgExtendedError();
    if (dialogError != 0) {
        std::ostringstream message;
        message << "Windows file picker failed (error 0x" << std::hex
                << dialogError << ").";
        error = message.str();
    }
    return std::nullopt;
}

std::optional<std::vector<std::filesystem::path>> chooseFiles(
    HWND owner,
    const wchar_t* title,
    const wchar_t* filters,
    std::string& error) {
    std::array<wchar_t, 32768> selectedPaths{};
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = owner;
    dialog.lpstrFilter = filters;
    dialog.lpstrFile = selectedPaths.data();
    dialog.nMaxFile = static_cast<DWORD>(selectedPaths.size());
    dialog.lpstrTitle = title;
    dialog.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST |
                   OFN_NOCHANGEDIR | OFN_HIDEREADONLY | OFN_ALLOWMULTISELECT;
    if (!GetOpenFileNameW(&dialog)) {
        const DWORD dialogError = CommDlgExtendedError();
        if (dialogError != 0) {
            std::ostringstream message;
            message << "Windows multi-file picker failed (error 0x" << std::hex
                    << dialogError << ").";
            error = message.str();
        }
        return std::nullopt;
    }

    std::vector<std::filesystem::path> paths;
    const wchar_t* value = selectedPaths.data();
    const std::filesystem::path first(value);
    value += std::wcslen(value) + 1;
    if (*value == L'\0') {
        paths.push_back(first);
        return paths;
    }
    while (*value != L'\0') {
        paths.push_back(first / value);
        value += std::wcslen(value) + 1;
    }
    return paths;
}
#endif

std::filesystem::path findBaseAnimationPreset(const char* executablePath) {
    const std::filesystem::path sourcePreset =
        std::filesystem::path(__FILE__).parent_path() /
        "samples" / "idle.anim.json";
    const std::filesystem::path executablePreset =
        std::filesystem::path(executablePath).parent_path() /
        "samples" / "idle.anim.json";
    const std::filesystem::path workingDirectoryPreset =
        std::filesystem::current_path() /
        "WinTools" / "samples" / "idle.anim.json";
    for (const auto& candidate :
         {executablePreset, sourcePreset, workingDirectoryPreset}) {
        std::error_code error;
        if (std::filesystem::exists(candidate, error) && !error) {
            return candidate;
        }
    }
    return sourcePreset;
}

template <std::size_t Size>
void copyToBuffer(std::array<char, Size>& buffer, const std::string& value) {
    std::snprintf(buffer.data(), buffer.size(), "%s", value.c_str());
}

sf::Color toColor(const float value[4]) {
    const auto channel = [](float component) {
        return static_cast<std::uint8_t>(std::clamp(component, 0.f, 1.f) * 255.f + 0.5f);
    };
    return {channel(value[0]), channel(value[1]), channel(value[2]), channel(value[3])};
}

void toFloatColor(const sf::Color& color, float value[4]) {
    value[0] = static_cast<float>(color.r) / 255.f;
    value[1] = static_cast<float>(color.g) / 255.f;
    value[2] = static_cast<float>(color.b) / 255.f;
    value[3] = static_cast<float>(color.a) / 255.f;
}

#ifdef _WIN32
float dpiScaleForWindow(HWND window) {
    const UINT dpi = GetDpiForWindow(window);
    return static_cast<float>(dpi == 0 ? 96 : dpi) / 96.f;
}
#endif

bool integerControl(const char* label, int& value, int minimum, int maximum) {
    bool changed = false;
    ImGui::PushID(label);
    ImGui::TextUnformatted(label);
    ImGui::SameLine();
    if (ImGui::SmallButton("-")) {
        value = std::max(minimum, value - 1);
        changed = true;
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(82.f);
    changed |= ImGui::InputInt("##value", &value, 0, 0);
    ImGui::SameLine();
    if (ImGui::SmallButton("+")) {
        value = std::min(maximum, value + 1);
        changed = true;
    }
    value = std::clamp(value, minimum, maximum);
    ImGui::PopID();
    return changed;
}

class WinToolsApp {
public:
    void initialize(const std::filesystem::path& startupSheet) {
        copyToBuffer(m_clipName, m_animation.clipName);
        copyToBuffer(m_entityName, m_entityDocument.name);
        updateTagBuffer();
        copyToBuffer(m_paletteName, m_palette.name);
        m_project.name = "Untitled";
        m_project.clips.push_back(m_animation);
        loadRecentFiles();
        registerToolPanels();
        if (!startupSheet.empty()) {
            loadSheet(startupSheet);
            m_project.clips[0] = m_animation;
            m_homeScreen = false;
        }
    }

    void update(sf::Time delta) {
        if (!m_playing || m_animation.frames.empty()) {
            return;
        }
        m_playbackElapsed += delta.asSeconds();
        while (m_playbackElapsed >= currentFrameDuration()) {
            m_playbackElapsed -= currentFrameDuration();
            m_selectedFrame = (m_selectedFrame + 1) %
                static_cast<int>(m_animation.frames.size());
            m_selectedShape = -1;
        }
    }

    void handleEvent(const sf::Event& event, sf::RenderWindow& window) {
        const auto* key = event.getIf<sf::Event::KeyPressed>();
        if (!key || ImGui::GetIO().WantCaptureKeyboard) {
            return;
        }
        if (key->control && key->code == sf::Keyboard::Key::O) {
            openSpritesheetDialog(window);
        } else if (key->control && key->code == sf::Keyboard::Key::S) {
            saveAnimation(window);
        } else if (!key->control && key->code == sf::Keyboard::Key::Space && !m_homeScreen) {
            m_playing = !m_playing;
        }
    }

    void render(sf::RenderWindow& window) {
        sf::Vector2u windowSize = window.getSize();
#ifdef _WIN32
        const float dpiScale = dpiScaleForWindow(window.getNativeHandle());
        windowSize = {
            static_cast<unsigned int>(windowSize.x / dpiScale),
            static_cast<unsigned int>(windowSize.y / dpiScale)
        };
#endif
        const ImVec2 displaySize(
            static_cast<float>(windowSize.x), static_cast<float>(windowSize.y));
        ImGui::SetNextWindowPos(ImVec2(0.f, 0.f));
        ImGui::SetNextWindowSize(displaySize);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.f);
        const ImGuiWindowFlags windowFlags =
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_MenuBar;
        ImGui::Begin("WinTools Workspace", nullptr, windowFlags);
        if (ImGui::BeginMenuBar()) {
            if (ImGui::BeginMenu("File")) {
                if (ImGui::MenuItem("Create new project...")) {
                    createNewProject();
                }
                if (ImGui::MenuItem("Create new entity...")) {
                    createNewEntity();
                }
                ImGui::Separator();
                if (ImGui::MenuItem("Open project...")) {
                    openProjectDialog(window);
                }
                if (ImGui::MenuItem("Open entity...")) {
                    openEntityDialog(window);
                }
                if (ImGui::MenuItem("Open Tiled map...")) {
                    openTiledMapDialog(window);
                }
                if (ImGui::MenuItem("Open spritesheet...", "Ctrl+O")) {
                    openSpritesheetDialog(window);
                }
                if (ImGui::MenuItem("Open image sequence...")) {
                    openImageSequenceDialog(window);
                }
                if (ImGui::MenuItem("Open animation document...")) {
                    openAnimationDocumentDialog(window);
                }
                if (ImGui::MenuItem("Save animation", "Ctrl+S")) {
                    saveAnimation(window);
                }
                if (ImGui::MenuItem("Save animation as...")) {
                    saveAnimationAs(window);
                }
                if (ImGui::MenuItem("Save project", "Ctrl+Shift+S")) {
                    if (m_projectPath.empty()) {
                        saveProjectAs(window);
                    } else {
                        saveProject(m_projectPath);
                    }
                }
                if (ImGui::MenuItem("Save project as...")) {
                    saveProjectAs(window);
                }
                if (ImGui::MenuItem("Save entity")) {
                    saveEntity(window);
                }
                if (ImGui::MenuItem("Save entity as...")) {
                    saveEntityAs(window);
                }
                if (ImGui::MenuItem("Export cut frames as PNG...")) {
                    exportFramesDialog(window);
                }
                ImGui::Separator();
                if (ImGui::MenuItem("Open palette...")) {
                    openPaletteDialog(window);
                }
                if (ImGui::MenuItem("Save palette as...")) {
                    savePaletteAs(window);
                }
                ImGui::Separator();
                if (ImGui::MenuItem("Home")) {
                    showHomeScreen();
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("View")) {
                ImGui::MenuItem("Tools panel", nullptr, &m_showToolsPanel);
                ImGui::MenuItem("Properties panel", nullptr, &m_showPropertiesPanel);
                ImGui::MenuItem("Animation timeline", nullptr, &m_showTimeline);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Tools")) {
                if (ImGui::MenuItem("Cut spritesheet")) {
                    cutSpritesheet();
                }
                ImGui::EndMenu();
            }
            ImGui::TextUnformatted("WinTools  |  2D Animation");
            ImGui::EndMenuBar();
        }
        if (m_homeScreen) {
            renderHome(window);
        } else {
            renderToolbar(window);
            renderEditorWorkspace(window);
        }
        if (!m_status.empty()) {
            ImGui::Separator();
            ImGui::TextWrapped("%s", m_status.c_str());
        }
        ImGui::End();
        ImGui::PopStyleVar();
    }

private:
    struct ToolPanel {
        std::string name;
        std::function<void(sf::RenderWindow&)> render;
    };

    struct RecentFile {
        std::filesystem::path path;
        std::string kind;
    };

    struct CustomIcon {
        std::string label;
        std::filesystem::path path;
        sf::Texture texture;
        bool loaded = false;
    };

    enum class BackgroundMode {
        Solid,
        Grid,
        Image
    };

    win::SpriteSheetCutter m_cutter;
    win::tools::AnimationDocument m_animation;
    win::tools::AnimationProject m_project;
    win::tools::EntityDocument m_entityDocument;
    win::tools::PaletteAsset m_palette;
    win::tools::TiledMapWorkspace m_tiledMapWorkspace;
    sf::Texture m_palettePreviewTexture;
    sf::Texture m_backgroundTexture;
    std::filesystem::path m_documentPath;
    std::filesystem::path m_projectPath;
    std::filesystem::path m_entityPath;
    std::filesystem::path m_entityProjectPath;
    std::filesystem::path m_cutterJsonPath;
    std::filesystem::path m_palettePath;
    std::array<char, 128> m_clipName{};
    std::array<char, 128> m_entityName{};
    std::array<char, 128> m_paletteName{};
    std::array<char, 1024> m_tiledMapPathInput{};
    std::array<char, 128> m_tiledEntityName{};
    std::array<char, 128> m_tiledEntityType{};
    std::array<char, 128> m_shapeSemantic{};
    std::array<char, 128> m_shapeName{};
    std::array<char, 128> m_frameName{};
    std::array<char, 512> m_animationTagsText{};
    std::array<ToolPanel, 8> m_toolPanels{};
    std::array<CustomIcon, 4> m_customIcons{{
        {"Open"}, {"Cut"}, {"Export"}, {"Save"}
    }};
    std::filesystem::path m_sheetFile;
    std::filesystem::path m_recentStorePath;
    std::filesystem::path m_backgroundPath;
    std::vector<RecentFile> m_recentFiles;
    std::vector<sf::Color> m_paletteSourceColors;
    std::vector<win::SpriteFrame> m_previewCutFrames;
    std::vector<win::tools::PaletteAsset> m_palettes;
    std::vector<sf::Color> m_defaultPaletteColors;
    int m_cutMode = 0;
    bool m_cutterConfigured = false;
    bool m_showCutterPreview = true;
    bool m_showToolsPanel = true;
    bool m_showPropertiesPanel = true;
    bool m_showTimeline = true;
    bool m_propertiesInToolsPanel = false;
    int m_selectedFrame = -1;
    int m_activeClip = 0;
    int m_selectedShape = -1;
    int m_newCollisionShapeType = 0;
    int m_selectedToolPanel = 0;
    int m_selectedTiledObject = -1;
    int m_paletteIndex = 0;
    int m_paletteSwapIndex = -1;
    int m_activePalette = -1;
    int m_lastSelectedFrame = -1;
    int m_lastSelectedShape = -1;
    int m_dragHandle = -1;
    int m_dragShape = -1;
    int m_customIconIndex = 0;
    float m_snapSize = 4.f;
    float m_gridSize = 8.f;
    float m_onionSkinOpacity = 0.2f;
    sf::Vector2f m_tiledEntityPosition{};
    int m_baselineOffset = 16;
    int m_originXPercent = 50;
    float m_playbackElapsed = 0.f;
    sf::Vector2f m_dragStartMouse{};
    sf::FloatRect m_dragStartBounds;
    ImVec2 m_previewOrigin{};
    float m_previewScale = 1.f;
    float m_previewZoom = 1.f;
    ImVec2 m_previewPan{};
    bool m_homeScreen = true;
    bool m_playing = false;
    bool m_snapEnabled = true;
    bool m_showGrid = true;
    bool m_showAxes = true;
    bool m_onionSkin = false;
    bool m_previewPalette = false;
    bool m_palettePreviewDirty = true;
    bool m_palettePreviewReady = false;
    BackgroundMode m_backgroundMode = BackgroundMode::Grid;
    sf::Color m_backgroundColor{38, 42, 52};
    sf::Color m_axisColor{255, 190, 80};
    sf::Color m_baselineColor{100, 220, 190};
    float m_defaultFrameDuration = 1.f / 12.f;
    std::string m_status;

    void setStatus(const std::string& text) {
        m_status = text;
    }

    void showHomeScreen() {
        m_homeScreen = true;
        m_playing = false;
        m_playbackElapsed = 0.f;
        m_dragShape = -1;
        m_dragHandle = -1;
    }

    void createNewProject() {
        m_animation = {};
        m_animation.clipName = "animation";
        m_project = {};
        m_project.name = "Untitled";
        m_project.clips.push_back(m_animation);
        m_projectPath.clear();
        m_documentPath.clear();
        m_sheetFile.clear();
        m_activeClip = 0;
        m_cutter.setConfig(m_animation.cutterConfig);
        m_cutterConfigured = false;
        m_cutMode = 0;
        m_previewCutFrames.clear();
        m_palettePreviewDirty = true;
        m_palettePreviewReady = false;
        m_palette = {};
        m_palette.name = "Default";
        m_palettes.clear();
        m_activePalette = -1;
        m_defaultPaletteColors.clear();
        m_paletteSourceColors.clear();
        m_paletteSwapIndex = -1;
        m_paletteIndex = 0;
        copyToBuffer(m_paletteName, m_palette.name);
        copyToBuffer(m_tiledEntityName, "Player");
        copyToBuffer(m_tiledEntityType, "Player");
        copyToBuffer(m_clipName, m_animation.clipName);
        m_animationTagsText.fill('\0');
        m_selectedFrame = -1;
        m_selectedShape = -1;
        m_lastSelectedFrame = -1;
        m_lastSelectedShape = -1;
        m_playing = false;
        m_playbackElapsed = 0.f;
        m_dragShape = -1;
        m_dragHandle = -1;
        m_showCutterPreview = true;
        m_previewZoom = 1.f;
        m_previewPan = {};
        m_homeScreen = false;
        setStatus("Created a new animation project.");
    }

    void createNewEntity() {
        m_entityDocument = {};
        m_entityDocument.name = "Entity";
        m_entityPath.clear();
        m_entityProjectPath = m_projectPath;
        if (!m_entityProjectPath.empty()) {
            m_entityDocument.animationProject = m_entityProjectPath.u8string();
            m_entityDocument.defaultClip = m_animation.clipName;
        }
        copyToBuffer(m_entityName, m_entityDocument.name);
        m_selectedToolPanel = 2;
        m_homeScreen = false;
        setStatus("Created a new entity reference.");
    }

    void updateTagBuffer() {
        std::string text;
        for (const auto& tag : m_animation.tags) {
            if (!text.empty()) {
                text += ", ";
            }
            text += tag;
        }
        copyToBuffer(m_animationTagsText, text);
    }

    void readTagBuffer() {
        m_animation.tags.clear();
        std::stringstream input(m_animationTagsText.data());
        std::string tag;
        while (std::getline(input, tag, ',')) {
            const auto first = tag.find_first_not_of(" \t\r\n");
            if (first == std::string::npos) {
                continue;
            }
            const auto last = tag.find_last_not_of(" \t\r\n");
            m_animation.tags.push_back(tag.substr(first, last - first + 1));
        }
    }

    void refreshCutterPreview() {
        const auto size = m_cutter.getTexture().getSize();
        if (size.x == 0 || size.y == 0) {
            m_previewCutFrames.clear();
            return;
        }
        m_cutter.cut();
        m_previewCutFrames = m_cutter.getFrames();
    }

    void registerToolPanels() {
        m_toolPanels = {{
            {"Settings", [this](sf::RenderWindow& window) { renderSettingsPanel(window); }},
            {"Assets", [this](sf::RenderWindow& window) { renderAssetPanel(window); }},
            {"Entity", [this](sf::RenderWindow& window) { renderEntityPanel(window); }},
            {"Cutter", [this](sf::RenderWindow& window) { renderCutterPanel(window); }},
            {"Palette", [this](sf::RenderWindow& window) { renderPalettePanel(window); }},
            {"Background", [this](sf::RenderWindow& window) { renderBackgroundPanel(window); }},
            {"Icons", [this](sf::RenderWindow& window) { renderIconPanel(window); }},
            {"Tiled", [this](sf::RenderWindow& window) { renderTiledMapPanel(window); }}
        }};
    }

    std::filesystem::path recentStorePath() const {
#ifdef _WIN32
        if (const wchar_t* localAppData = _wgetenv(L"LOCALAPPDATA")) {
            return std::filesystem::path(localAppData) /
                L"WinEngine" / L"WinTools" / L"recent.json";
        }
#endif
        return std::filesystem::temp_directory_path() / "WinEngine" / "WinTools" /
            "recent.json";
    }

    void loadRecentFiles() {
        m_recentStorePath = recentStorePath();
        std::ifstream input(m_recentStorePath);
        if (!input) {
            return;
        }
        try {
            nlohmann::json saved;
            input >> saved;
            const nlohmann::json recentList = saved.is_array()
                ? saved
                : saved.value("recent", nlohmann::json::array());
            for (const auto& entry : recentList) {
                const std::string path = entry.at("path").get<std::string>();
                const std::string kind = entry.at("kind").get<std::string>();
                if (!path.empty() &&
                    (kind == "image" || kind == "animation" ||
                     kind == "project" || kind == "entity")) {
                    m_recentFiles.push_back({std::filesystem::u8path(path), kind});
                }
            }
            if (saved.is_object() && saved.contains("icons") && saved["icons"].is_array()) {
                for (std::size_t index = 0;
                     index < std::min(saved["icons"].size(), m_customIcons.size()); ++index) {
                    const std::filesystem::path iconPath =
                        std::filesystem::u8path(saved["icons"][index].get<std::string>());
                    sf::Texture iconTexture;
                    if (!iconPath.empty() && iconTexture.loadFromFile(iconPath)) {
                        m_customIcons[index].path = iconPath;
                        m_customIcons[index].texture = std::move(iconTexture);
                        m_customIcons[index].loaded = true;
                    }
                }
            }
            if (saved.is_object() && saved.contains("background")) {
                const std::filesystem::path backgroundPath =
                    std::filesystem::u8path(saved["background"].get<std::string>());
                sf::Texture background;
                if (!backgroundPath.empty() && background.loadFromFile(backgroundPath)) {
                    m_backgroundPath = backgroundPath;
                    m_backgroundTexture = std::move(background);
                    m_backgroundMode = BackgroundMode::Image;
                }
            }
        } catch (const std::exception& exception) {
            setStatus(std::string("Recent files list could not be read: ") + exception.what());
        }
    }

    void savePreferences() {
        nlohmann::json recentList = nlohmann::json::array();
        for (const auto& recent : m_recentFiles) {
            recentList.push_back({{"path", recent.path.u8string()}, {"kind", recent.kind}});
        }
        nlohmann::json icons = nlohmann::json::array();
        for (const auto& icon : m_customIcons) {
            icons.push_back(icon.path.u8string());
        }
        const nlohmann::json saved = {
            {"recent", std::move(recentList)},
            {"icons", std::move(icons)},
            {"background", m_backgroundPath.u8string()}
        };
        std::error_code filesystemError;
        std::filesystem::create_directories(m_recentStorePath.parent_path(), filesystemError);
        if (filesystemError) {
            setStatus("Could not create preferences folder: " +
                      m_recentStorePath.parent_path().u8string());
            return;
        }
        std::ofstream output(m_recentStorePath);
        if (!output || !(output << saved.dump(2) << '\n')) {
            setStatus("Could not save WinTools preferences: " + m_recentStorePath.u8string());
        }
    }

    void rememberRecent(const std::filesystem::path& path, const std::string& kind) {
        if (path.empty()) {
            return;
        }
        const std::string pathUtf8 = path.u8string();
        m_recentFiles.erase(
            std::remove_if(m_recentFiles.begin(), m_recentFiles.end(),
                [&](const RecentFile& recent) {
                    return recent.path.u8string() == pathUtf8;
                }),
            m_recentFiles.end());
        m_recentFiles.insert(m_recentFiles.begin(), {path, kind});
        if (m_recentFiles.size() > 12) {
            m_recentFiles.resize(12);
        }
        savePreferences();
    }

    void openRecent(const RecentFile& recent) {
        if (recent.kind == "project") {
            loadProject(recent.path);
        } else if (recent.kind == "entity") {
            loadEntityDocument(recent.path);
        } else if (recent.kind == "animation") {
            loadAnimationDocument(recent.path);
        } else if (loadSheet(recent.path)) {
            m_homeScreen = false;
        }
    }

    void renderHome(sf::RenderWindow& window) {
        ImGui::BeginChild("home-page", ImVec2(0.f, 0.f), false);
        ImGui::Spacing();
        ImGui::Spacing();
        if (m_customIcons[0].loaded) {
            ImGui::Image(m_customIcons[0].texture, sf::Vector2f(52.f, 52.f));
            ImGui::SameLine();
        }
        ImGui::BeginGroup();
        ImGui::TextUnformatted("WINTOOLS");
        ImGui::TextDisabled("2D animation  |  sprite sheets  |  collision boxes  |  palettes");
        ImGui::EndGroup();
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::TextUnformatted("Start a project");
        const float availableWidth = ImGui::GetContentRegionAvail().x;
        const bool twoColumnActions = availableWidth < 1000.f;
        const float actionWidth = twoColumnActions
            ? std::max(1.f, (availableWidth - 12.f) * 0.5f)
            : std::clamp((availableWidth - 24.f) * 0.25f, 190.f, 280.f);
        const ImVec2 actionSize(actionWidth, 40.f);
        if (ImGui::Button("Create new project...", actionSize)) {
            createNewProject();
        }
        ImGui::SameLine();
        if (ImGui::Button("Open project...", actionSize)) {
            if (openProjectDialog(window)) {
                m_homeScreen = false;
            }
        }
        if (twoColumnActions) {
            ImGui::NewLine();
        } else {
            ImGui::SameLine();
        }
        if (ImGui::Button("Open sprite sheet...", actionSize)) {
            if (openSpritesheetDialog(window)) {
                m_homeScreen = false;
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Open animation document...", actionSize)) {
            if (openAnimationDocumentDialog(window)) {
                m_homeScreen = false;
            }
        }
        if (ImGui::Button("Create animation from image files...",
                          ImVec2(std::min(360.f, availableWidth), 36.f))) {
            if (openImageSequenceDialog(window)) {
                m_homeScreen = false;
            }
        }
        ImGui::NewLine();
        if (ImGui::Button("Create entity...", ImVec2(std::min(220.f, availableWidth), 36.f))) {
            createNewEntity();
        }
        ImGui::SameLine();
        if (ImGui::Button("Open entity...", ImVec2(std::min(220.f, availableWidth), 36.f))) {
            if (openEntityDialog(window)) {
                m_homeScreen = false;
            }
        }
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::TextUnformatted("Recent files");
        if (!m_recentFiles.empty() && ImGui::Button("Clear recent files")) {
            m_recentFiles.clear();
            savePreferences();
            setStatus("Recent files cleared.");
        }
        if (m_recentFiles.empty()) {
            ImGui::TextDisabled("Your opened sprite sheets and animation documents will appear here.");
        } else {
            for (std::size_t index = 0; index < m_recentFiles.size(); ++index) {
                const auto& recent = m_recentFiles[index];
                const std::string kind = recent.kind == "project" ? "Project"
                    : recent.kind == "entity" ? "Entity"
                    : recent.kind == "animation" ? "Animation" : "Sprite sheet";
                ImGui::PushID(static_cast<int>(index));
                ImGui::TextDisabled("%s", kind.c_str());
                ImGui::SameLine();
                const float recentWidth = std::max(80.f, ImGui::GetContentRegionAvail().x);
                if (ImGui::Selectable(recent.path.filename().u8string().c_str(), false,
                                      ImGuiSelectableFlags_None, ImVec2(recentWidth, 28.f))) {
                    openRecent(recent);
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("%s", recent.path.u8string().c_str());
                }
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
    }

    void renderEditorWorkspace(sf::RenderWindow& window) {
        const ImVec2 workspaceAvailable = ImGui::GetContentRegionAvail();
        const float reservedStatusHeight = m_status.empty()
            ? 8.f : ImGui::GetTextLineHeightWithSpacing() + 30.f;
        const float workspaceHeight = std::max(
            1.f, workspaceAvailable.y - reservedStatusHeight);
        m_propertiesInToolsPanel = m_showToolsPanel && m_showPropertiesPanel &&
            workspaceAvailable.x < 1300.f;
        const int sidePanelCount = static_cast<int>(m_showToolsPanel) +
            static_cast<int>(m_showPropertiesPanel && !m_propertiesInToolsPanel);
        const float gaps = sidePanelCount > 1 ? 16.f : sidePanelCount > 0 ? 8.f : 0.f;
        const float centerMinimum = workspaceAvailable.x >= 680.f ? 280.f : 180.f;
        const float preferredSideWidth = std::clamp(
            workspaceAvailable.x * 0.23f, 150.f, 320.f);
        const float maximumSideWidth = sidePanelCount > 0
            ? std::max(120.f,
                (workspaceAvailable.x - centerMinimum - gaps) / sidePanelCount)
            : 0.f;
        const float sideWidth = sidePanelCount > 0
            ? std::min(preferredSideWidth, maximumSideWidth)
            : 0.f;
        const float centerWidth = std::max(
            1.f, workspaceAvailable.x - sidePanelCount * sideWidth - gaps);
        if (m_showToolsPanel) {
            ImGui::BeginChild("tools-panel", ImVec2(sideWidth, workspaceHeight), true);
            renderToolPanels(window);
            ImGui::EndChild();
            ImGui::SameLine();
        }
        ImGui::BeginChild("canvas-panel", ImVec2(centerWidth, workspaceHeight), false);
        const bool showTimeline = m_showTimeline && workspaceHeight >= 300.f;
        const float timelineHeight = showTimeline
            ? std::clamp(workspaceHeight * 0.25f, 100.f, 220.f) : 0.f;
        renderPreview(window, showTimeline
            ? std::max(1.f, workspaceHeight - timelineHeight - 12.f)
            : workspaceHeight);
        if (showTimeline) {
            renderFrameList(timelineHeight);
        }
        ImGui::EndChild();
        if (m_showPropertiesPanel && !m_propertiesInToolsPanel) {
            ImGui::SameLine();
            ImGui::BeginChild("properties-panel", ImVec2(sideWidth, workspaceHeight), false);
            renderFrameProperties();
            ImGui::EndChild();
        }
    }

    float currentFrameDuration() const {
        if (m_selectedFrame < 0 ||
            m_selectedFrame >= static_cast<int>(m_animation.frames.size())) {
            return 1.f / 12.f;
        }
        return std::max(0.001f,
            m_animation.frames[static_cast<std::size_t>(m_selectedFrame)].duration);
    }

    std::filesystem::path suggestedAnimationPath() const {
        if (!m_documentPath.empty()) {
            return m_documentPath;
        }
        if (!m_sheetFile.empty()) {
            return m_sheetFile.parent_path() /
                (m_sheetFile.stem().u8string() + ".wta.json");
        }
        return "animation.wta.json";
    }

    std::filesystem::path suggestedProjectPath() const {
        if (!m_projectPath.empty()) {
            return m_projectPath;
        }
        if (!m_sheetFile.empty()) {
            return m_sheetFile.parent_path() /
                (m_sheetFile.stem().u8string() + ".wtproject.json");
        }
        return "animation-project.wtproject.json";
    }

    std::filesystem::path suggestedFrameExportPath() const {
        if (!m_sheetFile.empty()) {
            return m_sheetFile.parent_path() /
                (m_sheetFile.stem().u8string() + "_frame.png");
        }
        return "frame.png";
    }

    bool openSpritesheetDialog(sf::RenderWindow& window) {
#ifdef _WIN32
        std::string error;
        const auto selected = chooseFile(
            window.getNativeHandle(), false, L"Open spritesheet",
            ImageFileFilters, L"png", m_sheetFile, error);
        if (selected) {
            return loadSheet(*selected);
        }
        if (!error.empty()) {
            setStatus(error);
        }
        return false;
#else
        (void)window;
        setStatus("The native spritesheet picker is only available on Windows; "
                  "pass a file path as the first argument instead.");
        return false;
#endif
    }

    bool openImageSequenceDialog(sf::RenderWindow& window) {
#ifdef _WIN32
        std::string error;
        const auto paths = chooseFiles(
            window.getNativeHandle(), L"Select animation frames in order",
            ImageFileFilters, error);
        if (!paths) {
            if (!error.empty()) {
                setStatus(error);
            }
            return false;
        }
        if (paths->empty()) {
            setStatus("Select at least one image for the animation sequence.");
            return false;
        }

        std::vector<sf::Image> images;
        images.reserve(paths->size());
        unsigned int atlasWidth = 0;
        unsigned int atlasHeight = 0;
        for (const auto& path : *paths) {
            sf::Image image;
            if (!image.loadFromFile(path)) {
                setStatus("Could not load animation frame image: " + path.u8string());
                return false;
            }
            const auto size = image.getSize();
            if (size.x == 0 || size.y == 0 ||
                size.y > 16384u - atlasHeight || size.x > 16384u) {
                setStatus("The selected images exceed the supported packed atlas dimensions.");
                return false;
            }
            atlasWidth = std::max(atlasWidth, size.x);
            atlasHeight += size.y;
            images.push_back(std::move(image));
        }

        const std::filesystem::path defaultPath =
            paths->front().parent_path() /
            (paths->front().stem().u8string() + "_animation.png");
        const auto outputPath = chooseFile(
            window.getNativeHandle(), true, L"Save packed animation spritesheet",
            PngFileFilters, L"png", defaultPath, error);
        if (!outputPath) {
            if (!error.empty()) {
                setStatus(error);
            }
            return false;
        }
        sf::Image atlas({atlasWidth, atlasHeight}, sf::Color::Transparent);
        std::vector<win::tools::AnimationFrameData> frames;
        frames.reserve(images.size());
        unsigned int y = 0;
        for (std::size_t index = 0; index < images.size(); ++index) {
            const auto size = images[index].getSize();
            if (!atlas.copy(images[index], {0u, y})) {
                setStatus("Could not pack animation frame " + std::to_string(index) + ".");
                return false;
            }
            win::tools::AnimationFrameData frame;
            frame.name = paths->at(index).stem().u8string();
            frame.rect = sf::IntRect(
                {0, static_cast<int>(y)},
                {static_cast<int>(size.x), static_cast<int>(size.y)});
            frame.duration = m_defaultFrameDuration;
            frames.push_back(std::move(frame));
            y += size.y;
        }
        if (!atlas.saveToFile(*outputPath)) {
            setStatus("Could not save packed animation spritesheet: " +
                      outputPath->u8string());
            return false;
        }
        if (!loadSheet(*outputPath)) {
            return false;
        }
        auto sequenceConfig = m_cutter.getConfig();
        sequenceConfig.mode = win::SpriteSheetCutterConfig::CutMode::Grid;
        sequenceConfig.frameWidth = static_cast<int>(atlasWidth);
        sequenceConfig.frameHeight = static_cast<int>(atlasHeight);
        sequenceConfig.rows = 1;
        sequenceConfig.cols = 1;
        m_cutter.setConfig(sequenceConfig);
        m_animation.cutterConfig = sequenceConfig;
        refreshCutterPreview();
        m_animation.frames = std::move(frames);
        m_animation.clipName = paths->front().stem().u8string();
        copyToBuffer(m_clipName, m_animation.clipName);
        m_selectedFrame = 0;
        m_selectedShape = -1;
        m_showCutterPreview = false;
        m_documentPath.clear();
        syncCurrentClipToProject();
        setStatus("Imported " + std::to_string(images.size()) +
            " image frames into " + outputPath->u8string());
        return true;
#else
        (void)window;
        setStatus("The image-sequence picker is only available on Windows.");
        return false;
#endif
    }

    bool openAnimationDocumentDialog(sf::RenderWindow& window) {
#ifdef _WIN32
        std::string error;
        const auto selected = chooseFile(
            window.getNativeHandle(), false, L"Open animation document",
            AnimationFileFilters, L"wta.json", m_documentPath, error);
        if (selected) {
            return loadAnimationDocument(*selected);
        }
        if (!error.empty()) {
            setStatus(error);
        }
        return false;
#else
        (void)window;
        setStatus("The animation document picker is only available on Windows.");
        return false;
#endif
    }

    bool openProjectDialog(sf::RenderWindow& window) {
#ifdef _WIN32
        std::string error;
        const auto selected = chooseFile(
            window.getNativeHandle(), false, L"Open WinTools project",
            ProjectFileFilters, L"wtproject.json", m_projectPath, error);
        if (selected) {
            return loadProject(*selected);
        }
        if (!error.empty()) {
            setStatus(error);
        }
        return false;
#else
        (void)window;
        setStatus("The project picker is only available on Windows.");
        return false;
#endif
    }

    bool openEntityDialog(sf::RenderWindow& window) {
#ifdef _WIN32
        std::string error;
        const auto selected = chooseFile(
            window.getNativeHandle(), false, L"Open WinTools entity",
            EntityFileFilters, L"wtentity.json", m_entityPath, error);
        if (selected) {
            return loadEntityDocument(*selected);
        }
        if (!error.empty()) {
            setStatus(error);
        }
        return false;
#else
        (void)window;
        setStatus("The entity picker is only available on Windows.");
        return false;
#endif
    }

    bool loadTiledMap(const std::filesystem::path& path) {
        std::string error;
        if (!m_tiledMapWorkspace.load(path, &error)) {
            setStatus("Could not load Tiled map: " + error);
            return false;
        }
        copyToBuffer(m_tiledMapPathInput, path.u8string());
        m_selectedTiledObject = -1;
        setStatus("Tiled map loaded: " + path.u8string());
        return true;
    }

    bool openTiledMapDialog(sf::RenderWindow& window) {
#ifdef _WIN32
        std::string error;
        const auto selected = chooseFile(
            window.getNativeHandle(), false, L"Open Tiled map",
            TiledMapFileFilters, L"tmx", m_tiledMapWorkspace.getPath(), error);
        if (selected) {
            return loadTiledMap(*selected);
        }
        if (!error.empty()) {
            setStatus(error);
        }
        return false;
#else
        (void)window;
        setStatus("The native Tiled map picker is only available on Windows; "
                  "enter a TMX path in the Tiled panel.");
        return false;
#endif
    }

    void saveProjectAs(sf::RenderWindow& window) {
#ifdef _WIN32
        std::string error;
        const auto selected = chooseFile(
            window.getNativeHandle(), true, L"Save WinTools project as",
            ProjectFileFilters, L"wtproject.json", suggestedProjectPath(), error);
        if (selected) {
            saveProject(*selected);
        } else if (!error.empty()) {
            setStatus(error);
        }
#else
        (void)window;
        setStatus("The project save dialog is only available on Windows.");
#endif
    }

    void saveEntityAs(sf::RenderWindow& window) {
#ifdef _WIN32
        std::string error;
        const std::filesystem::path initialPath = m_entityPath.empty()
            ? std::filesystem::path(m_entityDocument.name + ".wtentity.json")
            : m_entityPath;
        const auto selected = chooseFile(
            window.getNativeHandle(), true, L"Save WinTools entity as",
            EntityFileFilters, L"wtentity.json", initialPath, error);
        if (selected) {
            saveEntityDocumentToPath(*selected);
        } else if (!error.empty()) {
            setStatus(error);
        }
#else
        (void)window;
        setStatus("The entity save dialog is only available on Windows.");
#endif
    }

    void saveEntity(sf::RenderWindow& window) {
        if (m_entityPath.empty()) {
            saveEntityAs(window);
        } else {
            saveEntityDocumentToPath(m_entityPath);
        }
    }

    void saveAnimationAs(sf::RenderWindow& window) {
#ifdef _WIN32
        std::string error;
        const auto selected = chooseFile(
            window.getNativeHandle(), true, L"Save animation document as",
            AnimationFileFilters, L"wta.json", suggestedAnimationPath(), error);
        if (selected) {
            saveAnimationMetadata(*selected);
        } else if (!error.empty()) {
            setStatus(error);
        }
#else
        (void)window;
        setStatus("The animation document save dialog is only available on Windows.");
#endif
    }

    void exportFramesDialog(sf::RenderWindow& window) {
        if (m_animation.frames.empty()) {
            setStatus("Cut the spritesheet before exporting frame PNGs.");
            return;
        }
#ifdef _WIN32
        std::string error;
        const auto selected = chooseFile(
            window.getNativeHandle(), true, L"Export frames as PNG",
            PngFileFilters, L"png", suggestedFrameExportPath(), error, false);
        if (!selected) {
            if (!error.empty()) {
                setStatus(error);
            }
            return;
        }

        std::vector<sf::IntRect> rectangles;
        rectangles.reserve(m_animation.frames.size());
        for (const auto& frame : m_animation.frames) {
            rectangles.push_back(frame.rect);
        }
        const sf::Image spritesheet = m_cutter.getTexture().copyToImage();
        std::vector<std::filesystem::path> writtenFiles;
        if (!wintools::exportFramesAsPng(
                spritesheet, rectangles, *selected, &writtenFiles, &error)) {
            std::string message = error;
            if (!writtenFiles.empty()) {
                message += " (" + std::to_string(writtenFiles.size()) +
                           " frame(s) were written before the error.)";
            }
            setStatus(message);
            return;
        }
        setStatus("Exported " + std::to_string(writtenFiles.size()) +
                  " frame PNGs to " + selected->parent_path().u8string() +
                  " using prefix '" + selected->stem().u8string() + "'.");
#else
        (void)window;
        setStatus("The frame export dialog is only available on Windows.");
#endif
    }

    void openPaletteDialog(sf::RenderWindow& window) {
#ifdef _WIN32
        std::string error;
        const auto selected = chooseFile(
            window.getNativeHandle(), false, L"Open palette",
            PaletteFileFilters, L"wtpal.json", m_palettePath, error);
        if (selected) {
            std::string loadError;
            if (m_palette.load(*selected, &loadError)) {
                m_palettePath = *selected;
                m_paletteSourceColors = m_palette.sourceColors;
                copyToBuffer(m_paletteName, m_palette.name);
                rememberCurrentPalette();
                m_palettePreviewDirty = true;
                setStatus("Palette loaded from " + selected->u8string());
            } else {
                setStatus(loadError);
            }
        } else if (!error.empty()) {
            setStatus(error);
        }
#else
        (void)window;
        setStatus("The palette picker is only available on Windows.");
#endif
    }

    void savePaletteAs(sf::RenderWindow& window) {
#ifdef _WIN32
        std::string error;
        const std::filesystem::path initialPath = m_palettePath.empty()
            ? std::filesystem::path("palette.wtpal.json")
            : m_palettePath;
        const auto selected = chooseFile(
            window.getNativeHandle(), true, L"Save palette as",
            PaletteFileFilters, L"wtpal.json", initialPath, error);
        if (selected) {
            savePalette(*selected);
        } else if (!error.empty()) {
            setStatus(error);
        }
#else
        (void)window;
        setStatus("The palette save dialog is only available on Windows.");
#endif
    }

    void extractImagePalette() {
        if (m_sheetFile.empty()) {
            setStatus("Open a sprite sheet before extracting its colors.");
            return;
        }
        const sf::Image image = m_cutter.getTexture().copyToImage();
        std::vector<sf::Color> colors;
        std::unordered_set<std::uint32_t> seen;
        const sf::Vector2u imageSize = image.getSize();
        for (unsigned int y = 0; y < imageSize.y; ++y) {
            for (unsigned int x = 0; x < imageSize.x; ++x) {
                const sf::Color color = image.getPixel({x, y});
                const std::uint32_t key =
                    (static_cast<std::uint32_t>(color.r) << 24) |
                    (static_cast<std::uint32_t>(color.g) << 16) |
                    (static_cast<std::uint32_t>(color.b) << 8) |
                    static_cast<std::uint32_t>(color.a);
                if (seen.insert(key).second) {
                    colors.push_back(color);
                    if (colors.size() == win::tools::PaletteAsset::MaxColors) {
                        break;
                    }
                }
            }
            if (colors.size() == win::tools::PaletteAsset::MaxColors) {
                break;
            }
        }
        if (colors.empty()) {
            setStatus("No colors could be extracted from this image.");
            return;
        }
        m_paletteSourceColors = colors;
        m_defaultPaletteColors = colors;
        m_palette.colors = std::move(colors);
        m_palette.sourceColors = m_paletteSourceColors;
        m_palette.name = m_sheetFile.stem().u8string() + " default";
        copyToBuffer(m_paletteName, m_palette.name);
        rememberCurrentPalette();
        m_paletteIndex = 0;
        m_paletteSwapIndex = -1;
        m_palettePreviewDirty = true;
        setStatus("Extracted " + std::to_string(m_palette.colors.size()) +
                  " image colors (up to 256 unique colors).");
    }

    void swapSelectedPaletteColors() {
        if (m_paletteSwapIndex < 0 ||
            m_paletteSwapIndex >= static_cast<int>(m_palette.colors.size()) ||
            m_paletteIndex == m_paletteSwapIndex) {
            setStatus("Choose two different palette colors to swap.");
            return;
        }
        std::swap(
            m_palette.colors[static_cast<std::size_t>(m_paletteIndex)],
            m_palette.colors[static_cast<std::size_t>(m_paletteSwapIndex)]);
        m_palettePreviewDirty = true;
        setStatus("Palette entries swapped.");
        m_paletteSwapIndex = -1;
    }

    void rememberCurrentPalette() {
        m_palette.name = m_paletteName.data();
        m_palette.sourceColors = m_paletteSourceColors;
        const auto existing = std::find_if(m_palettes.begin(), m_palettes.end(),
            [&](const auto& palette) { return palette.name == m_palette.name; });
        if (existing == m_palettes.end()) {
            m_palettes.push_back(m_palette);
            m_activePalette = static_cast<int>(m_palettes.size()) - 1;
        } else {
            *existing = m_palette;
            m_activePalette = static_cast<int>(std::distance(m_palettes.begin(), existing));
        }
    }

    void selectPalette(std::size_t index) {
        if (index >= m_palettes.size()) {
            return;
        }
        m_palette = m_palettes[index];
        m_activePalette = static_cast<int>(index);
        m_paletteSourceColors = m_palette.sourceColors;
        copyToBuffer(m_paletteName, m_palette.name);
        m_paletteIndex = std::clamp(m_paletteIndex, 0,
            static_cast<int>(m_palette.colors.size()) - 1);
        m_palettePreviewDirty = true;
        m_paletteSwapIndex = -1;
    }

    void chooseBackgroundImage(sf::RenderWindow& window) {
#ifdef _WIN32
        std::string error;
        const auto selected = chooseFile(
            window.getNativeHandle(), false, L"Open background image",
            ImageFileFilters, L"png", m_backgroundPath, error);
        if (!selected) {
            if (!error.empty()) {
                setStatus(error);
            }
            return;
        }
        sf::Texture texture;
        if (!texture.loadFromFile(*selected)) {
            setStatus("Could not load background image: " + selected->u8string());
            return;
        }
        m_backgroundTexture = std::move(texture);
        m_backgroundPath = *selected;
        m_backgroundMode = BackgroundMode::Image;
        setStatus("Background image loaded: " + selected->u8string());
#else
        (void)window;
        setStatus("The background image picker is only available on Windows.");
#endif
    }

    void chooseCustomIcon(sf::RenderWindow& window, std::size_t index) {
#ifdef _WIN32
        std::string error;
        const std::filesystem::path initialPath = m_customIcons[index].path;
        const auto selected = chooseFile(
            window.getNativeHandle(), false, L"Choose a custom PNG icon",
            PngFileFilters, L"png", initialPath, error);
        if (!selected) {
            if (!error.empty()) {
                setStatus(error);
            }
            return;
        }
        sf::Texture texture;
        if (!texture.loadFromFile(*selected)) {
            setStatus("Could not load icon image: " + selected->u8string());
            return;
        }
        m_customIcons[index].texture = std::move(texture);
        m_customIcons[index].path = *selected;
        m_customIcons[index].loaded = true;
        savePreferences();
        setStatus(m_customIcons[index].label + " icon updated.");
#else
        (void)window;
        (void)index;
        setStatus("The icon file picker is only available on Windows.");
#endif
    }

    void renderBackgroundPanel(sf::RenderWindow& window) {
        static constexpr const char* modes[] = {"Solid color", "Grid", "Image"};
        int mode = static_cast<int>(m_backgroundMode);
        if (ImGui::Combo("Preview background", &mode, modes, 3)) {
            m_backgroundMode = static_cast<BackgroundMode>(mode);
        }
        float background[4];
        toFloatColor(m_backgroundColor, background);
        if (ImGui::ColorEdit4("Background color", background)) {
            m_backgroundColor = toColor(background);
        }
        ImGui::InputFloat("Grid size (px)", &m_gridSize, 1.f, 4.f, "%.0f");
        m_gridSize = std::clamp(m_gridSize, 1.f, 256.f);
        if (m_backgroundMode == BackgroundMode::Grid) {
            ImGui::TextDisabled("The grid is drawn behind the current animation frame.");
        }
        if (ImGui::Button("Choose background image...")) {
            chooseBackgroundImage(window);
        }
        if (!m_backgroundPath.empty()) {
            ImGui::TextWrapped("%s", m_backgroundPath.filename().u8string().c_str());
        }
    }

    void renderIconPanel(sf::RenderWindow& window) {
        ImGui::TextWrapped(
            "Replace the four toolbar icons with your own PNG images. "
            "These are local UI assets, not an extension/plugin format.");
        for (std::size_t index = 0; index < m_customIcons.size(); ++index) {
            CustomIcon& icon = m_customIcons[index];
            ImGui::PushID(static_cast<int>(index));
            if (icon.loaded) {
                ImGui::Image(icon.texture, sf::Vector2f(24.f, 24.f));
                ImGui::SameLine();
            }
            if (ImGui::Button(("Choose " + icon.label + " icon...").c_str())) {
                chooseCustomIcon(window, index);
            }
            if (!icon.path.empty()) {
                ImGui::SameLine();
                ImGui::TextDisabled("%s", icon.path.filename().u8string().c_str());
            }
            ImGui::PopID();
        }
    }

    void refreshPalettePreview() {
        if (!m_palettePreviewDirty) {
            return;
        }
        m_palettePreviewDirty = false;
        m_palettePreviewReady = false;
        if (m_cutter.getTexture().getSize().x == 0 ||
            m_cutter.getTexture().getSize().y == 0) {
            return;
        }
        sf::Image preview = m_cutter.getTexture().copyToImage();
        std::string error;
        if (!m_palette.applyToImage(preview, &error)) {
            setStatus(error);
            return;
        }
        m_palettePreviewReady = m_palettePreviewTexture.loadFromImage(preview);
        if (!m_palettePreviewReady) {
            setStatus("Could not create the palette preview texture.");
        }
    }

    bool loadSheet(const std::filesystem::path& path, bool preserveDocumentFrames = false) {
        if (path.empty()) {
            setStatus("Choose a spritesheet first.");
            return false;
        }
        sf::Texture texture;
        if (!texture.loadFromFile(path) || !m_cutter.loadFromTexture(texture)) {
            setStatus("Could not open spritesheet: " + path.u8string());
            return false;
        }
        const std::string pathUtf8 = path.u8string();
        const bool changedSheet = m_animation.spriteSheet != pathUtf8;
        if (changedSheet && !preserveDocumentFrames && !m_cutterConfigured) {
            auto config = m_cutter.getConfig();
            const sf::Vector2u size = m_cutter.getTexture().getSize();
            config.frameWidth = static_cast<int>(std::max(1u, size.x));
            config.frameHeight = static_cast<int>(std::max(1u, size.y));
            config.rows = 1;
            config.cols = 1;
            m_cutter.setConfig(config);
            m_animation.cutterConfig = config;
            refreshCutterPreview();
        }
        if (changedSheet && !preserveDocumentFrames) {
            m_animation.frames.clear();
            m_animation.tags.clear();
            updateTagBuffer();
            m_selectedFrame = -1;
            m_selectedShape = -1;
            m_animation.clipName = path.stem().u8string();
            copyToBuffer(m_clipName, m_animation.clipName);
            m_documentPath.clear();
        }
        if (changedSheet || m_cutterJsonPath.empty()) {
            m_cutterJsonPath = path.parent_path() /
                (path.stem().u8string() + ".cut.json");
        }
        m_sheetFile = path;
        m_animation.spriteSheet = pathUtf8;
        if (changedSheet) {
            extractImagePalette();
        }
        refreshCutterPreview();
        m_showCutterPreview = true;
        m_previewZoom = 1.f;
        m_previewPan = ImVec2(0.f, 0.f);
        m_palettePreviewDirty = true;
        m_homeScreen = false;
        if (changedSheet) {
            m_projectPath.clear();
        }
        syncCurrentClipToProject();
        rememberRecent(path, "image");
        setStatus("Spritesheet loaded: " + pathUtf8);
        return true;
    }

    void renderToolbar(sf::RenderWindow& window) {
        if (ImGui::Button("Home")) {
            showHomeScreen();
        }
        ImGui::SameLine();
        if (customToolbarButton(0, "Open sprite sheet")) {
            openSpritesheetDialog(window);
        }
        ImGui::SameLine();
        if (customToolbarButton(1, "Cut frames")) {
            cutSpritesheet();
        }
        ImGui::SameLine();
        if (customToolbarButton(2, "Export frames")) {
            exportFramesDialog(window);
        }
        ImGui::SameLine();
        if (customToolbarButton(3, "Save")) {
            saveAnimation(window);
        }
        ImGui::Separator();
    }

    bool customToolbarButton(std::size_t index, const char* label) {
        const CustomIcon& icon = m_customIcons[index];
        if (icon.loaded) {
            ImGui::Image(icon.texture, sf::Vector2f(18.f, 18.f));
            ImGui::SameLine();
        }
        return ImGui::Button(label);
    }

    void renderToolPanels(sf::RenderWindow& window) {
        const float availableHeight = ImGui::GetContentRegionAvail().y;
        const float animationHeight = std::clamp(availableHeight * 0.58f, 220.f, 340.f);
        ImGui::BeginChild("animation-panel", ImVec2(0.f, animationHeight), true);
        if (ImGui::CollapsingHeader("Animation", ImGuiTreeNodeFlags_DefaultOpen)) {
            renderAnimationPanel(window);
        }
        ImGui::EndChild();
        ImGui::Spacing();
        std::array<const char*, 9> panelNames{};
        for (std::size_t index = 0; index < m_toolPanels.size(); ++index) {
            panelNames[index] = m_toolPanels[index].name.c_str();
        }
        const int panelCount = static_cast<int>(m_toolPanels.size()) +
            static_cast<int>(m_propertiesInToolsPanel);
        if (m_propertiesInToolsPanel) {
            panelNames.back() = "Properties";
        }
        m_selectedToolPanel = std::clamp(m_selectedToolPanel, 0, panelCount - 1);
        ImGui::TextDisabled("Tool panel");
        ImGui::SetNextItemWidth(-1.f);
        ImGui::Combo("##tool-panel", &m_selectedToolPanel,
                     panelNames.data(), panelCount);
        ImGui::Separator();
        if (m_propertiesInToolsPanel &&
            m_selectedToolPanel == static_cast<int>(m_toolPanels.size())) {
            renderFrameProperties();
        } else {
            m_toolPanels[static_cast<std::size_t>(m_selectedToolPanel)].render(window);
        }
    }

    void syncCurrentClipToProject() {
        if (m_activeClip >= 0 &&
            m_activeClip < static_cast<int>(m_project.clips.size())) {
            readTagBuffer();
            m_animation.clipName = m_clipName.data();
            m_project.clips[static_cast<std::size_t>(m_activeClip)] = m_animation;
        }
        m_project.palettes = m_palettes;
    }

    bool loadProject(const std::filesystem::path& projectPath) {
        win::tools::AnimationProject project;
        std::string error;
        if (!project.load(projectPath, &error)) {
            setStatus(error);
            return false;
        }
        for (auto& clip : project.clips) {
            if (!clip.spriteSheet.empty()) {
                auto sheetPath = std::filesystem::u8path(clip.spriteSheet);
                if (sheetPath.is_relative()) {
                    sheetPath = projectPath.parent_path() / sheetPath;
                }
                clip.spriteSheet = sheetPath.u8string();
            }
        }
        if (!project.clips.empty() && !project.clips.front().spriteSheet.empty()) {
            if (!loadSheet(
                    std::filesystem::u8path(project.clips.front().spriteSheet), true)) {
                return false;
            }
        } else {
            m_cutter = win::SpriteSheetCutter{};
            m_sheetFile.clear();
            m_previewCutFrames.clear();
        }
        m_project = std::move(project);
        m_projectPath = projectPath;
        m_documentPath.clear();
        m_activeClip = 0;
        m_palettes = m_project.palettes;
        if (m_project.clips.empty()) {
            m_animation = win::tools::AnimationDocument{};
            m_selectedFrame = -1;
            m_cutterConfigured = false;
        } else {
            m_animation = m_project.clips.front();
            m_cutter.setConfig(m_animation.cutterConfig);
            refreshCutterPreview();
            m_cutMode = std::clamp(static_cast<int>(m_animation.cutterConfig.mode), 0, 4);
            m_selectedFrame = m_animation.frames.empty() ? -1 : 0;
            m_defaultFrameDuration = m_animation.frames.empty()
                ? 1.f / 12.f : m_animation.frames.front().duration;
            m_cutterConfigured = true;
        }
        copyToBuffer(m_clipName, m_animation.clipName);
        updateTagBuffer();
        if (!m_palettes.empty()) {
            selectPalette(0);
        }
        m_selectedShape = -1;
        m_playing = false;
        m_homeScreen = false;
        rememberRecent(projectPath, "project");
        setStatus("Animation project loaded: " + projectPath.u8string());
        return true;
    }

    bool loadEntityDocument(const std::filesystem::path& entityPath) {
        win::tools::EntityDocument entity;
        std::string error;
        if (!entity.load(entityPath, &error)) {
            setStatus(error);
            return false;
        }

        std::filesystem::path linkedProjectPath;
        if (!entity.animationProject.empty()) {
            linkedProjectPath = std::filesystem::u8path(entity.animationProject);
            if (linkedProjectPath.is_relative()) {
                linkedProjectPath = entityPath.parent_path() / linkedProjectPath;
            }
            if (!loadProject(linkedProjectPath)) {
                return false;
            }
        }

        m_entityDocument = std::move(entity);
        m_entityPath = entityPath;
        m_entityProjectPath = linkedProjectPath;
        copyToBuffer(m_entityName, m_entityDocument.name);
        m_homeScreen = false;

        if (!m_entityDocument.defaultClip.empty()) {
            const auto clip = std::find_if(
                m_project.clips.begin(), m_project.clips.end(),
                [&](const auto& candidate) {
                    return candidate.clipName == m_entityDocument.defaultClip;
                });
            if (clip == m_project.clips.end()) {
                setStatus("Entity loaded, but its default clip was not found: " +
                          m_entityDocument.defaultClip);
            } else {
                selectAnimationClip(static_cast<int>(
                    std::distance(m_project.clips.begin(), clip)));
                setStatus("Entity loaded: " + entityPath.u8string());
            }
        } else {
            setStatus("Entity loaded: " + entityPath.u8string());
        }
        rememberRecent(entityPath, "entity");
        return true;
    }

    void saveEntityDocumentToPath(const std::filesystem::path& entityPath) {
        m_entityDocument.name = m_entityName.data();
        m_entityDocument.animationProject.clear();
        if (!m_entityProjectPath.empty()) {
            std::filesystem::path projectReference = m_entityProjectPath;
            std::error_code pathError;
            const auto entityDirectory = std::filesystem::absolute(
                entityPath.parent_path().empty()
                    ? std::filesystem::path(".") : entityPath.parent_path(),
                pathError);
            if (!pathError) {
                const auto absoluteProjectPath =
                    std::filesystem::absolute(m_entityProjectPath, pathError);
                if (!pathError) {
                    const auto relativeProjectPath =
                        absoluteProjectPath.lexically_relative(entityDirectory);
                    if (!relativeProjectPath.empty()) {
                        projectReference = relativeProjectPath;
                    }
                }
            }
            m_entityDocument.animationProject = projectReference.u8string();
        } else {
            m_entityDocument.defaultClip.clear();
        }

        std::string error;
        if (!m_entityDocument.save(entityPath, &error)) {
            setStatus(error);
            return;
        }
        m_entityPath = entityPath;
        rememberRecent(entityPath, "entity");
        setStatus("Entity saved: " + entityPath.u8string());
    }

    void linkCurrentProjectToEntity() {
        if (m_projectPath.empty()) {
            setStatus("Save the animation project before linking it to this entity.");
            return;
        }
        m_entityProjectPath = m_projectPath;
        m_entityDocument.defaultClip = m_animation.clipName;
        setStatus("Entity now references the current animation project.");
    }

    void openEntityProject() {
        if (m_entityProjectPath.empty()) {
            setStatus("This entity does not reference an animation project.");
            return;
        }
        if (!loadProject(m_entityProjectPath)) {
            return;
        }
        const auto clip = std::find_if(
            m_project.clips.begin(), m_project.clips.end(),
            [&](const auto& candidate) {
                return candidate.clipName == m_entityDocument.defaultClip;
            });
        if (clip != m_project.clips.end()) {
            selectAnimationClip(static_cast<int>(
                std::distance(m_project.clips.begin(), clip)));
        }
        setStatus("Entity animation project loaded.");
    }

    void saveProject(const std::filesystem::path& projectPath) {
        syncCurrentClipToProject();
        if (!projectPath.stem().empty()) {
            m_project.name = projectPath.stem().u8string();
        }
        std::string error;
        if (!m_project.save(projectPath, &error)) {
            setStatus(error);
            return;
        }
        m_projectPath = projectPath;
        rememberRecent(projectPath, "project");
        setStatus("Animation project saved: " + projectPath.u8string());
    }

    void addAnimationClip() {
        syncCurrentClipToProject();
        win::tools::AnimationDocument clip;
        clip.spriteSheet = m_animation.spriteSheet;
        clip.cutterConfig = m_animation.cutterConfig;
        const std::string baseName = m_animation.clipName.empty()
            ? "animation" : m_animation.clipName;
        clip.clipName = baseName + "_" +
            std::to_string(m_project.clips.size() + 1);
        while (std::any_of(m_project.clips.begin(), m_project.clips.end(),
            [&](const auto& existing) { return existing.clipName == clip.clipName; })) {
            clip.clipName += "_";
        }
        m_project.clips.push_back(clip);
        m_activeClip = static_cast<int>(m_project.clips.size()) - 1;
        m_animation = std::move(clip);
        copyToBuffer(m_clipName, m_animation.clipName);
        updateTagBuffer();
        m_selectedFrame = -1;
        m_selectedShape = -1;
        m_playing = false;
        m_showCutterPreview = true;
    }

    void selectAnimationClip(int index) {
        if (index < 0 || index >= static_cast<int>(m_project.clips.size()) ||
            index == m_activeClip) {
            return;
        }
        syncCurrentClipToProject();
        const auto clip = m_project.clips[static_cast<std::size_t>(index)];
        if (!clip.spriteSheet.empty()) {
            auto sheetPath = std::filesystem::u8path(clip.spriteSheet);
            const auto activeProjectPath = m_projectPath;
            if (sheetPath.is_relative() && !m_projectPath.empty()) {
                sheetPath = m_projectPath.parent_path() / sheetPath;
            }
            if (!loadSheet(sheetPath, true)) {
                return;
            }
            m_projectPath = activeProjectPath;
        }
        m_activeClip = index;
        m_animation = clip;
        m_cutter.setConfig(m_animation.cutterConfig);
        refreshCutterPreview();
        m_cutMode = std::clamp(static_cast<int>(m_animation.cutterConfig.mode), 0, 4);
        m_selectedFrame = m_animation.frames.empty() ? -1 : 0;
        m_selectedShape = -1;
        m_playing = false;
        m_playbackElapsed = 0.f;
        m_showCutterPreview = m_animation.frames.empty();
        copyToBuffer(m_clipName, m_animation.clipName);
        updateTagBuffer();
        if (!m_palettes.empty()) {
            selectPalette(0);
        }
    }

    bool loadAnimationDocument(const std::filesystem::path& documentPath) {
        std::string error;
        win::tools::AnimationDocument document;
        if (!document.load(documentPath, &error)) {
            setStatus(error);
            return false;
        }

        std::filesystem::path sheetPath;
        if (!document.spriteSheet.empty()) {
            sheetPath = std::filesystem::u8path(document.spriteSheet);
            if (sheetPath.is_relative()) {
                sheetPath = documentPath.parent_path() / sheetPath;
            }
            if (!loadSheet(sheetPath, true)) {
                return false;
            }
            document.spriteSheet = sheetPath.u8string();
        } else {
            m_cutter = win::SpriteSheetCutter{};
            m_sheetFile.clear();
            m_palettePreviewDirty = true;
        }

        m_animation = std::move(document);
        m_documentPath = documentPath;
        m_projectPath.clear();
        m_project = win::tools::AnimationProject{};
        m_project.name = m_animation.clipName;
        m_project.clips.push_back(m_animation);
        m_activeClip = 0;
        m_project.palettes = m_palettes;
        copyToBuffer(m_clipName, m_animation.clipName);
        updateTagBuffer();
        m_cutter.setConfig(m_animation.cutterConfig);
        refreshCutterPreview();
        m_cutterConfigured = true;
        m_cutMode = std::clamp(static_cast<int>(m_animation.cutterConfig.mode), 0, 4);
        m_defaultFrameDuration = m_animation.frames.empty()
            ? 1.f / 12.f
            : m_animation.frames.front().duration;
        m_selectedFrame = m_animation.frames.empty() ? -1 : 0;
        m_selectedShape = -1;
        m_showCutterPreview = m_animation.frames.empty();
        m_homeScreen = false;
        m_playing = false;
        rememberRecent(documentPath, "animation");
        setStatus("Animation document loaded: " + documentPath.u8string());
        return true;
    }

    void saveAnimationMetadata(const std::filesystem::path& documentPath) {
        m_animation.clipName = m_clipName.data();
        readTagBuffer();
        if (!m_sheetFile.empty()) {
            m_animation.spriteSheet = m_sheetFile.u8string();
        }
        std::string error;
        if (m_animation.save(documentPath, &error)) {
            m_documentPath = documentPath;
            syncCurrentClipToProject();
            rememberRecent(documentPath, "animation");
            setStatus("Animation document saved: " + documentPath.u8string());
        } else {
            setStatus(error);
        }
    }

    void saveAnimation(sf::RenderWindow& window) {
        if (m_documentPath.empty()) {
            saveAnimationAs(window);
        } else {
            saveAnimationMetadata(m_documentPath);
        }
    }

    void cutSpritesheet() {
        if (m_sheetFile.empty()) {
            setStatus("Open a spritesheet before cutting frames.");
            return;
        }
        auto config = m_cutter.getConfig();
        config.mode = static_cast<win::SpriteSheetCutterConfig::CutMode>(m_cutMode);
        config.frameWidth = std::max(1, config.frameWidth);
        config.frameHeight = std::max(1, config.frameHeight);
        config.rows = std::max(1, config.rows);
        config.cols = std::max(1, config.cols);
        m_cutter.setConfig(config);
        m_cutter.cut();
        m_animation.cutterConfig = config;
        m_previewCutFrames = m_cutter.getFrames();
        m_animation.setFramesFromCutter(
            m_cutter.getFrames(), std::max(0.001f, m_defaultFrameDuration));
        for (auto& frame : m_animation.frames) {
            frame.pivot = {0.5f, 1.f};
        }
        m_selectedFrame = m_animation.frames.empty() ? -1 : 0;
        m_selectedShape = -1;
        m_playbackElapsed = 0.f;
        if (m_animation.frames.empty()) {
            setStatus("The cutter found no frames. Check the cut mode, dimensions and alpha option.");
        } else {
            setStatus(std::to_string(m_animation.frames.size()) + " frames cut.");
        }
    }

    void renderAnimationPanel(sf::RenderWindow& window) {
        ImGui::TextUnformatted("Project animations");
        ImGui::TextWrapped("%s",
            m_projectPath.empty() ? m_project.name.c_str()
                                  : m_projectPath.filename().u8string().c_str());
        if (ImGui::Button("New clip", ImVec2(-1.f, 0.f))) {
            addAnimationClip();
        }
        if (ImGui::Button("Save project", ImVec2(-1.f, 0.f))) {
            if (m_projectPath.empty()) {
                saveProjectAs(window);
            } else {
                saveProject(m_projectPath);
            }
        }
        if (ImGui::Button("Save project as...", ImVec2(-1.f, 0.f))) {
            saveProjectAs(window);
        }
        if (ImGui::Button("Open project...", ImVec2(-1.f, 0.f))) {
            openProjectDialog(window);
        }
        ImGui::Separator();
        ImGui::Text("Clips: %d", static_cast<int>(m_project.clips.size()));
        for (std::size_t index = 0; index < m_project.clips.size(); ++index) {
            ImGui::PushID(static_cast<int>(index));
            const auto& clip = m_project.clips[index];
            const std::string label = clip.clipName + "  (" +
                std::to_string(clip.frames.size()) + " frames)";
            const float clipItemWidth = ImGui::GetContentRegionAvail().x;
            if (ImGui::Selectable(
                    label.c_str(), m_activeClip == static_cast<int>(index),
                    ImGuiSelectableFlags_None,
                    ImVec2(clipItemWidth, ImGui::GetTextLineHeightWithSpacing()))) {
                selectAnimationClip(static_cast<int>(index));
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", clip.clipName.c_str());
            }
            if (!clip.tags.empty() && ImGui::IsItemHovered()) {
                std::string tags;
                for (const auto& tag : clip.tags) {
                    if (!tags.empty()) {
                        tags += ", ";
                    }
                    tags += tag;
                }
                ImGui::SetTooltip("Tags: %s", tags.c_str());
            }
            ImGui::PopID();
        }
        ImGui::Separator();
        ImGui::Checkbox("Onion skin", &m_onionSkin);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(100.f);
        ImGui::SliderFloat("Opacity", &m_onionSkinOpacity, 0.05f, 0.5f, "%.2f");
        ImGui::TextWrapped("Clip tags are labels; frames remain separate per clip.");
    }

    void renderSettingsPanel(sf::RenderWindow&) {
        ImGui::TextUnformatted("Workspace settings");
        ImGui::Checkbox("Show origin axes", &m_showAxes);
        ImGui::Checkbox("Show pixel grid", &m_showGrid);
        ImGui::TextUnformatted("Origin X (%)");
        ImGui::SetNextItemWidth(-1.f);
        ImGui::SliderInt("##origin-x", &m_originXPercent, 0, 100);
        ImGui::TextUnformatted("Ground line from bottom (px)");
        ImGui::SetNextItemWidth(-1.f);
        ImGui::SliderInt("##ground-line", &m_baselineOffset, 0, 512);
        float axisColor[4];
        toFloatColor(m_axisColor, axisColor);
        if (ImGui::ColorEdit4("##axis-color", axisColor,
                              ImGuiColorEditFlags_NoInputs |
                                  ImGuiColorEditFlags_NoLabel)) {
            m_axisColor = toColor(axisColor);
        }
        ImGui::SameLine();
        ImGui::TextUnformatted("Axis color");
        float baselineColor[4];
        toFloatColor(m_baselineColor, baselineColor);
        if (ImGui::ColorEdit4("##ground-line-color", baselineColor,
                              ImGuiColorEditFlags_NoInputs |
                                  ImGuiColorEditFlags_NoLabel)) {
            m_baselineColor = toColor(baselineColor);
        }
        ImGui::SameLine();
        ImGui::TextUnformatted("Ground line color");
        ImGui::Separator();
        ImGui::TextWrapped(
            "Frames use their pivot as a shared origin while playing, so clips "
            "with different rectangles stay aligned to the same ground line.");
        ImGui::TextWrapped(
            "Palette remapping is prepared by copying the SFML texture to an "
            "sf::Image, remapping pixels, then uploading one cached preview texture.");
    }

    void renderEntityPanel(sf::RenderWindow& window) {
        ImGui::TextUnformatted("Entity document");
        ImGui::TextDisabled("%s", m_entityPath.empty()
            ? "Not saved yet" : m_entityPath.filename().u8string().c_str());
        ImGui::TextUnformatted("Entity name");
        ImGui::SetNextItemWidth(-1.f);
        ImGui::InputText("##entity-name", m_entityName.data(), m_entityName.size());
        if (ImGui::Button("Open entity...", ImVec2(-1.f, 0.f))) {
            openEntityDialog(window);
        }
        if (ImGui::Button("Save entity", ImVec2(-1.f, 0.f))) {
            saveEntity(window);
        }
        if (ImGui::Button("Save entity as...", ImVec2(-1.f, 0.f))) {
            saveEntityAs(window);
        }
        ImGui::Separator();
        ImGui::TextUnformatted("Animation project");
        if (m_entityProjectPath.empty()) {
            ImGui::TextDisabled("No project linked");
        } else {
            const std::string projectName = m_entityProjectPath.filename().u8string();
            ImGui::TextWrapped("%s", projectName.c_str());
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", m_entityProjectPath.u8string().c_str());
            }
        }
        if (ImGui::Button("Use current project", ImVec2(-1.f, 0.f))) {
            linkCurrentProjectToEntity();
        }
        if (!m_entityProjectPath.empty() && m_entityProjectPath != m_projectPath) {
            if (ImGui::Button("Open linked project", ImVec2(-1.f, 0.f))) {
                openEntityProject();
            }
            ImGui::TextWrapped(
                "The linked project is not currently active. Open it before changing "
                "the default animation.");
        } else if (!m_entityProjectPath.empty()) {
            const char* currentDefault = m_entityDocument.defaultClip.empty()
                ? "None" : m_entityDocument.defaultClip.c_str();
            if (ImGui::BeginCombo("Default animation", currentDefault)) {
                const bool noneSelected = m_entityDocument.defaultClip.empty();
                if (ImGui::Selectable("None", noneSelected)) {
                    m_entityDocument.defaultClip.clear();
                }
                for (const auto& clip : m_project.clips) {
                    const bool selected =
                        m_entityDocument.defaultClip == clip.clipName;
                    if (ImGui::Selectable(clip.clipName.c_str(), selected)) {
                        m_entityDocument.defaultClip = clip.clipName;
                    }
                    if (selected) {
                        ImGui::SetItemDefaultFocus();
                    }
                }
                ImGui::EndCombo();
            }
        } else {
            ImGui::TextWrapped(
                "Entity documents reference an existing project and one of its "
                "named clips; frame data is not copied.");
        }
    }

    void renderTiledMapPanel(sf::RenderWindow& window) {
        ImGui::TextUnformatted("Tiled map workspace");
        ImGui::TextDisabled("TMX source of truth; runtime entities use MapLoader's reserved object layer.");
        ImGui::InputText("TMX path", m_tiledMapPathInput.data(),
                         m_tiledMapPathInput.size());
        if (ImGui::Button("Load path", ImVec2(-1.f, 0.f))) {
            loadTiledMap(std::filesystem::u8path(m_tiledMapPathInput.data()));
        }
#ifdef _WIN32
        if (ImGui::Button("Browse for TMX...", ImVec2(-1.f, 0.f))) {
            openTiledMapDialog(window);
        }
#endif

        if (!m_tiledMapWorkspace.isLoaded()) {
            ImGui::TextWrapped("Load a .tmx file to inspect its objects and stage runtime entity placements.");
            return;
        }

        const auto& map = m_tiledMapWorkspace.getMap();
        const sf::Vector2f mapSize = map.getMapSize();
        const sf::Vector2u tileSize = map.getTileSize();
        ImGui::Separator();
        ImGui::TextWrapped("%s", m_tiledMapWorkspace.getPath().u8string().c_str());
        ImGui::Text("Map: %.0f x %.0f px; tile: %u x %u; objects: %u",
                    mapSize.x, mapSize.y, tileSize.x, tileSize.y,
                    static_cast<unsigned int>(map.getObjects().size()));
        ImGui::TextDisabled("Click an existing map object to copy its position into the placement fields.");
        ImGui::BeginChild("tiled-map-object-list", ImVec2(0.f, 125.f), true);
        const auto& objects = map.getObjects();
        for (std::size_t index = 0; index < objects.size(); ++index) {
            const win::MapObject& object = objects[index];
            const std::string label = object.name + " [" + object.type + "]  (" +
                std::to_string(static_cast<int>(object.position.x)) + ", " +
                std::to_string(static_cast<int>(object.position.y)) + ")";
            ImGui::PushID(static_cast<int>(index));
            if (ImGui::Selectable(label.c_str(),
                                  m_selectedTiledObject == static_cast<int>(index))) {
                m_selectedTiledObject = static_cast<int>(index);
                m_tiledEntityPosition = object.position;
                const std::string entityType =
                    object.getProperty(win::TiledRuntimeObjects::EntityTypeProperty);
                if (!entityType.empty()) {
                    copyToBuffer(m_tiledEntityType, entityType);
                    copyToBuffer(m_tiledEntityName,
                                 object.name.empty() ? entityType : object.name);
                }
            }
            ImGui::PopID();
        }
        ImGui::EndChild();

        ImGui::Separator();
        ImGui::TextUnformatted("Stage runtime entity");
        ImGui::InputText("Name", m_tiledEntityName.data(), m_tiledEntityName.size());
        ImGui::InputText("Entity type", m_tiledEntityType.data(), m_tiledEntityType.size());
        ImGui::InputFloat("Map-local X", &m_tiledEntityPosition.x, 1.f, 16.f, "%.2f");
        ImGui::InputFloat("Map-local Y", &m_tiledEntityPosition.y, 1.f, 16.f, "%.2f");
        if (ImGui::Button("Add entity", ImVec2(-1.f, 0.f))) {
            std::string error;
            if (m_tiledMapWorkspace.addEntity(
                    m_tiledEntityName.data(), m_tiledEntityType.data(),
                    m_tiledEntityPosition, &error)) {
                setStatus("Staged runtime entity: " +
                          std::string(m_tiledEntityName.data()));
            } else {
                setStatus("Could not add runtime entity: " + error);
            }
        }
        const auto& runtimeEntities = m_tiledMapWorkspace.getRuntimeEntities();
        ImGui::Text("Staged runtime entities: %u",
                    static_cast<unsigned int>(runtimeEntities.size()));
        if (ImGui::Button("Save runtime entities to TMX", ImVec2(-1.f, 0.f))) {
            std::string error;
            if (m_tiledMapWorkspace.save(&error)) {
                setStatus("Saved runtime entities to " +
                          m_tiledMapWorkspace.getPath().u8string());
            } else {
                setStatus("Could not save Tiled map: " + error);
            }
        }
    }

    void renderAssetPanel(sf::RenderWindow& window) {
        ImGui::TextUnformatted("Spritesheet");
        if (m_sheetFile.empty()) {
            ImGui::TextWrapped("No spritesheet loaded. Use Open spritesheet to browse.");
        } else {
            const std::string fileName = m_sheetFile.filename().u8string();
            ImGui::Text("Loaded: %s", fileName.c_str());
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", m_animation.spriteSheet.c_str());
            }
        }
        ImGui::Separator();
        ImGui::TextUnformatted("Animation document");
        const std::string documentName = m_documentPath.empty()
            ? "Not saved yet"
            : m_documentPath.filename().u8string();
        ImGui::TextWrapped("%s", documentName.c_str());
        ImGui::TextUnformatted("Clip name");
        ImGui::SetNextItemWidth(-1.f);
        ImGui::InputText("##clip-name", m_clipName.data(), m_clipName.size());
        ImGui::TextUnformatted("Animation tags");
        ImGui::SetNextItemWidth(-1.f);
        ImGui::InputText("##animation-tags", m_animationTagsText.data(),
                         m_animationTagsText.size());
        ImGui::TextDisabled("Comma-separated, for example: jump, hit, recovery");
        readTagBuffer();
        if (ImGui::Button("Open document...")) {
            openAnimationDocumentDialog(window);
        }
        ImGui::SameLine();
        if (ImGui::Button("Save")) {
            saveAnimation(window);
        }
        ImGui::SameLine();
        if (ImGui::Button("Save As...")) {
            saveAnimationAs(window);
        }
    }

    void importCutterJsonDialog(sf::RenderWindow& window) {
#ifdef _WIN32
        std::string error;
        const auto selected = chooseFile(
            window.getNativeHandle(), false, L"Import cutter frame JSON",
            CutterFileFilters, L"json", m_cutterJsonPath, error);
        if (selected) {
            try {
                if (m_cutter.importFromJson(selected->u8string())) {
                    m_cutterJsonPath = *selected;
                    m_animation.cutterConfig = m_cutter.getConfig();
                    m_cutterConfigured = true;
                    m_animation.setFramesFromCutter(
                        m_cutter.getFrames(), std::max(0.001f, m_defaultFrameDuration));
                    m_selectedFrame = m_animation.frames.empty() ? -1 : 0;
                    setStatus("Cutter frame JSON imported.");
                } else {
                    setStatus("Could not import cutter JSON.");
                }
            } catch (const std::exception& exception) {
                setStatus(std::string("Invalid cutter JSON: ") + exception.what());
            }
        } else if (!error.empty()) {
            setStatus(error);
        }
#else
        (void)window;
        setStatus("The cutter JSON picker is only available on Windows.");
#endif
    }

    void exportCutterJsonDialog(sf::RenderWindow& window) {
        if (m_cutter.getFrameCount() == 0) {
            setStatus("Cut the spritesheet before exporting cutter JSON.");
            return;
        }
#ifdef _WIN32
        std::string error;
        const std::filesystem::path initialPath = m_cutterJsonPath.empty()
            ? (m_sheetFile.empty() ? std::filesystem::path("frames.cut.json")
                : m_sheetFile.parent_path() / (m_sheetFile.stem().u8string() + ".cut.json"))
            : m_cutterJsonPath;
        const auto selected = chooseFile(
            window.getNativeHandle(), true, L"Export cutter frame JSON",
            CutterFileFilters, L"json", initialPath, error);
        if (!selected) {
            if (!error.empty()) {
                setStatus(error);
            }
            return;
        }
        try {
            m_cutter.exportToJson(selected->u8string());
            m_cutterJsonPath = *selected;
            setStatus("Cutter frame JSON exported: " + selected->u8string());
        } catch (const std::exception& exception) {
            setStatus(std::string("Could not export cutter JSON: ") + exception.what());
        }
#else
        (void)window;
        setStatus("The cutter JSON save dialog is only available on Windows.");
#endif
    }

    void renderCutterPanel(sf::RenderWindow& window) {
        ImGui::TextUnformatted("Sprite-sheet cutter");
        bool configChanged = ImGui::Combo("Cut mode", &m_cutMode, CutterModes, 5);
        auto config = m_cutter.getConfig();
        config.mode = static_cast<win::SpriteSheetCutterConfig::CutMode>(m_cutMode);
        const sf::Vector2u sheetSize = m_cutter.getTexture().getSize();
        const int maxWidth = static_cast<int>(std::max(1u, sheetSize.x));
        const int maxHeight = static_cast<int>(std::max(1u, sheetSize.y));
        config.frameWidth = std::clamp(config.frameWidth > 0 ? config.frameWidth : maxWidth, 1, maxWidth);
        config.frameHeight = std::clamp(config.frameHeight > 0 ? config.frameHeight : maxHeight, 1, maxHeight);
        config.rows = std::max(1, config.rows);
        config.cols = std::max(1, config.cols);
        const int oldRows = config.rows;
        const int oldColumns = config.cols;
        const int oldFrameWidth = config.frameWidth;
        const int oldFrameHeight = config.frameHeight;
        const int maxColumns = std::min(maxWidth, 4096);
        const int maxRows = std::min(maxHeight,
            std::max(1, 4096 / std::min(config.cols, maxColumns)));
        config.rows = std::clamp(config.rows, 1, maxRows);
        config.cols = std::clamp(config.cols, 1, maxColumns);
        configChanged |= config.rows != oldRows || config.cols != oldColumns;
        const bool frameWidthChanged =
            integerControl("Frame width", config.frameWidth, 1, maxWidth);
        const bool frameHeightChanged =
            integerControl("Frame height", config.frameHeight, 1, maxHeight);
        configChanged |= frameWidthChanged || frameHeightChanged;
        configChanged |= integerControl("Rows", config.rows, 1, maxRows);
        configChanged |= integerControl("Columns", config.cols, 1, maxColumns);
        configChanged |= integerControl("Margin", config.margin, 0, std::max(maxWidth, maxHeight));
        configChanged |= integerControl("Padding", config.padding, 0, std::max(maxWidth, maxHeight));
        configChanged |= ImGui::Checkbox("Detect alpha", &config.autoDetectByAlpha);
        if (config.mode == win::SpriteSheetCutterConfig::CutMode::Grid &&
            (config.rows != oldRows || config.cols != oldColumns)) {
            config.rows = std::min(config.rows,
                std::max(1, 4096 / config.cols));
            const int horizontalGaps = std::max(0, config.cols - 1) * config.margin;
            const int verticalGaps = std::max(0, config.rows - 1) * config.margin;
            const int usableWidth = std::max(1,
                maxWidth - config.offsetX - config.padding - horizontalGaps);
            const int usableHeight = std::max(1,
                maxHeight - config.offsetY - config.padding - verticalGaps);
            config.frameWidth = std::max(1, usableWidth / config.cols);
            config.frameHeight = std::max(1, usableHeight / config.rows);
            configChanged = true;
        } else if (config.mode == win::SpriteSheetCutterConfig::CutMode::Grid &&
                   (frameWidthChanged || frameHeightChanged)) {
            const int horizontalSpace = maxWidth - config.offsetX - config.padding +
                                        config.margin;
            const int verticalSpace = maxHeight - config.offsetY - config.padding +
                                      config.margin;
            if (frameWidthChanged && config.frameWidth != oldFrameWidth) {
                config.cols = std::clamp(
                    horizontalSpace / std::max(1, config.frameWidth + config.margin),
                    1, maxColumns);
            }
            if (frameHeightChanged && config.frameHeight != oldFrameHeight) {
                config.rows = std::clamp(
                    verticalSpace / std::max(1, config.frameHeight + config.margin),
                    1, maxRows);
            }
            config.rows = std::min(config.rows,
                std::max(1, 4096 / config.cols));
        }
        m_cutterConfigured = m_cutterConfigured || configChanged;
        ImGui::InputFloat("Default frame duration", &m_defaultFrameDuration, 0.01f, 0.05f);
        m_defaultFrameDuration = std::clamp(m_defaultFrameDuration, 0.001f, 10.f);
        m_cutter.setConfig(config);
        m_animation.cutterConfig = config;
        if (configChanged) {
            m_showCutterPreview = true;
            refreshCutterPreview();
        }
        ImGui::Checkbox("Show live cut preview", &m_showCutterPreview);
        ImGui::TextDisabled("Grid: %d rows x %d columns  |  %d detected frames",
            config.rows, config.cols, static_cast<int>(m_previewCutFrames.size()));
        if (ImGui::Button("Cut spritesheet")) {
            cutSpritesheet();
            m_showCutterPreview = false;
        }
        if (ImGui::Button("Import cutter JSON...")) {
            importCutterJsonDialog(window);
        }
        ImGui::SameLine();
        if (ImGui::Button("Export cutter JSON...")) {
            exportCutterJsonDialog(window);
        }
    }

    void savePalette(const std::filesystem::path& palettePath) {
        m_palette.name = m_paletteName.data();
        m_palette.sourceColors = m_paletteSourceColors;
        std::string error;
        if (m_palette.save(palettePath, &error)) {
            m_palettePath = palettePath;
            rememberCurrentPalette();
            setStatus("Palette saved: " + palettePath.u8string());
        } else {
            setStatus(error);
        }
    }

    void savePalette(sf::RenderWindow& window) {
        if (m_palettePath.empty()) {
            savePaletteAs(window);
        } else {
            savePalette(m_palettePath);
        }
    }

    void renderPalettePanel(sf::RenderWindow& window) {
        ImGui::TextUnformatted("Palette asset (.wtpal.json)");
        const std::string paletteName = m_palettePath.empty()
            ? "No palette file selected"
            : m_palettePath.filename().u8string();
        ImGui::TextWrapped("%s", paletteName.c_str());
        ImGui::InputText("Palette name", m_paletteName.data(), m_paletteName.size());
        m_palette.name = m_paletteName.data();
        ImGui::TextUnformatted("Project palettes");
        ImGui::BeginChild("named-palette-list", ImVec2(0.f, 100.f), true);
        if (m_palettes.empty()) {
            ImGui::TextDisabled("Add a palette to create a named project entry.");
        }
        for (std::size_t index = 0; index < m_palettes.size(); ++index) {
            ImGui::PushID(static_cast<int>(index));
            const std::string& name = m_palettes[index].name;
            if (ImGui::Selectable(name.c_str(), m_activePalette == static_cast<int>(index))) {
                rememberCurrentPalette();
                selectPalette(index);
                setStatus("Active palette: " + m_palette.name);
            }
            ImGui::PopID();
        }
        ImGui::EndChild();
        int mode = m_palette.mode == win::tools::PaletteMode::Indexed ? 0 : 1;
        if (ImGui::Combo("Application", &mode, "Indexed CPU\0Shader GLSL\0")) {
            m_palette.mode = mode == 0
                ? win::tools::PaletteMode::Indexed
                : win::tools::PaletteMode::Shader;
            m_palettePreviewDirty = true;
        }
        if (ImGui::Button("Open palette...")) {
            openPaletteDialog(window);
        }
        ImGui::SameLine();
        if (ImGui::Button("Save palette")) {
            savePalette(window);
        }
        ImGui::SameLine();
        if (ImGui::Button("Save palette as...")) {
            savePaletteAs(window);
        }
        if (ImGui::Button("Extract image colors")) {
            extractImagePalette();
        }
        ImGui::SameLine();
        if (ImGui::Button("Add palette")) {
            if (m_palette.name.empty()) {
                m_palette.name = "Palette " + std::to_string(m_palettes.size() + 1);
            }
            const bool nameExists = std::any_of(
                m_palettes.begin(), m_palettes.end(),
                [&](const auto& palette) { return palette.name == m_palette.name; });
            const bool addingNewName = m_activePalette < 0 ||
                m_activePalette >= static_cast<int>(m_palettes.size()) ||
                m_palettes[static_cast<std::size_t>(m_activePalette)].name != m_palette.name;
            if (nameExists && addingNewName) {
                const std::string baseName = m_palette.name;
                int suffix = 2;
                do {
                    m_palette.name = baseName + " " + std::to_string(suffix++);
                } while (std::any_of(
                    m_palettes.begin(), m_palettes.end(),
                    [&](const auto& palette) { return palette.name == m_palette.name; }));
            }
            copyToBuffer(m_paletteName, m_palette.name);
            rememberCurrentPalette();
            setStatus("Palette saved in the project: " + m_palette.name);
        }
        ImGui::SameLine();
        if (ImGui::Button("Reset default")) {
            if (m_defaultPaletteColors.empty()) {
                setStatus("Load an image before resetting to its default palette.");
            } else {
                m_palette.colors = m_defaultPaletteColors;
                m_palette.sourceColors = m_paletteSourceColors = m_defaultPaletteColors;
                m_paletteSwapIndex = -1;
                m_palettePreviewDirty = true;
                rememberCurrentPalette();
                setStatus("Palette reset to the colors extracted from the current image.");
            }
        }
        ImGui::TextDisabled("%d colors", static_cast<int>(m_palette.colors.size()));
        m_paletteIndex = std::clamp(m_paletteIndex, 0,
            static_cast<int>(m_palette.colors.size()) - 1);
        ImGui::SliderInt("Color index", &m_paletteIndex, 0,
            static_cast<int>(m_palette.colors.size()) - 1);
        float selectedColor[4];
        toFloatColor(m_palette.colors[static_cast<std::size_t>(m_paletteIndex)], selectedColor);
        if (ImGui::ColorEdit4("Selected color", selectedColor)) {
            m_palette.colors[static_cast<std::size_t>(m_paletteIndex)] = toColor(selectedColor);
            m_palettePreviewDirty = true;
        }
        if (ImGui::Checkbox("Preview palette remap", &m_previewPalette)) {
            m_palettePreviewDirty = true;
        }
        ImGui::BeginChild("palette-swatches", ImVec2(0.f, 170.f), true);
        for (std::size_t index = 0; index < m_palette.colors.size(); ++index) {
            ImGui::PushID(static_cast<int>(index));
            float color[4];
            toFloatColor(m_palette.colors[index], color);
            if (ImGui::ColorButton("##swatch", ImVec4(color[0], color[1], color[2], color[3]),
                                   ImGuiColorEditFlags_NoTooltip, ImVec2(20.f, 20.f))) {
                if (m_paletteSwapIndex >= 0 && m_paletteSwapIndex != static_cast<int>(index)) {
                    m_paletteIndex = static_cast<int>(index);
                    swapSelectedPaletteColors();
                } else {
                    m_paletteIndex = static_cast<int>(index);
                    m_paletteSwapIndex = static_cast<int>(index);
                    setStatus("Choose another color to swap with this entry.");
                }
            }
            if ((index + 1) % 16 != 0) {
                ImGui::SameLine();
            }
            ImGui::PopID();
        }
        ImGui::EndChild();
        ImGui::TextDisabled("Click two swatches in sequence to swap their replacements.");
        float currentColor[4];
        toFloatColor(m_palette.colors[static_cast<std::size_t>(m_paletteIndex)], currentColor);
        ImGui::ColorButton("Current palette entry",
            ImVec4(currentColor[0], currentColor[1], currentColor[2], currentColor[3]),
            ImGuiColorEditFlags_NoTooltip, ImVec2(30.f, 20.f));
        ImGui::SameLine();
        ImGui::Text("Entry %d", m_paletteIndex);
    }

    void renderPreview(sf::RenderWindow& window, float height) {
        ImGui::BeginChild("preview-panel", ImVec2(0.f, height), true);
        ImGui::TextUnformatted("Animation preview");
        ImGui::SameLine();
        if (ImGui::SmallButton(m_playing ? "Pause" : "Play")) {
            m_playing = !m_playing;
            m_playbackElapsed = 0.f;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Previous") && !m_animation.frames.empty()) {
            m_selectedFrame = (m_selectedFrame +
                static_cast<int>(m_animation.frames.size()) - 1) %
                static_cast<int>(m_animation.frames.size());
            m_playbackElapsed = 0.f;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Next") && !m_animation.frames.empty()) {
            m_selectedFrame = (m_selectedFrame + 1) %
                static_cast<int>(m_animation.frames.size());
            m_playbackElapsed = 0.f;
        }
        ImGui::SameLine();
        if (m_selectedFrame >= 0) {
            ImGui::Text("%d / %d", m_selectedFrame + 1,
                        static_cast<int>(m_animation.frames.size()));
        } else {
            ImGui::TextUnformatted("No frame selected");
        }
        ImGui::NewLine();
        ImGui::Checkbox("Snap", &m_snapEnabled);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(85.f);
        ImGui::DragFloat("Grid", &m_snapSize, 1.f, 1.f, 128.f, "%.0f px");
        m_snapSize = std::clamp(m_snapSize, 1.f, 128.f);
        ImGui::SameLine();
        ImGui::Checkbox("Show grid", &m_showGrid);
        ImGui::SameLine();
        if (ImGui::SmallButton("Reset view")) {
            m_previewZoom = 1.f;
            m_previewPan = ImVec2(0.f, 0.f);
        }
        ImGui::SameLine();
        ImGui::Text("%.0f%%", m_previewZoom * 100.f);

        const ImVec2 available = ImGui::GetContentRegionAvail();
        const ImVec2 regionMin = ImGui::GetCursorScreenPos();
        sf::Vector2u clientSize = window.getSize();
#ifdef _WIN32
        RECT clientRect{};
        if (GetClientRect(window.getNativeHandle(), &clientRect)) {
            const float scale = 1.f / dpiScaleForWindow(window.getNativeHandle());
            clientSize = {
                static_cast<unsigned int>(std::max(0.f, clientRect.right * scale)),
                static_cast<unsigned int>(std::max(0.f, clientRect.bottom * scale))
            };
        }
#endif
        const ImVec2 regionMax(
            std::min(regionMin.x + available.x, static_cast<float>(clientSize.x)),
            std::min(regionMin.y + available.y, static_cast<float>(clientSize.y)));
        const ImVec2 viewSize(
            std::max(1.f, regionMax.x - regionMin.x),
            std::max(1.f, regionMax.y - regionMin.y));
        const ImGuiIO& io = ImGui::GetIO();
        const bool canvasHovered = ImGui::IsMouseHoveringRect(regionMin, regionMax);
        if (canvasHovered && io.MouseWheel != 0.f) {
            const float oldZoom = m_previewZoom;
            m_previewZoom = std::clamp(
                m_previewZoom * (io.MouseWheel > 0.f ? 1.12f : 1.f / 1.12f),
                0.1f, 12.f);
            const ImVec2 center(
                    regionMin.x + viewSize.x * 0.5f,
                    regionMin.y + viewSize.y * 0.5f);
            const float ratio = m_previewZoom / oldZoom;
            m_previewPan.x = io.MousePos.x - center.x -
                (io.MousePos.x - center.x - m_previewPan.x) * ratio;
            m_previewPan.y = io.MousePos.y - center.y -
                (io.MousePos.y - center.y - m_previewPan.y) * ratio;
        }
        if (canvasHovered &&
            (ImGui::IsMouseDragging(ImGuiMouseButton_Middle) ||
             ImGui::IsMouseDragging(ImGuiMouseButton_Right))) {
            m_previewPan.x += io.MouseDelta.x;
            m_previewPan.y += io.MouseDelta.y;
        }
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        const ImU32 bgColor = ImGui::ColorConvertFloat4ToU32(ImVec4(
            m_backgroundColor.r / 255.f, m_backgroundColor.g / 255.f,
            m_backgroundColor.b / 255.f, 1.f));
        drawList->AddRectFilled(regionMin, regionMax, bgColor);
        if (m_backgroundMode == BackgroundMode::Image &&
            m_backgroundTexture.getSize().x > 0 && m_backgroundTexture.getSize().y > 0) {
            drawList->AddImage(
                static_cast<ImTextureID>(m_backgroundTexture.getNativeHandle()),
                regionMin, regionMax);
        }
        if (m_backgroundMode == BackgroundMode::Grid) {
            const float gridSize = std::max(2.f, m_gridSize);
            const ImU32 gridColor = IM_COL32(72, 78, 92, 150);
            for (float x = regionMin.x; x < regionMax.x; x += gridSize) {
                drawList->AddLine(ImVec2(x, regionMin.y), ImVec2(x, regionMax.y), gridColor);
            }
            for (float y = regionMin.y; y < regionMax.y; y += gridSize) {
                drawList->AddLine(ImVec2(regionMin.x, y), ImVec2(regionMax.x, y), gridColor);
            }
        }

        const auto textureSize = m_cutter.getTexture().getSize();
        if (m_sheetFile.empty() || textureSize.x == 0 || textureSize.y == 0) {
            ImGui::SetCursorScreenPos(ImVec2(regionMin.x + 16.f, regionMin.y + 16.f));
            ImGui::TextUnformatted("Open a sprite sheet to preview and animate frames.");
            ImGui::EndChild();
            return;
        }
        refreshPalettePreview();
        const sf::Texture& displayTexture =
            m_previewPalette && m_palettePreviewReady
                ? m_palettePreviewTexture
                : m_cutter.getTexture();
        const bool hasFrame = !m_showCutterPreview && m_selectedFrame >= 0 &&
            m_selectedFrame < static_cast<int>(m_animation.frames.size());
        const sf::IntRect frameRect = hasFrame
            ? m_animation.frames[static_cast<std::size_t>(m_selectedFrame)].rect
            : sf::IntRect({0, 0}, {static_cast<int>(textureSize.x),
                                    static_cast<int>(textureSize.y)});
        const float frameWidth = static_cast<float>(std::max(1, frameRect.size.x));
        const float frameHeight = static_cast<float>(std::max(1, frameRect.size.y));
        const ImVec2 anchor(
            regionMin.x + viewSize.x * static_cast<float>(m_originXPercent) / 100.f +
                m_previewPan.x,
            regionMin.y + viewSize.y -
                std::clamp(static_cast<float>(m_baselineOffset), 0.f, viewSize.y) +
                m_previewPan.y);
        m_previewScale = std::max(0.01f, std::min(
            viewSize.x / frameWidth, viewSize.y / frameHeight)) * m_previewZoom;
        const ImVec2 imageSize(frameWidth * m_previewScale, frameHeight * m_previewScale);
        if (hasFrame) {
            const auto& frame = m_animation.frames[static_cast<std::size_t>(m_selectedFrame)];
            m_previewOrigin = ImVec2(
                anchor.x - frame.pivot.x * imageSize.x,
                anchor.y - frame.pivot.y * imageSize.y);
        } else {
            m_previewOrigin = ImVec2(
                anchor.x - imageSize.x * 0.5f,
                anchor.y - imageSize.y);
        }
        drawList->PushClipRect(regionMin, regionMax, true);
        if (hasFrame && m_onionSkin && m_animation.frames.size() > 1) {
            const auto drawOnionFrame = [&](int frameIndex) {
                const auto& onion = m_animation.frames[static_cast<std::size_t>(frameIndex)];
                const ImVec2 size(
                    static_cast<float>(std::max(1, onion.rect.size.x)) * m_previewScale,
                    static_cast<float>(std::max(1, onion.rect.size.y)) * m_previewScale);
                const ImVec2 origin(
                    anchor.x - onion.pivot.x * size.x,
                    anchor.y - onion.pivot.y * size.y);
                const ImVec2 uv0(
                    static_cast<float>(onion.rect.position.x) / textureSize.x,
                    static_cast<float>(onion.rect.position.y) / textureSize.y);
                const ImVec2 uv1(
                    static_cast<float>(onion.rect.position.x + onion.rect.size.x) /
                        textureSize.x,
                    static_cast<float>(onion.rect.position.y + onion.rect.size.y) /
                        textureSize.y);
                const auto alpha = static_cast<int>(m_onionSkinOpacity * 255.f);
                drawList->AddImage(
                    static_cast<ImTextureID>(displayTexture.getNativeHandle()),
                    origin, ImVec2(origin.x + size.x, origin.y + size.y), uv0, uv1,
                    IM_COL32(255, 255, 255, alpha));
            };
            const int frameCount = static_cast<int>(m_animation.frames.size());
            drawOnionFrame((m_selectedFrame + frameCount - 1) % frameCount);
            drawOnionFrame((m_selectedFrame + 1) % frameCount);
        }
        drawList->PopClipRect();
        ImGui::SetCursorScreenPos(m_previewOrigin);
        const ImVec2 uv0(
            static_cast<float>(frameRect.position.x) / textureSize.x,
            static_cast<float>(frameRect.position.y) / textureSize.y);
        const ImVec2 uv1(
            static_cast<float>(frameRect.position.x + frameRect.size.x) / textureSize.x,
            static_cast<float>(frameRect.position.y + frameRect.size.y) / textureSize.y);
        ImGui::Image(
            static_cast<ImTextureID>(displayTexture.getNativeHandle()),
            ImVec2(imageSize.x, imageSize.y), uv0, uv1);
        const bool imageHovered = ImGui::IsItemHovered();

        if (m_showCutterPreview && !m_previewCutFrames.empty()) {
            drawList->PushClipRect(regionMin, regionMax, true);
            for (const auto& cutFrame : m_previewCutFrames) {
                const ImVec2 frameMin(
                    m_previewOrigin.x + cutFrame.rect.position.x * m_previewScale,
                    m_previewOrigin.y + cutFrame.rect.position.y * m_previewScale);
                const ImVec2 frameMax(
                    frameMin.x + cutFrame.rect.size.x * m_previewScale,
                    frameMin.y + cutFrame.rect.size.y * m_previewScale);
                drawList->AddRect(frameMin, frameMax, IM_COL32(90, 230, 190, 230),
                                  0.f, 0, 2.f);
            }
            drawList->PopClipRect();
        }

        if (hasFrame) {
            auto& frame = m_animation.frames[static_cast<std::size_t>(m_selectedFrame)];
            const ImVec2 imageMin = m_previewOrigin;
            const ImVec2 imageMax(imageMin.x + imageSize.x, imageMin.y + imageSize.y);
            drawList->PushClipRect(regionMin, regionMax, true);
            if (m_showGrid && m_backgroundMode != BackgroundMode::Grid) {
                const float spacing = std::max(1.f, m_snapSize) * m_previewScale;
                const ImU32 lineColor = IM_COL32(245, 245, 245, 55);
                for (float x = imageMin.x; x <= imageMax.x; x += spacing) {
                    drawList->AddLine(ImVec2(x, imageMin.y), ImVec2(x, imageMax.y), lineColor);
                }
                for (float y = imageMin.y; y <= imageMax.y; y += spacing) {
                    drawList->AddLine(ImVec2(imageMin.x, y), ImVec2(imageMax.x, y), lineColor);
                }
            }
            for (std::size_t index = 0; index < frame.shapes.size(); ++index) {
                const auto& shape = frame.shapes[index];
                const ImVec2 shapeMin(
                    imageMin.x + shape.bounds.position.x * m_previewScale,
                    imageMin.y + shape.bounds.position.y * m_previewScale);
                const ImVec2 shapeMax(
                    shapeMin.x + shape.bounds.size.x * m_previewScale,
                    shapeMin.y + shape.bounds.size.y * m_previewScale);
                const bool selected = static_cast<int>(index) == m_selectedShape;
                const ImU32 shapeColor = selected
                    ? IM_COL32(255, 90, 80, 230)
                    : IM_COL32(64, 174, 255, 200);
                const ImU32 fillColor =
                    (shapeColor & 0x00FFFFFFu) | 0x26000000u;
                const auto& collision = shape.collision;
                switch (collision.type) {
                case win::Physics::CollisionShape::Box:
                    drawList->AddRectFilled(shapeMin, shapeMax, fillColor);
                    drawList->AddRect(shapeMin, shapeMax, shapeColor, 0.f, 0,
                                      selected ? 2.f : 1.5f);
                    break;
                case win::Physics::CollisionShape::Circle: {
                    const ImVec2 center(
                        (shapeMin.x + shapeMax.x) * 0.5f,
                        (shapeMin.y + shapeMax.y) * 0.5f);
                    const float radius = std::max(1.f, collision.radius * m_previewScale);
                    drawList->AddCircleFilled(center, radius, fillColor);
                    drawList->AddCircle(center, radius, shapeColor, 0,
                                        selected ? 2.f : 1.5f);
                    break;
                }
                case win::Physics::CollisionShape::Capsule: {
                    const float radius = std::max(1.f, collision.capsuleRadius * m_previewScale);
                    const float centerX = (shapeMin.x + shapeMax.x) * 0.5f;
                    const float top = shapeMin.y + radius;
                    const float bottom = shapeMax.y - radius;
                    drawList->AddRectFilled(
                        ImVec2(centerX - radius, top), ImVec2(centerX + radius, bottom),
                        fillColor);
                    drawList->AddCircleFilled(ImVec2(centerX, top), radius, fillColor);
                    drawList->AddCircleFilled(ImVec2(centerX, bottom), radius, fillColor);
                    drawList->AddLine(ImVec2(centerX - radius, top),
                                      ImVec2(centerX - radius, bottom), shapeColor);
                    drawList->AddLine(ImVec2(centerX + radius, top),
                                      ImVec2(centerX + radius, bottom), shapeColor);
                    drawList->AddCircle(ImVec2(centerX, top), radius, shapeColor);
                    drawList->AddCircle(ImVec2(centerX, bottom), radius, shapeColor);
                    break;
                }
                case win::Physics::CollisionShape::Polygon: {
                    std::vector<ImVec2> vertices;
                    vertices.reserve(collision.vertices.size());
                    for (const auto& vertex : collision.vertices) {
                        vertices.emplace_back(
                            shapeMin.x + vertex.x * m_previewScale,
                            shapeMin.y + vertex.y * m_previewScale);
                    }
                    if (vertices.size() >= 3) {
                        drawList->AddConvexPolyFilled(
                            vertices.data(), static_cast<int>(vertices.size()), fillColor);
                        drawList->AddPolyline(
                            vertices.data(), static_cast<int>(vertices.size()),
                            shapeColor, true, selected ? 2.f : 1.5f);
                    }
                    break;
                }
                case win::Physics::CollisionShape::Line:
                    drawList->AddLine(
                        ImVec2(shapeMin.x + collision.start.x * m_previewScale,
                               shapeMin.y + collision.start.y * m_previewScale),
                        ImVec2(shapeMin.x + collision.end.x * m_previewScale,
                               shapeMin.y + collision.end.y * m_previewScale),
                        shapeColor, selected ? 3.f : 2.f);
                    break;
                case win::Physics::CollisionShape::Point: {
                    const ImVec2 point(
                        shapeMin.x + collision.point.x * m_previewScale,
                        shapeMin.y + collision.point.y * m_previewScale);
                    drawList->AddCircleFilled(point, selected ? 5.f : 4.f, shapeColor);
                    break;
                }
                }
                if (selected) {
                    constexpr float HandleRadius = 7.f;
                    const ImVec2 centers[] = {
                        shapeMin, ImVec2((shapeMin.x + shapeMax.x) * .5f, shapeMin.y),
                        ImVec2(shapeMax.x, shapeMin.y),
                        ImVec2(shapeMax.x, (shapeMin.y + shapeMax.y) * .5f),
                        shapeMax, ImVec2((shapeMin.x + shapeMax.x) * .5f, shapeMax.y),
                        ImVec2(shapeMin.x, shapeMax.y),
                        ImVec2(shapeMin.x, (shapeMin.y + shapeMax.y) * .5f)
                    };
                    for (const auto& center : centers) {
                        drawList->AddRectFilled(
                            ImVec2(center.x - HandleRadius, center.y - HandleRadius),
                            ImVec2(center.x + HandleRadius, center.y + HandleRadius),
                            IM_COL32(255, 255, 255, 255));
                        drawList->AddRect(
                            ImVec2(center.x - HandleRadius, center.y - HandleRadius),
                            ImVec2(center.x + HandleRadius, center.y + HandleRadius),
                            shapeColor);
                    }
                    drawList->AddText(
                        ImVec2(shapeMin.x + 5.f, shapeMin.y + 5.f),
                        IM_COL32(255, 255, 255, 255), shape.semantic.c_str());
                }
            }
            drawList->PopClipRect();

            const ImGuiIO& io = ImGui::GetIO();
            if (imageHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                m_playing = false;
                m_dragShape = -1;
                m_dragHandle = -1;
                for (int index = static_cast<int>(frame.shapes.size()) - 1; index >= 0; --index) {
                    const auto& shape = frame.shapes[static_cast<std::size_t>(index)];
                    const ImVec2 shapeMin(
                        imageMin.x + shape.bounds.position.x * m_previewScale,
                        imageMin.y + shape.bounds.position.y * m_previewScale);
                    const ImVec2 shapeMax(
                        shapeMin.x + shape.bounds.size.x * m_previewScale,
                        shapeMin.y + shape.bounds.size.y * m_previewScale);
                    if (index == m_selectedShape) {
                        const ImVec2 centers[] = {
                            shapeMin, ImVec2((shapeMin.x + shapeMax.x) * .5f, shapeMin.y),
                            ImVec2(shapeMax.x, shapeMin.y),
                            ImVec2(shapeMax.x, (shapeMin.y + shapeMax.y) * .5f),
                            shapeMax, ImVec2((shapeMin.x + shapeMax.x) * .5f, shapeMax.y),
                            ImVec2(shapeMin.x, shapeMax.y),
                            ImVec2(shapeMin.x, (shapeMin.y + shapeMax.y) * .5f)
                        };
                        for (int handle = 0; handle < 8; ++handle) {
                            if (std::abs(io.MousePos.x - centers[handle].x) <= 12.f &&
                                std::abs(io.MousePos.y - centers[handle].y) <= 12.f) {
                                m_dragHandle = handle + 1;
                                break;
                            }
                        }
                    }
                    if (io.MousePos.x >= shapeMin.x && io.MousePos.x <= shapeMax.x &&
                        io.MousePos.y >= shapeMin.y && io.MousePos.y <= shapeMax.y) {
                        m_dragShape = index;
                        if (m_dragHandle == -1) {
                            m_dragHandle = 0;
                        }
                        m_selectedShape = index;
                        m_dragStartBounds = shape.bounds;
                        m_dragStartMouse = sf::Vector2f(
                            (io.MousePos.x - imageMin.x) / m_previewScale,
                            (io.MousePos.y - imageMin.y) / m_previewScale);
                        break;
                    }
                }
                if (m_dragShape == -1) {
                    m_selectedShape = -1;
                }
            }
            if (m_dragShape >= 0 && m_dragShape < static_cast<int>(frame.shapes.size())) {
                if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                    auto& shape = frame.shapes[static_cast<std::size_t>(m_dragShape)];
                    const sf::Vector2f currentMouse(
                        (io.MousePos.x - imageMin.x) / m_previewScale,
                        (io.MousePos.y - imageMin.y) / m_previewScale);
                    const float dx = currentMouse.x - m_dragStartMouse.x;
                    const float dy = currentMouse.y - m_dragStartMouse.y;
                    const float snap = m_snapEnabled ? std::max(1.f, m_snapSize) : 0.f;
                    const auto snapped = [snap](float value) {
                        return snap > 0.f ? std::round(value / snap) * snap : value;
                    };
                    const float startLeft = m_dragStartBounds.position.x;
                    const float startTop = m_dragStartBounds.position.y;
                    const float startRight = startLeft + m_dragStartBounds.size.x;
                    const float startBottom = startTop + m_dragStartBounds.size.y;
                    if (m_dragHandle == 0) {
                        const float x = snapped(startLeft + dx);
                        const float y = snapped(startTop + dy);
                        shape.bounds.position = {
                            std::clamp(x, 0.f, std::max(0.f, frameWidth - shape.bounds.size.x)),
                            std::clamp(y, 0.f, std::max(0.f, frameHeight - shape.bounds.size.y))};
                    } else {
                        const bool left = m_dragHandle == 1 || m_dragHandle == 7 || m_dragHandle == 8;
                        const bool right = m_dragHandle == 3 || m_dragHandle == 4 || m_dragHandle == 5;
                        const bool top = m_dragHandle == 1 || m_dragHandle == 2 || m_dragHandle == 3;
                        const bool bottom = m_dragHandle == 5 || m_dragHandle == 6 || m_dragHandle == 7;
                        const float leftEdge = left ? std::clamp(snapped(startLeft + dx), 0.f,
                            startRight - 1.f) : startLeft;
                        const float rightEdge = right ? std::clamp(snapped(startRight + dx),
                            startLeft + 1.f, frameWidth) : startRight;
                        const float topEdge = top ? std::clamp(snapped(startTop + dy), 0.f,
                            startBottom - 1.f) : startTop;
                        const float bottomEdge = bottom ? std::clamp(snapped(startBottom + dy),
                            startTop + 1.f, frameHeight) : startBottom;
                        shape.bounds.position = {leftEdge, topEdge};
                        shape.bounds.size = {rightEdge - leftEdge, bottomEdge - topEdge};
                    }
                    syncPhysicsShape(shape);
                } else {
                    m_dragShape = -1;
                    m_dragHandle = -1;
                }
            }
        }
        if (m_showAxes) {
            const ImU32 axisColor = IM_COL32(
                m_axisColor.r, m_axisColor.g, m_axisColor.b, m_axisColor.a);
            const ImU32 baselineColor = IM_COL32(
                m_baselineColor.r, m_baselineColor.g,
                m_baselineColor.b, m_baselineColor.a);
            drawList->PushClipRect(regionMin, regionMax, true);
            drawList->AddLine(
                ImVec2(anchor.x, regionMin.y), ImVec2(anchor.x, regionMax.y), axisColor, 1.5f);
            drawList->AddLine(
                ImVec2(regionMin.x, anchor.y), ImVec2(regionMax.x, anchor.y),
                baselineColor, 2.f);
            drawList->AddCircleFilled(anchor, 4.f, axisColor);
            const float labelY = anchor.y + 5.f + ImGui::GetTextLineHeight() <= regionMax.y
                ? anchor.y + 5.f
                : anchor.y - ImGui::GetTextLineHeight() - 5.f;
            drawList->AddText(
                ImVec2(anchor.x + 7.f, labelY), baselineColor, "origin / ground");
            drawList->PopClipRect();
        }
        ImGui::EndChild();
    }

    void renderFrameList(float height) {
        ImGui::BeginChild("frame-strip", ImVec2(0.f, height), true);
        ImGui::Text("Timeline  |  %d frames", static_cast<int>(m_animation.frames.size()));
        ImGui::SameLine();
        if (ImGui::SmallButton(m_playing ? "Pause##timeline" : "Play##timeline")) {
            m_playing = !m_playing;
            m_playbackElapsed = 0.f;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Previous##timeline") && !m_animation.frames.empty()) {
            m_selectedFrame = (m_selectedFrame +
                static_cast<int>(m_animation.frames.size()) - 1) %
                static_cast<int>(m_animation.frames.size());
            m_playbackElapsed = 0.f;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Next##timeline") && !m_animation.frames.empty()) {
            m_selectedFrame = (m_selectedFrame + 1) %
                static_cast<int>(m_animation.frames.size());
            m_playbackElapsed = 0.f;
        }
        if (m_animation.frames.empty()) {
            ImGui::TextUnformatted("Cut the sheet to create frames, or load animation metadata.");
            ImGui::EndChild();
            return;
        }
        ImGui::BeginChild("frame-strip-content", ImVec2(0.f, 0.f), false,
                          ImGuiWindowFlags_HorizontalScrollbar);
        for (std::size_t index = 0; index < m_animation.frames.size(); ++index) {
            const auto& frame = m_animation.frames[index];
            const std::string label = std::to_string(index) + ": " + frame.name;
            ImGui::PushID(static_cast<int>(index));
            ImGui::BeginGroup();
            if (ImGui::Selectable(label.c_str(), m_selectedFrame == static_cast<int>(index),
                                  ImGuiSelectableFlags_None, ImVec2(116.f, 30.f))) {
                m_selectedFrame = static_cast<int>(index);
                m_selectedShape = -1;
                m_lastSelectedShape = -1;
                m_playbackElapsed = 0.f;
            }
            ImGui::Text("%.3f s  |  %dx%d", frame.duration,
                        frame.rect.size.x, frame.rect.size.y);
            ImGui::EndGroup();
            ImGui::GetWindowDrawList()->AddRect(
                ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                m_selectedFrame == static_cast<int>(index)
                    ? IM_COL32(255, 204, 74, 200)
                    : IM_COL32(80, 86, 100, 130));
            ImGui::PopID();
            ImGui::SameLine();
        }
        ImGui::EndChild();
        ImGui::EndChild();
    }

    void renderFrameProperties() {
        ImGui::BeginChild("frame-properties", ImVec2(0.f, 0.f), true);
        ImGui::TextUnformatted("Frame and collision properties");
        ImGui::Separator();
        if (m_selectedFrame >= 0 &&
            m_selectedFrame < static_cast<int>(m_animation.frames.size())) {
            auto& frame = m_animation.frames[static_cast<std::size_t>(m_selectedFrame)];
            if (m_lastSelectedFrame != m_selectedFrame) {
                copyToBuffer(m_frameName, frame.name);
                m_lastSelectedFrame = m_selectedFrame;
                m_lastSelectedShape = -1;
            }
            if (ImGui::InputText("Frame name", m_frameName.data(), m_frameName.size())) {
                frame.name = m_frameName.data();
            }
            ImGui::DragFloat("Duration (s)", &frame.duration, 0.005f, 0.001f, 10.f, "%.3f");
            ImGui::DragFloat2("Pivot", &frame.pivot.x, 0.01f, -2.f, 2.f);
            int origin[2] = {frame.rect.position.x, frame.rect.position.y};
            if (ImGui::DragInt2("Frame origin", origin, 1.f, 0)) {
                frame.rect.position = {std::max(0, origin[0]), std::max(0, origin[1])};
            }
            int size[2] = {frame.rect.size.x, frame.rect.size.y};
            if (ImGui::DragInt2("Frame size", size, 1.f, 1)) {
                frame.rect.size = {std::max(1, size[0]), std::max(1, size[1])};
            }
            ImGui::Separator();
            ImGui::TextUnformatted("Per-frame shapes (frame-local coordinates)");
            ImGui::Combo("New collision shape", &m_newCollisionShapeType,
                         PhysicsShapeTypes, 6);
            if (ImGui::Button("Add shape")) {
                win::tools::FrameShape shape;
                shape.semantic = "hitbox";
                std::size_t generatedName = frame.shapes.size() + 1;
                do {
                    shape.name = "Collider " + std::to_string(generatedName++);
                } while (std::any_of(frame.shapes.begin(), frame.shapes.end(),
                    [&](const auto& existing) { return existing.name == shape.name; }));
                shape.collision.type =
                    static_cast<win::Physics::CollisionShape>(m_newCollisionShapeType);
                shape.bounds = sf::FloatRect(
                    {static_cast<float>(frame.rect.size.x) * 0.25f,
                     static_cast<float>(frame.rect.size.y) * 0.25f},
                    {std::max(1.f, static_cast<float>(frame.rect.size.x) * 0.5f),
                     std::max(1.f, static_cast<float>(frame.rect.size.y) * 0.5f)});
                syncPhysicsShape(shape);
                frame.shapes.push_back(std::move(shape));
                m_selectedShape = static_cast<int>(frame.shapes.size()) - 1;
                copyToBuffer(m_shapeName, frame.shapes.back().name);
                copyToBuffer(m_shapeSemantic, frame.shapes.back().semantic);
                m_lastSelectedShape = m_selectedShape;
            }
            for (std::size_t index = 0; index < frame.shapes.size(); ++index) {
                auto& shape = frame.shapes[index];
                ImGui::PushID(static_cast<int>(index));
                const std::string shapeHeader =
                    shape.name + "  [" + shape.semantic + "]";
                ImGui::SetNextItemOpen(
                    m_selectedShape == static_cast<int>(index), ImGuiCond_Once);
                const bool shapeOpen = ImGui::CollapsingHeader(shapeHeader.c_str());
                if (ImGui::IsItemClicked()) {
                    m_selectedShape = static_cast<int>(index);
                    copyToBuffer(m_shapeName, shape.name);
                    copyToBuffer(m_shapeSemantic, shape.semantic);
                    m_lastSelectedShape = m_selectedShape;
                }
                bool removeShape = false;
                if (shapeOpen) {
                    const bool selected =
                        m_selectedShape == static_cast<int>(index);
                    if (selected && m_lastSelectedShape != m_selectedShape) {
                        copyToBuffer(m_shapeName, shape.name);
                        copyToBuffer(m_shapeSemantic, shape.semantic);
                        m_lastSelectedShape = m_selectedShape;
                    }
                    if (selected) {
                        if (ImGui::InputText(
                                "Name", m_shapeName.data(), m_shapeName.size())) {
                            if (m_shapeName[0] != '\0') {
                                shape.name = m_shapeName.data();
                            } else {
                                copyToBuffer(m_shapeName, shape.name);
                            }
                        }
                    } else {
                        ImGui::TextDisabled("Select this collider to rename it.");
                    }
                    int semanticIndex = 5;
                    for (int semantic = 0; semantic < 5; ++semantic) {
                        if (shape.semantic == ShapeSemantics[semantic]) {
                            semanticIndex = semantic;
                            break;
                        }
                    }
                    if (ImGui::Combo("Semantic", &semanticIndex, ShapeSemantics, 6)) {
                        if (semanticIndex < 5) {
                            shape.semantic = ShapeSemantics[semanticIndex];
                        } else {
                            shape.semantic = "custom";
                        }
                        copyToBuffer(m_shapeSemantic, shape.semantic);
                    }
                    int shapeType = static_cast<int>(shape.collision.type);
                    if (ImGui::Combo("Physics shape", &shapeType, PhysicsShapeTypes, 6)) {
                        shape.collision.type =
                            static_cast<win::Physics::CollisionShape>(shapeType);
                        syncPhysicsShape(shape);
                    }
                    if (semanticIndex == 5) {
                        if (selected &&
                            ImGui::InputText("Custom semantic", m_shapeSemantic.data(),
                                             m_shapeSemantic.size()) &&
                            m_shapeSemantic[0] != '\0') {
                            shape.semantic = m_shapeSemantic.data();
                        } else if (!selected) {
                            ImGui::Text("Custom semantic: %s", shape.semantic.c_str());
                        }
                    }
                    bool boundsChanged =
                        ImGui::DragFloat2("Position", &shape.bounds.position.x, 0.25f);
                    boundsChanged |=
                        ImGui::DragFloat2("Size", &shape.bounds.size.x, 0.25f, 0.1f);
                    if (boundsChanged) {
                        syncPhysicsShape(shape);
                    }
                    if (ImGui::Button("Remove shape")) {
                        removeShape = true;
                    }
                }
                ImGui::PopID();
                if (removeShape) {
                    frame.shapes.erase(
                        frame.shapes.begin() + static_cast<std::ptrdiff_t>(index));
                    m_selectedShape = -1;
                    m_lastSelectedShape = -1;
                    break;
                }
            }
        } else {
            ImGui::TextWrapped("Select a frame to edit timing, pivot and shapes.");
        }
        ImGui::EndChild();
    }
};

// Panneau de l'atelier Tiled : même largeur pour la fenêtre ImGui et pour le calcul du viewport.
constexpr float kTiledPanelMargin = 12.f;
constexpr float kTiledPanelWidth = 440.f;

// Glisser-déposer : SFML 3 ne le propose pas, on intercepte WM_DROPFILES de la fenêtre.
std::vector<std::filesystem::path> g_droppedFiles;

#ifdef _WIN32
WNDPROC g_previousWindowProc = nullptr;

LRESULT CALLBACK fileDropWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_DROPFILES) {
        const HDROP drop = reinterpret_cast<HDROP>(wParam);
        const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
        for (UINT i = 0; i < count; ++i) {
            const UINT length = DragQueryFileW(drop, i, nullptr, 0);
            std::wstring file(length + 1, L'\0');
            DragQueryFileW(drop, i, file.data(), length + 1);
            file.resize(length);
            g_droppedFiles.emplace_back(std::move(file));
        }
        DragFinish(drop);
        return 0;
    }
    return CallWindowProcW(g_previousWindowProc, window, message, wParam, lParam);
}
#endif

void enableFileDrop(sf::RenderWindow& window) {
#ifdef _WIN32
    if (g_previousWindowProc) return;
    const HWND handle = window.getNativeHandle();
    DragAcceptFiles(handle, TRUE);
    g_previousWindowProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(
        handle, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&fileDropWindowProc)));
#else
    (void)window;
#endif
}

class WinToolsScene final : public win::Scene {
public:
    WinToolsScene(win::RenderWindow& window, win::tools::AnimEditor& editor,
                  std::filesystem::path initialClip,
                  std::filesystem::path basePreset)
        : win::Scene(window.getScene(), window.getInput(), window.getDebug(), window),
          m_editor(editor),
          m_initialClip(std::move(initialClip)),
          m_basePreset(std::move(basePreset)) {
        enableFileDrop(window.getRenderWindow());
        m_audioManager.initialize();
        m_audioConnector.bindAudioManager(&m_audioManager);
        m_entityWorkspace.bindConnectors(&m_audioConnector, &m_particleConnector);
        m_fighterWorkspace.bindConnectors(&m_audioConnector, &m_particleConnector, &m_audioManager);
        m_dataStudio.bindConnectors(&m_audioConnector, &m_particleConnector);

        m_dataStudio.setFilePicker(
            [this](bool save, const char* kind,
                   const std::filesystem::path& initialPath, std::string* error) {
                (void)kind;
                const auto reqKind = save
                    ? win::tools::WinToolsFileDialogKind::SaveDataStudioFileAs
                    : win::tools::WinToolsFileDialogKind::OpenDataStudioFile;
                return invokeNativeDialog(m_window.getRenderWindow(), {reqKind, initialPath}, error);
            });

        m_audioConnector.setFilePicker(
            [this](bool save, const char* kind,
                   const std::filesystem::path& initialPath, std::string* error) {
                const std::string k = kind ? kind : "";
                auto reqKind = win::tools::WinToolsFileDialogKind::OpenAudioFile;
                if (k == "audiobank") {
                    reqKind = save ? win::tools::WinToolsFileDialogKind::SaveAudioBankAs
                                   : win::tools::WinToolsFileDialogKind::OpenAudioBank;
                } else if (k == "audio_export") {
                    reqKind = win::tools::WinToolsFileDialogKind::SaveAudioFileAs;
                }
                return invokeNativeDialog(m_window.getRenderWindow(), {reqKind, initialPath}, error);
            });

        m_particleConnector.setFilePicker(
            [this](bool save, const std::filesystem::path& initialPath, std::string* error) {
                const auto reqKind = save
                    ? win::tools::WinToolsFileDialogKind::SaveParticleFileAs
                    : win::tools::WinToolsFileDialogKind::OpenParticleFile;
                return invokeNativeDialog(m_window.getRenderWindow(), {reqKind, initialPath}, error);
            });

        m_entityWorkspace.setFilePicker(
            [this](bool save, const char* kind,
                   const std::filesystem::path& initialPath, std::string* error) {
                const std::string k(kind);
                auto reqKind = win::tools::WinToolsFileDialogKind::OpenEntity;
                if (k == "entity") {
                    reqKind = save ? win::tools::WinToolsFileDialogKind::SaveEntityAs
                                   : win::tools::WinToolsFileDialogKind::OpenEntity;
                } else if (k == "animation") {
                    reqKind = win::tools::WinToolsFileDialogKind::OpenAnimation;
                } else if (k == "character") {
                    reqKind = win::tools::WinToolsFileDialogKind::OpenCharacter;
                }
                return invokeNativeDialog(m_window.getRenderWindow(), {reqKind, initialPath}, error);
            });

        m_entityWorkspace.setOnOpenCharacter([this](const std::filesystem::path& path) {
            std::string err;
            if (m_fighterWorkspace.loadFile(path, &err)) {
                m_navigation.showFightingCharacter();
            } else {
                m_homeStatus = err;
            }
        });

        m_fighterWorkspace.setFilePicker(
            [this](bool save, const char* kind,
                   const std::filesystem::path& initialPath, std::string* error) {
                const std::string k(kind);
                auto reqKind = win::tools::WinToolsFileDialogKind::OpenCharacter;
                if (k == "character") {
                    reqKind = save ? win::tools::WinToolsFileDialogKind::SaveCharacterAs
                                   : win::tools::WinToolsFileDialogKind::OpenCharacter;
                } else if (k == "animation") {
                    reqKind = win::tools::WinToolsFileDialogKind::OpenAnimation;
                }
                return invokeNativeDialog(m_window.getRenderWindow(), {reqKind, initialPath}, error);
            });

        m_editor.setFilePickers(
            [this](bool save, const char* kind,
                   const std::filesystem::path& initialPath, std::string* error) {
                const std::string k = kind ? kind : "";
                auto reqKind = win::tools::WinToolsFileDialogKind::OpenImageFile;
                if (k == "packed_sheet") {
                    reqKind = win::tools::WinToolsFileDialogKind::SavePackedSheet;
                } else if (k == "palette") {
                    reqKind = save ? win::tools::WinToolsFileDialogKind::SavePaletteAs
                                   : win::tools::WinToolsFileDialogKind::OpenPalette;
                } else if (k == "cutter") {
                    reqKind = save ? win::tools::WinToolsFileDialogKind::SaveCutterJson
                                   : win::tools::WinToolsFileDialogKind::OpenCutterJson;
                } else {
                    reqKind = win::tools::WinToolsFileDialogKind::OpenImageFile;
                }
                return invokeNativeDialog(m_window.getRenderWindow(), {reqKind, initialPath}, error);
            },
            [this](std::string* error) -> std::vector<std::filesystem::path> {
#ifdef _WIN32
                std::string localError;
                auto picked = chooseFiles(
                    m_window.getRenderWindow().getNativeHandle(),
                    L"Select frame image(s)",
                    ImageFileFilters,
                    localError);
                if (error) *error = std::move(localError);
                return picked ? std::move(*picked) : std::vector<std::filesystem::path>{};
#else
                if (error) *error = "Native multi-file dialogs are only available on Windows";
                return {};
#endif
            });
    }

    void onEnter() override {}
    void onExit() override {
        m_fighterWorkspace.exitLiveTest();
        m_audioConnector.stopAll();
    }

    void update(float& dt) override {
        if (!g_droppedFiles.empty()) {
            const auto files = std::move(g_droppedFiles);
            g_droppedFiles.clear();
            openDroppedFiles(files);
        }
        if (m_dropStatusTime > 0.f) m_dropStatusTime -= dt;
        m_audioConnector.update();
        switch (m_navigation.current()) {
        case win::tools::WinToolsDestination::Animation:
            m_editor.update(dt);
            break;
        case win::tools::WinToolsDestination::Entity:
            m_entityWorkspace.update(dt);
            break;
        case win::tools::WinToolsDestination::FightingCharacter:
            m_fighterWorkspace.update(dt);
            break;
        case win::tools::WinToolsDestination::Particles:
            m_particleConnector.update(dt);
            break;
        case win::tools::WinToolsDestination::DataStudio:
            m_dataStudio.update(dt);
            break;
        default:
            break;
        }
    }

    void handleEvents(const sf::Event& event) override {
        if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
            if (key->code == sf::Keyboard::Key::Escape) {
                if (m_showHistoryPanel) {
                    m_showHistoryPanel = false;
                    return;
                }
                if (m_navigation.current() != win::tools::WinToolsDestination::Home) {
                    if (m_navigation.current() == win::tools::WinToolsDestination::FightingCharacter &&
                        m_fighterWorkspace.isLiveTestActive()) {
                        m_fighterWorkspace.exitLiveTest();
                        return;
                    }
                    m_mapPanActive = false;
                    m_navigation.showHome();
                    return;
                }
            }
            // Raccourcis globaux Annuler / Rétablir (fonctionnent dans tous les onglets hors saisie texte)
            const sf::Keyboard::Key resolvedKey =
                (key->code != sf::Keyboard::Key::Unknown)
                    ? key->code
                    : sf::Keyboard::localize(key->scancode);
            if (!ImGui::GetIO().WantTextInput && key->control) {
                if (resolvedKey == sf::Keyboard::Key::Z) {
                    if (key->shift) redoActiveWorkspace();
                    else undoActiveWorkspace();
                    return;
                }
                if (resolvedKey == sf::Keyboard::Key::Y) {
                    redoActiveWorkspace();
                    return;
                }
                if (resolvedKey == sf::Keyboard::Key::H) {
                    m_showHistoryPanel = !m_showHistoryPanel;
                    return;
                }
            }
            if (!ImGui::GetIO().WantTextInput && key->control &&
                key->code == sf::Keyboard::Key::O &&
                m_navigation.current() == win::tools::WinToolsDestination::Animation) {
                openAnimationDialog(m_window.getRenderWindow());
                return;
            }
            if (!ImGui::GetIO().WantTextInput && key->control &&
                key->shift && key->code == sf::Keyboard::Key::S &&
                m_navigation.current() == win::tools::WinToolsDestination::Animation) {
                saveAnimationAsDialog(m_window.getRenderWindow());
                return;
            }
            if (!ImGui::GetIO().WantTextInput && key->control &&
                key->code == sf::Keyboard::Key::S &&
                m_navigation.current() == win::tools::WinToolsDestination::Animation &&
                m_editor.requiresSaveAs()) {
                saveAnimationAsDialog(m_window.getRenderWindow());
                return;
            }
        }

        switch (m_navigation.current()) {
        case win::tools::WinToolsDestination::Animation:
            m_editor.handleEvent(event);
            break;
        case win::tools::WinToolsDestination::EntityLevel:
            handleEntityLevelEvent(event);
            break;
        case win::tools::WinToolsDestination::FightingCharacter:
            m_fighterWorkspace.handleEvent(event, m_window.getRenderWindow());
            break;
        case win::tools::WinToolsDestination::Particles:
            m_particleConnector.handleEvent(event);
            break;
        default:
            break;
        }
    }

    void render(sf::RenderWindow& window) override {
        applyStudioThemeOnce();
        const float menuBarH = ImGui::GetFrameHeight();
        renderMainMenuBar(window);
        const float tabBarH = renderTabBar(window, menuBarH);
        const float topInset = menuBarH + tabBarH;
        m_topInset = topInset;

        m_editor.setTopInset(topInset);
        m_entityWorkspace.setTopInset(topInset);
        renderDropStatus();
        m_fighterWorkspace.setTopInset(topInset);
        m_audioConnector.setTopInset(topInset);
        m_particleConnector.setTopInset(topInset);
        m_dataStudio.setTopInset(topInset);

        switch (m_navigation.current()) {
        case win::tools::WinToolsDestination::Home:
            renderHome(window, topInset);
            break;
        case win::tools::WinToolsDestination::Animation:
            m_editor.renderPreview(window);
            m_editor.renderUi();
            break;
        case win::tools::WinToolsDestination::Entity:
            m_entityWorkspace.renderPreview(window);
            m_entityWorkspace.renderUi();
            break;
        case win::tools::WinToolsDestination::FightingCharacter:
            m_fighterWorkspace.renderPreview(window);
            m_fighterWorkspace.renderUi();
            break;
        case win::tools::WinToolsDestination::AudioBank:
            m_audioConnector.renderUi();
            break;
        case win::tools::WinToolsDestination::Particles:
            m_particleConnector.renderPreview(window);
            m_particleConnector.renderUi();
            break;
        case win::tools::WinToolsDestination::EntityLevel:
            renderEntityLevel(window, topInset);
            break;
        case win::tools::WinToolsDestination::DataStudio:
            m_dataStudio.renderUi();
            break;
        }

        if (m_showHistoryPanel) {
            renderHistoryPanel(topInset);
        }
    }

private:
    win::tools::AnimEditor& m_editor;
    win::AudioManager m_audioManager;
    win::tools::AudioConnectorWorkspace m_audioConnector;
    win::tools::ParticleConnectorWorkspace m_particleConnector;
    win::tools::EntityWorkspace m_entityWorkspace;
    win::tools::FightingCharacterWorkspace m_fighterWorkspace;
    win::tools::DataStudioWorkspace m_dataStudio;
    win::tools::LabeledHistory<win::tools::RoomAssembly::Snapshot> m_assemblyHistory;
    win::tools::RoomAssembly::Snapshot m_assemblyDragSnapshot;
    bool m_showHistoryPanel = false;

    std::filesystem::path m_initialClip;
    std::filesystem::path m_basePreset;
    bool m_initialClipAttempted = false;
    bool m_themeApplied = false;

    win::tools::TiledMapWorkspace m_tiledMapWorkspace;
    win::tools::TiledMapViewport m_mapViewport;
    win::tools::WinToolsNavigation m_navigation;
    std::array<char, 256> m_entityName{};
    std::array<char, 256> m_entityType{};
    std::array<char, 512> m_entityAssetRef{};
    sf::Vector2f m_placementPosition{};
    std::size_t m_selectedMapObject = 0;
    bool m_showMapAxes = true;
    bool m_showMapMarkers = true;
    bool m_showMapCollisions = false;
    bool m_mapSnapEnabled = true;
    float m_mapGridStep = 32.f;
    bool m_fitMapPending = false;
    bool m_spaceDown = false;
    bool m_mapPanActive = false;
    bool m_mapClickPending = false;
    bool m_assemblyMode = false;
    bool m_assemblyFitPending = false;
    bool m_selectAssemblyTab = false;
    int m_selectedAssemblyRoom = -1;
    bool m_draggingAssemblyRoom = false;
    sf::Vector2f m_roomDragOffset{};
    int m_draggingRuntimeEntity = -1;
    sf::Vector2f m_entityDragOffset{};
    // Aperçu procédural grille win::Dungeon::Generator
    win::Dungeon::Params m_dungeonParams{};
    win::Dungeon::Level m_dungeonLevel{};
    bool m_dungeonGenerated = false;
    std::vector<win::Dungeon::Placement> m_dungeonPlacements;
    bool m_dungeonCaveMode = false;
    std::string m_dropStatus;
    float m_dropStatusTime = 0.f;
    win::tools::RoomAssembly m_assembly;
    win::tools::TiledMapViewport m_assemblyViewport;
    std::array<char, 512> m_assemblyPath{};
    std::string m_assemblyStatus;
    sf::Vector2i m_lastPanPoint{};
    std::string m_levelStatus;
    std::string m_homeStatus;
    float m_topInset = 48.f;
    win::tools::WinToolsDestination m_lastTabSelection = win::tools::WinToolsDestination::Home;

    void applyStudioThemeOnce() {
        if (m_themeApplied) return;
        m_themeApplied = true;
        ImGui::StyleColorsDark();
        ImGuiStyle& style = ImGui::GetStyle();
        style.WindowPadding = ImVec2(12.f, 10.f);
        style.FramePadding = ImVec2(9.f, 5.f);
        style.ItemSpacing = ImVec2(8.f, 6.f);
        style.FrameRounding = 4.f;
        style.ChildRounding = 6.f;
        style.GrabRounding = 4.f;
        style.TabRounding = 4.f;
        ImVec4* c = style.Colors;
        c[ImGuiCol_WindowBg] = ImVec4(0.075f, 0.090f, 0.118f, 1.f);
        c[ImGuiCol_ChildBg] = ImVec4(0.094f, 0.114f, 0.149f, 1.f);
        c[ImGuiCol_Border] = ImVec4(0.20f, 0.27f, 0.35f, 0.85f);
        c[ImGuiCol_FrameBg] = ImVec4(0.13f, 0.17f, 0.23f, 1.f);
        c[ImGuiCol_FrameBgHovered] = ImVec4(0.17f, 0.29f, 0.40f, 1.f);
        c[ImGuiCol_Button] = ImVec4(0.13f, 0.23f, 0.32f, 1.f);
        c[ImGuiCol_ButtonHovered] = ImVec4(0.15f, 0.41f, 0.56f, 1.f);
        c[ImGuiCol_ButtonActive] = ImVec4(0.08f, 0.49f, 0.52f, 1.f);
        c[ImGuiCol_Header] = ImVec4(0.11f, 0.29f, 0.42f, 1.f);
        c[ImGuiCol_HeaderHovered] = ImVec4(0.14f, 0.38f, 0.52f, 1.f);
        c[ImGuiCol_Tab] = ImVec4(0.10f, 0.16f, 0.23f, 1.f);
        c[ImGuiCol_TabHovered] = ImVec4(0.15f, 0.38f, 0.50f, 1.f);
        c[ImGuiCol_TabSelected] = ImVec4(0.11f, 0.33f, 0.43f, 1.f);
    }

    static std::optional<std::filesystem::path> invokeNativeDialog(
        sf::RenderWindow& window,
        const win::tools::WinToolsFileDialogRequest& dialogRequest,
        std::string* dialogError) {
#ifdef _WIN32
        std::string localError;
        std::optional<std::filesystem::path> path;
        switch (dialogRequest.kind) {
        case win::tools::WinToolsFileDialogKind::OpenAnimation:
            path = chooseFile(window.getNativeHandle(), false, L"Open animation clip",
                              AnimationClipFileFilters, L"json", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::SaveAnimationAs:
            path = chooseFile(window.getNativeHandle(), true, L"Save animation clip",
                              AnimationClipFileFilters, L"anim.json", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::OpenTiledMap:
            path = chooseFile(window.getNativeHandle(), false, L"Open Tiled map",
                              TiledMapFileFilters, L"tmx", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::OpenEntity:
            path = chooseFile(window.getNativeHandle(), false, L"Open WinTools entity",
                              EntityFileFilters, L"wtentity.json", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::SaveEntityAs:
            path = chooseFile(window.getNativeHandle(), true, L"Save WinTools entity",
                              EntityFileFilters, L"wtentity.json", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::OpenCharacter:
            path = chooseFile(window.getNativeHandle(), false, L"Open FightingCharacter",
                              CharacterFileFilters, L"json", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::SaveCharacterAs:
            path = chooseFile(window.getNativeHandle(), true, L"Save FightingCharacter",
                              CharacterFileFilters, L"fighter.json", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::OpenAudioFile:
            path = chooseFile(window.getNativeHandle(), false, L"Select audio file",
                              AudioFileFilters, L"wav", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::OpenAudioBank:
            path = chooseFile(window.getNativeHandle(), false, L"Open audio bank",
                              AudioBankFileFilters, L"audiobank.json", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::SaveAudioBankAs:
            path = chooseFile(window.getNativeHandle(), true, L"Save audio bank",
                              AudioBankFileFilters, L"audiobank.json", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::OpenParticleFile:
            path = chooseFile(window.getNativeHandle(), false, L"Open particle config",
                              ParticleFileFilters, L"json", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::SaveParticleFileAs:
            path = chooseFile(window.getNativeHandle(), true, L"Save particle config",
                              ParticleFileFilters, L"json", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::OpenImageFile:
            path = chooseFile(window.getNativeHandle(), false, L"Open image file",
                              ImageFileFilters, L"png", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::SavePackedSheet:
            path = chooseFile(window.getNativeHandle(), true, L"Save packed spritesheet PNG",
                              PngFileFilters, L"png", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::OpenPalette:
            path = chooseFile(window.getNativeHandle(), false, L"Open WinTools palette",
                              PaletteFileFilters, L"wtpal.json", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::SavePaletteAs:
            path = chooseFile(window.getNativeHandle(), true, L"Save WinTools palette",
                              PaletteFileFilters, L"wtpal.json", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::OpenCutterJson:
            path = chooseFile(window.getNativeHandle(), false, L"Import SpriteSheetCutter JSON",
                              CutterFileFilters, L"json", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::SaveCutterJson:
            path = chooseFile(window.getNativeHandle(), true, L"Export SpriteSheetCutter JSON",
                              CutterFileFilters, L"json", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::SaveAudioFileAs:
            path = chooseFile(window.getNativeHandle(), true, L"Exporter fichier audio",
                              AudioExportFileFilters, L"wav", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::OpenLayoutFile:
            path = chooseFile(window.getNativeHandle(), false, L"Ouvrir assemblage Tiled",
                              LayoutFileFilters, L"wtlayout.json", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::SaveLayoutFileAs:
            path = chooseFile(window.getNativeHandle(), true, L"Sauvegarder assemblage Tiled",
                              LayoutFileFilters, L"wtlayout.json", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::OpenDataStudioFile:
            path = chooseFile(window.getNativeHandle(), false, L"Ouvrir données Studio",
                              DataStudioFileFilters, L"wtdata.json", dialogRequest.initialPath, localError);
            break;
        case win::tools::WinToolsFileDialogKind::SaveDataStudioFileAs:
            path = chooseFile(window.getNativeHandle(), true, L"Sauvegarder données Studio",
                              DataStudioFileFilters, L"wtdata.json", dialogRequest.initialPath, localError);
            break;
        }
        if (dialogError) *dialogError = std::move(localError);
        return path;
#else
        (void)window;
        (void)dialogRequest;
        if (dialogError) *dialogError = "Native file dialogs are only available on Windows";
        return std::nullopt;
#endif
    }

    template <typename SelectionHandler>
    bool runFileDialog(sf::RenderWindow& window,
                       const win::tools::WinToolsFileDialogRequest& request,
                       SelectionHandler&& handleSelection,
                       std::string& error) {
        win::tools::WinToolsFileDialogProvider provider =
            [&window](const win::tools::WinToolsFileDialogRequest& dialogRequest,
                      std::string* dialogError) {
                return invokeNativeDialog(window, dialogRequest, dialogError);
            };
        return win::tools::chooseAndHandleFile(
            provider, request, std::forward<SelectionHandler>(handleSelection), &error);
    }

    void enterAnimation() {
        m_navigation.showAnimation();
        if (!m_initialClipAttempted && !m_initialClip.empty()) {
            m_initialClipAttempted = true;
            std::string error;
            if (!m_editor.loadFile(m_initialClip, &error)) {
                m_homeStatus = "Could not open animation clip: " + error;
            }
        }
    }

    void startNewEmptyAnimation() {
        m_editor.createEmpty();
        m_initialClipAttempted = true;
        m_homeStatus.clear();
        m_navigation.showAnimation();
    }

    void startAnimationFromBasePreset() {
        std::string error;
        if (!m_editor.createFromPreset(m_basePreset, &error)) {
            m_homeStatus = error;
            return;
        }
        m_initialClipAttempted = true;
        m_homeStatus.clear();
        m_navigation.showAnimation();
    }

    void openAnimationDialog(sf::RenderWindow& window) {
        const win::tools::WinToolsFileDialogRequest request{
            win::tools::WinToolsFileDialogKind::OpenAnimation,
            m_editor.getClipPath()
        };
        std::string error;
        const bool opened = runFileDialog(
            window, request,
            [this](const std::filesystem::path& path, std::string* loadError) {
                if (!m_editor.loadFile(path, loadError)) return false;
                m_initialClipAttempted = true;
                m_homeStatus.clear();
                m_navigation.showAnimation();
                return true;
            },
            error);
        if (!opened && !error.empty()) m_homeStatus = error;
    }

    void saveAnimationAsDialog(sf::RenderWindow& window) {
        if (!m_editor.hasClip()) {
            m_homeStatus = "Créez ou ouvrez une animation avant d'enregistrer sous.";
            return;
        }
        std::filesystem::path initialPath = m_editor.getClipPath();
        if (m_editor.requiresSaveAs()) {
            initialPath = std::filesystem::current_path() / "New Animation.anim.json";
        }
        const win::tools::WinToolsFileDialogRequest request{
            win::tools::WinToolsFileDialogKind::SaveAnimationAs, std::move(initialPath)
        };
        std::string error;
        const bool saved = runFileDialog(
            window, request,
            [this](const std::filesystem::path& path, std::string* saveError) {
                return m_editor.saveFileAs(path, saveError);
            },
            error);
        if (!saved && !error.empty()) m_homeStatus = error;
        else if (saved) m_homeStatus.clear();
    }

    void openEntityFromHome(sf::RenderWindow& window) {
        std::string error;
        if (auto p = invokeNativeDialog(window,
                {win::tools::WinToolsFileDialogKind::OpenEntity, m_entityWorkspace.getPath()}, &error)) {
            if (m_entityWorkspace.loadFile(*p, &error)) {
                m_navigation.showEntity();
            } else {
                m_homeStatus = error;
            }
        } else if (!error.empty()) {
            m_homeStatus = error;
        }
    }

    void openDroppedFiles(const std::vector<std::filesystem::path>& files) {
        using Kind = win::tools::DroppedFileKind;
        std::vector<std::filesystem::path> images;
        std::vector<std::filesystem::path> maps;
        std::string report;
        const auto note = [&report](const std::string& line) {
            if (!report.empty()) report += '\n';
            report += line;
        };
        for (const auto& file : files) {
            const std::string name = file.filename().u8string();
            std::string error;
            switch (win::tools::classifyDroppedFile(file)) {
            case Kind::Image: images.push_back(file); break;
            case Kind::TiledMap: maps.push_back(file); break;
            case Kind::Animation:
                if (m_editor.isDirty()) { note(name + " : enregistrez d'abord l'animation en cours."); break; }
                if (!m_editor.loadFile(file, &error)) { note(name + " : " + error); break; }
                m_initialClipAttempted = true;
                m_navigation.showAnimation();
                break;
            case Kind::Entity:
                if (m_entityWorkspace.isDirty()) { note(name + " : enregistrez d'abord l'entité en cours."); break; }
                if (!m_entityWorkspace.loadFile(file, &error)) { note(name + " : " + error); break; }
                m_navigation.showEntity();
                break;
            case Kind::Fighter:
                if (m_fighterWorkspace.isDirty()) { note(name + " : enregistrez d'abord le combattant en cours."); break; }
                if (!m_fighterWorkspace.loadFile(file, &error)) { note(name + " : " + error); break; }
                m_navigation.showFightingCharacter();
                break;
            case Kind::Audio:
                if (!m_audioConnector.addReference(file, win::SoundCategory::SFX, &error)) {
                    note(name + " : " + error);
                    break;
                }
                m_navigation.showAudioBank();
                break;
            case Kind::Particles:
                if (!m_particleConnector.loadConfigFile(file, &error)) { note(name + " : " + error); break; }
                m_navigation.showParticles();
                break;
            case Kind::DataStudio:
                if (!m_dataStudio.loadFile(file, &error)) { note(name + " : " + error); break; }
                m_navigation.showDataStudio();
                break;
            case Kind::Unknown: note(name + " : type de fichier non pris en charge."); break;
            }
        }
        if (!images.empty()) {
            std::string error;
            // Une seule image dans un clip vide : planche à découper. Sinon : une frame par image.
            const bool sheet = images.size() == 1 && !m_editor.hasFrames();
            const bool ok = sheet ? m_editor.loadSpriteSheet(images.front(), &error)
                                  : m_editor.appendImagesAsFrames(images, &error);
            if (ok) {
                m_initialClipAttempted = true;
                m_navigation.showAnimation();
                note(sheet ? "Planche chargée." : std::to_string(images.size()) + " image(s) ajoutée(s) comme frames.");
            } else {
                note(error);
            }
        }
        if (!maps.empty()) {
            // Plusieurs cartes, ou onglet Assemblage actif : elles deviennent des modèles de salles.
            if (maps.size() > 1 || (m_assemblyMode &&
                    m_navigation.current() == win::tools::WinToolsDestination::EntityLevel)) {
                for (const auto& map : maps) {
                    addAssemblyTemplate(map);
                    note(m_assemblyStatus);
                }
                if (maps.size() > 1 && !m_assembly.hasResult()) {
                    std::string placeErr;
                    if (m_assembly.placeAllTemplatesSideBySide(32.f, &placeErr) > 0) {
                        m_assemblyFitPending = true;
                        note("Salles placées côte à côte (déplaçables à la souris).");
                    }
                }
                m_selectAssemblyTab = !m_assemblyMode;
                m_navigation.showEntityLevel();
            } else if (loadTiledMap(maps.front()); m_tiledMapWorkspace.isLoaded()) {
                m_navigation.showEntityLevel();
                note("Carte chargée : " + maps.front().filename().u8string());
            } else {
                note("Impossible de charger " + maps.front().filename().u8string());
            }
        }
        m_dropStatus = report;
        m_dropStatusTime = report.empty() ? 0.f : 6.f;
    }

    void renderDropStatus() {
        if (m_dropStatusTime <= 0.f) return;
        const ImVec2 display = ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowPos(ImVec2(display.x * 0.5f, display.y - 20.f), ImGuiCond_Always, ImVec2(0.5f, 1.f));
        if (ImGui::Begin("##depot", nullptr,
                         ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                         ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs |
                         ImGuiWindowFlags_NoFocusOnAppearing)) {
            ImGui::TextUnformatted(m_dropStatus.c_str());
        }
        ImGui::End();
    }

    void openCharacterFromHome(sf::RenderWindow& window) {
        std::string error;
        if (auto p = invokeNativeDialog(window,
                {win::tools::WinToolsFileDialogKind::OpenCharacter, m_fighterWorkspace.getPath()}, &error)) {
            if (m_fighterWorkspace.loadFile(*p, &error)) {
                m_navigation.showFightingCharacter();
            } else {
                m_homeStatus = error;
            }
        } else if (!error.empty()) {
            m_homeStatus = error;
        }
    }

    void openTiledMapDialog(sf::RenderWindow& window) {
        const win::tools::WinToolsFileDialogRequest request{
            win::tools::WinToolsFileDialogKind::OpenTiledMap,
            m_tiledMapWorkspace.getPath()
        };
        std::string error;
        const bool loaded = runFileDialog(
            window, request,
            [this](const std::filesystem::path& path, std::string*) {
                loadTiledMap(path);
                if (!m_tiledMapWorkspace.isLoaded()) return false;
                m_navigation.showEntityLevel();
                return true;
            },
            error);
        if (!loaded && !error.empty()) m_levelStatus = error;
    }

    void renderMainMenuBar(sf::RenderWindow& window) {
        if (!ImGui::BeginMainMenuBar()) return;
        const auto dest = m_navigation.current();

        if (ImGui::MenuItem("Accueil", "Esc", dest == win::tools::WinToolsDestination::Home)) {
            m_mapPanActive = false;
            m_navigation.showHome();
        }
        ImGui::Separator();
        if (ImGui::BeginMenu("Ateliers")) {
            if (ImGui::MenuItem("Animation", nullptr, dest == win::tools::WinToolsDestination::Animation)) {
                enterAnimation();
            }
            if (ImGui::MenuItem("Entité (.wtentity.json)", nullptr, dest == win::tools::WinToolsDestination::Entity)) {
                m_navigation.showEntity();
            }
            if (ImGui::MenuItem("FightingCharacter (WinEngine Fighting)", nullptr, dest == win::tools::WinToolsDestination::FightingCharacter)) {
                m_navigation.showFightingCharacter();
            }
            if (ImGui::MenuItem("Niveau Tiled (.tmx)", nullptr, dest == win::tools::WinToolsDestination::EntityLevel)) {
                m_navigation.showEntityLevel();
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Connecteur Audio (AudioManager)", nullptr, dest == win::tools::WinToolsDestination::AudioBank)) {
                m_navigation.showAudioBank();
            }
            if (ImGui::MenuItem("Connecteur Particules / VFX", nullptr, dest == win::tools::WinToolsDestination::Particles)) {
                m_navigation.showParticles();
            }
            if (ImGui::MenuItem("Studio Données & Custom", nullptr, dest == win::tools::WinToolsDestination::DataStudio)) {
                m_navigation.showDataStudio();
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Édition")) {
            if (ImGui::MenuItem("Annuler", "Ctrl+Z")) undoActiveWorkspace();
            if (ImGui::MenuItem("Rétablir", "Ctrl+Y / Ctrl+Shift+Z")) redoActiveWorkspace();
            ImGui::Separator();
            ImGui::MenuItem("Panneau Historique", "Ctrl+H", &m_showHistoryPanel);
            if (ImGui::MenuItem("Effacer l'historique actif")) clearActiveHistory();
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Fichier")) {
            if (ImGui::MenuItem("Nouvelle animation (vide)")) startNewEmptyAnimation();
            if (ImGui::MenuItem("Charger exemple Idle (preset)")) startAnimationFromBasePreset();
            if (ImGui::MenuItem("Ouvrir animation...")) openAnimationDialog(window);
            if (ImGui::MenuItem("Enregistrer animation", "Ctrl+S", false,
                                m_editor.hasClip() && !m_editor.requiresSaveAs())) {
                std::string error;
                if (!m_editor.saveFile(&error)) m_homeStatus = error;
            }
            if (ImGui::MenuItem("Enregistrer animation sous...", "Ctrl+Shift+S", false, m_editor.hasClip())) {
                saveAnimationAsDialog(window);
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Nouvelle entité")) {
                m_entityWorkspace.newEntity();
                m_navigation.showEntity();
            }
            if (ImGui::MenuItem("Ouvrir entité...")) openEntityFromHome(window);
            if (ImGui::MenuItem("Nouveau FightingCharacter (vide)")) {
                m_fighterWorkspace.newCharacter();
                m_navigation.showFightingCharacter();
            }
            if (ImGui::MenuItem("Ouvrir FightingCharacter...")) openCharacterFromHome(window);
            if (ImGui::MenuItem("Studio Données & Custom")) {
                m_navigation.showDataStudio();
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Ouvrir carte Tiled (.tmx)...")) openTiledMapDialog(window);
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Affichage")) {
            ImGui::MenuItem("Historique (Undo / Redo)", "Ctrl+H", &m_showHistoryPanel);
            ImGui::Separator();
            if (ImGui::MenuItem("Reset vue animation", nullptr, false,
                                dest == win::tools::WinToolsDestination::Animation && m_editor.hasClip())) {
                m_editor.resetView();
            }
            if (ImGui::MenuItem("Vue sur l'origine (0,0)", nullptr, false,
                                dest == win::tools::WinToolsDestination::EntityLevel && m_tiledMapWorkspace.isLoaded())) {
                m_mapViewport.reset();
            }
            if (ImGui::MenuItem("Recadrer carte Tiled", nullptr, false,
                                dest == win::tools::WinToolsDestination::EntityLevel && m_tiledMapWorkspace.isLoaded())) {
                m_mapViewport.fitToMap();
            }
            ImGui::MenuItem("Axes X/Y sur carte Tiled", nullptr, &m_showMapAxes,
                            dest == win::tools::WinToolsDestination::EntityLevel);
            ImGui::EndMenu();
        }

        if (ImGui::SmallButton("Annuler")) undoActiveWorkspace();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Annuler (Ctrl+Z)");
        if (ImGui::SmallButton("Rétablir")) redoActiveWorkspace();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Rétablir (Ctrl+Y / Ctrl+Shift+Z)");
        if (ImGui::SmallButton(m_showHistoryPanel ? "Historique [ON]" : "Historique")) {
            m_showHistoryPanel = !m_showHistoryPanel;
        }

        const char* activeLabel = "Accueil";
        switch (dest) {
        case win::tools::WinToolsDestination::Animation: activeLabel = "Animation"; break;
        case win::tools::WinToolsDestination::Entity: activeLabel = "Entité"; break;
        case win::tools::WinToolsDestination::FightingCharacter:
            activeLabel = m_fighterWorkspace.isLiveTestActive()
                ? "FightingCharacter  |  TEST LIVE"
                : "FightingCharacter";
            break;
        case win::tools::WinToolsDestination::EntityLevel: activeLabel = "Niveau Tiled (.tmx)"; break;
        case win::tools::WinToolsDestination::AudioBank: activeLabel = "Studio Audio"; break;
        case win::tools::WinToolsDestination::Particles: activeLabel = "Particules / VFX"; break;
        case win::tools::WinToolsDestination::DataStudio: activeLabel = "Données & Custom"; break;
        default: break;
        }
        ImGui::Separator();
        ImGui::TextDisabled("WinTools  >  %s", activeLabel);
        ImGui::EndMainMenuBar();
    }

    win::tools::WorkspaceHistoryView activeHistoryView() const {
        switch (m_navigation.current()) {
        case win::tools::WinToolsDestination::Animation: return m_editor.historyView();
        case win::tools::WinToolsDestination::Entity: return m_entityWorkspace.historyView();
        case win::tools::WinToolsDestination::FightingCharacter: return m_fighterWorkspace.historyView();
        case win::tools::WinToolsDestination::AudioBank: return m_audioConnector.historyView();
        case win::tools::WinToolsDestination::Particles: return m_particleConnector.historyView();
        case win::tools::WinToolsDestination::EntityLevel: return m_assemblyHistory.makeView("Assemblage Tiled");
        case win::tools::WinToolsDestination::DataStudio: return m_dataStudio.historyView();
        default: return {"Accueil", false, false, {}, {}};
        }
    }

    void undoActiveWorkspace() {
        switch (m_navigation.current()) {
        case win::tools::WinToolsDestination::Animation: m_editor.undo(); break;
        case win::tools::WinToolsDestination::Entity: m_entityWorkspace.undo(); break;
        case win::tools::WinToolsDestination::FightingCharacter: m_fighterWorkspace.undo(); break;
        case win::tools::WinToolsDestination::AudioBank: m_audioConnector.undo(); break;
        case win::tools::WinToolsDestination::Particles: m_particleConnector.undo(); break;
        case win::tools::WinToolsDestination::EntityLevel: {
            win::tools::RoomAssembly::Snapshot restored;
            if (m_assemblyHistory.undo(m_assembly.captureSnapshot(), restored)) {
                m_assembly.applySnapshot(restored);
                m_selectedAssemblyRoom = -1;
                m_assemblyStatus = "Action assemblage annulée.";
            }
            break;
        }
        case win::tools::WinToolsDestination::DataStudio: m_dataStudio.undo(); break;
        default: break;
        }
    }

    void redoActiveWorkspace() {
        switch (m_navigation.current()) {
        case win::tools::WinToolsDestination::Animation: m_editor.redo(); break;
        case win::tools::WinToolsDestination::Entity: m_entityWorkspace.redo(); break;
        case win::tools::WinToolsDestination::FightingCharacter: m_fighterWorkspace.redo(); break;
        case win::tools::WinToolsDestination::AudioBank: m_audioConnector.redo(); break;
        case win::tools::WinToolsDestination::Particles: m_particleConnector.redo(); break;
        case win::tools::WinToolsDestination::EntityLevel: {
            win::tools::RoomAssembly::Snapshot restored;
            if (m_assemblyHistory.redo(m_assembly.captureSnapshot(), restored)) {
                m_assembly.applySnapshot(restored);
                m_selectedAssemblyRoom = -1;
                m_assemblyStatus = "Action assemblage rétablie.";
            }
            break;
        }
        case win::tools::WinToolsDestination::DataStudio: m_dataStudio.redo(); break;
        default: break;
        }
    }

    void clearActiveHistory() {
        switch (m_navigation.current()) {
        case win::tools::WinToolsDestination::Animation: m_editor.clearHistory(); break;
        case win::tools::WinToolsDestination::Entity: m_entityWorkspace.clearHistory(); break;
        case win::tools::WinToolsDestination::FightingCharacter: m_fighterWorkspace.clearHistory(); break;
        case win::tools::WinToolsDestination::AudioBank: m_audioConnector.clearHistory(); break;
        case win::tools::WinToolsDestination::Particles: m_particleConnector.clearHistory(); break;
        case win::tools::WinToolsDestination::EntityLevel: m_assemblyHistory.clear(); break;
        case win::tools::WinToolsDestination::DataStudio: m_dataStudio.clearHistory(); break;
        default: break;
        }
    }

    void jumpActiveUndo(std::size_t idx) {
        switch (m_navigation.current()) {
        case win::tools::WinToolsDestination::Animation: m_editor.jumpToUndo(idx); break;
        case win::tools::WinToolsDestination::Entity: m_entityWorkspace.jumpToUndo(idx); break;
        case win::tools::WinToolsDestination::FightingCharacter: m_fighterWorkspace.jumpToUndo(idx); break;
        case win::tools::WinToolsDestination::AudioBank: m_audioConnector.jumpToUndo(idx); break;
        case win::tools::WinToolsDestination::Particles: m_particleConnector.jumpToUndo(idx); break;
        case win::tools::WinToolsDestination::EntityLevel: {
            win::tools::RoomAssembly::Snapshot restored;
            if (m_assemblyHistory.jumpToUndo(idx, m_assembly.captureSnapshot(), restored)) {
                m_assembly.applySnapshot(restored);
                m_selectedAssemblyRoom = -1;
            }
            break;
        }
        case win::tools::WinToolsDestination::DataStudio: m_dataStudio.jumpToUndo(idx); break;
        default: break;
        }
    }

    void jumpActiveRedo(std::size_t idx) {
        switch (m_navigation.current()) {
        case win::tools::WinToolsDestination::Animation: m_editor.jumpToRedo(idx); break;
        case win::tools::WinToolsDestination::Entity: m_entityWorkspace.jumpToRedo(idx); break;
        case win::tools::WinToolsDestination::FightingCharacter: m_fighterWorkspace.jumpToRedo(idx); break;
        case win::tools::WinToolsDestination::AudioBank: m_audioConnector.jumpToRedo(idx); break;
        case win::tools::WinToolsDestination::Particles: m_particleConnector.jumpToRedo(idx); break;
        case win::tools::WinToolsDestination::EntityLevel: {
            win::tools::RoomAssembly::Snapshot restored;
            if (m_assemblyHistory.jumpToRedo(idx, m_assembly.captureSnapshot(), restored)) {
                m_assembly.applySnapshot(restored);
                m_selectedAssemblyRoom = -1;
            }
            break;
        }
        case win::tools::WinToolsDestination::DataStudio: m_dataStudio.jumpToRedo(idx); break;
        default: break;
        }
    }

    void renderHistoryPanel(float topInset) {
        const ImVec2 ds = ImGui::GetIO().DisplaySize;
        const float w = 290.f;
        const float h = std::min(440.f, std::max(220.f, ds.y - topInset - 36.f));
        ImGui::SetNextWindowPos(ImVec2(ds.x - w - 12.f, topInset + 10.f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(w, h), ImGuiCond_FirstUseEver);
        if (!ImGui::Begin("Historique (Undo / Redo)", &m_showHistoryPanel, ImGuiWindowFlags_NoCollapse)) {
            ImGui::End();
            return;
        }
        const auto view = activeHistoryView();
        ImGui::Text("Atelier : %s", view.workspaceName.c_str());
        ImGui::BeginDisabled(!view.canUndo);
        if (ImGui::Button("Annuler (Ctrl+Z)")) undoActiveWorkspace();
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!view.canRedo);
        if (ImGui::Button("Rétablir (Ctrl+Y)")) redoActiveWorkspace();
        ImGui::EndDisabled();
        if (ImGui::Button("Effacer l'historique", ImVec2(-1.f, 0.f))) {
            clearActiveHistory();
        }
        ImGui::Separator();
        ImGui::BeginChild("hist-scroll", ImVec2(0.f, 0.f), true);
        if (view.undoEntries.empty() && view.redoEntries.empty()) {
            ImGui::TextDisabled("Aucune action enregistrée dans cet atelier.");
        } else {
            if (!view.undoEntries.empty()) {
                ImGui::TextDisabled("Actions annulables (%zu)", view.undoEntries.size());
                for (std::size_t i = view.undoEntries.size(); i > 0; --i) {
                    const std::size_t idx = i - 1;
                    const auto& e = view.undoEntries[idx];
                    ImGui::PushID(static_cast<int>(idx));
                    const std::string lbl = "[" + e.time + "]  " + e.label;
                    if (ImGui::Selectable(lbl.c_str(), false)) {
                        jumpActiveUndo(idx);
                    }
                    ImGui::PopID();
                }
            }
            ImGui::Separator();
            ImGui::TextColored(ImVec4(0.38f, 0.85f, 1.f, 1.f), "> État actuel");
            if (!view.redoEntries.empty()) {
                ImGui::Separator();
                ImGui::TextDisabled("Actions rétablissables (%zu)", view.redoEntries.size());
                for (std::size_t i = 0; i < view.redoEntries.size(); ++i) {
                    const auto& e = view.redoEntries[i];
                    ImGui::PushID(10000 + static_cast<int>(i));
                    const std::string lbl = "[" + e.time + "]  " + e.label;
                    if (ImGui::Selectable(lbl.c_str(), false)) {
                        jumpActiveRedo(i);
                    }
                    ImGui::PopID();
                }
            }
        }
        ImGui::EndChild();
        ImGui::End();
    }

    bool isDestinationDirty(win::tools::WinToolsDestination dest) const noexcept {
        switch (dest) {
        case win::tools::WinToolsDestination::Animation: return m_editor.isDirty();
        case win::tools::WinToolsDestination::Entity: return m_entityWorkspace.isDirty();
        case win::tools::WinToolsDestination::FightingCharacter: return m_fighterWorkspace.isDirty();
        case win::tools::WinToolsDestination::AudioBank: return m_audioConnector.isDirty();
        case win::tools::WinToolsDestination::DataStudio: return m_dataStudio.isDirty();
        default: return false;
        }
    }

    float renderTabBar(sf::RenderWindow& window, float menuBarHeight) {
        const float barHeight = ImGui::GetFrameHeight() + 6.f;
        const float width = std::max(1.f, ImGui::GetIO().DisplaySize.x);
        (void)window;

        ImGui::SetNextWindowPos(ImVec2(0.f, menuBarHeight), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(width, barHeight), ImGuiCond_Always);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.f, 3.f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.06f, 0.075f, 0.10f, 1.f));

        const ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
            ImGuiWindowFlags_NoSavedSettings;

        if (ImGui::Begin("##WinToolsTabBar", nullptr, flags)) {
            const auto current = m_navigation.current();
            const bool externalSwitch = (current != m_lastTabSelection);
            if (ImGui::BeginTabBar("##wintools-open-tabs",
                                   ImGuiTabBarFlags_Reorderable |
                                       ImGuiTabBarFlags_FittingPolicyScroll)) {
                const ImGuiTabItemFlags homeFlags =
                    (externalSwitch && current == win::tools::WinToolsDestination::Home)
                        ? ImGuiTabItemFlags_SetSelected
                        : ImGuiTabItemFlags_None;
                if (ImGui::BeginTabItem("Accueil##wt-tab-home", nullptr, homeFlags)) {
                    if (!externalSwitch && current != win::tools::WinToolsDestination::Home) {
                        m_mapPanActive = false;
                        m_navigation.showHome();
                    }
                    ImGui::EndTabItem();
                }

                const auto tabs = m_navigation.openTabs();
                for (const auto tab : tabs) {
                    bool keepOpen = true;
                    const bool dirty = isDestinationDirty(tab);
                    const char* baseName = win::tools::destinationTabLabel(tab);
                    char label[128];
                    std::snprintf(label, sizeof(label), "%s%s###wt-tab-%d",
                                  baseName, dirty ? " *" : "", static_cast<int>(tab));
                    const ImGuiTabItemFlags tabFlags =
                        (externalSwitch && current == tab)
                            ? ImGuiTabItemFlags_SetSelected
                            : ImGuiTabItemFlags_None;
                    if (ImGui::BeginTabItem(label, &keepOpen, tabFlags)) {
                        if (!externalSwitch && current != tab) {
                            m_mapPanActive = false;
                            m_navigation.openTab(tab);
                        }
                        ImGui::EndTabItem();
                    }
                    if (!keepOpen) {
                        if (tab == win::tools::WinToolsDestination::FightingCharacter &&
                            m_fighterWorkspace.isLiveTestActive()) {
                            m_fighterWorkspace.exitLiveTest();
                        }
                        if (tab == win::tools::WinToolsDestination::EntityLevel) {
                            m_mapPanActive = false;
                        }
                        m_navigation.closeTab(tab);
                    }
                }
                ImGui::EndTabBar();
            }
            m_lastTabSelection = m_navigation.current();
        }
        ImGui::End();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(2);
        return barHeight;
    }

    void renderHome(sf::RenderWindow& window, float topInset) {
        const sf::Vector2u windowSize = window.getSize();
        const ImVec2 displaySize(
            static_cast<float>(windowSize.x), static_cast<float>(windowSize.y));
        const float cardPanelW = std::min(920.f, std::max(320.f, displaySize.x - 48.f));
        const float cardPanelH = std::min(560.f, std::max(280.f, displaySize.y - topInset - 36.f));

        ImGui::SetNextWindowSize(ImVec2(cardPanelW, cardPanelH), ImGuiCond_Always);
        ImGui::SetNextWindowPos(ImVec2(
            (displaySize.x - cardPanelW) * 0.5f,
            topInset + std::max(12.f, (displaySize.y - topInset - cardPanelH) * 0.5f)),
            ImGuiCond_Always);

        if (!ImGui::Begin("WinTools Home", nullptr,
                          ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                              ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings)) {
            ImGui::End();
            return;
        }

        ImGui::TextUnformatted("WINTOOLS  -  Hub d'intégration WinEngine");
        ImGui::TextDisabled("Que veux-tu faire ? Chaque atelier s'ouvre dans un onglet persistant en haut.");
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        const float gap = 14.f;
        const float halfW = std::max(140.f, (ImGui::GetContentRegionAvail().x - gap) * 0.5f);
        const float cardH = 148.f;

        // Row 1: Animation | Entité
        ImGui::BeginChild("card-anim", ImVec2(halfW, cardH), true);
        ImGui::TextUnformatted("ANIMATION, CUTTER & PALETTES");
        ImGui::TextDisabled("Frames, Add frame, Spritesheet Cutter, palettes auto et boîtes.");
        ImGui::Spacing();
        if (ImGui::Button("Nouvelle animation (vide)", ImVec2(-1.f, 34.f))) {
            startNewEmptyAnimation();
        }
        const float animSubW = std::max(80.f, (ImGui::GetContentRegionAvail().x - 8.f) * 0.5f);
        if (ImGui::Button("Ouvrir animation...", ImVec2(animSubW, 34.f))) {
            openAnimationDialog(window);
        }
        ImGui::SameLine(0.f, 8.f);
        if (ImGui::Button("Exemple Idle", ImVec2(animSubW, 34.f))) {
            startAnimationFromBasePreset();
        }
        ImGui::EndChild();

        ImGui::SameLine(0.f, gap);

        ImGui::BeginChild("card-entity", ImVec2(halfW, cardH), true);
        ImGui::TextUnformatted("ENTITÉ (.wtentity.json)");
        ImGui::TextDisabled("Assemble animation, sons AudioManager, VFX et propriétés.");
        ImGui::Spacing();
        if (ImGui::Button("Créer une entité", ImVec2(-1.f, 34.f))) {
            m_entityWorkspace.newEntity();
            m_navigation.showEntity();
        }
        if (ImGui::Button("Ouvrir une entité...", ImVec2(-1.f, 34.f))) {
            openEntityFromHome(window);
        }
        ImGui::EndChild();

        ImGui::Spacing();

        // Row 2: FightingCharacter | Niveau Tiled
        ImGui::BeginChild("card-fighter", ImVec2(halfW, cardH), true);
        ImGui::TextUnformatted("FIGHTING CHARACTER");
        ImGui::TextDisabled("Coups, frame data, hitboxes, inputs + Test Live 60 Hz.");
        ImGui::Spacing();
        if (ImGui::Button("Créer un FightingCharacter", ImVec2(-1.f, 34.f))) {
            m_fighterWorkspace.newCharacter();
            m_navigation.showFightingCharacter();
        }
        if (ImGui::Button("Ouvrir un combattant...", ImVec2(-1.f, 34.f))) {
            openCharacterFromHome(window);
        }
        ImGui::EndChild();

        ImGui::SameLine(0.f, gap);

        ImGui::BeginChild("card-level", ImVec2(halfW, cardH), true);
        ImGui::TextUnformatted("NIVEAU TILED (.tmx)");
        ImGui::TextDisabled("Aperçu MapLoader, calques et placement d'entités runtime.");
        ImGui::Spacing();
        if (ImGui::Button("Ouvrir l'atelier Niveau Tiled", ImVec2(-1.f, 34.f))) {
            m_navigation.showEntityLevel();
        }
        if (ImGui::Button("Parcourir cartes .tmx...", ImVec2(-1.f, 34.f))) {
            openTiledMapDialog(window);
        }
        ImGui::EndChild();

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::TextDisabled("Connecteurs moteur (alimentent Entité et FightingCharacter)");
        ImGui::Spacing();
        const float thirdW = std::max(120.f, (ImGui::GetContentRegionAvail().x - gap * 2.f) / 3.f);
        if (ImGui::Button("Studio Audio (Édition/Export)", ImVec2(thirdW, 42.f))) {
            m_navigation.showAudioBank();
        }
        ImGui::SameLine(0.f, gap);
        if (ImGui::Button("Particules / VFX", ImVec2(thirdW, 42.f))) {
            m_navigation.showParticles();
        }
        ImGui::SameLine(0.f, gap);
        if (ImGui::Button("Studio Données & Custom", ImVec2(thirdW, 42.f))) {
            m_navigation.showDataStudio();
        }

        if (!m_homeStatus.empty()) {
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::TextWrapped("%s", m_homeStatus.c_str());
        }
        ImGui::End();
    }

    void renderEntityLevel(sf::RenderWindow& window, float topInset) {
        const sf::FloatRect canvas = mapCanvasBounds(window);
        const sf::Vector2u windowSize = window.getSize();
        if (m_assemblyMode) {
            if (windowSize.x > 2u && windowSize.y > 2u) renderAssembly(window, canvas, windowSize);
        } else if (m_tiledMapWorkspace.isLoaded()) {
            const sf::Vector2f mapSize = m_tiledMapWorkspace.getMap().getMapSize();
            m_mapViewport.configure(canvas, mapSize);
            if (m_fitMapPending) {
                m_mapViewport.fitToMap();
                m_fitMapPending = false;
            }
            sf::View mapView;
            mapView.setCenter(m_mapViewport.getViewCenter());
            mapView.setSize(m_mapViewport.getViewSize());
            mapView.setViewport(sf::FloatRect(
                {canvas.position.x / static_cast<float>(windowSize.x),
                 canvas.position.y / static_cast<float>(windowSize.y)},
                {canvas.size.x / static_cast<float>(windowSize.x),
                 canvas.size.y / static_cast<float>(windowSize.y)}));
            const sf::View previousView = window.getView();
            window.setView(mapView);

            win::tools::drawAdaptiveViewportGrid(window, mapView, canvas, m_mapGridStep, m_showMapAxes);
            m_tiledMapWorkspace.getMap().render(window);
            if (m_showMapCollisions) {
                m_tiledMapWorkspace.getMap().renderCollisions(window);
            }
            renderMapObjectMarkers(window);
            window.setView(previousView);
            win::tools::drawViewportOriginLabels(window, mapView, canvas, m_showMapAxes);
        } else if (windowSize.x > 2u && windowSize.y > 2u) {
            const ImVec2 ds = ImGui::GetIO().DisplaySize;
            const float sx = std::max(0.01f, static_cast<float>(windowSize.x) / std::max(1.f, ds.x));
            const float sy = std::max(0.01f, static_cast<float>(windowSize.y) / std::max(1.f, ds.y));
            sf::View emptyView;
            emptyView.setCenter({0.f, 0.f});
            emptyView.setSize({canvas.size.x / sx, canvas.size.y / sy});
            emptyView.setViewport(sf::FloatRect(
                {canvas.position.x / static_cast<float>(windowSize.x),
                 canvas.position.y / static_cast<float>(windowSize.y)},
                {canvas.size.x / static_cast<float>(windowSize.x),
                 canvas.size.y / static_cast<float>(windowSize.y)}));
            const sf::View previousView = window.getView();
            window.setView(emptyView);
            win::tools::drawAdaptiveViewportGrid(window, emptyView, canvas, 32.f, m_showMapAxes);
            window.setView(previousView);
            win::tools::drawViewportOriginLabels(window, emptyView, canvas, m_showMapAxes);
        }

        const float panelHeight = std::max(
            180.f, static_cast<float>(window.getSize().y) - topInset - 20.f);
        ImGui::SetNextWindowPos(ImVec2(kTiledPanelMargin, topInset + 8.f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(kTiledPanelWidth, panelHeight), ImGuiCond_Always);
        if (!ImGui::Begin("Niveau Tiled  |  Connecteur MapLoader", nullptr,
                          ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                              ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings)) {
            ImGui::End();
            return;
        }

        ImGui::TextWrapped("Tiled reste votre éditeur de cartes. WinTools connecte "
                           "vos entités et combattants WinEngine dans la couche runtime TMX.");
        ImGui::Separator();
        if (ImGui::BeginTabBar("##tiled-modes")) {
            if (ImGui::BeginTabItem("Carte unique")) {
                m_assemblyMode = false;
                renderSingleMapPanel(window);
                ImGui::EndTabItem();
            }
            const ImGuiTabItemFlags assemblyFlags = m_selectAssemblyTab ? ImGuiTabItemFlags_SetSelected : 0;
            m_selectAssemblyTab = false;
            if (ImGui::BeginTabItem("Assemblage (RoomMaps)", nullptr, assemblyFlags)) {
                m_assemblyMode = true;
                renderAssemblyPanel(window);
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        ImGui::End();
    }

    void renderSingleMapPanel(sf::RenderWindow& window) {
        if (ImGui::Button("Ouvrir carte .tmx...")) {
            openTiledMapDialog(window);
        }
        if (m_tiledMapWorkspace.isLoaded()) {
            ImGui::SameLine();
            if (ImGui::Button("Recharger depuis Tiled")) {
                std::string error;
                m_levelStatus = m_tiledMapWorkspace.reload(&error)
                    ? "Carte rechargée depuis Tiled."
                    : error;
            }
            if (ImGui::Button("Vue sur l'origine")) {
                m_mapViewport.reset();
            }
            ImGui::SameLine();
            if (ImGui::Button("Centrer la carte")) {
                m_mapViewport.fitToMap();
            }
            ImGui::Checkbox("Axes", &m_showMapAxes);
            ImGui::SameLine();
            ImGui::Checkbox("Marqueurs", &m_showMapMarkers);
            ImGui::SameLine();
            ImGui::Checkbox("Collisions", &m_showMapCollisions);
            win::tools::drawSnapGridControls(m_mapSnapEnabled, m_mapGridStep, "tiled_snap");
            ImGui::TextDisabled("Glisser entité orange : déplacer | %s", win::tools::viewportNavigationHint());
            ImGui::TextWrapped("TMX: %s",
                               m_tiledMapWorkspace.getPath().filename().u8string().c_str());
            const auto tileSz = m_tiledMapWorkspace.getMap().getTileSize();
            const auto tileCnt = m_tiledMapWorkspace.getMap().getTileCount();
            ImGui::Text("Taille: %.0f x %.0f  (%ux%u tuiles, %ux%u px)",
                        m_tiledMapWorkspace.getMap().getMapSize().x,
                        m_tiledMapWorkspace.getMap().getMapSize().y,
                        tileCnt.x, tileCnt.y, tileSz.x, tileSz.y);
            ImGui::Text("Collisions MapLoader: %zu",
                        m_tiledMapWorkspace.getMap().getCollisions().size());
            if (ImGui::SmallButton("Générer collisions tuiles/objets")) {
                m_tiledMapWorkspace.getMap().generateCollisions();
                m_showMapCollisions = true;
                m_levelStatus = "Collisions générées via MapLoader (" +
                    std::to_string(m_tiledMapWorkspace.getMap().getCollisions().size()) + ").";
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Envoyer vers l'Assemblage")) {
                addAssemblyTemplate(m_tiledMapWorkspace.getPath());
                m_selectAssemblyTab = true;
            }

            if (ImGui::CollapsingHeader("Calques Tiled (visibilité)")) {
                const auto& names = m_tiledMapWorkspace.getMap().getLayerNames();
                for (std::size_t i = 0; i < names.size(); ++i) {
                    bool visible = m_tiledMapWorkspace.getMap().isLayerVisible(static_cast<int>(i));
                    if (ImGui::Checkbox(names[i].c_str(), &visible)) {
                        m_tiledMapWorkspace.getMap().setLayerVisible(static_cast<int>(i), visible);
                    }
                }
            }

            if (ImGui::CollapsingHeader("Objets existants de la carte")) {
                const auto& objects = m_tiledMapWorkspace.getMap().getObjects();
                if (objects.empty()) {
                    ImGui::TextDisabled("Aucun objet dans la carte.");
                }
                for (std::size_t index = 0; index < objects.size(); ++index) {
                    const std::string label = objects[index].name.empty()
                        ? "Object " + std::to_string(index + 1)
                        : objects[index].name;
                    if (ImGui::Selectable(label.c_str(), m_selectedMapObject == index)) {
                        m_selectedMapObject = index;
                        m_placementPosition = objects[index].position;
                    }
                }
                if (m_selectedMapObject < objects.size()) {
                    const auto& sel = objects[m_selectedMapObject];
                    ImGui::Separator();
                    ImGui::Text("Type : %s | Pos : %.0f, %.0f | Visible : %s",
                                sel.type.empty() ? "-" : sel.type.c_str(),
                                sel.position.x, sel.position.y,
                                sel.visible ? "oui" : "non");
                    for (const auto& [k, v] : sel.properties) {
                        ImGui::BulletText("%s = %s", k.c_str(), v.c_str());
                    }
                }
            }

            ImGui::Separator();
            ImGui::TextUnformatted("Placer une entité / un combattant runtime");
            ImGui::InputText("Nom", m_entityName.data(), m_entityName.size());
            ImGui::InputText("Type", m_entityType.data(), m_entityType.size());
            ImGui::InputText("Asset lié", m_entityAssetRef.data(), m_entityAssetRef.size());
            if (ImGui::SmallButton("Lier .wtentity.json...")) {
                std::string err;
                if (auto p = invokeNativeDialog(window,
                        {win::tools::WinToolsFileDialogKind::OpenEntity, m_entityWorkspace.getPath()}, &err)) {
                    std::snprintf(m_entityAssetRef.data(), m_entityAssetRef.size(), "%s", p->u8string().c_str());
                    if (m_entityType[0] == '\0') {
                        std::snprintf(m_entityType.data(), m_entityType.size(), "%s", p->stem().u8string().c_str());
                    }
                }
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Lier combattant...")) {
                std::string err;
                if (auto p = invokeNativeDialog(window,
                        {win::tools::WinToolsFileDialogKind::OpenCharacter, m_fighterWorkspace.getPath()}, &err)) {
                    std::snprintf(m_entityAssetRef.data(), m_entityAssetRef.size(), "%s", p->u8string().c_str());
                    if (m_entityType[0] == '\0') {
                        std::snprintf(m_entityType.data(), m_entityType.size(), "%s", "Fighter");
                    }
                }
            }
            ImGui::DragFloat2("Position (px)", &m_placementPosition.x, 1.f);
            if (ImGui::Button("Ajouter sur la carte")) {
                std::string error;
                if (m_tiledMapWorkspace.addEntityWithAsset(
                        m_entityName.data(), m_entityType.data(),
                        m_entityAssetRef.data(), m_placementPosition, &error)) {
                    m_levelStatus = "Entité runtime ajoutée (pensez à sauvegarder le TMX).";
                    m_entityName[0] = '\0';
                } else {
                    m_levelStatus = error;
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Sauvegarder dans TMX")) {
                std::string error;
                m_levelStatus = m_tiledMapWorkspace.save(&error)
                    ? "Objets runtime sauvegardés dans le fichier TMX."
                    : error;
            }

            ImGui::Separator();
            const auto& staged = m_tiledMapWorkspace.getRuntimeEntities();
            ImGui::Text("Entités runtime (%zu)", staged.size());
            for (std::size_t i = 0; i < staged.size(); ++i) {
                ImGui::PushID(static_cast<int>(i));
                ImGui::Text("%s [%s] (%.0f, %.0f)",
                            staged[i].name.c_str(),
                            staged[i].getProperty("entityType").c_str(),
                            staged[i].position.x, staged[i].position.y);
                ImGui::SameLine();
                if (ImGui::SmallButton("Suppr")) {
                    m_tiledMapWorkspace.removeEntity(i);
                    ImGui::PopID();
                    break;
                }
                ImGui::PopID();
            }
        } else {
            ImGui::TextWrapped("Chargez une carte .tmx créée dans Tiled pour l'inspecter et y placer des entités.");
        }
        if (!m_levelStatus.empty()) {
            ImGui::Separator();
            ImGui::TextWrapped("%s", m_levelStatus.c_str());
        }
    }

    void addAssemblyTemplate(const std::filesystem::path& path) {
        std::string error;
        m_assemblyStatus = m_assembly.addTemplate(path, &error)
            ? "Modèle ajouté : " + path.filename().u8string()
            : error;
    }

    void generateAssembly() {
        std::string error;
        if (!m_assembly.generate(&error)) {
            m_assemblyStatus = error;
            return;
        }
        const auto& layout = m_assembly.layout();
        m_assemblyStatus = std::to_string(layout.rooms.size()) + " salle(s) placée(s)";
        if (!layout.complete) {
            m_assemblyStatus += " sur " + std::to_string(m_assembly.settings.roomCount) +
                " : plus aucune porte compatible (largeurs, tags, limites).";
        }
        m_assemblyFitPending = true;
    }

    void renderAssemblyPanel(sf::RenderWindow& window) {
        if (ImGui::Button("Ajouter un modèle .tmx...")) {
            std::string error;
            if (auto path = invokeNativeDialog(window,
                    {win::tools::WinToolsFileDialogKind::OpenTiledMap, m_tiledMapWorkspace.getPath()}, &error)) {
                addAssemblyTemplate(*path);
            } else if (!error.empty()) {
                m_assemblyStatus = error;
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Sauver assemblage")) {
            std::string err;
            if (auto p = invokeNativeDialog(window,
                    {win::tools::WinToolsFileDialogKind::SaveLayoutFileAs, "assemblage.wtlayout.json"}, &err)) {
                m_assemblyStatus = m_assembly.saveLayout(*p, &err)
                    ? "Assemblage sauvegardé : " + p->filename().u8string()
                    : err;
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Charger...")) {
            std::string err;
            if (auto p = invokeNativeDialog(window,
                    {win::tools::WinToolsFileDialogKind::OpenLayoutFile, ""}, &err)) {
                if (m_assembly.loadLayout(*p, &err)) {
                    m_assemblyHistory.clear();
                    m_selectedAssemblyRoom = -1;
                    m_assemblyFitPending = true;
                    m_assemblyStatus = "Assemblage chargé : " + p->filename().u8string();
                } else {
                    m_assemblyStatus = err;
                }
            }
        }
        ImGui::SetNextItemWidth(-150.f);
        ImGui::InputText("##chemin-tmx", m_assemblyPath.data(), m_assemblyPath.size());
        ImGui::SameLine();
        if (ImGui::Button("Ajouter le chemin") && m_assemblyPath[0] != '\0') {
            addAssemblyTemplate(std::filesystem::u8path(m_assemblyPath.data()));
        }

        const auto& templates = m_assembly.templates();
        ImGui::Separator();
        ImGui::Text("Modèles disponibles (%zu) - cliquez '+ Placer' pour assembler à la main :", templates.size());
        for (std::size_t i = 0; i < templates.size(); ++i) {
            const auto& room = templates[i];
            std::string doors;
            for (const auto& door : room.connectors) {
                if (!doors.empty()) doors += ' ';
                doors += "NESW"[static_cast<int>(door.dir)];
            }
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::SmallButton("+ Placer")) {
                m_assemblyHistory.push(m_assembly.captureSnapshot(), "Placer salle " + room.id);
                const bool wasEmpty = !m_assembly.hasResult();
                const sf::Vector2f spawn = wasEmpty
                    ? sf::Vector2f{0.f, 0.f}
                    : win::tools::snapVectorToGrid(
                          m_assemblyViewport.getViewCenter() - room.size * 0.5f,
                          m_mapSnapEnabled, m_mapGridStep);
                std::string err;
                const int idx = m_assembly.addManualRoom(i, spawn, &err);
                if (idx >= 0) {
                    m_selectedAssemblyRoom = idx;
                    if (wasEmpty) m_assemblyFitPending = true;
                    m_assemblyStatus = "Salle placée : " + room.id;
                } else {
                    m_assemblyStatus = err;
                }
            }
            ImGui::SameLine();
            ImGui::Text("%s  %.0fx%.0f [%s]", room.id.c_str(),
                        room.size.x, room.size.y, doors.empty() ? "-" : doors.c_str());
            ImGui::SameLine();
            const bool removed = ImGui::SmallButton("Retirer");
            ImGui::PopID();
            if (removed) {
                m_assemblyHistory.push(m_assembly.captureSnapshot(), "Retirer modèle");
                m_assembly.removeTemplate(i);
                break;
            }
        }

        if (!templates.empty()) {
            if (ImGui::Button("Tout placer côte à côte", ImVec2(-1.f, 0.f))) {
                m_assemblyHistory.push(m_assembly.captureSnapshot(), "Placer toutes les salles");
                std::string err;
                const int count = m_assembly.placeAllTemplatesSideBySide(32.f, &err);
                if (count > 0) {
                    m_assemblyFitPending = true;
                    m_assemblyStatus = std::to_string(count) + " salle(s) placée(s) côte à côte.";
                } else {
                    m_assemblyStatus = err;
                }
            }
        }

        win::tools::drawSnapGridControls(m_mapSnapEnabled, m_mapGridStep, "asm_snap");
        ImGui::Checkbox("Collisions RoomMaps", &m_showMapCollisions);

        if (m_assembly.hasResult()) {
            ImGui::Separator();
            if (ImGui::Button("Centrer l'assemblage")) m_assemblyFitPending = true;
            ImGui::SameLine();
            if (ImGui::Button("Recalculer portes")) {
                m_assembly.recomputeLinks();
                std::string err;
                m_assembly.rebuildRooms(&err);
            }
            ImGui::SameLine();
            if (ImGui::Button("Vider scène")) {
                m_assemblyHistory.push(m_assembly.captureSnapshot(), "Vider assemblage");
                m_assembly.clearRooms();
                m_selectedAssemblyRoom = -1;
            }
            if (m_selectedAssemblyRoom >= 0 &&
                m_selectedAssemblyRoom < static_cast<int>(m_assembly.layout().rooms.size())) {
                const auto rIdx = static_cast<std::size_t>(m_selectedAssemblyRoom);
                auto& room = m_assembly.mutableLayout().rooms[rIdx];
                ImGui::Text("Salle #%d sélectionnée (rot: %d°)", m_selectedAssemblyRoom + 1, room.rotation);
                float pos[2] = {room.position.x, room.position.y};
                if (ImGui::DragFloat2("Position salle", pos, m_mapSnapEnabled ? m_mapGridStep : 1.f)) {
                    m_assembly.moveRoom(rIdx, win::tools::snapVectorToGrid(
                        {pos[0], pos[1]}, m_mapSnapEnabled, m_mapGridStep));
                }
                if (ImGui::SmallButton("-90 deg")) {
                    m_assemblyHistory.push(m_assembly.captureSnapshot(), "Rotation salle -90°");
                    std::string err;
                    m_assembly.rotateRoom(rIdx, -90, &err);
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("+90 deg")) {
                    m_assemblyHistory.push(m_assembly.captureSnapshot(), "Rotation salle +90°");
                    std::string err;
                    m_assembly.rotateRoom(rIdx, 90, &err);
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("Dupliquer")) {
                    m_assemblyHistory.push(m_assembly.captureSnapshot(), "Dupliquer salle");
                    std::string err;
                    const int copyIdx = m_assembly.duplicateRoom(rIdx, &err);
                    if (copyIdx >= 0) m_selectedAssemblyRoom = copyIdx;
                }
                if (ImGui::SmallButton("Arrière")) {
                    m_assemblyHistory.push(m_assembly.captureSnapshot(), "Ordre Z arrière");
                    m_selectedAssemblyRoom = m_assembly.moveRoomLayer(rIdx, -1);
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("Avant")) {
                    m_assemblyHistory.push(m_assembly.captureSnapshot(), "Ordre Z avant");
                    m_selectedAssemblyRoom = m_assembly.moveRoomLayer(rIdx, 1);
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("Aimanter porte")) {
                    m_assemblyHistory.push(m_assembly.captureSnapshot(), "Aimanter porte");
                    if (m_assembly.snapRoomToNearestDoor(rIdx, 96.f)) {
                        std::string err;
                        m_assembly.rebuildRooms(&err);
                        m_assemblyStatus = "Salle aimantée porte contre porte.";
                    } else {
                        m_assemblyStatus = "Aucune porte compatible proche (96 px).";
                    }
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("Suppr")) {
                    m_assemblyHistory.push(m_assembly.captureSnapshot(), "Supprimer salle");
                    m_assembly.removeRoom(rIdx);
                    m_selectedAssemblyRoom = -1;
                }
            }
            ImGui::TextDisabled("Vert : porte reliée. Rouge : porte fermée.");
        }

        if (ImGui::CollapsingHeader("Générateur automatique (optionnel)")) {
            auto& settings = m_assembly.settings;
            int seed = static_cast<int>(settings.seed);
            if (ImGui::InputInt("Seed", &seed)) settings.seed = static_cast<unsigned>(std::max(0, seed));
            if (ImGui::InputInt("Nombre de salles", &settings.roomCount)) {
                settings.roomCount = std::clamp(settings.roomCount, 1, 200);
            }
            if (!templates.empty()) {
                settings.startTemplate = std::clamp(settings.startTemplate, 0,
                                                    static_cast<int>(templates.size()) - 1);
                const auto& start = templates[static_cast<std::size_t>(settings.startTemplate)];
                if (ImGui::BeginCombo("Salle de départ", start.id.c_str())) {
                    for (int i = 0; i < static_cast<int>(templates.size()); ++i) {
                        ImGui::PushID(i);
                        if (ImGui::Selectable(templates[static_cast<std::size_t>(i)].id.c_str(),
                                              i == settings.startTemplate)) {
                            settings.startTemplate = i;
                        }
                        ImGui::PopID();
                    }
                    ImGui::EndCombo();
                }
            }
            ImGui::Checkbox("Fermer les portes libres", &settings.closeOpenDoors);
            ImGui::Checkbox("Autoriser la rotation", &settings.allowRotation);
            ImGui::Checkbox("Vérifier la largeur des portes", &settings.checkDoorWidths);
            ImGui::Checkbox("Varier les modèles", &settings.balanceTemplates);
            if (ImGui::Button("Générer l'assemblage", ImVec2(-1.f, 0.f))) {
                m_assemblyHistory.push(m_assembly.captureSnapshot(), "Génération automatique");
                m_selectedAssemblyRoom = -1;
                generateAssembly();
            }
            if (m_assembly.hasResult()) {
                const auto placed = m_assembly.usage();
                for (std::size_t i = 0; i < placed.size() && i < templates.size(); ++i) {
                    ImGui::Text("%s : %d salle(s)", templates[i].id.c_str(), placed[i]);
                }
                for (const auto& line : m_assembly.unusedReasons()) ImGui::TextWrapped("%s", line.c_str());
            }
        }
        if (ImGui::CollapsingHeader("Donjon procédural (grille win::Dungeon)")) {
            int seed = static_cast<int>(m_dungeonParams.seed);
            if (ImGui::InputInt("Seed grille", &seed)) {
                m_dungeonParams.seed = static_cast<unsigned>(std::max(0, seed));
            }
            ImGui::Checkbox("Mode grotte (automate cellulaire)", &m_dungeonCaveMode);
            if (!m_dungeonCaveMode) {
                ImGui::DragInt2("Taille (tuiles)", &m_dungeonParams.width, 1.f, 20, 140);
                ImGui::DragInt2("Salles min/max", &m_dungeonParams.minRooms, 1.f, 2, 40);
                ImGui::Checkbox("Boss à la sortie", &m_dungeonParams.bossAtExit);
                ImGui::Checkbox("Porte verrouillée + clé", &m_dungeonParams.lockedExit);
                ImGui::Checkbox("Boutique", &m_dungeonParams.shopRoom);
                ImGui::Checkbox("Repos", &m_dungeonParams.restRoom);
            }
            if (ImGui::Button("Générer grille Dungeon", ImVec2(-1.f, 0.f))) {
                m_dungeonLevel = m_dungeonCaveMode
                    ? win::Dungeon::Generator::generateCave(
                          m_dungeonParams.width, m_dungeonParams.height, m_dungeonParams.seed)
                    : win::Dungeon::Generator::generate(m_dungeonParams);
                win::Dungeon::PopulateParams pp;
                pp.seed = m_dungeonParams.seed;
                m_dungeonPlacements = win::Dungeon::Generator::populate(m_dungeonLevel, pp);
                m_dungeonGenerated = true;
            }
            if (m_dungeonGenerated) {
                ImGui::Text("%zu salle(s) | %zu placement(s) (ennemis/coffres/clé)",
                            m_dungeonLevel.rooms().size(), m_dungeonPlacements.size());
                ImGui::BeginChild("dungeon-ascii", ImVec2(0.f, 110.f), true,
                                  ImGuiWindowFlags_HorizontalScrollbar);
                ImGui::TextUnformatted(m_dungeonLevel.toAscii().c_str());
                ImGui::EndChild();
            }
        }
        ImGui::TextDisabled("Glisser une salle : déplacer | %s", win::tools::viewportNavigationHint());
        if (!m_assemblyStatus.empty()) {
            ImGui::Separator();
            ImGui::TextWrapped("%s", m_assemblyStatus.c_str());
        }
    }

    void renderAssembly(sf::RenderWindow& window, const sf::FloatRect& canvas,
                        const sf::Vector2u& windowSize) {
        const sf::FloatRect bounds = m_assembly.bounds();
        const bool result = m_assembly.hasResult();
        // 10 % de marge autour de l'ensemble.
        m_assemblyViewport.configure(canvas, result ? bounds.size * 1.1f : sf::Vector2f{});
        if (result && m_assemblyFitPending) {
            m_assemblyViewport.fitToMap();
            m_assemblyViewport.centerOn(bounds.position + bounds.size * 0.5f);
            m_assemblyFitPending = false;
        }
        sf::View view(m_assemblyViewport.getViewCenter(), m_assemblyViewport.getViewSize());
        view.setViewport(sf::FloatRect(
            {canvas.position.x / static_cast<float>(windowSize.x),
             canvas.position.y / static_cast<float>(windowSize.y)},
            {canvas.size.x / static_cast<float>(windowSize.x),
             canvas.size.y / static_cast<float>(windowSize.y)}));
        const sf::View previousView = window.getView();
        window.setView(view);
        win::tools::drawAdaptiveViewportGrid(window, view, canvas, m_mapGridStep, m_showMapAxes);
        if (result) {
            m_assembly.rooms().render(window);
            if (m_showMapCollisions) {
                m_assembly.rooms().renderCollisions(window);
            }
            const float pixel = 1.f / m_assemblyViewport.getScale();
            for (std::size_t i = 0; i < m_assembly.layout().rooms.size(); ++i) {
                const auto& room = m_assembly.layout().rooms[i];
                const bool sel = static_cast<int>(i) == m_selectedAssemblyRoom;
                sf::RectangleShape outline(room.size);
                outline.setPosition(room.position);
                outline.setFillColor(sel ? sf::Color(80, 180, 255, 22) : sf::Color::Transparent);
                outline.setOutlineThickness((sel ? -2.5f : -1.5f) * pixel);
                outline.setOutlineColor(sel ? sf::Color(110, 210, 255, 255)
                                            : sf::Color(170, 190, 220, 200));
                window.draw(outline);
            }
            for (const auto& door : m_assembly.rooms().doors()) {
                if (door.neighbor < 0 && !m_assembly.settings.closeOpenDoors) continue;
                sf::RectangleShape marker(door.door.rect.size);
                marker.setPosition(door.door.rect.position);
                marker.setFillColor(door.neighbor >= 0 ? sf::Color(60, 220, 145, 110)
                                                       : sf::Color(235, 80, 90, 150));
                window.draw(marker);
            }
        }
        window.setView(previousView);
        win::tools::drawViewportOriginLabels(window, view, canvas, m_showMapAxes);
    }

    sf::FloatRect mapCanvasBounds(const sf::RenderWindow& window) const {
        const sf::Vector2u windowSize = window.getSize();
        const ImVec2 displaySize = ImGui::GetIO().DisplaySize;
        const float scaleX = std::max(
            0.01f, static_cast<float>(windowSize.x) / std::max(1.f, displaySize.x));
        const float scaleY = std::max(
            0.01f, static_cast<float>(windowSize.y) / std::max(1.f, displaySize.y));
        const float left = (kTiledPanelWidth + 2.f * kTiledPanelMargin) * scaleX;
        const float top = m_topInset * scaleY;
        return sf::FloatRect(
            {left, top},
            {std::max(1.f, static_cast<float>(windowSize.x) - left),
             std::max(1.f, static_cast<float>(windowSize.y) - top)});
    }

    // Un objet de type connecteur (propriete "dir") n'est dessine que si le calque
    // "connecteurs" est visible (ou n'existe pas).
    bool connectorsLayerVisible() const {
        const auto& map = m_tiledMapWorkspace.getMap();
        const auto& names = map.getLayerNames();
        for (std::size_t i = 0; i < names.size(); ++i) {
            if (names[i] == "connecteurs" || names[i] == "Connecteurs") {
                return map.isLayerVisible(static_cast<int>(i));
            }
        }
        return true;
    }

    void renderMapObjectMarkers(sf::RenderWindow& window) const {
        if (!m_showMapMarkers) return;
        const bool connectorsVisible = connectorsLayerVisible();
        for (const auto& object : m_tiledMapWorkspace.getMap().getObjects()) {
            if (win::isRuntimeEntityMapObject(object)) continue;
            if (!object.visible) continue;
            if (object.hasProperty("dir") && !connectorsVisible) continue;
            if (object.bounds.size.x > 0.f && object.bounds.size.y > 0.f) {
                sf::RectangleShape marker(object.bounds.size);
                marker.setPosition(object.bounds.position);
                marker.setFillColor(sf::Color::Transparent);
                marker.setOutlineThickness(1.f);
                marker.setOutlineColor(sf::Color(90, 190, 255, 220));
                window.draw(marker);
            } else {
                sf::CircleShape marker(5.f);
                marker.setOrigin({5.f, 5.f});
                marker.setPosition(object.position);
                marker.setFillColor(sf::Color(90, 190, 255, 220));
                window.draw(marker);
            }
        }
        for (const auto& entity : m_tiledMapWorkspace.getRuntimeEntities()) {
            sf::CircleShape marker(6.f);
            marker.setOrigin({6.f, 6.f});
            marker.setPosition(entity.position);
            marker.setFillColor(sf::Color(255, 190, 70, 235));
            window.draw(marker);
        }
    }

    void loadTiledMap(const std::filesystem::path& path) {
        std::string error;
        if (m_tiledMapWorkspace.load(path, &error)) {
            m_selectedMapObject = 0;
            m_placementPosition = {};
            m_mapViewport.reset();
            m_fitMapPending = true;   // centre sur la carte (pas sur 0,0) apres configure()
            m_levelStatus = "Carte Tiled chargée.";
        } else {
            m_levelStatus = error;
        }
    }

    void handleEntityLevelEvent(const sf::Event& event) {
        if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
            if (!ImGui::GetIO().WantTextInput) {
                if (key->code == sf::Keyboard::Key::Space) {
                    m_spaceDown = true;
                    return;
                }
                if (key->code == sf::Keyboard::Key::Home) {
                    if (m_assemblyMode) m_assemblyFitPending = true;
                    else m_fitMapPending = true;
                    return;
                }
            }
        }
        if (const auto* key = event.getIf<sf::Event::KeyReleased>();
            key && key->code == sf::Keyboard::Key::Space) {
            m_spaceDown = false;
            return;
        }
        if (event.is<sf::Event::FocusLost>()) {
            m_spaceDown = false;
            m_mapPanActive = false;
            m_mapClickPending = false;
            m_draggingAssemblyRoom = false;
            m_draggingRuntimeEntity = -1;
            return;
        }
        if (const auto* released = event.getIf<sf::Event::MouseButtonReleased>()) {
            if (m_draggingAssemblyRoom) {
                m_assemblyHistory.push(m_assemblyDragSnapshot, "Déplacement salle");
                m_draggingAssemblyRoom = false;
                m_assembly.recomputeLinks();
                std::string err;
                m_assembly.rebuildRooms(&err);
            }
            m_draggingRuntimeEntity = -1;
            if (released->button == sf::Mouse::Button::Middle ||
                released->button == sf::Mouse::Button::Right ||
                released->button == sf::Mouse::Button::Left) {
                if (m_mapClickPending && !m_assemblyMode && released->button == sf::Mouse::Button::Left) {
                    const sf::Vector2f w = m_mapViewport.screenToWorld(
                        {static_cast<float>(released->position.x), static_cast<float>(released->position.y)});
                    m_placementPosition = win::tools::snapVectorToGrid(w, m_mapSnapEnabled, m_mapGridStep);
                }
                m_mapClickPending = false;
                m_mapPanActive = false;
            }
            return;
        }
        if (!m_assemblyMode && !m_tiledMapWorkspace.isLoaded()) return;
        auto& viewport = m_assemblyMode ? m_assemblyViewport : m_mapViewport;
        if (const auto* pressed = event.getIf<sf::Event::MouseButtonPressed>()) {
            const sf::Vector2f screen(
                static_cast<float>(pressed->position.x),
                static_cast<float>(pressed->position.y));
            if (!viewport.contains(screen) || ImGui::GetIO().WantCaptureMouse) return;
            const bool panButton =
                pressed->button == sf::Mouse::Button::Middle ||
                pressed->button == sf::Mouse::Button::Right ||
                (pressed->button == sf::Mouse::Button::Left && m_spaceDown);
            if (panButton) {
                m_mapPanActive = true;
                m_lastPanPoint = pressed->position;
                return;
            }
            if (pressed->button == sf::Mouse::Button::Left) {
                const sf::Vector2f world = viewport.screenToWorld(screen);
                if (m_assemblyMode) {
                    const int hit = m_assembly.roomAt(world);
                    if (hit >= 0) {
                        m_assemblyDragSnapshot = m_assembly.captureSnapshot();
                        m_selectedAssemblyRoom = hit;
                        m_draggingAssemblyRoom = true;
                        m_roomDragOffset = m_assembly.layout().rooms[static_cast<std::size_t>(hit)].position - world;
                        return;
                    }
                    m_selectedAssemblyRoom = -1;
                } else {
                    const auto& staged = m_tiledMapWorkspace.getRuntimeEntities();
                    const float pickR = 14.f / std::max(0.05f, viewport.getScale());
                    for (std::size_t i = staged.size(); i > 0; --i) {
                        const sf::Vector2f d = world - staged[i - 1].position;
                        if (d.x * d.x + d.y * d.y <= pickR * pickR) {
                            m_draggingRuntimeEntity = static_cast<int>(i - 1);
                            m_entityDragOffset = staged[i - 1].position - world;
                            return;
                        }
                    }
                }
                m_mapClickPending = true;
                m_lastPanPoint = pressed->position;
            }
            return;
        }
        if (const auto* moved = event.getIf<sf::Event::MouseMoved>()) {
            const sf::Vector2f screen(
                static_cast<float>(moved->position.x),
                static_cast<float>(moved->position.y));
            if (m_draggingAssemblyRoom && m_selectedAssemblyRoom >= 0) {
                const sf::Vector2f target = viewport.screenToWorld(screen) + m_roomDragOffset;
                m_assembly.moveRoom(static_cast<std::size_t>(m_selectedAssemblyRoom),
                                    win::tools::snapVectorToGrid(target, m_mapSnapEnabled, m_mapGridStep));
                return;
            }
            if (m_draggingRuntimeEntity >= 0) {
                const sf::Vector2f target = viewport.screenToWorld(screen) + m_entityDragOffset;
                const sf::Vector2f snapped = win::tools::snapVectorToGrid(target, m_mapSnapEnabled, m_mapGridStep);
                m_tiledMapWorkspace.setEntityPosition(static_cast<std::size_t>(m_draggingRuntimeEntity), snapped);
                m_placementPosition = snapped;
                return;
            }
            if (m_mapClickPending) {
                const sf::Vector2i delta = moved->position - m_lastPanPoint;
                if (std::abs(delta.x) + std::abs(delta.y) > 4) {
                    m_mapClickPending = false;
                    m_mapPanActive = true;
                }
            }
            if (m_mapPanActive) {
                viewport.panBy({
                    static_cast<float>(moved->position.x - m_lastPanPoint.x),
                    static_cast<float>(moved->position.y - m_lastPanPoint.y)
                });
                m_lastPanPoint = moved->position;
            }
            return;
        }
        if (const auto* wheel = event.getIf<sf::Event::MouseWheelScrolled>()) {
            const sf::Vector2f screen(
                static_cast<float>(wheel->position.x),
                static_cast<float>(wheel->position.y));
            if (viewport.contains(screen) &&
                !ImGui::GetIO().WantCaptureMouse) {
                viewport.zoomAt(screen, std::pow(1.15f, wheel->delta));
            }
        }
    }
};

} // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetProcessDPIAware();
#endif
    win::RenderWindow window("WinTools",
                             sf::VideoMode({1280u, 800u}), sf::State::Windowed);
    window.setFrameLimit(60);
    window.setAspectRatio(win::AspectRatio::Free);
    window.setResolutionPolicy(win::ResolutionPolicy::STRETCH);
    window.setClearColor(sf::Color(24, 28, 36));
    window.getDebug().setVisible(false);
    if (window.isEditorVisible()) {
        window.toggleEditor();
    }
#ifdef _WIN32
    ShowWindow(window.getRenderWindow().getNativeHandle(), SW_MAXIMIZE);
#endif
    win::tools::AnimEditor editor;
    std::filesystem::path initialClip;
    if (argc > 1) {
        initialClip = std::filesystem::u8path(argv[1]);
    }
    WinToolsScene scene(
        window, editor, std::move(initialClip),
        findBaseAnimationPreset(argc > 0 ? argv[0] : ""));
    window.getScene().registerScene("WinToolsHome", scene);
    window.getScene().setScene("WinToolsHome");
    window.engineRun();
    window.getScene().clear();
    return 0;
}
