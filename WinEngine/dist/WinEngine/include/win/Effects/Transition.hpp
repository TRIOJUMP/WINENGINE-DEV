#pragma once
#include <SFML/Graphics.hpp>
#include <win/Effects/Effect.hpp>
#include <win/Video/VideoSystem.hpp>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>
#include <memory>

namespace win {
    class AudioManager;
}

namespace win {
namespace Effects {

enum class TransitionType {
    Fade,
    SlideLeft, SlideRight, SlideUp, SlideDown,
    ZoomIn, ZoomOut,
    Wipe, CircleWipe, Flash,
    FlipHorizontal, FlipVertical,
    Rotate,
    Blur,
    Mosaic,
    RadialWipe,
    CrossFade,
    Shatter,
    Curtains,
    Blinds,
    GlitchTear,
    DiamondWipe,
    SplitHorizontal,
    SplitVertical,
    TVShutdown,
    IrisBox,
    Dissolve,
    Custom,
    Video      // clip video par-dessus le jeu (playVideo) ; ajoute en fin
};

enum class TransitionState {
    Idle,
    FadeIn,
    FadeOut
};

enum class EasingType {
    Linear, QuadIn, QuadOut, QuadInOut,
    CubicIn, CubicOut, CubicInOut,
    SineIn, SineOut, SineInOut,
    BackIn, BackOut, BackInOut,
    BounceOut, ElasticOut
};

enum class ShatterPattern {
    Radial,      // Éclats rayonnant depuis le centre
    Diagonal,    // Coupe en diagonale type slash d'épée DMC
    Explosion,   // Éjection violente depuis un point d'impact
    ShatterDown, // Vitre qui se fissure et s'effondre vers le bas
    Random       // Motif et fracture aléatoires à chaque transition
};

// Transition faite d'un clip video, idealement transparent (WebM VP9 alpha, MOV ProRes 4444).
struct VideoTransition {
    std::string video;               // id dans le VideoManager (ou ResourceManager::loadVideo)
    float cutTime = -1.f;            // seconde ou la scene change ; < 0 : au milieu du clip
    bool videoSound = true;          // false : coupe le son du clip
    float videoVolume = 1.f;
    std::string sound;               // son AudioManager en plus (facultatif)
    float soundVolume = 1.f;
    win::Video::VideoFit fit = win::Video::VideoFit::Cover;
    bool freezeGame = false;         // voir shouldFreezeUpdate()
};

struct TransitionData {
    TransitionType  type        = TransitionType::Fade;
    TransitionState state       = TransitionState::Idle;
    float duration              = 1.f;
    float timer                 = 0.f;
    float holdDuration          = 0.f;
    float holdTimer             = 0.f;
    float progress              = 0.f;
    float easedProgress         = 0.f;
    sf::Color color             = sf::Color::Black;
    sf::Color startColor        = sf::Color::Black;
    sf::Color endColor          = sf::Color::Black;
    bool  active                = false;
    bool  freezeUpdate          = false;
    bool  useCustomColors       = false;
    EasingType easing           = EasingType::QuadOut;
    std::function<void()> onComplete;
    std::function<void(float progress)> onProgress;
    bool midpointCalled         = false;

    float customParam1 = 0.f;
    float customParam2 = 0.f;
    int customIntParam = 0;
    sf::Vector2f customVec2 = {0.f, 0.f};
    std::string customName      = "";
};

class Transition {
private:
    TransitionData m_current;
    sf::RenderTexture m_screenCapture;
    sf::RenderTexture m_tempTexture;
    sf::Texture m_rawCaptureTex;
    sf::Shader m_blurShader;
    sf::Shader m_circleWipeShader;
    sf::Shader m_mosaicShader;
    sf::Shader m_dissolveShaders[9];
    bool m_dissolveReady[9] = {};
    sf::Texture m_dissolveNoiseTex;
    DissolveStyle m_dissolveStyle = DissolveStyle::RunicFlux;
    sf::Color m_dissolveColor = sf::Color::Transparent;
    float m_dissolveTime = 0.f;
    sf::Vector2u m_size;
    float m_resolutionScale = 1.0f;
    bool m_hasCapture = false;
    bool m_shadersReady = false;
    bool m_circleWipeReady = false;
    bool m_mosaicReady = false;
    bool m_completionPending = false;
    float directionalProgress() const;

    win::Video::VideoManager* m_videoManager = nullptr;
    std::weak_ptr<int> m_videoAlive;
    VideoTransition m_video;
    std::function<void()> m_onCut;
    float m_savedVolume = 1.f;
    bool m_savedMuted = false;
    bool m_savedLoop = false;
    bool m_videoRunning = false;
    unsigned int m_videoSerial = 0;

    win::Video::VideoPlayer* videoPlayer() const;
    void updateVideo(float dt);
    void renderVideo(sf::RenderWindow& window);
    void releaseVideo();

