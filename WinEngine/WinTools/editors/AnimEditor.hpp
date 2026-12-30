#pragma once

#include "win/Animation/AnimFormat.hpp"
#include "win/Animation/AnimationSystem.hpp"
#include "win/Tools/WinToolsAssets.hpp"
#include "WinToolsHistory.hpp"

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

// Onion skin : frames à dessiner derrière la frame courante, la plus éloignée d'abord.
// offset < 0 : frame précédente ; offset > 0 : frame suivante. La frame courante n'y est jamais,
// et une même frame n'apparaît qu'une fois (clips courts en boucle).
struct OnionFrame {
    int index = 0;
    int offset = 0;
};

inline std::vector<OnionFrame> onionSkinFrames(
    int current, int count, int before, int after, bool loop) {
    std::vector<OnionFrame> result;
    if (count <= 1 || current < 0 || current >= count) return result;
    before = std::clamp(before, 0, 5);
    after = std::clamp(after, 0, 5);
    std::vector<bool> used(static_cast<std::size_t>(count), false);
    used[static_cast<std::size_t>(current)] = true;
    // Les plus proches réservent leur place d'abord, puis on renverse l'ordre de dessin.
    for (int distance = 1; distance <= std::max(before, after); ++distance) {
        for (int sign : {-1, 1}) {
            if (distance > (sign < 0 ? before : after)) continue;
            int index = current + sign * distance;
            if (loop) index = ((index % count) + count) % count;
            if (index < 0 || index >= count || used[static_cast<std::size_t>(index)]) continue;
            used[static_cast<std::size_t>(index)] = true;
            result.push_back({index, sign * distance});
        }
    }
    std::reverse(result.begin(), result.end());
    return result;
}

// Teinte d'une frame d'onion skin : rouge avant, vert après, plus pâle quand elle est loin.
inline sf::Color onionSkinColor(int offset, float opacity) {
    const float alpha = std::clamp(opacity, 0.f, 1.f) * 255.f /
                        static_cast<float>(std::max(1, std::abs(offset)));
    const auto a = static_cast<std::uint8_t>(alpha);
    return offset < 0 ? sf::Color(255, 90, 90, a) : sf::Color(90, 255, 120, a);
}

// Plus grande frame du clip : l'échelle de la vue reste fixe pendant la lecture.
inline sf::Vector2f clipFrameExtent(const win::AnimClip& clip) noexcept {
    sf::Vector2f extent{1.f, 1.f};
    for (const auto& frame : clip.frames) {
        extent.x = std::max(extent.x, static_cast<float>(frame.w));
        extent.y = std::max(extent.y, static_cast<float>(frame.h));
    }
    return extent;
}

// Pixel de la spritesheet situé sous un point exprimé par rapport au pivot.
inline std::optional<sf::Vector2u> spritePixelAt(sf::Vector2f world, const win::AnimFrame& frame) noexcept {
    const float x = std::floor(world.x + frame.pivotX * frame.w);
    const float y = std::floor(world.y + frame.pivotY * frame.h);
    if (x < 0.f || y < 0.f || x >= frame.w || y >= frame.h) return std::nullopt;
    return sf::Vector2u{static_cast<unsigned>(frame.x + static_cast<int>(x)),
                        static_cast<unsigned>(frame.y + static_cast<int>(y))};
}

// Redécoupage : les frames au rectangle identique gardent leurs boxes, pivot et durée.
inline void keepFrameData(std::vector<win::AnimFrame>& recut,
                          const std::vector<win::AnimFrame>& previous) {
    for (auto& frame : recut) {
        for (const auto& old : previous) {
            if (old.x == frame.x && old.y == frame.y && old.w == frame.w && old.h == frame.h) {
                frame = old;
                break;
            }
        }
    }
}

// Relance l'aperçu du Cutter quand les paramètres changent, après un court délai de stabilité.
class AutoPreview {
private:
    std::string m_seen;
    double m_changedAt = 0.0;
    bool m_pending = false;

public:
    static constexpr double Delay = 0.15;

    // Renvoie true quand il faut recalculer. "now" en secondes.
    bool observe(const std::string& signature, double now) {
        if (signature != m_seen) {
            m_seen = signature;
            m_changedAt = now;
            m_pending = true;
        }
        if (!m_pending || now - m_changedAt < Delay) return false;
        m_pending = false;
        return true;
    }

