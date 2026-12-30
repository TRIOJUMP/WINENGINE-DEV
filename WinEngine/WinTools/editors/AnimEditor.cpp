#include "AnimEditor.hpp"
#include "WinToolsViewportGrid.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace win::tools {
namespace {

constexpr float EditorPanelWidth = 440.f;
constexpr float WorkspaceFitFraction = 0.68f;
constexpr float MinWorkspaceZoom = 0.1f;
constexpr float MaxWorkspaceZoom = 16.f;
constexpr int CustomFpsPreset = 5;
constexpr int MinCustomFps = 1;
constexpr int MaxCustomFps = 240;
constexpr int PlaybackFpsPresets[] = {0, 12, 24, 30, 60};
constexpr const char* PlaybackFpsLabels[] = {
    "Clip durations", "12 FPS", "24 FPS", "30 FPS", "60 FPS", "Custom FPS"
};
constexpr const char* CutterModeLabels[] = {
    "Grid", "RowByRow", "ColumnByColumn", "Free", "ConnectedComponents"
};

std::uint32_t packColorKey(const sf::Color& c) noexcept {
    return (static_cast<std::uint32_t>(c.r) << 24) |
           (static_cast<std::uint32_t>(c.g) << 16) |
           (static_cast<std::uint32_t>(c.b) << 8) |
           static_cast<std::uint32_t>(c.a);
}

template <std::size_t N>
void copyTextBuf(std::array<char, N>& buf, const std::string& text) {
    std::snprintf(buf.data(), buf.size(), "%s", text.c_str());
}

sf::Color boxColor(win::AnimBoxType type) {
    switch (type) {
    case win::AnimBoxType::Hurt: return sf::Color(60, 180, 255, 210);
    case win::AnimBoxType::Hit: return sf::Color(255, 80, 70, 220);
    case win::AnimBoxType::Collision: return sf::Color(100, 230, 120, 220);
    }
    return sf::Color::White;
}

void configureEditorStyle() {
    ImGui::GetIO().FontGlobalScale = 1.15f;
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowPadding = ImVec2(12.f, 10.f);
    style.FramePadding = ImVec2(9.f, 6.f);
    style.ItemSpacing = ImVec2(8.f, 7.f);
    style.FrameRounding = 4.f;
    style.ChildRounding = 5.f;
    style.GrabRounding = 4.f;
    style.TabRounding = 4.f;
    ImVec4* colors = style.Colors;
    colors[ImGuiCol_WindowBg] = ImVec4(0.075f, 0.090f, 0.115f, 1.f);
    colors[ImGuiCol_ChildBg] = ImVec4(0.090f, 0.108f, 0.135f, 1.f);
    colors[ImGuiCol_Border] = ImVec4(0.19f, 0.25f, 0.32f, 0.8f);
    colors[ImGuiCol_FrameBg] = ImVec4(0.13f, 0.18f, 0.24f, 1.f);
    colors[ImGuiCol_FrameBgHovered] = ImVec4(0.16f, 0.31f, 0.43f, 1.f);
    colors[ImGuiCol_FrameBgActive] = ImVec4(0.12f, 0.37f, 0.48f, 1.f);
    colors[ImGuiCol_Button] = ImVec4(0.12f, 0.22f, 0.30f, 1.f);
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.12f, 0.42f, 0.58f, 1.f);
    colors[ImGuiCol_ButtonActive] = ImVec4(0.05f, 0.49f, 0.51f, 1.f);
    colors[ImGuiCol_Header] = ImVec4(0.10f, 0.29f, 0.42f, 1.f);
    colors[ImGuiCol_HeaderHovered] = ImVec4(0.12f, 0.39f, 0.51f, 1.f);
    colors[ImGuiCol_HeaderActive] = ImVec4(0.05f, 0.43f, 0.45f, 1.f);
    colors[ImGuiCol_Tab] = ImVec4(0.10f, 0.16f, 0.22f, 1.f);
    colors[ImGuiCol_TabHovered] = ImVec4(0.12f, 0.37f, 0.48f, 1.f);
    colors[ImGuiCol_TabSelected] = ImVec4(0.10f, 0.32f, 0.40f, 1.f);
}

bool sameClip(const win::AnimClip& left, const win::AnimClip& right) {
    if (left.version != right.version || left.name != right.name ||
        left.sheet != right.sheet || left.loop != right.loop ||
        left.frames.size() != right.frames.size()) {
        return false;
    }
    for (std::size_t i = 0; i < left.frames.size(); ++i) {
        const win::AnimFrame& a = left.frames[i];
        const win::AnimFrame& b = right.frames[i];
        if (a.x != b.x || a.y != b.y || a.w != b.w || a.h != b.h ||
            a.duration != b.duration || a.pivotX != b.pivotX ||
            a.pivotY != b.pivotY || a.tags != b.tags ||
            a.boxes.size() != b.boxes.size()) {
            return false;
        }
        for (std::size_t j = 0; j < a.boxes.size(); ++j) {
            const win::AnimBox& boxA = a.boxes[j];
            const win::AnimBox& boxB = b.boxes[j];
            if (boxA.type != boxB.type || boxA.x != boxB.x ||
                boxA.y != boxB.y || boxA.w != boxB.w || boxA.h != boxB.h) {
                return false;
            }
        }
    }
    return true;
}

} // namespace

float AnimEditor::effectiveTopInset() const noexcept {
    return m_topInset >= 0.f ? m_topInset : ImGui::GetFrameHeight();
}

void AnimEditor::createEmpty() {
    finishWorkspaceDrag();
    finishHistoryTransaction();
    m_clip = win::AnimClip{};
    m_clip.version = 1;
    m_clip.name = "New Animation";
    m_clip.loop = true;
    m_savedClip = m_clip;
    copyTextBuf(m_clipNameBuf, m_clip.name);
    m_clipPath.clear();
    m_sheetPath.clear();
    m_sheetTexture.reset();
    m_remappedTexture.reset();
    m_hasSheetImage = false;
    m_sheetComposed = false;
    m_pipette = false;
    m_sheetImage = sf::Image{};
    m_cutter = win::SpriteSheetCutter{};
    m_cutterConfig = win::SpriteSheetCutterConfig{};
    m_cutterPreviewFrames.clear();
    m_showCutterPreview = false;
    m_cutterModeIdx = 0;
    m_imageGallery.clear();
    m_activeImageIdx = -1;
    m_clips.clear();
    m_clips.push_back(m_clip);
    m_activeClipIdx = 0;
    copyTextBuf(m_newClipNameBuf, "clip_2");
    resetCutterView();
    m_palettes.clear();
    m_activePalette = -1;
    m_sourcePaletteColors.clear();
    m_selectedColorIdx = 0;
    m_swapColorIdx = -1;
    m_palettePreviewDirty = false;
    copyTextBuf(m_paletteNameBuf, "default");
    m_selectedFrame = -1;
    m_selectedBox = -1;
    m_lastObservedFrame = -1;
    m_lastFrameElapsed = 0.f;
    m_fpsPreset = 0;
    m_customFps = 12;
    m_playing = false;
    m_hasClip = true;
    m_requiresSaveAs = true;
    m_dirty = false;
    m_history.clear();
    m_historyTransaction.reset();
    m_historyTransactionModified = false;
    resetWorkspaceView();
    m_error.clear();
    m_status = "Nouvelle animation vide. Chargez des images (Galerie) ou ajoutez des frames.";
    rebuildPreviewAnimation();
}

bool AnimEditor::loadFile(const std::filesystem::path& path, std::string* error) {
    if (error) {
        error->clear();
    }
    win::AnimClip loaded;
    std::string loadError;
    if (!win::LoadAnimClip(path.u8string(), loaded, &loadError)) {
        m_error = loadError;
        if (error) {
            *error = loadError;
        }
        return false;
    }

    std::error_code pathError;
    m_clipPath = std::filesystem::absolute(path, pathError);
    if (pathError) {
        m_clipPath = path;
    }

    m_clip = std::move(loaded);
    copyTextBuf(m_clipNameBuf, m_clip.name);
    m_sheetPath.clear();
    m_savedClip = m_clip;
    m_selectedFrame = m_clip.frames.empty() ? -1 : 0;
    m_selectedBox = -1;
    m_lastObservedFrame = m_selectedFrame;
    m_lastFrameElapsed = 0.f;
    m_fpsPreset = 0;
    m_customFps = 12;
    m_playing = false;
    m_requiresSaveAs = false;
    m_dirty = false;
    m_showCutterPreview = false;
    m_history.clear();
    m_historyTransaction.reset();
    m_historyTransactionModified = false;
    m_hasClip = true;
    resetWorkspaceView();
    m_error.clear();
    m_status = "Loaded " + m_clipPath.filename().u8string();

    m_sheetTexture.reset();
    m_remappedTexture.reset();
    m_hasSheetImage = false;
    m_cutterPreviewFrames.clear();
    if (!m_clip.sheet.empty()) {
        std::filesystem::path sheetPath = std::filesystem::u8path(m_clip.sheet);
        if (!sheetPath.is_absolute()) {
            sheetPath = m_clipPath.parent_path() / sheetPath;
        }
        std::error_code sheetPathError;
        m_sheetPath = std::filesystem::absolute(sheetPath, sheetPathError);
        if (sheetPathError) {
            m_sheetPath = sheetPath;
        }
        auto texture = std::make_shared<sf::Texture>();
        if (texture->loadFromFile(sheetPath.string())) {
            m_sheetImage = texture->copyToImage();
            m_hasSheetImage = true;
            m_sheetTexture = std::move(texture);
            m_activeImageIdx = registerImageInGallery(m_sheetPath, m_sheetImage, m_sheetTexture, false);
            m_cutter.loadFromTexture(*m_sheetTexture);
            extractPaletteFromSheet(true);
        } else {
            m_error = "Could not load sprite sheet: " + sheetPath.u8string();
        }
    } else {
        m_error = "The clip does not specify a sprite sheet.";
    }

    m_clips.clear();
    m_clips.push_back(m_clip);
    m_activeClipIdx = 0;
    resetCutterView();
    rebuildPreviewAnimation();
    return true;
}

bool AnimEditor::createFromPreset(const std::filesystem::path& path, std::string* error) {
    if (!loadFile(path, error)) {
        return false;
    }
    m_clip.name = "New Animation";
    copyTextBuf(m_clipNameBuf, m_clip.name);
    m_dirty = true;
    m_requiresSaveAs = true;
    m_error.clear();
    m_status = "Exemple Idle chargé. Utilisez Enregistrer sous pour créer une copie.";
    rebuildPreviewAnimation();
    return true;
}

bool AnimEditor::loadSpriteSheet(const std::filesystem::path& path, std::string* error) {
    if (error) error->clear();
    sf::Image img;
    if (!img.loadFromFile(path.string())) {
        m_error = "Impossible de charger l'image : " + path.u8string();
        if (error) *error = m_error;
        return false;
    }
    auto texture = std::make_shared<sf::Texture>();
    if (!texture->loadFromImage(img)) {
        m_error = "Impossible de créer la texture : " + path.u8string();
        if (error) *error = m_error;
        return false;
    }

    if (!m_hasClip) {
        createEmpty();
    }
    std::error_code ec;
    m_sheetPath = std::filesystem::absolute(path, ec);
    if (ec) m_sheetPath = path;
    m_clip.sheet = m_sheetPath.u8string();
    m_sheetImage = std::move(img);
    m_hasSheetImage = true;
    m_sheetComposed = false;
    m_sheetTexture = std::move(texture);
    m_activeImageIdx = registerImageInGallery(m_sheetPath, m_sheetImage, m_sheetTexture, false);
    m_remappedTexture.reset();
    m_dirty = true;
    syncActiveClipToList();

    m_cutter.loadFromTexture(*m_sheetTexture);
    if (m_cutterConfig.frameWidth <= 0 || m_cutterConfig.frameHeight <= 0) {
        const auto sz = m_sheetTexture->getSize();
        m_cutterConfig.frameWidth = static_cast<int>(sz.x);
        m_cutterConfig.frameHeight = static_cast<int>(sz.y);
    }
    m_cutterPreviewFrames.clear();
    extractPaletteFromSheet(true);
    if (m_clip.frames.empty()) {
        m_showCutterPreview = true;
        runCutterPreview();
    }
    m_error.clear();
    m_status = "Ajoutée à la galerie : " + path.filename().u8string() +
               " (" + std::to_string(m_imageGallery.size()) + " image(s)) | Palette : " +
               std::to_string(m_sourcePaletteColors.size()) + " couleurs.";
    rebuildPreviewAnimation();
    resetWorkspaceView();
    resetCutterView();
    return true;
}

