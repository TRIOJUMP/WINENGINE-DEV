#include "FighterRenderer.hpp"

#include <SFML/Graphics.hpp>
#include <win/Entity/Entity.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kronos {

void FighterRenderer::drawLimb(sf::RenderWindow& window,
                               sf::Vector2f a, sf::Vector2f b,
                               float thickness,
                               sf::Color color,
                               sf::Color outline) {
    const sf::Vector2f d = b - a;
    const float len = std::sqrt(d.x * d.x + d.y * d.y);
    if (len < 0.001f) return;

    const float angleDeg = std::atan2(d.y, d.x) * 57.2957795f;
    sf::RectangleShape seg({len, thickness});
    seg.setOrigin({0.f, thickness * 0.5f});
    seg.setPosition(a);
    seg.setRotation(sf::degrees(angleDeg));
    seg.setFillColor(color);
    seg.setOutlineThickness(2.f);
    seg.setOutlineColor(outline);
    window.draw(seg);

    sf::CircleShape joint(thickness * 0.52f);
    joint.setOrigin({joint.getRadius(), joint.getRadius()});
    joint.setPosition(b);
    joint.setFillColor(color);
    window.draw(joint);
}

void FighterRenderer::renderPortraitPreview(sf::RenderWindow& window,
                                            const FighterArchetype& archetype,
                                            sf::Vector2f feetPos,
                                            float scale,
                                            bool facingRight,
                                            float time) {
    const float dir = facingRight ? 1.f : -1.f;
    const auto& pal = archetype.palette;
    const float breath = std::sin(time * 3.2f) * 3.f * scale;
    const sf::Color outline(12, 14, 24, 235);

    auto pt = [&](float x, float y) -> sf::Vector2f {
        return {feetPos.x + x * dir * scale, feetPos.y + y * scale};
    };

    // Halo sous les pieds
    sf::CircleShape aura(58.f * scale);
    aura.setScale({1.f, 0.28f});
    aura.setOrigin({58.f * scale, 58.f * scale});
    aura.setPosition(feetPos);
    aura.setFillColor(sf::Color(pal.glow.r, pal.glow.g, pal.glow.b, 85));
    window.draw(aura);

    // Echarpe dynamique
    sf::VertexArray scarf(sf::PrimitiveType::TriangleStrip, 8);
    for (int i = 0; i < 4; ++i) {
        const float t = static_cast<float>(i) / 3.f;
        const float sx = -8.f - t * 62.f;
        const float sy = -88.f + std::sin(time * 5.2f - t * 3.f) * (8.f + t * 14.f) + t * 16.f;
        const float w = 10.f * (1.f - t * 0.4f);
        sf::Color c = pal.scarf;
        c.a = static_cast<uint8_t>(240.f - t * 60.f);
        scarf[i * 2]     = {pt(sx, sy - w), c};
        scarf[i * 2 + 1] = {pt(sx, sy + w), c};
    }
    window.draw(scarf);

    // Jambes
    const sf::Vector2f hip = pt(0.f, -52.f + breath * 0.25f);
    drawLimb(window, hip, pt(-18.f, -26.f), 14.f * scale, pal.primary, outline);
    drawLimb(window, pt(-18.f, -26.f), pt(-22.f, 0.f), 12.f * scale, pal.armor, outline);
    drawLimb(window, hip, pt(16.f, -26.f), 14.f * scale, pal.primary, outline);
    drawLimb(window, pt(16.f, -26.f), pt(22.f, 0.f), 12.f * scale, pal.armor, outline);

    // Torse
    const sf::Vector2f shoulder = pt(4.f, -92.f + breath * 0.5f);
    drawLimb(window, hip, shoulder, 26.f * scale, pal.armor, outline);

    // Coeur energetique
    sf::CircleShape chestCore(7.f * scale);
    chestCore.setOrigin({7.f * scale, 7.f * scale});
    chestCore.setPosition(pt(6.f, -76.f + breath * 0.4f));
    chestCore.setFillColor(pal.glow);
    window.draw(chestCore);

    // Bras
    drawLimb(window, shoulder, pt(-16.f, -66.f + breath * 0.4f), 11.f * scale, pal.secondary, outline);
    drawLimb(window, shoulder, pt(28.f, -64.f + breath * 0.4f), 12.f * scale, pal.secondary, outline);

    // Tete + visiere
    sf::CircleShape head(17.f * scale);
    head.setOrigin({17.f * scale, 17.f * scale});
    head.setPosition(pt(6.f, -114.f + breath * 0.55f));
    head.setFillColor(pal.primary);
    head.setOutlineThickness(2.5f);
    head.setOutlineColor(pal.secondary);
    window.draw(head);

    sf::RectangleShape visor({16.f * scale, 6.f * scale});
    visor.setOrigin({8.f * scale, 3.f * scale});
    visor.setPosition(pt(14.f, -114.f + breath * 0.55f));
    visor.setFillColor(pal.eye);
    window.draw(visor);
}

