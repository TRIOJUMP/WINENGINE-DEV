#include "FightScene.hpp"
#include "FontLoader.hpp"
#include "GameConfig.hpp"
#include "MenuScene.hpp"
#include "ProceduralAudio.hpp"

#include <SFML/Graphics/Font.hpp>
#include <win/Audio/AudioManager.hpp>
#include <win/Core/SceneManager.hpp>
#include <win/Core/Window.hpp>

int main() {
    win::RenderWindow window("KRONOS CLASH - WinEngine",
                             sf::VideoMode({1280, 720}),
                             sf::State::Windowed);
    window.setDesignSize({kronos::kVirtualWidth, kronos::kVirtualHeight});
    window.setResolutionPolicy(win::ResolutionPolicy::SHOW_ALL);
    window.setAspectRatio(win::AspectRatio::Ratio16_9);
    window.setLetterboxColor(sf::Color(6, 8, 16));
    window.setClearColor(sf::Color(8, 10, 20));
    window.setVSync(true);
    window.setFrameLimit(60);

    // Police systeme (repli automatique si assets/font.ttf est absent)
    sf::Font font;
    const bool hasFont = kronos::loadGameFont(font);

    // Audio procedural sans fichiers externes requis
    win::AudioManager audio;
    win::AudioConfig audioCfg;
    audioCfg.autoInitialize = true;
    audioCfg.masterVolume = 0.85f;
    if (audio.initialize(audioCfg)) {
        kronos::ProceduralAudio::registerAllSFX(audio);
    }

    auto& scenes = window.getScene();
    auto& input  = window.getInput();
    auto& debug  = window.getDebug();

    kronos::MenuScene menuScene(scenes, input, debug, window, audio, font, hasFont);
    kronos::FightScene fightScene(scenes, input, debug, window, audio, font, hasFont);

    scenes.registerScene("menu", menuScene);
    scenes.registerScene("fight", fightScene);
    scenes.setScene(menuScene);

    window.engineRun();

    audio.shutdown();
    return 0;
}
