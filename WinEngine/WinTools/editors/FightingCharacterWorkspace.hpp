#pragma once

#include "AudioConnector.hpp"
#include "ParticleConnector.hpp"
#include "WinToolsHistory.hpp"

#include <win/Animation/AnimFormat.hpp>
#include <win/Entity/Entity.hpp>
#include <win/Gameplay/Fighting/Fighting.hpp>

#include <SFML/Graphics.hpp>
#include <array>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <cmath>
#include <algorithm>
#include <string>
#include <vector>

namespace win::tools {

namespace detail {

// Redimensionne par un coin ; le coin opposé ne bouge pas. Taille minimale : 4 px.
inline sf::FloatRect resizeRectByCorner(const sf::FloatRect& start, int handle,
                                        sf::Vector2f delta,
                                        float snapStep = 1.f) noexcept {
    const auto snap = [snapStep](float v) noexcept {
        return snapStep > 0.001f ? std::round(v / snapStep) * snapStep : v;
    };
    float left = start.position.x;
    float top = start.position.y;
    float right = left + start.size.x;
    float bottom = top + start.size.y;
    if (handle == 0 || handle == 3) left = std::min(right - 4.f, snap(left + delta.x));
    else right = std::max(left + 4.f, snap(right + delta.x));
    if (handle == 0 || handle == 1) top = std::min(bottom - 4.f, snap(top + delta.y));
    else bottom = std::max(top + 4.f, snap(bottom + delta.y));
    return {{left, top}, {right - left, bottom - top}};
}

} // namespace detail

using CharacterFilePickCallback = std::function<std::optional<std::filesystem::path>(
    bool save, const char* kind, const std::filesystem::path& initialPath, std::string* error)>;

class FightingCharacterWorkspace {
public:
    FightingCharacterWorkspace();

    void bindConnectors(AudioConnectorWorkspace* audio,
                        ParticleConnectorWorkspace* particles,
                        win::AudioManager* audioManager);
    void setFilePicker(CharacterFilePickCallback picker) { m_filePicker = std::move(picker); }
    void setTopInset(float inset) noexcept { m_topInset = inset; }

    void newCharacter();
    void loadStarterTemplate();
    bool loadFile(const std::filesystem::path& path, std::string* error = nullptr);
    bool saveFile(std::string* error = nullptr);
    bool saveFileAs(const std::filesystem::path& path, std::string* error = nullptr);

    void handleEvent(const sf::Event& event, const sf::RenderWindow& window);
    void update(float dt);
    void renderPreview(sf::RenderWindow& window);
    void renderUi();

    const win::Fighting::CharacterData& getCharacter() const { return m_character; }
    const std::filesystem::path& getPath() const { return m_path; }
    bool isDirty() const { return m_dirty; }
    bool isLiveTestActive() const { return m_liveMode; }
    const std::string& getStatus() const { return m_status; }

    void enterLiveTest();
    void exitLiveTest();
    void syncLiveCharacter(bool resetPositions = false);

    // Historique (Undo / Redo)
    void undo();
    void redo();
    void jumpToUndo(std::size_t idx);
    void jumpToRedo(std::size_t idx);
    void clearHistory() { m_history.clear(); }
    WorkspaceHistoryView historyView() const { return m_history.makeView("FightingCharacter"); }

private:
    enum class BoxListKind {
        Hitbox,
        Hurtbox,
        Pushbox
    };

    enum class DummyMode {
        Idle,
        Crouch,
        Guard,
        Jump,
        RepeatSelectedMove
    };

    win::Fighting::CharacterData m_character;
    std::filesystem::path m_path;
    AudioConnectorWorkspace* m_audio = nullptr;
    ParticleConnectorWorkspace* m_particles = nullptr;
    win::AudioManager* m_audioManager = nullptr;
    CharacterFilePickCallback m_filePicker;

    // Editor state
    std::vector<std::string> m_moveOrder;
    std::string m_selectedMoveId;
    int m_currentFrame = 0;
    bool m_playing = false;
    float m_frameTimer = 0.f;
    bool m_showGrid = true;
    bool m_showOrigin = true;
    bool m_showSilhouette = true;
    bool m_snapEnabled = true;
    float m_gridStep = 4.f;
    float m_zoom = 2.0f;
    sf::Vector2f m_pan{0.f, 0.f};
    void resetEditorView() noexcept { m_zoom = 2.0f; m_pan = {0.f, 0.f}; }

    // Box selection & interactive drag
    BoxListKind m_selectedBoxList = BoxListKind::Hitbox;
    int m_selectedBoxIndex = -1;
    int m_dragMode = 0; // 0=none, 1=pan, 2=move box, 3=resize par un coin
    bool m_spaceHeld = false;   // Espace : glisser = déplacer la vue, simple appui = lecture/pause
    bool m_spaceUsed = false;
    bool m_onionSkin = false;
    sf::Vector2f m_dragStartWorld{};
    sf::Vector2f m_dragStartOffset{};
    sf::Vector2f m_dragStartSize{};
    int m_resizeHandle = -1;   // 0 haut-gauche, 1 haut-droit, 2 bas-droit, 3 bas-gauche
    sf::Vector2i m_lastPanMouse{};

