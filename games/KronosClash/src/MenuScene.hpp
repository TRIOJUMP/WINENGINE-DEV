#pragma once

#include "GameConfig.hpp"
#include "StageRenderer.hpp"

#include <SFML/Graphics/Font.hpp>
#include <win/Audio/AudioManager.hpp>
#include <win/Core/Scene.hpp>

namespace kronos {

class MenuScene final : public win::Scene {
public:
    MenuScene(win::SceneManager& sceneManager,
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
    win::AudioManager& m_audio;
    const sf::Font&    m_font;
    bool               m_hasFont = false;
    StageRenderer      m_stageRenderer;

    bool        m_inSelect = false;
    float       m_time     = 0.f;
    MatchConfig m_config;
    int         m_p1Idx    = 0;
    int         m_p2Idx    = 1;

    void startMatch();
    void playUI(const char* name);
    void drawTextCentered(sf::RenderWindow& window,
                          const std::string& text,
                          unsigned int size,
                          sf::Vector2f pos,
                          sf::Color fill,
                          sf::Color outline = sf::Color(8, 10, 18),
                          float outlineThickness = 3.f) const;
};

} // namespace kronos
