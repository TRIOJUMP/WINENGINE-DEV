// test_core_complet.cpp — Fenetre, 2 scenes, TimerManager, transitions, ImGui
#include <win/Core/Window.hpp>
#include <win/Core/Scene.hpp>
#include <win/Core/TimerManager.hpp>
#include <SFML/Graphics.hpp>
#include <iostream>

class MenuScene : public win::Scene {
    float m_elapsed = 0.f;
public:
    MenuScene(win::SceneManager& sm, win::InputManager& in,
              win::DebugOverlay& dbg, win::RenderWindow& win)
        : win::Scene(sm, in, dbg, win) {}

    void onEnter() override {
        m_window.setClearColor(sf::Color(20, 26, 38));
        std::cout << "[MenuScene] Entree\n";
    }
    void onExit() override { std::cout << "[MenuScene] Sortie\n"; }

    void handleEvents(const sf::Event& e) override {
        if (const auto* k = e.getIf<sf::Event::KeyPressed>()) {
            if (k->code == sf::Keyboard::Key::Enter) {
                goToSceneWithFade("jeu", 0.4f);
            }
        }
    }

    void update(float& dt) override {
        m_elapsed += dt;
        updateTransition(dt);

        // UI ImGui : toujours dans update()
        ImGui::Begin("Menu Principal");
        ImGui::Text("Temps ecoule : %.1f s", m_elapsed);
        if (ImGui::Button("Lancer le jeu (Entree)")) {
            goToSceneWithFade("jeu", 0.4f);
        }
        ImGui::End();
    }

    void render(sf::RenderWindow& rw) override {
        renderTransition(rw);
    }
};

class GameScene : public win::Scene {
    int m_ticks = 0;
public:
    GameScene(win::SceneManager& sm, win::InputManager& in,
              win::DebugOverlay& dbg, win::RenderWindow& win)
        : win::Scene(sm, in, dbg, win) {}

    void onEnter() override { m_window.setClearColor(sf::Color(18, 40, 32)); }
    void onExit() override {}

    void handleEvents(const sf::Event& e) override {
        if (const auto* k = e.getIf<sf::Event::KeyPressed>()) {
            if (k->code == sf::Keyboard::Key::Escape) {
                goToSceneWithFade("menu", 0.3f);
            }
        }
    }

    void update(float& dt) override {
        updateTransition(dt);
        m_ticks++;
        ImGui::Begin("Scene Jeu");
        ImGui::Text("Frames : %d | Precedente : %s", m_ticks, getPreviousSceneName().c_str());
        if (ImGui::Button("Retour Menu (Echap)")) goToSceneWithFade("menu", 0.3f);
        ImGui::End();
    }

    void render(sf::RenderWindow& rw) override {
        renderTransition(rw);
    }
};

int main() {
    win::RenderWindow window("WinEngine - Test Core",
                             sf::VideoMode({1280, 720}),
                             sf::State::Windowed);
    window.setFrameLimit(60);
    window.setVSync(true);
    window.setResolutionPolicy(win::ResolutionPolicy::EXPAND);

    MenuScene menu(window.getScene(), window.getInput(), window.getDebug(), window);
    GameScene jeu(window.getScene(), window.getInput(), window.getDebug(), window);

    window.getScene().registerScene("menu", menu);
    window.getScene().registerScene("jeu", jeu);
    window.getScene().setScene("menu");

    window.engineRun();
    return 0;
}
