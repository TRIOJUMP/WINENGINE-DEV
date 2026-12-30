// Integration video + AudioManager + ResourceManager (MP4 H.264 / AAC).
#include <win/Audio/AudioManager.hpp>
#include <win/Effects/Transition.hpp>
#include <win/Resources/ResourceManager.hpp>
#include <win/Video/VideoSystem.hpp>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <thread>

using namespace win;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("ECHEC ligne %d : %s\n", __LINE__, #x); ++failures; } } while (0)

// update() au rythme reel : l'horloge vient du peripherique audio.
static void run(Video::VideoManager& videos, double seconds) {
    auto last = std::chrono::steady_clock::now();
    const auto end = last + std::chrono::duration<double>(seconds);
    while (last < end) {
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
        const auto now = std::chrono::steady_clock::now();
        videos.update(std::chrono::duration<float>(now - last).count());
        last = now;
    }
}

// Clips 64x64 : moitie gauche transparente, moitie droite opaque, 1 s avec du son.
static void testTransitions(AudioManager& audio, Video::VideoManager& videos, ResourceManager& resources) {
    const auto dir = std::filesystem::path(__FILE__).parent_path() / "data" / "video";
    sf::RenderWindow window(sf::VideoMode({64u, 64u}), "transition");
    Effects::Transition transition;
    transition.setAudioManager(audio);
    transition.setVideoManager(videos);

    for (const char* file : {"alpha.webm", "alpha.mov"}) {
        CHECK(resources.loadVideo(file, (dir / file).string()));
        auto* p = videos.get(file);
        if (!p) continue;
        CHECK(p->info().hasAlpha);
        const sf::Image image = p->texture().copyToImage();
        CHECK(image.getPixel({5, 32}).a < 10 && image.getPixel({58, 32}).a > 245);

        int cuts = 0, done = 0;
        Effects::VideoTransition t;
        t.video = file;
        t.cutTime = 0.4f;
        t.videoSound = false;
        CHECK(transition.playVideo(t, [&] { ++cuts; }, [&] { ++done; }));
        CHECK(transition.isPlaying() && p->isMuted());

        sf::RenderTexture composite({64u, 64u});
        composite.clear(sf::Color::Green);
        p->draw(composite, sf::FloatRect({0.f, 0.f}, {64.f, 64.f}), Video::VideoFit::Stretch);
        composite.display();
        const sf::Image screen = composite.getTexture().copyToImage();
        CHECK(screen.getPixel({5, 32}).g > 200 && screen.getPixel({58, 32}).r > 200);

        window.clear(sf::Color::Green);
        transition.render(window);
        window.display();

        auto last = std::chrono::steady_clock::now();
        const auto end = last + std::chrono::seconds(3);
        double cutAt = -1.0;
        while (transition.isPlaying() && last < end) {
            std::this_thread::sleep_for(std::chrono::milliseconds(8));
            const auto now = std::chrono::steady_clock::now();
            const float dt = std::chrono::duration<float>(now - last).count();
            videos.update(dt);        // ne doit pas faire avancer le clip une 2e fois
            transition.update(dt);
            if (cuts && cutAt < 0) cutAt = p->time();
            last = now;
        }
        CHECK(cuts == 1 && done == 1 && !transition.isPlaying());
        CHECK(cutAt >= 0.4 && cutAt < 0.6);
        CHECK(!p->isMuted());          // reglage d'origine restaure

        CHECK(transition.playVideo(t, [&] { ++cuts; }));
        transition.stop();
        CHECK(!transition.isPlaying() && !p->isPlaying());
    }

    int cuts = 0, done = 0;
    Effects::VideoTransition missing;
    missing.video = "absent";
    CHECK(!transition.playVideo(missing, [&] { ++cuts; }, [&] { ++done; }));
    CHECK(cuts == 1 && done == 1);
}

int main() {
    const auto clip = (std::filesystem::path(__FILE__).parent_path() / "data" / "video" / "clip.mp4").string();
    sf::Window context(sf::VideoMode({64u, 64u}), "test");

    AudioManager audio;
    if (!audio.initialize()) {
        std::puts("Pas de peripherique audio : test ignore");
        return 0;
    }
    Video::VideoManager videos(audio);
    ResourceManager resources;
    resources.setAudioManager(&audio);
    resources.setVideoManager(&videos);

    CHECK(resources.loadVideo("clip", clip));
    CHECK(resources.hasVideo("clip") && resources.has("clip") && videos.has("clip"));
    CHECK(!resources.loadVideo("absent", "nexiste.mp4"));

    auto* p = videos.get("clip");
    if (!p) return 1;
    CHECK(p->info().width == 320 && p->info().height == 180 && p->info().hasAudio);

    CHECK(videos.playCutscene("clip"));
    run(videos, 0.6);
    CHECK(p->time() > 0.3 && p->time() < 0.9);
    CHECK(p->frameCount() > 5);

    audio.pauseAll();                 // la video attend le son
    run(videos, 0.1);
    const double paused = p->time();
    run(videos, 0.3);
    CHECK(p->time() == paused);
    audio.resumeAll();
    run(videos, 0.3);
    CHECK(p->time() > paused);

    audio.stopCategory(SoundCategory::SFX);   // son coupe, l'image continue
    run(videos, 1.5);
    CHECK(!videos.isCutsceneActive());

    CHECK(resources.reload("clip") && videos.has("clip"));
    resources.unload("clip");
    CHECK(!videos.has("clip") && !resources.hasVideo("clip"));

    testTransitions(audio, videos, resources);

    // AudioManager arrete pendant la lecture : la video continue, muette
    CHECK(resources.loadVideo("clip", clip));
    videos.playCutscene("clip");
    run(videos, 0.2);
    audio.shutdown();
    run(videos, 2.0);
    CHECK(!videos.isCutsceneActive());

    resources.unloadAll();
    CHECK(videos.ids().empty());

    if (failures == 0) std::puts("VideoAudioTests : OK");
    return failures == 0 ? 0 : 1;
}