bool AnimEditor::appendImagesAsFrames(
    const std::vector<std::filesystem::path>& imagePaths, std::string* error) {
    if (error) error->clear();
    if (imagePaths.empty()) {
        return false;
    }
    if (!m_hasClip) {
        createEmpty();
    }

    std::vector<sf::Image> newImages;
    newImages.reserve(imagePaths.size());
    for (const auto& p : imagePaths) {
        sf::Image img;
        if (!img.loadFromFile(p.string())) {
            m_error = "Impossible de lire l'image : " + p.u8string();
            if (error) *error = m_error;
            return false;
        }
        auto tex = std::make_shared<sf::Texture>();
        if (tex->loadFromImage(img)) {
            std::error_code ec;
            const auto absPath = std::filesystem::absolute(p, ec);
            registerImageInGallery(ec ? p : absPath, img, tex, false);
        }
        newImages.push_back(std::move(img));
    }

    constexpr unsigned int kPad = 1u;
    unsigned int totalW = 0u;
    unsigned int maxH = 0u;
    if (m_hasSheetImage) {
        totalW = m_sheetImage.getSize().x + kPad;
        maxH = m_sheetImage.getSize().y;
    }
    for (const auto& img : newImages) {
        totalW += img.getSize().x + kPad;
        maxH = std::max(maxH, img.getSize().y);
    }
    if (totalW == 0u || maxH == 0u) {
        m_error = "Images vides.";
        if (error) *error = m_error;
        return false;
    }

    sf::Image packed({totalW, maxH}, sf::Color::Transparent);
    unsigned int cursorX = 0u;
    if (m_hasSheetImage) {
        (void)packed.copy(m_sheetImage, {0u, 0u});
        cursorX = m_sheetImage.getSize().x + kPad;
    }

    recordUndoBeforeChange();
    const int firstNewIndex = static_cast<int>(m_clip.frames.size());
    for (const auto& img : newImages) {
        const auto sz = img.getSize();
        (void)packed.copy(img, {cursorX, 0u});
        win::AnimFrame fr;
        fr.x = static_cast<int>(cursorX);
        fr.y = 0;
        fr.w = static_cast<int>(sz.x);
        fr.h = static_cast<int>(sz.y);
        fr.duration = std::max(0.01f, m_cutterDefaultDuration);
        fr.pivotX = 0.5f;
        fr.pivotY = 1.f;
        m_clip.frames.push_back(std::move(fr));
        cursorX += sz.x + kPad;
    }

    auto texture = std::make_shared<sf::Texture>();
    if (!texture->loadFromImage(packed)) {
        m_error = "Impossible de mettre à jour la texture packée.";
        if (error) *error = m_error;
        return false;
    }

    m_sheetImage = std::move(packed);
    m_hasSheetImage = true;
    m_sheetComposed = true;
    // La feuille assemblée n'existe pas encore sur disque : l'ancienne ne contient pas ces images.
    m_sheetPath.clear();
    m_clip.sheet.clear();
    m_sheetTexture = std::move(texture);
    m_remappedTexture.reset();
    m_cutter.loadFromTexture(*m_sheetTexture);
    m_cutterPreviewFrames.clear();
    m_showCutterPreview = false;
    m_selectedFrame = firstNewIndex;
    m_selectedBox = -1;
    m_dirty = true;
    extractPaletteFromSheet(true);
    rebuildPreviewAnimation();
    resetWorkspaceView();
    m_error.clear();
    m_status = std::to_string(newImages.size()) +
               " frame(s) ajoutée(s)  |  Palette : " +
               std::to_string(m_sourcePaletteColors.size()) + " couleurs.";
    return true;
}

bool AnimEditor::createFromImageSequence(
    const std::vector<std::filesystem::path>& imagePaths,
    const std::filesystem::path& outputSheetPath,
    std::string* error) {
    if (error) error->clear();
    if (imagePaths.empty()) {
        if (error) *error = "Sélectionnez au moins une image.";
        return false;
    }
    createEmpty();
    if (!appendImagesAsFrames(imagePaths, error)) {
        return false;
    }
    if (!outputSheetPath.empty()) {
        std::error_code ec;
        if (!outputSheetPath.parent_path().empty()) {
            std::filesystem::create_directories(outputSheetPath.parent_path(), ec);
        }
        if (!m_sheetImage.saveToFile(outputSheetPath.string())) {
            m_error = "Impossible de sauvegarder la spritesheet packée : " + outputSheetPath.u8string();
            if (error) *error = m_error;
            return false;
        }
        m_sheetPath = std::filesystem::absolute(outputSheetPath, ec);
        if (ec) m_sheetPath = outputSheetPath;
        m_clip.sheet = m_sheetPath.u8string();
    }
    m_status = "Animation créée depuis " + std::to_string(imagePaths.size()) +
               " image(s)  |  Spritesheet : " + outputSheetPath.filename().u8string();
    return true;
}

bool AnimEditor::saveFile(std::string* error) {
    if (error) {
        error->clear();
    }
    if (m_requiresSaveAs) {
        m_error = "Save this animation as a new file before saving.";
        if (error) {
            *error = m_error;
        }
        return false;
    }
    if (!m_hasClip || m_clipPath.empty()) {
        m_error = "Load or create an animation clip before saving.";
        if (error) {
            *error = m_error;
        }
        return false;
    }
    if (m_sheetPath.empty() && m_hasSheetImage) {
        const auto autoSheet = m_clipPath.parent_path() / (m_clipPath.stem().u8string() + "_sheet.png");
        if (!m_sheetImage.saveToFile(autoSheet.string())) {
            m_error = "Impossible d'écrire la spritesheet : " + autoSheet.u8string();
            if (error) *error = m_error;
            return false;
        }
        m_sheetPath = autoSheet;
        m_clip.sheet = autoSheet.filename().u8string();
    }
    if (!win::SaveAnimClip(m_clipPath.u8string(), m_clip, error)) {
        m_error = error ? *error : "Could not save the animation clip.";
        return false;
    }
    m_savedClip = m_clip;
    m_dirty = false;
    m_error.clear();
    m_status = "Saved " + m_clipPath.filename().u8string();
    return true;
}

bool AnimEditor::saveFileAs(const std::filesystem::path& path, std::string* error) {
    if (error) {
        error->clear();
    }
    if (!m_hasClip) {
        m_error = "Load or create an animation clip before saving.";
        if (error) {
            *error = m_error;
        }
        return false;
    }
    if (path.empty()) {
        m_error = "Choose a destination for the animation file.";
        if (error) {
            *error = m_error;
        }
        return false;
    }

    std::error_code pathError;
    std::filesystem::path destination = std::filesystem::absolute(path, pathError);
    if (pathError) {
        destination = path;
    }
    win::AnimClip clipToSave = m_clip;
    if (!m_sheetPath.empty()) {
        std::error_code relativePathError;
        std::filesystem::path relativeSheet =
            std::filesystem::relative(m_sheetPath, destination.parent_path(),
                                      relativePathError);
        clipToSave.sheet = (relativePathError ? m_sheetPath : relativeSheet).u8string();
    } else if (m_hasSheetImage) {
        const auto autoSheet = destination.parent_path() / (destination.stem().u8string() + "_sheet.png");
        if (m_sheetImage.saveToFile(autoSheet.string())) {
            m_sheetPath = autoSheet;
            clipToSave.sheet = autoSheet.filename().u8string();
        }
    }
    if (!win::SaveAnimClip(destination.u8string(), clipToSave, error)) {
        m_error = error ? *error : "Could not save the animation clip.";
        return false;
    }

    m_clip = std::move(clipToSave);
    m_clipPath = std::move(destination);
    m_savedClip = m_clip;
    m_dirty = false;
    m_requiresSaveAs = false;
    m_error.clear();
    m_status = "Saved " + m_clipPath.filename().u8string();
    return true;
}
void AnimEditor::handleEvent(const sf::Event& event) {
    const auto* key = event.getIf<sf::Event::KeyPressed>();
    if (!key) {
        return;
    }
    if (key->control && key->code == sf::Keyboard::Key::S) {
        saveFile();
        return;
    }
    if (key->control && key->code == sf::Keyboard::Key::Z) {
        if (ImGui::GetIO().WantTextInput) {
            return;
        }
        if (key->shift) {
            redo();
        } else {
            undo();
        }
        return;
    }
    if (key->control && key->code == sf::Keyboard::Key::Y) {
        if (!ImGui::GetIO().WantTextInput) {
            redo();
        }
        return;
    }
    if (key->code == sf::Keyboard::Key::Home && !ImGui::GetIO().WantTextInput) {
        if (m_showCutterPreview) resetCutterView();
        else resetWorkspaceView();
    }
}

void AnimEditor::selectFrame(int index) {
    if (index < 0 || index >= static_cast<int>(m_clip.frames.size())) {
        return;
    }
    m_selectedFrame = index;
    m_selectedBox = -1;
    m_lastObservedFrame = index;
    m_lastFrameElapsed = 0.f;
    m_previewAnimations.setFrame(index, PreviewTarget);
}

float AnimEditor::previewFrameDuration(const win::AnimFrame& frame) const {
    const int fps = m_fpsPreset == CustomFpsPreset
        ? m_customFps
        : PlaybackFpsPresets[std::clamp(
              m_fpsPreset, 0,
              static_cast<int>(std::size(PlaybackFpsPresets)) - 1)];
    return detail::playbackFrameDuration(frame, fps);
}

AnimEditor::EditorSnapshot AnimEditor::captureSnapshot() const {
    return {
        m_clip,
        m_selectedFrame,
        m_selectedBox,
        m_fpsPreset,
        m_customFps
    };
}

void AnimEditor::applySnapshot(const EditorSnapshot& snapshot) {
    m_clip = snapshot.clip;
    m_selectedFrame = m_clip.frames.empty()
        ? -1
        : std::clamp(snapshot.selectedFrame, 0,
                     static_cast<int>(m_clip.frames.size()) - 1);
    m_selectedBox = m_selectedFrame >= 0
        ? snapshot.selectedBox
        : -1;
    if (m_selectedFrame >= 0) {
        const auto& boxes = m_clip.frames[static_cast<std::size_t>(m_selectedFrame)].boxes;
        if (m_selectedBox < 0 || m_selectedBox >= static_cast<int>(boxes.size())) {
            m_selectedBox = -1;
        }
    }
    m_fpsPreset = std::clamp(snapshot.fpsPreset, 0, CustomFpsPreset);
    m_customFps = std::clamp(snapshot.customFps, MinCustomFps, MaxCustomFps);
    m_playing = false;
    m_lastObservedFrame = m_selectedFrame;
    m_lastFrameElapsed = 0.f;
    m_dirty = !sameClip(m_clip, m_savedClip);
    rebuildPreviewAnimation();
    if (m_selectedFrame >= 0) {
        m_previewAnimations.setFrame(m_selectedFrame, PreviewTarget);
    }
}

void AnimEditor::beginHistoryTransaction() {
    if (!m_historyTransaction) {
        m_historyTransaction = captureSnapshot();
        m_historyTransactionModified = false;
    }
}

void AnimEditor::markHistoryTransactionChanged() {
    beginHistoryTransaction();
    m_historyTransactionModified = true;
}

void AnimEditor::finishHistoryTransaction(const char* label) {
    if (m_historyTransaction && m_historyTransactionModified) {
        m_history.push(*m_historyTransaction, label ? label : "Edition");
    }
    m_historyTransaction.reset();
    m_historyTransactionModified = false;
}

void AnimEditor::recordUndoBeforeChange(const char* label) {
    if (m_historyTransaction) {
        markHistoryTransactionChanged();
    } else {
        m_history.push(captureSnapshot(), label ? label : "Modification");
    }
}

void AnimEditor::undo() {
    finishWorkspaceDrag();
    finishHistoryTransaction("Edition");
    EditorSnapshot restored;
    if (m_history.undo(captureSnapshot(), restored)) {
        applySnapshot(restored);
        m_status = "Action annulée.";
    }
}

void AnimEditor::redo() {
    finishWorkspaceDrag();
    finishHistoryTransaction("Edition");
    EditorSnapshot restored;
    if (m_history.redo(captureSnapshot(), restored)) {
        applySnapshot(restored);
        m_status = "Action rétablie.";
    }
}

void AnimEditor::jumpToUndo(std::size_t idx) {
    finishWorkspaceDrag();
    finishHistoryTransaction("Edition");
    EditorSnapshot restored;
    if (m_history.jumpToUndo(idx, captureSnapshot(), restored)) {
        applySnapshot(restored);
        m_status = "Retour à l'étape sélectionnée.";
    }
}

void AnimEditor::jumpToRedo(std::size_t idx) {
    finishWorkspaceDrag();
    finishHistoryTransaction("Edition");
    EditorSnapshot restored;
    if (m_history.jumpToRedo(idx, captureSnapshot(), restored)) {
        applySnapshot(restored);
        m_status = "Étape rétablie.";
    }
}

