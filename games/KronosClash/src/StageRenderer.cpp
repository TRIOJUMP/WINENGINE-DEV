#include "StageRenderer.hpp"

#include <SFML/Graphics.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kronos {
namespace {

void drawGradientRect(sf::RenderWindow& window,
                      float x, float y, float w, float h,
                      sf::Color top, sf::Color bottom) {
    sf::VertexArray quad(sf::PrimitiveType::Triangles, 6);
    quad[0] = {{x, y}, top};
    quad[1] = {{x + w, y}, top};
    quad[2] = {{x + w, y + h}, bottom};
    quad[3] = {{x, y}, top};
    quad[4] = {{x + w, y + h}, bottom};
    quad[5] = {{x, y + h}, bottom};
    window.draw(quad);
}

void drawMountainBand(sf::RenderWindow& window,
                      float baseY, float shiftX,
                      float amplitude, float freq,
                      sf::Color color, float seed) {
    constexpr int kSegs = 28;
    const float startX = -400.f;
    const float totalW = kStageWidth + 800.f;
    const float step = totalW / static_cast<float>(kSegs);

    sf::VertexArray tris(sf::PrimitiveType::Triangles, kSegs * 6);
    auto heightAt = [&](float px) {
        const float x = (px + shiftX) * freq + seed;
        return std::sin(x) * amplitude + std::sin(x * 2.3f + 1.1f) * (amplitude * 0.42f)
             + std::cos(x * 0.55f - 0.7f) * (amplitude * 0.35f);
    };

    for (int i = 0; i < kSegs; ++i) {
        const float x0 = startX + i * step;
        const float x1 = x0 + step;
        const float y0 = baseY - std::abs(heightAt(x0));
        const float y1 = baseY - std::abs(heightAt(x1));
        const float bot = kGroundFootY + 120.f;
        const size_t idx = static_cast<size_t>(i * 6);
        tris[idx + 0] = {{x0, y0}, color};
        tris[idx + 1] = {{x1, y1}, color};
        tris[idx + 2] = {{x1, bot}, color};
        tris[idx + 3] = {{x0, y0}, color};
        tris[idx + 4] = {{x1, bot}, color};
        tris[idx + 5] = {{x0, bot}, color};
    }
    window.draw(tris);
}

void drawToriiGate(sf::RenderWindow& window, float cx, float groundY, float scale, sf::Color col, sf::Color glow) {
    auto rect = [&](float x, float y, float w, float h, sf::Color c) {
        sf::RectangleShape r({w * scale, h * scale});
        r.setPosition({cx + x * scale, groundY + y * scale});
        r.setFillColor(c);
        window.draw(r);
    };
    // Piliers
    rect(-120.f, -310.f, 28.f, 310.f, col);
    rect(92.f, -310.f, 28.f, 310.f, col);
    // Socles
    rect(-132.f, -40.f, 52.f, 40.f, sf::Color(24, 18, 26));
    rect(80.f, -40.f, 52.f, 40.f, sf::Color(24, 18, 26));
    // Traverse basse (nuki)
    rect(-162.f, -248.f, 324.f, 22.f, col);
    // Traverse haute (kasagi)
    rect(-196.f, -318.f, 392.f, 30.f, col);
    rect(-208.f, -328.f, 416.f, 12.f, sf::Color(26, 16, 24));
    // Embleme central
    rect(-22.f, -292.f, 44.f, 48.f, sf::Color(26, 16, 24));
    rect(-10.f, -280.f, 20.f, 24.f, glow);
}

} // namespace

