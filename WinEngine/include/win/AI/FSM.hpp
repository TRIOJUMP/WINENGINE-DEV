#pragma once
#include <functional>
#include <unordered_map>
#include <string>
#include <vector>
#include <memory>
#include <chrono>
#include <any>
#include <iostream>

namespace win {

// =========================================================
// TYPES D'ÉVÉNEMENTS POUR TRANSITIONS
// =========================================================
enum class TransitionType {
    Immediate,
    Delayed,
    Conditional,
    TimedOut,
    OnEvent
};

struct Transition {
    std::string targetState;
    TransitionType type = TransitionType::Immediate;
    float delay = 0.f;
    std::function<bool()> condition;
    float timeout = 0.f;
    std::string eventName;
    std::function<void()> action;
};

// =========================================================
// STRUCTURE D'ÉTAT AVANCÉE
// =========================================================
struct State {
    std::function<void()> onEnter;
    std::function<void(float)> onUpdate;
    std::function<void()> onExit;
    std::function<void(const std::string&)> onEvent;
    std::vector<Transition> transitions;
    std::unique_ptr<class FSM> subFSM;
    float timeout = 0.f;
    std::string timeoutTarget;
    std::unordered_map<std::string, std::any> data;
    int enterCount = 0;
    int exitCount = 0;
    float timeInState = 0.f;

    State() = default;
    State(State&&) = default;
    State& operator=(State&&) = default;
};

// =========================================================
// FSM AMÉLIORÉ
// =========================================================
class FSM {
private:
    std::unordered_map<std::string, std::unique_ptr<State>> m_states;
    std::string m_current;
    std::string m_previous;
    std::string m_next;
    std::vector<std::string> m_history;
    std::unordered_map<std::string, std::string> m_deepHistory;

    float m_stateTimer = 0.f;
    float m_transitionTimer = 0.f;
    bool m_transitionPending = false;
    Transition m_pendingTransition;

    std::vector<std::string> m_pendingEvents;

    std::function<void(const std::string&, const std::string&)> m_onStateChange;
    std::function<void(const std::string&, float)> m_onStateUpdate;
    std::function<void(const std::string&, const std::string&)> m_onTransition;
    std::function<bool(const std::string&, const std::string&)> m_onGuard;

    bool m_autoResetTimer = true;
    bool m_logTransitions = false;
    int m_maxHistorySize = 50;

    State* getStatePtr(const std::string& name) {
        auto it = m_states.find(name);
        return it != m_states.end() ? it->second.get() : nullptr;
    }

    const State* getStatePtr(const std::string& name) const {
        auto it = m_states.find(name);
        return it != m_states.end() ? it->second.get() : nullptr;
    }

    State& getStateRef(const std::string& name) {
        return *m_states.at(name);
    }

    const State& getStateRef(const std::string& name) const {
        return *m_states.at(name);
    }

public:
    FSM() = default;

    // Interdire la copie (car unique_ptr non copiable)
    FSM(const FSM&) = delete;
    FSM& operator=(const FSM&) = delete;

    // Autoriser le déplacement
    FSM(FSM&&) = default;
    FSM& operator=(FSM&&) = default;

    // =========================================================
    // AJOUT D'ÉTATS
    // =========================================================

    void addState(const std::string& name,
                  std::function<void()> onEnter = nullptr,
                  std::function<void(float)> onUpdate = nullptr,
                  std::function<void()> onExit = nullptr) {
        auto state = std::make_unique<State>();
        state->onEnter = onEnter;
        state->onUpdate = onUpdate;
        state->onExit = onExit;
        m_states[name] = std::move(state);
    }

    void addTimedState(const std::string& name, float timeout, const std::string& nextState,
                       std::function<void()> onEnter = nullptr,
                       std::function<void(float)> onUpdate = nullptr,
                       std::function<void()> onExit = nullptr) {
        auto state = std::make_unique<State>();
        state->onEnter = onEnter;
        state->onUpdate = onUpdate;
        state->onExit = onExit;
        state->timeout = timeout;
        state->timeoutTarget = nextState;
        m_states[name] = std::move(state);
    }

    void addHierarchicalState(const std::string& name, std::unique_ptr<FSM> subFSM,
                              std::function<void()> onEnter = nullptr,
                              std::function<void(float)> onUpdate = nullptr,
                              std::function<void()> onExit = nullptr) {
        auto state = std::make_unique<State>();
        state->onEnter = onEnter;
        state->onUpdate = onUpdate;
        state->onExit = onExit;
        state->subFSM = std::move(subFSM);
        m_states[name] = std::move(state);
    }

    // =========================================================
    // AJOUT DE TRANSITIONS
    // =========================================================

    void addTransition(const std::string& fromState, const std::string& toState,
                       std::function<void()> action = nullptr) {
        if (auto* s = getStatePtr(fromState))
            s->transitions.push_back({toState, TransitionType::Immediate, 0.f, nullptr, 0.f, "", action});
    }

    void addConditionalTransition(const std::string& fromState, const std::string& toState,
                                  std::function<bool()> condition,
                                  std::function<void()> action = nullptr) {
        if (auto* s = getStatePtr(fromState))
            s->transitions.push_back({toState, TransitionType::Conditional, 0.f, condition, 0.f, "", action});
    }