void AnimEditor::finishWorkspaceDrag() {
    if (m_dragModified &&
        (m_workspaceDrag == WorkspaceDrag::MoveSprite ||
         m_workspaceDrag == WorkspaceDrag::MoveBox ||
         m_workspaceDrag == WorkspaceDrag::ResizeBox)) {
        const char* dragLabel = (m_workspaceDrag == WorkspaceDrag::MoveSprite)
            ? "Déplacement sprite"
            : (m_workspaceDrag == WorkspaceDrag::ResizeBox ? "Redimensionnement box" : "Déplacement box");
        m_history.push(m_dragStartSnapshot, dragLabel);
    }
    m_workspaceDrag = WorkspaceDrag::None;
    m_dragButton = -1;
    m_dragBox = -1;
    m_resizeHandle = -1;
    m_dragModified = false;
}

void AnimEditor::resetWorkspaceView() {
    m_workspaceZoom = 1.f;
    if (m_selectedFrame < 0 ||
        m_selectedFrame >= static_cast<int>(m_clip.frames.size())) {
        m_workspacePan = {};
        return;
    }
    const win::AnimFrame& frame = m_clip.frames[static_cast<std::size_t>(m_selectedFrame)];
    m_workspacePan = {
        (frame.pivotX - 0.5f) * frame.w,
        (frame.pivotY - 0.5f) * frame.h
    };
}

void AnimEditor::resetCutterView() {
    m_cutterZoom = 1.f;
    m_cutterPan = {0.f, 0.f};
    m_cutterPanning = false;
    m_cutterPanButton = -1;
}

int AnimEditor::registerImageInGallery(const std::filesystem::path& path,
                                       const sf::Image& image,
                                       std::shared_ptr<sf::Texture> texture,
                                       bool composed) {
    if (!texture) return -1;
    std::error_code ec;
    const auto normalized = path.empty() ? path : std::filesystem::absolute(path, ec);
    const auto& finalPath = (path.empty() || ec) ? path : normalized;
    if (!finalPath.empty()) {
        for (std::size_t i = 0; i < m_imageGallery.size(); ++i) {
            if (m_imageGallery[i].path == finalPath) {
                m_imageGallery[i].image = image;
                m_imageGallery[i].texture = std::move(texture);
                m_imageGallery[i].composed = composed;
                return static_cast<int>(i);
            }
        }
    }
    LoadedImageAsset asset;
    asset.name = finalPath.empty()
        ? ("Image_" + std::to_string(m_imageGallery.size() + 1))
        : finalPath.filename().u8string();
    asset.path = finalPath;
    asset.image = image;
    asset.texture = std::move(texture);
    asset.composed = composed;
    m_imageGallery.push_back(std::move(asset));
    return static_cast<int>(m_imageGallery.size()) - 1;
}

bool AnimEditor::activateGalleryImage(int index, bool openInCutter) {
    if (index < 0 || index >= static_cast<int>(m_imageGallery.size())) return false;
    const auto& asset = m_imageGallery[static_cast<std::size_t>(index)];
    if (!asset.texture) return false;
    m_activeImageIdx = index;
    m_sheetPath = asset.path;
    m_clip.sheet = asset.path.u8string();
    m_sheetImage = asset.image;
    m_hasSheetImage = true;
    m_sheetComposed = asset.composed;
    m_sheetTexture = asset.texture;
    m_remappedTexture.reset();
    m_cutter.loadFromTexture(*m_sheetTexture);
    m_cutterPreviewFrames.clear();
    extractPaletteFromSheet(true);
    if (openInCutter) {
        m_showCutterPreview = true;
        m_onCutterTab = true;
        runCutterPreview();
        resetCutterView();
    } else {
        m_showCutterPreview = false;
        resetWorkspaceView();
    }
    syncActiveClipToList();
    rebuildPreviewAnimation();
    m_status = "Image active : " + asset.name;
    return true;
}

void AnimEditor::syncActiveClipToList() {
    if (!m_hasClip) return;
    if (m_clips.empty()) {
        m_clips.push_back(m_clip);
        m_activeClipIdx = 0;
        return;
    }
    m_activeClipIdx = std::clamp(m_activeClipIdx, 0, static_cast<int>(m_clips.size()) - 1);
    m_clips[static_cast<std::size_t>(m_activeClipIdx)] = m_clip;
}

void AnimEditor::switchProjectClip(int index) {
    if (index < 0 || index >= static_cast<int>(m_clips.size())) return;
    if (index == m_activeClipIdx) return;
    syncActiveClipToList();
    m_activeClipIdx = index;
    m_clip = m_clips[static_cast<std::size_t>(index)];
    copyTextBuf(m_clipNameBuf, m_clip.name);
    m_selectedFrame = m_clip.frames.empty() ? -1 : 0;
    m_selectedBox = -1;
    m_playing = false;
    m_showCutterPreview = false;

    if (!m_clip.sheet.empty()) {
        const auto target = std::filesystem::u8path(m_clip.sheet);
        int found = -1;
        for (std::size_t i = 0; i < m_imageGallery.size(); ++i) {
            if (m_imageGallery[i].path == target) {
                found = static_cast<int>(i);
                break;
            }
        }
        if (found >= 0) {
            activateGalleryImage(found, false);
        } else {
            sf::Image img;
            if (img.loadFromFile(target.string())) {
                auto tex = std::make_shared<sf::Texture>();
                if (tex->loadFromImage(img)) {
                    const int idx = registerImageInGallery(target, img, tex, false);
                    activateGalleryImage(idx, false);
                }
            }
        }
    }
    rebuildPreviewAnimation();
    resetWorkspaceView();
    m_status = "Clip actif : " + m_clip.name;
}

void AnimEditor::addProjectClip(const std::string& name, bool duplicateCurrent) {
    syncActiveClipToList();
    win::AnimClip next;
    if (duplicateCurrent && m_hasClip) {
        next = m_clip;
    } else {
        next.version = 1;
        next.loop = true;
        next.sheet = m_clip.sheet;
    }
    next.name = name.empty() ? ("clip_" + std::to_string(m_clips.size() + 1)) : name;
    m_clips.push_back(std::move(next));
    switchProjectClip(static_cast<int>(m_clips.size()) - 1);
    m_dirty = true;
    m_status = duplicateCurrent
        ? ("Clip dupliqué : " + m_clip.name)
        : ("Nouveau clip créé : " + m_clip.name);
}

void AnimEditor::removeProjectClip(int index) {
    if (m_clips.size() <= 1 || index < 0 || index >= static_cast<int>(m_clips.size())) return;
    m_clips.erase(m_clips.begin() + index);
    m_activeClipIdx = std::clamp(m_activeClipIdx >= index ? m_activeClipIdx - 1 : m_activeClipIdx,
                                 0, static_cast<int>(m_clips.size()) - 1);
    m_clip = m_clips[static_cast<std::size_t>(m_activeClipIdx)];
    copyTextBuf(m_clipNameBuf, m_clip.name);
    m_selectedFrame = m_clip.frames.empty() ? -1 : 0;
    m_selectedBox = -1;
    m_dirty = true;
    rebuildPreviewAnimation();
    resetWorkspaceView();
    m_status = "Clip supprimé. Actif : " + m_clip.name;
}

void AnimEditor::update(float dt) {
    m_cutterClock += std::max(0.f, dt);
    updateCutterAutoPreview();
    if (!m_playing || dt <= 0.f) {
        return;
    }
    m_previewAnimations.update(dt);
    const int frame = m_previewAnimations.getCurrentFrame(PreviewTarget);
    if (frame < 0 || frame >= static_cast<int>(m_clip.frames.size())) {
        return;
    }
    if (frame != m_lastObservedFrame) {
        m_lastObservedFrame = frame;
        m_lastFrameElapsed = 0.f;
        m_selectedBox = -1;
    }
    m_selectedFrame = frame;
    if (!m_clip.loop && frame == static_cast<int>(m_clip.frames.size()) - 1) {
        m_lastFrameElapsed += dt;
        if (m_lastFrameElapsed >= previewFrameDuration(m_clip.frames.back())) {
            m_playing = false;
            m_previewAnimations.pause(PreviewTarget);
        }
    }
}

void AnimEditor::extractPaletteFromSheet(bool createOrReplaceDefault) {
    if (!m_hasSheetImage) return;
    std::vector<sf::Color> colors;
    std::unordered_set<std::uint32_t> seen;
    const sf::Vector2u sz = m_sheetImage.getSize();
    for (unsigned int y = 0; y < sz.y; ++y) {
        for (unsigned int x = 0; x < sz.x; ++x) {
            const sf::Color c = m_sheetImage.getPixel({x, y});
            if (seen.insert(packColorKey(c)).second) {
                colors.push_back(c);
                if (colors.size() == win::tools::PaletteAsset::MaxColors) break;
            }
        }
        if (colors.size() == win::tools::PaletteAsset::MaxColors) break;
    }
    if (colors.empty()) return;

    m_sourcePaletteColors = colors;
    if (createOrReplaceDefault || m_palettes.empty()) {
        win::tools::PaletteAsset def;
        def.name = m_sheetPath.empty() ? "default" : (m_sheetPath.stem().u8string() + " default");
        def.colors = colors;
        def.sourceColors = colors;
        if (m_palettes.empty()) {
            m_palettes.push_back(std::move(def));
            m_activePalette = 0;
        } else {
            m_palettes[0] = std::move(def);
            if (m_activePalette < 0) m_activePalette = 0;
        }
        if (m_activePalette >= 0 && m_activePalette < static_cast<int>(m_palettes.size())) {
            copyTextBuf(m_paletteNameBuf, m_palettes[static_cast<std::size_t>(m_activePalette)].name);
        }
        m_selectedColorIdx = std::clamp(m_selectedColorIdx, 0, static_cast<int>(colors.size()) - 1);
        m_swapColorIdx = -1;
    }
    m_palettePreviewDirty = true;
}

void AnimEditor::pickPaletteColor(sf::Vector2f world, const win::AnimFrame& frame) {
    const auto pixel = detail::spritePixelAt(world, frame);
    if (!pixel || !m_hasSheetImage || pixel->x >= m_sheetImage.getSize().x ||
        pixel->y >= m_sheetImage.getSize().y || m_activePalette < 0 ||
        m_activePalette >= static_cast<int>(m_palettes.size())) {
        m_status = "Pipette : cliquez sur le sprite.";
        return;
    }
    const sf::Color color = m_sheetImage.getPixel(*pixel);
    if (color.a == 0) {
        m_status = "Pipette : pixel transparent.";
        return;
    }
    const auto& pal = m_palettes[static_cast<std::size_t>(m_activePalette)];
    const auto& sources = pal.sourceColors.empty() ? pal.colors : pal.sourceColors;
    for (std::size_t i = 0; i < sources.size() && i < pal.colors.size(); ++i) {
        if (sources[i] == color) {
            m_selectedColorIdx = static_cast<int>(i);
            m_swapColorIdx = -1;
            m_pipette = false;
            m_status = "Pipette : entrée #" + std::to_string(i) + " sélectionnée.";
            return;
        }
    }
    m_status = "Pipette : cette couleur n'est pas dans la palette (256 couleurs maximum).";
}

void AnimEditor::rebuildRemappedTextureIfNeeded() {
    if (!m_palettePreviewEnabled || !m_hasSheetImage ||
        m_activePalette < 0 || m_activePalette >= static_cast<int>(m_palettes.size())) {
        return;
    }
    if (!m_palettePreviewDirty && m_remappedTexture) {
        return;
    }
    m_palettePreviewDirty = false;
    const auto& pal = m_palettes[static_cast<std::size_t>(m_activePalette)];
    if (pal.sourceColors.empty() || pal.colors.empty()) {
        m_remappedTexture = m_sheetTexture;
        return;
    }
    std::unordered_map<std::uint32_t, sf::Color> mapTable;
    const std::size_t count = std::min(pal.sourceColors.size(), pal.colors.size());
    mapTable.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        mapTable[packColorKey(pal.sourceColors[i])] = pal.colors[i];
    }
    sf::Image remapped = m_sheetImage;
    const sf::Vector2u sz = remapped.getSize();
    for (unsigned int y = 0; y < sz.y; ++y) {
        for (unsigned int x = 0; x < sz.x; ++x) {
            const sf::Color p = remapped.getPixel({x, y});
            const auto it = mapTable.find(packColorKey(p));
            if (it != mapTable.end() && it->second != p) {
                remapped.setPixel({x, y}, it->second);
            }
        }
    }
    auto tex = std::make_shared<sf::Texture>();
    if (tex->loadFromImage(remapped)) {
        m_remappedTexture = std::move(tex);
    }
}

std::shared_ptr<sf::Texture> AnimEditor::activePreviewTexture() {
    if (m_palettePreviewEnabled && m_activePalette >= 0 &&
        m_activePalette < static_cast<int>(m_palettes.size())) {
        rebuildRemappedTextureIfNeeded();
        if (m_remappedTexture) return m_remappedTexture;
    }
    return m_sheetTexture;
}

