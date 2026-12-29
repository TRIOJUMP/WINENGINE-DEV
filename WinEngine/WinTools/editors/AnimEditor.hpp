#pragma once

#include "win/Animation/AnimFormat.hpp"
#include "win/Animation/AnimationSystem.hpp"
#include "win/Tools/WinToolsAssets.hpp"

#include <SFML/Graphics.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace win::tools {

namespace detail {

struct WorkspaceTransform {
    sf::Vector2f center{};
    sf::Vector2f pan{};
    float scale = 1.f;

    sf::Vector2f screenToWorld(sf::Vector2f screen) const noexcept {
        const float safeScale = std::max(scale, 0.001f);
        return {
            (screen.x - center.x) / safeScale - pan.x,
            (screen.y - center.y) / safeScale - pan.y
        };
    }

    sf::Vector2f worldToScreen(sf::Vector2f world) const noexcept {
        return {
            center.x + (world.x + pan.x) * scale,
            center.y + (world.y + pan.y) * scale
        };
    }
};

inline sf::Vector2f screenDeltaToWorld(sf::Vector2f delta, float scale) noexcept {
    const float safeScale = std::max(scale, 0.001f);
    return {delta.x / safeScale, delta.y / safeScale};
}

inline float snapToGrid(float value, int step) noexcept {
    return step > 0
        ? std::round(value / static_cast<float>(step)) * static_cast<float>(step)
        : value;
}

inline float playbackFrameDuration(const win::AnimFrame& frame, int fps) noexcept {
    return fps > 0 ? 1.f / static_cast<float>(fps) : frame.duration;
}

inline sf::Vector2f moveFramePivotByDelta(
    sf::Vector2f startPivot,
    sf::Vector2f delta,
    sf::Vector2i frameSize,
    bool snap,
    int step) noexcept {
    if (frameSize.x <= 0 || frameSize.y <= 0 ||
        (std::abs(delta.x) < 0.0001f && std::abs(delta.y) < 0.0001f)) {
        return startPivot;
    }
    sf::Vector2f topLeft{
        -startPivot.x * static_cast<float>(frameSize.x) + delta.x,
        -startPivot.y * static_cast<float>(frameSize.y) + delta.y
    };
    if (snap) {
        topLeft.x = snapToGrid(topLeft.x, step);
        topLeft.y = snapToGrid(topLeft.y, step);
    }
    return {
        -topLeft.x / static_cast<float>(frameSize.x),
        -topLeft.y / static_cast<float>(frameSize.y)
    };
}

inline int gridPosition(float value, bool snap, int step) noexcept {
    return static_cast<int>(std::lround(
        snap ? snapToGrid(value, step) : value));
}

inline win::AnimBox moveBoxByDelta(
    const win::AnimBox& start, sf::Vector2f delta, bool snap, int step) noexcept {
    win::AnimBox result = start;
    if (std::abs(delta.x) < 0.0001f && std::abs(delta.y) < 0.0001f) {
        return result;
    }
    result.x = gridPosition(static_cast<float>(start.x) + delta.x, snap, step);
    result.y = gridPosition(static_cast<float>(start.y) + delta.y, snap, step);
    return result;
}

inline win::AnimBox resizeBoxByDelta(
    const win::AnimBox& start,
    int handle,
    sf::Vector2f delta,
    bool snap,
    int step) noexcept {
    win::AnimBox result = start;
    if (std::abs(delta.x) < 0.0001f && std::abs(delta.y) < 0.0001f) {
        return result;
    }
    int left = start.x;
    int top = start.y;
    int right = start.x + start.w;
    int bottom = start.y + start.h;
    if (handle == 0 || handle == 3) {
        left = std::min(right - 1,
            gridPosition(static_cast<float>(left) + delta.x, snap, step));
    }
    if (handle == 1 || handle == 2) {
        right = std::max(left + 1,
            gridPosition(static_cast<float>(right) + delta.x, snap, step));
    }
    if (handle == 0 || handle == 1) {
        top = std::min(bottom - 1,
            gridPosition(static_cast<float>(top) + delta.y, snap, step));
    }
    if (handle == 2 || handle == 3) {
        bottom = std::max(top + 1,
            gridPosition(static_cast<float>(bottom) + delta.y, snap, step));
    }
    result.x = left;
    result.y = top;
    result.w = right - left;
    result.h = bottom - top;
    return result;
}

template <typename State>
class UndoRedoHistory {
public:
    static constexpr std::size_t MaxEntries = 100;