void StageRenderer::renderFloor(sf::RenderWindow& window,
                                StageId stage,
                                float time,
                                const sf::Color& base,
                                const sf::Color& line,
                                const sf::Color& accent) const {
    const float floorY = kGroundFootY;
    const float floorH = 420.f;

    sf::Color deeper(
        static_cast<uint8_t>(base.r * 0.45f),
        static_cast<uint8_t>(base.g * 0.45f),
        static_cast<uint8_t>(base.b * 0.45f)
    );
    drawGradientRect(window, -400.f, floorY, kStageWidth + 800.f, floorH, base, deeper);

    // Ligne lumineuse de l'horizon / bordure de sol
    sf::RectangleShape edge({kStageWidth + 800.f, 4.f});
    edge.setPosition({-400.f, floorY - 2.f});
    edge.setFillColor(accent);
    window.draw(edge);

    // Halo de sol
    sf::Color glowTop = accent; glowTop.a = 55;
    sf::Color glowBot = accent; glowBot.a = 0;
    drawGradientRect(window, -400.f, floorY, kStageWidth + 800.f, 46.f, glowTop, glowBot);

    // Grille perspective
    sf::VertexArray grid(sf::PrimitiveType::Lines);
    const float centerX = kStageWidth * 0.5f;
    for (int i = -14; i <= 14; ++i) {
        const float topX = centerX + i * 110.f;
        const float botX = centerX + i * 195.f;
        grid.append({{topX, floorY}, line});
        grid.append({{botX, floorY + floorH}, sf::Color(line.r, line.g, line.b, 20)});
    }
    for (int r = 1; r <= 7; ++r) {
        const float t = static_cast<float>(r) / 7.f;
        const float y = floorY + t * t * 310.f;
        sf::Color c = line;
        c.a = static_cast<uint8_t>((1.f - t * 0.6f) * 120.f);
        grid.append({{-400.f, y}, c});
        grid.append({{kStageWidth + 400.f, y}, c});
    }
    window.draw(grid);

    // Marqueurs de limite d'arene (gauche/droite)
    const float pulse = 0.65f + 0.35f * std::sin(time * 3.8f);
    for (float bx : {kStageLeft, kStageRight}) {
        sf::Color c = accent;
        c.a = static_cast<uint8_t>(110.f * pulse);
        sf::RectangleShape pillar({6.f, 180.f});
        pillar.setPosition({bx - 3.f, floorY - 180.f});
        pillar.setFillColor(c);
        window.draw(pillar);
        sf::RectangleShape cap({34.f, 6.f});
        cap.setPosition({bx - 17.f, floorY - 4.f});
        cap.setFillColor(sf::Color(accent.r, accent.g, accent.b, 210));
        window.draw(cap);
    }

    (void)stage;
}

void StageRenderer::renderToriiDusk(sf::RenderWindow& window, float time, float camX) const {
    const float pFar = (camX - kStageWidth * 0.5f) * 0.55f;
    const float pMid = (camX - kStageWidth * 0.5f) * 0.25f;

    // Ciel crepusculaire chaleureux
    drawGradientRect(window, -400.f, -200.f, kStageWidth + 800.f, kGroundFootY + 200.f,
                     sf::Color(22, 16, 46), sf::Color(186, 72, 68));
    drawGradientRect(window, -400.f, 440.f, kStageWidth + 800.f, kGroundFootY - 440.f,
                     sf::Color(186, 72, 68, 0), sf::Color(255, 164, 88, 175));

    // Grand soleil couchant
    const sf::Vector2f sunPos(kStageWidth * 0.5f + pFar * 0.6f, 465.f);
    sf::CircleShape sunHalo(290.f);
    sunHalo.setOrigin({290.f, 290.f});
    sunHalo.setPosition(sunPos);
    sunHalo.setFillColor(sf::Color(255, 130, 74, 48));
    window.draw(sunHalo);

    sf::CircleShape sun(185.f);
    sun.setOrigin({185.f, 185.f});
    sun.setPosition(sunPos);
    sun.setFillColor(sf::Color(255, 198, 108, 235));
    window.draw(sun);

    // Bandes nuageuses fines devant le soleil
    for (int i = 0; i < 4; ++i) {
        const float drift = std::fmod(time * (12.f + i * 4.f) + i * 260.f, 900.f) - 450.f;
        sf::RectangleShape cloud({260.f + i * 40.f, 12.f});
        cloud.setPosition({sunPos.x - 160.f + drift * 0.2f, 410.f + i * 38.f});
        cloud.setFillColor(sf::Color(145, 58, 72, 110));
        window.draw(cloud);
    }

    // Montagnes en couches
    drawMountainBand(window, 760.f, pFar, 130.f, 0.0022f, sf::Color(68, 32, 62), 0.7f);
    drawMountainBand(window, 800.f, pMid, 95.f, 0.0036f, sf::Color(44, 22, 48), 2.4f);

    // Grands Torii en arriere-plan
    drawToriiGate(window, kStageWidth * 0.5f + pMid * 0.4f, kGroundFootY - 6.f, 1.32f,
                  sf::Color(126, 26, 36), sf::Color(255, 200, 102));
    drawToriiGate(window, kStageWidth * 0.22f + pMid * 0.2f, kGroundFootY - 4.f, 0.86f,
                  sf::Color(92, 22, 34), sf::Color(255, 178, 86));
    drawToriiGate(window, kStageWidth * 0.78f + pMid * 0.2f, kGroundFootY - 4.f, 0.86f,
                  sf::Color(92, 22, 34), sf::Color(255, 178, 86));

    // Lanternes flottantes
    for (int i = 0; i < 14; ++i) {
        const float lx = 180.f + i * 140.f + std::sin(time * 0.6f + i * 1.7f) * 24.f;
        const float ly = 260.f + std::fmod(i * 97.f - time * (16.f + (i % 3) * 6.f) + 800.f, 460.f);
        sf::CircleShape glow(22.f);
        glow.setOrigin({22.f, 22.f});
        glow.setPosition({lx, ly});
        glow.setFillColor(sf::Color(255, 170, 68, 48));
        window.draw(glow);
        sf::RectangleShape body({10.f, 14.f});
        body.setOrigin({5.f, 7.f});
        body.setPosition({lx, ly});
        body.setFillColor(sf::Color(255, 214, 128, 225));
        window.draw(body);
    }

    renderFloor(window, StageId::ToriiDusk, time,
                sf::Color(48, 28, 38),
                sf::Color(152, 74, 68, 120),
                sf::Color(255, 152, 78, 220));
}