std::string AnimEditor::cutterSignature() const {
    const auto& c = m_cutterConfig;
    std::string s;
    const auto add = [&s](long long v) { s += std::to_string(v); s += ';'; };
    add(m_cutterModeIdx);
    for (int v : {c.frameWidth, c.frameHeight, c.rows, c.cols, c.margin, c.padding,
                  c.offsetX, c.offsetY, c.tolerance, c.minFrameSize, static_cast<int>(c.alphaThreshold),
                  static_cast<int>(c.cutColor.r), static_cast<int>(c.cutColor.g), static_cast<int>(c.cutColor.b)}) add(v);
    for (bool v : {c.autoDetectByColor, c.autoDetectByAlpha, c.removeEmptyFrames, c.sortByPosition}) add(v);
    add(static_cast<long long>(reinterpret_cast<std::uintptr_t>(m_sheetTexture.get())));
    s += m_sheetPath.u8string();
    return s;
}

void AnimEditor::updateCutterAutoPreview() {
    if (!m_sheetTexture || (m_sheetComposed && !m_clip.frames.empty())) return;
    const std::string sheet = m_sheetPath.u8string();
    const bool newSheet = sheet != m_cutterSheetSignature;
    if (newSheet) {
        m_cutterSheetSignature = sheet;
        m_cutterAutoSuspended = false;
        m_cutterLastCost = 0.0;
    }
    const std::string signature = cutterSignature();
    if (m_cutterAutoSuspended) return;
    if (!m_cutterAuto.observe(signature, m_cutterClock)) return;
    // Le chargement d'une image décide lui-même d'afficher l'aperçu ; un réglage modifié l'affiche.
    const bool keepHidden = !m_showCutterPreview && m_cutterPreviewFrames.empty();
    runCutterPreview();
    if (keepHidden) m_showCutterPreview = false;
}

void AnimEditor::runCutterPreview() {
    if (!m_sheetTexture) {
        m_cutterPreviewFrames.clear();
        m_status = "Chargez une spritesheet avant de lancer le Spritesheet Cutter.";
        return;
    }
    m_cutterConfig.mode = static_cast<win::SpriteSheetCutterConfig::CutMode>(
        std::clamp(m_cutterModeIdx, 0, 4));
    m_cutter.setConfig(m_cutterConfig);
    sf::Clock timer;
    m_cutter.cut();
    m_cutterLastCost = timer.getElapsedTime().asSeconds();
    // Au-delà de 250 ms, l'aperçu automatique figerait l'interface à chaque réglage.
    m_cutterAutoSuspended = m_cutterLastCost > 0.25;
    m_cutterAuto.markDone(cutterSignature());
    m_cutterSheetSignature = m_sheetPath.u8string();
    m_cutterPreviewFrames = m_cutter.getFrames();
    m_showCutterPreview = true;
    m_status = "Cutter : " + std::to_string(m_cutterPreviewFrames.size()) + " frame(s) détectée(s).";
}

void AnimEditor::applyCutterFrames() {
    // Un réglage pas encore recalculé ne doit pas appliquer l'ancien découpage.
    if (m_cutterPreviewFrames.empty() || m_cutterAuto.pending() || m_cutterAutoSuspended) {
        runCutterPreview();
    }
    if (m_cutterPreviewFrames.empty()) {
        m_error = "Aucune frame détectée par le Spritesheet Cutter.";
        return;
    }
    recordUndoBeforeChange();
    std::vector<win::AnimFrame> previous;
    if (!m_cutterAppendMode) {
        previous = std::move(m_clip.frames);
        m_clip.frames.clear();
    }
    const int firstIdx = static_cast<int>(m_clip.frames.size());
    for (const auto& sf : m_cutterPreviewFrames) {
        win::AnimFrame fr;
        fr.x = sf.rect.position.x;
        fr.y = sf.rect.position.y;
        fr.w = sf.rect.size.x;
        fr.h = sf.rect.size.y;
        fr.duration = std::max(0.01f, m_cutterDefaultDuration);
        fr.pivotX = 0.5f;
        fr.pivotY = 1.f;
        m_clip.frames.push_back(std::move(fr));
    }
    if (!previous.empty()) detail::keepFrameData(m_clip.frames, previous);
    m_selectedFrame = firstIdx;
    m_selectedBox = -1;
    m_showCutterPreview = false;
    m_dirty = true;
    rebuildPreviewAnimation();
    resetWorkspaceView();
    m_error.clear();
    m_status = std::to_string(m_cutterPreviewFrames.size()) + " frame(s) appliquée(s) au clip.";
}

void AnimEditor::rebuildPreviewAnimation() {
    const bool resumePlayback = m_playing;
    m_previewAnimations.clear();
    const auto tex = activePreviewTexture();
    if (!m_hasClip || !tex || m_clip.frames.empty()) {
        return;
    }

    win::Animation preview;
    preview.name = PreviewAnimationName;
    preview.type = win::AnimationType::Spritesheet;
    preview.texture = tex;
    preview.frameCount = static_cast<int>(m_clip.frames.size());
    preview.frameTime = previewFrameDuration(m_clip.frames.front());
    preview.repeat = m_clip.loop;
    preview.frameRects.reserve(m_clip.frames.size());
    preview.customFrameTimes.reserve(m_clip.frames.size());
    for (const win::AnimFrame& frame : m_clip.frames) {
        preview.frameRects.emplace_back(
            sf::Vector2i(frame.x, frame.y), sf::Vector2i(frame.w, frame.h));
        preview.customFrameTimes.push_back(previewFrameDuration(frame));
    }
    m_previewAnimations.addAnimation(preview);
    m_previewAnimations.play(PreviewAnimationName, PreviewTarget);
    m_previewAnimations.setFrame(m_selectedFrame, PreviewTarget);
    m_previewAnimations.pause(PreviewTarget);
    if (resumePlayback) {
        m_previewAnimations.resume(PreviewTarget);
    }
    m_lastObservedFrame = m_selectedFrame;
    m_lastFrameElapsed = 0.f;
}

bool AnimEditor::frameFitsSheet(const win::AnimFrame& frame) const {
    if (!m_sheetTexture || frame.x < 0 || frame.y < 0 || frame.w <= 0 || frame.h <= 0) {
        return false;
    }
    const sf::Vector2u size = m_sheetTexture->getSize();
    return static_cast<std::int64_t>(frame.x) + frame.w <= size.x &&
           static_cast<std::int64_t>(frame.y) + frame.h <= size.y;
}

void AnimEditor::renderCutterSheetOverlay(sf::RenderWindow& window, const sf::FloatRect& canvas) {
    const auto tex = activePreviewTexture();
    const sf::Vector2u ws = window.getSize();
    const ImGuiIO& io = ImGui::GetIO();
    const float sx = std::max(0.01f, static_cast<float>(ws.x) / std::max(1.f, io.DisplaySize.x));
    const float sy = std::max(0.01f, static_cast<float>(ws.y) / std::max(1.f, io.DisplaySize.y));
    const sf::Vector2f sheetSize = tex
        ? sf::Vector2f(static_cast<float>(tex->getSize().x), static_cast<float>(tex->getSize().y))
        : sf::Vector2f(256.f, 256.f);
    const float fitX = canvas.size.x * 0.85f / std::max(1.f, sheetSize.x);
    const float fitY = canvas.size.y * 0.85f / std::max(1.f, sheetSize.y);
    const float baseScale = std::max(0.05f, std::min(fitX, fitY));
    const float scale = std::max(0.05f, baseScale * m_cutterZoom);
    m_cutterScale = scale / sx;
    m_cutterCenter = {
        (canvas.position.x + canvas.size.x * 0.5f) / sx,
        (canvas.position.y + canvas.size.y * 0.5f) / sy
    };

    sf::View view;
    view.setCenter({sheetSize.x * 0.5f - m_cutterPan.x, sheetSize.y * 0.5f - m_cutterPan.y});
    view.setSize({canvas.size.x / scale, canvas.size.y / scale});
    view.setViewport(sf::FloatRect(
        {canvas.position.x / static_cast<float>(ws.x),
         canvas.position.y / static_cast<float>(ws.y)},
        {canvas.size.x / static_cast<float>(ws.x),
         canvas.size.y / static_cast<float>(ws.y)}));

    const sf::View prev = window.getView();
    window.setView(view);
    drawAdaptiveViewportGrid(window, view, canvas, m_snapEnabled ? static_cast<float>(m_snapStep) : 16.f, true);

    if (tex) {
        sf::Sprite sp(*tex);
        sp.setPosition({0.f, 0.f});
        window.draw(sp);

        sf::RectangleShape border(sheetSize);
        border.setFillColor(sf::Color::Transparent);
        border.setOutlineThickness(1.5f / scale);
        border.setOutlineColor(sf::Color(160, 190, 220, 180));
        window.draw(border);
    }

    for (std::size_t i = 0; i < m_cutterPreviewFrames.size(); ++i) {
        const auto& r = m_cutterPreviewFrames[i].rect;
        sf::RectangleShape box({static_cast<float>(r.size.x), static_cast<float>(r.size.y)});
        box.setPosition({static_cast<float>(r.position.x), static_cast<float>(r.position.y)});
        box.setFillColor(sf::Color(60, 220, 145, 28));
        box.setOutlineThickness(1.4f / scale);
        box.setOutlineColor(sf::Color(60, 225, 150, 230));
        window.draw(box);
    }

    window.setView(prev);
    drawViewportOriginLabels(window, view, canvas, true);
}

