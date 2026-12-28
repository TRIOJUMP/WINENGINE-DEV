#pragma once

#include "GameConfig.hpp"

#include <SFML/Graphics/RenderWindow.hpp>
#include <win/Effects/ParticleSystem.hpp>
#include <win/Gameplay/Fighting/Fighting.hpp>
#include <functional>
#include <vector>

namespace kronos {

struct EnergyProjectile {
    int          ownerIndex = 0;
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
    bool         guardCrush = false;
    float        life       = 2.6f;
    float        age        = 0.f;
    bool         alive      = true;
    std::vector<sf::Vector2f> trail;
};

class ProjectileSystem {
public:
    using ImpactCallback = std::function<void(const sf::Vector2f& pos,
                                              int attackerIdx,
                                              bool blocked,
                                              bool guardCrush,
                                              bool isSuper,
                                              sf::Color color)>;

    void clear();
    void spawn(const ProjectileSpawnRequest& req);
    void update(float dt,
                win::Fighting::FighterComponent* p1,
                win::Fighting::FighterComponent* p2,
                const ImpactCallback& onImpact);
    void render(sf::RenderWindow& window) const;

    const std::vector<EnergyProjectile>& getAll() const { return m_items; }

private:
    std::vector<EnergyProjectile> m_items;
};

} // namespace kronos
