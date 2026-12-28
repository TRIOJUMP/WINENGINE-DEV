// win/Core/TimerManager.hpp
#pragma once
#include <chrono>
#include <vector>
#include <random>
#include <cmath>
#include <functional>
#include <map>
#include <string>
#include <memory>
#include <algorithm>
#include <SFML/System/Vector2.hpp>
#include <SFML/Graphics/Sprite.hpp>
#include <SFML/Graphics/Text.hpp>
#include "win/Core/Timer.hpp"
#include "win/Animation/AnimationSystem.hpp"
#include "win/Effects/Trail.hpp"
#include "win/Effects/ParticleSystem.hpp"
#include "win/Effects/TextEffect.hpp"

namespace win {

struct AnimationData {
    win::AnimationType type = win::AnimationType::PopIn;
    float duration = 1.f;
    std::function<void(float progress, float eased)> onUpdate;
    std::function<void()> onComplete;
    std::function<float(float)> easingFunction;
    bool loop = false;
};

struct DVDBounceData {
    sf::Sprite* sprite = nullptr;
    sf::Text* text = nullptr;
    sf::Vector2f velocity;
    sf::FloatRect bounds;
    sf::Vector2f size;
    std::function<void()> onHitEdge;
    bool active = false;
};

struct OrbitData {
    sf::Sprite* sprite = nullptr;
    sf::Text* text = nullptr;
    sf::Vector2f center;
    float radius;
    float speed;
    float angle;
    bool active = false;
};

struct GravityData {
    sf::Sprite* sprite = nullptr;
    sf::Text* text = nullptr;
    sf::Vector2f velocity;
    sf::Vector2f gravity;
    sf::FloatRect bounds;
    float restitution;
    bool active = false;
};

struct SpringData {
    sf::Sprite* sprite = nullptr;
    sf::Text* text = nullptr;
    sf::Vector2f targetPos;
    sf::Vector2f velocity;
    float stiffness;
    float damping;
    bool active = false;
};

struct TrailEffectData {
    std::string trailName;
    Effects::Trail* trailSystem = nullptr;
    sf::Sprite* sprite = nullptr;
    sf::Text* text = nullptr;
    bool active = false;
};

struct BlinkData {
    sf::Sprite* sprite = nullptr;
    sf::Text* text = nullptr;
    float interval;
    float timer;
    bool visible;
    std::function<void()> onComplete;
    bool active;
};

struct WobbleData {
    sf::Sprite* sprite = nullptr;
    sf::Text* text = nullptr;
    float originalScaleX;
    float originalScaleY;
    float intensity;
    float frequency;
    float time;
    std::function<void()> onComplete;
    bool active;
};

struct TypewriterData {
    sf::Text* text = nullptr;
    std::string fullText;
    std::string currentText;
    float timePerChar;
    float timer;
    size_t index;
    std::function<void()> onComplete;
    bool active;
};

class TimerManager {
private:
    std::map<std::string, Timer> m_timer;
    float m_deltaTime = 0.f;
    float m_timeScale = 1.f;

    struct SinWaveData {
        sf::Sprite* sprite = nullptr;
        sf::Text* text = nullptr;
        sf::Vector2f originalPos;
        sf::Vector2f originalScale;
        bool horizontal = false;
        float amplitude = 0.f;
        float frequency = 1.f;
        float minScale = 1.f;
        float maxScale = 1.f;
        float maxAngle = 0.f;
        float time = 0.f;
    };
    std::map<std::string, SinWaveData> m_sinWaves;
    std::map<std::string, DVDBounceData> m_dvdBounces;
    std::map<std::string, OrbitData> m_orbits;
    std::map<std::string, GravityData> m_gravityObjects;
    std::map<std::string, SpringData> m_springs;
    std::map<std::string, float> m_rainbowProgress;
    std::map<std::string, TrailEffectData> m_trailEffects;
    std::map<std::string, BlinkData> m_blinks;
    std::map<std::string, WobbleData> m_wobbles;
    std::map<std::string, TypewriterData> m_typewriters;

    static float easeLinear(float t);
    static float easeOutQuad(float t);
    static float easeInQuad(float t);
    static float easeOutBack(float t);
    static float easeOutBounce(float t);
    static float easeOutElastic(float t);
    static float easeInOutQuad(float t);
    static float easeInOutCubic(float t);
    static float easeOutCubic(float t);
    static float easeInCubic(float t);
    static float easeInBack(float t);

    std::function<float(float)> getEasingForType(AnimationType type);