    ShatterPattern m_shatterPattern = ShatterPattern::Random;
    ShatterPattern m_activeShatterPattern = ShatterPattern::Radial;
    unsigned int m_shatterSeed = 1u;
    int m_shatterCols = 10;
    int m_shatterRows = 6;
    bool m_shatterRandomGrid = false;
    float m_shatterCrackDelay = 0.22f; // part de la duree en attente fissuree avant eclatement (0.0..0.7)

    win::AudioManager* m_audioManager = nullptr;
    bool m_soundEnabled = true;
    std::string m_defaultSoundName;
    float m_defaultSoundVolume = 1.0f;
    std::unordered_map<int, std::pair<std::string, float>> m_typeSounds;

    std::unordered_map<std::string,
        std::function<void(sf::RenderWindow&, float, const TransitionData&)>> m_customTransitions;

    float ease(float t, EasingType type) const;
    void playStartSound(TransitionType type);

    void renderFade(sf::RenderWindow& window);
    void renderSlide(sf::RenderWindow& window, TransitionType type);
    void renderZoom(sf::RenderWindow& window, TransitionType type);
    void renderWipe(sf::RenderWindow& window);
    void renderCircleWipe(sf::RenderWindow& window);
    void renderFlash(sf::RenderWindow& window);
    void renderFlip(sf::RenderWindow& window, TransitionType type);
    void renderRotate(sf::RenderWindow& window);
    void renderBlur(sf::RenderWindow& window);
    void renderMosaic(sf::RenderWindow& window);
    void renderRadialWipe(sf::RenderWindow& window);
    void renderCrossFade(sf::RenderWindow& window);
    void renderShatter(sf::RenderWindow& window);
    void renderCurtains(sf::RenderWindow& window);
    void renderBlinds(sf::RenderWindow& window);
    void renderGlitchTear(sf::RenderWindow& window);
    void renderDiamondWipe(sf::RenderWindow& window);
    void renderSplit(sf::RenderWindow& window, bool horizontal);
    void renderTVShutdown(sf::RenderWindow& window);
    void renderIrisBox(sf::RenderWindow& window);
    void renderDissolve(sf::RenderWindow& window);

    struct ShatterShard {
        sf::Vector2f p0, p1, p2;
        sf::Vector2f t0, t1, t2;
        sf::Vector2f center;
        sf::Vector2f velocity;
        float angularVel = 0.f;
        float delay = 0.f;
    };
    std::vector<ShatterShard> m_shatterShards;
    void buildShatterShards(float w, float h, int cols, int rows);

    void initShaders();

public:
    Transition();
    ~Transition();

    bool init(unsigned int width, unsigned int height);
    void setResolutionScale(float scale);
    float getResolutionScale() const { return m_resolutionScale; }

    // Audio optionnel pour les transitions
    void setAudioManager(win::AudioManager& audioManager);
    void setTransitionSound(const std::string& soundName, float volume = 1.0f);
    void setTransitionSound(TransitionType type, const std::string& soundName, float volume = 1.0f);
    void setSoundEnabled(bool enabled) { m_soundEnabled = enabled; }
    bool isSoundEnabled() const { return m_soundEnabled; }

    // Transitions video. onCut : changer de scene ici (appele exactement une fois).
    // false si le clip est introuvable ou occupe : onCut et onComplete sont alors
    // appeles tout de suite, pour que le jeu ne reste jamais bloque.
    void setVideoManager(win::Video::VideoManager& videos);
    bool playVideo(const VideoTransition& transition, std::function<void()> onCut,
                   std::function<void()> onComplete = nullptr);

    // Configuration du motif de casse (Devil May Cry)
    void setShatterPattern(ShatterPattern pattern) { m_shatterPattern = pattern; }
    ShatterPattern getShatterPattern() const { return m_shatterPattern; }
    void setShatterGrid(int cols, int rows) { m_shatterCols = std::max(3, cols); m_shatterRows = std::max(2, rows); m_shatterRandomGrid = false; }
    void setShatterRandomGrid(bool randomGrid) { m_shatterRandomGrid = randomGrid; }
    void setShatterCrackDelay(float ratio) { m_shatterCrackDelay = std::max(0.f, std::min(0.75f, ratio)); }
    float getShatterCrackDelay() const { return m_shatterCrackDelay; }

    void setDissolveStyle(DissolveStyle style, sf::Color edgeColor = sf::Color::Transparent) { m_dissolveStyle = style; m_dissolveColor = edgeColor; }
    DissolveStyle getDissolveStyle() const { return m_dissolveStyle; }

    void playFadeOut(float duration = 0.5f, std::function<void()> onComplete = nullptr);
    void playFadeIn(float duration = 0.5f, std::function<void()> onComplete = nullptr);
    void play(TransitionType type, float duration = 0.5f, std::function<void()> onComplete = nullptr);

