#pragma once

#include <win/Tools/WinToolsAssets.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace win::tools::qt {

class AnimationDocumentModel {
public:
    AnimationDocumentModel();

    void createEmpty();
    bool createIdlePreset(std::string* error = nullptr);
    bool open(const std::filesystem::path& path, std::string* error = nullptr);
    bool save(std::string* error = nullptr);
    bool saveAs(const std::filesystem::path& path, std::string* error = nullptr);

    bool addFrameFromSheet(const std::filesystem::path& sheetPath,
                           std::string* error = nullptr);
    bool cutSpritesheet(const SpriteSheetCutterConfig& config,
                        float frameDuration, std::string* error = nullptr);
    bool removeFrame(std::size_t index);
    bool setFrameName(std::size_t index, const std::string& name);
    bool setFrameRect(std::size_t index, const sf::IntRect& rect);
    bool setFrameDuration(std::size_t index, float seconds);
    bool setFramePivot(std::size_t index, const sf::Vector2f& pivot);
    bool setClipName(const std::string& name);
    bool undo();
    bool redo();

    const AnimationDocument& document() const noexcept { return m_document; }
    AnimationDocument& document() noexcept { return m_document; }
    const std::filesystem::path& path() const noexcept { return m_path; }
    int selectedFrame() const noexcept { return m_selectedFrame; }
    void setSelectedFrame(int index) noexcept;
    bool isDirty() const noexcept { return m_dirty; }
    std::filesystem::path resolveSpriteSheet() const;

private:
    struct Snapshot {
        AnimationDocument document;
        int selectedFrame = -1;
    };

    AnimationDocument m_document;
    std::filesystem::path m_path;
    int m_selectedFrame = -1;
    bool m_dirty = false;
    std::vector<Snapshot> m_undo;
    std::vector<Snapshot> m_redo;

    void pushUndo();
};

} // namespace win::tools::qt
