#pragma once

#include <SFML/Graphics/Color.hpp>
#include <SFML/System/Vector2.hpp>
#include <string>

namespace kronos {

// Dimensions virtuelles (16:9)
constexpr float kVirtualWidth  = 1920.f;
constexpr float kVirtualHeight = 1080.f;

// Limites de l'arene (en coordonnees monde)
constexpr float kStageWidth   = 2200.f;
constexpr float kStageLeft    = 140.f;
constexpr float kStageRight   = kStageWidth - 140.f;
// Rappel WinEngine : les pieds du FighterComponent sont a entity.y + 20.f
constexpr float kGroundEntityY = 820.f;
constexpr float kGroundFootY   = kGroundEntityY + 20.f;
constexpr float kSpawnP1X      = 760.f;
constexpr float kSpawnP2X      = kStageWidth - 760.f;

// Regles du match
constexpr int   kDefaultRounds    = 3;     // Premier a 2 manches gagnantes (Best of 3)
constexpr float kDefaultRoundTime = 99.f;  // Secondes
constexpr int   kSuperCost        = 100;   // Cout du Super Overdrive (max meter = 300)
constexpr int   kSpecialMeterGain = 18;

enum class GameMode {
    VersusCPU = 0,
    VersusLocal = 1
};

enum class AIDifficulty {
    Easy = 0,
    Normal = 1,
    Hard = 2
};

enum class StageId {
    ToriiDusk = 0,
    AetherCitadel = 1,
    NeonForge = 2,
    Count = 3
};

struct FighterPalette {
    sf::Color primary;
    sf::Color secondary;
    sf::Color armor;
    sf::Color glow;
    sf::Color scarf;
    sf::Color eye;
};

struct MatchConfig {
    GameMode     mode       = GameMode::VersusCPU;
    AIDifficulty difficulty = AIDifficulty::Normal;
    StageId      stage      = StageId::ToriiDusk;
    std::string  p1Id       = "vex";
    std::string  p2Id       = "kai";
    int          maxRounds  = kDefaultRounds;
    float        roundTime  = kDefaultRoundTime;
};

// Evenements internes transmis via win::EventBus
struct ProjectileSpawnRequest {
    int          ownerIndex = 0;  // 0 = P1, 1 = P2
    sf::Vector2f position;
    sf::Vector2f velocity;
    float        radius     = 22.f;
    int          damage     = 65;
    int          chipDamage = 12;
    int          stun       = 16;
    int          blockStun  = 11;
    float        pushback   = 26.f;
    int          meterGain  = 15;
    sf::Color    color      = sf::Color::Cyan;
    bool         isSuper    = false;
    float        life       = 2.6f;
    bool         guardCrush = false;
};

struct SuperFlashRequest {
    int          ownerIndex = 0;
    sf::Vector2f position;
    sf::Color    color      = sf::Color::Cyan;
    std::string  moveTitle;
};

struct RoundBannerEvent {
    std::string text;
    sf::Color   color = sf::Color::White;
    float       duration = 1.4f;
};

inline std::string stageName(StageId id) {
    switch (id) {
        case StageId::ToriiDusk:     return "TORII DUSK";
        case StageId::AetherCitadel: return "AETHER CITADEL";
        case StageId::NeonForge:     return "NEON FORGE";
        default:                     return "ARENA";
    }
}

inline std::string difficultyName(AIDifficulty d) {
    switch (d) {
        case AIDifficulty::Easy:   return "FACILE";
        case AIDifficulty::Normal: return "NORMAL";
        case AIDifficulty::Hard:   return "DIFFICILE";
        default:                   return "NORMAL";
    }
}

} // namespace kronos
