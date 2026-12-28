#include "FightHUD.hpp"

#include <SFML/Graphics.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kronos {

void FightHUD::init(const sf::Font& font, bool hasFont) {
    m_font = &font;
    m_hasFont = hasFont;
    if (m_hasFont) {
        m_engineHud.setFont(font);
    }
    m_engineHud.setPosition({0.f, 0.f});
    m_engineHud.setSize({kVirtualWidth, kVirtualHeight});
}

void FightHUD::resetTrails() {
    m_p1Trail = 1.f;
    m_p2Trail = 1.f;
    m_comboTimer[0] = m_comboTimer[1] = 0.f;
    m_calloutTimer[0] = m_calloutTimer[1] = 0.f;
}

void FightHUD::showBanner(const std::string& text, sf::Color color, float duration) {
    m_bannerText = text;
    m_bannerColor = color;
    m_bannerDuration = std::max(0.1f, duration);
    m_bannerTimer = m_bannerDuration;
}

void FightHUD::showCallout(const std::string& text, sf::Color color, int side) {
    if (side < 0 || side > 1) return;
    m_calloutText[side] = text;
    m_calloutColor[side] = color;
    m_calloutTimer[side] = 0.95f;
}

void FightHUD::showCombo(int count, int side) {
    if (side < 0 || side > 1 || count < 2) return;
    m_comboCount[side] = count;
    m_comboTimer[side] = 1.25f;
}

void FightHUD::update(float dt,
                      win::Fighting::FighterComponent& p1,
                      win::Fighting::FighterComponent& p2,
                      float roundTime,
                      int currentRound,
                      int maxRounds) {
    m_time += dt;
    const float p1Pct = std::clamp(p1.getHealthPercent(), 0.f, 1.f);
    const float p2Pct = std::clamp(p2.getHealthPercent(), 0.f, 1.f);

    m_p1Trail = (p1Pct > m_p1Trail) ? p1Pct : std::max(p1Pct, m_p1Trail - dt * 0.42f);
    m_p2Trail = (p2Pct > m_p2Trail) ? p2Pct : std::max(p2Pct, m_p2Trail - dt * 0.42f);

    if (m_bannerTimer > 0.f) m_bannerTimer = std::max(0.f, m_bannerTimer - dt);
    for (int i = 0; i < 2; ++i) {
        if (m_calloutTimer[i] > 0.f) m_calloutTimer[i] = std::max(0.f, m_calloutTimer[i] - dt);
        if (m_comboTimer[i] > 0.f) m_comboTimer[i] = std::max(0.f, m_comboTimer[i] - dt);
    }

    // Garde le FightingHUD natif de WinEngine synchronise
    m_engineHud.updateHealth(p1, p2);
    m_engineHud.updateMeter(p1, p2);
    m_engineHud.updateTimer(roundTime);
    m_engineHud.updateRound(currentRound, maxRounds);
    m_engineHud.update(dt);
}

void FightHUD::drawTextCentered(sf::RenderWindow& window,
                                const std::string& text,
                                unsigned int size,
                                sf::Vector2f pos,
                                sf::Color fill,
                                sf::Color outline,
                                float outlineThickness) const {
    if (!m_hasFont || !m_font) return;
    sf::Text t(*m_font, text, size);
    t.setFillColor(fill);
    t.setOutlineColor(outline);
    t.setOutlineThickness(outlineThickness);
    const sf::FloatRect b = t.getLocalBounds();
    t.setOrigin({b.position.x + b.size.x * 0.5f, b.position.y + b.size.y * 0.5f});
    t.setPosition(pos);
    window.draw(t);
}

