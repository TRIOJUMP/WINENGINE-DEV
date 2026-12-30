#pragma once

#include "AnimationDocumentModel.hpp"
#include "EntityDocumentModel.hpp"
#include "FightingCharacterDocumentModel.hpp"
#include "AudioPreview.hpp"

#include <win/Audio/AudioManager.hpp>
#include <win/Effects/ParticleSystem.hpp>
#include "../editors/DataStudioWorkspace.hpp"
#include "../editors/TiledMapWorkspace.hpp"
#include "../editors/AudioConnector.hpp"

#include <QMainWindow>

#include <filesystem>

namespace Ui {
class WinToolsMainWindow;
class HomePage;
class AnimationPage;
class LevelPage;
class EntityPage;
class AudioPage;
class ParticlePage;
class DataStudioPage;
class FightingCharacterPage;
class GameDataPage;
}

class QGraphicsScene;
class QGraphicsView;
class QListWidgetItem;
class QTimer;

namespace win::tools::qt {

class GridGraphicsView;
class WaveformWidget;
class GridGraphicsView;

class WinToolsMainWindow final : public QMainWindow {
public:
    explicit WinToolsMainWindow(QWidget* parent = nullptr);
    ~WinToolsMainWindow() override;

    QString currentPageName() const;
    void navigateTo(const QString& pageName);
    const AnimationDocumentModel& animationModel() const noexcept { return m_animation; }
    const EntityDocumentModel& entityModel() const noexcept { return m_entity; }
    win::Effects::ParticleSystem& particleSystem() noexcept { return m_particleSystem; }
    const win::tools::DataStudioDocument& dataStudioDocument() const noexcept {
        return m_dataStudioDocument;
    }
    const FightingCharacterDocumentModel& fightingCharacterModel() const noexcept {
        return m_fighterCharacter;
    }

private:
    Ui::WinToolsMainWindow* ui = nullptr;
    Ui::HomePage* m_homeUi = nullptr;
    Ui::AnimationPage* m_animationUi = nullptr;
    Ui::LevelPage* m_levelUi = nullptr;
    Ui::EntityPage* m_entityUi = nullptr;
    Ui::AudioPage* m_audioUi = nullptr;
    Ui::ParticlePage* m_particleUi = nullptr;
    Ui::DataStudioPage* m_dataStudioUi = nullptr;
    Ui::FightingCharacterPage* m_fighterUi = nullptr;
    Ui::GameDataPage* m_gameDataUi = nullptr;
    QWidget* m_homePage = nullptr;
    QWidget* m_animationPage = nullptr;
    QWidget* m_levelPage = nullptr;
    QWidget* m_entityPage = nullptr;
    QWidget* m_audioPage = nullptr;
    QWidget* m_particlePage = nullptr;
    QWidget* m_dataStudioPage = nullptr;
    QWidget* m_fighterPage = nullptr;
    QWidget* m_gameDataPage = nullptr;
    GridGraphicsView* m_animationView = nullptr;
    GridGraphicsView* m_levelView = nullptr;
    GridGraphicsView* m_entityView = nullptr;
    QGraphicsScene* m_animationScene = nullptr;
    QGraphicsScene* m_levelScene = nullptr;
    QGraphicsScene* m_entityScene = nullptr;
    QGraphicsScene* m_particleScene = nullptr;
    QGraphicsScene* m_fighterScene = nullptr;
    WaveformWidget* m_waveform = nullptr;
    AnimationDocumentModel m_animation;
    EntityDocumentModel m_entity;
    win::tools::TiledMapWorkspace m_level;
    win::AudioManager m_audioManager;
    win::tools::AudioConnectorWorkspace m_audioBank;
    win::Effects::ParticleSystem m_particleSystem;
    win::tools::DataStudioDocument m_dataStudioDocument;
    std::filesystem::path m_dataStudioPath;
    bool m_dataStudioDirty = false;
    FightingCharacterDocumentModel m_fighterCharacter;
    AudioPreview m_audioPreview;
    bool m_audioReady = false;
    QTimer* m_animationTimer = nullptr;
    QTimer* m_particleTimer = nullptr;
    bool m_animationPlaying = false;
    bool m_showOnionSkin = false;

    void createPages();
    void createMenus();
    void connectUi();
    void showAnimation();
    void refreshAnimation();
    void refreshLevel();
    void refreshAudio();
    void chooseAnimation();
    void saveAnimation(bool saveAs);
    void addFrame();
    void removeSelectedFrame();
    void chooseMap();
    void saveMap();
    void addEntity();
    void removeSelectedEntity();
    void refreshEntityProperties();
    void chooseAudio();
    void showError(const QString& message);
    void setStatus(const QString& message);
    void syncEntityPositions();
    void chooseEntity();
    void saveEntity(bool saveAs);
    void refreshEntity();
    void refreshColliderProperties();
    void addCollider(EntityColliderShape shape);
    void applyColliderProperties();
    void applyColliderVertices();
    void applyEntityLinks();
    void applyEntityMap(EntityMapKind kind);
    void addEntityMapEntry(EntityMapKind kind);
    void removeEntityMapEntry(EntityMapKind kind);
    void cutAnimationSpritesheet();
    void selectAnimationFrame(int index);
    void toggleAnimationPlayback();
    void chooseAudioBank();
    void saveAudioBank(bool saveAs);
    void addAudioBankEntry();
    void refreshAudioBank();
    void refreshAudioBankEntry();
    void applyAudioBankEntry();
    void exportAudioBankEntry();
    void refreshParticles();
    void applyParticleProperties();
    std::string selectedParticleEmitter() const;
    void addParticlePreset();
    void addParticleEmitter();
    void openParticleConfig();
    void saveParticleConfig();
    void refreshDataStudio();
    void newDataStudioDocument();
    void openDataStudioDocument();
    void saveDataStudioDocument(bool saveAs);
    void applyDataStudioPackProperties();
    void applyDataStudioValues(int valueType);
    void addDataStudioValue(int valueType);
    void removeDataStudioValue(int valueType);
    std::string selectedFighterMove() const;
    void newFighterCharacter();
    void chooseFighterCharacter();
    void saveFighterCharacter(bool saveAs);
    void refreshFighterCharacter();
    void applyFighterIdentity();
    void applyFighterMove();
    void applyFighterAdvancedJson();
    void applyFighterColliders(win::Fighting::HitboxType type);
    void addFighterCollider(win::Fighting::HitboxType type);
    void removeFighterCollider(win::Fighting::HitboxType type);
    void refreshFighterPreview();
    void refreshGameDataPage(int kind);
    void applyGameDataJson(int kind);
    void addGameDataObject(int kind);
    void removeGameDataObject(int kind);
};

} // namespace win::tools::qt
