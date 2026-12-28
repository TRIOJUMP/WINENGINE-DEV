// win/Core/SceneManager.cpp
#include <win/Core/SceneManager.hpp>
#include <win/Input/InputManager.hpp>
#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace win {

SceneManager::SceneManager() {
    m_lastSceneChangeTime = std::chrono::steady_clock::now();
    m_transition.init(1920, 1080);
}

SceneManager::~SceneManager() { clear(); }

// =========================================================
// UTILITAIRES PRIVÉS
// =========================================================

std::string SceneManager::getSceneName(Scene* scene) const {
    if (!scene) return "";
    for (const auto& p : m_registry) {
        if (p.second == scene) return p.first;
    }
    return "unknown";
}

std::string SceneManager::transitionTypeToString(win::Effects::TransitionType type) const {
    switch (type) {
        case win::Effects::TransitionType::Fade:            return "Fade";
        case win::Effects::TransitionType::SlideLeft:       return "SlideLeft";
        case win::Effects::TransitionType::SlideRight:      return "SlideRight";
        case win::Effects::TransitionType::SlideUp:         return "SlideUp";
        case win::Effects::TransitionType::SlideDown:       return "SlideDown";
        case win::Effects::TransitionType::ZoomIn:          return "ZoomIn";
        case win::Effects::TransitionType::ZoomOut:         return "ZoomOut";
        case win::Effects::TransitionType::Wipe:            return "Wipe";
        case win::Effects::TransitionType::CircleWipe:      return "CircleWipe";
        case win::Effects::TransitionType::Flash:           return "Flash";
        case win::Effects::TransitionType::FlipHorizontal:  return "FlipHorizontal";
        case win::Effects::TransitionType::FlipVertical:    return "FlipVertical";
        case win::Effects::TransitionType::Rotate:          return "Rotate";
        case win::Effects::TransitionType::Blur:            return "Blur";
        case win::Effects::TransitionType::Mosaic:          return "Mosaic";
        case win::Effects::TransitionType::RadialWipe:      return "RadialWipe";
        case win::Effects::TransitionType::CrossFade:       return "CrossFade";
        case win::Effects::TransitionType::Shatter:         return "Shatter";
        case win::Effects::TransitionType::Curtains:        return "Curtains";
        case win::Effects::TransitionType::Blinds:          return "Blinds";
        case win::Effects::TransitionType::GlitchTear:      return "GlitchTear";
        case win::Effects::TransitionType::DiamondWipe:     return "DiamondWipe";
        case win::Effects::TransitionType::SplitHorizontal: return "SplitHorizontal";
        case win::Effects::TransitionType::SplitVertical:   return "SplitVertical";
        case win::Effects::TransitionType::TVShutdown:      return "TVShutdown";
        case win::Effects::TransitionType::IrisBox:         return "IrisBox";
        case win::Effects::TransitionType::Dissolve:        return "Dissolve";
        case win::Effects::TransitionType::Custom:          return "Custom";
        default: return "Unknown";
    }
}

void SceneManager::addToHistory(std::vector<std::string>& history, const std::string& name) {
    if (name.empty()) return;
    if (!history.empty() && history.back() == name) return;
    history.push_back(name);
    while (history.size() > m_maxHistorySize) {
        history.erase(history.begin());
    }
}

void SceneManager::updateTiming() {
    auto now = std::chrono::steady_clock::now();
    m_lastTransitionTime = std::chrono::duration<float>(now - m_lastSceneChangeTime).count();
    m_lastSceneChangeTime = now;
}

