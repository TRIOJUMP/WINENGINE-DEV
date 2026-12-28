#pragma once

#include <SFML/Graphics.hpp>

namespace clash {

namespace Config {
    inline constexpr float kDesignWidth  = 1920.f;
    inline constexpr float kDesignHeight = 1080.f;
    inline constexpr float kFixedDt      = 1.f / 60.f;

    // Arena coordinates in virtual 1920x1080 space
    inline constexpr float kStageLeft    = 140.f;
    inline constexpr float kStageRight   = 1780.f;
    inline constexpr float kGroundY      = 840.f;
    inline constexpr float kP1SpawnX     = 640.f;
    inline constexpr float kP2SpawnX     = 1280.f;

    inline constexpr int   kMaxRounds    = 3;
    inline constexpr float kRoundTime    = 99.f;

    // Color identity for each fighter
    inline const sf::Color kKagePrimary   = sf::Color(214, 58, 72);
    inline const sf::Color kKageAccent    = sf::Color(246, 178, 78);
    inline const sf::Color kKageShade     = sf::Color(112, 24, 38);

    inline const sf::Color kRyokoPrimary  = sf::Color(56, 134, 214);
    inline const sf::Color kRyokoAccent   = sf::Color(124, 224, 232);
    inline const sf::Color kRyokoShade    = sf::Color(28, 60, 118);

    // Hitbox debug overlay palette (matches fighting-game / WinTools conventions)
    inline const sf::Color kDebugHitbox   = sf::Color(235, 64, 64, 105);
    inline const sf::Color kDebugHurtbox  = sf::Color(64, 210, 120, 75);
    inline const sf::Color kDebugPushbox  = sf::Color(245, 196, 66, 65);
} // namespace Config

struct ControlScheme {
    sf::Keyboard::Key left    = sf::Keyboard::Key::A;
    sf::Keyboard::Key right   = sf::Keyboard::Key::D;
    sf::Keyboard::Key up      = sf::Keyboard::Key::W;
    sf::Keyboard::Key down    = sf::Keyboard::Key::S;
    sf::Keyboard::Key light   = sf::Keyboard::Key::J;
    sf::Keyboard::Key heavy   = sf::Keyboard::Key::K;
    sf::Keyboard::Key special = sf::Keyboard::Key::L;
    sf::Keyboard::Key superK  = sf::Keyboard::Key::U;
};

} // namespace clash