    void spriteSlideInternal(sf::Sprite& sprite, float duration,
                             float startX, float startY, float endX, float endY,
                             std::function<void()> onComplete,
                             std::function<float(float)> easingFunc);

    void textSlideInternal(sf::Text& text, float duration,
                           float startX, float startY, float endX, float endY,
                           std::function<void()> onComplete,
                           std::function<float(float)> easingFunc);

public:
    TimerManager();
    ~TimerManager();

    // GESTION DE BASE
    void add(const std::string& name, float duration, bool repeat, std::function<void()> callBack);
    Timer& getTimer(const std::string& name);
    bool exists(const std::string& name) const;
    void update(float& dt);
    void clear();
    void start(const std::string& name);
    void stop(const std::string& name);
    void pause(const std::string& name);
    void resume(const std::string& name);
    void restart(const std::string& name);
    TimerState getState(const std::string& name) const;
    bool isRunning(const std::string& name) const;
    bool isPaused(const std::string& name) const;
    bool isFinished(const std::string& name) const;
    float getElapsed(const std::string& name) const;
    float getRemaining(const std::string& name) const;
    float getProgress(const std::string& name) const;
    void setDuration(const std::string& name, float duration);
    void addTime(const std::string& name, float seconds);
    void setRemainingTime(const std::string& name, float seconds);

    // TIMERS AVANCÉS
    void addTickTimer(const std::string& name, float duration, float tickInterval,
                      std::function<void()> onTick, std::function<void()> onComplete);
    void addDelay(const std::string& name, float delay, std::function<void()> callBack);
    void addInterval(const std::string& name, float interval, std::function<void()> callBack);
    void addCountdown(const std::string& name, float duration,
                      std::function<void(float remaining)> onTick,
                      std::function<void()> onComplete);
    void addEasingTimer(const std::string& name, float duration,
                        std::function<void(float progress)> onUpdate,
                        std::function<void()> onComplete,
                        std::function<float(float)> easingFunction = nullptr);
    void addSequence(const std::string& name, const std::vector<std::pair<float, std::function<void()>>>& steps);
    void addConditionalTimer(const std::string& name, float duration,
                             std::function<bool()> condition,
                             std::function<void()> callBack);
    void addEveryFrame(const std::string& name, std::function<void(float dt)> callBack);
    void addRepeatTimer(const std::string& name, float interval, int times,
                        std::function<void(int count)> callBack);
    void addRandomTimer(const std::string& name, float minDelay, float maxDelay,
                        std::function<void()> callBack);

    // MÉTHODES D'ANIMATION
    void addAnimation(const std::string& name, const AnimationData& data);
    void addPopAnimation(const std::string& name, float duration,
                         std::function<void(float scale)> onUpdate,
                         std::function<void()> onComplete = nullptr,
                         bool isPopIn = true);
    void addSlideAnimation(const std::string& name, float duration,
                           float startX, float startY, float endX, float endY,
                           std::function<void(float x, float y)> onUpdate,
                           std::function<void()> onComplete = nullptr,
                           AnimationType type = AnimationType::SlideInLeft);
    void addFadeAnimation(const std::string& name, float duration,
                          uint8_t startAlpha, uint8_t endAlpha,
                          std::function<void(uint8_t alpha)> onUpdate,
                          std::function<void()> onComplete = nullptr,
                          bool isFadeIn = true);
    void addScaleAnimation(const std::string& name, float duration,
                           float startScale, float endScale,
                           std::function<void(float scale)> onUpdate,
                           std::function<void()> onComplete = nullptr,
                           AnimationType type = AnimationType::ScaleIn);
    void addRotateAnimation(const std::string& name, float duration,
                            float startAngle, float endAngle,
                            std::function<void(float angle)> onUpdate,
                            std::function<void()> onComplete = nullptr,
                            AnimationType type = AnimationType::RotateIn);
    void addShakeAnimation(const std::string& name, float duration,
                           float intensity,
                           std::function<void(float offsetX, float offsetY)> onUpdate,
                           std::function<void()> onComplete = nullptr);
    void addSequenceAnimation(const std::string& name,
                              const std::vector<AnimationData>& sequence);

    // MÉTHODES SIMPLIFIÉES
    void after(float seconds, std::function<void()> callback);
    void every(float seconds, std::function<void()> callback);
    void repeat(int times, float seconds, std::function<void(int count)> callback);
    void animate(const std::string& name, AnimationType type, float duration,
                 std::function<void(float value)> onUpdate,
                 std::function<void()> onComplete = nullptr);