void AnimEditor::renderPreview(sf::RenderWindow& window) {
    const ImGuiIO& io = ImGui::GetIO();
    const float displayWidth = std::max(1.f, io.DisplaySize.x);
    const float displayHeight = std::max(1.f, io.DisplaySize.y);
    const float topInset = effectiveTopInset();
    const float canvasHeight = std::max(1.f, displayHeight - topInset);
    const sf::Vector2u windowSize = window.getSize();
    if (windowSize.x < 2u || windowSize.y == 0u) {
        return;
    }
    const float framebufferScaleX =
        std::max(0.01f, static_cast<float>(windowSize.x) / displayWidth);
    const float framebufferScaleY =
        std::max(0.01f, static_cast<float>(windowSize.y) / displayHeight);
    const float panelPixelX = EditorPanelWidth * framebufferScaleX;
    const float previewPixelWidth =
        std::max(1.f, static_cast<float>(windowSize.x) - panelPixelX);
    const float topPixel = topInset * framebufferScaleY;
    const float previewPixelHeight =
        std::max(1.f, static_cast<float>(windowSize.y) - topPixel);
    const sf::FloatRect canvasRect(
        {panelPixelX, topPixel}, {previewPixelWidth, previewPixelHeight});

    if (m_showCutterPreview) {
        renderCutterSheetOverlay(window, canvasRect);
        return;
    }

    const auto drawTex = activePreviewTexture();
    if (!m_hasClip || !drawTex || m_selectedFrame < 0 ||
        m_selectedFrame >= static_cast<int>(m_clip.frames.size())) {
        const float workspaceWidth = std::max(1.f, displayWidth - EditorPanelWidth);
        const float baseScale = 2.f;
        m_workspaceScale = baseScale * m_workspaceZoom;
        m_workspaceCenter = {
            (panelPixelX + previewPixelWidth * 0.5f) / framebufferScaleX,
            (topPixel + previewPixelHeight * 0.5f) / framebufferScaleY
        };
        sf::View emptyView;
        emptyView.setCenter({-m_workspacePan.x, -32.f - m_workspacePan.y});
        emptyView.setSize({previewPixelWidth / (m_workspaceScale * framebufferScaleX),
                           previewPixelHeight / (m_workspaceScale * framebufferScaleY)});
        (void)workspaceWidth;
        emptyView.setViewport(sf::FloatRect(
            {panelPixelX / static_cast<float>(windowSize.x),
             topPixel / static_cast<float>(windowSize.y)},
            {previewPixelWidth / static_cast<float>(windowSize.x),
             previewPixelHeight / static_cast<float>(windowSize.y)}));
        const sf::View previousView = window.getView();
        window.setView(emptyView);
        drawAdaptiveViewportGrid(window, emptyView, canvasRect, m_snapEnabled ? static_cast<float>(m_snapStep) : 16.f, true);
        if (drawTex) {
            sf::Sprite sp(*drawTex);
            const auto sz = drawTex->getSize();
            sp.setOrigin({static_cast<float>(sz.x) * 0.5f, static_cast<float>(sz.y)});
            sp.setPosition({0.f, 0.f});
            window.draw(sp);
        }
        window.setView(previousView);
        drawViewportOriginLabels(window, emptyView, canvasRect, true);
        return;
    }

    const win::AnimFrame& frame = m_clip.frames[static_cast<std::size_t>(m_selectedFrame)];
    if (!frameFitsSheet(frame)) {
        m_error = "The selected frame rectangle is outside the sprite sheet.";
        return;
    }

    const float workspaceWidth = std::max(1.f, displayWidth - EditorPanelWidth);
    const sf::Vector2f extent = detail::clipFrameExtent(m_clip);
    const float fitScale = std::min(
        workspaceWidth * WorkspaceFitFraction / extent.x,
        canvasHeight * WorkspaceFitFraction / extent.y);
    m_workspaceScale = std::max(0.01f, fitScale) * m_workspaceZoom;
    m_workspaceCenter = {
        (panelPixelX + previewPixelWidth * 0.5f) / framebufferScaleX,
        (topPixel + previewPixelHeight * 0.5f) / framebufferScaleY
    };
    const float physicalScaleX = m_workspaceScale * framebufferScaleX;
    const float physicalScaleY = m_workspaceScale * framebufferScaleY;
    const float outlineScale = std::min(physicalScaleX, physicalScaleY);
    const sf::Vector2f viewSize(
        previewPixelWidth / physicalScaleX,
        previewPixelHeight / physicalScaleY);
    sf::View previewView;
    previewView.setCenter({-m_workspacePan.x, -m_workspacePan.y});
    previewView.setSize(viewSize);
    previewView.setViewport(sf::FloatRect(
        {panelPixelX / static_cast<float>(windowSize.x),
         topPixel / static_cast<float>(windowSize.y)},
        {previewPixelWidth / static_cast<float>(windowSize.x),
         previewPixelHeight / static_cast<float>(windowSize.y)}));
    const sf::View previousView = window.getView();
    window.setView(previewView);

    const float baseGrid = m_snapEnabled ? static_cast<float>(m_snapStep) : 1.f;
    drawAdaptiveViewportGrid(window, previewView, canvasRect, baseGrid, true);

    if (m_onionEnabled) {
        for (const auto& ghost : detail::onionSkinFrames(
                 m_selectedFrame, static_cast<int>(m_clip.frames.size()),
                 m_onionBefore, m_onionAfter, m_onionLoop)) {
            const win::AnimFrame& other = m_clip.frames[static_cast<std::size_t>(ghost.index)];
            if (!frameFitsSheet(other)) continue;
            sf::Sprite shadow(*drawTex);
            shadow.setTextureRect(sf::IntRect({other.x, other.y}, {other.w, other.h}));
            shadow.setOrigin({other.pivotX * other.w, other.pivotY * other.h});
            shadow.setColor(detail::onionSkinColor(ghost.offset, m_onionOpacity));
            window.draw(shadow);
        }
    }

    sf::Sprite sprite(*drawTex);
    sprite.setTextureRect(sf::IntRect({frame.x, frame.y}, {frame.w, frame.h}));
    sprite.setOrigin({frame.pivotX * frame.w, frame.pivotY * frame.h});
    sprite.setPosition({0.f, 0.f});
    window.draw(sprite);

    for (std::size_t index = 0; index < frame.boxes.size(); ++index) {
        const win::AnimBox& box = frame.boxes[index];
        const sf::Color color = boxColor(box.type);
        sf::RectangleShape outline({
            static_cast<float>(box.w),
            static_cast<float>(box.h)
        });
        outline.setPosition({
            static_cast<float>(box.x),
            static_cast<float>(box.y)
        });
        outline.setFillColor(sf::Color(color.r, color.g, color.b, 35));
        outline.setOutlineColor(color);
        outline.setOutlineThickness(1.5f / outlineScale);
        window.draw(outline);
        if (static_cast<int>(index) == m_selectedBox) {
            const sf::Vector2f handleSize(8.f / physicalScaleX, 8.f / physicalScaleY);
            const sf::Vector2f corners[] = {
                outline.getPosition(),
                {outline.getPosition().x + box.w, outline.getPosition().y},
                {outline.getPosition().x + box.w, outline.getPosition().y + box.h},
                {outline.getPosition().x, outline.getPosition().y + box.h}
            };
            for (const sf::Vector2f& corner : corners) {
                sf::RectangleShape handle(handleSize);
                handle.setOrigin({handleSize.x * 0.5f, handleSize.y * 0.5f});
                handle.setPosition(corner);
                handle.setFillColor(sf::Color::White);
                handle.setOutlineColor(color);
                handle.setOutlineThickness(1.f / outlineScale);
                window.draw(handle);
            }
        }
    }

    const float markerRadius = 5.f / outlineScale;
    sf::CircleShape worldOrigin(markerRadius);
    worldOrigin.setOrigin({markerRadius, markerRadius});
    worldOrigin.setPosition({0.f, 0.f});
    worldOrigin.setFillColor(sf::Color(255, 245, 150));
    worldOrigin.setOutlineColor(sf::Color(15, 18, 24));
    worldOrigin.setOutlineThickness(1.f / outlineScale);
    window.draw(worldOrigin);
    sf::CircleShape pivotMarker(markerRadius * 0.6f);
    pivotMarker.setOrigin({markerRadius * 0.6f, markerRadius * 0.6f});
    pivotMarker.setPosition({0.f, 0.f});
    pivotMarker.setFillColor(sf::Color::Transparent);
    pivotMarker.setOutlineColor(sf::Color::White);
    pivotMarker.setOutlineThickness(1.f / outlineScale);
    window.draw(pivotMarker);

    window.setView(previousView);
}

void AnimEditor::updateWorkspaceInteraction() {
    const ImGuiIO& io = ImGui::GetIO();
    const ImVec2 mouse = io.MousePos;
    const ImVec2 workspaceMin(EditorPanelWidth, effectiveTopInset());
    const ImVec2 workspaceMax(io.DisplaySize.x, io.DisplaySize.y);
    const bool overCanvas =
        std::isfinite(mouse.x) && std::isfinite(mouse.y) &&
        ImGui::IsMouseHoveringRect(workspaceMin, workspaceMax, false);

    // 1) Navigation autonome dans l'aperçu Cutter (pan clic gauche/droit/molette + zoom sous curseur)
    if (m_showCutterPreview) {
        finishWorkspaceDrag();
        if (m_cutterPanning) {
            if (m_cutterPanButton < 0 || !ImGui::IsMouseDown(m_cutterPanButton)) {
                m_cutterPanning = false;
                m_cutterPanButton = -1;
            } else {
                const float safeScale = std::max(0.01f, m_cutterScale);
                m_cutterPan = {
                    m_cutterPanStart.x + (mouse.x - m_cutterPanStartMouse.x) / safeScale,
                    m_cutterPanStart.y + (mouse.y - m_cutterPanStartMouse.y) / safeScale
                };
            }
            return;
        }
        if (!overCanvas || io.WantCaptureMouse) return;
        if (io.MouseWheel != 0.f) {
            const float safeScale = std::max(0.01f, m_cutterScale);
            const float baseScale = safeScale / std::max(0.01f, m_cutterZoom);
            const sf::Vector2f sheetSize = m_sheetTexture
                ? sf::Vector2f(static_cast<float>(m_sheetTexture->getSize().x),
                               static_cast<float>(m_sheetTexture->getSize().y))
                : sf::Vector2f(256.f, 256.f);
            const sf::Vector2f oldCenter = {sheetSize.x * 0.5f - m_cutterPan.x,
                                            sheetSize.y * 0.5f - m_cutterPan.y};
            const sf::Vector2f anchor = {
                oldCenter.x + (mouse.x - m_cutterCenter.x) / safeScale,
                oldCenter.y + (mouse.y - m_cutterCenter.y) / safeScale
            };
            const float nextZoom = std::clamp(
                m_cutterZoom * std::pow(1.15f, io.MouseWheel), 0.1f, 20.f);
            const float nextScale = std::max(0.01f, baseScale * nextZoom);
            const sf::Vector2f newCenter = {
                anchor.x - (mouse.x - m_cutterCenter.x) / nextScale,
                anchor.y - (mouse.y - m_cutterCenter.y) / nextScale
            };
            m_cutterZoom = nextZoom;
            m_cutterPan = sheetSize * 0.5f - newCenter;
            return;
        }
        for (int btn : {ImGuiMouseButton_Middle, ImGuiMouseButton_Right, ImGuiMouseButton_Left}) {
            if (ImGui::IsMouseClicked(btn)) {
                m_cutterPanning = true;
                m_cutterPanButton = btn;
                m_cutterPanStartMouse = {mouse.x, mouse.y};
                m_cutterPanStart = m_cutterPan;
                return;
            }
        }
        return;
    }

    // 2) Vue sans frame sélectionnée : pan/zoom toujours actifs !
    const bool hasValidFrame = m_hasClip && m_selectedFrame >= 0 &&
                               m_selectedFrame < static_cast<int>(m_clip.frames.size());

    if (m_workspaceDrag != WorkspaceDrag::None) {
        if (m_dragButton < 0 || !ImGui::IsMouseDown(m_dragButton)) {
            finishWorkspaceDrag();
            return;
        }
        const sf::Vector2f screenDelta(
            mouse.x - m_dragStartMouse.x, mouse.y - m_dragStartMouse.y);
        const sf::Vector2f delta =
            detail::screenDeltaToWorld(screenDelta, m_dragStartScale);
        switch (m_workspaceDrag) {
        case WorkspaceDrag::Pan:
            m_workspacePan = {
                m_dragStartPan.x + delta.x,
                m_dragStartPan.y + delta.y
            };
            break;
        case WorkspaceDrag::MoveSprite: {
            if (!hasValidFrame) {
                finishWorkspaceDrag();
                return;
            }
            win::AnimFrame& frame = m_clip.frames[static_cast<std::size_t>(m_selectedFrame)];
            const int startFrame = m_dragStartSnapshot.selectedFrame;
            if (startFrame < 0 ||
                startFrame >= static_cast<int>(m_dragStartSnapshot.clip.frames.size())) {
                finishWorkspaceDrag();
                return;
            }
            const win::AnimFrame& originalFrame =
                m_dragStartSnapshot.clip.frames[static_cast<std::size_t>(startFrame)];
            const sf::Vector2f nextPivot = detail::moveFramePivotByDelta(
                {originalFrame.pivotX, originalFrame.pivotY},
                delta,
                {originalFrame.w, originalFrame.h},
                m_snapEnabled,
                m_snapStep);
            if (std::abs(nextPivot.x - frame.pivotX) > 0.0001f ||
                std::abs(nextPivot.y - frame.pivotY) > 0.0001f) {
                frame.pivotX = nextPivot.x;
                frame.pivotY = nextPivot.y;
                m_dirty = true;
                m_dragModified = true;
            }
            break;
        }
        case WorkspaceDrag::MoveBox:
        case WorkspaceDrag::ResizeBox: {
            if (!hasValidFrame) {
                finishWorkspaceDrag();
                return;
            }
            win::AnimFrame& frame = m_clip.frames[static_cast<std::size_t>(m_selectedFrame)];
            if (m_dragBox < 0 || m_dragBox >= static_cast<int>(frame.boxes.size())) {
                finishWorkspaceDrag();
                return;
            }
            win::AnimBox& box = frame.boxes[static_cast<std::size_t>(m_dragBox)];
            const win::AnimBox nextBox = m_workspaceDrag == WorkspaceDrag::MoveBox
                ? detail::moveBoxByDelta(m_dragStartBox, delta, m_snapEnabled, m_snapStep)
                : detail::resizeBoxByDelta(
                      m_dragStartBox, m_resizeHandle, delta, m_snapEnabled, m_snapStep);
            if (nextBox.x != box.x || nextBox.y != box.y ||
                nextBox.w != box.w || nextBox.h != box.h) {
                box = nextBox;
                m_dirty = true;
                m_dragModified = true;
            }
            break;
        }
        case WorkspaceDrag::None:
            break;
        }
        return;
    }

    if (!overCanvas || io.WantCaptureMouse) {
        return;
    }

    if (io.MouseWheel != 0.f) {
        const float oldScale = std::max(0.01f, m_workspaceScale);
        const detail::WorkspaceTransform oldTransform{
            m_workspaceCenter, m_workspacePan, oldScale};
        const sf::Vector2f worldUnderMouse =
            oldTransform.screenToWorld({mouse.x, mouse.y});
        const float nextZoom = std::clamp(
            m_workspaceZoom * std::pow(1.15f, io.MouseWheel),
            MinWorkspaceZoom, MaxWorkspaceZoom);
        const float baseScale = oldScale / std::max(0.01f, m_workspaceZoom);
        const float nextScale = std::max(0.01f, baseScale * nextZoom);
        m_workspacePan = {
            (mouse.x - m_workspaceCenter.x) / nextScale - worldUnderMouse.x,
            (mouse.y - m_workspaceCenter.y) / nextScale - worldUnderMouse.y
        };
        m_workspaceZoom = nextZoom;
        return;
    }

    if (m_pipette && hasValidFrame && ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
        !ImGui::IsKeyDown(ImGuiKey_Space)) {
        win::AnimFrame& frame = m_clip.frames[static_cast<std::size_t>(m_selectedFrame)];
        const detail::WorkspaceTransform transform{
            m_workspaceCenter, m_workspacePan, m_workspaceScale};
        pickPaletteColor(transform.screenToWorld({mouse.x, mouse.y}), frame);
        return;
    }

    const bool middlePan = ImGui::IsMouseClicked(ImGuiMouseButton_Middle);
    const bool rightPan = ImGui::IsMouseClicked(ImGuiMouseButton_Right);
    const bool spacePan = ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
                          ImGui::IsKeyDown(ImGuiKey_Space);
    if (middlePan || rightPan || spacePan) {
        m_workspaceDrag = WorkspaceDrag::Pan;
        m_dragButton = middlePan ? ImGuiMouseButton_Middle
                                 : (rightPan ? ImGuiMouseButton_Right : ImGuiMouseButton_Left);
    } else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        m_dragButton = ImGuiMouseButton_Left;
        if (!hasValidFrame) {
            m_workspaceDrag = WorkspaceDrag::Pan;
        } else {
            win::AnimFrame& frame = m_clip.frames[static_cast<std::size_t>(m_selectedFrame)];
            const detail::WorkspaceTransform transform{
                m_workspaceCenter, m_workspacePan, m_workspaceScale};
            constexpr float handleRadius = 9.f;
            const int boxCount = static_cast<int>(frame.boxes.size());
            const bool selectedBoxValid =
                m_selectedBox >= 0 && m_selectedBox < boxCount;
            for (int order = 0; order < boxCount &&
                 m_workspaceDrag == WorkspaceDrag::None; ++order) {
                int boxIndex = boxCount - 1 - order;
                if (selectedBoxValid) {
                    if (order == 0) {
                        boxIndex = m_selectedBox;
                    } else if (boxIndex >= m_selectedBox) {
                        ++boxIndex;
                    }
                }
                const win::AnimBox& box = frame.boxes[static_cast<std::size_t>(boxIndex)];
                const sf::Vector2f topLeft = transform.worldToScreen({
                    static_cast<float>(box.x),
                    static_cast<float>(box.y)});
                const sf::Vector2f bottomRight = transform.worldToScreen({
                    static_cast<float>(box.x + box.w),
                    static_cast<float>(box.y + box.h)});
                const float left = topLeft.x;
                const float top = topLeft.y;
                const float right = bottomRight.x;
                const float bottom = bottomRight.y;
                const sf::Vector2f corners[] = {
                    {left, top}, {right, top}, {right, bottom}, {left, bottom}
                };
                for (int handle = 0; handle < 4; ++handle) {
                    if (std::abs(mouse.x - corners[handle].x) <= handleRadius &&
                        std::abs(mouse.y - corners[handle].y) <= handleRadius) {
                        m_selectedBox = boxIndex;
                        m_dragBox = boxIndex;
                        m_resizeHandle = handle;
                        m_dragStartBox = box;
                        m_workspaceDrag = WorkspaceDrag::ResizeBox;
                        break;
                    }
                }
                if (m_workspaceDrag == WorkspaceDrag::None &&
                    mouse.x >= left && mouse.x <= right &&
                    mouse.y >= top && mouse.y <= bottom) {
                    m_selectedBox = boxIndex;
                    m_dragBox = boxIndex;
                    m_dragStartBox = box;
                    m_workspaceDrag = WorkspaceDrag::MoveBox;
                }
            }

            if (m_workspaceDrag == WorkspaceDrag::None) {
                m_selectedBox = -1;
                const sf::Vector2f spriteTopLeft = transform.worldToScreen({
                    -frame.pivotX * frame.w,
                    -frame.pivotY * frame.h});
                const float spriteLeft = spriteTopLeft.x;
                const float spriteTop = spriteTopLeft.y;
                if (mouse.x >= spriteLeft &&
                    mouse.x <= spriteLeft + frame.w * m_workspaceScale &&
                    mouse.y >= spriteTop &&
                    mouse.y <= spriteTop + frame.h * m_workspaceScale) {
                    m_workspaceDrag = WorkspaceDrag::MoveSprite;
                } else {
                    m_workspaceDrag = WorkspaceDrag::Pan;
                }
            }
        }
    } else {
        return;
    }

    if (m_workspaceDrag != WorkspaceDrag::None) {
        m_dragButton = m_dragButton < 0 ? ImGuiMouseButton_Left : m_dragButton;
        m_dragStartMouse = {mouse.x, mouse.y};
        m_dragStartPan = m_workspacePan;
        m_dragStartScale = std::max(0.01f, m_workspaceScale);
        if (m_playing &&
            (m_workspaceDrag == WorkspaceDrag::MoveSprite ||
             m_workspaceDrag == WorkspaceDrag::MoveBox ||
             m_workspaceDrag == WorkspaceDrag::ResizeBox)) {
            m_previewAnimations.pause(PreviewTarget);
            m_playing = false;
        }
        m_dragStartSnapshot = captureSnapshot();
        m_dragModified = false;
        if (hasValidFrame &&
            (m_workspaceDrag == WorkspaceDrag::MoveBox ||
             m_workspaceDrag == WorkspaceDrag::ResizeBox)) {
            win::AnimFrame& frame = m_clip.frames[static_cast<std::size_t>(m_selectedFrame)];
            m_dragStartBox = frame.boxes[static_cast<std::size_t>(m_dragBox)];
        }
    }
}

