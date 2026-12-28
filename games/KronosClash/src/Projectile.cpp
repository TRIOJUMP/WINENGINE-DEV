#include "Projectile.hpp"

#include <win/Entity/Entity.hpp>
#include <algorithm>
#include <cmath>

namespace kronos {

void ProjectileSystem::clear() {
    m_items.clear();
}

void ProjectileSystem::spawn(const ProjectileSpawnRequest& req) {
    EnergyProjectile p;
    p.ownerIndex = req.ownerIndex;
    p.position = req.position;
    p.velocity = req.velocity;
    p.radius = req.radius;
    p.damage = req.damage;
    p.chipDamage = req.chipDamage;
    p.stun = req.stun;
    p.blockStun = req.blockStun;
    p.pushback = req.pushback;
    p.meterGain = req.meterGain;
    p.color = req.color;
    p.isSuper = req.isSuper;
    p.guardCrush = req.guardCrush;
    p.life = req.life;
    m_items.push_back(std::move(p));
}

void ProjectileSystem::update(float dt,
                              win::Fighting::FighterComponent* p1,
                              win::Fighting::FighterComponent* p2,
                              const ImpactCallback& onImpact) {
    for (auto& proj : m_items) {
        if (!proj.alive) continue;
        proj.age += dt;
        proj.life -= dt;
        if (proj.life <= 0.f) {
            proj.alive = false;
            continue;
        }
        proj.trail.push_back(proj.position);
        if (proj.trail.size() > (proj.isSuper ? 16u : 10u)) {
            proj.trail.erase(proj.trail.begin());
        }
        proj.position += proj.velocity * dt;

        if (proj.position.x < -120.f || proj.position.x > kStageWidth + 120.f) {
            proj.alive = false;
        }
    }

    // Clash entre projectiles adverses
    for (size_t i = 0; i < m_items.size(); ++i) {
        if (!m_items[i].alive) continue;
        for (size_t j = i + 1; j < m_items.size(); ++j) {
            if (!m_items[j].alive) continue;
            if (m_items[i].ownerIndex == m_items[j].ownerIndex) continue;

            const sf::Vector2f d = m_items[i].position - m_items[j].position;
            const float rSum = m_items[i].radius + m_items[j].radius;
            if (d.x * d.x + d.y * d.y <= rSum * rSum) {
                const sf::Vector2f mid = (m_items[i].position + m_items[j].position) * 0.5f;
                if (m_items[i].isSuper && !m_items[j].isSuper) {
                    m_items[j].alive = false;
                } else if (m_items[j].isSuper && !m_items[i].isSuper) {
                    m_items[i].alive = false;
                } else {
                    m_items[i].alive = false;
                    m_items[j].alive = false;
                }
                if (onImpact) onImpact(mid, -1, true, false, false, sf::Color::White);
            }
        }
    }

    // Collisions avec les hurtboxes
    win::Fighting::FighterComponent* fighters[2] = {p1, p2};
    for (auto& proj : m_items) {
        if (!proj.alive) continue;
        const int targetIdx = (proj.ownerIndex == 0) ? 1 : 0;
        auto* target = fighters[targetIdx];
        auto* attacker = fighters[proj.ownerIndex];
        if (!target || target->isDead() || target->isInvincible()) continue;

        const sf::FloatRect projRect(
            {proj.position.x - proj.radius * 0.85f, proj.position.y - proj.radius * 0.85f},
            {proj.radius * 1.7f, proj.radius * 1.7f}
        );

        bool hit = false;
        const auto hurtboxes = target->getActiveHurtboxes();
        for (const auto& hb : hurtboxes) {
            if (projRect.findIntersection(hb.bounds).has_value()) {
                hit = true;
                break;
            }
        }
        if (!hit) continue;

        const float dir = (proj.velocity.x >= 0.f) ? 1.f : -1.f;
        const auto state = target->getState();
        const bool canBlock = (state == win::Fighting::FighterState::Idle ||
                               state == win::Fighting::FighterState::Moving ||
                               state == win::Fighting::FighterState::Crouching ||
                               state == win::Fighting::FighterState::Blockstun);
        bool blocked = false;
        // On considere un projectile bloque si la cible recule/est en garde
        if (canBlock && target->getEntity() && attacker && attacker->getEntity()) {
            // La garde est pilotee par target->block() dans FightScene
            // Ici on teste via un hit virtuel : si blockDamage vs takeDamage
            // On expose la garde via customStat("blocking") synchronise chaque frame
            blocked = (target->getCustomStat("blocking") != 0);
        }

        if (proj.guardCrush) blocked = false;

        if (blocked) {
            target->blockDamage(proj.chipDamage, proj.blockStun);
            if (attacker) attacker->addMeter(proj.meterGain / 2);
        } else {
            const win::Fighting::MoveProperty props =
                proj.guardCrush ? (win::Fighting::MoveProperty::Projectile | win::Fighting::MoveProperty::GuardCrush)
                                : win::Fighting::MoveProperty::Projectile;
            const sf::Vector2f knock = proj.isSuper ? sf::Vector2f{dir * 420.f, -380.f}
                                                    : sf::Vector2f{dir * 160.f, -120.f};
            target->takeDamage(proj.damage, proj.stun, knock, props);
            if (attacker) attacker->addMeter(proj.meterGain);
        }
        target->applyPushback({dir * proj.pushback, 0.f});
        proj.alive = false;

        if (onImpact) {
            onImpact(proj.position, proj.ownerIndex, blocked, proj.guardCrush, proj.isSuper, proj.color);
        }
    }

    m_items.erase(std::remove_if(m_items.begin(), m_items.end(),
                                 [](const EnergyProjectile& p) { return !p.alive; }),
                  m_items.end());
}

void ProjectileSystem::render(sf::RenderWindow& window) const {
    for (const auto& proj : m_items) {
        // Trainee lumineuse
        for (size_t i = 0; i < proj.trail.size(); ++i) {
            const float t = static_cast<float>(i + 1) / static_cast<float>(proj.trail.size() + 1);
            const float r = proj.radius * (0.35f + 0.6f * t);
            sf::CircleShape ghost(r);
            ghost.setOrigin({r, r});
            ghost.setPosition(proj.trail[i]);
            sf::Color c = proj.color;
            c.a = static_cast<uint8_t>(t * 115.f);
            ghost.setFillColor(c);
            window.draw(ghost);
        }

        // Halo externe
        const float pulse = 1.f + 0.14f * std::sin(proj.age * 28.f);
        sf::CircleShape outer(proj.radius * 1.45f * pulse);
        outer.setOrigin({outer.getRadius(), outer.getRadius()});
        outer.setPosition(proj.position);
        sf::Color halo = proj.color;
        halo.a = proj.isSuper ? 140 : 95;
        outer.setFillColor(halo);
        window.draw(outer);

        // Noyau energetique
        sf::CircleShape core(proj.radius);
        core.setOrigin({core.getRadius(), core.getRadius()});
        core.setPosition(proj.position);
        core.setFillColor(proj.color);
        core.setOutlineThickness(proj.isSuper ? 5.f : 3.f);
        core.setOutlineColor(sf::Color(255, 255, 255, 220));
        window.draw(core);

        // Centre blanc brillant
        sf::CircleShape inner(proj.radius * 0.48f);
        inner.setOrigin({inner.getRadius(), inner.getRadius()});
        inner.setPosition(proj.position);
        inner.setFillColor(sf::Color(255, 255, 255, 240));
        window.draw(inner);
    }
}

} // namespace kronos