    // =========================================================
    // ANIMATIONS SPRITE
    // =========================================================
    void spritePopIn(sf::Sprite& sprite, float duration, std::function<void()> onComplete = nullptr);
    void spritePopOut(sf::Sprite& sprite, float duration, std::function<void()> onComplete = nullptr);
    void spriteFadeIn(sf::Sprite& sprite, float duration, std::function<void()> onComplete = nullptr);
    void spriteFadeOut(sf::Sprite& sprite, float duration, std::function<void()> onComplete = nullptr);
    void spriteScaleIn(sf::Sprite& sprite, float duration, std::function<void()> onComplete = nullptr);
    void spriteScaleOut(sf::Sprite& sprite, float duration, std::function<void()> onComplete = nullptr);
    void spriteShake(sf::Sprite& sprite, float duration, float intensity, std::function<void()> onComplete = nullptr);
    void spritePulse(sf::Sprite& sprite, float duration, float minScale, float maxScale);
    void spriteFlash(sf::Sprite& sprite, std::function<void()> onComplete = nullptr);

    void spriteSlideLeft(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
    void spriteSlideRight(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
    void spriteSlideUp(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);
    void spriteSlideDown(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);

    void spriteSlideLeftBounce(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
    void spriteSlideRightBounce(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
    void spriteSlideUpBounce(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);
    void spriteSlideDownBounce(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);

    void spriteSlideLeftElastic(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
    void spriteSlideRightElastic(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
    void spriteSlideUpElastic(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);
    void spriteSlideDownElastic(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);

    void spriteSlideLeftBack(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
    void spriteSlideRightBack(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
    void spriteSlideUpBack(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);
    void spriteSlideDownBack(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);

    // =========================================================
    // ANIMATIONS TEXT (copie des effets sprite)
    // =========================================================
    void textPopIn(sf::Text& text, float duration, std::function<void()> onComplete = nullptr);
    void textPopOut(sf::Text& text, float duration, std::function<void()> onComplete = nullptr);
    void textFadeIn(sf::Text& text, float duration, std::function<void()> onComplete = nullptr);
    void textFadeOut(sf::Text& text, float duration, std::function<void()> onComplete = nullptr);
    void textScaleIn(sf::Text& text, float duration, std::function<void()> onComplete = nullptr);
    void textScaleOut(sf::Text& text, float duration, std::function<void()> onComplete = nullptr);
    void textShake(sf::Text& text, float duration, float intensity, std::function<void()> onComplete = nullptr);
    void textPulse(sf::Text& text, float duration, float minScale, float maxScale);
    void textFlash(sf::Text& text, std::function<void()> onComplete = nullptr);

    void textSlideLeft(sf::Text& text, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
    void textSlideRight(sf::Text& text, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
    void textSlideUp(sf::Text& text, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);
    void textSlideDown(sf::Text& text, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);

    void textSlideLeftBounce(sf::Text& text, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
    void textSlideRightBounce(sf::Text& text, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
    void textSlideUpBounce(sf::Text& text, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);
    void textSlideDownBounce(sf::Text& text, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);

    void textSlideLeftElastic(sf::Text& text, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
    void textSlideRightElastic(sf::Text& text, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
    void textSlideUpElastic(sf::Text& text, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);
    void textSlideDownElastic(sf::Text& text, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);

    // =========================================================
    // EFFETS SINUSOÏDAUX
    // =========================================================
    void spriteSinWave(sf::Sprite& sprite, float amplitude, float frequency, bool horizontal = false);
    void spriteSinWaveStop(sf::Sprite& sprite);
    void spriteSinBreath(sf::Sprite& sprite, float minScale, float maxScale, float frequency);
    void spriteSinBreathStop(sf::Sprite& sprite);
    void spriteSinSwing(sf::Sprite& sprite, float maxAngle, float frequency);
    void spriteSinSwingStop(sf::Sprite& sprite);

    void textSinWave(sf::Text& text, float amplitude, float frequency, bool horizontal = false);
    void textSinWaveStop(sf::Text& text);
    void textSinBreath(sf::Text& text, float minScale, float maxScale, float frequency);
    void textSinBreathStop(sf::Text& text);
    void textSinSwing(sf::Text& text, float maxAngle, float frequency);
    void textSinSwingStop(sf::Text& text);

    // =========================================================
    // NOUVEAUX EFFETS DE SCALE
    // =========================================================
    void scaleIn(sf::Sprite& sprite, float duration, float targetScale = 1.f, std::function<void()> onComplete = nullptr);
    void scaleIn(sf::Text& text, float duration, float targetScale = 1.f, std::function<void()> onComplete = nullptr);
    void scaleOut(sf::Sprite& sprite, float duration, std::function<void()> onComplete = nullptr);
    void scaleOut(sf::Text& text, float duration, std::function<void()> onComplete = nullptr);
    void scalePulse(sf::Sprite& sprite, float duration, float minScale = 0.8f, float maxScale = 1.2f, std::function<void()> onComplete = nullptr);
    void scalePulse(sf::Text& text, float duration, float minScale = 0.8f, float maxScale = 1.2f, std::function<void()> onComplete = nullptr);
    void scaleBounce(sf::Sprite& sprite, float duration, float targetScale = 1.f, std::function<void()> onComplete = nullptr);
    void scaleBounce(sf::Text& text, float duration, float targetScale = 1.f, std::function<void()> onComplete = nullptr);
    void scaleElastic(sf::Sprite& sprite, float duration, float targetScale = 1.f, std::function<void()> onComplete = nullptr);
    void scaleElastic(sf::Text& text, float duration, float targetScale = 1.f, std::function<void()> onComplete = nullptr);
    void scaleCustom(sf::Sprite& sprite, float duration, float startScale, float endScale,
                     std::function<float(float)> easingFunction, std::function<void()> onComplete = nullptr);
    void scaleCustom(sf::Text& text, float duration, float startScale, float endScale,
                     std::function<float(float)> easingFunction, std::function<void()> onComplete = nullptr);

    // =========================================================
    // DVD BOUNCE EFFECT
    // =========================================================
    void startDVDBounce(sf::Sprite& sprite, const sf::FloatRect& bounds, const sf::Vector2f& startVelocity, std::function<void()> onHitEdge = nullptr);
    void startDVDBounce(sf::Text& text, const sf::FloatRect& bounds, const sf::Vector2f& startVelocity, std::function<void()> onHitEdge = nullptr);
    void stopDVDBounce(const std::string& id);
    void setDVDBounceVelocity(const std::string& id, const sf::Vector2f& velocity);

    // ORBIT EFFECT
    void startOrbit(sf::Sprite& sprite, const sf::Vector2f& center, float radius, float speed, float startAngle = 0.f);
    void startOrbit(sf::Text& text, const sf::Vector2f& center, float radius, float speed, float startAngle = 0.f);
    void stopOrbit(const std::string& id);

    // GRAVITY EFFECT
    void startGravity(sf::Sprite& sprite, const sf::Vector2f& gravity, const sf::Vector2f& startVelocity, const sf::FloatRect& bounds, float restitution = 0.7f);
    void startGravity(sf::Text& text, const sf::Vector2f& gravity, const sf::Vector2f& startVelocity, const sf::FloatRect& bounds, float restitution = 0.7f);
    void stopGravity(const std::string& id);

    // SPRING EFFECT
    void startSpring(sf::Sprite& sprite, const sf::Vector2f& targetPos, float stiffness = 5.f, float damping = 2.f);
    void startSpring(sf::Text& text, const sf::Vector2f& targetPos, float stiffness = 5.f, float damping = 2.f);
    void stopSpring(const std::string& id);

    // RAINBOW EFFECT
    void startRainbow(sf::Sprite& sprite, float duration, float speed = 1.f);
    void startRainbow(sf::Text& text, float duration, float speed = 1.f);
    void stopRainbow(const std::string& id);

    // BLINK EFFECT
    void startBlink(sf::Sprite& sprite, float duration, float interval = 0.2f, std::function<void()> onComplete = nullptr);
    void startBlink(sf::Text& text, float duration, float interval = 0.2f, std::function<void()> onComplete = nullptr);
    void stopBlink(const std::string& id);

    // FLIP EFFECT
    void flipHorizontal(sf::Sprite& sprite, float duration, std::function<void()> onComplete = nullptr);
    void flipHorizontal(sf::Text& text, float duration, std::function<void()> onComplete = nullptr);
    void flipVertical(sf::Sprite& sprite, float duration, std::function<void()> onComplete = nullptr);
    void flipVertical(sf::Text& text, float duration, std::function<void()> onComplete = nullptr);

    // WOBBLE EFFECT
    void startWobble(sf::Sprite& sprite, float duration, float intensity = 0.1f, float frequency = 10.f, std::function<void()> onComplete = nullptr);
    void startWobble(sf::Text& text, float duration, float intensity = 0.1f, float frequency = 10.f, std::function<void()> onComplete = nullptr);
    void stopWobble(const std::string& id);

    // TYPEWRITER EFFECT
    void startTypewriter(sf::Text& text, const std::string& finalText, float timePerChar = 0.05f, std::function<void()> onComplete = nullptr);
    void startTypewriter(sf::Text& text, float timePerChar = 0.05f, std::function<void()> onComplete = nullptr);
    void stopTypewriter(const std::string& id);
    void setTypewriterText(const std::string& id, const std::string& text);

    // TRAIL EFFECT
    void startSpriteTrail(sf::Sprite& sprite, Effects::Trail& trailSystem, const std::string& trailName, float updateInterval = 0.05f);
    void startTextTrail(sf::Text& text, Effects::Trail& trailSystem, const std::string& trailName, float updateInterval = 0.05f);
    void stopTrail(const std::string& id);

    // =========================================================
    // ANIMATIONS TEXT AVEC TEXT EFFECT
    // =========================================================
    void startTextTypewriter(Effects::TextEffect& textEffect, const std::string& textName, float timePerChar = 0.05f, std::function<void()> onComplete = nullptr);
    void stopTextTypewriter(const std::string& textEffectName, const std::string& textName);
    void startTextWave(Effects::TextEffect& textEffect, const std::string& textName, float speed = 1.f, std::function<void()> onComplete = nullptr);
    void stopTextWave(const std::string& textEffectName, const std::string& textName);
    void startTextShake(Effects::TextEffect& textEffect, const std::string& textName, float intensity = 1.f, float duration = 1.f, std::function<void()> onComplete = nullptr);
    void stopTextShake(const std::string& textEffectName, const std::string& textName);
    void startTextRainbow(Effects::TextEffect& textEffect, const std::string& textName, float speed = 1.f, float duration = 1.f, std::function<void()> onComplete = nullptr);
    void stopTextRainbow(const std::string& textEffectName, const std::string& textName);
    void startTextFadeIn(Effects::TextEffect& textEffect, const std::string& textName, float duration = 1.f, std::function<void()> onComplete = nullptr);
    void stopTextFadeIn(const std::string& textEffectName, const std::string& textName);
    void startTextFadeOut(Effects::TextEffect& textEffect, const std::string& textName, float duration = 1.f, std::function<void()> onComplete = nullptr);
    void stopTextFadeOut(const std::string& textEffectName, const std::string& textName);
    void startTextBounce(Effects::TextEffect& textEffect, const std::string& textName, float speed = 1.f, std::function<void()> onComplete = nullptr);
    void stopTextBounce(const std::string& textEffectName, const std::string& textName);
    void startTextGlitch(Effects::TextEffect& textEffect, const std::string& textName, float intensity = 0.1f, float duration = 1.f, std::function<void()> onComplete = nullptr);
    void stopTextGlitch(const std::string& textEffectName, const std::string& textName);
    void startTextNeon(Effects::TextEffect& textEffect, const std::string& textName, const sf::Color& color = sf::Color::Cyan, float pulseSpeed = 2.f, float duration = 1.f, std::function<void()> onComplete = nullptr);
    void stopTextNeon(const std::string& textEffectName, const std::string& textName);
    void startTextGradient(Effects::TextEffect& textEffect, const std::string& textName, const sf::Color& startColor, const sf::Color& endColor, bool horizontal = true, float duration = 1.f, std::function<void()> onComplete = nullptr);
    void stopTextGradient(const std::string& textEffectName, const std::string& textName);
    void startTextPopUp(Effects::TextEffect& textEffect, const std::string& textName, float duration = 0.2f, float startScale = 1.5f, std::function<void()> onComplete = nullptr);
    void stopTextPopUp(const std::string& textEffectName, const std::string& textName);
    void restoreTextNormal(Effects::TextEffect& textEffect, const std::string& textName);

    // =========================================================
    // SLOW TIME / FAST MOTION
    // =========================================================
    void setTimeScale(float scale);
    float getTimeScale() const;
    void spriteSlowTime(sf::Sprite& sprite, float timeScale, float duration, std::function<void()> onComplete = nullptr);
    void spriteFastMotion(sf::Sprite& sprite, float timeScale, float duration, std::function<void()> onComplete = nullptr);
    void spriteTimeStop(sf::Sprite& sprite, float duration, std::function<void()> onComplete = nullptr);
    void spriteTimeResume(sf::Sprite& sprite);
    void windowSlowTime(float timeScale, float duration, std::function<void()> onComplete = nullptr);
    void windowFastMotion(float timeScale, float duration, std::function<void()> onComplete = nullptr);
    void windowTimeResume();

    // =========================================================
    // DEBUG
    // =========================================================
    float getDeltaTime() const { return m_deltaTime; }
    size_t getTimerCount() const { return m_timer.size(); }
    std::vector<std::string> getTimerNames() const;
    void printTimers() const;
    void stopAllAnimations();
};

} // namespace win
