#include "MenuScene.hpp"

#include "FighterRenderer.hpp"
#include "Roster.hpp"

#include <SFML/Graphics.hpp>
#include <win/Core/SceneManager.hpp>
#include <win/Core/Window.hpp>
#include <cmath>
#include <cstdint>

namespace kronos {

MenuScene::MenuScene(win::SceneManager& sceneManager,
                     win::InputManager& input,
                     win::DebugOverlay& debug,
                     win::RenderWindow& window,
                     win::AudioManager& audio,
                     const sf::Font& font,
                     bool hasFont)
    : win::Scene(sceneManager, input, debug, window)
    , m_audio(audio)
    , m_font(font)
    , m_hasFont(hasFont) {
    m_p1Idx = 0;
    m_p2Idx = 1;
}

void MenuScene::onEnter() {
    m_sceneManager.setData("match_config", m_config);
}

void MenuScene::onExit() {}

void MenuScene::playUI(const char* name) {
    if (m_audio.isInitialized() && m_audio.isLoaded(name)) {
        m_audio.playSFX(name, 0.55f);
    }
}

void MenuScene::startMatch() {
    const auto& roster = Roster::getAll();
    m_config.p1Id = roster[static_cast<size_t>(m_p1Idx % roster.size())].id;
    m_config.p2Id = roster[static_cast<size_t>(m_p2Idx % roster.size())].id;
    m_sceneManager.setData("match_config", m_config);
    playUI("ui_confirm");
    goToSceneWithFade("fight", 0.35f);
}

void MenuScene::update(float& dt) {
    m_time += dt;
    updateTransition(dt);
}

void MenuScene::handleEvents(const sf::Event& e) {
    const auto* key = e.getIf<sf::Event::KeyPressed>();
    if (!key) return;
    if (isTransitionPlaying()) return;

    const int rosterCount = static_cast<int>(Roster::getAll().size());

    if (!m_inSelect) {
        if (key->code == sf::Keyboard::Key::Enter || key->code == sf::Keyboard::Key::Space) {
            m_inSelect = true;
            playUI("ui_confirm");
        } else if (key->code == sf::Keyboard::Key::Escape) {
            m_window.getRenderWindow().close();
        }
        return;
    }

    switch (key->code) {
        case sf::Keyboard::Key::A:
        case sf::Keyboard::Key::Q:
            m_p1Idx = (m_p1Idx - 1 + rosterCount) % rosterCount;
            playUI("ui_move");
            break;
        case sf::Keyboard::Key::D:
            m_p1Idx = (m_p1Idx + 1) % rosterCount;
            playUI("ui_move");
            break;
        case sf::Keyboard::Key::Left:
            m_p2Idx = (m_p2Idx - 1 + rosterCount) % rosterCount;
            playUI("ui_move");
            break;
        case sf::Keyboard::Key::Right:
            m_p2Idx = (m_p2Idx + 1) % rosterCount;
            playUI("ui_move");
            break;
        case sf::Keyboard::Key::Tab:
            m_config.mode = (m_config.mode == GameMode::VersusCPU)
                ? GameMode::VersusLocal : GameMode::VersusCPU;
            playUI("ui_move");
            break;
        case sf::Keyboard::Key::Up:
        case sf::Keyboard::Key::W:
        case sf::Keyboard::Key::Z:
            m_config.stage = static_cast<StageId>((static_cast<int>(m_config.stage) + 1) % static_cast<int>(StageId::Count));
            playUI("ui_move");
            break;
        case sf::Keyboard::Key::Down:
        case sf::Keyboard::Key::S: {
            const int d = (static_cast<int>(m_config.difficulty) + 1) % 3;
            m_config.difficulty = static_cast<AIDifficulty>(d);
            playUI("ui_move");
            break;
        }
        case sf::Keyboard::Key::Enter:
        case sf::Keyboard::Key::Space:
            startMatch();
            break;
        case sf::Keyboard::Key::Escape:
            m_inSelect = false;
            playUI("ui_back");
            break;
        default:
            break;
    }
}

void MenuScene::drawTextCentered(sf::RenderWindow& window,
                                 const std::string& text,
                                 unsigned int size,
                                 sf::Vector2f pos,
                                 sf::Color fill,
                                 sf::Color outline,
                                 float outlineThickness) const {
    if (!m_hasFont) return;
    sf::Text t(m_font, text, size);
    t.setFillColor(fill);
    t.setOutlineColor(outline);
    t.setOutlineThickness(outlineThickness);
    const sf::FloatRect b = t.getLocalBounds();
    t.setOrigin({b.position.x + b.size.x * 0.5f, b.position.y + b.size.y * 0.5f});
    t.setPosition(pos);
    window.draw(t);
}

void MenuScene::render(sf::RenderWindow& window) {
    // Vue monde pour l'arene animee en fond
    sf::View bgView(sf::FloatRect({(kStageWidth - kVirtualWidth) * 0.5f, 0.f}, {kVirtualWidth, kVirtualHeight}));
    m_window.applyViewport(bgView);
    window.setView(bgView);

    const float camDrift = kStageWidth * 0.5f + std::sin(m_time * 0.25f) * 90.f;
    m_stageRenderer.renderBackground(window, m_config.stage, m_time, camDrift, 0.18f);
    m_stageRenderer.renderForeground(window, m_config.stage, m_time, camDrift);

    // Vue UI 1920x1080
    sf::View uiView(sf::FloatRect({0.f, 0.f}, {kVirtualWidth, kVirtualHeight}));
    m_window.applyViewport(uiView);
    window.setView(uiView);

    const auto& roster = Roster::getAll();
    const auto& p1 = roster[static_cast<size_t>(m_p1Idx)];
    const auto& p2 = roster[static_cast<size_t>(m_p2Idx)];

    if (!m_inSelect) {
        // Silhouettes face a face sur l'ecran titre
        FighterRenderer::renderPortraitPreview(window, p1, {520.f, 840.f}, 2.45f, true, m_time);
        FighterRenderer::renderPortraitPreview(window, p2, {1400.f, 840.f}, 2.45f, false, m_time + 1.2f);

        // Titre principal
        const float glowPulse = 0.8f + 0.2f * std::sin(m_time * 3.8f);
        drawTextCentered(window, "KRONOS CLASH", 122, {kVirtualWidth * 0.5f, 255.f},
                         sf::Color(255, static_cast<uint8_t>(214.f * glowPulse + 32.f), 84),
                         sf::Color(10, 12, 24), 9.f);
        drawTextCentered(window, "ARENA FIGHTER  •  PROPULSE PAR WINENGINE", 28,
                         {kVirtualWidth * 0.5f, 348.f}, sf::Color(150, 232, 255),
                         sf::Color(8, 10, 20), 3.f);

        // Bouton Press Start pulsant
        const float alpha = 155.f + 100.f * std::sin(m_time * 4.5f);
        sf::RectangleShape cta({480.f, 78.f});
        cta.setOrigin({240.f, 39.f});
        cta.setPosition({kVirtualWidth * 0.5f, 650.f});
        cta.setFillColor(sf::Color(16, 22, 42, 215));
        cta.setOutlineThickness(3.f);
        cta.setOutlineColor(sf::Color(255, 208, 78, static_cast<uint8_t>(alpha)));
        window.draw(cta);

        drawTextCentered(window, "APPUYER SUR ENTREE", 34, {kVirtualWidth * 0.5f, 648.f},
                         sf::Color(255, 255, 255, static_cast<uint8_t>(alpha)));

        drawTextCentered(window, "Q/D + Z/S : Deplacer   |   J/K/L/U : Combats   |   ECHAP : Quitter",
                         20, {kVirtualWidth * 0.5f, 1005.f}, sf::Color(215, 226, 245, 200));
    } else {
        // Bandeau superieur
        drawTextCentered(window, "CHOISIS TES COMBATTANTS", 54, {kVirtualWidth * 0.5f, 78.f},
                         sf::Color::White, sf::Color(8, 10, 20), 5.f);

        // Bandeau de configuration (Mode / Arene / Difficulte)
        sf::RectangleShape infoBar({1360.f, 56.f});
        infoBar.setOrigin({680.f, 28.f});
        infoBar.setPosition({kVirtualWidth * 0.5f, 150.f});
        infoBar.setFillColor(sf::Color(12, 18, 34, 225));
        infoBar.setOutlineThickness(2.f);
        infoBar.setOutlineColor(sf::Color(130, 175, 220, 180));
        window.draw(infoBar);

        const std::string modeStr = (m_config.mode == GameMode::VersusCPU) ? "1J vs CPU" : "2J LOCAL";
        const std::string configLine =
            "TAB Mode : " + modeStr +
            "     |     Z/HAUT Arene : " + stageName(m_config.stage) +
            "     |     S/BAS CPU : " + difficultyName(m_config.difficulty);
        drawTextCentered(window, configLine, 22, {kVirtualWidth * 0.5f, 150.f}, sf::Color(180, 232, 255));

        // Apercus P1 & P2
        FighterRenderer::renderPortraitPreview(window, p1, {400.f, 680.f}, 2.35f, true, m_time);
        FighterRenderer::renderPortraitPreview(window, p2, {1520.f, 680.f}, 2.35f, false, m_time + 0.9f);

        auto drawStats = [&](const FighterArchetype& a, float x, const std::string& tag) {
            drawTextCentered(window, tag, 22, {x, 232.f}, a.palette.glow);
            drawTextCentered(window, a.displayName, 58, {x, 280.f}, sf::Color::White, sf::Color::Black, 4.f);
            drawTextCentered(window, a.title, 20, {x, 326.f}, sf::Color(220, 230, 245));

            const char* labels[4] = {"PUIS.", "VIT.", "PORT.", "DEF."};
            const int vals[4] = {a.statPower, a.statSpeed, a.statRange, a.statDefense};
            for (int i = 0; i < 4; ++i) {
                const float y = 735.f + i * 32.f;
                if (m_hasFont) {
                    sf::Text lb(m_font, labels[i], 18);
                    lb.setFillColor(sf::Color(200, 212, 230));
                    lb.setPosition({x - 140.f, y - 10.f});
                    window.draw(lb);
                }
                for (int pip = 0; pip < 5; ++pip) {
                    sf::RectangleShape cell({36.f, 14.f});
                    cell.setPosition({x - 58.f + pip * 42.f, y - 6.f});
                    cell.setFillColor(pip < vals[i] ? a.palette.glow : sf::Color(30, 38, 56, 200));
                    cell.setOutlineThickness(1.f);
                    cell.setOutlineColor(sf::Color(150, 170, 200, 120));
                    window.draw(cell);
                }
            }
        };

        drawStats(p1, 400.f, "JOUEUR 1  [Q / D]");
        drawStats(p2, 1520.f, (m_config.mode == GameMode::VersusCPU) ? "CPU  [<- / ->]" : "JOUEUR 2  [<- / ->]");

        drawTextCentered(window, "VS", 74, {kVirtualWidth * 0.5f, 470.f},
                         sf::Color(255, 204, 72), sf::Color::Black, 6.f);

        // Cartes des 4 combattants au centre
        const float cardW = 190.f;
        const float cardH = 122.f;
        const float gap = 22.f;
        const float startX = kVirtualWidth * 0.5f - (roster.size() * cardW + (roster.size() - 1) * gap) * 0.5f;
        const float cardY = 868.f;
        for (size_t i = 0; i < roster.size(); ++i) {
            const auto& f = roster[i];
            const bool isP1 = (static_cast<int>(i) == m_p1Idx);
            const bool isP2 = (static_cast<int>(i) == m_p2Idx);
            sf::RectangleShape card({cardW, cardH});
            card.setPosition({startX + i * (cardW + gap), cardY});
            card.setFillColor(sf::Color(14, 18, 34, 230));
            card.setOutlineThickness((isP1 || isP2) ? 4.5f : 2.f);
            card.setOutlineColor(isP1 ? sf::Color(68, 226, 255)
                                      : (isP2 ? sf::Color(255, 108, 122) : sf::Color(100, 118, 148)));
            window.draw(card);

            sf::RectangleShape stripe({cardW - 12.f, 10.f});
            stripe.setPosition({card.getPosition().x + 6.f, card.getPosition().y + 6.f});
            stripe.setFillColor(f.palette.glow);
            window.draw(stripe);

            const sf::Vector2f cc = {card.getPosition().x + cardW * 0.5f, card.getPosition().y + 58.f};
            drawTextCentered(window, f.displayName, 32, cc, sf::Color::White);
            std::string badge;
            if (isP1) badge += "P1 ";
            if (isP2) badge += (m_config.mode == GameMode::VersusCPU) ? "CPU" : "P2";
            drawTextCentered(window, badge.empty() ? f.title : badge, 16,
                             {cc.x, card.getPosition().y + 98.f},
                             badge.empty() ? sf::Color(170, 185, 210) : sf::Color(255, 222, 92));
        }

        drawTextCentered(window, "ENTREE / ESPACE : LANCER LE COMBAT     |     ECHAP : RETOUR",
                         22, {kVirtualWidth * 0.5f, 1030.f}, sf::Color(255, 224, 112));
    }

    renderTransition(window);
}

} // namespace kronos
