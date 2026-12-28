#pragma once

#include "GameConfig.hpp"

#include <win/Gameplay/Fighting/Fighting.hpp>
#include <win/Utils/EventBus.hpp>
#include <string>
#include <vector>

namespace kronos {

struct FighterArchetype {
    std::string    id;
    std::string    displayName;
    std::string    title;
    std::string    superName;
    int            statPower   = 3; // 1..5
    int            statSpeed   = 3; // 1..5
    int            statRange   = 3; // 1..5
    int            statDefense = 3; // 1..5
    FighterPalette palette;
    win::Fighting::CharacterData data;
};

class Roster {
public:
    static const std::vector<FighterArchetype>& getAll();
    static const FighterArchetype& getById(const std::string& id);
    static int indexOf(const std::string& id);

    // Connecte les callbacks de coups (projectiles, super freeze, invincibilite, armure)
    // d'un FighterComponent cree par FightingGameManager au EventBus.
    static void attachMoveHooks(win::Fighting::FighterComponent& fighter,
                                int ownerIndex,
                                const FighterArchetype& archetype,
                                win::EventBus& eventBus);
};

} // namespace kronos
