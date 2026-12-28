#pragma once

#include "FightHUD.hpp"
#include "FighterAI.hpp"
#include "GameConfig.hpp"
#include "Projectile.hpp"
#include "Roster.hpp"
#include "StageRenderer.hpp"

#include <SFML/Graphics/Font.hpp>
#include <win/Audio/AudioManager.hpp>
#include <win/Core/Scene.hpp>
#include <win/Effects/ParticleSystem.hpp>
#include <win/Entity/Entity.hpp>
#include <win/Gameplay/Fighting/Fighting.hpp>
#include <win/Graphics/Camera2D.hpp>
#include <win/Utils/EventBus.hpp>
#include <array>

namespace kronos {

class FightScene final : public win::Scene {
public:
    FightScene(win::SceneManager& sceneManager,
               win::InputManager& input,
               win::DebugOverlay& debug,
               win::RenderWindow& window,
               win::AudioManager& audio,
               const sf::Font& font,
               bool hasFont);

    void onEnter() override;
    void onExit() override;
    void update(float& dt) override;
    void handleEvents(const sf::Event& e) override;
    void render(sf::RenderWindow& window) override;

private:
    win::AudioManager&          m_audio;
    const sf::Font&             m_font;
    bool                        m_hasFont = false;

    MatchConfig                 m_config;
    FighterArchetype            m_archetypes[2];
    win::Entity                 m_entities[2];
    win::Fighting::FighterComponent* m_fighters[2] = {nullptr, nullptr};

    win::Fighting::FightingGameManager m_manager;
    win::Fighting::InputMotionDetector m_motions[2];
    win::EventBus               m_eventBus;
    win::Camera2D               m_camera;
    win::Effects::ParticleSystem m_particles;

    StageRenderer               m_stageRenderer;
    ProjectileSystem            m_projectiles;
    FightHUD                    m_hud;
    FighterAI                   m_ai;

    bool  m_paused          = false;
    bool  m_matchOver       = false;
    bool  m_showDebugBoxes  = false;
    bool  m_isBlocking[2]   = {false, false};
    float m_time            = 0.f;
    float m_hitstopTimer    = 0.f;
    float m_superFlashTimer = 0.f;
    float m_koSlowmoTimer   = 0.f;
    std::string m_winnerName;

    void setupBindings();
    void setupParticles();
    void setupEventBus();
    void resetMatch();

    FighterCommands gatherPlayerCommands(int idx, float dt);
    void applyCommands(int idx, const FighterCommands& cmd);
    void integrateEntity(int idx, float dt);
    void spawnBurst(const std::string& emitter, sf::Vector2f pos, int count);
    void playSFX(const std::string& name, float vol = 0.7f);
};

} // namespace kronos
