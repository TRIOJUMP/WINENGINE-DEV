#include "FighterAI.hpp"

#include <win/Entity/Entity.hpp>
#include <cmath>

namespace kronos {

FighterAI::FighterAI() : m_rng(0xC0FFEE42u) {}

void FighterAI::reset() {
    m_thinkTimer = 0.15f;
    m_plan = 0;
    m_blockTimer = 0.f;
}

FighterCommands FighterAI::decide(float dt,
                                  win::Fighting::FighterComponent& self,
                                  win::Fighting::FighterComponent& opponent,
                                  bool incomingProjectile) {
    FighterCommands cmd;
    if (!self.getEntity() || !opponent.getEntity() || self.isDead() || opponent.isDead()) {
        return cmd;
    }

    const float dx = opponent.getEntity()->getPosition().x - self.getEntity()->getPosition().x;
    const float dist = std::abs(dx);
    const bool oppIsRight = dx >= 0.f;

    auto moveToward = [&]() {
        if (oppIsRight) cmd.right = true; else cmd.left = true;
    };
    auto moveAway = [&]() {
        if (oppIsRight) cmd.left = true; else cmd.right = true;
    };

    float aggro = 0.50f;
    float blockChance = 0.36f;
    float reactionInterval = 0.24f;
    float antiAirChance = 0.25f;
    if (m_difficulty == AIDifficulty::Easy) {
        aggro = 0.28f; blockChance = 0.14f; reactionInterval = 0.42f; antiAirChance = 0.08f;
    } else if (m_difficulty == AIDifficulty::Hard) {
        aggro = 0.78f; blockChance = 0.62f; reactionInterval = 0.13f; antiAirChance = 0.58f;
    }

    std::uniform_real_distribution<float> dist01(0.f, 1.f);

    if (m_blockTimer > 0.f) {
        m_blockTimer -= dt;
        cmd.blockHold = true;
        if (m_plan == 3) cmd.down = true;
        return cmd;
    }

    // Reaction immediate aux projectiles
    if (incomingProjectile && dist < 680.f && dist01(m_rng) < blockChance * 1.15f) {
        if (dist01(m_rng) < 0.42f && !self.isAirborne()) {
            cmd.up = true;
            moveToward();
            return cmd;
        }
        cmd.blockHold = true;
        m_blockTimer = 0.28f;
        return cmd;
    }

    // Reaction quand l'adversaire attaque au corps-a-corps
    if (opponent.isAttacking() && dist < 175.f && dist01(m_rng) < blockChance * dt * 16.f) {
        cmd.blockHold = true;
        m_plan = (dist01(m_rng) < 0.35f) ? 3 : 2;
        m_blockTimer = 0.26f;
        return cmd;
    }

    // Anti-air reactif
    if (opponent.isAirborne() && dist < 165.f && !self.isAirborne() &&
        dist01(m_rng) < antiAirChance * dt * 12.f) {
        cmd.specialDP = true;
        return cmd;
    }

    // Cancel combo quand un coup leger ou lourd touche
    if (self.isAttacking() && dist < 160.f && self.getComboCount() >= 1) {
        if (self.canCancelTo("super") && self.getMeter() >= kSuperCost && dist01(m_rng) < aggro * 0.45f) {
            cmd.superMove = true;
            return cmd;
        }
        if (self.canCancelTo("heavy") && dist01(m_rng) < aggro * 0.85f) {
            cmd.heavy = true;
            return cmd;
        }
        if (self.canCancelTo("special_wave") && dist01(m_rng) < aggro * 0.65f) {
            cmd.specialWave = true;
            return cmd;
        }
    }

    m_thinkTimer -= dt;
    if (m_thinkTimer <= 0.f) {
        m_thinkTimer = reactionInterval * (0.75f + dist01(m_rng) * 0.65f);
        const float r = dist01(m_rng);
        if (dist > 340.f) {
            if (r < 0.45f * aggro)      m_plan = 4; // dash/rush
            else if (r < 0.72f)         m_plan = 0; // approach
            else                        m_plan = 2; // space / fire
        } else if (dist > 150.f) {
            if (r < aggro)              m_plan = 0;
            else if (r < aggro + 0.22f) m_plan = 1;
            else                        m_plan = 2;
        } else {
            if (r < aggro)              m_plan = 4;
            else                        m_plan = 3;
        }

        // Actions ponctuelles
        if (self.getMeter() >= kSuperCost && dist < 420.f && r < aggro * 0.28f) {
            cmd.superMove = true;
        } else if (dist > 260.f && dist < 950.f && r < 0.24f + aggro * 0.22f) {
            cmd.specialWave = true;
        } else if (dist > 120.f && dist < 240.f && r < 0.22f * aggro) {
            cmd.dashForward = true;
        } else if (dist < 150.f) {
            if (r < 0.34f * aggro) {
                cmd.light = true;
            } else if (r < 0.56f * aggro) {
                cmd.heavy = true;
            } else if (r < 0.70f * aggro) {
                cmd.down = true;
                cmd.heavy = true; // Sweep!
            } else if (r < 0.80f * aggro) {
                cmd.up = true;
                moveToward();
            }
        }
    }

    if (m_plan == 0) moveToward();
    else if (m_plan == 1) moveAway();
    else if (m_plan == 3) { cmd.down = true; cmd.blockHold = true; }
    else if (m_plan == 4) {
        moveToward();
        if (dist < 130.f && dist01(m_rng) < aggro * dt * 5.f) cmd.light = true;
    }

    return cmd;
}

} // namespace kronos
