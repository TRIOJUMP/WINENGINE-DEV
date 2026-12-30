#pragma once

#include "WinToolsHistory.hpp"
#include <win/Audio/AudioManager.hpp>
#include <nlohmann/json.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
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

    // Paramètres d'édition & export audio (appliqués à l'export / création)
    float trimStart = 0.0f;
    float trimEnd = 0.0f;      // 0 = jusqu'à la fin du fichier
    float fadeIn = 0.0f;
    float fadeOut = 0.0f;
    float gain = 1.0f;
    bool normalize = false;
    bool reverse = false;
    bool bakePitch = true;
    bool bakeEffect = true;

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

struct DecodedAudioInfo {
    bool valid = false;
    std::string resolvedPath;
    unsigned sampleRate = 0;
    unsigned channels = 0;
    std::uint64_t frameCount = 0;
    float durationSec = 0.0f;
    std::vector<float> waveformMin; // Enveloppe min par tranche [-1..1]
    std::vector<float> waveformMax; // Enveloppe max par tranche [-1..1]
    std::string error;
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
    bool updateEntry(std::size_t index, const AudioBankEntry& entry,
                     std::string* error = nullptr);
    bool removeEntry(std::size_t index);
    void playPreview(const std::string& id);
    void stopPreview(const std::string& id);
    void stopAll();
    void update();

    // Édition, export et création de fichiers audio
    bool exportEditedAudio(const AudioBankEntry& entry,
                           const std::filesystem::path& outputPath,
                           std::string* error = nullptr) const;
    bool applyAndReplaceSelected(const std::filesystem::path& outputPath,
                                 std::string* error = nullptr);
    bool applyAndReplaceEntry(std::size_t index,
                              const std::filesystem::path& outputPath,
                              std::string* error = nullptr);
    bool generateSynthWav(const std::filesystem::path& outputPath,
                          int waveform,
                          float frequencyHz,
                          float endFrequencyHz,
                          float durationSec,
                          float amplitude,
                          float decay,
                          bool addToBank,
                          std::string* error = nullptr);

    // Historique (Undo / Redo)
    void undo();
    void redo();
    void jumpToUndo(std::size_t idx);
    void jumpToRedo(std::size_t idx);
    void clearHistory() { m_history.clear(); }
    WorkspaceHistoryView historyView() const { return m_history.makeView("Banque Audio"); }

    void renderUi();

    const AudioBankDocument& getDocument() const { return m_document; }
    const std::filesystem::path& getBankPath() const { return m_bankPath; }
    std::vector<std::string> getIds() const { return m_document.getIds(); }
    bool isDirty() const { return m_dirty; }
    const std::string& getStatus() const { return m_status; }

    // Exposé pour tests/inspection
    static float computeEffectiveDuration(const AudioBankEntry& entry, float sourceDurationSec) noexcept;
    static bool writeWavPcm16(const std::filesystem::path& path,
                              const std::vector<float>& interleavedSamples,
                              unsigned channels,
                              unsigned sampleRate,
                              std::string* error = nullptr);

private:
    struct Snapshot {
        AudioBankDocument document;
        int selectedIndex = -1;
    };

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

    // Cache de métadonnées & forme d'onde de la sélection courante (corrige le bug de durée)
    DecodedAudioInfo m_selectedInfo;
    std::string m_cachedWaveformKey;
    std::vector<float> m_vizBars = std::vector<float>(24, 0.f);
    float m_vizPhase = 0.f;

    // Générateur SFX intégré (créer des fichiers .wav directement dans WinTools)
    int m_synthWave = 0; // 0=Sinus, 1=Carré, 2=Triangle, 3=Dent de scie, 4=Bruit
    float m_synthFreq = 440.0f;
    float m_synthEndFreq = 220.0f;
    float m_synthDuration = 0.35f;
    float m_synthAmplitude = 0.65f;
    float m_synthDecay = 3.0f;
    bool m_synthAddToBank = true;

    // Historique Undo / Redo
    LabeledHistory<Snapshot> m_history;
    std::optional<Snapshot> m_editTransaction;
    bool m_editTransactionDirty = false;

    Snapshot captureSnapshot() const;
    void applySnapshot(const Snapshot& snap);
    void pushHistory(const char* label);
    void beginEditTransaction();
    void finishEditTransaction(const char* label);

    bool ensureLoadedInManager(const AudioBankEntry& entry, std::string* error = nullptr);
    void applyRuntimeParams(const AudioBankEntry& entry);
    void syncBuffersFromSelection();
    void refreshSelectedAudioInfo(bool force = false);
    std::string makeUniqueId(const std::string& base) const;
    void renderVisualizerPanel(const AudioBankEntry* entry, float height);
};

const char* soundCategoryName(win::SoundCategory category);
const char* audioEffectName(win::AudioEffectType effect);

} // namespace win::tools
