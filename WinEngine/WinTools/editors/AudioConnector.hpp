#pragma once

#include <win/Audio/AudioManager.hpp>
#include <nlohmann/json.hpp>

#include <array>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace win::tools {

struct AudioBankEntry {
    std::string id;
    std::string filePath;
    win::SoundCategory category = win::SoundCategory::SFX;
    float volume = 1.0f;
    float pitch = 1.0f;
    float pan = 0.0f;
    bool loop = false;
    bool hasLoopPoints = false;
    float loopStart = 0.0f;
    float loopEnd = 0.0f;
    win::AudioEffectType effect = win::AudioEffectType::None;
    float effectMix = 0.5f;

    nlohmann::json toJson() const;
    bool fromJson(const nlohmann::json& j, std::string* error = nullptr);
};

struct AudioBankDocument {
    static constexpr int CurrentVersion = 1;

    std::string name = "AudioBank";
    std::vector<AudioBankEntry> entries;

    bool validate(std::string* error = nullptr) const;
    nlohmann::json toJson() const;
    bool fromJson(const nlohmann::json& j, std::string* error = nullptr);
    bool load(const std::filesystem::path& path, std::string* error = nullptr);
    bool save(const std::filesystem::path& path, std::string* error = nullptr) const;

    const AudioBankEntry* find(const std::string& id) const;
    AudioBankEntry* find(const std::string& id);
    std::vector<std::string> getIds(int categoryFilter = -1) const;
    std::filesystem::path resolvePath(const AudioBankEntry& entry,
                                      const std::filesystem::path& bankPath) const;
};

using AudioFilePickCallback = std::function<std::optional<std::filesystem::path>(
    bool save, const char* kind, const std::filesystem::path& initialPath, std::string* error)>;

class AudioConnectorWorkspace {
public:
    AudioConnectorWorkspace() = default;

    void bindAudioManager(win::AudioManager* audio);
    void setFilePicker(AudioFilePickCallback picker) { m_filePicker = std::move(picker); }
    void setTopInset(float inset) noexcept { m_topInset = inset; }

    bool loadBank(const std::filesystem::path& path, std::string* error = nullptr);
    bool saveBank(std::string* error = nullptr);
    bool saveBankAs(const std::filesystem::path& path, std::string* error = nullptr);
    void newBank();

    bool addReference(const std::filesystem::path& audioFile,
                      win::SoundCategory category = win::SoundCategory::SFX,
                      std::string* error = nullptr);
    void playPreview(const std::string& id);
    void stopPreview(const std::string& id);
    void stopAll();
    void update();

    void renderUi();

    const AudioBankDocument& getDocument() const { return m_document; }
    const std::filesystem::path& getBankPath() const { return m_bankPath; }
    std::vector<std::string> getIds() const { return m_document.getIds(); }
    bool isDirty() const { return m_dirty; }
    const std::string& getStatus() const { return m_status; }

private:
    AudioBankDocument m_document;
    std::filesystem::path m_bankPath;
    win::AudioManager* m_audio = nullptr;
    AudioFilePickCallback m_filePicker;
    int m_selectedIndex = -1;
    int m_categoryFilter = 0; // 0 = All, 1..5 = Music/SFX/Voice/UI/Ambient
    int m_addCategory = 1;    // 0=Music, 1=SFX, 2=Voice, 3=UI, 4=Ambient
    std::array<char, 128> m_search{};
    std::array<char, 128> m_editId{};
    std::array<char, 128> m_bankName{};
    std::array<char, 512> m_editPath{};
    int m_lastSelected = -1;
    bool m_dirty = false;
    float m_topInset = -1.f;
    std::string m_status;

    bool ensureLoadedInManager(const AudioBankEntry& entry, std::string* error = nullptr);
    void applyRuntimeParams(const AudioBankEntry& entry);
    void syncBuffersFromSelection();
    std::string makeUniqueId(const std::string& base) const;
};

const char* soundCategoryName(win::SoundCategory category);
const char* audioEffectName(win::AudioEffectType effect);

} // namespace win::tools
