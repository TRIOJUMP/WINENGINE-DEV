#include "AnimEditor.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstddef>
#include <iterator>
#include <cstdint>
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
    m_history.clear();
    m_historyTransaction.reset();
    m_historyTransactionModified = false;
    m_hasClip = true;
    resetWorkspaceView();
    m_error.clear();
    m_status = "Loaded " + m_clipPath.filename().u8string();

    m_sheetTexture.reset();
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
            m_sheetTexture = std::move(texture);
        } else {
            m_error = "Could not load sprite sheet: " + sheetPath.u8string();
        }
    } else {
        m_error = "The clip does not specify a sprite sheet.";
    }

    rebuildPreviewAnimation();
    return true;
}

bool AnimEditor::createFromPreset(const std::filesystem::path& path, std::string* error) {
    if (!loadFile(path, error)) {
        return false;
    }
    m_clip.name = "New Animation";
    m_dirty = true;
    m_requiresSaveAs = true;
    m_error.clear();
    m_status = "Started from the Idle base preset. Use File > Save As to create a copy.";
    rebuildPreviewAnimation();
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

void AnimEditor::finishHistoryTransaction() {
    if (m_historyTransaction && m_historyTransactionModified) {
        m_history.pushUndo(*m_historyTransaction);
    }
    m_historyTransaction.reset();
    m_historyTransactionModified = false;
}

void AnimEditor::recordUndoBeforeChange() {
    if (m_historyTransaction) {
        markHistoryTransactionChanged();
    } else {
        m_history.pushUndo(captureSnapshot());
    }
}

void AnimEditor::undo() {
    finishWorkspaceDrag();
    finishHistoryTransaction();
    EditorSnapshot restored;
    if (m_history.undo(captureSnapshot(), restored)) {
        applySnapshot(restored);
    }
}

void AnimEditor::redo() {
    finishWorkspaceDrag();
    finishHistoryTransaction();
    EditorSnapshot restored;
    if (m_history.redo(captureSnapshot(), restored)) {
        applySnapshot(restored);
    }
}

void AnimEditor::finishWorkspaceDrag() {
    if (m_dragModified &&
        (m_workspaceDrag == WorkspaceDrag::MoveSprite ||
         m_workspaceDrag == WorkspaceDrag::MoveBox ||
         m_workspaceDrag == WorkspaceDrag::ResizeBox)) {
        m_history.pushUndo(m_dragStartSnapshot);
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

void AnimEditor::update(float dt) {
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

void AnimEditor::rebuildPreviewAnimation() {
    const bool resumePlayback = m_playing;
    m_previewAnimations.clear();
    if (!m_hasClip || !m_sheetTexture || m_clip.frames.empty()) {
        return;
    }

    win::Animation preview;
    preview.name = PreviewAnimationName;
    preview.type = win::AnimationType::Spritesheet;
    preview.texture = m_sheetTexture;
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

void AnimEditor::renderPreview(sf::RenderWindow& window) {
    if (!m_hasClip || !m_sheetTexture || m_selectedFrame < 0 ||
        m_selectedFrame >= static_cast<int>(m_clip.frames.size())) {
        return;
    }
    const win::AnimFrame& frame = m_clip.frames[static_cast<std::size_t>(m_selectedFrame)];
    if (!frameFitsSheet(frame)) {
        m_error = "The selected frame rectangle is outside the sprite sheet.";
        return;
    }

    const ImGuiIO& io = ImGui::GetIO();
    const float displayWidth = std::max(1.f, io.DisplaySize.x);
    const float displayHeight = std::max(1.f, io.DisplaySize.y);
    const float topInset = ImGui::GetFrameHeight();
    const float canvasHeight = std::max(1.f, displayHeight - topInset);
    const sf::Vector2u windowSize = window.getSize();
    if (windowSize.x < 2u || windowSize.y == 0u) {
        return;
    }
    const float framebufferScaleX =
        std::max(0.01f, static_cast<float>(windowSize.x) / displayWidth);
    const float framebufferScaleY =
        std::max(0.01f, static_cast<float>(windowSize.y) / displayHeight);
    const float workspaceWidth = std::max(1.f, displayWidth - EditorPanelWidth);
    const float fitScale = std::min(
        workspaceWidth * WorkspaceFitFraction / static_cast<float>(frame.w),
        canvasHeight * WorkspaceFitFraction / static_cast<float>(frame.h));
    m_workspaceScale = std::max(0.01f, fitScale) * m_workspaceZoom;
    const float panelPixelX = EditorPanelWidth * framebufferScaleX;
    const float previewPixelWidth =
        std::max(1.f, static_cast<float>(windowSize.x) - panelPixelX);
    const float topPixel = topInset * framebufferScaleY;
    const float previewPixelHeight =
        std::max(1.f, static_cast<float>(windowSize.y) - topPixel);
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

    const float left = -m_workspacePan.x - viewSize.x * 0.5f;
    const float top = -m_workspacePan.y - viewSize.y * 0.5f;
    const float right = left + viewSize.x;
    const float bottom = top + viewSize.y;
    sf::RectangleShape background(viewSize);
    background.setPosition({left, top});
    background.setFillColor(sf::Color(21, 27, 36));
    window.draw(background);

    float gridStep = m_snapEnabled ? static_cast<float>(m_snapStep) : 1.f;
    while (gridStep * m_workspaceScale < 12.f) {
        gridStep *= 2.f;
    }
    const float lineThicknessX = 0.8f / physicalScaleX;
    const float lineThicknessY = 0.8f / physicalScaleY;
    for (float x = std::floor(left / gridStep) * gridStep; x <= right; x += gridStep) {
        const int index = static_cast<int>(std::lround(x / gridStep));
        sf::RectangleShape line({lineThicknessX, viewSize.y});
        line.setPosition({x, top});
        line.setFillColor(index % 5 == 0
            ? sf::Color(54, 66, 82) : sf::Color(37, 47, 61));
        window.draw(line);
    }
    for (float y = std::floor(top / gridStep) * gridStep; y <= bottom; y += gridStep) {
        const int index = static_cast<int>(std::lround(y / gridStep));
        sf::RectangleShape line({viewSize.x, lineThicknessY});
        line.setPosition({left, y});
        line.setFillColor(index % 5 == 0
            ? sf::Color(54, 66, 82) : sf::Color(37, 47, 61));
        window.draw(line);
    }

    const float axisThicknessX = 1.5f / physicalScaleX;
    const float axisThicknessY = 1.5f / physicalScaleY;
    sf::RectangleShape xAxis({viewSize.x, axisThicknessY});
    xAxis.setPosition({left, -axisThicknessY * 0.5f});
    xAxis.setFillColor(sf::Color(220, 96, 96));
    window.draw(xAxis);
    sf::RectangleShape yAxis({axisThicknessX, viewSize.y});
    yAxis.setPosition({-axisThicknessX * 0.5f, top});
    yAxis.setFillColor(sf::Color(92, 184, 220));
    window.draw(yAxis);

    sf::Sprite sprite(*m_sheetTexture);
    m_previewAnimations.applyToSprite(sprite, PreviewTarget);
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
    if (!m_hasClip || m_selectedFrame < 0 ||
        m_selectedFrame >= static_cast<int>(m_clip.frames.size())) {
        finishWorkspaceDrag();
        return;
    }

    const ImGuiIO& io = ImGui::GetIO();
    const ImVec2 mouse = io.MousePos;
    const ImVec2 workspaceMin(EditorPanelWidth, 0.f);
    const ImVec2 workspaceMax(io.DisplaySize.x, io.DisplaySize.y);
    const bool hovered =
        ImGui::IsMouseHoveringRect(workspaceMin, workspaceMax, false);
    win::AnimFrame& frame = m_clip.frames[static_cast<std::size_t>(m_selectedFrame)];

    if (m_workspaceDrag != WorkspaceDrag::None) {
        if (!ImGui::IsMouseDown(m_dragButton)) {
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

    if (!hovered || !std::isfinite(mouse.x) || !std::isfinite(mouse.y)) {
        return;
    }

    if (io.MouseWheel != 0.f) {
        const float oldScale = m_workspaceScale;
        const detail::WorkspaceTransform oldTransform{
            m_workspaceCenter, m_workspacePan, oldScale};
        const sf::Vector2f worldUnderMouse =
            oldTransform.screenToWorld({mouse.x, mouse.y});
        const float nextZoom = std::clamp(
            m_workspaceZoom * std::pow(1.15f, io.MouseWheel),
            MinWorkspaceZoom, MaxWorkspaceZoom);
        const float baseScale = oldScale / m_workspaceZoom;
        const float nextScale = baseScale * nextZoom;
        m_workspacePan = {
            (mouse.x - m_workspaceCenter.x) / nextScale - worldUnderMouse.x,
            (mouse.y - m_workspaceCenter.y) / nextScale - worldUnderMouse.y
        };
        m_workspaceZoom = nextZoom;
        return;
    }

    const bool middlePan = ImGui::IsMouseClicked(ImGuiMouseButton_Middle);
    const bool spacePan = ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
                          ImGui::IsKeyDown(ImGuiKey_Space);
    if (middlePan || spacePan) {
        m_workspaceDrag = WorkspaceDrag::Pan;
        m_dragButton = middlePan ? ImGuiMouseButton_Middle : ImGuiMouseButton_Left;
    } else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        const detail::WorkspaceTransform transform{
            m_workspaceCenter, m_workspacePan, m_workspaceScale};
        const sf::Vector2f mousePosition(mouse.x, mouse.y);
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
                m_dragButton = ImGuiMouseButton_Left;
            }
        }
    } else {
        return;
    }

    if (m_workspaceDrag != WorkspaceDrag::None) {
        m_dragButton = m_dragButton < 0 ? ImGuiMouseButton_Left : m_dragButton;
        m_dragStartMouse = {mouse.x, mouse.y};
        m_dragStartPan = m_workspacePan;
        m_dragStartScale = m_workspaceScale;
        if (m_playing &&
            (m_workspaceDrag == WorkspaceDrag::MoveSprite ||
             m_workspaceDrag == WorkspaceDrag::MoveBox ||
             m_workspaceDrag == WorkspaceDrag::ResizeBox)) {
            m_previewAnimations.pause(PreviewTarget);
            m_playing = false;
        }
        m_dragStartSnapshot = captureSnapshot();
        m_dragModified = false;
        if (m_workspaceDrag == WorkspaceDrag::MoveBox ||
            m_workspaceDrag == WorkspaceDrag::ResizeBox) {
            m_dragStartBox = frame.boxes[static_cast<std::size_t>(m_dragBox)];
        }
    }
}

void AnimEditor::renderUi() {
    if (!m_styleConfigured) {
        configureEditorStyle();
        m_styleConfigured = true;
    }

    const ImVec2 displaySize = ImGui::GetIO().DisplaySize;
    const float topInset = ImGui::GetFrameHeight();
    ImGui::SetNextWindowPos({0.f, topInset}, ImGuiCond_Always);
    ImGui::SetNextWindowSize(
        {EditorPanelWidth, std::max(1.f, displaySize.y - topInset)},
        ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.97f);
    const ImGuiWindowFlags panelFlags =
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoCollapse;
    if (ImGui::Begin("Animation Editor##AnimEditorV1", nullptr, panelFlags)) {
        if (ImGui::Button("Undo")) {
            undo();
        }
        ImGui::SameLine();
        if (ImGui::Button("Redo")) {
            redo();
        }
        ImGui::SameLine();
        ImGui::TextUnformatted(m_dirty ? "Unsaved" : " ");
        if (m_hasClip) {
            ImGui::TextDisabled("%s", m_clip.name.c_str());
        } else {
            ImGui::TextWrapped("Choose File > New animation from base or Open animation.");
        }

        if (!m_status.empty()) {
            ImGui::TextDisabled("%s", m_status.c_str());
        }
        if (!m_error.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.f, 0.38f, 0.32f, 1.f));
            ImGui::TextWrapped("%s", m_error.c_str());
            ImGui::PopStyleColor();
        }

        if (m_hasClip && !m_clip.frames.empty()) {
            ImGui::Separator();
            ImGui::Text("%s  |  %d frames", m_clip.name.c_str(),
                        static_cast<int>(m_clip.frames.size()));
            ImGui::BeginChild("frame-list", ImVec2(0.f, 72.f), true);
            for (std::size_t i = 0; i < m_clip.frames.size(); ++i) {
                const win::AnimFrame& frame = m_clip.frames[i];
                char label[96];
                std::snprintf(label, sizeof(label), "%03zu  %dx%d  %.3fs",
                              i, frame.w, frame.h, frame.duration);
                if (ImGui::Selectable(label, m_selectedFrame == static_cast<int>(i))) {
                    selectFrame(static_cast<int>(i));
                }
            }
            ImGui::EndChild();

            int selected = std::clamp(m_selectedFrame, 0,
                static_cast<int>(m_clip.frames.size()) - 1);
            if (ImGui::SliderInt("Scrub", &selected, 0,
                                 static_cast<int>(m_clip.frames.size()) - 1)) {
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
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip(
                    "Changes playback preview timing only; authored frame durations stay saved.");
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
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip(
                        "Preview at this rate without changing the clip's frame durations.");
                }
            }
            if (m_fpsPreset == 0) {
                const float duration =
                    previewFrameDuration(m_clip.frames[static_cast<std::size_t>(selected)]);
                ImGui::TextDisabled("Clip timing: %.3fs / %.1f FPS",
                                    duration, 1.f / duration);
            } else if (m_fpsPreset == CustomFpsPreset) {
                ImGui::TextDisabled(
                    "Preview rate: %d FPS (clip durations unchanged)", m_customFps);
            } else {
                ImGui::TextDisabled("Preview rate: %d FPS (clip durations unchanged)",
                                    PlaybackFpsPresets[m_fpsPreset]);
            }
            ImGui::Checkbox("Snap to grid", &m_snapEnabled);
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip(
                    "Snap sprite pivots and box edges to the selected pixel step while dragging.");
            }
            ImGui::SameLine();
            int snapStep = m_snapStep;
            ImGui::SetNextItemWidth(105.f);
            if (ImGui::DragInt("Snap step", &snapStep, 1.f, 1, 128)) {
                m_snapStep = std::clamp(snapStep, 1, 128);
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Grid spacing in source-image pixels.");
            }
            ImGui::TextDisabled(
                "Drag sprite to move its pivot; drag boxes/corners; middle/Space pan; wheel zoom.");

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
                if (ImGui::IsItemActivated()) {
                    beginHistoryTransaction();
                }
                if (changed) {
                    if (!m_historyTransaction) {
                        beginHistoryTransaction();
                    }
                    value = edited;
                    m_dirty = true;
                    markHistoryTransactionChanged();
                    if (rebuildPreview) {
                        rebuildPreviewAnimation();
                    }
                }
                if (ImGui::IsItemDeactivatedAfterEdit()) {
                    finishHistoryTransaction();
                }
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
                if (ImGui::IsItemActivated()) {
                    beginHistoryTransaction();
                }
                if (changed) {
                    if (!m_historyTransaction) {
                        beginHistoryTransaction();
                    }
                    value = edited;
                    m_dirty = true;
                    markHistoryTransactionChanged();
                }
                if (ImGui::IsItemDeactivatedAfterEdit()) {
                    finishHistoryTransaction();
                }
            };
            editFloat("Duration (s)", frame.duration, 0.005f,
                      0.001f, 10.f, "%.3f", true);
            editFloat("Pivot X", frame.pivotX, 0.01f, 0.f, 0.f, "%.3f", false);
            editFloat("Pivot Y", frame.pivotY, 0.01f, 0.f, 0.f, "%.3f", false);
            ImGui::Separator();
            ImGui::Text("Boxes relative to pivot");
            if (ImGui::Button("Add box")) {
                recordUndoBeforeChange();
                frame.boxes.push_back(
                    {win::AnimBoxType::Hurt,
                     -static_cast<int>(std::lround(frame.pivotX * frame.w)),
                     -static_cast<int>(std::lround(frame.pivotY * frame.h)),
                     frame.w, frame.h});
                m_selectedBox = static_cast<int>(frame.boxes.size()) - 1;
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
                    frame.boxes.erase(frame.boxes.begin() +
                                      static_cast<std::ptrdiff_t>(i));
                    if (m_selectedBox == static_cast<int>(i)) {
                        m_selectedBox = -1;
                    } else if (m_selectedBox > static_cast<int>(i)) {
                        --m_selectedBox;
                    }
                    m_dirty = true;
                    ImGui::PopID();
                    break;
                }
                ImGui::PopID();
            }
        } else if (m_hasClip) {
            ImGui::TextDisabled("The loaded clip contains no frames.");
        } else {
            ImGui::TextDisabled("Load an .anim.json v1 clip to begin.");
        }
    }
    ImGui::End();
    updateWorkspaceInteraction();

    if (m_hasClip && m_selectedFrame >= 0) {
        const ImGuiIO& io = ImGui::GetIO();
        ImDrawList* drawList = ImGui::GetForegroundDrawList();
        const float topInset = ImGui::GetFrameHeight();
        const detail::WorkspaceTransform transform{
            m_workspaceCenter, m_workspacePan, m_workspaceScale};
        const sf::Vector2f worldOriginScreen =
            transform.worldToScreen({0.f, 0.f});
        const sf::Vector2f pivotScreen =
            worldOriginScreen;
        drawList->AddText(
            ImVec2(EditorPanelWidth + 12.f, topInset + 8.f),
            IM_COL32(210, 220, 235, 220),
            "Drag sprite to move pivot / drag box | Middle or Space pan | Wheel zoom");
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
            ImVec2(pivotScreen.x + 7.f, pivotScreen.y - 18.f),
            IM_COL32(255, 255, 255, 255), "pivot");
        drawList->AddText(
            ImVec2(io.DisplaySize.x - 18.f, worldOriginScreen.y + 5.f),
            IM_COL32(220, 96, 96, 255), "X");
        drawList->AddText(
            ImVec2(worldOriginScreen.x + 5.f, 4.f),
            IM_COL32(92, 184, 220, 255), "Y");
    }
}

} // namespace win::tools