void StageRenderer::renderAetherCitadel(sf::RenderWindow& window, float time, float camX) const {
    const float pFar = (camX - kStageWidth * 0.5f) * 0.52f;
    const float pMid = (camX - kStageWidth * 0.5f) * 0.22f;

    drawGradientRect(window, -400.f, -200.f, kStageWidth + 800.f, kGroundFootY + 200.f,
                     sf::Color(14, 34, 68), sf::Color(56, 132, 184));
    drawGradientRect(window, -400.f, 520.f, kStageWidth + 800.f, kGroundFootY - 520.f,
                     sf::Color(56, 132, 184, 0), sf::Color(160, 232, 255, 140));

    // Anneau orbital geant
    const sf::Vector2f ringCenter(kStageWidth * 0.5f + pFar * 0.5f, 430.f);
    sf::CircleShape ring(280.f, 64);
    ring.setOrigin({280.f, 280.f});
    ring.setPosition(ringCenter);
    ring.setFillColor(sf::Color::Transparent);
    ring.setOutlineThickness(16.f);
    ring.setOutlineColor(sf::Color(190, 240, 255, 72));
    window.draw(ring);

    sf::CircleShape ringInner(210.f, 64);
    ringInner.setOrigin({210.f, 210.f});
    ringInner.setPosition(ringCenter);
    ringInner.setFillColor(sf::Color(120, 210, 255, 20));
    ringInner.setOutlineThickness(3.f);
    ringInner.setOutlineColor(sf::Color(255, 232, 160, 120));
    window.draw(ringInner);

    // Monolithes flottants
    for (int i = 0; i < 8; ++i) {
        const float bob = std::sin(time * 1.1f + i * 1.3f) * 14.f;
        const float mx = 240.f + i * 245.f + pMid * 0.45f;
        const float my = 360.f + (i % 3) * 85.f + bob;
        const float w = 48.f + (i % 2) * 28.f;
        const float h = 150.f + (i % 3) * 55.f;
        sf::RectangleShape monolith({w, h});
        monolith.setOrigin({w * 0.5f, h * 0.5f});
        monolith.setPosition({mx, my});
        monolith.setFillColor(sf::Color(30, 56, 92, 220));
        monolith.setOutlineThickness(2.f);
        monolith.setOutlineColor(sf::Color(135, 228, 255, 140));
        window.draw(monolith);

        sf::RectangleShape rune({6.f, h * 0.55f});
        rune.setOrigin({3.f, h * 0.275f});
        rune.setPosition({mx, my});
        rune.setFillColor(sf::Color(120, 240, 255, 185));
        window.draw(rune);
    }

    // Bandes nuageuses
    drawMountainBand(window, 800.f, pFar * 0.8f, 70.f, 0.0026f, sf::Color(195, 232, 250, 75), 1.4f);
    drawMountainBand(window, 825.f, pMid * 0.8f, 45.f, 0.0040f, sf::Color(220, 244, 255, 90), 4.1f);

    renderFloor(window, StageId::AetherCitadel, time,
                sf::Color(34, 52, 82),
                sf::Color(115, 208, 245, 125),
                sf::Color(145, 240, 255, 230));
}