    void addDelayedTransition(const std::string& fromState, const std::string& toState,
                              float delay, std::function<void()> action = nullptr) {
        if (auto* s = getStatePtr(fromState))
            s->transitions.push_back({toState, TransitionType::Delayed, delay, nullptr, 0.f, "", action});
    }

    void addEventTransition(const std::string& fromState, const std::string& toState,
                            const std::string& eventName, std::function<void()> action = nullptr) {
        if (auto* s = getStatePtr(fromState))
            s->transitions.push_back({toState, TransitionType::OnEvent, 0.f, nullptr, 0.f, eventName, action});
    }

    void addTimeoutTransition(const std::string& fromState, const std::string& toState,
                              float timeout, std::function<void()> action = nullptr) {
        if (auto* s = getStatePtr(fromState))
            s->transitions.push_back({toState, TransitionType::TimedOut, 0.f, nullptr, timeout, "", action});
    }

    void addGlobalTransition(const std::string& toState,
                             std::function<bool()> condition,
                             std::function<void()> action = nullptr) {
        for (auto& pair : m_states) {
            pair.second->transitions.push_back({toState, TransitionType::Conditional, 0.f, condition, 0.f, "", action});
        }
    }

    // =========================================================
    // GESTION DES ÉTATS
    // =========================================================

    void setState(const std::string& name, bool saveHistory = true) {
        if (m_current == name) return;
        if (!name.empty() && !hasState(name)) return;

        if (m_onGuard && !m_onGuard(m_current, name)) return;

        if (!m_current.empty()) {
            if (auto* state = getStatePtr(m_current)) {
                if (state->onExit) state->onExit();
                state->exitCount++;
                if (state->subFSM) state->subFSM->reset();
            }
            if (saveHistory) addToHistory(m_current);
        }

        m_previous = m_current;
        m_current = name;
        m_stateTimer = 0.f;

        if (!m_current.empty()) {
            if (auto* state = getStatePtr(m_current)) {
                if (state->onEnter) state->onEnter();
                state->enterCount++;
                state->timeInState = 0.f;

                if (state->subFSM) {
                    std::string startState = getDeepHistory(m_current);
                    if (!startState.empty() && state->subFSM->hasState(startState)) {
                        state->subFSM->setState(startState);
                    } else if (!state->subFSM->getCurrent().empty()) {
                        state->subFSM->setState(state->subFSM->getCurrent());
                    }
                }
            }
        }

        if (m_onTransition) m_onTransition(m_previous, m_current);
        if (m_onStateChange) m_onStateChange(m_previous, m_current);
        if (m_logTransitions) logTransition(m_previous, m_current);
    }

    void setStateDelayed(const std::string& name, float delay) {
        m_next = name;
        m_transitionTimer = delay;
        m_transitionPending = true;
    }

    // =========================================================
    // GESTION DES SOUS-ÉTATS (HIÉRARCHIE)
    // =========================================================

    FSM* getSubFSM(const std::string& stateName) {
        auto* state = getStatePtr(stateName);
        return state ? state->subFSM.get() : nullptr;
    }

    std::string getFullStatePath() const {
        std::string path = m_current;
        if (!m_current.empty()) {
            auto it = m_states.find(m_current);
            if (it != m_states.end() && it->second->subFSM && !it->second->subFSM->getCurrent().empty()) {
                path += "." + it->second->subFSM->getFullStatePath();
            }
        }
        return path;
    }

    // =========================================================
    // GESTION DES ÉVÉNEMENTS
    // =========================================================

    void sendEvent(const std::string& eventName) {
        m_pendingEvents.push_back(eventName);
    }

    void sendEventNow(const std::string& eventName) {
        processEvent(eventName);
    }

    // =========================================================
    // UPDATE
    // =========================================================

    void update(float dt) {
        if (m_current.empty()) return;

        auto& state = getStateRef(m_current);

        state.timeInState += dt;
        m_stateTimer += dt;

        if (state.timeout > 0.f && m_stateTimer >= state.timeout && !state.timeoutTarget.empty()) {
            setState(state.timeoutTarget);
            return;
        }

        for (const auto& trans : state.transitions) {
            bool shouldTransition = false;
            switch (trans.type) {
                case TransitionType::Immediate:
                    shouldTransition = true;
                    break;
                case TransitionType::Conditional:
                    if (trans.condition && trans.condition()) shouldTransition = true;
                    break;
                case TransitionType::TimedOut:
                    if (trans.timeout > 0.f && m_stateTimer >= trans.timeout) shouldTransition = true;
                    break;
                case TransitionType::Delayed:
                    if (m_transitionPending && m_next == trans.targetState && m_transitionTimer <= 0.f) {
                        shouldTransition = true;
                        m_transitionPending = false;
                    }
                    break;
                default: break;
            }
            if (shouldTransition) {
                if (trans.action) trans.action();
                setState(trans.targetState);
                return;
            }
        }

        if (state.subFSM) {
            state.subFSM->update(dt);
        }

        if (state.onUpdate) state.onUpdate(dt);
        if (m_onStateUpdate) m_onStateUpdate(m_current, dt);

        if (!m_pendingEvents.empty()) {
            for (const auto& event : m_pendingEvents) {
                processEvent(event);
            }
            m_pendingEvents.clear();
        }

        if (m_transitionPending) {
            m_transitionTimer -= dt;
            if (m_transitionTimer <= 0.f) {
                setState(m_next);
                m_transitionPending = false;
            }
        }
    }