    // Optional animation preview clip for visual reference
    win::AnimClip m_previewClip;
    sf::Texture m_previewTexture;
    std::string m_loadedPreviewPath;
    bool m_hasPreviewClip = false;
    bool m_hasPreviewTexture = false;

    // Buffers
    std::array<char, 64> m_idBuf{};
    std::array<char, 128> m_nameBuf{};
    std::array<char, 128> m_displayNameBuf{};
    std::array<char, 128> m_authorBuf{};
    std::array<char, 512> m_sheetBuf{};
    std::array<char, 64> m_newMoveId{"new_move"};
    std::array<char, 64> m_moveFilter{};
    std::array<char, 128> m_moveNameBuf{};
    std::array<char, 128> m_moveAnimBuf{};
    std::array<char, 128> m_moveCancelBuf{};
    std::array<char, 128> m_moveSuperCancelBuf{};
    std::array<char, 128> m_moveNextBuf{};
    std::array<char, 64> m_stateKeyBuf{"idle"};
    std::array<char, 128> m_stateAnimBuf{};
    std::array<char, 64> m_charSoundKey{"hurt"};
    std::array<char, 64> m_charEffectKey{"spark"};
    int m_newBoxTypeIdx = 1; // 1 = Hitbox
    std::array<char, 64> m_boxCustomKey{};
    std::array<char, 128> m_boxCustomVal{};
    std::array<char, 64> m_moveCustomKey{};
    std::array<char, 128> m_moveCustomVal{};
    std::array<char, 64> m_moveFloatKey{};
    float m_moveFloatVal = 0.f;
    std::array<char, 64> m_moveIntKey{};
    int m_moveIntVal = 0;
    std::string m_lastMoveSynced;

    // Motion editor buffers
    int m_selectedMotion = -1;
    std::array<char, 32> m_motionDirsBuf{"236"};
    std::array<char, 32> m_motionBtnsBuf{"1"};
    std::array<char, 64> m_motionResultBuf{};

    // Live Test Mode state (real WinEngine Fighting simulation)
    bool m_liveMode = false;
    bool m_livePaused = false;
    bool m_liveShowBoxes = true;
    bool m_liveSyncDirty = false;
    float m_liveGroundOffset = 20.f; // Pushbox Fighting.cpp descend à y + 20
    int m_dummyMode = 0;
    float m_liveAccum = 0.f;
    float m_dummyTimer = 0.f;
    win::Fighting::FightingGameManager m_liveManager;
    win::Entity m_liveP1Entity;
    win::Entity m_liveP2Entity;
    win::Fighting::FighterComponent* m_liveP1 = nullptr;
    win::Fighting::FighterComponent* m_liveP2 = nullptr;
    std::string m_liveLastEvent;
    int m_liveLastDamage = 0;
    int m_liveLastHitstun = 0;
    int m_liveLastBlockstun = 0;
    bool m_liveKeyLeft = false;
    bool m_liveKeyRight = false;
    bool m_liveKeyUp = false;
    bool m_liveKeyDown = false;
    sf::FloatRect m_lastCanvasBounds{{300.f, 60.f}, {600.f, 500.f}};

    bool m_dirty = false;
    float m_topInset = -1.f;
    std::string m_status;

    struct Snapshot {
        win::Fighting::CharacterData character;
        std::string selectedMoveId;
        BoxListKind selectedBoxList = BoxListKind::Hitbox;
        int selectedBoxIndex = -1;
        int currentFrame = 0;
    };
    LabeledHistory<Snapshot> m_history;
    Snapshot m_dragStartSnapshot;
    bool m_dragChanged = false;

    Snapshot captureSnapshot() const;
    void applySnapshot(const Snapshot& snap);
    void pushHistory(const char* label);
    void deleteSelectedBox();

    void rebuildMoveOrder();
    void syncCharacterBuffers();
    void syncMoveBuffers();
    void syncMotionBuffers();
    void loadPreviewClipIfNeeded(const std::string& path);
    win::Fighting::MoveData* selectedMove();
    const win::Fighting::MoveData* selectedMove() const;
    std::vector<win::Fighting::FighterCollider>* activeBoxVector(win::Fighting::MoveData& move);
    win::Fighting::FighterCollider* selectedBox();

    sf::FloatRect previewBounds(const sf::RenderWindow& window) const;
    sf::Vector2f screenToWorld(sf::Vector2i pixel, const sf::FloatRect& canvas) const;
    sf::Vector2f previewViewSize(const sf::FloatRect& canvas) const;
    sf::Vector2f previewViewCenter() const;

    void stepLiveSimulation(float simDt);
    void renderEditorPreview(sf::RenderWindow& window, const sf::FloatRect& canvas);
    void renderLivePreview(sf::RenderWindow& window, const sf::FloatRect& canvas);
    void renderEditorPanels();
    void renderLivePanels();
    void renderBoxList(win::Fighting::MoveData& move);
    void renderFrameDataTab(win::Fighting::MoveData& move);
    void renderAudioVfxTab(win::Fighting::MoveData& move);
    void renderStatsAndAiTab();
    void renderMotionsTab();
    void triggerTestSound(const std::string& id);
    void triggerTestEffect(const std::string& id);
};

} // namespace win::tools