void SceneManager::processPendingActions() {
    if (m_pendingActions.empty() || m_isUpdating || m_isHandlingEvent) return;

    std::vector<PendingAction> actions = std::move(m_pendingActions);
    m_pendingActions.clear();

    for (const auto& a : actions) {
        switch (a.type) {
            case PendingActionType::SetScenePtr:
                if (a.scenePtr) applySetScene(*a.scenePtr, a.transitionStr);
                break;
            case PendingActionType::SetSceneName:
                if (Scene* s = getScene(a.targetName)) applySetScene(*s, a.transitionStr);
                else std::cerr << "[SceneManager] Error: Scene '" << a.targetName << "' not registered!" << std::endl;
                break;
            case PendingActionType::TransitionToScene:
                transitionToScene(a.targetName, a.transitionType, a.duration);
                break;
            case PendingActionType::GoBack:
                goBack(a.transitionType, a.duration);
                break;
            case PendingActionType::SetOverlayPtr:
                applySetOverlay(a.scenePtr, a.transitionStr);
                break;
            case PendingActionType::SetOverlayName:
                applySetOverlay(getScene(a.targetName), a.transitionStr);
                break;
            case PendingActionType::ToggleOverlay:
                toggleOverlay(a.targetName);
                break;
            case PendingActionType::CloseOverlay:
                applyCloseOverlay(a.transitionStr);
                break;
            case PendingActionType::SetSemiOverlayPtr:
                applySetSemiOverlay(a.scenePtr, a.transitionStr);
                break;
            case PendingActionType::SetSemiOverlayName:
                applySetSemiOverlay(getScene(a.targetName), a.transitionStr);
                break;
            case PendingActionType::ToggleSemiOverlay:
                toggleSemiOverlay(a.targetName);
                break;
            case PendingActionType::CloseSemiOverlay:
                applyCloseSemiOverlay(a.transitionStr);
                break;
        }
    }
}

// =========================================================
// ENREGISTREMENT
// =========================================================

void SceneManager::registerScene(const std::string& name, Scene& scene) {
    m_registry[name] = &scene;
}

Scene* SceneManager::getScene(const std::string& name) {
    auto it = m_registry.find(name);
    return (it != m_registry.end()) ? it->second : nullptr;
}

bool SceneManager::isRegistered(const std::string& name) const {
    return m_registry.find(name) != m_registry.end();
}

void SceneManager::unregisterScene(const std::string& name) {
    auto it = m_registry.find(name);
    if (it != m_registry.end()) {
        if (m_currentScene == it->second) {
            std::cerr << "Warning: Cannot unregister current scene: " << name << std::endl;
            return;
        }
        if (m_overlayScene == it->second)     m_overlayScene = nullptr;
        if (m_semiOverlayScene == it->second) m_semiOverlayScene = nullptr;
        m_registry.erase(it);
    }
}

void SceneManager::unregisterScene(Scene* scene) {
    if (!scene) return;
    if (m_currentScene == scene) {
        m_currentScene = nullptr;
        m_isSwitchingWithTransition = false;
        m_transition.stop();
    }
    if (m_overlayScene == scene)     m_overlayScene = nullptr;
    if (m_semiOverlayScene == scene) m_semiOverlayScene = nullptr;

    for (auto it = m_registry.begin(); it != m_registry.end(); ) {
        if (it->second == scene) it = m_registry.erase(it);
        else ++it;
    }
}

std::vector<std::string> SceneManager::getRegisteredSceneNames() const {
    std::vector<std::string> names;
    names.reserve(m_registry.size());
    for (const auto& p : m_registry) {
        names.push_back(p.first);
    }
    return names;
}

// =========================================================
// SCÈNE PRINCIPALE
// =========================================================

void SceneManager::applySetScene(Scene& scene, const std::string& transitionType) {
    if (m_currentScene == &scene) return;

    std::string oldName = m_currentSceneName;

    if (m_onSceneTransition && m_currentScene) {
        m_onSceneTransition(m_currentSceneName, false);
    }

    if (m_currentScene) {
        m_currentScene->stopTransition();
        m_currentScene->onBecomeInactive();
        m_currentScene->onExit();
    }

    m_previousSceneName = m_currentSceneName;
    m_currentScene = &scene;
    m_currentSceneName = getSceneName(m_currentScene);
    m_lastTransitionType = transitionType;
    updateTiming();

    addToHistory(m_sceneHistory, m_currentSceneName);

    if (m_onSceneChanged) {
        m_onSceneChanged(oldName, m_currentSceneName);
    }

    m_currentScene->onEnter();
    m_currentScene->onBecomeActive();

    if (m_pendingReturnCallback) {
        m_pendingReturnCallback = false;
        m_currentScene->onSceneReturn();
    }

    if (m_onSceneTransition) {
        m_onSceneTransition(m_currentSceneName, true);
    }

    std::cout << "[SceneManager] Scene changed: '"
              << (oldName.empty() ? "[NONE]" : oldName)
              << "' -> '" << m_currentSceneName << "'"
              << (transitionType.empty() ? "" : " (transition: " + transitionType + ")")
              << std::endl;
}

