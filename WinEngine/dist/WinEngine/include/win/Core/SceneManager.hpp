// win/Core/SceneManager.hpp
#pragma once
#include <win/Core/Scene.hpp>
#include <win/Effects/Transition.hpp>
#include <unordered_map>
#include <string>
#include <functional>
#include <chrono>
#include <vector>
#include <any>

namespace win {

class InputManager;

class SceneManager {
private:
    std::unordered_map<std::string, Scene*> m_registry;
    Scene* m_currentScene      = nullptr;
    Scene* m_overlayScene      = nullptr;
    Scene* m_semiOverlayScene  = nullptr;

    // =========================================================
    // TRACKING DES CHANGEMENTS DE SCÈNES
    // =========================================================
    std::string m_previousSceneName;
    std::string m_currentSceneName;
    std::string m_previousOverlayName;
    std::string m_currentOverlayName;
    std::string m_previousSemiOverlayName;
    std::string m_currentSemiOverlayName;

    std::string m_lastTransitionType;
    float m_lastTransitionTime = 0.f;
    std::chrono::steady_clock::time_point m_lastSceneChangeTime;
    bool m_isHandlingEvent = false;
    bool m_isUpdating      = false;
    bool m_paused          = false;

    // Transition globale inter-scènes
    win::Effects::Transition m_transition;
    bool m_isSwitchingWithTransition = false;
    bool m_pendingReturnCallback = false;

    // File d'actions différées (évite tout crash/bug pendant update ou handleEvents)
    enum class PendingActionType {
        SetScenePtr,
        SetSceneName,
        TransitionToScene,
        GoBack,
        SetOverlayPtr,
        SetOverlayName,
        ToggleOverlay,
        CloseOverlay,
        SetSemiOverlayPtr,
        SetSemiOverlayName,
        ToggleSemiOverlay,
        CloseSemiOverlay
    };

    struct PendingAction {
        PendingActionType type;
        Scene* scenePtr = nullptr;
        std::string targetName;
        std::string transitionStr;
        win::Effects::TransitionType transitionType = win::Effects::TransitionType::Fade;
        float duration = 0.f;
    };
    std::vector<PendingAction> m_pendingActions;

    // Données partagées entre scènes
    std::unordered_map<std::string, std::any> m_sharedData;

    // Callbacks pour les changements
    std::function<void(const std::string& from, const std::string& to)> m_onSceneChanged;
    std::function<void(const std::string& from, const std::string& to)> m_onOverlayChanged;
    std::function<void(const std::string& from, const std::string& to)> m_onSemiOverlayChanged;
    std::function<void(const std::string& sceneName, bool isEntering)> m_onSceneTransition;

    // Historique complet (stack)
    std::vector<std::string> m_sceneHistory;
    std::vector<std::string> m_overlayHistory;
    std::vector<std::string> m_semiOverlayHistory;
    size_t m_maxHistorySize = 100;

    // Utilitaires privés
    std::string getSceneName(Scene* scene) const;
    std::string transitionTypeToString(win::Effects::TransitionType type) const;
    void addToHistory(std::vector<std::string>& history, const std::string& name);
    void updateTiming();
    void processPendingActions();

    void applySetScene(Scene& scene, const std::string& transitionType);
    void applySetOverlay(Scene* scene, const std::string& transitionType);
    void applyCloseOverlay(const std::string& transitionType);
    void applySetSemiOverlay(Scene* scene, const std::string& transitionType);
    void applyCloseSemiOverlay(const std::string& transitionType);

public:
    SceneManager();
    ~SceneManager();

    // Enregistrement
    void registerScene(const std::string& name, Scene& scene);
    Scene* getScene(const std::string& name);
    bool isRegistered(const std::string& name) const;
    void unregisterScene(const std::string& name);
    void unregisterScene(Scene* scene);
    std::vector<std::string> getRegisteredSceneNames() const;

    // =========================================================
    // SCÈNE PRINCIPALE - IMMÉDIAT, DIFFÉRÉ & AVEC TRANSITION
    // =========================================================
    void setScene(Scene& scene, const std::string& transitionType = "");
    void setScene(const std::string& name, const std::string& transitionType = "");
    void setScene(const std::string& name, win::Effects::TransitionType type, float duration = 0.f);

    void transitionToScene(const std::string& name,
                           win::Effects::TransitionType type = win::Effects::TransitionType::Fade,
                           float duration = 0.5f);

    void requestScene(const std::string& name, const std::string& transitionType = "");
    bool isTransitioning() const;

    Scene* getCurrentScene() const { return m_currentScene; }

    // Getters pour le tracking
    const std::string& getCurrentSceneName() const { return m_currentSceneName; }
    const std::string& getPreviousSceneName() const { return m_previousSceneName; }
    const std::string& getLastTransitionType() const { return m_lastTransitionType; }
    float getLastTransitionTime() const { return m_lastTransitionTime; }

