#include "FightScene.hpp"

#include "FighterRenderer.hpp"

#include <SFML/Graphics.hpp>
#include <win/Core/SceneManager.hpp>
#include <win/Core/Window.hpp>
#include <algorithm>
#include <cmath>

namespace kronos {

FightScene::FightScene(win::SceneManager& sceneManager,
                       win::InputManager& input,
                       win::DebugOverlay& debug,
                       win::RenderWindow& window,
                       win::AudioManager& audio,
                       const sf::Font& font,
                       bool hasFont)
    : win::Scene(sceneManager, input, debug, window)
    , m_audio(audio)
    , m_font(font)
    , m_hasFont(hasFont)
    , m_camera(kVirtualWidth, kVirtualHeight) {
    m_hud.init(m_font, m_hasFont);
    setupParticles();
    setupEventBus();
}

void FightScene::playSFX(const std::string& name, float vol) {
    if (m_audio.isInitialized() && m_audio.isLoaded(name)) {
        m_audio.playSFX(name, vol);
    }
}

void FightScene::spawnBurst(const std::string& emitter, sf::Vector2f pos, int count) {
    if (!m_particles.hasEmitter(emitter)) return;
    m_particles.setPosition(emitter, pos);
    m_particles.burst(emitter, count);
}

void FightScene::setupParticles() {
    m_particles.clear();

    m_particles.addPreset("hit_spark", win::Effects::PresetType::Spark, {0.f, 0.f});
    m_particles.setActive("hit_spark", false);
    m_particles.setLoop("hit_spark", false);
    m_particles.setSpeed("hit_spark", 220.f, 760.f);
    m_particles.setLifetime("hit_spark", 0.14f, 0.36f);
    m_particles.setSize("hit_spark", 7.f, 0.f);
    m_particles.setColor("hit_spark", sf::Color(255, 240, 140), sf::Color(255, 92, 32));
    m_particles.setGlow("hit_spark", true, 0.7f);

    m_particles.addPreset("guard_spark", win::Effects::PresetType::Electric, {0.f, 0.f});
    m_particles.setActive("guard_spark", false);
    m_particles.setLoop("guard_spark", false);
    m_particles.setSpeed("guard_spark", 180.f, 540.f);
    m_particles.setLifetime("guard_spark", 0.12f, 0.28f);
    m_particles.setColor("guard_spark", sf::Color(150, 245, 255), sf::Color(40, 140, 255));

    m_particles.addPreset("super_burst", win::Effects::PresetType::Explosion, {0.f, 0.f});
    m_particles.setActive("super_burst", false);
    m_particles.setLoop("super_burst", false);
    m_particles.setSpeed("super_burst", 260.f, 920.f);
    m_particles.setLifetime("super_burst", 0.28f, 0.65f);
    m_particles.setSize("super_burst", 14.f, 0.f);
    m_particles.setGlow("super_burst", true, 0.9f);

    m_particles.addPreset("dust", win::Effects::PresetType::Smoke, {0.f, 0.f});
    m_particles.setActive("dust", false);
    m_particles.setLoop("dust", false);
    m_particles.setSpeed("dust", 40.f, 150.f);
    m_particles.setLifetime("dust", 0.22f, 0.45f);
    m_particles.setSize("dust", 8.f, 22.f);
    m_particles.setColor("dust", sf::Color(215, 210, 220, 120), sf::Color(215, 210, 220, 0));
}

void FightScene::setupEventBus() {
    m_eventBus.subscribe<ProjectileSpawnRequest>([this](const ProjectileSpawnRequest& req) {
        m_projectiles.spawn(req);
        spawnBurst(req.isSuper ? "super_burst" : "hit_spark", req.position, req.isSuper ? 26 : 10);
    });

    m_eventBus.subscribe<SuperFlashRequest>([this](const SuperFlashRequest& req) {
        m_superFlashTimer = 0.45f;
        m_camera.shake(0.32f, 14.f);
        m_hud.showBanner(req.moveTitle + " !", req.color, 0.95f);
        spawnBurst("super_burst", req.position, 40);
        playSFX("super_flash", 0.85f);
    });
}

void FightScene::setupBindings() {
    // P1 actions (utilise pour InputMotionDetector)
    m_input.bind("p1_left",    sf::Keyboard::Key::A);
    m_input.bind("p1_right",   sf::Keyboard::Key::D);
    m_input.bind("p1_up",      sf::Keyboard::Key::W);
    m_input.bind("p1_down",    sf::Keyboard::Key::S);
    m_input.bind("p1_light",   sf::Keyboard::Key::J);
    m_input.bind("p1_heavy",   sf::Keyboard::Key::K);
    m_input.bind("p1_special", sf::Keyboard::Key::L);

    m_input.bind("p2_left",    sf::Keyboard::Key::Left);
    m_input.bind("p2_right",   sf::Keyboard::Key::Right);
    m_input.bind("p2_up",      sf::Keyboard::Key::Up);
    m_input.bind("p2_down",    sf::Keyboard::Key::Down);
    m_input.bind("p2_light",   sf::Keyboard::Key::Numpad1);
    m_input.bind("p2_heavy",   sf::Keyboard::Key::Numpad2);
    m_input.bind("p2_special", sf::Keyboard::Key::Numpad3);

    m_motions[0].setInputManager(m_input);
    m_motions[0].setDirectionActions("p1_left", "p1_right", "p1_up", "p1_down");
    m_motions[0].setButtonActions({"p1_light", "p1_heavy", "p1_special"});

    m_motions[1].setInputManager(m_input);
    m_motions[1].setDirectionActions("p2_left", "p2_right", "p2_up", "p2_down");
    m_motions[1].setButtonActions({"p2_light", "p2_heavy", "p2_special"});
}

void FightScene::onEnter() {
    m_config = m_sceneManager.getData<MatchConfig>("match_config", MatchConfig{});
    setupBindings();
    resetMatch();
}

void FightScene::onExit() {
    m_projectiles.clear();
}

void FightScene::resetMatch() {
    m_paused = false;
    m_matchOver = false;
    m_hitstopTimer = 0.f;
    m_superFlashTimer = 0.f;
    m_koSlowmoTimer = 0.f;
    m_winnerName.clear();
    m_projectiles.clear();
    m_isBlocking[0] = m_isBlocking[1] = false;

    m_archetypes[0] = Roster::getById(m_config.p1Id);
    m_archetypes[1] = Roster::getById(m_config.p2Id);

    // Reinitialise proprement le FightingGameManager
    m_manager.endGame();
    if (m_fighters[0]) { m_manager.removeFighter(m_fighters[0]); m_fighters[0] = nullptr; }
    if (m_fighters[1]) { m_manager.removeFighter(m_fighters[1]); m_fighters[1] = nullptr; }

    m_manager.setEventBus(m_eventBus);
    m_manager.setAudioManager(m_audio);
    m_manager.setStageBounds(kStageLeft, kStageRight);
    m_manager.setSpawnPoints({kSpawnP1X, kGroundEntityY}, {kSpawnP2X, kGroundEntityY});
    m_manager.setRoundEndDelay(2.1f);

    m_manager.registerCharacter(m_archetypes[0].data);
    m_manager.registerCharacter(m_archetypes[1].data);

    m_entities[0].setTag("player1");
    m_entities[1].setTag("player2");
    m_entities[0].setType(win::EntityType::Player);
    m_entities[1].setType(win::EntityType::Enemy);

    m_fighters[0] = m_manager.createFighter(m_archetypes[0].id, m_entities[0]);
    m_fighters[1] = m_manager.createFighter(m_archetypes[1].id, m_entities[1]);

    for (int i = 0; i < 2; ++i) {
        auto* f = m_fighters[i];
        f->setParticleSystem(m_particles);
        f->setIntegratePosition(false); // Gere manuellement dans integrateEntity()
        Roster::attachMoveHooks(*f, i, m_archetypes[i], m_eventBus);

        // Recharge les motions dans InputMotionDetector
        m_motions[i].clearMotions();
        for (const auto& motion : m_archetypes[i].data.motions) {
            m_motions[i].addMotion(motion);
        }
        m_motions[i].reset();

        f->setOnHitDealt([this, i](win::Fighting::FighterComponent& attacker,
                                   const win::Fighting::HitResult& res) {
            const int otherIdx = (i == 0) ? 1 : 0;
            const sf::Vector2f impactPos = m_entities[otherIdx].getPosition() + sf::Vector2f{0.f, -35.f};

            if (res.blocked) {
                m_hitstopTimer = std::max(m_hitstopTimer, 0.045f);
                m_camera.shake(0.10f, 4.f);
                spawnBurst("guard_spark", impactPos, 14);
                playSFX("guard", 0.6f);
            } else {
                const bool heavyHit = (res.damage >= 90 || res.counter || res.guardCrush);
                m_hitstopTimer = std::max(m_hitstopTimer, heavyHit ? 0.085f : 0.05f);
                m_camera.shake(heavyHit ? 0.22f : 0.11f, heavyHit ? 11.f : 5.5f);
                spawnBurst(heavyHit ? "super_burst" : "hit_spark", impactPos, heavyHit ? 24 : 14);

                if (res.guardCrush) {
                    m_hud.showCallout("GUARD CRUSH !", sf::Color(255, 86, 86), i);
                    playSFX("guard_crush", 0.85f);
                } else if (res.counter) {
                    m_hud.showCallout("COUNTER !", sf::Color(255, 224, 72), i);
                    playSFX("hit_counter", 0.82f);
                } else {
                    playSFX(heavyHit ? "hit_heavy" : "hit_light", 0.72f);
                }

                if (attacker.getComboCount() >= 2) {
                    m_hud.showCombo(attacker.getComboCount(), i);
                }
                if (res.kill) {
                    m_koSlowmoTimer = 0.85f;
                    m_camera.shake(0.45f, 16.f);
                    playSFX("ko", 0.9f);
                    m_hud.showBanner("K.O. !", sf::Color(255, 84, 78), 1.6f);
                }
            }
        });
    }

    m_manager.setOnRoundStart([this](int round, int) {
        m_projectiles.clear();
        m_hud.resetTrails();
        m_ai.reset();
        m_hud.showBanner("ROUND " + std::to_string(round), sf::Color(255, 218, 92), 1.2f);
        playSFX("round_bell", 0.75f);
    });

    m_manager.setOnRoundEnd([this](win::Fighting::FighterComponent& winner,
                                   win::Fighting::FighterComponent& loser) {
        if (winner.getHealthPercent() >= 0.999f) {
            m_hud.showBanner("PERFECT !", sf::Color(72, 245, 255), 1.5f);
        } else if (m_koSlowmoTimer <= 0.f) {
            m_hud.showBanner("TIME OVER", sf::Color(255, 198, 72), 1.4f);
            playSFX("fight_gong", 0.7f);
        }
        (void)loser;
    });

    m_manager.setOnGameEnd([this](win::Fighting::FighterComponent& winner) {
        m_matchOver = true;
        m_winnerName = winner.getCharacterData().displayName;
        playSFX("fight_gong", 0.85f);
    });

    m_ai.setDifficulty(m_config.difficulty);
    m_camera.setPosition(kStageWidth * 0.5f, kVirtualHeight * 0.5f);
    m_camera.setZoom(1.0f);
    m_camera.setZoomLimits(0.85f, 1.38f);
    m_camera.setMultiPadding(340.f);
    m_camera.setMultiMinZoom(0.88f);
    m_camera.setMultiMaxZoom(1.24f);
    m_camera.setBounds(0.f, 0.f, kStageWidth, kVirtualHeight);

    m_manager.startGame(m_config.maxRounds, m_config.roundTime);
}

FighterCommands FightScene::gatherPlayerCommands(int idx, float dt) {
    FighterCommands cmd;
    const bool isP1 = (idx == 0);
    auto& f = *m_fighters[idx];

    if (isP1) {
        // Support AZERTY (Q/Z/D/S) et QWERTY (A/W/D/S) + Espace pour sauter
        cmd.left  = m_input.isKeyHeld(sf::Keyboard::Key::A) || m_input.isKeyHeld(sf::Keyboard::Key::Q);
        cmd.right = m_input.isKeyHeld(sf::Keyboard::Key::D);
        cmd.up    = m_input.isKeyHeld(sf::Keyboard::Key::W) || m_input.isKeyHeld(sf::Keyboard::Key::Z)
                 || m_input.isKeyHeld(sf::Keyboard::Key::Space);
        cmd.down  = m_input.isKeyHeld(sf::Keyboard::Key::S);

        cmd.light = m_input.isKeyPressed(sf::Keyboard::Key::J);
        cmd.heavy = m_input.isKeyPressed(sf::Keyboard::Key::K);
        const bool spec = m_input.isKeyPressed(sf::Keyboard::Key::L);
        if (spec) {
            if (cmd.up) cmd.specialDP = true;
            else        cmd.specialWave = true;
        }
        cmd.superMove = m_input.isKeyPressed(sf::Keyboard::Key::U);
        cmd.blockHold = m_input.isKeyHeld(sf::Keyboard::Key::O);

        // Support manette SDL3 slot 0
        if (m_input.isGamepadConnected(0)) {
            if (m_input.isGamepadLeft(0))  cmd.left = true;
            if (m_input.isGamepadRight(0)) cmd.right = true;
            if (m_input.isGamepadUp(0))    cmd.up = true;
            if (m_input.isGamepadDown(0))  cmd.down = true;
            if (m_input.isButtonPressed(0, 0)) cmd.light = true;
            if (m_input.isButtonPressed(1, 0)) cmd.heavy = true;
            if (m_input.isButtonPressed(2, 0)) cmd.specialWave = true;
            if (m_input.isButtonPressed(3, 0)) cmd.superMove = true;
            if (m_input.isButtonHeld(4, 0) || m_input.isButtonHeld(5, 0)) cmd.blockHold = true;
        }
    } else {
        cmd.left  = m_input.isKeyHeld(sf::Keyboard::Key::Left);
        cmd.right = m_input.isKeyHeld(sf::Keyboard::Key::Right);
        cmd.up    = m_input.isKeyHeld(sf::Keyboard::Key::Up);
        cmd.down  = m_input.isKeyHeld(sf::Keyboard::Key::Down);

        cmd.light = m_input.isKeyPressed(sf::Keyboard::Key::Numpad1) || m_input.isKeyPressed(sf::Keyboard::Key::N);
        cmd.heavy = m_input.isKeyPressed(sf::Keyboard::Key::Numpad2) || m_input.isKeyPressed(sf::Keyboard::Key::M);
        const bool spec = m_input.isKeyPressed(sf::Keyboard::Key::Numpad3) || m_input.isKeyPressed(sf::Keyboard::Key::Comma);
        if (spec) {
            if (cmd.up) cmd.specialDP = true;
            else        cmd.specialWave = true;
        }
        cmd.superMove = m_input.isKeyPressed(sf::Keyboard::Key::Numpad5) || m_input.isKeyPressed(sf::Keyboard::Key::Period);
        cmd.blockHold = m_input.isKeyHeld(sf::Keyboard::Key::Numpad0) || m_input.isKeyHeld(sf::Keyboard::Key::RShift);

        if (m_input.isGamepadConnected(1)) {
            if (m_input.isGamepadLeft(1))  cmd.left = true;
            if (m_input.isGamepadRight(1)) cmd.right = true;
            if (m_input.isGamepadUp(1))    cmd.up = true;
            if (m_input.isGamepadDown(1))  cmd.down = true;
            if (m_input.isButtonPressed(0, 1)) cmd.light = true;
            if (m_input.isButtonPressed(1, 1)) cmd.heavy = true;
            if (m_input.isButtonPressed(2, 1)) cmd.specialWave = true;
            if (m_input.isButtonPressed(3, 1)) cmd.superMove = true;
            if (m_input.isButtonHeld(4, 1) || m_input.isButtonHeld(5, 1)) cmd.blockHold = true;
        }
    }

    // Detection des motions (236, 623, double-tap 66/44) via InputMotionDetector de WinEngine
    m_motions[idx].setFacingRight(f.getFacing() == "right");
    const std::string motionMove = m_motions[idx].detectMotion(dt);
    if (motionMove == "__dash_fwd")       cmd.dashForward = true;
    else if (motionMove == "__dash_back") cmd.dashBack = true;
    else if (motionMove == "super")       cmd.superMove = true;
    else if (motionMove == "special_dp")  cmd.specialDP = true;
    else if (motionMove == "special_wave") cmd.specialWave = true;

    return cmd;
}

void FightScene::applyCommands(int idx, const FighterCommands& cmd) {
    auto& f = *m_fighters[idx];
    const auto& opp = *m_fighters[idx == 0 ? 1 : 0];
    const bool facingRight = (f.getFacing() == "right");
    const bool holdingBack = (facingRight && cmd.left) || (!facingRight && cmd.right);
    const bool holdingFwd  = (facingRight && cmd.right) || (!facingRight && cmd.left);

    // Garde manuelle (O / RShift) OU garde automatique en reculant quand l'adversaire attaque
    const bool autoGuard = holdingBack && !cmd.light && !cmd.heavy && !cmd.specialWave && !cmd.specialDP && !cmd.superMove
                        && (opp.isAttacking() || !m_projectiles.getAll().empty());
    m_isBlocking[idx] = cmd.blockHold || autoGuard;
    f.block(m_isBlocking[idx]);
    f.setCustomStat("blocking", m_isBlocking[idx] ? 1 : 0);

    // Coups prioritaires
    if (cmd.superMove && f.getMeter() >= kSuperCost) {
        f.executeMove("super");
        return;
    }
    if (cmd.specialDP) {
        f.executeMove("special_dp");
        return;
    }
    if (cmd.specialWave) {
        f.executeMove("special_wave");
        return;
    }

    if (cmd.dashForward) {
        f.dashForward();
        spawnBurst("dust", m_entities[idx].getPosition() + sf::Vector2f{0.f, 16.f}, 8);
        playSFX("dash", 0.55f);
        return;
    }
    if (cmd.dashBack) {
        f.dashBackward();
        spawnBurst("dust", m_entities[idx].getPosition() + sf::Vector2f{0.f, 16.f}, 8);
        playSFX("dash", 0.55f);
        return;
    }

    if (cmd.light) {
        if (f.isAirborne()) f.executeMove("air_light");
        else if (cmd.down)  f.executeMove("crouch_light");
        else                f.executeMove("light");
        playSFX("whiff", 0.35f);
    } else if (cmd.heavy) {
        if (f.isAirborne())    f.executeMove("air_heavy");
        else if (cmd.down)     f.executeMove("sweep");
        else if (holdingFwd)   f.executeMove("overhead");
        else                   f.executeMove("heavy");
        playSFX("whiff", 0.45f);
    }

    // Mouvement
    if (!f.isAttacking() && !f.isInHitstun() && !f.isInBlockstun()) {
        if (cmd.up && !f.isAirborne()) {
            f.jump();
            spawnBurst("dust", m_entities[idx].getPosition() + sf::Vector2f{0.f, 18.f}, 8);
            playSFX("jump", 0.55f);
        }
        if (cmd.down && !f.isAirborne()) {
            f.crouch();
        } else {
            f.stand();
            if (cmd.left && !cmd.right)       f.moveLeft();
            else if (cmd.right && !cmd.left)  f.moveRight();
            else if (!f.isAirborne())         f.stopMoving();
        }
    }
}

void FightScene::integrateEntity(int idx, float dt) {
    win::Entity& e = m_entities[idx];
    sf::Vector2f pos = e.getPosition();
    sf::Vector2f vel = e.getVelocity();
    pos += vel * dt;

    // Sol strict
    if (pos.y > kGroundEntityY) {
        pos.y = kGroundEntityY;
    }
    // Bords de l'arene
    pos.x = std::clamp(pos.x, kStageLeft, kStageRight);
    e.setPosition(pos);
}

void FightScene::update(float& dt) {
    updateTransition(dt);
    m_time += dt;

    if (m_paused) return;

    float simDt = dt;
    if (m_koSlowmoTimer > 0.f) {
        m_koSlowmoTimer = std::max(0.f, m_koSlowmoTimer - dt);
        simDt *= 0.34f;
    }

    if (m_superFlashTimer > 0.f) {
        m_superFlashTimer = std::max(0.f, m_superFlashTimer - dt);
    }

    // Gel d'impact (hitstop) : freeze bref pour sensation arcade percutante
    if (m_hitstopTimer > 0.f) {
        m_hitstopTimer = std::max(0.f, m_hitstopTimer - dt);
        m_particles.update(simDt * 0.4f);
        m_camera.update(dt);
        return;
    }

    // Lecture des inputs & IA quand le round est actif
    if (m_manager.isRoundActive() && m_fighters[0] && m_fighters[1]) {
        const FighterCommands p1Cmd = gatherPlayerCommands(0, simDt);
        applyCommands(0, p1Cmd);

        FighterCommands p2Cmd;
        if (m_config.mode == GameMode::VersusCPU) {
            bool incomingProj = false;
            for (const auto& p : m_projectiles.getAll()) {
                if (p.ownerIndex == 0) {
                    const float dx = m_entities[1].getPosition().x - p.position.x;
                    if (dx * p.velocity.x > 0.f && std::abs(dx) < 620.f) incomingProj = true;
                }
            }
            p2Cmd = m_ai.decide(simDt, *m_fighters[1], *m_fighters[0], incomingProj);
        } else {
            p2Cmd = gatherPlayerCommands(1, simDt);
        }
        applyCommands(1, p2Cmd);
    }

    // Integration de la position des entites avant resolution
    integrateEntity(0, simDt);
    integrateEntity(1, simDt);

    // Mise a jour autoritaire de FightingGameManager (60 Hz interne, hitbox, pushbox, facing, rounds)
    m_manager.update(simDt);

    // Projectiles + clashes
    m_projectiles.update(simDt, m_fighters[0], m_fighters[1],
                         [this](const sf::Vector2f& pos, int attackerIdx,
                                bool blocked, bool guardCrush, bool isSuper, sf::Color) {
        if (attackerIdx == -1) {
            spawnBurst("guard_spark", pos, 16);
            playSFX("guard", 0.65f);
            return;
        }
        if (blocked) {
            m_hitstopTimer = std::max(m_hitstopTimer, 0.04f);
            m_camera.shake(0.10f, 4.5f);
            spawnBurst("guard_spark", pos, 14);
            playSFX("guard", 0.6f);
        } else {
            m_hitstopTimer = std::max(m_hitstopTimer, isSuper ? 0.11f : 0.055f);
            m_camera.shake(isSuper ? 0.34f : 0.16f, isSuper ? 14.f : 7.f);
            spawnBurst(isSuper ? "super_burst" : "hit_spark", pos, isSuper ? 36 : 18);
            if (guardCrush) {
                m_hud.showCallout("GUARD CRUSH !", sf::Color(255, 86, 86), attackerIdx);
                playSFX("guard_crush", 0.85f);
            } else {
                playSFX(isSuper ? "hit_counter" : "hit_heavy", 0.8f);
            }
        }
    });

    m_particles.update(simDt);
    m_eventBus.updateDelayedEvents(simDt);
    m_audio.update();

    // Camera dynamique multi-suivi des deux combattants
    const sf::Vector2f p1Pos = m_entities[0].getPosition() + sf::Vector2f{0.f, -95.f};
    const sf::Vector2f p2Pos = m_entities[1].getPosition() + sf::Vector2f{0.f, -95.f};
    m_camera.setFollowTargets({p1Pos, p2Pos});
    m_camera.update(dt);

    if (m_fighters[0] && m_fighters[1]) {
        m_hud.update(dt, *m_fighters[0], *m_fighters[1],
                     m_manager.getRoundTime(), m_manager.getCurrentRound(), m_config.maxRounds);
    }
}

void FightScene::handleEvents(const sf::Event& e) {
    const auto* key = e.getIf<sf::Event::KeyPressed>();
    if (!key) return;

    if (key->code == sf::Keyboard::Key::F1) {
        m_showDebugBoxes = !m_showDebugBoxes;
        return;
    }

    if (m_matchOver) {
        if (key->code == sf::Keyboard::Key::R || key->code == sf::Keyboard::Key::Space) {
            playSFX("ui_confirm", 0.6f);
            resetMatch();
        } else if (key->code == sf::Keyboard::Key::Enter || key->code == sf::Keyboard::Key::Escape) {
            playSFX("ui_back", 0.6f);
            goToSceneWithFade("menu", 0.3f);
        }
        return;
    }

    if (key->code == sf::Keyboard::Key::Escape || key->code == sf::Keyboard::Key::P) {
        m_paused = !m_paused;
        playSFX(m_paused ? "ui_move" : "ui_back", 0.55f);
        return;
    }

    if (m_paused) {
        if (key->code == sf::Keyboard::Key::R) {
            playSFX("ui_confirm", 0.6f);
            resetMatch();
        } else if (key->code == sf::Keyboard::Key::Enter) {
            playSFX("ui_back", 0.6f);
            goToSceneWithFade("menu", 0.3f);
        }
    }
}

void FightScene::render(sf::RenderWindow& window) {
    // Vue monde via Camera2D
    sf::View worldView = m_camera.getView();
    m_window.applyViewport(worldView);
    window.setView(worldView);

    const float darken = std::clamp(m_superFlashTimer / 0.45f, 0.f, 1.f);
    m_stageRenderer.renderBackground(window, m_config.stage, m_time, m_camera.getPosition().x, darken);

    if (m_fighters[0]) {
        FighterRenderer::renderFighter(window, *m_fighters[0], m_archetypes[0], m_time,
                                       m_isBlocking[0], m_showDebugBoxes);
    }
    if (m_fighters[1]) {
        FighterRenderer::renderFighter(window, *m_fighters[1], m_archetypes[1], m_time,
                                       m_isBlocking[1], m_showDebugBoxes);
    }

    m_projectiles.render(window);
    m_particles.render(window);
    m_stageRenderer.renderForeground(window, m_config.stage, m_time, m_camera.getPosition().x);

    // Vue HUD fixe 1920x1080
    sf::View hudView(sf::FloatRect({0.f, 0.f}, {kVirtualWidth, kVirtualHeight}));
    m_window.applyViewport(hudView);
    window.setView(hudView);

    if (m_fighters[0] && m_fighters[1]) {
        m_hud.render(window, *m_fighters[0], *m_fighters[1],
                     m_archetypes[0], m_archetypes[1],
                     m_manager.getRoundTime(), m_manager.getCurrentRound(), m_config.maxRounds,
                     m_paused, m_matchOver, m_winnerName, m_showDebugBoxes,
                     m_config.mode == GameMode::VersusCPU);
    }

    renderTransition(window);
}

} // namespace kronos