void SceneManager::setScene(Scene& scene, const std::string& transitionType) {
    if (m_isUpdating || m_isHandlingEvent) {
        PendingAction a;
        a.type = PendingActionType::SetScenePtr;
        a.scenePtr = &scene;
        a.transitionStr = transitionType;
        m_pendingActions.push_back(std::move(a));
        return;
    }
    applySetScene(scene, transitionType);
}

void SceneManager::setScene(const std::string& name, const std::string& transitionType) {
    if (m_isUpdating || m_isHandlingEvent) {
        PendingAction a;
        a.type = PendingActionType::SetSceneName;
        a.targetName = name;
        a.transitionStr = transitionType;
        m_pendingActions.push_back(std::move(a));
        return;
    }
    Scene* s = getScene(name);
    if (s) {
        applySetScene(*s, transitionType);
    } else {
        std::cerr << "[SceneManager] Error: Scene '" << name << "' not registered!" << std::endl;
    }
}

void SceneManager::setScene(const std::string& name, win::Effects::TransitionType type, float duration) {
    if (duration > 0.f && m_currentScene != nullptr) {
        transitionToScene(name, type, duration);
        return;
    }
    setScene(name, transitionTypeToString(type));
}

void SceneManager::transitionToScene(const std::string& name,
                                     win::Effects::TransitionType type,
                                     float duration) {
    if (m_isUpdating || m_isHandlingEvent) {
        PendingAction a;
        a.type = PendingActionType::TransitionToScene;
        a.targetName = name;
        a.transitionType = type;
        a.duration = duration;
        m_pendingActions.push_back(std::move(a));
        return;
    }

    Scene* target = getScene(name);
    if (!target) {
        std::cerr << "[SceneManager] Error: Scene '" << name << "' not registered!" << std::endl;
        return;
    }
    if (target == m_currentScene || m_isSwitchingWithTransition) {
        return;
    }

    if (duration <= 0.f || !m_currentScene) {
        applySetScene(*target, transitionTypeToString(type));
        return;
    }

    m_isSwitchingWithTransition = true;
    const float halfDur = std::max(0.05f, duration * 0.5f);
    const std::string typeStr = transitionTypeToString(type);

    auto onOutComplete = [this, name, typeStr, halfDur]() {
        if (Scene* next = getScene(name)) {
            applySetScene(*next, typeStr);
        }
        m_transition.playFadeIn(halfDur, [this]() {
            m_isSwitchingWithTransition = false;
        });
    };

    if (type == win::Effects::TransitionType::Fade) {
        m_transition.playFadeOut(halfDur, onOutComplete);
    } else {
        m_transition.play(type, halfDur, onOutComplete);
    }
}

void SceneManager::requestScene(const std::string& name, const std::string& transitionType) {
    PendingAction a;
    a.type = PendingActionType::SetSceneName;
    a.targetName = name;
    a.transitionStr = transitionType;
    m_pendingActions.push_back(std::move(a));
}

bool SceneManager::isTransitioning() const {
    return m_isSwitchingWithTransition ||
           m_transition.isPlaying() ||
           (m_currentScene && m_currentScene->isTransitionPlaying()) ||
           (m_overlayScene && m_overlayScene->isTransitionPlaying()) ||
           (m_semiOverlayScene && m_semiOverlayScene->isTransitionPlaying());
}

std::string SceneManager::getSceneHistoryAt(size_t index) const {
    if (index < m_sceneHistory.size()) {
        return m_sceneHistory[index];
    }
    return "";
}

void SceneManager::clearSceneHistory() {
    m_sceneHistory.clear();
    if (!m_currentSceneName.empty()) {
        m_sceneHistory.push_back(m_currentSceneName);
    }
}

bool SceneManager::goBack(win::Effects::TransitionType type, float duration) {
    if (m_isSwitchingWithTransition || m_sceneHistory.size() < 2) return false;

    if (m_isUpdating || m_isHandlingEvent) {
        PendingAction a;
        a.type = PendingActionType::GoBack;
        a.transitionType = type;
        a.duration = duration;
        m_pendingActions.push_back(std::move(a));
        return true;
    }

    std::string previousScene = m_sceneHistory[m_sceneHistory.size() - 2];
    if (!isRegistered(previousScene)) return false;

    m_sceneHistory.pop_back();
    m_pendingReturnCallback = true;

    if (duration > 0.f && m_currentScene != nullptr) {
        transitionToScene(previousScene, type, duration);
    } else {
        setScene(previousScene, type);
    }
    return true;
}