void AnimEditor::renderCutterTab() {
    ImGui::TextDisabled("win::SpriteSheetCutter natif (tous modes)");
    if (!m_sheetTexture) {
        ImGui::TextWrapped("Chargez une spritesheet dans l'onglet 'Image & Frames' pour utiliser le Cutter.");
        return;
    }
    if (m_sheetComposed && !m_clip.frames.empty()) {
        m_showCutterPreview = false;
        ImGui::TextWrapped("Ces frames viennent d'images séparées : il n'y a rien à découper. "
                           "Pour découper une planche, utilisez « Charger spritesheet... ».");
        return;
    }
    const auto sz = m_sheetTexture->getSize();
    ImGui::Text("Image : %u x %u px", sz.x, sz.y);
    ImGui::Checkbox("Afficher aperçu Cutter sur la spritesheet", &m_showCutterPreview);
    ImGui::Combo("Mode", &m_cutterModeIdx, CutterModeLabels, 5);
    m_cutterConfig.mode = static_cast<win::SpriteSheetCutterConfig::CutMode>(
        std::clamp(m_cutterModeIdx, 0, 4));

    if (m_cutterConfig.mode == win::SpriteSheetCutterConfig::CutMode::Grid ||
        m_cutterConfig.mode == win::SpriteSheetCutterConfig::CutMode::RowByRow ||
        m_cutterConfig.mode == win::SpriteSheetCutterConfig::CutMode::ColumnByColumn) {
        ImGui::DragInt("Largeur frame", &m_cutterConfig.frameWidth, 1.f, 0, 4096);
        ImGui::DragInt("Hauteur frame", &m_cutterConfig.frameHeight, 1.f, 0, 4096);
        ImGui::DragInt("Colonnes (cols)", &m_cutterConfig.cols, 1.f, 0, 256);
        ImGui::DragInt("Lignes (rows)", &m_cutterConfig.rows, 1.f, 0, 256);
        ImGui::DragInt("Margin", &m_cutterConfig.margin, 1.f, 0, 256);
        ImGui::DragInt("Padding", &m_cutterConfig.padding, 1.f, 0, 256);
        ImGui::DragInt("Offset X", &m_cutterConfig.offsetX, 1.f, 0, 2048);
        ImGui::DragInt("Offset Y", &m_cutterConfig.offsetY, 1.f, 0, 2048);
    }
    if (m_cutterConfig.mode == win::SpriteSheetCutterConfig::CutMode::Free ||
        m_cutterConfig.mode == win::SpriteSheetCutterConfig::CutMode::ConnectedComponents) {
        ImGui::Checkbox("Détection Alpha", &m_cutterConfig.autoDetectByAlpha);
        if (m_cutterConfig.autoDetectByAlpha) {
            int thr = static_cast<int>(m_cutterConfig.alphaThreshold);
            if (ImGui::SliderInt("Seuil alpha", &thr, 0, 255)) {
                m_cutterConfig.alphaThreshold = static_cast<std::uint8_t>(thr);
            }
        }
        ImGui::Checkbox("Détection par couleur", &m_cutterConfig.autoDetectByColor);
        if (m_cutterConfig.autoDetectByColor) {
            float col[3] = {
                m_cutterConfig.cutColor.r / 255.f,
                m_cutterConfig.cutColor.g / 255.f,
                m_cutterConfig.cutColor.b / 255.f
            };
            if (ImGui::ColorEdit3("Couleur fond", col)) {
                m_cutterConfig.cutColor = {
                    static_cast<std::uint8_t>(std::clamp(col[0], 0.f, 1.f) * 255.f),
                    static_cast<std::uint8_t>(std::clamp(col[1], 0.f, 1.f) * 255.f),
                    static_cast<std::uint8_t>(std::clamp(col[2], 0.f, 1.f) * 255.f),
                    255
                };
            }
            ImGui::SliderInt("Tolérance", &m_cutterConfig.tolerance, 0, 100);
        }
        ImGui::DragInt("Taille min frame", &m_cutterConfig.minFrameSize, 1.f, 1, 256);
    }
    ImGui::Checkbox("Ignorer frames vides", &m_cutterConfig.removeEmptyFrames);
    ImGui::Checkbox("Trier par position", &m_cutterConfig.sortByPosition);
    ImGui::DragFloat("Durée frame (s)", &m_cutterDefaultDuration, 0.005f, 0.01f, 2.f, "%.3f");

    ImGui::Separator();
    if (m_cutterAutoSuspended) {
        ImGui::TextWrapped("Découpe lente (%.0f ms) : aperçu automatique suspendu pour cette image.",
                           m_cutterLastCost * 1000.0);
        if (ImGui::Button("Actualiser l'aperçu", ImVec2(-1.f, 0.f))) {
            runCutterPreview();
        }
    } else {
        ImGui::TextDisabled(m_cutterAuto.pending() ? "Aperçu : mise à jour..." : "Aperçu automatique");
    }
    ImGui::Text("Frames détectées : %zu", m_cutterPreviewFrames.size());
    if (m_clip.frames.empty()) {
        if (ImGui::Button("Appliquer comme frames", ImVec2(-1.f, 0.f))) {
            m_cutterAppendMode = false;
            applyCutterFrames();
        }
    } else {
        ImGui::TextWrapped("Le clip contient déjà %zu frame(s).", m_clip.frames.size());
        if (ImGui::Button("Ajouter à la suite", ImVec2(-1.f, 0.f))) {
            m_cutterAppendMode = true;
            applyCutterFrames();
        }
        if (ImGui::Button("Remplacer les frames existantes", ImVec2(-1.f, 0.f))) {
            m_cutterAppendMode = false;
            applyCutterFrames();
        }
        ImGui::TextDisabled("Annulable avec Undo.");
    }
    ImGui::Separator();
    if (ImGui::Button("Importer JSON Cutter...") && m_filePicker) {
        std::string err;
        if (auto p = m_filePicker(false, "cutter", m_sheetPath.parent_path(), &err)) {
            if (m_cutter.importFromJson(p->u8string())) {
                m_cutterConfig = m_cutter.getConfig();
                m_cutterModeIdx = static_cast<int>(m_cutterConfig.mode);
                runCutterPreview();
            } else {
                m_error = "Impossible d'importer la configuration Cutter.";
            }
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Exporter JSON...") && m_filePicker) {
        std::string err;
        if (auto p = m_filePicker(true, "cutter",
                                  std::filesystem::path("cutter_config.json"), &err)) {
            m_cutter.setConfig(m_cutterConfig);
            m_cutter.exportToJson(p->u8string());
            m_status = "Config Cutter exportée : " + p->filename().u8string();
        }
    }
}

void AnimEditor::renderPalettesTab() {
    ImGui::TextDisabled("Palette auto-extraite de l'image (.wtpal.json)");
    if (!m_hasSheetImage) {
        ImGui::TextWrapped("Chargez une image ou ajoutez des frames pour afficher automatiquement sa palette.");
        return;
    }

    if (ImGui::Button("Ré-extraire")) {
        extractPaletteFromSheet(true);
    }
    ImGui::SameLine();
    if (ImGui::Button("+ Nouvelle palette")) {
        win::tools::PaletteAsset copy;
        if (m_activePalette >= 0 && m_activePalette < static_cast<int>(m_palettes.size())) {
            copy = m_palettes[static_cast<std::size_t>(m_activePalette)];
        } else {
            copy.colors = m_sourcePaletteColors;
            copy.sourceColors = m_sourcePaletteColors;
        }
        copy.name = "Palette " + std::to_string(m_palettes.size() + 1);
        m_palettes.push_back(std::move(copy));
        m_activePalette = static_cast<int>(m_palettes.size()) - 1;
        copyTextBuf(m_paletteNameBuf, m_palettes.back().name);
        m_palettePreviewDirty = true;
    }
    ImGui::SameLine();
    ImGui::Checkbox("Aperçu live", &m_palettePreviewEnabled);

    if (ImGui::Button("Charger .wtpal.json...") && m_filePicker) {
        std::string err;
        if (auto p = m_filePicker(false, "palette", m_sheetPath.parent_path(), &err)) {
            win::tools::PaletteAsset loaded;
            if (loaded.load(*p, &err)) {
                if (loaded.sourceColors.empty()) loaded.sourceColors = m_sourcePaletteColors;
                m_palettes.push_back(std::move(loaded));
                m_activePalette = static_cast<int>(m_palettes.size()) - 1;
                copyTextBuf(m_paletteNameBuf, m_palettes.back().name);
                m_palettePreviewDirty = true;
                m_status = "Palette chargée : " + p->filename().u8string();
            } else {
                m_error = err;
            }
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Sauvegarder...") && m_activePalette >= 0 && m_filePicker) {
        std::string err;
        auto& pal = m_palettes[static_cast<std::size_t>(m_activePalette)];
        if (auto p = m_filePicker(true, "palette",
                                  std::filesystem::path(pal.name + ".wtpal.json"), &err)) {
            if (pal.save(*p, &err)) {
                m_status = "Palette sauvegardée : " + p->filename().u8string();
            } else {
                m_error = err;
            }
        }
    }

    ImGui::Separator();
    ImGui::Text("Palettes (%zu)", m_palettes.size());
    for (std::size_t i = 0; i < m_palettes.size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::Selectable(m_palettes[i].name.c_str(),
                              m_activePalette == static_cast<int>(i))) {
            m_activePalette = static_cast<int>(i);
            copyTextBuf(m_paletteNameBuf, m_palettes[i].name);
            m_selectedColorIdx = std::clamp(
                m_selectedColorIdx, 0,
                std::max(0, static_cast<int>(m_palettes[i].colors.size()) - 1));
            m_swapColorIdx = -1;
            m_palettePreviewDirty = true;
        }
        ImGui::PopID();
    }

    if (m_activePalette < 0 || m_activePalette >= static_cast<int>(m_palettes.size())) {
        return;
    }
    auto& pal = m_palettes[static_cast<std::size_t>(m_activePalette)];
    ImGui::Separator();
    if (ImGui::InputText("Nom palette", m_paletteNameBuf.data(), m_paletteNameBuf.size())) {
        pal.name = m_paletteNameBuf.data();
    }
    if (ImGui::Button("Réinitialiser source")) {
        pal.colors = m_sourcePaletteColors;
        pal.sourceColors = m_sourcePaletteColors;
        m_palettePreviewDirty = true;
    }
    if (m_palettes.size() > 1) {
        ImGui::SameLine();
        if (ImGui::Button("Supprimer palette")) {
            m_palettes.erase(m_palettes.begin() + m_activePalette);
            m_activePalette = std::clamp(m_activePalette, 0, static_cast<int>(m_palettes.size()) - 1);
            copyTextBuf(m_paletteNameBuf, m_palettes[static_cast<std::size_t>(m_activePalette)].name);
            m_palettePreviewDirty = true;
            return;
        }
    }

    ImGui::Separator();
    ImGui::Text("Couleurs (%zu / 256)", pal.colors.size());
    if (ImGui::Button(m_pipette ? "Cliquez sur le sprite... (annuler)" : "Pipette")) {
        m_pipette = !m_pipette && !m_clip.frames.empty();
        if (m_pipette) m_showCutterPreview = false;
        if (m_clip.frames.empty()) m_status = "Pipette : ajoutez ou découpez d'abord des frames.";
    }
    ImGui::BeginChild("pal-swatches", ImVec2(0.f, 160.f), true);
    const int cols = 8;
    for (std::size_t i = 0; i < pal.colors.size(); ++i) {
        const auto& c = pal.colors[i];
        ImVec4 col(c.r / 255.f, c.g / 255.f, c.b / 255.f, c.a / 255.f);
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::ColorButton("##sw", col,
                               m_selectedColorIdx == static_cast<int>(i)
                                   ? ImGuiColorEditFlags_NoTooltip
                                   : 0,
                               ImVec2(32.f, 24.f))) {
            if (m_swapColorIdx == -2) {
                if (static_cast<int>(i) != m_selectedColorIdx &&
                    m_selectedColorIdx >= 0 &&
                    m_selectedColorIdx < static_cast<int>(pal.colors.size())) {
                    std::swap(pal.colors[static_cast<std::size_t>(m_selectedColorIdx)],
                              pal.colors[i]);
                    m_palettePreviewDirty = true;
                }
                m_swapColorIdx = -1;
            } else {
                m_selectedColorIdx = static_cast<int>(i);
            }
        }
        if ((i + 1) % cols != 0 && i + 1 < pal.colors.size()) {
            ImGui::SameLine();
        }
        ImGui::PopID();
    }
    ImGui::EndChild();

    if (m_selectedColorIdx >= 0 &&
        m_selectedColorIdx < static_cast<int>(pal.colors.size())) {
        auto& c = pal.colors[static_cast<std::size_t>(m_selectedColorIdx)];
        float rgba[4] = {c.r / 255.f, c.g / 255.f, c.b / 255.f, c.a / 255.f};
        ImGui::Text("Entrée #%d", m_selectedColorIdx);
        if (ImGui::ColorEdit4("Couleur RGBA", rgba)) {
            c = {
                static_cast<std::uint8_t>(std::clamp(rgba[0], 0.f, 1.f) * 255.f + 0.5f),
                static_cast<std::uint8_t>(std::clamp(rgba[1], 0.f, 1.f) * 255.f + 0.5f),
                static_cast<std::uint8_t>(std::clamp(rgba[2], 0.f, 1.f) * 255.f + 0.5f),
                static_cast<std::uint8_t>(std::clamp(rgba[3], 0.f, 1.f) * 255.f + 0.5f)
            };
            m_palettePreviewDirty = true;
        }
        if (ImGui::Button(m_swapColorIdx == -2 ? "Cliquez la couleur cible..." : "Échanger avec...")) {
            m_swapColorIdx = (m_swapColorIdx == -2) ? -1 : -2;
        }
    }
    ImGui::TextDisabled("L'image source PNG sur disque n'est jamais modifiée.");
}

