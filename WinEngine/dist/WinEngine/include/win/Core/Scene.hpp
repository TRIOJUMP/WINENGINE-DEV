// win/Core/Scene.hpp
#pragma once
#include <SFML/Graphics.hpp>
#include <win/Effects/Transition.hpp>
#include <string>
#include <functional>

namespace win {

class SceneManager;
class InputManager;
class DebugOverlay;
class RenderWindow;

class Scene {
protected:
    SceneManager&            m_sceneManager;
    InputManager&            m_input;
    DebugOverlay&            m_debug;
    RenderWindow&            m_window;
    win::Effects::Transition m_transition;

private:
    bool  m_pendingFadeIn = false;
    float m_fadeDuration  = 0.5f;

public:
    Scene(SceneManager& sceneManager, InputManager& input,
          DebugOverlay& debug, RenderWindow& window)
        : m_sceneManager(sceneManager), m_input(input),
          m_debug(debug), m_window(window)
    {
        m_transition.init(1920, 1080);
    }

    virtual void onEnter()                        = 0;
    virtual void onExit()                         = 0;
    virtual void update(float& dt)                = 0;
    virtual void handleEvents(const sf::Event& e) = 0;
    virtual void render(sf::RenderWindow& window) = 0;
    virtual ~Scene();

    virtual void onResize(unsigned int width, unsigned int height) {}

    // =========================================================
    // ACC�S AU TRACKING DES SC�NES
    // =========================================================

    std::string getPreviousSceneName() const;
    bool cameFromScene(const std::string& sceneName) const;
    bool cameFromOverlay() const;
    bool cameFromSemiOverlay() const;
    std::string getPreviousOverlayName() const;
    std::string getPreviousSemiOverlayName() const;
    std::string getCurrentSceneName() const;
    std::string getCurrentOverlayName() const;
    std::string getCurrentSemiOverlayName() const;
    std::string getLastTransitionType() const;
    float getLastTransitionTime() const;
    bool isFirstScene() const;
    bool hasPreviousScene() const;
    bool hasOverlay() const;
    bool hasSemiOverlay() const;
    size_t getSceneHistorySize() const;
    std::string getSceneHistoryAt(size_t index) const;

    virtual void onBecomeActive() {}
    virtual void onBecomeInactive() {}
    virtual void onSceneReturn() {}

    // Transitions
    void startFadeOut(float duration = 0.5f, std::function<void()> onComplete = nullptr) {
        m_transition.playFadeOut(duration, onComplete);
    }

    void startFadeIn(float duration = 0.5f, std::function<void()> onComplete = nullptr) {
        m_transition.playFadeIn(duration, onComplete);
    }

    void startTransition(win::Effects::TransitionType type, float duration = 0.5f,
                         std::function<void()> onComplete = nullptr) {
        m_transition.play(type, duration, onComplete);
    }

    void startCustomTransition(const std::string& name, float duration = 0.5f,
                               std::function<void()> onComplete = nullptr) {
        m_transition.playCustom(name, duration, onComplete);
    }

    void startSlideFromLeft(float duration = 0.5f, std::function<void()> onComplete = nullptr) {
        m_transition.playSlideFromLeft(duration, onComplete);
    }
    void startSlideFromRight(float duration = 0.5f, std::function<void()> onComplete = nullptr) {
        m_transition.playSlideFromRight(duration, onComplete);
    }
    void startSlideFromTop(float duration = 0.5f, std::function<void()> onComplete = nullptr) {
        m_transition.playSlideFromTop(duration, onComplete);
    }
    void startSlideFromBottom(float duration = 0.5f, std::function<void()> onComplete = nullptr) {
        m_transition.playSlideFromBottom(duration, onComplete);
    }
    void startZoomIn(float duration = 0.5f, std::function<void()> onComplete = nullptr) {
        m_transition.playZoomIn(duration, onComplete);
    }
    void startZoomOut(float duration = 0.5f, std::function<void()> onComplete = nullptr) {
        m_transition.playZoomOut(duration, onComplete);
    }
    void startFlipHorizontal(float duration = 0.5f, std::function<void()> onComplete = nullptr) {
        m_transition.playFlipHorizontal(duration, onComplete);
    }
    void startFlipVertical(float duration = 0.5f, std::function<void()> onComplete = nullptr) {
        m_transition.playFlipVertical(duration, onComplete);
    }
    void startRotate(float duration = 0.5f, float rotations = 1.f, std::function<void()> onComplete = nullptr) {
        m_transition.playRotate(duration, rotations, onComplete);
    }
    void startBlur(float duration = 0.5f, std::function<void()> onComplete = nullptr) {
        m_transition.playBlur(duration, onComplete);
    }
    void startMosaic(float duration = 0.5f, int startSize = 4, int endSize = 64,
                     std::function<void()> onComplete = nullptr) {
        m_transition.playMosaic(duration, startSize, endSize, onComplete);
    }
    void startRadialWipe(float duration = 0.5f, std::function<void()> onComplete = nullptr) {
        m_transition.playRadialWipe(duration, onComplete);
    }
    void startCircleReveal(float duration = 0.5f, std::function<void()> onComplete = nullptr) {
        m_transition.playCircleReveal(duration, onComplete);
    }
    void startCrossFade(float duration = 0.5f, std::function<void()> onComplete = nullptr) {
        m_transition.playCrossFade(duration, onComplete);
    }