    // Vérifications
    bool cameFromScene(const std::string& sceneName) const {
        return m_previousSceneName == sceneName;
    }
    bool isInScene(const std::string& sceneName) const {
        return m_currentSceneName == sceneName;
    }
    bool hasPreviousScene() const { return !m_previousSceneName.empty(); }
    bool isFirstScene() const { return m_sceneHistory.size() <= 1; }

    // Historique
    const std::vector<std::string>& getSceneHistory() const { return m_sceneHistory; }
    std::string getSceneHistoryAt(size_t index) const;
    size_t getSceneHistorySize() const { return m_sceneHistory.size(); }
    void clearSceneHistory();
    void setMaxHistorySize(size_t size) { m_maxHistorySize = size; }

    // Navigation dans l'historique
    bool goBack(win::Effects::TransitionType type = win::Effects::TransitionType::Fade, float duration = 0.f);
    bool hasBackHistory() const { return m_sceneHistory.size() > 1; }

    // =========================================================
    // OVERLAY - AVEC TRACKING & TOGGLE
    // =========================================================
    void setOverlay(Scene* scene, const std::string& transitionType = "");
    void setOverlay(const std::string& name, const std::string& transitionType = "");
    void setOverlay(const std::string& name, win::Effects::TransitionType type);
    void toggleOverlay(const std::string& name);
    void closeOverlay(const std::string& transitionType = "");
    void closeOverlay(win::Effects::TransitionType type);
    void requestOverlay(const std::string& name);
    void requestCloseOverlay();

    bool hasOverlay() const { return m_overlayScene != nullptr; }
    Scene* getCurrentOverlay() const { return m_overlayScene; }
    const std::string& getCurrentOverlayName() const { return m_currentOverlayName; }
    const std::string& getPreviousOverlayName() const { return m_previousOverlayName; }
    bool cameFromOverlay(const std::string& name) const { return m_previousOverlayName == name; }
    bool hasPreviousOverlay() const { return !m_previousOverlayName.empty(); }

    // =========================================================
    // SEMI-OVERLAY - AVEC TRACKING & TOGGLE
    // =========================================================
    void setSemiOverlay(Scene* scene, const std::string& transitionType = "");
    void setSemiOverlay(const std::string& name, const std::string& transitionType = "");
    void setSemiOverlay(const std::string& name, win::Effects::TransitionType type);
    void toggleSemiOverlay(const std::string& name);
    void closeSemiOverlay(const std::string& transitionType = "");
    void closeSemiOverlay(win::Effects::TransitionType type);
    void requestSemiOverlay(const std::string& name);
    void requestCloseSemiOverlay();

    bool hasSemiOverlay() const { return m_semiOverlayScene != nullptr; }
    Scene* getCurrentSemiOverlay() const { return m_semiOverlayScene; }
    const std::string& getCurrentSemiOverlayName() const { return m_currentSemiOverlayName; }
    const std::string& getPreviousSemiOverlayName() const { return m_previousSemiOverlayName; }
    bool cameFromSemiOverlay(const std::string& name) const { return m_previousSemiOverlayName == name; }
    bool hasPreviousSemiOverlay() const { return !m_previousSemiOverlayName.empty(); }

    // =========================================================
    // DONNÉES PARTAGÉES INTER-SCÈNES
    // =========================================================
    void setData(const std::string& key, std::any value) { m_sharedData[key] = std::move(value); }
    bool hasData(const std::string& key) const { return m_sharedData.find(key) != m_sharedData.end(); }
    void removeData(const std::string& key) { m_sharedData.erase(key); }
    void clearData() { m_sharedData.clear(); }

    template <typename T>
    T getData(const std::string& key, const T& defaultValue = T{}) const {
        auto it = m_sharedData.find(key);
        if (it == m_sharedData.end()) return defaultValue;
        try {
            return std::any_cast<T>(it->second);
        } catch (const std::bad_any_cast&) {
            return defaultValue;
        }
    }

    // =========================================================
    // PAUSE GLOBALE
    // =========================================================
    void setPaused(bool paused) { m_paused = paused; }
    bool isPaused() const { return m_paused; }

    // =========================================================
    // CALLBACKS
    // =========================================================
    void setOnSceneChanged(std::function<void(const std::string& from, const std::string& to)> callback) {
        m_onSceneChanged = callback;
    }

    void setOnOverlayChanged(std::function<void(const std::string& from, const std::string& to)> callback) {
        m_onOverlayChanged = callback;
    }

    void setOnSemiOverlayChanged(std::function<void(const std::string& from, const std::string& to)> callback) {
        m_onSemiOverlayChanged = callback;
    }

    void setOnSceneTransition(std::function<void(const std::string& sceneName, bool isEntering)> callback) {
        m_onSceneTransition = callback;
    }

    // =========================================================
    // UTILITAIRES
    // =========================================================
    void resetTracking();
    void printCurrentState() const;
    std::string getFullStateString() const;

    // Boucle principale
    void update(float& dt, InputManager& input);
    void handleEvents(const sf::Event& event);
    void render(sf::RenderWindow& window);

    // Nettoyage
    void clear();
};

} // namespace win