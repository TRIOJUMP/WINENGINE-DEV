#pragma once

#include "Roster.hpp"

#include <SFML/Graphics/Font.hpp>
#include <SFML/Graphics/RenderWindow.hpp>
#include <win/Gameplay/Fighting/FighterComponent.hpp>
#include <win/Gameplay/Fighting/FightingHUD.hpp>
#include <string>

namespace kronos {

class FightHUD {
public:
    void init(const sf::Font& font, bool hasFont);

    void resetTrails();
    void showBanner(const std::string& text, sf::Color color, float duration);
    void showCallout(const std::string& text, sf::Color color, int side); // side: 0=P1, 1=P2
    void showCombo(int count, int side);

    void update(float dt,
                win::Fighting::FighterComponent& p1,
                win::Fighting::FighterComponent& p2,
                float roundTime,
                int currentRound,
                int maxRounds);

    void render(sf::RenderWindow& window,
                win::Fighting::FighterComponent& p1,
                win::Fighting::FighterComponent& p2,
                const FighterArchetype& a1,
                const FighterArchetype& a2,
                float roundTime,
                int currentRound,
                int maxRounds,
                bool paused,
                bool matchOver,
                const std::string& winnerName,
                bool showDebugBoxes,
                bool isCpuMode);

private:
    const sf::Font* m_font = nullptr;
    bool            m_hasFont = false;
    win::Fighting::FightingHUD m_engineHud;

    float m_p1Trail = 1.f;
    float m_p2Trail = 1.f;

    std::string m_bannerText;
    sf::Color   m_bannerColor = sf::Color::White;
    float       m_bannerTimer = 0.f;
    float       m_bannerDuration = 1.f;

    std::string m_calloutText[2];
    sf::Color   m_calloutColor[2] = {sf::Color::Yellow, sf::Color::Yellow};
    float       m_calloutTimer[2] = {0.f, 0.f};

    int   m_comboCount[2] = {0, 0};
    float m_comboTimer[2] = {0.f, 0.f};
    float m_time = 0.f;

    void drawTextCentered(sf::RenderWindow& window,
                          const std::string& text,
                          unsigned int size,
                          sf::Vector2f pos,
                          sf::Color fill,
                          sf::Color outline = sf::Color(8, 10, 18),
                          float outlineThickness = 3.f) const;
};

} // namespace kronos