void StageRenderer::renderNeonForge(sf::RenderWindow& window, float time, float camX) const {
    const float pMid = (camX - kStageWidth * 0.5f) * 0.28f;

    drawGradientRect(window, -400.f, -200.f, kStageWidth + 800.f, kGroundFootY + 200.f,
                     sf::Color(12, 12, 24), sf::Color(44, 18, 42));

    // Piliers industriels & colonnes de plasma
    for (int i = 0; i < 10; ++i) {
        const float px = 80.f + i * 225.f + pMid * 0.4f;
        sf::RectangleShape beam({84.f, kGroundFootY + 120.f});
        beam.setPosition({px, -80.f});
        beam.setFillColor(sf::Color(22, 20, 34));
        window.draw(beam);

        const float pulse = 0.6f + 0.4f * std::sin(time * 3.0f + i * 0.9f);
        sf::Color stripCol = (i % 2 == 0) ? sf::Color(255, 78, 168) : sf::Color(58, 224, 255);
        stripCol.a = static_cast<uint8_t>(210.f * pulse);
        sf::RectangleShape strip({8.f, kGroundFootY});
        strip.setPosition({px + 38.f, 0.f});
        strip.setFillColor(stripCol);
        window.draw(strip);
    }

    // Reacteur central
    const sf::Vector2f corePos(kStageWidth * 0.5f + pMid * 0.25f, 470.f);
    const float corePulse = 1.f + 0.08f * std::sin(time * 5.f);
    sf::CircleShape outer(175.f * corePulse);
    outer.setOrigin({outer.getRadius(), outer.getRadius()});
    outer.setPosition(corePos);
    outer.setFillColor(sf::Color(255, 62, 148, 36));
    outer.setOutlineThickness(6.f);
    outer.setOutlineColor(sf::Color(58, 232, 255, 130));
    window.draw(outer);

    sf::CircleShape inner(92.f);
    inner.setOrigin({92.f, 92.f});
    inner.setPosition(corePos);
    inner.setFillColor(sf::Color(48, 22, 58, 220));
    inner.setOutlineThickness(4.f);
    inner.setOutlineColor(sf::Color(255, 108, 198, 210));
    window.draw(inner);

    // Poutres horizontales
    for (float hy : {180.f, 320.f, 620.f}) {
        sf::RectangleShape rail({kStageWidth + 800.f, 16.f});
        rail.setPosition({-400.f, hy});
        rail.setFillColor(sf::Color(18, 16, 28, 220));
        window.draw(rail);
    }

    renderFloor(window, StageId::NeonForge, time,
                sf::Color(22, 20, 36),
                sf::Color(245, 76, 178, 125),
                sf::Color(58, 236, 255, 235));
}

void StageRenderer::renderBackground(sf::RenderWindow& window,
                                     StageId stage,
                                     float time,
                                     float cameraX,
                                     float superDarkenAlpha) const {
    switch (stage) {
        case StageId::ToriiDusk:     renderToriiDusk(window, time, cameraX); break;
        case StageId::AetherCitadel: renderAetherCitadel(window, time, cameraX); break;
        case StageId::NeonForge:     renderNeonForge(window, time, cameraX); break;
        default:                     renderToriiDusk(window, time, cameraX); break;
    }

    if (superDarkenAlpha > 0.01f) {
        sf::RectangleShape tint({kStageWidth + 800.f, kVirtualHeight + 600.f});
        tint.setPosition({-400.f, -200.f});
        tint.setFillColor(sf::Color(4, 6, 16, static_cast<uint8_t>(std::min(220.f, superDarkenAlpha * 200.f))));
        window.draw(tint);
    }
}

void StageRenderer::renderForeground(sf::RenderWindow& window,
                                     StageId stage,
                                     float time,
                                     float cameraX) const {
    // Petites poussieres / braises ambiantes en premier plan
    const sf::Color speckColor =
        (stage == StageId::ToriiDusk)     ? sf::Color(255, 198, 122, 130) :
        (stage == StageId::AetherCitadel) ? sf::Color(175, 240, 255, 120) :
                                            sf::Color(255, 96, 196, 125);
    const float parallax = (cameraX - kStageWidth * 0.5f) * -0.15f;
    for (int i = 0; i < 18; ++i) {
        const float px = std::fmod(i * 173.f + time * (18.f + (i % 4) * 8.f) + parallax + 3000.f,
                                   kStageWidth + 200.f) - 100.f;
        const float py = 180.f + std::fmod(i * 89.f + std::sin(time * 0.9f + i) * 32.f + 900.f,
                                           kGroundFootY - 140.f);
        sf::CircleShape dot(2.5f + (i % 3));
        dot.setPosition({px, py});
        dot.setFillColor(speckColor);
        window.draw(dot);
    }
}

} // namespace kronos