    // =========================================================
    // DONNÉES PERSISTANTES
    // =========================================================

    template<typename T>
    void setData(const std::string& stateName, const std::string& key, const T& value) {
        if (auto* s = getStatePtr(stateName)) s->data[key] = value;
    }

    template<typename T>
    T getData(const std::string& stateName, const std::string& key, const T& defaultValue = T{}) {
        auto* state = getStatePtr(stateName);
        if (state) {
            auto it = state->data.find(key);
            if (it != state->data.end()) {
                try {
                    return std::any_cast<T>(it->second);
                } catch (...) {}
            }
        }
        return defaultValue;
    }

    // =========================================================
    // HISTORIQUE
    // =========================================================

    void addToHistory(const std::string& state) {
        m_history.push_back(state);
        while ((int)m_history.size() > m_maxHistorySize) {
            m_history.erase(m_history.begin());
        }
    }

    bool goBack() {
        if (m_history.empty()) return false;
        std::string prev = m_history.back();
        m_history.pop_back();
        setState(prev, false);
        return true;
    }

    void setDeepHistory(const std::string& state, const std::string& subState) {
        m_deepHistory[state] = subState;
    }

    std::string getDeepHistory(const std::string& state) const {
        auto it = m_deepHistory.find(state);
        return it != m_deepHistory.end() ? it->second : "";
    }

    void clearHistory() {
        m_history.clear();
        m_deepHistory.clear();
    }

    // =========================================================
    // CALLBACKS GLOBAUX
    // =========================================================

    void onStateChange(std::function<void(const std::string&, const std::string&)> callback) {
        m_onStateChange = callback;
    }

    void onStateUpdate(std::function<void(const std::string&, float)> callback) {
        m_onStateUpdate = callback;
    }

    void onTransition(std::function<void(const std::string&, const std::string&)> callback) {
        m_onTransition = callback;
    }

    void onGuard(std::function<bool(const std::string&, const std::string&)> callback) {
        m_onGuard = callback;
    }

    // =========================================================
    // UTILITAIRES
    // =========================================================

    void reset() {
        m_current.clear();
        m_previous.clear();
        m_next.clear();
        m_pendingEvents.clear();
        m_stateTimer = 0.f;
        m_transitionPending = false;
        for (auto& pair : m_states) {
            auto& state = *pair.second;
            state.enterCount = 0;
            state.exitCount = 0;
            state.timeInState = 0.f;
            if (state.subFSM) state.subFSM->reset();
        }
    }

    void setLogTransitions(bool enable) { m_logTransitions = enable; }
    void setMaxHistorySize(int size) { m_maxHistorySize = size; }
    void setAutoResetTimer(bool autoReset) { m_autoResetTimer = autoReset; }

    float getTimeInState() const { return m_stateTimer; }
    float getTimeInState(const std::string& stateName) const {
        auto* state = getStatePtr(stateName);
        return state ? state->timeInState : 0.f;
    }

    int getEnterCount(const std::string& stateName) const {
        auto* state = getStatePtr(stateName);
        return state ? state->enterCount : 0;
    }

    const std::string& getCurrent() const { return m_current; }
    const std::string& getPrevious() const { return m_previous; }
    bool is(const std::string& name) const { return m_current == name; }
    bool hasState(const std::string& name) const { return m_states.count(name) > 0; }

    std::vector<std::string> getStates() const {
        std::vector<std::string> states;
        for (const auto& pair : m_states) states.push_back(pair.first);
        return states;
    }

    std::vector<std::string> getHistory() const { return m_history; }

    void printStateInfo() const {
        std::cout << "=== FSM State Info ===" << std::endl;
        std::cout << "Current: " << m_current << std::endl;
        std::cout << "Previous: " << m_previous << std::endl;
        std::cout << "Time in state: " << m_stateTimer << std::endl;
        std::cout << "Full path: " << getFullStatePath() << std::endl;
        std::cout << "======================" << std::endl;
    }

private:
    void processEvent(const std::string& eventName) {
        if (m_current.empty()) return;

        auto& state = getStateRef(m_current);

        if (state.onEvent) state.onEvent(eventName);

        for (const auto& trans : state.transitions) {
            if (trans.type == TransitionType::OnEvent && trans.eventName == eventName) {
                if (trans.action) trans.action();
                setState(trans.targetState);
                break;
            }
        }

        if (state.subFSM) {
            state.subFSM->sendEvent(eventName);
        }
    }

    void logTransition(const std::string& from, const std::string& to) {
        std::cout << "[FSM] Transition: " << from << " -> " << to << std::endl;
    }
};

} // namespace win