    void updateTransition(float dt) {
        if (m_pendingFadeIn) {
            m_pendingFadeIn = false;
            m_transition.playFadeIn(m_fadeDuration);
        }
        m_transition.update(dt);
    }

    void renderTransition(sf::RenderWindow& window) {
        m_transition.render(window);
    }

    bool isTransitionPlaying() const {
        return m_transition.isPlaying();
    }

    // --- AJOUT : arr�ter la transition en cours (pour �viter les callbacks sur sc�ne d�truite) ---
    void stopTransition() {
        m_transition.stop();
    }

    win::Effects::Transition& getTransition() {
        return m_transition;
    }

    void registerTransition(const std::string& name,
                            std::function<void(sf::RenderWindow&, float,
                                               const win::Effects::TransitionData&)> renderFunc) {
        m_transition.registerCustom(name, renderFunc);
    }

    // =========================================================
    // NAVIGATION
    // =========================================================

    void goToScene(const std::string& name,
                   win::Effects::TransitionType type = win::Effects::TransitionType::Fade,
                   float duration = 0.5f);
    void goToSceneWithFade(const std::string& name, float duration = 0.5f);
    void goToSceneWithSlide(const std::string& name,
                            win::Effects::TransitionType direction = win::Effects::TransitionType::SlideLeft,
                            float duration = 0.5f);
    void goToSceneWithZoom(const std::string& name,
                           win::Effects::TransitionType type = win::Effects::TransitionType::ZoomIn,
                           float duration = 0.5f);
    void goToSceneWithFlip(const std::string& name,
                           win::Effects::TransitionType type = win::Effects::TransitionType::FlipHorizontal,
                           float duration = 0.5f);
    void goToSceneWithCustom(const std::string& name, const std::string& transitionName,
                             float duration = 0.5f);

    void goBack(win::Effects::TransitionType type = win::Effects::TransitionType::Fade, float duration = 0.5f);
    bool canGoBack() const;

    void goToOverlay(const std::string& name,
                     win::Effects::TransitionType type = win::Effects::TransitionType::Fade,
                     float duration = 0.5f);
    void goToOverlayWithFade(const std::string& name, float duration = 0.5f);
    void goToOverlayWithSlide(const std::string& name,
                              win::Effects::TransitionType direction = win::Effects::TransitionType::SlideLeft,
                              float duration = 0.5f);
    void goToOverlayWithCustom(const std::string& name, const std::string& transitionName,
                               float duration = 0.5f);
    void closeOverlay(win::Effects::TransitionType type = win::Effects::TransitionType::Fade,
                      float duration = 0.5f);
    void closeOverlayWithFade(float duration = 0.5f);
    void closeOverlayWithSlide(win::Effects::TransitionType direction = win::Effects::TransitionType::SlideRight,
                               float duration = 0.5f);
    void closeOverlayWithCustom(const std::string& transitionName, float duration = 0.5f);

    void goToSemiOverlay(const std::string& name,
                          win::Effects::TransitionType type = win::Effects::TransitionType::Fade,
                          float duration = 0.5f);
    void goToSemiOverlayWithFade(const std::string& name, float duration = 0.5f);
    void goToSemiOverlayWithSlide(const std::string& name,
                                   win::Effects::TransitionType direction = win::Effects::TransitionType::SlideLeft,
                                   float duration = 0.5f);
    void goToSemiOverlayWithCustom(const std::string& name, const std::string& transitionName,
                                    float duration = 0.5f);
    void closeSemiOverlay(win::Effects::TransitionType type = win::Effects::TransitionType::Fade,
                          float duration = 0.5f);
    void closeSemiOverlayWithFade(float duration = 0.5f);
    void closeSemiOverlayWithSlide(win::Effects::TransitionType direction = win::Effects::TransitionType::SlideRight,
                                   float duration = 0.5f);
    void closeSemiOverlayWithCustom(const std::string& transitionName, float duration = 0.5f);
};

} // namespace win