    bool canUndo() const noexcept { return !m_undo.empty(); }
    bool canRedo() const noexcept { return !m_redo.empty(); }

    void clear() {
        m_undo.clear();
        m_redo.clear();
    }

    void pushUndo(const State& state) {
        if (m_undo.size() == MaxEntries) {
            m_undo.erase(m_undo.begin());
        }
        m_undo.push_back(state);
        m_redo.clear();
    }

    bool undo(const State& current, State& restored) {
        if (m_undo.empty()) {
            return false;
        }
        m_redo.push_back(current);
        restored = std::move(m_undo.back());
        m_undo.pop_back();
        return true;
    }

    bool redo(const State& current, State& restored) {
        if (m_redo.empty()) {
            return false;
        }
        m_undo.push_back(current);
        restored = std::move(m_redo.back());
        m_redo.pop_back();
        return true;
    }

private:
    std::vector<State> m_undo;
    std::vector<State> m_redo;
};

} // namespace detail

using AnimFilePickCallback = std::function<std::optional<std::filesystem::path>(
    bool save, const char* kind, const std::filesystem::path& initialPath, std::string* error)>;
using AnimMultiImagePickCallback = std::function<std::vector<std::filesystem::path>(
    std::string* error)>;

class AnimEditor {
public:
    void setFilePickers(AnimFilePickCallback singlePicker,
                        AnimMultiImagePickCallback multiImagePicker) {
        m_filePicker = std::move(singlePicker);
        m_multiImagePicker = std::move(multiImagePicker);
    }
    void setTopInset(float inset) noexcept { m_topInset = inset; }

    void createEmpty();
    bool loadFile(const std::filesystem::path& path, std::string* error = nullptr);
    bool createFromPreset(const std::filesystem::path& path, std::string* error = nullptr);
    bool loadSpriteSheet(const std::filesystem::path& path, std::string* error = nullptr);
    bool appendImagesAsFrames(const std::vector<std::filesystem::path>& imagePaths,
                              std::string* error = nullptr);
    bool createFromImageSequence(const std::vector<std::filesystem::path>& imagePaths,
                                 const std::filesystem::path& outputSheetPath,
                                 std::string* error = nullptr);
    bool saveFile(std::string* error = nullptr);
    bool saveFileAs(const std::filesystem::path& path, std::string* error = nullptr);

    bool hasClip() const noexcept { return m_hasClip; }
    bool isDirty() const noexcept { return m_dirty; }
    bool requiresSaveAs() const noexcept { return m_requiresSaveAs; }
    const std::filesystem::path& getClipPath() const noexcept { return m_clipPath; }
    void resetView() { resetWorkspaceView(); }
    void handleEvent(const sf::Event& event);
    void update(float dt);
    void renderPreview(sf::RenderWindow& window);
    void renderUi();

private:
    enum class WorkspaceDrag {
        None,
        Pan,
        MoveSprite,
        MoveBox,
        ResizeBox
    };

    struct EditorSnapshot {
        win::AnimClip clip;
        int selectedFrame = -1;
        int selectedBox = -1;
        int fpsPreset = 0;
        int customFps = 12;
    };

    static constexpr const char* PreviewAnimationName = "WinTools.AnimEditor";
    static constexpr const char* PreviewTarget = "WinTools.AnimEditor";