// =========================================================
// OVERLAY
// =========================================================

void SceneManager::applySetOverlay(Scene* scene, const std::string& transitionType) {
    if (m_overlayScene == scene) return;

    std::string oldName = m_currentOverlayName;
    bool hadOverlay = (m_overlayScene != nullptr);

    if (m_overlayScene) {
        m_overlayScene->stopTransition();
        m_overlayScene->onBecomeInactive();
        m_overlayScene->onExit();
    }

    m_previousOverlayName = m_currentOverlayName;
    m_overlayScene = scene;
    m_currentOverlayName = getSceneName(m_overlayScene);

    addToHistory(m_overlayHistory, m_currentOverlayName);

    if (m_onOverlayChanged) {
        m_onOverlayChanged(oldName, m_currentOverlayName);
    }

    if (m_overlayScene) {
        if (!hadOverlay && m_currentScene && !m_semiOverlayScene) {
            m_currentScene->onBecomeInactive();
        }
        m_overlayScene->onEnter();
        m_overlayScene->onBecomeActive();
    } else if (hadOverlay && m_currentScene && !m_semiOverlayScene) {
        m_currentScene->onBecomeActive();
    }

    std::cout << "[SceneManager] Overlay changed: '"
              << (oldName.empty() ? "[NONE]" : oldName)
              << "' -> '" << m_currentOverlayName << "'"
              << (transitionType.empty() ? "" : " (transition: " + transitionType + ")")
              << std::endl;
}

void SceneManager::setOverlay(Scene* scene, const std::string& transitionType) {
    if (m_isUpdating || m_isHandlingEvent) {
        PendingAction a;
        a.type = PendingActionType::SetOverlayPtr;
        a.scenePtr = scene;
        a.transitionStr = transitionType;
        m_pendingActions.push_back(std::move(a));
        return;
    }
    applySetOverlay(scene, transitionType);
}

void SceneManager::setOverlay(const std::string& name, const std::string& transitionType) {
    if (m_isUpdating || m_isHandlingEvent) {
        PendingAction a;
        a.type = PendingActionType::SetOverlayName;
        a.targetName = name;
        a.transitionStr = transitionType;
        m_pendingActions.push_back(std::move(a));
        return;
    }
    applySetOverlay(getScene(name), transitionType);
}

void SceneManager::setOverlay(const std::string& name, win::Effects::TransitionType type) {
    setOverlay(name, transitionTypeToString(type));
}

void SceneManager::toggleOverlay(const std::string& name) {
    if (m_isUpdating || m_isHandlingEvent) {
        PendingAction a;
        a.type = PendingActionType::ToggleOverlay;
        a.targetName = name;
        m_pendingActions.push_back(std::move(a));
        return;
    }
    if (m_overlayScene && m_currentOverlayName == name) {
        applyCloseOverlay("");
    } else {
        applySetOverlay(getScene(name), "");
    }
}

void SceneManager::applyCloseOverlay(const std::string& transitionType) {
    (void)transitionType;
    if (!m_overlayScene) return;

    std::string oldName = m_currentOverlayName;

    m_overlayScene->stopTransition();
    m_overlayScene->onBecomeInactive();
    m_overlayScene->onExit();

    m_previousOverlayName = m_currentOverlayName;
    m_overlayScene = nullptr;
    m_currentOverlayName = "";

    if (m_onOverlayChanged) {
        m_onOverlayChanged(oldName, "");
    }

    if (m_currentScene && !m_semiOverlayScene) {
        m_currentScene->onBecomeActive();
    }

    std::cout << "[SceneManager] Overlay closed: '" << oldName << "'" << std::endl;
}

void SceneManager::closeOverlay(const std::string& transitionType) {
    if (m_isUpdating || m_isHandlingEvent) {
        PendingAction a;
        a.type = PendingActionType::CloseOverlay;
        a.transitionStr = transitionType;
        m_pendingActions.push_back(std::move(a));
        return;
    }
    applyCloseOverlay(transitionType);
}

void SceneManager::closeOverlay(win::Effects::TransitionType type) {
    closeOverlay(transitionTypeToString(type));
}

void SceneManager::requestOverlay(const std::string& name) {
    PendingAction a;
    a.type = PendingActionType::SetOverlayName;
    a.targetName = name;
    m_pendingActions.push_back(std::move(a));
}