void FightHUD::render(sf::RenderWindow& window,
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
                      bool isCpuMode) {
    const float barW = 720.f;
    const float barH = 38.f;
    const float barY = 58.f;
    const float p1X  = kVirtualWidth * 0.5f - 88.f - barW;
    const float p2X  = kVirtualWidth * 0.5f + 88.f;

    auto drawHealthBar = [&](float x, float pct, float trailPct, bool alignRight, sf::Color accent) {
        sf::RectangleShape frame({barW + 6.f, barH + 6.f});
        frame.setPosition({x - 3.f, barY - 3.f});
        frame.setFillColor(sf::Color(12, 16, 28, 225));
        frame.setOutlineThickness(2.5f);
        frame.setOutlineColor(sf::Color(215, 226, 245, 190));
        window.draw(frame);

        // Drain rouge/blanc retarde
        const float tw = barW * trailPct;
        sf::RectangleShape trail({tw, barH});
        trail.setPosition({alignRight ? (x + barW - tw) : x, barY});
        trail.setFillColor(sf::Color(245, 72, 92, 225));
        window.draw(trail);

        // Vie actuelle
        const float hw = barW * pct;
        sf::Color hpColor = (pct < 0.25f) ? sf::Color(255, 76, 66)
                          : (pct < 0.52f) ? sf::Color(255, 196, 56)
                                          : accent;
        sf::RectangleShape fill({hw, barH});
        fill.setPosition({alignRight ? (x + barW - hw) : x, barY});
        fill.setFillColor(hpColor);
        window.draw(fill);

        // Reflet superieur
        sf::RectangleShape gloss({hw, barH * 0.34f});
        gloss.setPosition(fill.getPosition());
        gloss.setFillColor(sf::Color(255, 255, 255, 58));
        window.draw(gloss);
    };

    const float p1Pct = std::clamp(p1.getHealthPercent(), 0.f, 1.f);
    const float p2Pct = std::clamp(p2.getHealthPercent(), 0.f, 1.f);
    drawHealthBar(p1X, p1Pct, m_p1Trail, true,  a1.palette.glow);
    drawHealthBar(p2X, p2Pct, m_p2Trail, false, a2.palette.glow);

    // Noms & tags J1 / J2 (ou CPU)
    if (m_hasFont) {
        sf::Text n1(*m_font, a1.displayName + "  [P1]", 26);
        n1.setFillColor(sf::Color::White);
        n1.setOutlineColor(sf::Color(8, 10, 18));
        n1.setOutlineThickness(2.5f);
        n1.setPosition({p1X, 22.f});
        window.draw(n1);

        const std::string p2Label = a2.displayName + (isCpuMode ? "  [CPU]" : "  [P2]");
        sf::Text n2(*m_font, p2Label, 26);
        n2.setFillColor(sf::Color::White);
        n2.setOutlineColor(sf::Color(8, 10, 18));
        n2.setOutlineThickness(2.5f);
        const auto nb = n2.getLocalBounds();
        n2.setPosition({p2X + barW - nb.size.x, 22.f});
        window.draw(n2);
    }

    // Orbes de manches gagnees
    const int winsNeeded = maxRounds / 2 + 1;
    for (int i = 0; i < winsNeeded; ++i) {
        const bool p1Won = i < p1.getWins();
        sf::CircleShape orb1(11.f);
        orb1.setOrigin({11.f, 11.f});
        orb1.setPosition({p1X + barW - 16.f - i * 32.f, 114.f});
        orb1.setFillColor(p1Won ? sf::Color(255, 206, 68) : sf::Color(26, 32, 48, 220));
        orb1.setOutlineThickness(2.f);
        orb1.setOutlineColor(p1Won ? sf::Color::White : sf::Color(150, 165, 190));
        window.draw(orb1);

        const bool p2Won = i < p2.getWins();
        sf::CircleShape orb2(11.f);
        orb2.setOrigin({11.f, 11.f});
        orb2.setPosition({p2X + 16.f + i * 32.f, 114.f});
        orb2.setFillColor(p2Won ? sf::Color(255, 206, 68) : sf::Color(26, 32, 48, 220));
        orb2.setOutlineThickness(2.f);
        orb2.setOutlineColor(p2Won ? sf::Color::White : sf::Color(150, 165, 190));
        window.draw(orb2);
    }

    // Compteur central
    sf::RectangleShape timerBox({136.f, 92.f});
    timerBox.setOrigin({68.f, 46.f});
    timerBox.setPosition({kVirtualWidth * 0.5f, 76.f});
    timerBox.setFillColor(sf::Color(14, 18, 32, 240));
    timerBox.setOutlineThickness(3.f);
    timerBox.setOutlineColor(roundTime <= 15.f ? sf::Color(255, 92, 92) : sf::Color(255, 206, 86));
    window.draw(timerBox);

    const int secs = std::max(0, static_cast<int>(std::ceil(roundTime)));
    drawTextCentered(window, std::to_string(secs), 52, {kVirtualWidth * 0.5f, 74.f},
                     roundTime <= 15.f ? sf::Color(255, 108, 92) : sf::Color::White);
    drawTextCentered(window, "R" + std::to_string(currentRound), 18, {kVirtualWidth * 0.5f, 136.f},
                     sf::Color(255, 214, 102));

    // Jauges de Super (en bas, 3 segments de 100)
    auto drawSuperBar = [&](float x, const win::Fighting::FighterComponent& f, bool alignRight, sf::Color col) {
        const float sw = 460.f;
        const float sh = 24.f;
        const float sy = kVirtualHeight - 86.f;
        const float pct = std::clamp(f.getMeterPercent(), 0.f, 1.f);
        const bool ready = f.getMeter() >= kSuperCost;

        sf::RectangleShape bg({sw + 6.f, sh + 6.f});
        bg.setPosition({x - 3.f, sy - 3.f});
        bg.setFillColor(sf::Color(12, 16, 28, 225));
        bg.setOutlineThickness(2.f);
        bg.setOutlineColor(ready ? sf::Color(255, 222, 92) : sf::Color(135, 150, 180));
        window.draw(bg);

        const float fw = sw * pct;
        sf::RectangleShape fill({fw, sh});
        fill.setPosition({alignRight ? (x + sw - fw) : x, sy});
        const float pulse = 0.8f + 0.2f * std::sin(m_time * 10.f);
        fill.setFillColor(ready ? sf::Color(
            static_cast<uint8_t>(std::min(255.f, col.r * 0.7f + 85.f * pulse)),
            static_cast<uint8_t>(std::min(255.f, col.g * 0.7f + 85.f * pulse)),
            static_cast<uint8_t>(std::min(255.f, col.b * 0.7f + 85.f * pulse))) : col);
        window.draw(fill);

        // Separateurs 3 barres
        for (int s = 1; s < 3; ++s) {
            sf::RectangleShape sep({3.f, sh});
            sep.setPosition({x + sw * (s / 3.f) - 1.5f, sy});
            sep.setFillColor(sf::Color(10, 14, 24, 220));
            window.draw(sep);
        }

        const int bars = f.getMeter() / kSuperCost;
        const std::string label = ready ? ("SUPER LV." + std::to_string(bars) + "  PRET") : "SUPER";
        drawTextCentered(window, label, 16,
                         {alignRight ? (x + sw - 82.f) : (x + 82.f), sy - 18.f},
                         ready ? sf::Color(255, 226, 98) : sf::Color(190, 200, 220));
    };

    drawSuperBar(80.f, p1, false, a1.palette.glow);
    drawSuperBar(kVirtualWidth - 80.f - 460.f, p2, true, a2.palette.glow);

    // Compteurs de combo
    for (int i = 0; i < 2; ++i) {
        if (m_comboTimer[i] > 0.f && m_comboCount[i] >= 2) {
            const float x = (i == 0) ? 240.f : (kVirtualWidth - 240.f);
            const float pop = 1.f + 0.16f * std::max(0.f, m_comboTimer[i] - 0.9f) * 3.f;
            drawTextCentered(window, std::to_string(m_comboCount[i]) + " HITS",
                             static_cast<unsigned int>(54.f * pop), {x, 300.f},
                             (i == 0) ? a1.palette.glow : a2.palette.glow, sf::Color::Black, 4.f);
            drawTextCentered(window, "COMBO", 22, {x, 344.f}, sf::Color::White);
        }
        if (m_calloutTimer[i] > 0.f) {
            const float x = (i == 0) ? 260.f : (kVirtualWidth - 260.f);
            sf::Color c = m_calloutColor[i];
            c.a = static_cast<uint8_t>(std::clamp(m_calloutTimer[i] / 0.35f, 0.f, 1.f) * 255.f);
            drawTextCentered(window, m_calloutText[i], 30, {x, 226.f}, c, sf::Color::Black, 3.f);
        }
    }

    // Legende discrete en bas
    std::string controls = "P1: Q/D + Z/S | J: Leger  K: Lourd  L: Special  U: Super  O: Garde";
    if (!isCpuMode) controls += "   |   P2: Fleches | 1/2/3/5/0";
    controls += "   |   ESC: Pause   F1: Hitboxes";
    if (showDebugBoxes) controls += " [ON]";
    drawTextCentered(window, controls, 16, {kVirtualWidth * 0.5f, kVirtualHeight - 26.f},
                     sf::Color(220, 228, 240, 175), sf::Color(8, 10, 18, 180), 2.f);

    // Banniere centrale animee (ROUND / FIGHT / KO / SUPER)
    if (m_bannerTimer > 0.f) {
        const float p = 1.f - (m_bannerTimer / m_bannerDuration);
        const float alpha = (p > 0.78f) ? (1.f - (p - 0.78f) / 0.22f) : 1.f;
        const float pop = (p < 0.14f) ? (1.35f - 0.35f * (p / 0.14f)) : 1.f;
        sf::Color c = m_bannerColor;
        c.a = static_cast<uint8_t>(std::clamp(alpha, 0.f, 1.f) * 255.f);
        drawTextCentered(window, m_bannerText,
                         static_cast<unsigned int>(88.f * pop),
                         {kVirtualWidth * 0.5f, kVirtualHeight * 0.42f},
                         c, sf::Color(8, 10, 18, c.a), 6.f);
    }

    // Overlay Pause
    if (paused && !matchOver) {
        sf::RectangleShape dim({kVirtualWidth, kVirtualHeight});
        dim.setFillColor(sf::Color(6, 10, 22, 165));
        window.draw(dim);
        drawTextCentered(window, "PAUSE", 76, {kVirtualWidth * 0.5f, 430.f}, sf::Color::White, sf::Color::Black, 5.f);
        drawTextCentered(window, "ESC / P : Reprendre   |   R : Recommencer   |   ENTREE : Menu",
                         26, {kVirtualWidth * 0.5f, 525.f}, sf::Color(210, 228, 248));
    }

    // Overlay Fin de Match
    if (matchOver) {
        sf::RectangleShape dim({kVirtualWidth, kVirtualHeight});
        dim.setFillColor(sf::Color(6, 8, 18, 150));
        window.draw(dim);
        drawTextCentered(window, winnerName + " VAINQUEUR !", 78,
                         {kVirtualWidth * 0.5f, 415.f}, sf::Color(255, 214, 72), sf::Color::Black, 6.f);
        drawTextCentered(window, "R / ESPACE : Revanche     |     ENTREE / ESC : Selection",
                         28, {kVirtualWidth * 0.5f, 515.f}, sf::Color::White);
    }
}

} // namespace kronos
