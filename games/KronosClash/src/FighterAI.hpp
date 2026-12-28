#pragma once

#include "GameConfig.hpp"

#include <win/Gameplay/Fighting/FighterComponent.hpp>
#include <random>
#include <string>

namespace kronos {

struct FighterCommands {
    bool left         = false;
    bool right        = false;
    bool up           = false;
    bool down         = false;
    bool blockHold    = false;
    bool dashForward  = false;
    bool dashBack     = false;
    bool light        = false;
    bool heavy        = false;
    bool specialWave  = false;
    bool specialDP    = false;
    bool superMove    = false;
};

class FighterAI {
public:
    FighterAI();
    void reset();
    void setDifficulty(AIDifficulty diff) { m_difficulty = diff; }

    FighterCommands decide(float dt,
                           win::Fighting::FighterComponent& self,
                           win::Fighting::FighterComponent& opponent,
                           bool incomingProjectile);

private:
    AIDifficulty m_difficulty = AIDifficulty::Normal;
    std::mt19937 m_rng;
    float        m_thinkTimer = 0.f;
    int          m_plan       = 0; // 0=approach, 1=retreat, 2=hold, 3=crouchBlock, 4=rush
    float        m_blockTimer = 0.f;
};

} // namespace kronos
