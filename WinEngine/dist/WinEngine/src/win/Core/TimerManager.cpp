// win/Core/TimerManager.cpp - COMPLET
#include "win/Core/TimerManager.hpp"
#include <cmath>
#include <random>
#include <iostream>
#include <algorithm>
#include <stdexcept>

namespace win {

// Système pour avoir des IDs uniques
static uint64_t g_globalTimerId = 0;
static std::string getUniqueId(const std::string& prefix) {
    return prefix + "_" + std::to_string(++g_globalTimerId);
}

// =========================================================
// FONCTIONS D'EASING
// =========================================================

float TimerManager::easeLinear(float t) { return t; }
float TimerManager::easeOutQuad(float t) { return t * (2 - t); }
float TimerManager::easeInQuad(float t) { return t * t; }
float TimerManager::easeInOutQuad(float t) { return t < 0.5f ? 2 * t * t : 1 - pow(-2 * t + 2, 2) / 2; }
float TimerManager::easeInOutCubic(float t) { return t < 0.5f ? 4 * t * t * t : 1 - pow(-2 * t + 2, 3) / 2; }
float TimerManager::easeOutCubic(float t) { return 1 - pow(1 - t, 3); }
float TimerManager::easeInCubic(float t) { return t * t * t; }
float TimerManager::easeInBack(float t) {
    float c1 = 1.70158f;
    float c3 = c1 + 1;
    return c3 * t * t * t - c1 * t * t;
}
float TimerManager::easeOutBack(float t) {
    float c1 = 1.70158f;
    float c3 = c1 + 1;
    return 1 + c3 * pow(t - 1, 3) + c1 * pow(t - 1, 2);
}
float TimerManager::easeOutBounce(float t) {
    if (t < 1 / 2.75f) return 7.5625f * t * t;
    if (t < 2 / 2.75f) { t -= 1.5f / 2.75f; return 7.5625f * t * t + 0.75f; }
    if (t < 2.5f / 2.75f) { t -= 2.25f / 2.75f; return 7.5625f * t * t + 0.9375f; }
    t -= 2.625f / 2.75f;
    return 7.5625f * t * t + 0.984375f;
}
float TimerManager::easeOutElastic(float t) {
    if (t == 0 || t == 1) return t;
    return pow(2, -10 * t) * sin((t - 0.075f) * (2 * 3.14159f) / 0.3f) + 1;
}

std::function<float(float)> TimerManager::getEasingForType(AnimationType type) {
    switch (type) {
        case AnimationType::PopIn: return easeOutBack;
        case AnimationType::PopOut: return easeOutBack;
        case AnimationType::Bounce: return easeOutBounce;
        case AnimationType::Elastic: return easeOutElastic;
        case AnimationType::ScaleIn: return easeOutQuad;
        case AnimationType::ScaleOut: return easeInQuad;
        case AnimationType::FadeIn: return easeOutQuad;
        case AnimationType::FadeOut: return easeInQuad;
        case AnimationType::SlideInLeft: return easeOutQuad;
        case AnimationType::SlideInRight: return easeOutQuad;
        case AnimationType::SlideInTop: return easeOutQuad;
        case AnimationType::SlideInBottom: return easeOutQuad;
        case AnimationType::SlideOutLeft: return easeInQuad;
        case AnimationType::SlideOutRight: return easeInQuad;
        case AnimationType::SlideOutTop: return easeInQuad;
        case AnimationType::SlideOutBottom: return easeInQuad;
        default: return easeOutQuad;
    }
}

// =========================================================
// GESTION DE BASE
// =========================================================

TimerManager::TimerManager() {}

TimerManager::~TimerManager() { clear(); }

void TimerManager::add(const std::string& name, float duration, bool repeat, std::function<void()> callBack) {
    Timer t;
    t.duration = duration;
    t.repeat = repeat;
    t.state = TimerState::Running;
    t.callBack = std::move(callBack);
    m_timer[name] = std::move(t);
}

Timer& TimerManager::getTimer(const std::string& name) {
    return m_timer[name];
}

bool TimerManager::exists(const std::string& name) const {
    return m_timer.find(name) != m_timer.end();
}

void TimerManager::update(float& dt) {
    m_deltaTime = dt * m_timeScale;

    std::vector<std::string> keys;
    for (const auto& pair : m_timer) {
        keys.push_back(pair.first);
    }

    for (const auto& key : keys) {
        if (m_timer.find(key) == m_timer.end()) continue;

        auto& timer = m_timer[key];
        if (timer.state != TimerState::Paused && timer.state != TimerState::Stopped) {
            timer.elapsed += m_deltaTime;
        }

        if (timer.state == TimerState::Running && timer.elapsed >= timer.duration) {
            auto callback = timer.callBack;
            bool repeat = timer.repeat;

            if (repeat) {
                if (timer.duration <= 0.f) timer.elapsed = 0.f;
                else timer.elapsed -= timer.duration;
                if (callback) callback();
            } else {
                timer.state = TimerState::Finished;
                if (callback) callback();
                if (m_timer.find(key) != m_timer.end() && m_timer[key].state == TimerState::Finished) {
                    m_timer.erase(key);
                }
            }
        }
    }
}

void TimerManager::clear() { m_timer.clear(); m_timeScale = 1.f; }
void TimerManager::start(const std::string& name) { if (exists(name)) m_timer[name].state = TimerState::Running; }
void TimerManager::stop(const std::string& name) { if (exists(name)) m_timer.erase(name); }
void TimerManager::pause(const std::string& name) { if (exists(name) && m_timer[name].state == TimerState::Running) m_timer[name].state = TimerState::Paused; }
void TimerManager::resume(const std::string& name) { if (exists(name) && m_timer[name].state == TimerState::Paused) m_timer[name].state = TimerState::Running; }
void TimerManager::restart(const std::string& name) { if (exists(name)) { m_timer[name].elapsed = 0.f; m_timer[name].state = TimerState::Running; } }
TimerState TimerManager::getState(const std::string& name) const { return exists(name) ? m_timer.at(name).state : TimerState::Stopped; }
bool TimerManager::isRunning(const std::string& name) const { return getState(name) == TimerState::Running; }
bool TimerManager::isPaused(const std::string& name) const { return getState(name) == TimerState::Paused; }
bool TimerManager::isFinished(const std::string& name) const { return getState(name) == TimerState::Finished; }
float TimerManager::getElapsed(const std::string& name) const { return exists(name) ? m_timer.at(name).elapsed : 0.f; }
float TimerManager::getRemaining(const std::string& name) const { return exists(name) ? m_timer.at(name).duration - m_timer.at(name).elapsed : 0.f; }
float TimerManager::getProgress(const std::string& name) const { return exists(name) ? std::min(1.f, m_timer.at(name).elapsed / m_timer.at(name).duration) : 0.f; }
void TimerManager::setDuration(const std::string& name, float duration) { if (exists(name)) m_timer[name].duration = duration; }
void TimerManager::addTime(const std::string& name, float seconds) { if (exists(name)) m_timer[name].elapsed = std::max(0.f, m_timer[name].elapsed - seconds); }
void TimerManager::setRemainingTime(const std::string& name, float seconds) { if (exists(name)) m_timer[name].elapsed = std::max(0.f, m_timer[name].duration - seconds); }

// =========================================================
// TIMERS AVANCÉS
// =========================================================

void TimerManager::addEveryFrame(const std::string& name, std::function<void(float dt)> callBack) {
    add(name, 0.f, true, [this, callBack]() { if (callBack) callBack(m_deltaTime); });
}

void TimerManager::addTickTimer(const std::string& name, float duration, float tickInterval,
                                std::function<void()> onTick, std::function<void()> onComplete) {
    if (!std::isfinite(tickInterval) || tickInterval <= 0.f) {
        throw std::invalid_argument("Tick timer interval must be finite and positive");
    }

    auto elapsed = std::make_shared<float>(0.f);
    auto nextTick = std::make_shared<float>(tickInterval);
    auto completed = std::make_shared<bool>(false);

    addEveryFrame(name, [this, duration, tickInterval, onTick, onComplete, elapsed, nextTick, completed, name](float dt) {
        if (*completed) return;
        *elapsed += dt;
        while (*elapsed >= *nextTick) {
            *nextTick += tickInterval;
            if (onTick) onTick();
        }
        if (*elapsed >= duration) {
            *completed = true;
            stop(name);
            if (onComplete) onComplete();
        }
    });
}

void TimerManager::addDelay(const std::string& name, float delay, std::function<void()> callBack) {
    add(name, delay, false, callBack);
}

void TimerManager::addInterval(const std::string& name, float interval, std::function<void()> callBack) {
    add(name, interval, true, callBack);
}

void TimerManager::addCountdown(const std::string& name, float duration,
                                std::function<void(float remaining)> onTick,
                                std::function<void()> onComplete) {
    auto elapsed = std::make_shared<float>(0.f);
    auto nextTick = std::make_shared<float>(0.1f);
    auto completed = std::make_shared<bool>(false);

    addEveryFrame(name, [this, duration, onTick, onComplete, elapsed, nextTick, completed, name](float dt) {
        if (*completed) return;
        *elapsed += dt;
        while (*elapsed >= *nextTick) {
            *nextTick += 0.1f;
            if (onTick) onTick(std::max(0.f, duration - *elapsed));
        }
        if (*elapsed >= duration) {
            *completed = true;
            stop(name);
            if (onComplete) onComplete();
        }
    });
}

void TimerManager::addEasingTimer(const std::string& name, float duration,
                                  std::function<void(float progress)> onUpdate,
                                  std::function<void()> onComplete,
                                  std::function<float(float)> easingFunction) {
    if (!easingFunction) easingFunction = easeLinear;
    auto elapsed = std::make_shared<float>(0.f);
    auto completed = std::make_shared<bool>(false);

    addEveryFrame(name, [this, duration, onUpdate, onComplete, easingFunction, elapsed, completed, name](float dt) {
        if (*completed) return;
        *elapsed += dt;
        float progress = duration > 0.f ? std::min(1.f, *elapsed / duration) : 1.f;
        float eased = easingFunction(progress);

        if (onUpdate) onUpdate(eased);

        if (progress >= 1.f) {
            *completed = true;
            stop(name);
            if (onComplete) onComplete();
        }
    });
}

void TimerManager::addSequence(const std::string& name, const std::vector<std::pair<float, std::function<void()>>>& steps) {
    float accumulatedTime = 0.f;
    for (size_t i = 0; i < steps.size(); i++) {
        std::string stepName = name + "_step_" + std::to_string(i);
        float delay = steps[i].first;
        accumulatedTime += delay;
        add(stepName, accumulatedTime, false, steps[i].second);
    }
}

void TimerManager::addConditionalTimer(const std::string& name, float duration,
                                       std::function<bool()> condition,
                                       std::function<void()> callBack) {
    add(name, duration, false, [this, name, condition, callBack]() {
        if (condition && condition()) {
            if (callBack) callBack();
        } else {
            restart(name);
        }
    });
}

void TimerManager::addRepeatTimer(const std::string& name, float interval, int times,
                                  std::function<void(int count)> callBack) {
    auto countPtr = std::make_shared<int>(0);
    add(name, interval, true, [this, name, times, callBack, countPtr]() {
        (*countPtr)++;
        if (callBack) callBack(*countPtr);
        if (*countPtr >= times) stop(name);
    });
}

void TimerManager::addRandomTimer(const std::string& name, float minDelay, float maxDelay,
                                  std::function<void()> callBack) {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    std::uniform_real_distribution<float> dist(minDelay, maxDelay);
    add(name, dist(gen), false, callBack);
}

// =========================================================
// MÉTHODES D'ANIMATION
// =========================================================

void TimerManager::addAnimation(const std::string& name, const AnimationData& data) {
    std::function<float(float)> easing = data.easingFunction;
    if (!easing) easing = getEasingForType(data.type);

    auto elapsed = std::make_shared<float>(0.f);
    auto completed = std::make_shared<bool>(false);

    addEveryFrame(name, [this, data, easing, elapsed, completed, name](float dt) {
        if (*completed) return;
        *elapsed += dt;
        float progress = data.duration > 0.f ? std::min(1.f, *elapsed / data.duration) : 1.f;
        float eased = easing(progress);

        if (data.onUpdate) data.onUpdate(progress, eased);

        if (progress >= 1.f) {
            if (data.loop) {
                *elapsed -= data.duration;
                if (*elapsed < 0.f) *elapsed = 0.f;
            } else {
                *completed = true;
                auto onComplete = data.onComplete;
                stop(name);
                if (onComplete) onComplete();
            }
        }
    });
}

void TimerManager::addPopAnimation(const std::string& name, float duration,
                                   std::function<void(float scale)> onUpdate,
                                   std::function<void()> onComplete, bool isPopIn) {
    AnimationData data;
    data.type = isPopIn ? AnimationType::PopIn : AnimationType::PopOut;
    data.duration = duration;
    data.onComplete = onComplete;
    data.easingFunction = isPopIn ? easeOutBack : easeInQuad;

    if (isPopIn) {
        data.onUpdate = [onUpdate](float progress, float eased) {
            float scale = 0.1f + eased * 0.9f;
            if (onUpdate) onUpdate(scale);
        };
    } else {
        data.onUpdate = [onUpdate](float progress, float eased) {
            float scale = std::max(0.f, 1.0f - eased);
            if (scale < 0.01f) scale = 0.0f;
            if (onUpdate) onUpdate(scale);
        };
    }
    addAnimation(name, data);
}

void TimerManager::addSlideAnimation(const std::string& name, float duration,
                                     float startX, float startY, float endX, float endY,
                                     std::function<void(float x, float y)> onUpdate,
                                     std::function<void()> onComplete, AnimationType type) {
    AnimationData data;
    data.type = type;
    data.duration = duration;
    data.onComplete = onComplete;
    data.easingFunction = getEasingForType(type);
    data.onUpdate = [onUpdate, startX, startY, endX, endY](float progress, float eased) {
        float x = startX + (endX - startX) * eased;
        float y = startY + (endY - startY) * eased;
        if (onUpdate) onUpdate(x, y);
    };
    addAnimation(name, data);
}

void TimerManager::addFadeAnimation(const std::string& name, float duration,
                                    uint8_t startAlpha, uint8_t endAlpha,
                                    std::function<void(uint8_t alpha)> onUpdate,
                                    std::function<void()> onComplete, bool isFadeIn) {
    AnimationData data;
    data.type = isFadeIn ? AnimationType::FadeIn : AnimationType::FadeOut;
    data.duration = duration;
    data.onComplete = onComplete;
    data.easingFunction = isFadeIn ? easeOutQuad : easeInQuad;
    data.onUpdate = [onUpdate, startAlpha, endAlpha](float progress, float eased) {
        uint8_t alpha = (uint8_t)(startAlpha + (endAlpha - startAlpha) * eased);
        if (onUpdate) onUpdate(alpha);
    };
    addAnimation(name, data);
}

void TimerManager::addScaleAnimation(const std::string& name, float duration,
                                     float startScale, float endScale,
                                     std::function<void(float scale)> onUpdate,
                                     std::function<void()> onComplete, AnimationType type) {
    AnimationData data;
    data.type = type;
    data.duration = duration;
    data.onComplete = onComplete;
    if (type == AnimationType::ScalePulse) data.loop = true;
    switch (type) {
        case AnimationType::ScaleIn: data.easingFunction = easeOutQuad; break;
        case AnimationType::ScaleOut: data.easingFunction = easeInQuad; break;
        case AnimationType::ScalePulse: data.easingFunction = easeInOutQuad; break;
        default: data.easingFunction = easeLinear; break;
    }
    data.onUpdate = [onUpdate, startScale, endScale](float progress, float eased) {
        float scale = startScale + (endScale - startScale) * eased;
        if (onUpdate) onUpdate(scale);
    };
    addAnimation(name, data);
}

void TimerManager::addRotateAnimation(const std::string& name, float duration,
                                      float startAngle, float endAngle,
                                      std::function<void(float angle)> onUpdate,
                                      std::function<void()> onComplete, AnimationType type) {
    AnimationData data;
    data.type = type;
    data.duration = duration;
    data.onComplete = onComplete;
    if (type == AnimationType::Spin) data.loop = true;
    data.easingFunction = (type == AnimationType::Spin) ? easeLinear : easeOutQuad;
    data.onUpdate = [onUpdate, startAngle, endAngle](float progress, float eased) {
        float angle = startAngle + (endAngle - startAngle) * eased;
        if (onUpdate) onUpdate(angle);
    };
    addAnimation(name, data);
}

void TimerManager::addShakeAnimation(const std::string& name, float duration,
                                     float intensity,
                                     std::function<void(float offsetX, float offsetY)> onUpdate,
                                     std::function<void()> onComplete) {
    AnimationData data;
    data.type = AnimationType::Shake;
    data.duration = duration;
    data.onComplete = onComplete;
    data.easingFunction = easeLinear;
    static std::random_device rd;
    static std::mt19937 gen(rd());
    data.onUpdate = [onUpdate, intensity](float progress, float eased) {
        (void)eased;
        float remaining = 1.f - progress;
        float currentIntensity = intensity * remaining;
        std::uniform_real_distribution<float> dist(-currentIntensity, currentIntensity);
        float offsetX = dist(gen);
        float offsetY = dist(gen);
        if (onUpdate) onUpdate(offsetX, offsetY);
    };
    addAnimation(name, data);
}

void TimerManager::addSequenceAnimation(const std::string& name,
                                        const std::vector<AnimationData>& sequence) {
    if (sequence.empty()) return;

    auto currentIndex = std::make_shared<size_t>(0);
    auto seqCopy = sequence;

    std::function<void()> playNext;
    auto playNextPtr = std::make_shared<std::function<void()>>();

    *playNextPtr = [this, name, currentIndex, seqCopy, playNextPtr]() {
        if (*currentIndex >= seqCopy.size()) return;

        AnimationData anim = seqCopy[*currentIndex];
        (*currentIndex)++;

        auto originalOnComplete = anim.onComplete;
        anim.onComplete = [originalOnComplete, playNextPtr]() {
            if (originalOnComplete) originalOnComplete();
            (*playNextPtr)();
        };

        addAnimation(name + "_seq_" + std::to_string(*currentIndex), anim);
    };

    (*playNextPtr)();
}

// =========================================================
// MÉTHODES SIMPLIFIÉES
// =========================================================

void TimerManager::after(float seconds, std::function<void()> callback) {
    addDelay(getUniqueId("after"), seconds, callback);
}

void TimerManager::every(float seconds, std::function<void()> callback) {
    addInterval(getUniqueId("every"), seconds, callback);
}

void TimerManager::repeat(int times, float seconds, std::function<void(int count)> callback) {
    addRepeatTimer(getUniqueId("repeat"), seconds, times, callback);
}

void TimerManager::animate(const std::string& name, AnimationType type, float duration,
                           std::function<void(float value)> onUpdate,
                           std::function<void()> onComplete) {
    float start = 0.f, end = 1.f;
    std::function<float(float)> easing = easeOutQuad;

    switch (type) {
        case AnimationType::PopIn:    start = 0.f; end = 1.f; easing = easeOutBack; break;
        case AnimationType::PopOut:   start = 1.f; end = 0.f; easing = easeOutBack; break;
        case AnimationType::FadeIn:   start = 0.f; end = 1.f; easing = easeOutQuad; break;
        case AnimationType::FadeOut:  start = 1.f; end = 0.f; easing = easeInQuad; break;
        case AnimationType::ScaleIn:  start = 0.f; end = 1.f; easing = easeOutQuad; break;
        case AnimationType::ScaleOut: start = 1.f; end = 0.f; easing = easeInQuad; break;
        default: break;
    }

    addEasingTimer(name, duration,
        [onUpdate, start, end](float progress) {
            float value = start + (end - start) * progress;
            if (onUpdate) onUpdate(value);
        },
        onComplete, easing);
}

// =========================================================
// FONCTIONS INTERNES POUR LES SLIDES
// =========================================================

void TimerManager::spriteSlideInternal(sf::Sprite& sprite, float duration,
                                        float startX, float startY, float endX, float endY,
                                        std::function<void()> onComplete,
                                        std::function<float(float)> easingFunc) {
    sprite.setPosition({startX, startY});
    auto elapsed = std::make_shared<float>(0.f);
    auto completed = std::make_shared<bool>(false);
    std::string animName = getUniqueId("sprite_slide");

    addEveryFrame(animName, [&sprite, startX, startY, endX, endY, duration, elapsed, completed, onComplete, easingFunc, this, animName](float dt) {
        if (*completed) return;
        *elapsed += dt;
        float progress = duration > 0.f ? std::min(1.f, *elapsed / duration) : 1.f;
        float eased = easingFunc(progress);
        float x = startX + (endX - startX) * eased;
        float y = startY + (endY - startY) * eased;
        sprite.setPosition({x, y});
        if (progress >= 1.f) {
            *completed = true;
            sprite.setPosition({endX, endY});
            stop(animName);
            if (onComplete) onComplete();
        }
    });
}

void TimerManager::textSlideInternal(sf::Text& text, float duration,
                                      float startX, float startY, float endX, float endY,
                                      std::function<void()> onComplete,
                                      std::function<float(float)> easingFunc) {
    text.setPosition({startX, startY});
    auto elapsed = std::make_shared<float>(0.f);
    auto completed = std::make_shared<bool>(false);
    std::string animName = getUniqueId("text_slide");

    addEveryFrame(animName, [&text, startX, startY, endX, endY, duration, elapsed, completed, onComplete, easingFunc, this, animName](float dt) {
        if (*completed) return;
        *elapsed += dt;
        float progress = duration > 0.f ? std::min(1.f, *elapsed / duration) : 1.f;
        float eased = easingFunc(progress);
        float x = startX + (endX - startX) * eased;
        float y = startY + (endY - startY) * eased;
        text.setPosition({x, y});
        if (progress >= 1.f) {
            *completed = true;
            text.setPosition({endX, endY});
            stop(animName);
            if (onComplete) onComplete();
        }
    });
}

// =========================================================
// ANIMATIONS SPRITE - SLIDES
// =========================================================

void TimerManager::spriteSlideLeft(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete) {
    float startY = sprite.getPosition().y;
    spriteSlideInternal(sprite, duration, startX, startY, endX, startY, onComplete, easeOutQuad);
}
void TimerManager::spriteSlideRight(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete) {
    float startY = sprite.getPosition().y;
    spriteSlideInternal(sprite, duration, startX, startY, endX, startY, onComplete, easeOutQuad);
}
void TimerManager::spriteSlideUp(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete) {
    float startX = sprite.getPosition().x;
    spriteSlideInternal(sprite, duration, startX, startY, startX, endY, onComplete, easeOutQuad);
}
void TimerManager::spriteSlideDown(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete) {
    float startX = sprite.getPosition().x;
    spriteSlideInternal(sprite, duration, startX, startY, startX, endY, onComplete, easeOutQuad);
}
void TimerManager::spriteSlideLeftBounce(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete) {
    float startY = sprite.getPosition().y;
    spriteSlideInternal(sprite, duration, startX, startY, endX, startY, onComplete, easeOutBounce);
}
void TimerManager::spriteSlideRightBounce(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete) {
    float startY = sprite.getPosition().y;
    spriteSlideInternal(sprite, duration, startX, startY, endX, startY, onComplete, easeOutBounce);
}
void TimerManager::spriteSlideUpBounce(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete) {
    float startX = sprite.getPosition().x;
    spriteSlideInternal(sprite, duration, startX, startY, startX, endY, onComplete, easeOutBounce);
}
void TimerManager::spriteSlideDownBounce(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete) {
    float startX = sprite.getPosition().x;
    spriteSlideInternal(sprite, duration, startX, startY, startX, endY, onComplete, easeOutBounce);
}
void TimerManager::spriteSlideLeftElastic(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete) {
    float startY = sprite.getPosition().y;
    spriteSlideInternal(sprite, duration, startX, startY, endX, startY, onComplete, easeOutElastic);
}
void TimerManager::spriteSlideRightElastic(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete) {
    float startY = sprite.getPosition().y;
    spriteSlideInternal(sprite, duration, startX, startY, endX, startY, onComplete, easeOutElastic);
}
void TimerManager::spriteSlideUpElastic(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete) {
    float startX = sprite.getPosition().x;
    spriteSlideInternal(sprite, duration, startX, startY, startX, endY, onComplete, easeOutElastic);
}
void TimerManager::spriteSlideDownElastic(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete) {
    float startX = sprite.getPosition().x;
    spriteSlideInternal(sprite, duration, startX, startY, startX, endY, onComplete, easeOutElastic);
}
void TimerManager::spriteSlideLeftBack(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete) {
    float startY = sprite.getPosition().y;
    spriteSlideInternal(sprite, duration, startX, startY, endX, startY, onComplete, easeOutBack);
}
void TimerManager::spriteSlideRightBack(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete) {
    float startY = sprite.getPosition().y;
    spriteSlideInternal(sprite, duration, startX, startY, endX, startY, onComplete, easeOutBack);
}
void TimerManager::spriteSlideUpBack(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete) {
    float startX = sprite.getPosition().x;
    spriteSlideInternal(sprite, duration, startX, startY, startX, endY, onComplete, easeOutBack);
}
void TimerManager::spriteSlideDownBack(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete) {
    float startX = sprite.getPosition().x;
    spriteSlideInternal(sprite, duration, startX, startY, startX, endY, onComplete, easeOutBack);
}

// =========================================================
// ANIMATIONS TEXT - SLIDES
// =========================================================

void TimerManager::textSlideLeft(sf::Text& text, float duration, float startX, float endX, std::function<void()> onComplete) {
    float startY = text.getPosition().y;
    textSlideInternal(text, duration, startX, startY, endX, startY, onComplete, easeOutQuad);
}
void TimerManager::textSlideRight(sf::Text& text, float duration, float startX, float endX, std::function<void()> onComplete) {
    float startY = text.getPosition().y;
    textSlideInternal(text, duration, startX, startY, endX, startY, onComplete, easeOutQuad);
}
void TimerManager::textSlideUp(sf::Text& text, float duration, float startY, float endY, std::function<void()> onComplete) {
    float startX = text.getPosition().x;
    textSlideInternal(text, duration, startX, startY, startX, endY, onComplete, easeOutQuad);
}
void TimerManager::textSlideDown(sf::Text& text, float duration, float startY, float endY, std::function<void()> onComplete) {
    float startX = text.getPosition().x;
    textSlideInternal(text, duration, startX, startY, startX, endY, onComplete, easeOutQuad);
}
void TimerManager::textSlideLeftBounce(sf::Text& text, float duration, float startX, float endX, std::function<void()> onComplete) {
    float startY = text.getPosition().y;
    textSlideInternal(text, duration, startX, startY, endX, startY, onComplete, easeOutBounce);
}
void TimerManager::textSlideRightBounce(sf::Text& text, float duration, float startX, float endX, std::function<void()> onComplete) {
    float startY = text.getPosition().y;
    textSlideInternal(text, duration, startX, startY, endX, startY, onComplete, easeOutBounce);
}
void TimerManager::textSlideUpBounce(sf::Text& text, float duration, float startY, float endY, std::function<void()> onComplete) {
    float startX = text.getPosition().x;
    textSlideInternal(text, duration, startX, startY, startX, endY, onComplete, easeOutBounce);
}
void TimerManager::textSlideDownBounce(sf::Text& text, float duration, float startY, float endY, std::function<void()> onComplete) {
    float startX = text.getPosition().x;
    textSlideInternal(text, duration, startX, startY, startX, endY, onComplete, easeOutBounce);
}
void TimerManager::textSlideLeftElastic(sf::Text& text, float duration, float startX, float endX, std::function<void()> onComplete) {
    float startY = text.getPosition().y;
    textSlideInternal(text, duration, startX, startY, endX, startY, onComplete, easeOutElastic);
}
void TimerManager::textSlideRightElastic(sf::Text& text, float duration, float startX, float endX, std::function<void()> onComplete) {
    float startY = text.getPosition().y;
    textSlideInternal(text, duration, startX, startY, endX, startY, onComplete, easeOutElastic);
}
void TimerManager::textSlideUpElastic(sf::Text& text, float duration, float startY, float endY, std::function<void()> onComplete) {
    float startX = text.getPosition().x;
    textSlideInternal(text, duration, startX, startY, startX, endY, onComplete, easeOutElastic);
}
void TimerManager::textSlideDownElastic(sf::Text& text, float duration, float startY, float endY, std::function<void()> onComplete) {
    float startX = text.getPosition().x;
    textSlideInternal(text, duration, startX, startY, startX, endY, onComplete, easeOutElastic);
}

// =========================================================
// AUTRES ANIMATIONS SPRITE
// =========================================================

void TimerManager::spritePopIn(sf::Sprite& sprite, float duration, std::function<void()> onComplete) {
    sf::Vector2f originalScale = sprite.getScale();
    if (originalScale.x == 0.f) originalScale.x = 1.f;
    if (originalScale.y == 0.f) originalScale.y = 1.f;
    sprite.setScale({originalScale.x * 0.01f, originalScale.y * 0.01f});
    addPopAnimation(getUniqueId("sprite_pop"), duration,
        [&sprite, originalScale](float scale) {
            sprite.setScale({originalScale.x * scale, originalScale.y * scale});
        },
        [&sprite, originalScale, onComplete]() {
            sprite.setScale(originalScale);
            if (onComplete) onComplete();
        }, true);
}

void TimerManager::spritePopOut(sf::Sprite& sprite, float duration, std::function<void()> onComplete) {
    addPopAnimation(getUniqueId("sprite_popout"), duration,
        [&sprite](float scale) { sprite.setScale({scale, scale}); },
        [&sprite, onComplete]() {
            sprite.setScale({0.f, 0.f});
            if (onComplete) onComplete();
        }, false);
}

void TimerManager::spriteFadeIn(sf::Sprite& sprite, float duration, std::function<void()> onComplete) {
    sprite.setColor(sf::Color(255, 255, 255, 0));
    addFadeAnimation(getUniqueId("sprite_fadein"), duration, 0, 255,
        [&sprite](uint8_t alpha) { sprite.setColor(sf::Color(255, 255, 255, alpha)); },
        onComplete, true);
}

void TimerManager::spriteFadeOut(sf::Sprite& sprite, float duration, std::function<void()> onComplete) {
    addFadeAnimation(getUniqueId("sprite_fadeout"), duration, 255, 0,
        [&sprite](uint8_t alpha) { sprite.setColor(sf::Color(255, 255, 255, alpha)); },
        [&sprite, onComplete]() {
            sprite.setColor(sf::Color(255, 255, 255, 0));
            if (onComplete) onComplete();
        }, false);
}

void TimerManager::spriteScaleIn(sf::Sprite& sprite, float duration, std::function<void()> onComplete) {
    sf::Vector2f originalScale = sprite.getScale();
    sprite.setScale({0.01f, 0.01f});
    addScaleAnimation(getUniqueId("sprite_scalein"), duration, 0.01f, 1.f,
        [&sprite, originalScale](float scale) { sprite.setScale({originalScale.x * scale, originalScale.y * scale}); },
        [&sprite, originalScale, onComplete]() {
            sprite.setScale(originalScale);
            if (onComplete) onComplete();
        }, AnimationType::ScaleIn);
}

void TimerManager::spriteScaleOut(sf::Sprite& sprite, float duration, std::function<void()> onComplete) {
    sf::Vector2f originalScale = sprite.getScale();
    addScaleAnimation(getUniqueId("sprite_scaleout"), duration, 1.f, 0.01f,
        [&sprite, originalScale](float scale) { sprite.setScale({originalScale.x * scale, originalScale.y * scale}); },
        [&sprite, onComplete]() {
            sprite.setScale({0.f, 0.f});
            if (onComplete) onComplete();
        }, AnimationType::ScaleOut);
}

void TimerManager::spriteShake(sf::Sprite& sprite, float duration, float intensity, std::function<void()> onComplete) {
    sf::Vector2f originalPos = sprite.getPosition();
    addShakeAnimation(getUniqueId("sprite_shake"), duration, intensity,
        [&sprite, originalPos](float x, float y) { sprite.setPosition(originalPos + sf::Vector2f{x, y}); },
        [&sprite, originalPos, onComplete]() {
            sprite.setPosition(originalPos);
            if (onComplete) onComplete();
        });
}

void TimerManager::spritePulse(sf::Sprite& sprite, float duration, float minScale, float maxScale) {
    sf::Vector2f originalScale = sprite.getScale();
    auto time = std::make_shared<float>(0.f);
    addEveryFrame(getUniqueId("pulse"), [&sprite, originalScale, minScale, maxScale, duration, time](float dt) {
        *time += dt;
        float t = fmod(*time, duration) / duration;
        float phase = t * 3.14159f * 2;
        float scaleValue = minScale + (maxScale - minScale) * (0.5f + 0.5f * std::sin(phase));
        sprite.setScale({originalScale.x * scaleValue, originalScale.y * scaleValue});
    });
}

void TimerManager::spriteFlash(sf::Sprite& sprite, std::function<void()> onComplete) {
    sf::Color originalColor = sprite.getColor();
    std::string id = getUniqueId("flash");
    addDelay(id + "_white1", 0.05f, [&sprite]() { sprite.setColor(sf::Color::White); });
    addDelay(id + "_back1", 0.10f, [&sprite, originalColor]() { sprite.setColor(originalColor); });
    addDelay(id + "_white2", 0.15f, [&sprite]() { sprite.setColor(sf::Color::White); });
    addDelay(id + "_back2", 0.20f, [&sprite, originalColor, onComplete]() {
        sprite.setColor(originalColor);
        if (onComplete) onComplete();
    });
}

// =========================================================
// ANIMATIONS TEXT (copie des effets sprite)
// =========================================================

void TimerManager::textPopIn(sf::Text& text, float duration, std::function<void()> onComplete) {
    text.setScale({0.01f, 0.01f});
    addPopAnimation(getUniqueId("text_pop"), duration,
        [&text](float scale) { text.setScale({scale, scale}); },
        [&text, onComplete]() {
            text.setScale({1.f, 1.f});
            if (onComplete) onComplete();
        }, true);
}

void TimerManager::textPopOut(sf::Text& text, float duration, std::function<void()> onComplete) {
    addPopAnimation(getUniqueId("text_popout"), duration,
        [&text](float scale) { text.setScale({scale, scale}); },
        [&text, onComplete]() {
            text.setScale({0.f, 0.f});
            if (onComplete) onComplete();
        }, false);
}

void TimerManager::textFadeIn(sf::Text& text, float duration, std::function<void()> onComplete) {
    sf::Color originalColor = text.getFillColor();
    text.setFillColor(sf::Color(originalColor.r, originalColor.g, originalColor.b, 0));
    addFadeAnimation(getUniqueId("text_fadein"), duration, 0, 255,
        [&text, originalColor](uint8_t alpha) {
            text.setFillColor(sf::Color(originalColor.r, originalColor.g, originalColor.b, alpha));
        },
        onComplete, true);
}

void TimerManager::textFadeOut(sf::Text& text, float duration, std::function<void()> onComplete) {
    sf::Color originalColor = text.getFillColor();
    addFadeAnimation(getUniqueId("text_fadeout"), duration, 255, 0,
        [&text, originalColor](uint8_t alpha) {
            text.setFillColor(sf::Color(originalColor.r, originalColor.g, originalColor.b, alpha));
        },
        [&text, onComplete]() {
            text.setFillColor(sf::Color(text.getFillColor().r, text.getFillColor().g, text.getFillColor().b, 0));
            if (onComplete) onComplete();
        }, false);
}

void TimerManager::textScaleIn(sf::Text& text, float duration, std::function<void()> onComplete) {
    text.setScale({0.01f, 0.01f});
    addScaleAnimation(getUniqueId("text_scalein"), duration, 0.01f, 1.f,
        [&text](float scale) { text.setScale({scale, scale}); },
        [&text, onComplete]() {
            text.setScale({1.f, 1.f});
            if (onComplete) onComplete();
        }, AnimationType::ScaleIn);
}

void TimerManager::textScaleOut(sf::Text& text, float duration, std::function<void()> onComplete) {
    addScaleAnimation(getUniqueId("text_scaleout"), duration, 1.f, 0.01f,
        [&text](float scale) { text.setScale({scale, scale}); },
        [&text, onComplete]() {
            text.setScale({0.f, 0.f});
            if (onComplete) onComplete();
        }, AnimationType::ScaleOut);
}

void TimerManager::textShake(sf::Text& text, float duration, float intensity, std::function<void()> onComplete) {
    sf::Vector2f originalPos = text.getPosition();
    addShakeAnimation(getUniqueId("text_shake"), duration, intensity,
        [&text, originalPos](float x, float y) { text.setPosition(originalPos + sf::Vector2f{x, y}); },
        [&text, originalPos, onComplete]() {
            text.setPosition(originalPos);
            if (onComplete) onComplete();
        });
}

void TimerManager::textPulse(sf::Text& text, float duration, float minScale, float maxScale) {
    sf::Vector2f originalScale = text.getScale();
    auto time = std::make_shared<float>(0.f);
    addEveryFrame(getUniqueId("text_pulse"), [&text, originalScale, minScale, maxScale, duration, time](float dt) {
        *time += dt;
        float t = fmod(*time, duration) / duration;
        float phase = t * 3.14159f * 2;
        float scaleValue = minScale + (maxScale - minScale) * (0.5f + 0.5f * std::sin(phase));
        text.setScale({originalScale.x * scaleValue, originalScale.y * scaleValue});
    });
}

void TimerManager::textFlash(sf::Text& text, std::function<void()> onComplete) {
    sf::Color originalColor = text.getFillColor();
    std::string id = getUniqueId("text_flash");
    addDelay(id + "_white1", 0.05f, [&text]() { text.setFillColor(sf::Color::White); });
    addDelay(id + "_back1", 0.10f, [&text, originalColor]() { text.setFillColor(originalColor); });
    addDelay(id + "_white2", 0.15f, [&text]() { text.setFillColor(sf::Color::White); });
    addDelay(id + "_back2", 0.20f, [&text, originalColor, onComplete]() {
        text.setFillColor(originalColor);
        if (onComplete) onComplete();
    });
}

// =========================================================
// SIN WAVE EFFECTS
// =========================================================

void TimerManager::spriteSinWave(sf::Sprite& sprite, float amplitude, float frequency, bool horizontal) {
    spriteSinWaveStop(sprite);
    sf::Vector2f originalPos = sprite.getPosition();
    auto time = std::make_shared<float>(0.f);
    std::string timerName = getUniqueId("sin_wave");

    addEveryFrame(timerName, [&sprite, originalPos, amplitude, frequency, horizontal, time](float dt) {
        *time += dt;
        float offset = std::sin(*time * frequency * 2.f * 3.14159f) * amplitude;
        if (horizontal) {
            sprite.setPosition({originalPos.x + offset, originalPos.y});
        } else {
            sprite.setPosition({originalPos.x, originalPos.y + offset});
        }
    });
}

void TimerManager::spriteSinWaveStop(sf::Sprite& sprite) {
    for (auto it = m_timer.begin(); it != m_timer.end(); ) {
        if (it->first.find("sin_wave_") != std::string::npos) {
            it = m_timer.erase(it);
        } else {
            ++it;
        }
    }
}

void TimerManager::spriteSinBreath(sf::Sprite& sprite, float minScale, float maxScale, float frequency) {
    spriteSinBreathStop(sprite);
    sf::Vector2f originalScale = sprite.getScale();
    auto time = std::make_shared<float>(0.f);
    std::string timerName = getUniqueId("sin_breath");

    addEveryFrame(timerName, [&sprite, originalScale, minScale, maxScale, frequency, time](float dt) {
        *time += dt;
        float mid = (minScale + maxScale) / 2.f;
        float amp = (maxScale - minScale) / 2.f;
        float scale = mid + std::sin(*time * frequency * 2.f * 3.14159f) * amp;
        sprite.setScale({originalScale.x * scale, originalScale.y * scale});
    });
}

void TimerManager::spriteSinBreathStop(sf::Sprite& sprite) {
    for (auto it = m_timer.begin(); it != m_timer.end(); ) {
        if (it->first.find("sin_breath_") != std::string::npos) {
            it = m_timer.erase(it);
        } else {
            ++it;
        }
    }
}

void TimerManager::spriteSinSwing(sf::Sprite& sprite, float maxAngle, float frequency) {
    spriteSinSwingStop(sprite);
    auto time = std::make_shared<float>(0.f);
    std::string timerName = getUniqueId("sin_swing");

    addEveryFrame(timerName, [&sprite, maxAngle, frequency, time](float dt) {
        *time += dt;
        float angle = std::sin(*time * frequency * 2.f * 3.14159f) * maxAngle;
        sprite.setRotation(sf::Angle(sf::degrees(angle)));
    });
}

void TimerManager::spriteSinSwingStop(sf::Sprite& sprite) {
    for (auto it = m_timer.begin(); it != m_timer.end(); ) {
        if (it->first.find("sin_swing_") != std::string::npos) {
            it = m_timer.erase(it);
        } else {
            ++it;
        }
    }
    sprite.setRotation(sf::Angle::Zero);
}

void TimerManager::textSinWave(sf::Text& text, float amplitude, float frequency, bool horizontal) {
    textSinWaveStop(text);
    sf::Vector2f originalPos = text.getPosition();
    auto time = std::make_shared<float>(0.f);
    std::string timerName = getUniqueId("text_sin_wave");

    addEveryFrame(timerName, [&text, originalPos, amplitude, frequency, horizontal, time](float dt) {
        *time += dt;
        float offset = std::sin(*time * frequency * 2.f * 3.14159f) * amplitude;
        if (horizontal) {
            text.setPosition({originalPos.x + offset, originalPos.y});
        } else {
            text.setPosition({originalPos.x, originalPos.y + offset});
        }
    });
}

void TimerManager::textSinWaveStop(sf::Text& text) {
    for (auto it = m_timer.begin(); it != m_timer.end(); ) {
        if (it->first.find("text_sin_wave_") != std::string::npos) {
            it = m_timer.erase(it);
        } else {
            ++it;
        }
    }
}

void TimerManager::textSinBreath(sf::Text& text, float minScale, float maxScale, float frequency) {
    textSinBreathStop(text);
    sf::Vector2f originalScale = text.getScale();
    auto time = std::make_shared<float>(0.f);
    std::string timerName = getUniqueId("text_sin_breath");

    addEveryFrame(timerName, [&text, originalScale, minScale, maxScale, frequency, time](float dt) {
        *time += dt;
        float mid = (minScale + maxScale) / 2.f;
        float amp = (maxScale - minScale) / 2.f;
        float scale = mid + std::sin(*time * frequency * 2.f * 3.14159f) * amp;
        text.setScale({originalScale.x * scale, originalScale.y * scale});
    });
}

void TimerManager::textSinBreathStop(sf::Text& text) {
    for (auto it = m_timer.begin(); it != m_timer.end(); ) {
        if (it->first.find("text_sin_breath_") != std::string::npos) {
            it = m_timer.erase(it);
        } else {
            ++it;
        }
    }
}

void TimerManager::textSinSwing(sf::Text& text, float maxAngle, float frequency) {
    textSinSwingStop(text);
    auto time = std::make_shared<float>(0.f);
    std::string timerName = getUniqueId("text_sin_swing");

    addEveryFrame(timerName, [&text, maxAngle, frequency, time](float dt) {
        *time += dt;
        float angle = std::sin(*time * frequency * 2.f * 3.14159f) * maxAngle;
        text.setRotation(sf::Angle(sf::degrees(angle)));
    });
}

void TimerManager::textSinSwingStop(sf::Text& text) {
    for (auto it = m_timer.begin(); it != m_timer.end(); ) {
        if (it->first.find("text_sin_swing_") != std::string::npos) {
            it = m_timer.erase(it);
        } else {
            ++it;
        }
    }
    text.setRotation(sf::Angle::Zero);
}

// =========================================================
// SLOW TIME / FAST MOTION
// =========================================================

void TimerManager::setTimeScale(float scale) {
    m_timeScale = std::max(0.01f, std::min(10.f, scale));
}

float TimerManager::getTimeScale() const {
    return m_timeScale;
}

void TimerManager::spriteSlowTime(sf::Sprite& sprite, float timeScale, float duration, std::function<void()> onComplete) {
    spriteTimeResume(sprite);
    std::string timerName = getUniqueId("slow_time");
    add(timerName, duration, false, [onComplete]() {
        if (onComplete) onComplete();
    });
}

void TimerManager::spriteFastMotion(sf::Sprite& sprite, float timeScale, float duration, std::function<void()> onComplete) {
    spriteTimeResume(sprite);
    std::string timerName = getUniqueId("fast_motion");
    add(timerName, duration, false, [onComplete]() {
        if (onComplete) onComplete();
    });
}

void TimerManager::spriteTimeStop(sf::Sprite& sprite, float duration, std::function<void()> onComplete) {
    spriteTimeResume(sprite);
    float savedScale = m_timeScale;
    m_timeScale = 0.f;
    std::string timerName = getUniqueId("time_stop");
    add(timerName, duration, false, [this, savedScale, onComplete]() {
        m_timeScale = savedScale;
        if (onComplete) onComplete();
    });
}

void TimerManager::spriteTimeResume(sf::Sprite& sprite) {
    for (auto it = m_timer.begin(); it != m_timer.end(); ) {
        if (it->first.find("slow_time_") != std::string::npos ||
            it->first.find("fast_motion_") != std::string::npos ||
            it->first.find("time_stop_") != std::string::npos) {
            it = m_timer.erase(it);
        } else {
            ++it;
        }
    }
}

void TimerManager::windowSlowTime(float timeScale, float duration, std::function<void()> onComplete) {
    float savedScale = m_timeScale;
    m_timeScale = timeScale;
    std::string timerName = getUniqueId("window_slow");
    add(timerName, duration, false, [this, savedScale, onComplete]() {
        m_timeScale = savedScale;
        if (onComplete) onComplete();
    });
}

void TimerManager::windowFastMotion(float timeScale, float duration, std::function<void()> onComplete) {
    windowSlowTime(timeScale, duration, onComplete);
}

void TimerManager::windowTimeResume() {
    m_timeScale = 1.f;
}

// =========================================================
// NOUVEAUX EFFETS DE SCALE
// =========================================================

void TimerManager::scaleIn(sf::Sprite& sprite, float duration, float targetScale, std::function<void()> onComplete) {
    sf::Vector2f originalScale = sprite.getScale();
    AnimationData data;
    data.duration = duration;
    data.onUpdate = [&sprite, targetScale, originalScale](float progress, float eased) {
        float scale = targetScale * eased;
        sprite.setScale({originalScale.x * scale, originalScale.y * scale});
    };
    data.onComplete = [&sprite, originalScale, targetScale, onComplete]() {
        sprite.setScale({originalScale.x * targetScale, originalScale.y * targetScale});
        if (onComplete) onComplete();
    };
    data.easingFunction = easeOutBack;
    addAnimation("scale_in_" + std::to_string(reinterpret_cast<uintptr_t>(&sprite)), data);
}

void TimerManager::scaleIn(sf::Text& text, float duration, float targetScale, std::function<void()> onComplete) {
    sf::Vector2f originalScale = text.getScale();
    AnimationData data;
    data.duration = duration;
    data.onUpdate = [&text, targetScale, originalScale](float progress, float eased) {
        float scale = targetScale * eased;
        text.setScale({originalScale.x * scale, originalScale.y * scale});
    };
    data.onComplete = [&text, originalScale, targetScale, onComplete]() {
        text.setScale({originalScale.x * targetScale, originalScale.y * targetScale});
        if (onComplete) onComplete();
    };
    data.easingFunction = easeOutBack;
    addAnimation("scale_in_text_" + std::to_string(reinterpret_cast<uintptr_t>(&text)), data);
}

void TimerManager::scaleOut(sf::Sprite& sprite, float duration, std::function<void()> onComplete) {
    sf::Vector2f originalScale = sprite.getScale();
    AnimationData data;
    data.duration = duration;
    data.onUpdate = [&sprite, originalScale](float progress, float eased) {
        float scale = 1.f - eased;
        sprite.setScale({originalScale.x * scale, originalScale.y * scale});
    };
    data.onComplete = [&sprite, onComplete]() {
        sprite.setScale({0.f, 0.f});
        if (onComplete) onComplete();
    };
    data.easingFunction = easeInBack;
    addAnimation("scale_out_" + std::to_string(reinterpret_cast<uintptr_t>(&sprite)), data);
}

void TimerManager::scaleOut(sf::Text& text, float duration, std::function<void()> onComplete) {
    sf::Vector2f originalScale = text.getScale();
    AnimationData data;
    data.duration = duration;
    data.onUpdate = [&text, originalScale](float progress, float eased) {
        float scale = 1.f - eased;
        text.setScale({originalScale.x * scale, originalScale.y * scale});
    };
    data.onComplete = [&text, onComplete]() {
        text.setScale({0.f, 0.f});
        if (onComplete) onComplete();
    };
    data.easingFunction = easeInBack;
    addAnimation("scale_out_text_" + std::to_string(reinterpret_cast<uintptr_t>(&text)), data);
}

void TimerManager::scalePulse(sf::Sprite& sprite, float duration, float minScale, float maxScale, std::function<void()> onComplete) {
    sf::Vector2f originalScale = sprite.getScale();
    std::string id = "scale_pulse_" + std::to_string(reinterpret_cast<uintptr_t>(&sprite));
    float elapsed = 0.f;

    addEveryFrame(id, [&sprite, originalScale, minScale, maxScale, duration, &elapsed, onComplete, this, id](float dt) {
        elapsed += dt;
        if (elapsed >= duration) {
            sprite.setScale({originalScale.x, originalScale.y});
            if (onComplete) onComplete();
            stop(id);
            return;
        }
        float t = std::sin(3.14159f * elapsed / duration * 2.f);
        t = (t + 1.f) / 2.f;
        float scale = minScale + (maxScale - minScale) * t;
        sprite.setScale({originalScale.x * scale, originalScale.y * scale});
    });
}

void TimerManager::scalePulse(sf::Text& text, float duration, float minScale, float maxScale, std::function<void()> onComplete) {
    sf::Vector2f originalScale = text.getScale();
    std::string id = "scale_pulse_text_" + std::to_string(reinterpret_cast<uintptr_t>(&text));
    float elapsed = 0.f;

    addEveryFrame(id, [&text, originalScale, minScale, maxScale, duration, &elapsed, onComplete, this, id](float dt) {
        elapsed += dt;
        if (elapsed >= duration) {
            text.setScale({originalScale.x, originalScale.y});
            if (onComplete) onComplete();
            stop(id);
            return;
        }
        float t = std::sin(3.14159f * elapsed / duration * 2.f);
        t = (t + 1.f) / 2.f;
        float scale = minScale + (maxScale - minScale) * t;
        text.setScale({originalScale.x * scale, originalScale.y * scale});
    });
}

void TimerManager::scaleBounce(sf::Sprite& sprite, float duration, float targetScale, std::function<void()> onComplete) {
    sf::Vector2f originalScale = sprite.getScale();
    if (originalScale.x == 0.f) originalScale.x = 1.f;
    if (originalScale.y == 0.f) originalScale.y = 1.f;
    AnimationData data;
    data.duration = duration;
    data.onUpdate = [&sprite, targetScale, originalScale](float progress, float eased) {
        float scale = targetScale * eased;
        sprite.setScale({originalScale.x * scale, originalScale.y * scale});
    };
    data.onComplete = [&sprite, originalScale, targetScale, onComplete]() {
        sprite.setScale({originalScale.x * targetScale, originalScale.y * targetScale});
        if (onComplete) onComplete();
    };
    data.easingFunction = easeOutBounce;
    addAnimation("scale_bounce_" + std::to_string(reinterpret_cast<uintptr_t>(&sprite)), data);
}

void TimerManager::scaleBounce(sf::Text& text, float duration, float targetScale, std::function<void()> onComplete) {
    sf::Vector2f originalScale = text.getScale();
    if (originalScale.x == 0.f) originalScale.x = 1.f;
    if (originalScale.y == 0.f) originalScale.y = 1.f;
    AnimationData data;
    data.duration = duration;
    data.onUpdate = [&text, targetScale, originalScale](float progress, float eased) {
        float scale = targetScale * eased;
        text.setScale({originalScale.x * scale, originalScale.y * scale});
    };
    data.onComplete = [&text, originalScale, targetScale, onComplete]() {
        text.setScale({originalScale.x * targetScale, originalScale.y * targetScale});
        if (onComplete) onComplete();
    };
    data.easingFunction = easeOutBounce;
    addAnimation("scale_bounce_text_" + std::to_string(reinterpret_cast<uintptr_t>(&text)), data);
}

void TimerManager::scaleElastic(sf::Sprite& sprite, float duration, float targetScale, std::function<void()> onComplete) {
    sf::Vector2f originalScale = sprite.getScale();
    AnimationData data;
    data.duration = duration;
    data.onUpdate = [&sprite, targetScale, originalScale](float progress, float eased) {
        float scale = targetScale * eased;
        sprite.setScale({originalScale.x * scale, originalScale.y * scale});
    };
    data.onComplete = [&sprite, originalScale, targetScale, onComplete]() {
        sprite.setScale({originalScale.x * targetScale, originalScale.y * targetScale});
        if (onComplete) onComplete();
    };
    data.easingFunction = easeOutElastic;
    addAnimation("scale_elastic_" + std::to_string(reinterpret_cast<uintptr_t>(&sprite)), data);
}

void TimerManager::scaleElastic(sf::Text& text, float duration, float targetScale, std::function<void()> onComplete) {
    sf::Vector2f originalScale = text.getScale();
    AnimationData data;
    data.duration = duration;
    data.onUpdate = [&text, targetScale, originalScale](float progress, float eased) {
        float scale = targetScale * eased;
        text.setScale({originalScale.x * scale, originalScale.y * scale});
    };
    data.onComplete = [&text, originalScale, targetScale, onComplete]() {
        text.setScale({originalScale.x * targetScale, originalScale.y * targetScale});
        if (onComplete) onComplete();
    };
    data.easingFunction = easeOutElastic;
    addAnimation("scale_elastic_text_" + std::to_string(reinterpret_cast<uintptr_t>(&text)), data);
}

void TimerManager::scaleCustom(sf::Sprite& sprite, float duration, float startScale, float endScale,
                                std::function<float(float)> easingFunction, std::function<void()> onComplete) {
    sf::Vector2f originalScale = sprite.getScale();
    AnimationData data;
    data.duration = duration;
    data.onUpdate = [&sprite, startScale, endScale, originalScale](float progress, float eased) {
        float scale = startScale + (endScale - startScale) * eased;
        sprite.setScale({originalScale.x * scale, originalScale.y * scale});
    };
    data.onComplete = [&sprite, originalScale, endScale, onComplete]() {
        sprite.setScale({originalScale.x * endScale, originalScale.y * endScale});
        if (onComplete) onComplete();
    };
    data.easingFunction = easingFunction;
    addAnimation("scale_custom_" + std::to_string(reinterpret_cast<uintptr_t>(&sprite)), data);
}

void TimerManager::scaleCustom(sf::Text& text, float duration, float startScale, float endScale,
                                std::function<float(float)> easingFunction, std::function<void()> onComplete) {
    sf::Vector2f originalScale = text.getScale();
    AnimationData data;
    data.duration = duration;
    data.onUpdate = [&text, startScale, endScale, originalScale](float progress, float eased) {
        float scale = startScale + (endScale - startScale) * eased;
        text.setScale({originalScale.x * scale, originalScale.y * scale});
    };
    data.onComplete = [&text, originalScale, endScale, onComplete]() {
        text.setScale({originalScale.x * endScale, originalScale.y * endScale});
        if (onComplete) onComplete();
    };
    data.easingFunction = easingFunction;
    addAnimation("scale_custom_text_" + std::to_string(reinterpret_cast<uintptr_t>(&text)), data);
}

// =========================================================
// DVD BOUNCE EFFECT
// =========================================================

void TimerManager::startDVDBounce(sf::Sprite& sprite, const sf::FloatRect& bounds, const sf::Vector2f& startVelocity, std::function<void()> onHitEdge) {
    std::string id = "dvd_" + std::to_string(reinterpret_cast<uintptr_t>(&sprite));
    stopDVDBounce(id);

    DVDBounceData data;
    data.sprite = &sprite;
    data.velocity = startVelocity;
    data.bounds = bounds;
    data.size = sf::Vector2f(sprite.getGlobalBounds().size.x, sprite.getGlobalBounds().size.y);
    data.onHitEdge = onHitEdge;
    data.active = true;
    m_dvdBounces[id] = data;

    addEveryFrame(id, [this, id, &sprite](float dt) {
        auto it = m_dvdBounces.find(id);
        if (it == m_dvdBounces.end() || !it->second.active) return;

        auto& data = it->second;
        if (!data.sprite) return;

        sf::Vector2f pos = sprite.getPosition();
        pos += data.velocity * dt;

        bool hitEdge = false;
        float boundsLeft = data.bounds.position.x;
        float boundsRight = data.bounds.position.x + data.bounds.size.x;
        float boundsTop = data.bounds.position.y;
        float boundsBottom = data.bounds.position.y + data.bounds.size.y;

        if (pos.x < boundsLeft) {
            pos.x = boundsLeft;
            data.velocity.x = std::abs(data.velocity.x);
            hitEdge = true;
        }
        if (pos.x + data.size.x > boundsRight) {
            pos.x = boundsRight - data.size.x;
            data.velocity.x = -std::abs(data.velocity.x);
            hitEdge = true;
        }
        if (pos.y < boundsTop) {
            pos.y = boundsTop;
            data.velocity.y = std::abs(data.velocity.y);
            hitEdge = true;
        }
        if (pos.y + data.size.y > boundsBottom) {
            pos.y = boundsBottom - data.size.y;
            data.velocity.y = -std::abs(data.velocity.y);
            hitEdge = true;
        }

        sprite.setPosition(pos);

        if (hitEdge && data.onHitEdge) {
            data.onHitEdge();
        }
    });
}

void TimerManager::startDVDBounce(sf::Text& text, const sf::FloatRect& bounds, const sf::Vector2f& startVelocity, std::function<void()> onHitEdge) {
    std::string id = "dvd_text_" + std::to_string(reinterpret_cast<uintptr_t>(&text));
    stopDVDBounce(id);

    DVDBounceData data;
    data.text = &text;
    data.velocity = startVelocity;
    data.bounds = bounds;
    data.size = sf::Vector2f(text.getGlobalBounds().size.x, text.getGlobalBounds().size.y);
    data.onHitEdge = onHitEdge;
    data.active = true;
    m_dvdBounces[id] = data;

    addEveryFrame(id, [this, id, &text](float dt) {
        auto it = m_dvdBounces.find(id);
        if (it == m_dvdBounces.end() || !it->second.active) return;

        auto& data = it->second;
        if (!data.text) return;

        sf::Vector2f pos = text.getPosition();
        pos += data.velocity * dt;

        bool hitEdge = false;
        float boundsLeft = data.bounds.position.x;
        float boundsRight = data.bounds.position.x + data.bounds.size.x;
        float boundsTop = data.bounds.position.y;
        float boundsBottom = data.bounds.position.y + data.bounds.size.y;

        if (pos.x < boundsLeft) {
            pos.x = boundsLeft;
            data.velocity.x = std::abs(data.velocity.x);
            hitEdge = true;
        }
        if (pos.x + data.size.x > boundsRight) {
            pos.x = boundsRight - data.size.x;
            data.velocity.x = -std::abs(data.velocity.x);
            hitEdge = true;
        }
        if (pos.y < boundsTop) {
            pos.y = boundsTop;
            data.velocity.y = std::abs(data.velocity.y);
            hitEdge = true;
        }
        if (pos.y + data.size.y > boundsBottom) {
            pos.y = boundsBottom - data.size.y;
            data.velocity.y = -std::abs(data.velocity.y);
            hitEdge = true;
        }

        text.setPosition(pos);

        if (hitEdge && data.onHitEdge) {
            data.onHitEdge();
        }
    });
}

void TimerManager::stopDVDBounce(const std::string& id) {
    auto it = m_dvdBounces.find(id);
    if (it != m_dvdBounces.end()) {
        m_dvdBounces.erase(it);
    }
    stop(id);
}

void TimerManager::setDVDBounceVelocity(const std::string& id, const sf::Vector2f& velocity) {
    auto it = m_dvdBounces.find(id);
    if (it != m_dvdBounces.end()) {
        it->second.velocity = velocity;
    }
}

// =========================================================
// ORBIT EFFECT
// =========================================================

void TimerManager::startOrbit(sf::Sprite& sprite, const sf::Vector2f& center, float radius, float speed, float startAngle) {
    std::string id = "orbit_" + std::to_string(reinterpret_cast<uintptr_t>(&sprite));
    stopOrbit(id);

    OrbitData data;
    data.sprite = &sprite;
    data.center = center;
    data.radius = radius;
    data.speed = speed;
    data.angle = startAngle;
    data.active = true;
    m_orbits[id] = data;

    addEveryFrame(id, [this, id, &sprite](float dt) {
        auto it = m_orbits.find(id);
        if (it == m_orbits.end() || !it->second.active) return;

        auto& data = it->second;
        if (!data.sprite) return;

        data.angle += data.speed * dt;
        if (data.angle > 360.f) data.angle -= 360.f;
        if (data.angle < 0.f) data.angle += 360.f;

        float rad = data.angle * 3.14159f / 180.f;
        sf::Vector2f pos = data.center + sf::Vector2f(std::cos(rad) * data.radius, std::sin(rad) * data.radius);
        sprite.setPosition(pos);
    });
}

void TimerManager::startOrbit(sf::Text& text, const sf::Vector2f& center, float radius, float speed, float startAngle) {
    std::string id = "orbit_text_" + std::to_string(reinterpret_cast<uintptr_t>(&text));
    stopOrbit(id);

    OrbitData data;
    data.text = &text;
    data.center = center;
    data.radius = radius;
    data.speed = speed;
    data.angle = startAngle;
    data.active = true;
    m_orbits[id] = data;

    addEveryFrame(id, [this, id, &text](float dt) {
        auto it = m_orbits.find(id);
        if (it == m_orbits.end() || !it->second.active) return;

        auto& data = it->second;
        if (!data.text) return;

        data.angle += data.speed * dt;
        if (data.angle > 360.f) data.angle -= 360.f;
        if (data.angle < 0.f) data.angle += 360.f;

        float rad = data.angle * 3.14159f / 180.f;
        sf::Vector2f pos = data.center + sf::Vector2f(std::cos(rad) * data.radius, std::sin(rad) * data.radius);
        text.setPosition(pos);
    });
}

void TimerManager::stopOrbit(const std::string& id) {
    m_orbits.erase(id);
    stop(id);
}

// =========================================================
// GRAVITY EFFECT
// =========================================================

void TimerManager::startGravity(sf::Sprite& sprite, const sf::Vector2f& gravity, const sf::Vector2f& startVelocity, const sf::FloatRect& bounds, float restitution) {
    std::string id = "gravity_" + std::to_string(reinterpret_cast<uintptr_t>(&sprite));
    stopGravity(id);

    GravityData data;
    data.sprite = &sprite;
    data.velocity = startVelocity;
    data.gravity = gravity;
    data.bounds = bounds;
    data.restitution = restitution;
    data.active = true;
    m_gravityObjects[id] = data;

    addEveryFrame(id, [this, id, &sprite](float dt) {
        auto it = m_gravityObjects.find(id);
        if (it == m_gravityObjects.end() || !it->second.active) return;

        auto& data = it->second;
        if (!data.sprite) return;

        data.velocity += data.gravity * dt;
        sf::Vector2f pos = sprite.getPosition();
        sf::Vector2f newPos = pos + data.velocity * dt;

        sf::Vector2f size(sprite.getGlobalBounds().size.x, sprite.getGlobalBounds().size.y);

        float boundsLeft = data.bounds.position.x;
        float boundsRight = data.bounds.position.x + data.bounds.size.x;
        float boundsTop = data.bounds.position.y;
        float boundsBottom = data.bounds.position.y + data.bounds.size.y;

        if (newPos.x < boundsLeft) {
            newPos.x = boundsLeft;
            data.velocity.x = -data.velocity.x * data.restitution;
        }
        if (newPos.x + size.x > boundsRight) {
            newPos.x = boundsRight - size.x;
            data.velocity.x = -data.velocity.x * data.restitution;
        }
        if (newPos.y < boundsTop) {
            newPos.y = boundsTop;
            data.velocity.y = -data.velocity.y * data.restitution;
        }
        if (newPos.y + size.y > boundsBottom) {
            newPos.y = boundsBottom - size.y;
            data.velocity.y = -data.velocity.y * data.restitution;
        }

        sprite.setPosition(newPos);
    });
}

void TimerManager::startGravity(sf::Text& text, const sf::Vector2f& gravity, const sf::Vector2f& startVelocity, const sf::FloatRect& bounds, float restitution) {
    std::string id = "gravity_text_" + std::to_string(reinterpret_cast<uintptr_t>(&text));
    stopGravity(id);

    GravityData data;
    data.text = &text;
    data.velocity = startVelocity;
    data.gravity = gravity;
    data.bounds = bounds;
    data.restitution = restitution;
    data.active = true;
    m_gravityObjects[id] = data;

    addEveryFrame(id, [this, id, &text](float dt) {
        auto it = m_gravityObjects.find(id);
        if (it == m_gravityObjects.end() || !it->second.active) return;

        auto& data = it->second;
        if (!data.text) return;

        data.velocity += data.gravity * dt;
        sf::Vector2f pos = text.getPosition();
        sf::Vector2f newPos = pos + data.velocity * dt;

        sf::Vector2f size(text.getGlobalBounds().size.x, text.getGlobalBounds().size.y);

        float boundsLeft = data.bounds.position.x;
        float boundsRight = data.bounds.position.x + data.bounds.size.x;
        float boundsTop = data.bounds.position.y;
        float boundsBottom = data.bounds.position.y + data.bounds.size.y;

        if (newPos.x < boundsLeft) {
            newPos.x = boundsLeft;
            data.velocity.x = -data.velocity.x * data.restitution;
        }
        if (newPos.x + size.x > boundsRight) {
            newPos.x = boundsRight - size.x;
            data.velocity.x = -data.velocity.x * data.restitution;
        }
        if (newPos.y < boundsTop) {
            newPos.y = boundsTop;
            data.velocity.y = -data.velocity.y * data.restitution;
        }
        if (newPos.y + size.y > boundsBottom) {
            newPos.y = boundsBottom - size.y;
            data.velocity.y = -data.velocity.y * data.restitution;
        }

        text.setPosition(newPos);
    });
}

void TimerManager::stopGravity(const std::string& id) {
    m_gravityObjects.erase(id);
    stop(id);
}

// =========================================================
// SPRING EFFECT
// =========================================================

void TimerManager::startSpring(sf::Sprite& sprite, const sf::Vector2f& targetPos, float stiffness, float damping) {
    std::string id = "spring_" + std::to_string(reinterpret_cast<uintptr_t>(&sprite));
    stopSpring(id);

    SpringData data;
    data.sprite = &sprite;
    data.targetPos = targetPos;
    data.velocity = {0.f, 0.f};
    data.stiffness = stiffness;
    data.damping = damping;
    data.active = true;
    m_springs[id] = data;

    addEveryFrame(id, [this, id, &sprite](float dt) {
        auto it = m_springs.find(id);
        if (it == m_springs.end() || !it->second.active) return;

        auto& data = it->second;
        if (!data.sprite) return;

        sf::Vector2f pos = sprite.getPosition();
        sf::Vector2f displacement = pos - data.targetPos;
        sf::Vector2f force = -data.stiffness * displacement - data.damping * data.velocity;
        data.velocity += force * dt;
        sprite.setPosition(pos + data.velocity * dt);
    });
}

void TimerManager::startSpring(sf::Text& text, const sf::Vector2f& targetPos, float stiffness, float damping) {
    std::string id = "spring_text_" + std::to_string(reinterpret_cast<uintptr_t>(&text));
    stopSpring(id);

    SpringData data;
    data.text = &text;
    data.targetPos = targetPos;
    data.velocity = {0.f, 0.f};
    data.stiffness = stiffness;
    data.damping = damping;
    data.active = true;
    m_springs[id] = data;

    addEveryFrame(id, [this, id, &text](float dt) {
        auto it = m_springs.find(id);
        if (it == m_springs.end() || !it->second.active) return;

        auto& data = it->second;
        if (!data.text) return;

        sf::Vector2f pos = text.getPosition();
        sf::Vector2f displacement = pos - data.targetPos;
        sf::Vector2f force = -data.stiffness * displacement - data.damping * data.velocity;
        data.velocity += force * dt;
        text.setPosition(pos + data.velocity * dt);
    });
}

void TimerManager::stopSpring(const std::string& id) {
    m_springs.erase(id);
    stop(id);
}

// =========================================================
// RAINBOW EFFECT
// =========================================================

void TimerManager::startRainbow(sf::Sprite& sprite, float duration, float speed) {
    std::string id = "rainbow_" + std::to_string(reinterpret_cast<uintptr_t>(&sprite));
    stopRainbow(id);

    m_rainbowProgress[id] = 0.f;

    AnimationData data;
    data.duration = duration;
    data.onUpdate = [this, id, &sprite](float progress, float eased) {
        (void)eased;
        m_rainbowProgress[id] = progress;
        float hue = progress * 360.f;
        float sat = 1.f;
        float val = 1.f;

        float c = val * sat;
        float x = c * (1 - std::abs(std::fmod(hue / 60.f, 2) - 1));
        float m = val - c;

        sf::Color color;
        if (hue < 60) color = sf::Color((uint8_t)((c + m) * 255), (uint8_t)((x + m) * 255), (uint8_t)(m * 255));
        else if (hue < 120) color = sf::Color((uint8_t)((x + m) * 255), (uint8_t)((c + m) * 255), (uint8_t)(m * 255));
        else if (hue < 180) color = sf::Color((uint8_t)(m * 255), (uint8_t)((c + m) * 255), (uint8_t)((x + m) * 255));
        else if (hue < 240) color = sf::Color((uint8_t)(m * 255), (uint8_t)((x + m) * 255), (uint8_t)((c + m) * 255));
        else if (hue < 300) color = sf::Color((uint8_t)((x + m) * 255), (uint8_t)(m * 255), (uint8_t)((c + m) * 255));
        else color = sf::Color((uint8_t)((c + m) * 255), (uint8_t)(m * 255), (uint8_t)((x + m) * 255));

        sprite.setColor(color);
    };
    data.onComplete = [&sprite]() { sprite.setColor(sf::Color::White); };
    addAnimation(id, data);
}

void TimerManager::startRainbow(sf::Text& text, float duration, float speed) {
    std::string id = "rainbow_text_" + std::to_string(reinterpret_cast<uintptr_t>(&text));
    stopRainbow(id);

    m_rainbowProgress[id] = 0.f;

    AnimationData data;
    data.duration = duration;
    data.onUpdate = [this, id, &text](float progress, float eased) {
        (void)eased;
        m_rainbowProgress[id] = progress;
        float hue = progress * 360.f;
        float sat = 1.f;
        float val = 1.f;

        float c = val * sat;
        float x = c * (1 - std::abs(std::fmod(hue / 60.f, 2) - 1));
        float m = val - c;

        sf::Color color;
        if (hue < 60) color = sf::Color((uint8_t)((c + m) * 255), (uint8_t)((x + m) * 255), (uint8_t)(m * 255));
        else if (hue < 120) color = sf::Color((uint8_t)((x + m) * 255), (uint8_t)((c + m) * 255), (uint8_t)(m * 255));
        else if (hue < 180) color = sf::Color((uint8_t)(m * 255), (uint8_t)((c + m) * 255), (uint8_t)((x + m) * 255));
        else if (hue < 240) color = sf::Color((uint8_t)(m * 255), (uint8_t)((x + m) * 255), (uint8_t)((c + m) * 255));
        else if (hue < 300) color = sf::Color((uint8_t)((x + m) * 255), (uint8_t)(m * 255), (uint8_t)((c + m) * 255));
        else color = sf::Color((uint8_t)((c + m) * 255), (uint8_t)(m * 255), (uint8_t)((x + m) * 255));

        text.setFillColor(color);
    };
    data.onComplete = [&text]() { text.setFillColor(sf::Color::White); };
    addAnimation(id, data);
}

void TimerManager::stopRainbow(const std::string& id) {
    m_rainbowProgress.erase(id);
    stop(id);
}

// =========================================================
// BLINK EFFECT
// =========================================================

void TimerManager::startBlink(sf::Sprite& sprite, float duration, float interval, std::function<void()> onComplete) {
    std::string id = "blink_" + std::to_string(reinterpret_cast<uintptr_t>(&sprite));
    stopBlink(id);

    BlinkData data;
    data.sprite = &sprite;
    data.interval = interval;
    data.timer = 0.f;
    data.visible = true;
    data.onComplete = onComplete;
    data.active = true;
    m_blinks[id] = data;

    float elapsed = 0.f;
    addEveryFrame(id, [this, id, &sprite, duration, &elapsed](float dt) {
        auto it = m_blinks.find(id);
        if (it == m_blinks.end() || !it->second.active) return;

        auto& data = it->second;
        if (!data.sprite) return;

        elapsed += dt;
        if (elapsed >= duration) {
            sprite.setColor(sf::Color(255, 255, 255, 255));
            if (data.onComplete) data.onComplete();
            stopBlink(id);
            return;
        }

        data.timer += dt;
        if (data.timer >= data.interval) {
            data.timer = 0.f;
            data.visible = !data.visible;
            uint8_t alpha = data.visible ? 255 : 0;
            sf::Color color = sprite.getColor();
            sprite.setColor(sf::Color(color.r, color.g, color.b, alpha));
        }
    });
}

void TimerManager::startBlink(sf::Text& text, float duration, float interval, std::function<void()> onComplete) {
    std::string id = "blink_text_" + std::to_string(reinterpret_cast<uintptr_t>(&text));
    stopBlink(id);

    BlinkData data;
    data.text = &text;
    data.interval = interval;
    data.timer = 0.f;
    data.visible = true;
    data.onComplete = onComplete;
    data.active = true;
    m_blinks[id] = data;

    float elapsed = 0.f;
    addEveryFrame(id, [this, id, &text, duration, &elapsed](float dt) {
        auto it = m_blinks.find(id);
        if (it == m_blinks.end() || !it->second.active) return;

        auto& data = it->second;
        if (!data.text) return;

        elapsed += dt;
        if (elapsed >= duration) {
            sf::Color color = text.getFillColor();
            text.setFillColor(sf::Color(color.r, color.g, color.b, 255));
            if (data.onComplete) data.onComplete();
            stopBlink(id);
            return;
        }

        data.timer += dt;
        if (data.timer >= data.interval) {
            data.timer = 0.f;
            data.visible = !data.visible;
            uint8_t alpha = data.visible ? 255 : 0;
            sf::Color color = text.getFillColor();
            text.setFillColor(sf::Color(color.r, color.g, color.b, alpha));
        }
    });
}

void TimerManager::stopBlink(const std::string& id) {
    auto it = m_blinks.find(id);
    if (it != m_blinks.end()) {
        if (it->second.sprite) it->second.sprite->setColor(sf::Color(255, 255, 255, 255));
        if (it->second.text) it->second.text->setFillColor(sf::Color(255, 255, 255, 255));
        m_blinks.erase(it);
    }
    stop(id);
}

// =========================================================
// FLIP EFFECT
// =========================================================

void TimerManager::flipHorizontal(sf::Sprite& sprite, float duration, std::function<void()> onComplete) {
    sf::Vector2f originalScale = sprite.getScale();
    AnimationData data;
    data.duration = duration;
    data.onUpdate = [&sprite, originalScale](float progress, float eased) {
        float scale = originalScale.x * (1.f - eased * 2.f);
        if (scale < 0) scale = -scale;
        if (scale < 0.01f) scale = 0.01f;
        sprite.setScale({scale, originalScale.y});
    };
    data.onComplete = [&sprite, originalScale, onComplete]() {
        sprite.setScale(originalScale);
        if (onComplete) onComplete();
    };
    addAnimation("flipH_" + std::to_string(reinterpret_cast<uintptr_t>(&sprite)), data);
}

void TimerManager::flipHorizontal(sf::Text& text, float duration, std::function<void()> onComplete) {
    sf::Vector2f originalScale = text.getScale();
    AnimationData data;
    data.duration = duration;
    data.onUpdate = [&text, originalScale](float progress, float eased) {
        float scale = originalScale.x * (1.f - eased * 2.f);
        if (scale < 0) scale = -scale;
        if (scale < 0.01f) scale = 0.01f;
        text.setScale({scale, originalScale.y});
    };
    data.onComplete = [&text, originalScale, onComplete]() {
        text.setScale(originalScale);
        if (onComplete) onComplete();
    };
    addAnimation("flipH_text_" + std::to_string(reinterpret_cast<uintptr_t>(&text)), data);
}

void TimerManager::flipVertical(sf::Sprite& sprite, float duration, std::function<void()> onComplete) {
    sf::Vector2f originalScale = sprite.getScale();
    AnimationData data;
    data.duration = duration;
    data.onUpdate = [&sprite, originalScale](float progress, float eased) {
        float scale = originalScale.y * (1.f - eased * 2.f);
        if (scale < 0) scale = -scale;
        if (scale < 0.01f) scale = 0.01f;
        sprite.setScale({originalScale.x, scale});
    };
    data.onComplete = [&sprite, originalScale, onComplete]() {
        sprite.setScale(originalScale);
        if (onComplete) onComplete();
    };
    addAnimation("flipV_" + std::to_string(reinterpret_cast<uintptr_t>(&sprite)), data);
}

void TimerManager::flipVertical(sf::Text& text, float duration, std::function<void()> onComplete) {
    sf::Vector2f originalScale = text.getScale();
    AnimationData data;
    data.duration = duration;
    data.onUpdate = [&text, originalScale](float progress, float eased) {
        float scale = originalScale.y * (1.f - eased * 2.f);
        if (scale < 0) scale = -scale;
        if (scale < 0.01f) scale = 0.01f;
        text.setScale({originalScale.x, scale});
    };
    data.onComplete = [&text, originalScale, onComplete]() {
        text.setScale(originalScale);
        if (onComplete) onComplete();
    };
    addAnimation("flipV_text_" + std::to_string(reinterpret_cast<uintptr_t>(&text)), data);
}

// =========================================================
// WOBBLE EFFECT
// =========================================================

void TimerManager::startWobble(sf::Sprite& sprite, float duration, float intensity, float frequency, std::function<void()> onComplete) {
    std::string id = "wobble_" + std::to_string(reinterpret_cast<uintptr_t>(&sprite));
    stopWobble(id);

    WobbleData data;
    data.sprite = &sprite;
    data.originalScaleX = sprite.getScale().x;
    data.originalScaleY = sprite.getScale().y;
    data.intensity = intensity;
    data.frequency = frequency;
    data.time = 0.f;
    data.onComplete = onComplete;
    data.active = true;
    m_wobbles[id] = data;

    addEveryFrame(id, [this, id, &sprite, duration](float dt) {
        auto it = m_wobbles.find(id);
        if (it == m_wobbles.end() || !it->second.active) return;

        auto& data = it->second;
        if (!data.sprite) return;

        data.time += dt;
        if (data.time >= duration) {
            sprite.setScale({data.originalScaleX, data.originalScaleY});
            if (data.onComplete) data.onComplete();
            stopWobble(id);
            return;
        }

        float progress = data.time / duration;
        float intensityFactor = 1.f - progress;
        float wobbleX = 1.f + std::sin(data.time * data.frequency * 2 * 3.14159f) * data.intensity * intensityFactor;
        float wobbleY = 1.f + std::cos(data.time * data.frequency * 1.7f * 2 * 3.14159f) * data.intensity * intensityFactor;
        sprite.setScale({data.originalScaleX * wobbleX, data.originalScaleY * wobbleY});
    });
}

void TimerManager::startWobble(sf::Text& text, float duration, float intensity, float frequency, std::function<void()> onComplete) {
    std::string id = "wobble_text_" + std::to_string(reinterpret_cast<uintptr_t>(&text));
    stopWobble(id);

    WobbleData data;
    data.text = &text;
    data.originalScaleX = text.getScale().x;
    data.originalScaleY = text.getScale().y;
    data.intensity = intensity;
    data.frequency = frequency;
    data.time = 0.f;
    data.onComplete = onComplete;
    data.active = true;
    m_wobbles[id] = data;

    addEveryFrame(id, [this, id, &text, duration](float dt) {
        auto it = m_wobbles.find(id);
        if (it == m_wobbles.end() || !it->second.active) return;

        auto& data = it->second;
        if (!data.text) return;

        data.time += dt;
        if (data.time >= duration) {
            text.setScale({data.originalScaleX, data.originalScaleY});
            if (data.onComplete) data.onComplete();
            stopWobble(id);
            return;
        }

        float progress = data.time / duration;
        float intensityFactor = 1.f - progress;
        float wobbleX = 1.f + std::sin(data.time * data.frequency * 2 * 3.14159f) * data.intensity * intensityFactor;
        float wobbleY = 1.f + std::cos(data.time * data.frequency * 1.7f * 2 * 3.14159f) * data.intensity * intensityFactor;
        text.setScale({data.originalScaleX * wobbleX, data.originalScaleY * wobbleY});
    });
}

void TimerManager::stopWobble(const std::string& id) {
    auto it = m_wobbles.find(id);
    if (it != m_wobbles.end()) {
        if (it->second.sprite) it->second.sprite->setScale({it->second.originalScaleX, it->second.originalScaleY});
        if (it->second.text) it->second.text->setScale({it->second.originalScaleX, it->second.originalScaleY});
        m_wobbles.erase(it);
    }
    stop(id);
}

// =========================================================
// TYPEWRITER EFFECT
// =========================================================

void TimerManager::startTypewriter(sf::Text& text, const std::string& finalText, float timePerChar, std::function<void()> onComplete) {
    std::string id = "typewriter_" + std::to_string(reinterpret_cast<uintptr_t>(&text));
    stopTypewriter(id);

    TypewriterData data;
    data.text = &text;
    data.fullText = finalText;
    data.currentText = "";
    data.timePerChar = timePerChar;
    data.timer = 0.f;
    data.index = 0;
    data.onComplete = onComplete;
    data.active = true;
    m_typewriters[id] = data;

    addEveryFrame(id, [this, id, &text](float dt) {
        auto it = m_typewriters.find(id);
        if (it == m_typewriters.end() || !it->second.active) return;

        auto& data = it->second;
        if (!data.text) return;

        data.timer += dt;
        if (data.timer >= data.timePerChar && data.index < data.fullText.length()) {
            data.timer = 0.f;
            data.currentText += data.fullText[data.index];
            text.setString(data.currentText);
            data.index++;
            if (data.index >= data.fullText.length() && data.onComplete) {
                data.onComplete();
            }
        }
    });
}

void TimerManager::startTypewriter(sf::Text& text, float timePerChar, std::function<void()> onComplete) {
    startTypewriter(text, text.getString().toAnsiString(), timePerChar, onComplete);
}

void TimerManager::stopTypewriter(const std::string& id) {
    auto it = m_typewriters.find(id);
    if (it != m_typewriters.end()) {
        if (it->second.text) it->second.text->setString(it->second.fullText);
        m_typewriters.erase(it);
    }
    stop(id);
}

void TimerManager::setTypewriterText(const std::string& id, const std::string& text) {
    auto it = m_typewriters.find(id);
    if (it != m_typewriters.end() && it->second.text) {
        it->second.fullText = text;
        it->second.currentText = "";
        it->second.index = 0;
        it->second.text->setString("");
    }
}

// =========================================================
// TRAIL EFFECT
// =========================================================

void TimerManager::startSpriteTrail(sf::Sprite& sprite, Effects::Trail& trailSystem, const std::string& trailName, float updateInterval) {
    std::string id = "trail_" + std::to_string(reinterpret_cast<uintptr_t>(&sprite));
    stopTrail(id);

    trailSystem.addTrail(trailName, Effects::TrailRenderType::Ribbon, sf::Color::White, sf::Color::Transparent, 0.5f, 8.f, 50);
    trailSystem.setActive(trailName, true);

    TrailEffectData data;
    data.trailName = trailName;
    data.trailSystem = &trailSystem;
    data.sprite = &sprite;
    data.active = true;
    m_trailEffects[id] = data;

    float timer = 0.f;
    addEveryFrame(id, [this, id, &sprite, trailName, &trailSystem, updateInterval, &timer](float dt) {
        auto it = m_trailEffects.find(id);
        if (it == m_trailEffects.end() || !it->second.active) return;

        timer += dt;
        if (timer >= updateInterval) {
            timer = 0.f;
            trailSystem.setPosition(trailName, sprite.getPosition());
        }
        trailSystem.update(dt);
    });
}

void TimerManager::startTextTrail(sf::Text& text, Effects::Trail& trailSystem, const std::string& trailName, float updateInterval) {
    std::string id = "trail_text_" + std::to_string(reinterpret_cast<uintptr_t>(&text));
    stopTrail(id);

    trailSystem.addTrail(trailName, Effects::TrailRenderType::Ribbon, sf::Color::White, sf::Color::Transparent, 0.5f, 8.f, 50);
    trailSystem.setActive(trailName, true);

    TrailEffectData data;
    data.trailName = trailName;
    data.trailSystem = &trailSystem;
    data.text = &text;
    data.active = true;
    m_trailEffects[id] = data;

    float timer = 0.f;
    addEveryFrame(id, [this, id, &text, trailName, &trailSystem, updateInterval, &timer](float dt) {
        auto it = m_trailEffects.find(id);
        if (it == m_trailEffects.end() || !it->second.active) return;

        timer += dt;
        if (timer >= updateInterval) {
            timer = 0.f;
            trailSystem.setPosition(trailName, text.getPosition());
        }
        trailSystem.update(dt);
    });
}

void TimerManager::stopTrail(const std::string& id) {
    auto it = m_trailEffects.find(id);
    if (it != m_trailEffects.end()) {
        if (it->second.trailSystem) {
            it->second.trailSystem->removeTrail(it->second.trailName);
        }
        m_trailEffects.erase(it);
    }
    stop(id);
}

// =========================================================
// ANIMATIONS TEXT AVEC TEXT EFFECT
// =========================================================

void TimerManager::startTextTypewriter(Effects::TextEffect& textEffect, const std::string& textName, float timePerChar, std::function<void()> onComplete) {
    textEffect.setType(textName, Effects::TextEffectType::Typewriter);
    textEffect.setTypeDelay(textName, timePerChar);
    textEffect.setOnComplete(textName, onComplete);
    textEffect.restart(textName);
    textEffect.setActive(textName, true);
}

void TimerManager::stopTextTypewriter(const std::string&, const std::string& textName) {
    (void)textName;
}

// =========================================================
// ANIMATIONS TEXT AVEC TEXT EFFECT (CORRIGÉ)
// =========================================================

void TimerManager::startTextWave(Effects::TextEffect& textEffect, const std::string& textName, float speed, std::function<void()> onComplete) {
    textEffect.setType(textName, Effects::TextEffectType::Wave);
    textEffect.setSpeed(textName, speed);
    textEffect.setActive(textName, true);
    textEffect.restart(textName);

    if (onComplete) {
        std::string id = "text_wave_" + textName;
        addDelay(id, 2.f, [&textEffect, textName, onComplete]() {
            textEffect.setType(textName, Effects::TextEffectType::None);
            if (onComplete) onComplete();
        });
    }
}

void TimerManager::startTextShake(Effects::TextEffect& textEffect, const std::string& textName, float intensity, float duration, std::function<void()> onComplete) {
    textEffect.setType(textName, Effects::TextEffectType::Shake);
    textEffect.setSpeed(textName, intensity);
    textEffect.setActive(textName, true);
    textEffect.restart(textName);

    if (duration > 0.f && onComplete) {
        std::string id = "text_shake_" + textName;
        addDelay(id, duration, [&textEffect, textName, onComplete]() {
            textEffect.setType(textName, Effects::TextEffectType::None);
            if (onComplete) onComplete();
        });
    }
}

void TimerManager::startTextRainbow(Effects::TextEffect& textEffect, const std::string& textName, float speed, float duration, std::function<void()> onComplete) {
    textEffect.setType(textName, Effects::TextEffectType::Rainbow);
    textEffect.setSpeed(textName, speed);
    textEffect.setActive(textName, true);
    textEffect.restart(textName);

    if (duration > 0.f && onComplete) {
        std::string id = "text_rainbow_" + textName;
        addDelay(id, duration, [&textEffect, textName, onComplete]() {
            textEffect.setType(textName, Effects::TextEffectType::None);
            textEffect.setColor(textName, sf::Color::White);
            if (onComplete) onComplete();
        });
    }
}

void TimerManager::startTextFadeIn(Effects::TextEffect& textEffect, const std::string& textName, float duration, std::function<void()> onComplete) {
    textEffect.setType(textName, Effects::TextEffectType::FadeIn);
    textEffect.setSpeed(textName, 1.f);
    textEffect.setActive(textName, true);
    textEffect.restart(textName);
    textEffect.setOnComplete(textName, onComplete);

    if (duration > 0.f) {
        std::string id = "text_fadein_" + textName;
        addDelay(id, duration, [&textEffect, textName]() {
            textEffect.setType(textName, Effects::TextEffectType::None);
        });
    }
}

void TimerManager::startTextFadeOut(Effects::TextEffect& textEffect, const std::string& textName, float duration, std::function<void()> onComplete) {
    textEffect.setType(textName, Effects::TextEffectType::FadeOut);
    textEffect.setSpeed(textName, 1.f);
    textEffect.setActive(textName, true);
    textEffect.restart(textName);
    textEffect.setOnComplete(textName, onComplete);

    if (duration > 0.f) {
        std::string id = "text_fadeout_" + textName;
        addDelay(id, duration, [&textEffect, textName]() {
            textEffect.setType(textName, Effects::TextEffectType::None);
        });
    }
}

void TimerManager::startTextBounce(Effects::TextEffect& textEffect, const std::string& textName, float speed, std::function<void()> onComplete) {
    textEffect.setType(textName, Effects::TextEffectType::Bounce);
    textEffect.setSpeed(textName, speed);
    textEffect.setActive(textName, true);
    textEffect.restart(textName);

    if (onComplete) {
        std::string id = "text_bounce_" + textName;
        addDelay(id, 2.f, [&textEffect, textName, onComplete]() {
            textEffect.setType(textName, Effects::TextEffectType::None);
            if (onComplete) onComplete();
        });
    }
}

void TimerManager::startTextGlitch(Effects::TextEffect& textEffect, const std::string& textName, float intensity, float duration, std::function<void()> onComplete) {
    textEffect.setGlitch(textName, true, intensity);
    textEffect.setType(textName, Effects::TextEffectType::Glitch);
    textEffect.setActive(textName, true);
    textEffect.restart(textName);

    if (duration > 0.f && onComplete) {
        std::string id = "text_glitch_" + textName;
        addDelay(id, duration, [&textEffect, textName, onComplete]() {
            textEffect.setGlitch(textName, false, 0.f);
            textEffect.setType(textName, Effects::TextEffectType::None);
            if (onComplete) onComplete();
        });
    }
}

void TimerManager::startTextNeon(Effects::TextEffect& textEffect, const std::string& textName, const sf::Color& color, float pulseSpeed, float duration, std::function<void()> onComplete) {
    textEffect.setNeon(textName, true, color, pulseSpeed);
    textEffect.setType(textName, Effects::TextEffectType::Neon);
    textEffect.setActive(textName, true);
    textEffect.restart(textName);

    if (duration > 0.f && onComplete) {
        std::string id = "text_neon_" + textName;
        addDelay(id, duration, [&textEffect, textName, onComplete]() {
            textEffect.setNeon(textName, false, sf::Color::Cyan, 2.f);
            textEffect.setType(textName, Effects::TextEffectType::None);
            if (onComplete) onComplete();
        });
    }
}

void TimerManager::startTextGradient(Effects::TextEffect& textEffect, const std::string& textName, const sf::Color& startColor, const sf::Color& endColor, bool horizontal, float duration, std::function<void()> onComplete) {
    textEffect.setGradient(textName, true, startColor, endColor, horizontal);
    textEffect.setType(textName, Effects::TextEffectType::Gradient);
    textEffect.setActive(textName, true);
    textEffect.restart(textName);

    if (duration > 0.f && onComplete) {
        std::string id = "text_gradient_" + textName;
        addDelay(id, duration, [&textEffect, textName, onComplete]() {
            textEffect.setGradient(textName, false, sf::Color::White, sf::Color::White, true);
            textEffect.setType(textName, Effects::TextEffectType::None);
            if (onComplete) onComplete();
        });
    }
}

void TimerManager::startTextPopUp(Effects::TextEffect& textEffect, const std::string& textName, float duration, float startScale, std::function<void()> onComplete) {
    textEffect.setPopUp(textName, true, duration, startScale);
    textEffect.setActive(textName, true);
    textEffect.restart(textName);

    if (duration > 0.f && onComplete) {
        std::string id = "text_popup_" + textName;
        addDelay(id, duration, [&textEffect, textName, onComplete, duration, startScale]() {
            textEffect.setPopUp(textName, false, duration, startScale);
            if (onComplete) onComplete();
        });
    }
}
void TimerManager::stopTextPopUp(const std::string&, const std::string& textName) {
    (void)textName;
}

void TimerManager::restoreTextNormal(Effects::TextEffect& textEffect, const std::string& textName) {
    textEffect.setType(textName, Effects::TextEffectType::None);
    textEffect.setGlitch(textName, false, 0.f);
    textEffect.setNeon(textName, false, sf::Color::Cyan, 2.f);
    textEffect.setGradient(textName, false, sf::Color::White, sf::Color::White, true);
    textEffect.setPopUp(textName, false, 0.2f, 1.5f);
    textEffect.setColor(textName, sf::Color::White);
    textEffect.setActive(textName, true);
}

// =========================================================
// DEBUG
// =========================================================

std::vector<std::string> TimerManager::getTimerNames() const {
    std::vector<std::string> names;
    for (const auto& pair : m_timer) names.push_back(pair.first);
    return names;
}

void TimerManager::printTimers() const {
    std::cout << "=== Active Timers ===" << std::endl;
    for (const auto& pair : m_timer) {
        std::string state;
        switch (pair.second.state) {
            case TimerState::Running: state = "Running"; break;
            case TimerState::Paused: state = "Paused"; break;
            case TimerState::Stopped: state = "Stopped"; break;
            case TimerState::Finished: state = "Finished"; break;
            default: state = "Unknown"; break;
        }
        std::cout << "  " << pair.first << ": " << state
                  << " [" << pair.second.elapsed << "/" << pair.second.duration << "]"
                  << std::endl;
    }
    std::cout << "=====================" << std::endl;
}

void TimerManager::stopAllAnimations() {
    for (auto it = m_timer.begin(); it != m_timer.end(); ) {
        if (it->first.find("_step_") != std::string::npos ||
            it->first.find("_anim") != std::string::npos ||
            it->first.find("_seq_") != std::string::npos ||
            it->first.find("sprite_") != std::string::npos ||
            it->first.find("text_") != std::string::npos ||
            it->first.find("after_") != std::string::npos ||
            it->first.find("every_") != std::string::npos ||
            it->first.find("repeat_") != std::string::npos ||
            it->first.find("pulse_") != std::string::npos ||
            it->first.find("flash_") != std::string::npos ||
            it->first.find("sin_") != std::string::npos ||
            it->first.find("slow_time_") != std::string::npos ||
            it->first.find("fast_motion_") != std::string::npos ||
            it->first.find("time_stop_") != std::string::npos ||
            it->first.find("window_") != std::string::npos ||
            it->first.find("dvd_") != std::string::npos ||
            it->first.find("orbit_") != std::string::npos ||
            it->first.find("gravity_") != std::string::npos ||
            it->first.find("spring_") != std::string::npos ||
            it->first.find("rainbow_") != std::string::npos ||
            it->first.find("blink_") != std::string::npos ||
            it->first.find("wobble_") != std::string::npos ||
            it->first.find("typewriter_") != std::string::npos ||
            it->first.find("trail_") != std::string::npos ||
            it->first.find("scale_") != std::string::npos) {
            it = m_timer.erase(it);
        } else {
            ++it;
        }
    }
    m_timeScale = 1.f;
}

} // namespace win