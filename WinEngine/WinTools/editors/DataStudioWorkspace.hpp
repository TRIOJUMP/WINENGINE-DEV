#pragma once

#include "AudioConnector.hpp"
#include "ParticleConnector.hpp"
#include "WinToolsHistory.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace win::tools {

using DataStudioFilePickCallback = std::function<std::optional<std::filesystem::path>(
    bool save, const char* kind, const std::filesystem::path& initialPath, std::string* error)>;

// ---- Modèles de données alignés sur les systèmes WinEngine ----

struct DSChoice {
    std::string text = "Continuer";
    std::string nextNodeId;
    int conditionType = 0;
    std::string conditionKey;
    std::string conditionVal;
    int actionType = 0;
    std::string actionKey;
    std::string actionVal;
};

struct DSDialogueNode {
    std::string id = "node_1";
    int nodeType = 1; // Dialogue::NodeType::Say
    std::string speaker = "Narrateur";
    int emotion = 0;  // Dialogue::Emotion::Neutral
    std::string text = "Bonjour !";
    std::string nextNodeId;
    std::string soundId;
    std::string voiceId;
    std::string animationId;
    std::vector<DSChoice> choices;
    std::map<std::string, std::string> customData;
};

struct DSLNCharDef {
    std::string id = "hero";
    std::string displayName = "Héros";
    std::string defaultExpression = "neutral";
    std::vector<std::string> expressions = {"neutral", "happy", "angry", "sad"};
    std::array<float, 4> color{0.35f, 0.72f, 0.96f, 1.0f};
};

struct DSLNCharCmd {
    std::string charId = "hero";
    int action = 0; // 0=Show, 1=Hide, 2=Move, 3=Expression, 4=Flip
    int pos = 2;    // LNCharPos::Center
    std::string expression = "neutral";
    bool flipX = false;
};

struct DSLNLine {
    std::string speakerId = "hero";
    std::string text = "Bienvenue dans la scène.";
    std::string bgId;
    std::string musicId;
    std::string sfxId;
    std::string vfxId;
    std::vector<DSLNCharCmd> commands;
    std::vector<DSChoice> choices;
};

struct DSLNScene {
    std::string id = "scene_1";
    std::string title = "Scène 1";
    std::vector<DSLNLine> lines;
};

struct DSQuestObjective {
    std::string id = "obj_1";
    int type = 0; // Quest::ObjectiveType::Collect
    std::string description = "Collecter 5 objets";
    std::string target;
    int required = 5;
    bool optional = false;
};

struct DSReward {
    int type = 0;
    std::string target;
    int amount = 100;
};

struct DSQuest {
    std::string id = "quest_1";
    std::string title = "Première quête";
    std::string description = "Accomplissez votre premier objectif.";
    int type = 0; // Quest::QuestType::Main
    int minLevel = 1;
    float timeLimitSec = 0.0f;
    bool repeatable = false;
    bool autoAccept = false;
    std::string startSoundId;
    std::string completeSoundId;
    std::vector<std::string> prerequisites;
    std::vector<DSQuestObjective> objectives;
    std::vector<DSReward> rewards;
    std::map<std::string, std::string> customData;
};

struct DSAchievement {
    std::string id = "ach_1";
    std::string name = "Premier pas";
    std::string description = "Terminez le tutoriel.";
    std::string flavorText;
    int type = 0;    // AchievementType::Incremental
    int rarity = 0;  // AchievementRarity::Common
    int trigger = 1; // AchievementTrigger::OnEvent
    int goal = 1;
    bool hidden = false;
    bool repeatable = false;
    std::string iconId;
    std::string unlockSoundId;
    std::string claimSoundId;
    std::array<float, 4> accentColor{1.0f, 0.80f, 0.25f, 1.0f};
    std::vector<DSReward> rewards;
    std::map<std::string, std::string> customData;
};

struct DSTransitionPreset {
    std::string id = "trans_1";
    bool isEffect = false;     // false = Transition, true = Effect (Dissolve/PostFX)
    int transitionType = 0;    // Effects::TransitionType
    int easingType = 3;        // Effects::EasingType::QuadInOut
    int shatterPattern = 0;    // Effects::ShatterPattern
    int dissolveStyle = 0;     // Effects::DissolveStyle
    int effectTarget = 0;      // Effects::EffectTarget
    float duration = 0.8f;
    float intensity = 1.0f;
    int cellCount = 12;
    std::array<float, 4> primaryColor{0.08f, 0.12f, 0.22f, 1.0f};
    std::array<float, 4> secondaryColor{0.25f, 0.85f, 1.0f, 1.0f};
    std::string soundId;
    std::string vfxId;
    std::string videoId;
    std::map<std::string, std::string> customData;
};

