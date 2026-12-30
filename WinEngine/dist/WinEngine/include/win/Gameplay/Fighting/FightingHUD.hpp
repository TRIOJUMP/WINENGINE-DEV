#pragma once
#include <win/Gameplay/Fighting/FighterComponent.hpp>

namespace win {
namespace Fighting {
// =========================================================
// FIGHTING HUD
// =========================================================

class FightingHUD {
private:
    sf::Font m_font;
    sf::RectangleShape m_p1HealthBar;
    sf::RectangleShape m_p1HealthFill;
    sf::RectangleShape m_p2HealthBar;
    sf::RectangleShape m_p2HealthFill;
    sf::RectangleShape m_p1MeterBar;
    sf::RectangleShape m_p1MeterFill;
    sf::RectangleShape m_p2MeterBar;
    sf::RectangleShape m_p2MeterFill;
    sf::Text m_p1Name;
    sf::Text m_p2Name;
    sf::Text m_timerText;
    sf::Text m_roundText;
    sf::Text m_comboText;
    sf::Text m_hitEffectText;
    int m_comboCount = 0;
    float m_comboTimer = 0.f;
    float m_hitEffectTimer = 0.f;
    float m_barWidth = 0.f; sf::Vector2f m_pos; sf::Vector2f m_size;
    std::string m_hitEffectLabel;

public:
    FightingHUD();

    void setFont(const sf::Font& font);
    void setPosition(const sf::Vector2f& pos);
    void setSize(const sf::Vector2f& size);

    void updateHealth(FighterComponent& p1, FighterComponent& p2);
    void updateMeter(FighterComponent& p1, FighterComponent& p2);
    void updateTimer(float time);
    void updateRound(int round, int maxRounds);
    void showCombo(int count);
    void showHitEffect(const std::string& effect, const sf::Color& color = sf::Color::Yellow);

    void update(float dt);
    void render(sf::RenderWindow& window);
};

} // namespace Fighting
} // namespace win