void SceneManager::requestCloseOverlay() {
    PendingAction a;
    a.type = PendingActionType::CloseOverlay;
    m_pendingActions.push_back(std::move(a));
}

// =========================================================
// SEMI-OVERLAY
// =========================================================

void SceneManager::applySetSemiOverlay(Scene* scene, const std::string& transitionType) {
    if (m_semiOverlayScene == scene) return;

    std::string oldName = m_currentSemiOverlayName;
    bool hadSemiOverlay = (m_semiOverlayScene != nullptr);

    if (m_semiOverlayScene) {
        m_semiOverlayScene->stopTransition();
        m_semiOverlayScene->onBecomeInactive();
        m_semiOverlayScene->onExit();
    }

    m_previousSemiOverlayName = m_currentSemiOverlayName;
    m_semiOverlayScene = scene;
    m_currentSemiOverlayName = getSceneName(m_semiOverlayScene);

    addToHistory(m_semiOverlayHistory, m_currentSemiOverlayName);

    if (m_onSemiOverlayChanged) {
        m_onSemiOverlayChanged(oldName, m_currentSemiOverlayName);
    }

    if (m_semiOverlayScene) {
        if (!hadSemiOverlay && m_currentScene && !m_overlayScene) {
            m_currentScene->onBecomeInactive();
        }
        m_semiOverlayScene->onEnter();
        m_semiOverlayScene->onBecomeActive();
    } else if (hadSemiOverlay && m_currentScene && !m_overlayScene) {
        m_currentScene->onBecomeActive();
    }

    std::cout << "[SceneManager] SemiOverlay changed: '"
              << (oldName.empty() ? "[NONE]" : oldName)
              << "' -> '" << m_currentSemiOverlayName << "'"
              << (transitionType.empty() ? "" : " (transition: " + transitionType + ")")
              << std::endl;
}

void SceneManager::setSemiOverlay(Scene* scene, const std::string& transitionType) {
    if (m_isUpdating || m_isHandlingEvent) {
        PendingAction a;
        a.type = PendingActionType::SetSemiOverlayPtr;
        a.scenePtr = scene;
        a.transitionStr = transitionType;
        m_pendingActions.push_back(std::move(a));
        return;
    }
    applySetSemiOverlay(scene, transitionType);
}

void SceneManager::setSemiOverlay(const std::string& name, const std::string& transitionType) {
    if (m_isUpdating || m_isHandlingEvent) {
        PendingAction a;
        a.type = PendingActionType::SetSemiOverlayName;
        a.targetName = name;
        a.transitionStr = transitionType;
        m_pendingActions.push_back(std::move(a));
        return;
    }
    applySetSemiOverlay(getScene(name), transitionType);
}

void SceneManager::setSemiOverlay(const std::string& name, win::Effects::TransitionType type) {
    setSemiOverlay(name, transitionTypeToString(type));
}

void SceneManager::toggleSemiOverlay(const std::string& name) {
    if (m_isUpdating || m_isHandlingEvent) {
        PendingAction a;
        a.type = PendingActionType::ToggleSemiOverlay;
        a.targetName = name;
        m_pendingActions.push_back(std::move(a));
        return;
    }
    if (m_semiOverlayScene && m_currentSemiOverlayName == name) {
        applyCloseSemiOverlay("");
    } else {
        applySetSemiOverlay(getScene(name), "");
    }
}

void SceneManager::applyCloseSemiOverlay(const std::string& transitionType) {
    (void)transitionType;
    if (!m_semiOverlayScene) return;

    std::string oldName = m_currentSemiOverlayName;

    m_semiOverlayScene->stopTransition();
    m_semiOverlayScene->onBecomeInactive();
    m_semiOverlayScene->onExit();

    m_previousSemiOverlayName = m_currentSemiOverlayName;
    m_semiOverlayScene = nullptr;
    m_currentSemiOverlayName = "";

    if (m_onSemiOverlayChanged) {
        m_onSemiOverlayChanged(oldName, "");
    }

    if (m_currentScene && !m_overlayScene) {
        m_currentScene->onBecomeActive();
    }

    std::cout << "[SceneManager] SemiOverlay closed: '" << oldName << "'" << std::endl;
}