void FighterRenderer::renderFighter(sf::RenderWindow& window,
                                    win::Fighting::FighterComponent& fighter,
                                    const FighterArchetype& archetype,
                                    float time,
                                    bool isBlocking,
                                    bool showDebugBoxes) {
    win::Entity* entity = fighter.getEntity();
    if (!entity) return;

    using win::Fighting::FighterState;
    const sf::Vector2f pos = entity->getPosition();
    const sf::Vector2f feetPos = {pos.x, pos.y + 20.f};
    const float dir = (fighter.getFacing() == "right") ? 1.f : -1.f;
    const FighterState state = fighter.getState();
    const auto& pal = archetype.palette;
    const sf::Color outline(10, 12, 22, 240);

    // Ombre au sol (proportionnelle a la hauteur de saut)
    const float heightAboveGround = std::max(0.f, kGroundFootY - feetPos.y);
    const float shadowScale = std::clamp(1.f - heightAboveGround / 480.f, 0.35f, 1.f);
    sf::CircleShape shadow(52.f * shadowScale);
    shadow.setScale({1.f, 0.24f});
    shadow.setOrigin({52.f * shadowScale, 52.f * shadowScale});
    shadow.setPosition({feetPos.x, kGroundFootY + 2.f});
    shadow.setFillColor(sf::Color(0, 0, 0, static_cast<uint8_t>(115.f * shadowScale)));
    window.draw(shadow);

    // Echelle de corpulence selon le personnage
    const float bulk = (archetype.id == "rok") ? 1.24f : (archetype.id == "kai" ? 0.94f : 1.0f);

    // Flash visuel en hitstun / invincibilite / super
    sf::Color armorCol = pal.armor;
    sf::Color bodyCol  = pal.primary;
    sf::Color secCol   = pal.secondary;
    if (state == FighterState::Hitstun) {
        const float flash = std::fmod(time * 26.f, 1.f);
        if (flash > 0.5f) {
            armorCol = sf::Color(255, 160, 160);
            secCol = sf::Color(255, 92, 92);
        }
    } else if (fighter.isInvincible()) {
        secCol = sf::Color(255, 255, 255);
    }

    // Aura de Super Freeze ou jauge haute
    if (fighter.isInSuperFreeze()) {
        sf::CircleShape burst(95.f);
        burst.setOrigin({95.f, 95.f});
        burst.setPosition({pos.x, pos.y - 36.f});
        burst.setFillColor(sf::Color(pal.glow.r, pal.glow.g, pal.glow.b, 90));
        burst.setOutlineThickness(5.f);
        burst.setOutlineColor(pal.glow);
        window.draw(burst);
    }

    // Positions d'articulations en espace local (dir = +1 vers la droite)
    float breath = std::sin(time * 4.5f) * 3.f;
    sf::Vector2f hip      = {0.f, -54.f};
    sf::Vector2f shoulder = {3.f, -94.f + breath};
    sf::Vector2f head     = {5.f, -118.f + breath};
    sf::Vector2f footL    = {-20.f, 0.f};
    sf::Vector2f footR    = {20.f, 0.f};
    sf::Vector2f kneeL    = {-14.f, -28.f};
    sf::Vector2f kneeR    = {16.f, -28.f};
    sf::Vector2f handBack = {-18.f, -72.f + breath};
    sf::Vector2f handFwd  = {28.f, -68.f + breath};

    const float walkPhase = time * 13.f;
    if (state == FighterState::Moving) {
        const float swing = std::sin(walkPhase) * 20.f;
        hip.y = -52.f + std::abs(std::cos(walkPhase)) * 4.f;
        shoulder = {12.f, -90.f};
        head = {16.f, -114.f};
        footL = {-swing, 0.f};
        footR = {swing, 0.f};
        kneeL = {-swing * 0.45f, -28.f};
        kneeR = {swing * 0.55f + 6.f, -28.f};
        handBack = {-20.f - swing * 0.4f, -68.f};
        handFwd  = {24.f + swing * 0.4f, -66.f};
    } else if (state == FighterState::Crouching) {
        hip = {-4.f, -34.f};
        shoulder = {8.f, -64.f};
        head = {12.f, -84.f};
        kneeL = {-24.f, -20.f};
        kneeR = {24.f, -20.f};
        footL = {-28.f, 0.f};
        footR = {26.f, 0.f};
        handBack = {-10.f, -44.f};
        handFwd  = {28.f, -42.f};
    } else if (state == FighterState::Jumping || state == FighterState::Airborne) {
        hip = {0.f, -60.f};
        shoulder = {6.f, -98.f};
        head = {10.f, -120.f};
        kneeL = {-20.f, -38.f};
        footL = {-26.f, -16.f};
        kneeR = {20.f, -36.f};
        footR = {10.f, -14.f};
        handBack = {-24.f, -82.f};
        handFwd  = {30.f, -88.f};
    } else if (state == FighterState::Attacking) {
        shoulder = {16.f, -92.f};
        head = {22.f, -114.f};
        footL = {-28.f, 0.f};
        footR = {30.f, 0.f};
        kneeL = {-18.f, -28.f};
        kneeR = {22.f, -28.f};
        handBack = {-24.f, -72.f};
        handFwd  = {66.f, -78.f};
    } else if (state == FighterState::Hitstun) {
        hip = {-6.f, -50.f};
        shoulder = {-18.f, -86.f};
        head = {-26.f, -110.f};
        handBack = {-36.f, -98.f};
        handFwd  = {12.f, -92.f};
    } else if (state == FighterState::Blockstun || isBlocking) {
        shoulder = {-4.f, -88.f};
        head = {-4.f, -110.f};
        handBack = {22.f, -84.f};
        handFwd  = {28.f, -64.f};
    } else if (state == FighterState::KnockedDown || state == FighterState::Defeat) {
        hip = {-14.f, -14.f};
        shoulder = {-54.f, -12.f};
        head = {-78.f, -16.f};
        kneeL = {22.f, -12.f};
        footL = {54.f, -6.f};
        kneeR = {18.f, -18.f};
        footR = {48.f, -10.f};
        handBack = {-38.f, -4.f};
        handFwd  = {-22.f, -24.f};
    } else if (state == FighterState::Victory) {
        shoulder = {0.f, -96.f};
        head = {2.f, -122.f};
        handBack = {-22.f, -128.f};
        handFwd  = {24.f, -138.f};
    }

    auto toWorld = [&](sf::Vector2f local) -> sf::Vector2f {
        return {feetPos.x + local.x * dir * bulk, feetPos.y + local.y * bulk};
    };

    // Echarpe dynamique derriere le combattant
    const sf::Vector2f vel = entity->getVelocity();
    sf::VertexArray scarf(sf::PrimitiveType::TriangleStrip, 10);
    for (int i = 0; i < 5; ++i) {
        const float t = static_cast<float>(i) / 4.f;
        const float dragX = -vel.x * 0.04f * dir * t;
        const float dragY = -vel.y * 0.025f * t;
        const float sx = shoulder.x - 6.f - t * 56.f + dragX;
        const float sy = shoulder.y + 4.f + t * 18.f + dragY + std::sin(time * 9.f - t * 4.f) * (5.f + t * 12.f);
        const float halfW = 9.f * (1.f - t * 0.45f) * bulk;
        sf::Color c = pal.scarf;
        c.a = static_cast<uint8_t>(235.f - t * 90.f);
        scarf[i * 2]     = {toWorld({sx, sy - halfW}), c};
        scarf[i * 2 + 1] = {toWorld({sx, sy + halfW}), c};
    }
    window.draw(scarf);

    // Bras arriere + jambes
    drawLimb(window, toWorld(shoulder), toWorld(handBack), 11.f * bulk, bodyCol, outline);
    drawLimb(window, toWorld(hip), toWorld(kneeL), 14.f * bulk, bodyCol, outline);
    drawLimb(window, toWorld(kneeL), toWorld(footL), 12.f * bulk, armorCol, outline);
    drawLimb(window, toWorld(hip), toWorld(kneeR), 14.f * bulk, bodyCol, outline);
    drawLimb(window, toWorld(kneeR), toWorld(footR), 12.f * bulk, armorCol, outline);

    // Torse blinde
    drawLimb(window, toWorld(hip), toWorld(shoulder), 26.f * bulk, armorCol, outline);

    // Liseres energetiques sur le torse
    sf::CircleShape chestGlow(7.f * bulk);
    chestGlow.setOrigin({chestGlow.getRadius(), chestGlow.getRadius()});
    chestGlow.setPosition(toWorld({(hip.x + shoulder.x) * 0.5f + 4.f, (hip.y + shoulder.y) * 0.5f}));
    chestGlow.setFillColor(pal.glow);
    window.draw(chestGlow);

    // Bras avant + arme / gantelet energetique
    drawLimb(window, toWorld(shoulder), toWorld(handFwd), 12.f * bulk, secCol, outline);

    // Tete + visiere lumineuse
    sf::CircleShape headShape(16.f * bulk);
    headShape.setOrigin({headShape.getRadius(), headShape.getRadius()});
    headShape.setPosition(toWorld(head));
    headShape.setFillColor(bodyCol);
    headShape.setOutlineThickness(2.5f);
    headShape.setOutlineColor(secCol);
    window.draw(headShape);

    sf::RectangleShape visor({14.f * bulk, 5.f * bulk});
    visor.setOrigin({7.f * bulk, 2.5f * bulk});
    visor.setPosition(toWorld({head.x + 8.f, head.y - 1.f}));
    visor.setFillColor(pal.eye);
    window.draw(visor);

    // Trainees / eclats de frappe synchronises aux vraies hitboxes actives de WinEngine
    const auto activeHitboxes = fighter.getActiveHitboxes();
    for (const auto& hb : activeHitboxes) {
        const sf::Vector2f center = hb.bounds.position + hb.bounds.size * 0.5f;
        sf::RectangleShape smear(hb.bounds.size);
        smear.setPosition(hb.bounds.position);
        sf::Color fill = pal.glow;
        fill.a = 125;
        smear.setFillColor(fill);
        smear.setOutlineThickness(3.f);
        smear.setOutlineColor(sf::Color(255, 255, 255, 220));
        window.draw(smear);

        sf::CircleShape flash(std::min(hb.bounds.size.x, hb.bounds.size.y) * 0.45f);
        flash.setOrigin({flash.getRadius(), flash.getRadius()});
        flash.setPosition(center);
        flash.setFillColor(sf::Color(255, 255, 255, 165));
        window.draw(flash);
    }

    // Bouclier hexagonal quand le combattant garde
    if (isBlocking || state == FighterState::Blockstun) {
        sf::CircleShape shield(44.f * bulk, 6);
        shield.setOrigin({shield.getRadius(), shield.getRadius()});
        shield.setPosition(toWorld({32.f, -66.f}));
        shield.setScale({0.48f, 1.15f});
        shield.setFillColor(sf::Color(86, 224, 255, 70));
        shield.setOutlineThickness(3.5f);
        shield.setOutlineColor(sf::Color(150, 244, 255, 230));
        window.draw(shield);
    }

    // Overlay debug F1 (Pushbox / Hurtboxes / Hitboxes)
    if (showDebugBoxes) {
        const sf::FloatRect push = fighter.getPushbox();
        sf::RectangleShape pb(push.size);
        pb.setPosition(push.position);
        pb.setFillColor(sf::Color(255, 220, 40, 45));
        pb.setOutlineThickness(2.f);
        pb.setOutlineColor(sf::Color::Yellow);
        window.draw(pb);

        for (const auto& hurt : fighter.getActiveHurtboxes()) {
            sf::RectangleShape hr(hurt.bounds.size);
            hr.setPosition(hurt.bounds.position);
            hr.setFillColor(sf::Color(40, 255, 100, 48));
            hr.setOutlineThickness(2.f);
            hr.setOutlineColor(sf::Color(40, 255, 100));
            window.draw(hr);
        }

        for (const auto& hit : activeHitboxes) {
            sf::RectangleShape ht(hit.bounds.size);
            ht.setPosition(hit.bounds.position);
            ht.setFillColor(sf::Color(255, 45, 75, 75));
            ht.setOutlineThickness(2.5f);
            ht.setOutlineColor(sf::Color(255, 45, 75));
            window.draw(ht);
        }
    }
}

} // namespace kronos
