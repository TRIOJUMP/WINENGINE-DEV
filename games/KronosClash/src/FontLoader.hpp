#pragma once

#include <SFML/Graphics/Font.hpp>

namespace kronos {

// Charge une police locale (assets/font.ttf si presente, sinon police systeme Windows/Linux).
bool loadGameFont(sf::Font& font);

} // namespace kronos
