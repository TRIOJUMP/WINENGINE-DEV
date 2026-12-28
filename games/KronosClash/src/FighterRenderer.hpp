#pragma once

#include "Roster.hpp"

#include <SFML/Graphics/RenderWindow.hpp>
#include <win/Gameplay/Fighting/FighterComponent.hpp>

namespace kronos {

class FighterRenderer {
public:
    static void renderFighter(sf::RenderWindow& window,
                              win::Fighting::FighterComponent& fighter,
                              const FighterArchetype& archetype,
                              float time,
                              bool isBlocking,
                              bool showDebugBoxes);

    // Rendu d'apercu pour l'ecran de selection de personnage
    static void renderPortraitPreview(sf::RenderWindow& window,
                                      const FighterArchetype& archetype,
                                      sf::Vector2f feetPos,
                                      float scale,
                                      bool facingRight,
                                      float time);

private:
    static void drawLimb(sf::RenderWindow& window,
                         sf::Vector2f a, sf::Vector2f b,
                         float thickness,
                         sf::Color color,
                         sf::Color outline);
};

} // namespace kronos
