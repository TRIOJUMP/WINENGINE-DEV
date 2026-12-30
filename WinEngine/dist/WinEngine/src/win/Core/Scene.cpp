// win/Core/Scene.cpp
#include <win/Core/Scene.hpp>
#include <win/Core/SceneManager.hpp>
#include <iostream>

namespace win {

// =========================================================
// ACC�S AU TRACKING
// =========================================================

std::string Scene::getPreviousSceneName() const {
    return m_sceneManager.getPreviousSceneName();
}

bool Scene::cameFromScene(const std::string& sceneName) const {
    return m_sceneManager.cameFromScene(sceneName);
}

bool Scene::cameFromOverlay() const {
    return m_sceneManager.hasPreviousOverlay();
}

bool Scene::cameFromSemiOverlay() const {
    return m_sceneManager.hasPreviousSemiOverlay();
}

std::string Scene::getPreviousOverlayName() const {
    return m_sceneManager.getPreviousOverlayName();
}

std::string Scene::getPreviousSemiOverlayName() const {
    return m_sceneManager.getPreviousSemiOverlayName();
}

std::string Scene::getCurrentSceneName() const {
    return m_sceneManager.getCurrentSceneName();
}

std::string Scene::getCurrentOverlayName() const {
    return m_sceneManager.getCurrentOverlayName();
}

std::string Scene::getCurrentSemiOverlayName() const {
    return m_sceneManager.getCurrentSemiOverlayName();
}

std::string Scene::getLastTransitionType() const {
    return m_sceneManager.getLastTransitionType();
}

float Scene::getLastTransitionTime() const {
    return m_sceneManager.getLastTransitionTime();
}

bool Scene::isFirstScene() const {
    return m_sceneManager.isFirstScene();
}

bool Scene::hasPreviousScene() const {
    return m_sceneManager.hasPreviousScene();
}

bool Scene::hasOverlay() const {
    return m_sceneManager.hasOverlay();
}

bool Scene::hasSemiOverlay() const {
    return m_sceneManager.hasSemiOverlay();
}

size_t Scene::getSceneHistorySize() const {
    return m_sceneManager.getSceneHistorySize();
}

std::string Scene::getSceneHistoryAt(size_t index) const {
    return m_sceneManager.getSceneHistoryAt(index);
}

// =========================================================
// NAVIGATION
// =========================================================

void Scene::goToScene(const std::string& name,
                       win::Effects::TransitionType type, float duration) {
    if (m_sceneManager.isTransitioning()) return;

    if (duration <= 0.f) {
        m_sceneManager.setScene(name, type);
    } else {
        m_sceneManager.transitionToScene(name, type, duration);
    }
}

void Scene::goBack(win::Effects::TransitionType type, float duration) {
    if (m_sceneManager.isTransitioning()) return;
    if (!canGoBack()) return;

    m_sceneManager.goBack(type, duration);
}

bool Scene::canGoBack() const {
    return m_sceneManager.hasBackHistory();
}

void Scene::goToSceneWithFade(const std::string& name, float duration) {
    goToScene(name, win::Effects::TransitionType::Fade, duration);
}

void Scene::goToSceneWithSlide(const std::string& name,
                                win::Effects::TransitionType direction, float duration) {
    goToScene(name, direction, duration);
}

void Scene::goToSceneWithZoom(const std::string& name,
                               win::Effects::TransitionType type, float duration) {
    goToScene(name, type, duration);
}

void Scene::goToSceneWithFlip(const std::string& name,
                               win::Effects::TransitionType type, float duration) {
    goToScene(name, type, duration);
}

void Scene::goToSceneWithCustom(const std::string& name,
                                 const std::string& transitionName, float duration) {
    if (m_transition.isPlaying()) return;
    m_transition.playCustom(transitionName, duration, [this, name, transitionName]() {
        m_sceneManager.setScene(name, transitionName);
    });
}

// =========================================================
// OVERLAY
// =========================================================

void Scene::goToOverlay(const std::string& name,
                         win::Effects::TransitionType type, float duration) {
    if (m_transition.isPlaying()) return;

    if (duration <= 0.f) {
        m_sceneManager.setOverlay(name, type);
    } else {
        m_transition.play(type, duration, [this, name, type]() {
            m_sceneManager.setOverlay(name, type);
        });
    }
}

void Scene::goToOverlayWithFade(const std::string& name, float duration) {
    goToOverlay(name, win::Effects::TransitionType::Fade, duration);
}

void Scene::goToOverlayWithSlide(const std::string& name,
                                  win::Effects::TransitionType direction, float duration) {
    goToOverlay(name, direction, duration);
}

void Scene::goToOverlayWithCustom(const std::string& name,
                                   const std::string& transitionName, float duration) {
    if (m_transition.isPlaying()) return;
    m_transition.playCustom(transitionName, duration, [this, name, transitionName]() {
        m_sceneManager.setOverlay(name, transitionName);
    });
}

void Scene::closeOverlay(win::Effects::TransitionType type, float duration) {
    if (m_transition.isPlaying()) return;

    if (duration <= 0.f) {
        m_sceneManager.closeOverlay(type);
    } else {
        m_transition.play(type, duration, [this]() {
            m_sceneManager.closeOverlay();
        });
    }
}

void Scene::closeOverlayWithFade(float duration) {
    closeOverlay(win::Effects::TransitionType::Fade, duration);
}

void Scene::closeOverlayWithSlide(win::Effects::TransitionType direction, float duration) {
    closeOverlay(direction, duration);
}

void Scene::closeOverlayWithCustom(const std::string& transitionName, float duration) {
    if (m_transition.isPlaying()) return;
    m_transition.playCustom(transitionName, duration, [this, transitionName]() {
        m_sceneManager.closeOverlay();
    });
}

// =========================================================
// SEMI-OVERLAY
// =========================================================

void Scene::goToSemiOverlay(const std::string& name,
                             win::Effects::TransitionType type, float duration) {
    if (m_transition.isPlaying()) return;

    if (duration <= 0.f) {
        m_sceneManager.setSemiOverlay(name);
    } else {
        m_transition.play(type, duration, [this, name]() {
            m_sceneManager.setSemiOverlay(name);
        });
    }
}

void Scene::goToSemiOverlayWithFade(const std::string& name, float duration) {
    goToSemiOverlay(name, win::Effects::TransitionType::Fade, duration);
}

void Scene::goToSemiOverlayWithSlide(const std::string& name,
                                      win::Effects::TransitionType direction, float duration) {
    goToSemiOverlay(name, direction, duration);
}

void Scene::goToSemiOverlayWithCustom(const std::string& name,
                                       const std::string& transitionName, float duration) {
    if (m_transition.isPlaying()) return;
    m_transition.playCustom(transitionName, duration, [this, name, transitionName]() {
        m_sceneManager.setSemiOverlay(name);
    });
}

void Scene::closeSemiOverlay(win::Effects::TransitionType type, float duration) {
    if (m_transition.isPlaying()) {
        m_sceneManager.closeSemiOverlay();
        return;
    }

    if (duration <= 0.f) {
        m_sceneManager.closeSemiOverlay();
    } else {
        m_transition.play(type, duration, [this]() {
            m_sceneManager.closeSemiOverlay();
        });
    }
}

void Scene::closeSemiOverlayWithFade(float duration) {
    closeSemiOverlay(win::Effects::TransitionType::Fade, duration);
}

void Scene::closeSemiOverlayWithSlide(win::Effects::TransitionType direction, float duration) {
    closeSemiOverlay(direction, duration);
}

void Scene::closeSemiOverlayWithCustom(const std::string& transitionName, float duration) {
    if (m_transition.isPlaying()) {
        m_sceneManager.closeSemiOverlay();
        return;
    }
    m_transition.playCustom(transitionName, duration, [this, transitionName]() {
        m_sceneManager.closeSemiOverlay();
    });
}

Scene::~Scene() {
    m_sceneManager.unregisterScene(this);
}

} // namespace win