void AnimEditor::renderFramesTab() {
    if (ImGui::Button("Nouveau (vide)")) {
        createEmpty();
    }
    ImGui::SameLine();
    if (ImGui::Button("Charger spritesheet...") && m_filePicker) {
        std::string err;
        if (auto p = m_filePicker(false, "image", m_sheetPath.parent_path(), &err)) {
            loadSpriteSheet(*p, &err);
        } else if (!err.empty()) {
            m_error = err;
        }
    }
    if (ImGui::Button("+ Ajouter frame(s) depuis PC...") && m_multiImagePicker) {
        std::string err;
        auto files = m_multiImagePicker(&err);
        if (!files.empty()) {
            appendImagesAsFrames(files, &err);
        } else if (!err.empty()) {
            m_error = err;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Séquence -> PNG") && m_multiImagePicker && m_filePicker) {
        std::string err;
        auto files = m_multiImagePicker(&err);
        if (!files.empty()) {
            if (auto out = m_filePicker(true, "packed_sheet",
                                        std::filesystem::path("spritesheet_packed.png"), &err)) {
                createFromImageSequence(files, *out, &err);
            }
        }
    }

    if (m_hasClip) {
        if (ImGui::CollapsingHeader("Clips du projet (multi-clips)", ImGuiTreeNodeFlags_DefaultOpen)) {
            if (m_clips.empty()) m_clips.push_back(m_clip);
            ImGui::BeginChild("project-clips-list", ImVec2(0.f, 74.f), true);
            for (std::size_t ci = 0; ci < m_clips.size(); ++ci) {
                const bool active = static_cast<int>(ci) == m_activeClipIdx;
                char clabel[128];
                std::snprintf(clabel, sizeof(clabel), "%s  (%zu fr.)##pclip%zu",
                              m_clips[ci].name.c_str(), m_clips[ci].frames.size(), ci);
                if (ImGui::Selectable(clabel, active)) {
                    switchProjectClip(static_cast<int>(ci));
                }
            }
            ImGui::EndChild();
            ImGui::SetNextItemWidth(140.f);
            ImGui::InputText("##newclip", m_newClipNameBuf.data(), m_newClipNameBuf.size());
            ImGui::SameLine();
            if (ImGui::SmallButton("+ Clip")) {
                addProjectClip(m_newClipNameBuf.data(), false);
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Dupl.")) {
                addProjectClip(m_clip.name + "_copy", true);
            }
            if (m_clips.size() > 1) {
                ImGui::SameLine();
                if (ImGui::SmallButton("Suppr")) {
                    removeProjectClip(m_activeClipIdx);
                }
            }
        }
        ImGui::Separator();
        if (ImGui::InputText("Nom clip", m_clipNameBuf.data(), m_clipNameBuf.size())) {
            m_clip.name = m_clipNameBuf.data();
            syncActiveClipToList();
            m_dirty = true;
        }
        if (ImGui::Checkbox("Boucler (loop)", &m_clip.loop)) {
            syncActiveClipToList();
            m_dirty = true;
            rebuildPreviewAnimation();
        }
        float snapF = static_cast<float>(m_snapStep);
        if (drawSnapGridControls(m_snapEnabled, snapF, "anim_snap")) {
            m_snapStep = std::max(1, static_cast<int>(std::lround(snapF)));
        }
        if (ImGui::SmallButton("Centrer vue (Home)")) {
            if (m_showCutterPreview) resetCutterView();
            else resetWorkspaceView();
        }
        ImGui::TextDisabled("%s", viewportNavigationHint());
    }

    if (m_hasClip && !m_clip.frames.empty()) {
        ImGui::Separator();
        ImGui::Text("%s  |  %d frames", m_clip.name.c_str(),
                    static_cast<int>(m_clip.frames.size()));
        ImGui::BeginChild("frame-list", ImVec2(0.f, 76.f), true);
        for (std::size_t i = 0; i < m_clip.frames.size(); ++i) {
            const win::AnimFrame& frame = m_clip.frames[i];
            char label[96];
            std::snprintf(label, sizeof(label), "%03zu  %dx%d  %.3fs",
                          i, frame.w, frame.h, frame.duration);
            if (ImGui::Selectable(label, m_selectedFrame == static_cast<int>(i))) {
                m_showCutterPreview = false;
                selectFrame(static_cast<int>(i));
            }
        }
        ImGui::EndChild();

        int selected = std::clamp(m_selectedFrame, 0,
            static_cast<int>(m_clip.frames.size()) - 1);
        if (ImGui::SliderInt("Scrub", &selected, 0,
                             static_cast<int>(m_clip.frames.size()) - 1)) {
            m_showCutterPreview = false;
            selectFrame(selected);
        }
        if (ImGui::Button("Previous") && selected > 0) {
            selectFrame(selected - 1);
            selected = m_selectedFrame;
        }
        ImGui::SameLine();
        if (ImGui::Button("Next") &&
            selected + 1 < static_cast<int>(m_clip.frames.size())) {
            selectFrame(selected + 1);
            selected = m_selectedFrame;
        }
        ImGui::SameLine();
        if (ImGui::Button(m_playing ? "Pause" : "Play")) {
            if (m_playing) {
                m_previewAnimations.pause(PreviewTarget);
                m_playing = false;
            } else {
                if (!m_clip.loop &&
                    m_lastObservedFrame == static_cast<int>(m_clip.frames.size()) - 1 &&
                    m_lastFrameElapsed >= previewFrameDuration(m_clip.frames.back())) {
                    m_previewAnimations.restart(PreviewTarget);
                    selectFrame(0);
                    selected = 0;
                }
                m_previewAnimations.resume(PreviewTarget);
                m_playing = true;
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Stop")) {
            m_previewAnimations.restart(PreviewTarget);
            m_previewAnimations.pause(PreviewTarget);
            m_playing = false;
            selectFrame(0);
            selected = 0;
        }
        int fpsPreset = m_fpsPreset;
        if (ImGui::Combo("Preview timing", &fpsPreset,
                         PlaybackFpsLabels, 6) && fpsPreset != m_fpsPreset) {
            recordUndoBeforeChange();
            m_fpsPreset = fpsPreset;
            rebuildPreviewAnimation();
        }
        if (m_fpsPreset == CustomFpsPreset) {
            int customFps = m_customFps;
            if (ImGui::InputInt("Custom FPS", &customFps, 1, 10)) {
                customFps = std::clamp(customFps, MinCustomFps, MaxCustomFps);
                if (customFps != m_customFps) {
                    recordUndoBeforeChange();
                    m_customFps = customFps;
                    rebuildPreviewAnimation();
                }
            }
        }
        ImGui::Checkbox("Snap to grid", &m_snapEnabled);
        ImGui::SameLine();
        int snapStep = m_snapStep;
        ImGui::SetNextItemWidth(105.f);
        if (ImGui::DragInt("Snap step", &snapStep, 1.f, 1, 128)) {
            m_snapStep = std::clamp(snapStep, 1, 128);
        }
        if (ImGui::CollapsingHeader("Onion skin")) {
            ImGui::Checkbox("Activer", &m_onionEnabled);
            ImGui::SliderInt("Frames avant", &m_onionBefore, 0, 5);
            ImGui::SliderInt("Frames après", &m_onionAfter, 0, 5);
            ImGui::SliderFloat("Opacité", &m_onionOpacity, 0.05f, 1.f, "%.2f");
            ImGui::Checkbox("Onion en boucle", &m_onionLoop);
        }

        win::AnimFrame& frame = m_clip.frames[static_cast<std::size_t>(selected)];
        ImGui::Separator();
        ImGui::Text("Frame %d of %d", selected + 1,
                    static_cast<int>(m_clip.frames.size()));
        const auto editFloat = [this](
            const char* label,
            float& value,
            float speed,
            float minValue,
            float maxValue,
            const char* format,
            bool rebuildPreview) {
            float edited = value;
            const bool changed = ImGui::DragFloat(
                label, &edited, speed, minValue, maxValue, format);
            if (ImGui::IsItemActivated()) beginHistoryTransaction();
            if (changed) {
                if (!m_historyTransaction) beginHistoryTransaction();
                value = edited;
                m_dirty = true;
                markHistoryTransactionChanged();
                if (rebuildPreview) rebuildPreviewAnimation();
            }
            if (ImGui::IsItemDeactivatedAfterEdit()) finishHistoryTransaction();
        };
        const auto editInt = [this](
            const char* label,
            int& value,
            float speed,
            int minValue,
            int maxValue) {
            int edited = value;
            const bool changed = ImGui::DragInt(
                label, &edited, speed, minValue, maxValue);
            if (ImGui::IsItemActivated()) beginHistoryTransaction();
            if (changed) {
                if (!m_historyTransaction) beginHistoryTransaction();
                value = edited;
                m_dirty = true;
                markHistoryTransactionChanged();
            }
            if (ImGui::IsItemDeactivatedAfterEdit()) finishHistoryTransaction();
        };
        editFloat("Duration (s)", frame.duration, 0.005f, 0.001f, 10.f, "%.3f", true);
        editFloat("Pivot X", frame.pivotX, 0.01f, 0.f, 0.f, "%.3f", false);
        editFloat("Pivot Y", frame.pivotY, 0.01f, 0.f, 0.f, "%.3f", false);
        ImGui::Separator();
        ImGui::TextUnformatted("Hitbox de la frame (positions par rapport au pivot)");
        const auto addBox = [&](win::AnimBoxType type) {
            recordUndoBeforeChange();
            // Plus petite que la frame : les 4 coins restent faciles à attraper.
            const int w = std::max(1, frame.w / 2);
            const int h = std::max(1, frame.h / 2);
            frame.boxes.push_back(
                {type,
                 -static_cast<int>(std::lround(frame.pivotX * frame.w)) + (frame.w - w) / 2,
                 -static_cast<int>(std::lround(frame.pivotY * frame.h)) + (frame.h - h) / 2,
                 w, h});
            m_selectedBox = static_cast<int>(frame.boxes.size()) - 1;
            m_showCutterPreview = false;
            m_dirty = true;
        };
        if (ImGui::Button("+ Hurt")) addBox(win::AnimBoxType::Hurt);
        ImGui::SameLine();
        if (ImGui::Button("+ Hit")) addBox(win::AnimBoxType::Hit);
        ImGui::SameLine();
        if (ImGui::Button("+ Collision")) addBox(win::AnimBoxType::Collision);
        if (!frame.boxes.empty() && ImGui::Button("Copier ces boxes sur toutes les frames")) {
            recordUndoBeforeChange();
            const auto boxes = frame.boxes;
            for (auto& other : m_clip.frames) other.boxes = boxes;
            m_dirty = true;
        }
        for (std::size_t i = 0; i < frame.boxes.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            win::AnimBox& box = frame.boxes[i];
            ImGui::Separator();
            char boxLabel[32];
            std::snprintf(boxLabel, sizeof(boxLabel), "Box %zu", i + 1);
            if (ImGui::Selectable(boxLabel, m_selectedBox == static_cast<int>(i))) {
                m_selectedBox = static_cast<int>(i);
            }
            int type = static_cast<int>(box.type);
            const char* types[] = {"Hurt", "Hit", "Collision"};
            if (ImGui::Combo("Type", &type, types, 3)) {
                recordUndoBeforeChange();
                box.type = static_cast<win::AnimBoxType>(type);
                m_dirty = true;
            }
            editInt("X", box.x, 1.f, 0, 0);
            editInt("Y", box.y, 1.f, 0, 0);
            editInt("Width", box.w, 1.f, 1, 0);
            editInt("Height", box.h, 1.f, 1, 0);
            if (ImGui::Button("Remove box")) {
                recordUndoBeforeChange();
                frame.boxes.erase(frame.boxes.begin() + static_cast<std::ptrdiff_t>(i));
                if (m_selectedBox == static_cast<int>(i)) m_selectedBox = -1;
                else if (m_selectedBox > static_cast<int>(i)) --m_selectedBox;
                m_dirty = true;
                ImGui::PopID();
                break;
            }
            ImGui::PopID();
        }
    } else {
        ImGui::Separator();
        ImGui::TextDisabled("Aucune frame pour l'instant.\nChargez une spritesheet puis découpez-la dans 'Cutter',\nou utilisez '+ Ajouter frame(s) depuis PC...'.");
    }
}

void AnimEditor::renderGalleryTab() {
    ImGui::TextUnformatted("Images chargées (multi-assets)");
    ImGui::TextDisabled("Les images importées restent ici sans s'écraser.");
    if (ImGui::Button("+ Importer image(s)...", ImVec2(-1.f, 0.f)) && m_multiImagePicker) {
        std::string err;
        auto files = m_multiImagePicker(&err);
        int imported = 0;
        for (const auto& p : files) {
            sf::Image img;
            if (img.loadFromFile(p.string())) {
                auto tex = std::make_shared<sf::Texture>();
                if (tex->loadFromImage(img)) {
                    std::error_code ec;
                    const auto absP = std::filesystem::absolute(p, ec);
                    registerImageInGallery(ec ? p : absP, img, tex, false);
                    ++imported;
                }
            }
        }
        if (imported > 0) {
            m_status = std::to_string(imported) + " image(s) ajoutée(s) à la galerie.";
        } else if (!err.empty()) {
            m_error = err;
        }
    }
    ImGui::Separator();
    if (m_imageGallery.empty()) {
        ImGui::TextDisabled("Aucune image dans la galerie.\nImportez des PNG/JPG ou ouvrez une spritesheet.");
        return;
    }
    int removeIdx = -1;
    for (std::size_t i = 0; i < m_imageGallery.size(); ++i) {
        const auto& asset = m_imageGallery[i];
        const auto sz = asset.texture ? asset.texture->getSize() : sf::Vector2u{};
        const bool isActive = static_cast<int>(i) == m_activeImageIdx;
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::Selectable(
                (asset.name + "  (" + std::to_string(sz.x) + "x" + std::to_string(sz.y) + ")").c_str(),
                isActive)) {
            activateGalleryImage(static_cast<int>(i), false);
        }
        if (isActive) {
            if (ImGui::SmallButton("Ouvrir dans Cutter")) {
                activateGalleryImage(static_cast<int>(i), true);
            }
            ImGui::SameLine();
            if (!asset.path.empty() && ImGui::SmallButton("+ Frame")) {
                appendImagesAsFrames({asset.path}, nullptr);
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Retirer")) {
                removeIdx = static_cast<int>(i);
            }
        }
        ImGui::PopID();
    }
    if (removeIdx >= 0) {
        m_imageGallery.erase(m_imageGallery.begin() + removeIdx);
        if (m_activeImageIdx == removeIdx) m_activeImageIdx = -1;
        else if (m_activeImageIdx > removeIdx) --m_activeImageIdx;
    }
}

void AnimEditor::renderUi() {
    if (!m_styleConfigured) {
        configureEditorStyle();
        m_styleConfigured = true;
    }

    const ImVec2 displaySize = ImGui::GetIO().DisplaySize;
    const float topInset = effectiveTopInset();
    ImGui::SetNextWindowPos({0.f, topInset}, ImGuiCond_Always);
    ImGui::SetNextWindowSize(
        {EditorPanelWidth, std::max(1.f, displaySize.y - topInset)},
        ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.97f);
    const ImGuiWindowFlags panelFlags =
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoCollapse;
    if (ImGui::Begin("Animation Editor##AnimEditorV1", nullptr, panelFlags)) {
        if (ImGui::Button("Undo")) undo();
        ImGui::SameLine();
        if (ImGui::Button("Redo")) redo();
        ImGui::SameLine();
        ImGui::TextUnformatted(m_dirty ? "* Modifié" : "Prêt");
        if (!m_status.empty()) {
            ImGui::TextDisabled("%s", m_status.c_str());
        }
        if (!m_error.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.f, 0.38f, 0.32f, 1.f));
            ImGui::TextWrapped("%s", m_error.c_str());
            ImGui::PopStyleColor();
        }
        ImGui::Separator();
        if (ImGui::BeginTabBar("##anim-editor-tabs")) {
            if (ImGui::BeginTabItem("Image & Frames")) {
                if (m_onCutterTab) {
                    m_onCutterTab = false;
                    if (!m_clip.frames.empty()) m_showCutterPreview = false;
                }
                m_pipette = false;
                renderFramesTab();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Galerie")) {
                m_pipette = false;
                renderGalleryTab();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Cutter")) {
                if (!m_onCutterTab) {
                    m_onCutterTab = true;
                    if (!m_cutterPreviewFrames.empty()) m_showCutterPreview = true;
                }
                m_pipette = false;
                renderCutterTab();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Palettes")) {
                renderPalettesTab();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
    }
    ImGui::End();
    updateWorkspaceInteraction();

    if (m_hasClip && !m_showCutterPreview && m_selectedFrame >= 0 &&
        m_selectedFrame < static_cast<int>(m_clip.frames.size())) {
        const ImGuiIO& io = ImGui::GetIO();
        ImDrawList* drawList = ImGui::GetForegroundDrawList();
        const detail::WorkspaceTransform transform{
            m_workspaceCenter, m_workspacePan, m_workspaceScale};
        const sf::Vector2f worldOriginScreen = transform.worldToScreen({0.f, 0.f});
        drawList->AddText(
            ImVec2(EditorPanelWidth + 12.f, topInset + 8.f),
            IM_COL32(210, 220, 235, 220),
            "Glisser sprite/box | Vue: clic droit / molette / Espace | Zoom: molette | Home: reset");
        const win::AnimFrame& frame =
            m_clip.frames[static_cast<std::size_t>(m_selectedFrame)];
        char rateLabel[96];
        if (m_fpsPreset == 0) {
            std::snprintf(rateLabel, sizeof(rateLabel), "Clip timing  %.1f FPS",
                          1.f / previewFrameDuration(frame));
        } else if (m_fpsPreset == CustomFpsPreset) {
            std::snprintf(rateLabel, sizeof(rateLabel), "Preview  %d FPS", m_customFps);
        } else {
            std::snprintf(rateLabel, sizeof(rateLabel), "Preview  %d FPS",
                          PlaybackFpsPresets[m_fpsPreset]);
        }
        drawList->AddText(
            ImVec2(EditorPanelWidth + 12.f, topInset + 27.f),
            IM_COL32(210, 220, 235, 220),
            rateLabel);
        drawList->AddText(
            ImVec2(worldOriginScreen.x + 7.f, worldOriginScreen.y + 5.f),
            IM_COL32(255, 245, 150, 255), "0,0");
        drawList->AddText(
            ImVec2(worldOriginScreen.x + 7.f, worldOriginScreen.y - 18.f),
            IM_COL32(255, 255, 255, 255), "pivot");
        drawList->AddText(
            ImVec2(io.DisplaySize.x - 18.f, worldOriginScreen.y + 5.f),
            IM_COL32(220, 96, 96, 255), "X");
        drawList->AddText(
            ImVec2(worldOriginScreen.x + 5.f, topInset + 4.f),
            IM_COL32(92, 184, 220, 255), "Y");
    }
}

} // namespace win::tools