void SceneManager::closeSemiOverlay(const std::string& transitionType) {
    if (m_isUpdating || m_isHandlingEvent) {
        PendingAction a;
        a.type = PendingActionType::CloseSemiOverlay;
        a.transitionStr = transitionType;
        m_pendingActions.push_back(std::move(a));
        return;
    }
    applyCloseSemiOverlay(transitionType);
}

void SceneManager::closeSemiOverlay(win::Effects::TransitionType type) {
    closeSemiOverlay(transitionTypeToString(type));
}

void SceneManager::requestSemiOverlay(const std::string& name) {
    PendingAction a;
    a.type = PendingActionType::SetSemiOverlayName;
    a.targetName = name;
    m_pendingActions.push_back(std::move(a));
}

void SceneManager::requestCloseSemiOverlay() {
    PendingAction a;
    a.type = PendingActionType::CloseSemiOverlay;
    m_pendingActions.push_back(std::move(a));
}

// =========================================================
// UTILITAIRES PUBLICS
// =========================================================

void SceneManager::resetTracking() {
    m_previousSceneName.clear();
    m_currentSceneName.clear();
    m_previousOverlayName.clear();
    m_currentOverlayName.clear();
    m_previousSemiOverlayName.clear();
    m_currentSemiOverlayName.clear();
    m_lastTransitionType.clear();
    m_lastTransitionTime = 0.f;
    m_sceneHistory.clear();
    m_overlayHistory.clear();
    m_semiOverlayHistory.clear();

    if (m_currentScene) {
        m_currentSceneName = getSceneName(m_currentScene);
        m_sceneHistory.push_back(m_currentSceneName);
    }
    if (m_overlayScene) {
        m_currentOverlayName = getSceneName(m_overlayScene);
        m_overlayHistory.push_back(m_currentOverlayName);
    }
    if (m_semiOverlayScene) {
        m_currentSemiOverlayName = getSceneName(m_semiOverlayScene);
        m_semiOverlayHistory.push_back(m_currentSemiOverlayName);
    }

    m_lastSceneChangeTime = std::chrono::steady_clock::now();
}

void SceneManager::printCurrentState() const {
    std::cout << "\n========== SCENE MANAGER STATE ==========" << std::endl;
    std::cout << "Current Scene:     " << (m_currentSceneName.empty() ? "[NONE]" : m_currentSceneName) << std::endl;
    std::cout << "Previous Scene:    " << (m_previousSceneName.empty() ? "[NONE]" : m_previousSceneName) << std::endl;
    std::cout << "Last Transition:   " << (m_lastTransitionType.empty() ? "[NONE]" : m_lastTransitionType) << std::endl;
    std::cout << "Last Transition Time: " << std::fixed << std::setprecision(3) << m_lastTransitionTime << "s" << std::endl;
    std::cout << "------------------------------------------" << std::endl;
    std::cout << "Current Overlay:   " << (m_currentOverlayName.empty() ? "[NONE]" : m_currentOverlayName) << std::endl;
    std::cout << "Previous Overlay:  " << (m_previousOverlayName.empty() ? "[NONE]" : m_previousOverlayName) << std::endl;
    std::cout << "------------------------------------------" << std::endl;
    std::cout << "Current SemiOverlay: " << (m_currentSemiOverlayName.empty() ? "[NONE]" : m_currentSemiOverlayName) << std::endl;
    std::cout << "Previous SemiOverlay: " << (m_previousSemiOverlayName.empty() ? "[NONE]" : m_previousSemiOverlayName) << std::endl;
    std::cout << "------------------------------------------" << std::endl;
    std::cout << "Scene History (" << m_sceneHistory.size() << "): ";
    for (size_t i = 0; i < m_sceneHistory.size(); ++i) {
        if (i > 0) std::cout << " -> ";
        std::cout << m_sceneHistory[i];
    }
    std::cout << std::endl;
    std::cout << "==========================================" << std::endl;
}

std::string SceneManager::getFullStateString() const {
    std::stringstream ss;
    ss << "Scene: " << m_currentSceneName;
    if (!m_previousSceneName.empty()) {
        ss << " (from: " << m_previousSceneName << ")";
    }
    if (!m_lastTransitionType.empty()) {
        ss << " via: " << m_lastTransitionType;
    }
    if (hasOverlay()) {
        ss << " | Overlay: " << m_currentOverlayName;
    }
    if (hasSemiOverlay()) {
        ss << " | SemiOverlay: " << m_currentSemiOverlayName;
    }
    return ss.str();
}