    void playAdvanced(TransitionType type, float duration = 0.5f,
                      EasingType easing = EasingType::QuadOut,
                      std::function<void(float progress)> onProgress = nullptr,
                      std::function<void()> onComplete = nullptr,
                      const sf::Color& startColor = sf::Color::Black,
                      const sf::Color& endColor = sf::Color::Transparent);

    void playSlideFromLeft(float duration = 0.5f, std::function<void()> onComplete = nullptr);
    void playSlideFromRight(float duration = 0.5f, std::function<void()> onComplete = nullptr);
    void playSlideFromTop(float duration = 0.5f, std::function<void()> onComplete = nullptr);
    void playSlideFromBottom(float duration = 0.5f, std::function<void()> onComplete = nullptr);
    void playZoomIn(float duration = 0.5f, std::function<void()> onComplete = nullptr);
    void playZoomOut(float duration = 0.5f, std::function<void()> onComplete = nullptr);
    void playFlipHorizontal(float duration = 0.5f, std::function<void()> onComplete = nullptr);
    void playFlipVertical(float duration = 0.5f, std::function<void()> onComplete = nullptr);
    void playRotate(float duration = 0.5f, float rotations = 1.f, std::function<void()> onComplete = nullptr);
    void playBlur(float duration = 0.5f, std::function<void()> onComplete = nullptr);
    void playMosaic(float duration = 0.5f, int startSize = 4, int endSize = 64, std::function<void()> onComplete = nullptr);
    void playRadialWipe(float duration = 0.5f, std::function<void()> onComplete = nullptr);
    void playCrossFade(float duration = 0.5f, std::function<void()> onComplete = nullptr);
    void playCircleReveal(float duration = 0.5f, std::function<void()> onComplete = nullptr);
    void playShatter(float duration = 1.0f, int cols = 10, int rows = 6, std::function<void()> onComplete = nullptr);
    void playShatter(float duration, ShatterPattern pattern, int cols = 10, int rows = 6, std::function<void()> onComplete = nullptr);
    void playCurtains(float duration = 0.6f, std::function<void()> onComplete = nullptr);
    void playBlinds(float duration = 0.6f, int count = 12, std::function<void()> onComplete = nullptr);
    void playGlitchTear(float duration = 0.6f, std::function<void()> onComplete = nullptr);
    void playDiamondWipe(float duration = 0.7f, std::function<void()> onComplete = nullptr);
    void playSplitHorizontal(float duration = 0.6f, std::function<void()> onComplete = nullptr);
    void playSplitVertical(float duration = 0.6f, std::function<void()> onComplete = nullptr);
    void playTVShutdown(float duration = 0.55f, std::function<void()> onComplete = nullptr);
    void playIrisBox(float duration = 0.6f, std::function<void()> onComplete = nullptr);
    void playDissolve(float duration = 1.1f, DissolveStyle style = DissolveStyle::RunicFlux, sf::Color edgeColor = sf::Color::Transparent, std::function<void()> onComplete = nullptr);

    void registerCustom(const std::string& name,
                        std::function<void(sf::RenderWindow&, float, const TransitionData&)> renderFunc);
    void playOut(TransitionType type, float duration = 0.5f, std::function<void()> onComplete = nullptr);
    void playIn(TransitionType type, float duration = 0.5f, std::function<void()> onComplete = nullptr);
    void playCustom(const std::string& name, float duration = 0.5f, std::function<void()> onComplete = nullptr);
    void playCustom(const std::string& name, float duration, TransitionState state, std::function<void()> onComplete = nullptr);
    void playCustomOut(const std::string& name, float duration = 0.5f, std::function<void()> onComplete = nullptr);
    void playCustomIn(const std::string& name, float duration = 0.5f, std::function<void()> onComplete = nullptr);

    bool  isPlaying() const;
    bool  isIdle() const;
    void  setFreezeUpdate(bool freeze) { m_current.freezeUpdate = freeze; }
    bool  shouldFreezeUpdate() const { return m_current.active && m_current.freezeUpdate; }
    float getProgress() const;
    float getEasedProgress() const;
    const TransitionData& getData() const { return m_current; }

    // Vrai zoom caméra pour ZoomIn / ZoomOut (à appliquer à la vue de la scène avant rendu)
    float getCameraZoomFactor() const;
    void  applyCameraView(sf::RenderWindow& window, const sf::View& baseView) const;

    void setColor(const sf::Color& color);
    void setCustomParam(float param1, float param2 = 0.f);
    void setCustomIntParam(int param);
    void setHoldDuration(float seconds);
    float getHoldDuration() const;
    bool isHolding() const;

    void update(float dt);
    void render(sf::RenderWindow& window);
    void captureScreen(sf::RenderWindow& window);
    void stop();
    void reset();
};

} // namespace Effects
} // namespace win