    AnimFilePickCallback m_filePicker;
    AnimMultiImagePickCallback m_multiImagePicker;
    float m_topInset = -1.f;

    std::filesystem::path m_clipPath;
    std::filesystem::path m_sheetPath;
    win::AnimClip m_clip;
    win::AnimClip m_savedClip;
    sf::Image m_sheetImage;
    bool m_hasSheetImage = false;
    std::shared_ptr<sf::Texture> m_sheetTexture;
    std::shared_ptr<sf::Texture> m_remappedTexture;
    bool m_palettePreviewEnabled = true;
    bool m_palettePreviewDirty = false;
    win::AnimationSystem m_previewAnimations;

    // Native Spritesheet Cutter state
    win::SpriteSheetCutter m_cutter;
    win::SpriteSheetCutterConfig m_cutterConfig;
    std::vector<win::SpriteFrame> m_cutterPreviewFrames;
    bool m_showCutterPreview = false;
    bool m_cutterAppendMode = false;
    int m_cutterModeIdx = 0;
    float m_cutterDefaultDuration = 1.f / 12.f;

    // Automatic multi-palette state
    std::vector<win::tools::PaletteAsset> m_palettes;
    int m_activePalette = -1;
    std::vector<sf::Color> m_sourcePaletteColors;
    int m_selectedColorIdx = 0;
    int m_swapColorIdx = -1;
    std::array<char, 128> m_paletteNameBuf{"default"};
    std::array<char, 128> m_clipNameBuf{"New Animation"};

    int m_selectedFrame = -1;
    int m_selectedBox = -1;
    int m_lastObservedFrame = -1;
    float m_lastFrameElapsed = 0.f;
    int m_fpsPreset = 0;
    int m_customFps = 12;
    int m_snapStep = 1;
    float m_workspaceZoom = 1.f;
    float m_workspaceScale = 1.f;
    sf::Vector2f m_workspacePan{};
    sf::Vector2f m_workspaceCenter{};
    bool m_snapEnabled = true;
    WorkspaceDrag m_workspaceDrag = WorkspaceDrag::None;
    int m_dragButton = -1;
    int m_dragBox = -1;
    int m_resizeHandle = -1;
    sf::Vector2f m_dragStartMouse{};
    sf::Vector2f m_dragStartPan{};
    win::AnimBox m_dragStartBox;
    float m_dragStartScale = 1.f;
    bool m_dragModified = false;
    EditorSnapshot m_dragStartSnapshot;
    std::optional<EditorSnapshot> m_historyTransaction;
    bool m_historyTransactionModified = false;
    detail::UndoRedoHistory<EditorSnapshot> m_history;
    bool m_hasClip = false;
    bool m_requiresSaveAs = false;
    bool m_dirty = false;
    bool m_playing = false;
    bool m_styleConfigured = false;
    std::string m_status;
    std::string m_error;

    float effectiveTopInset() const noexcept;
    void selectFrame(int index);
    void rebuildPreviewAnimation();
    bool frameFitsSheet(const win::AnimFrame& frame) const;
    float previewFrameDuration(const win::AnimFrame& frame) const;
    void resetWorkspaceView();
    EditorSnapshot captureSnapshot() const;
    void applySnapshot(const EditorSnapshot& snapshot);
    void beginHistoryTransaction();
    void markHistoryTransactionChanged();
    void finishHistoryTransaction();
    void recordUndoBeforeChange();
    void undo();
    void redo();
    void finishWorkspaceDrag();
    void updateWorkspaceInteraction();

    void extractPaletteFromSheet(bool createOrReplaceDefault);
    void rebuildRemappedTextureIfNeeded();
    std::shared_ptr<sf::Texture> activePreviewTexture();
    void runCutterPreview();
    void applyCutterFrames();
    void renderFramesTab();
    void renderCutterTab();
    void renderPalettesTab();
    void renderCutterSheetOverlay(sf::RenderWindow& window, const sf::FloatRect& canvas);
};

} // namespace win::tools