// =========================================================
// BOUCLE PRINCIPALE
// =========================================================

void SceneManager::update(float& dt, InputManager& input) {
    processPendingActions();

    m_transition.update(dt);

    if (m_paused) {
        processPendingActions();
        return;
    }

    m_isUpdating = true;
    const bool inputsBlockedBeforeUpdate = input.areInputsBlocked();
    bool inputsBlockedBySemiOverlay = false;

    try {
        if (m_overlayScene) {
            m_overlayScene->updateTransition(dt);
            m_overlayScene->update(dt);
        } else {
            if (m_currentScene) {
                m_currentScene->updateTransition(dt);
            }

            if (m_semiOverlayScene) {
                m_semiOverlayScene->updateTransition(dt);
                input.setInputsBlocked(true);
                inputsBlockedBySemiOverlay = true;
                if (m_currentScene) m_currentScene->update(dt);
                input.setInputsBlocked(inputsBlockedBeforeUpdate);
                inputsBlockedBySemiOverlay = false;
                m_semiOverlayScene->update(dt);
            } else if (m_currentScene) {
                m_currentScene->update(dt);
            }
        }
    } catch (...) {
        if (inputsBlockedBySemiOverlay) {
            input.setInputsBlocked(inputsBlockedBeforeUpdate);
        }
        m_isUpdating = false;
        throw;
    }

    m_isUpdating = false;
    processPendingActions();
}

void SceneManager::handleEvents(const sf::Event& event) {
    if (event.is<sf::Event::TouchBegan>() ||
        event.is<sf::Event::TouchMoved>() ||
        event.is<sf::Event::TouchEnded>()) {
        return;
    }

    if (m_isHandlingEvent) return;
    m_isHandlingEvent = true;

    if (const auto* resized = event.getIf<sf::Event::Resized>()) {
        m_transition.init(resized->size.x, resized->size.y);
        if (m_currentScene)     m_currentScene->onResize(resized->size.x, resized->size.y);
        if (m_overlayScene)     m_overlayScene->onResize(resized->size.x, resized->size.y);
        if (m_semiOverlayScene) m_semiOverlayScene->onResize(resized->size.x, resized->size.y);
        m_isHandlingEvent = false;
        processPendingActions();
        return;
    }

    bool isInteractive = event.is<sf::Event::MouseButtonPressed>() ||
                         event.is<sf::Event::MouseButtonReleased>() ||
                         event.is<sf::Event::KeyPressed>() ||
                         event.is<sf::Event::KeyReleased>();

    Scene* activeReceiver = m_overlayScene
        ? m_overlayScene
        : (m_semiOverlayScene ? m_semiOverlayScene : m_currentScene);

    if (isInteractive &&
        (m_isSwitchingWithTransition || m_transition.isPlaying() ||
         (activeReceiver && activeReceiver->isTransitionPlaying()))) {
        m_isHandlingEvent = false;
        processPendingActions();
        return;
    }

    if (activeReceiver) {
        activeReceiver->handleEvents(event);
    }

    m_isHandlingEvent = false;
    processPendingActions();
}

void SceneManager::render(sf::RenderWindow& window) {
    sf::View baseView = window.getView();

    if (m_currentScene) {
        m_currentScene->render(window);
        m_currentScene->renderTransition(window);
    }

    if (m_semiOverlayScene) {
        window.setView(baseView);
        m_semiOverlayScene->render(window);
        m_semiOverlayScene->renderTransition(window);
    }

    if (m_overlayScene) {
        window.setView(baseView);
        m_overlayScene->render(window);
        m_overlayScene->renderTransition(window);
    }

    if (m_transition.isPlaying()) {
        m_transition.render(window);
    }
}

void SceneManager::clear() {
    m_transition.stop();
    m_isSwitchingWithTransition = false;
    m_pendingActions.clear();

    if (m_semiOverlayScene) {
        m_semiOverlayScene->stopTransition();
        m_semiOverlayScene->onExit();
        m_semiOverlayScene = nullptr;
    }
    if (m_overlayScene) {
        m_overlayScene->stopTransition();
        m_overlayScene->onExit();
        m_overlayScene = nullptr;
    }
    if (m_currentScene) {
        m_currentScene->stopTransition();
        m_currentScene->onExit();
        m_currentScene = nullptr;
    }
    m_registry.clear();
    m_sharedData.clear();
    resetTracking();
}

} // namespace win