    // Le résultat affiché correspond à cette signature (calcul fait par un autre chemin).
    void markDone(const std::string& signature) {
        m_seen = signature;
        m_pending = false;
    }

    bool pending() const noexcept { return m_pending; }
};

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
    bool hasFrames() const noexcept { return m_hasClip && !m_clip.frames.empty(); }
    bool isDirty() const noexcept { return m_dirty; }
    bool requiresSaveAs() const noexcept { return m_requiresSaveAs; }
    const std::filesystem::path& getClipPath() const noexcept { return m_clipPath; }
    void resetView() { resetWorkspaceView(); }
    void undo();
    void redo();
    void clearHistory() { m_history.clear(); }
    void jumpToUndo(std::size_t idx);
    void jumpToRedo(std::size_t idx);
    WorkspaceHistoryView historyView() const { return m_history.makeView("Animation"); }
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

    struct LoadedImageAsset {
        std::string name;
        std::filesystem::path path;
        sf::Image image;
        std::shared_ptr<sf::Texture> texture;
        bool composed = false;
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
    bool m_sheetComposed = false;   // feuille fabriquée à partir d'images séparées
    bool m_onCutterTab = false;
    bool m_pipette = false;
    bool m_cutterAppendMode = false;
    int m_cutterModeIdx = 0;
    float m_cutterDefaultDuration = 1.f / 12.f;
    detail::AutoPreview m_cutterAuto;
    std::string m_cutterSheetSignature;   // image vue au dernier aperçu
    double m_cutterClock = 0.0;
    double m_cutterLastCost = 0.0;        // secondes
    bool m_cutterAutoSuspended = false;   // découpe trop lente : bouton manuel

    // Multi-image gallery (keeps all loaded images without overwriting)
    std::vector<LoadedImageAsset> m_imageGallery;
    int m_activeImageIdx = -1;

    // Multi-clip project support (keeps multiple clips synchronized with m_clip)
    std::vector<win::AnimClip> m_clips;
    int m_activeClipIdx = 0;
    std::array<char, 128> m_newClipNameBuf{"clip_2"};

    // Cutter independent pan/zoom camera
    sf::Vector2f m_cutterPan{0.f, 0.f};
    float m_cutterZoom = 1.f;
    float m_cutterScale = 1.f;
    sf::Vector2f m_cutterCenter{0.f, 0.f};
    bool m_cutterPanning = false;
    int m_cutterPanButton = -1;
    sf::Vector2f m_cutterPanStartMouse{};
    sf::Vector2f m_cutterPanStart{};

    // Onion skin (réglage d'affichage : hors document, hors Undo/Redo)
    bool m_onionEnabled = false;
    int m_onionBefore = 1;
    int m_onionAfter = 1;
    float m_onionOpacity = 0.4f;
    bool m_onionLoop = true;

    std::string cutterSignature() const;
    void updateCutterAutoPreview();
    void resetCutterView();
    int registerImageInGallery(const std::filesystem::path& path,
                               const sf::Image& image,
                               std::shared_ptr<sf::Texture> texture,
                               bool composed = false);
    bool activateGalleryImage(int index, bool openInCutter = false);
    void syncActiveClipToList();
    void switchProjectClip(int index);
    void addProjectClip(const std::string& name, bool duplicateCurrent);
    void removeProjectClip(int index);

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
    LabeledHistory<EditorSnapshot> m_history;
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
    void finishHistoryTransaction(const char* label = "Edition");
    void recordUndoBeforeChange(const char* label = "Modification");
    void finishWorkspaceDrag();
    void updateWorkspaceInteraction();

    void extractPaletteFromSheet(bool createOrReplaceDefault);
    void rebuildRemappedTextureIfNeeded();
    void pickPaletteColor(sf::Vector2f world, const win::AnimFrame& frame);
    std::shared_ptr<sf::Texture> activePreviewTexture();
    void runCutterPreview();
    void applyCutterFrames();
    void renderFramesTab();
    void renderGalleryTab();
    void renderCutterTab();
    void renderPalettesTab();
    void renderCutterSheetOverlay(sf::RenderWindow& window, const sf::FloatRect& canvas);
};

} // namespace win::tools