struct DSCustomPack {
    std::string id = "custom_1";
    std::string category = "Generic";
    std::map<std::string, std::string> strings;
    std::map<std::string, float> floats;
    std::map<std::string, int> ints;
};

struct DataStudioDocument {
    static constexpr int CurrentVersion = 1;

    std::string name = "Projet_WinEngine_Data";
    std::vector<DSDialogueNode> dialogues;
    std::vector<DSLNCharDef> lnCharacters;
    std::vector<DSLNScene> lnScenes;
    std::vector<DSQuest> quests;
    std::vector<DSAchievement> achievements;
    std::vector<DSTransitionPreset> transitions;
    std::vector<DSCustomPack> customPacks;

    nlohmann::json toJson() const;
    bool fromJson(const nlohmann::json& j, std::string* error = nullptr);
    bool load(const std::filesystem::path& path, std::string* error = nullptr);
    bool save(const std::filesystem::path& path, std::string* error = nullptr) const;
};

class DataStudioWorkspace {
public:
    DataStudioWorkspace();

    void bindConnectors(AudioConnectorWorkspace* audio, ParticleConnectorWorkspace* particles);
    void setFilePicker(DataStudioFilePickCallback picker) { m_filePicker = std::move(picker); }
    void setTopInset(float inset) noexcept { m_topInset = inset; }

    void newDocument();
    bool loadFile(const std::filesystem::path& path, std::string* error = nullptr);
    bool saveFile(std::string* error = nullptr);
    bool saveFileAs(const std::filesystem::path& path, std::string* error = nullptr);

    void update(float dt);
    void renderUi();

    // Historique (Undo / Redo)
    void undo();
    void redo();
    void jumpToUndo(std::size_t idx);
    void jumpToRedo(std::size_t idx);
    void clearHistory() { m_history.clear(); }
    WorkspaceHistoryView historyView() const { return m_history.makeView("Donnees & Custom"); }

    const DataStudioDocument& getDocument() const { return m_doc; }
    const std::filesystem::path& getPath() const { return m_path; }
    bool isDirty() const { return m_dirty; }
    const std::string& getStatus() const { return m_status; }

private:
    DataStudioDocument m_doc;
    std::filesystem::path m_path;
    AudioConnectorWorkspace* m_audio = nullptr;
    ParticleConnectorWorkspace* m_particles = nullptr;
    DataStudioFilePickCallback m_filePicker;
    float m_topInset = -1.f;
    bool m_dirty = false;
    std::string m_status;

    int m_activeTab = 0;
    int m_selDialogue = 0;
    int m_selLNChar = 0;
    int m_selLNScene = 0;
    int m_selLNLine = 0;
    int m_selQuest = 0;
    int m_selAch = 0;
    int m_selTransition = 0;
    int m_selCustom = 0;

    // Animation de prévisualisation Transitions & Effets
    bool m_fxPlaying = true;
    float m_fxProgress = 0.0f;

    // Tampons génériques clé/valeur
    std::array<char, 64> m_kvKey{};
    std::array<char, 128> m_kvVal{};
    float m_kvFloat = 1.0f;
    int m_kvInt = 1;
    std::array<char, 64> m_prereqBuf{};

    // Historique Undo / Redo
    struct Snapshot {
        DataStudioDocument doc;
        int selDialogue = 0;
        int selLNChar = 0;
        int selLNScene = 0;
        int selLNLine = 0;
        int selQuest = 0;
        int selAch = 0;
        int selTransition = 0;
        int selCustom = 0;
    };
    LabeledHistory<Snapshot> m_history;

    Snapshot captureSnapshot() const;
    void applySnapshot(const Snapshot& snap);
    void pushHistory(const char* label);

    void renderDialoguesTab();
    void renderLightNovelTab();
    void renderQuestsTab();
    void renderAchievementsTab();
    void renderTransitionsTab();
    void renderCustomTab();
    void renderCustomStringMap(const char* idPrefix, std::map<std::string, std::string>& map, bool& changed);
    void renderTransitionPreview(const DSTransitionPreset& p);
};

} // namespace win::tools
