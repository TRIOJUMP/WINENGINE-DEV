#include "AnimationDocumentModel.hpp"

#include <SFML/Graphics/Image.hpp>
#include <QCoreApplication>

#include <algorithm>
#include <cmath>
#include <limits>
#include <system_error>

#ifndef WINTOOLS_ASSET_DIR
#define WINTOOLS_ASSET_DIR "assets"
#endif

namespace win::tools::qt {
namespace {

bool setError(std::string* error, const std::string& message) {
    if (error) {
        *error = message;
    }
    return false;
}

std::filesystem::path bundledPresetPath() {
    const auto deployed = std::filesystem::path(
        QCoreApplication::applicationDirPath().toStdWString()) /
        "assets" / "presets" / "idle.anim.json";
    if (std::filesystem::exists(deployed)) {
        return deployed;
    }
    return std::filesystem::path(WINTOOLS_ASSET_DIR) / "presets" / "idle.anim.json";
}

} // namespace

AnimationDocumentModel::AnimationDocumentModel() {
    createEmpty();
    m_dirty = false;
}

void AnimationDocumentModel::createEmpty() {
    m_undo.clear();
    m_redo.clear();
    m_document = {};
    m_document.clipName = "Untitled";
    m_path.clear();
    m_selectedFrame = -1;
    m_dirty = true;
}

bool AnimationDocumentModel::createIdlePreset(std::string* error) {
    AnimationDocument preset;
    const auto presetPath = bundledPresetPath();
    if (!preset.load(presetPath, error)) {
        return false;
    }
    m_document = std::move(preset);
    m_undo.clear();
    m_redo.clear();
    m_path.clear();
    m_selectedFrame = m_document.frames.empty() ? -1 : 0;
    m_dirty = true;
    return true;
}

bool AnimationDocumentModel::open(const std::filesystem::path& path, std::string* error) {
    AnimationDocument loaded;
    if (!loaded.load(path, error)) {
        return false;
    }
    m_document = std::move(loaded);
    m_undo.clear();
    m_redo.clear();
    m_path = path;
    m_selectedFrame = m_document.frames.empty() ? -1 : 0;
    m_dirty = false;
    return true;
}

bool AnimationDocumentModel::save(std::string* error) {
    if (m_path.empty()) {
        return setError(error, "Save As is required for a new animation.");
    }
    if (!m_document.save(m_path, error)) {
        return false;
    }
    m_dirty = false;
    return true;
}

bool AnimationDocumentModel::saveAs(const std::filesystem::path& path,
                                    std::string* error) {
    if (path.empty()) {
        return setError(error, "An animation output path is required.");
    }

    AnimationDocument output = m_document;
    if (!output.spriteSheet.empty()) {
        const auto sourceSheet = resolveSpriteSheet();
        if (!sourceSheet.empty() && std::filesystem::exists(sourceSheet)) {
            std::error_code ec;
            auto relative = std::filesystem::relative(sourceSheet, path.parent_path(), ec);
            output.spriteSheet = ec ? sourceSheet.u8string() : relative.u8string();
        }
    }
    if (!output.save(path, error)) {
        return false;
    }
    m_document = std::move(output);
    m_path = path;
    m_dirty = false;
    return true;
}

bool AnimationDocumentModel::addFrameFromSheet(
    const std::filesystem::path& sheetPath, std::string* error) {
    sf::Image sheet;
    if (!sheet.loadFromFile(sheetPath)) {
        return setError(error, "Unable to load the selected spritesheet image.");
    }
    const auto size = sheet.getSize();
    if (size.x == 0 || size.y == 0 ||
        size.x > static_cast<unsigned>(std::numeric_limits<int>::max()) ||
        size.y > static_cast<unsigned>(std::numeric_limits<int>::max())) {
        return setError(error, "The spritesheet dimensions are invalid.");
    }

    if (m_document.spriteSheet.empty()) {
        m_document.spriteSheet = sheetPath.u8string();
    }
    AnimationFrameData frame;
    if (!m_document.frames.empty()) {
        const std::size_t cloneIndex = m_selectedFrame >= 0
            ? static_cast<std::size_t>(m_selectedFrame) : 0;
        frame = m_document.frames.at(cloneIndex);
        frame.name += " copy";
    } else {
        frame.name = "Frame 1";
        frame.rect = sf::IntRect({0, 0},
            {static_cast<int>(size.x), static_cast<int>(size.y)});
        frame.pivot = {0.5f, 1.f};
    }
    pushUndo();
    m_document.frames.push_back(std::move(frame));
    m_selectedFrame = static_cast<int>(m_document.frames.size()) - 1;
    m_dirty = true;
    return true;
}

bool AnimationDocumentModel::cutSpritesheet(
    const SpriteSheetCutterConfig& config, float frameDuration,
    std::string* error) {
    if (!std::isfinite(frameDuration) || frameDuration <= 0.f) {
        return setError(error, "Frame duration must be positive and finite.");
    }
    const auto sheetPath = resolveSpriteSheet();
    if (sheetPath.empty() || !std::filesystem::exists(sheetPath)) {
        return setError(error, "Open an animation with a readable spritesheet first.");
    }
    SpriteSheetCutter cutter;
    if (!cutter.loadFromFile(sheetPath.u8string())) {
        return setError(error, "Unable to load the spritesheet for cutting.");
    }
    cutter.setConfig(config);
    cutter.cut();
    if (cutter.getFrames().empty()) {
        return setError(error, "The cutter found no frames; check its dimensions and mode.");
    }
    pushUndo();
    m_document.cutterConfig = config;
    m_document.setFramesFromCutter(cutter.getFrames(), frameDuration);
    m_selectedFrame = 0;
    m_dirty = true;
    return true;
}

bool AnimationDocumentModel::removeFrame(std::size_t index) {
    if (index >= m_document.frames.size()) {
        return false;
    }
    pushUndo();
    m_document.frames.erase(
        m_document.frames.begin() + static_cast<std::ptrdiff_t>(index));
    if (m_document.frames.empty()) {
        m_selectedFrame = -1;
    } else if (m_selectedFrame > static_cast<int>(index)) {
        --m_selectedFrame;
    } else if (m_selectedFrame == static_cast<int>(index)) {
        m_selectedFrame = std::min(static_cast<int>(index),
            static_cast<int>(m_document.frames.size()) - 1);
    }
    m_dirty = true;
    return true;
}

bool AnimationDocumentModel::setFrameName(std::size_t index,
                                          const std::string& name) {
    if (index >= m_document.frames.size()) {
        return false;
    }
    auto& frameName = m_document.frames[index].name;
    if (frameName != name) {
        pushUndo();
        frameName = name;
        m_dirty = true;
    }
    return true;
}

bool AnimationDocumentModel::setFrameRect(std::size_t index,
                                          const sf::IntRect& rect) {
    if (index >= m_document.frames.size() ||
        rect.position.x < 0 || rect.position.y < 0 ||
        rect.size.x <= 0 || rect.size.y <= 0) {
        return false;
    }
    const auto sheetPath = resolveSpriteSheet();
    std::error_code fileError;
    if (!sheetPath.empty() && std::filesystem::exists(sheetPath, fileError) &&
        !fileError) {
        sf::Image sheet;
        if (sheet.loadFromFile(sheetPath)) {
            const auto size = sheet.getSize();
            const auto right = static_cast<unsigned long long>(rect.position.x) +
                               static_cast<unsigned long long>(rect.size.x);
            const auto bottom = static_cast<unsigned long long>(rect.position.y) +
                                static_cast<unsigned long long>(rect.size.y);
            if (right > size.x || bottom > size.y) {
                return false;
            }
        }
    }
    auto& frameRect = m_document.frames[index].rect;
    if (frameRect.position != rect.position || frameRect.size != rect.size) {
        pushUndo();
        frameRect = rect;
        m_dirty = true;
    }
    return true;
}

bool AnimationDocumentModel::setFrameDuration(std::size_t index, float seconds) {
    if (index >= m_document.frames.size() ||
        !std::isfinite(seconds) || seconds <= 0.f) {
        return false;
    }
    auto& duration = m_document.frames[index].duration;
    if (duration == seconds) {
        return true;
    }
    pushUndo();
    duration = seconds;
    m_dirty = true;
    return true;
}

bool AnimationDocumentModel::setFramePivot(std::size_t index,
                                           const sf::Vector2f& pivot) {
    if (index >= m_document.frames.size() ||
        !std::isfinite(pivot.x) || !std::isfinite(pivot.y)) {
        return false;
    }
    auto& framePivot = m_document.frames[index].pivot;
    if (framePivot != pivot) {
        pushUndo();
        framePivot = pivot;
        m_dirty = true;
    }
    return true;
}

bool AnimationDocumentModel::setClipName(const std::string& name) {
    if (name.empty()) {
        return false;
    }
    if (m_document.clipName != name) {
        pushUndo();
        m_document.clipName = name;
        m_dirty = true;
    }
    return true;
}

bool AnimationDocumentModel::undo() {
    if (m_undo.empty()) return false;
    m_redo.push_back({m_document, m_selectedFrame});
    auto snapshot = std::move(m_undo.back());
    m_undo.pop_back();
    m_document = std::move(snapshot.document);
    m_selectedFrame = snapshot.selectedFrame;
    m_dirty = true;
    return true;
}

bool AnimationDocumentModel::redo() {
    if (m_redo.empty()) return false;
    m_undo.push_back({m_document, m_selectedFrame});
    auto snapshot = std::move(m_redo.back());
    m_redo.pop_back();
    m_document = std::move(snapshot.document);
    m_selectedFrame = snapshot.selectedFrame;
    m_dirty = true;
    return true;
}

void AnimationDocumentModel::pushUndo() {
    m_undo.push_back({m_document, m_selectedFrame});
    m_redo.clear();
}

void AnimationDocumentModel::setSelectedFrame(int index) noexcept {
    if (index < 0 || index >= static_cast<int>(m_document.frames.size())) {
        m_selectedFrame = -1;
        return;
    }
    m_selectedFrame = index;
}

std::filesystem::path AnimationDocumentModel::resolveSpriteSheet() const {
    if (m_document.spriteSheet.empty()) {
        return {};
    }
    const std::filesystem::path sheet(m_document.spriteSheet);
    if (sheet.is_absolute()) {
        return sheet;
    }
    if (!m_path.empty()) {
        const auto adjacent = m_path.parent_path() / sheet;
        if (std::filesystem::exists(adjacent)) {
            return adjacent;
        }
    }

    const auto presetAdjacent =
        std::filesystem::path(QCoreApplication::applicationDirPath().toStdWString()) /
        "assets" / "presets" / sheet;
    if (std::filesystem::exists(presetAdjacent)) {
        return presetAdjacent;
    }
    const auto sourcePresetAdjacent =
        std::filesystem::path(WINTOOLS_ASSET_DIR) / "presets" / sheet;
    if (std::filesystem::exists(sourcePresetAdjacent)) {
        return sourcePresetAdjacent;
    }
    return m_path.empty() ? sheet : m_path.parent_path() / sheet;
}

} // namespace win::tools::qt
