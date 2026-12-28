#pragma once

#include "GameConfig.hpp"

#include <SFML/Graphics/RenderWindow.hpp>

namespace kronos {

class StageRenderer {
public:
    void renderBackground(sf::RenderWindow& window,
                          StageId stage,
                          float time,
                          float cameraX,
                          float superDarkenAlpha = 0.f) const;

    void renderForeground(sf::RenderWindow& window,
                          StageId stage,
                          float time,
                          float cameraX) const;

private:
    void renderToriiDusk(sf::RenderWindow& window, float time, float camX) const;
    void renderAetherCitadel(sf::RenderWindow& window, float time, float camX) const;
    void renderNeonForge(sf::RenderWindow& window, float time, float camX) const;
    void renderFloor(sf::RenderWindow& window,
                     StageId stage,
                     float time,
                     const sf::Color& base,
                     const sf::Color& line,
                     const sf::Color& accent) const;
};

} // namespace kronos
