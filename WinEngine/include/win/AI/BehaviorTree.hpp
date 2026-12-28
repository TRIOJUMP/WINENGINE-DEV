#pragma once
#include <vector>
#include <memory>
#include <functional>
#include <string>
#include <unordered_map>
#include <any>
#include <chrono>
#include <random>

namespace win {

// =========================================================
// Statut retourné par chaque nœud
// =========================================================
enum class BTStatus {
    Success,
    Failure,
    Running
};

// =========================================================
// BLACKBOARD - Mémoire partagée entre les nœuds
// =========================================================
class Blackboard {
private:
    std::unordered_map<std::string, std::any> m_data;
    std::unordered_map<std::string, std::chrono::steady_clock::time_point> m_timestamps;

public:
    template<typename T>
    void set(const std::string& key, const T& value) {
        m_data[key] = value;
        m_timestamps[key] = std::chrono::steady_clock::now();
    }

    template<typename T>
    T get(const std::string& key, const T& defaultValue = T{}) {
        auto it = m_data.find(key);
        if (it != m_data.end()) {
            try {
                return std::any_cast<T>(it->second);
            } catch (...) {}
        }
        return defaultValue;
    }

    bool has(const std::string& key) const {
        return m_data.find(key) != m_data.end();
    }

    void remove(const std::string& key) {
        m_data.erase(key);
        m_timestamps.erase(key);
    }

    void clear() {
        m_data.clear();
        m_timestamps.clear();
    }

    float getAge(const std::string& key) const {
        auto it = m_timestamps.find(key);
        if (it != m_timestamps.end()) {
            auto now = std::chrono::steady_clock::now();
            return std::chrono::duration<float>(now - it->second).count();
        }
        return -1.f;
    }

    bool isExpired(const std::string& key, float maxAge) const {
        float age = getAge(key);
        return age >= 0.f && age > maxAge;
    }
};

// =========================================================
// CONTEXTE D'EXÉCUTION
// =========================================================
struct BTContext {
    Blackboard blackboard;
    float deltaTime = 0.f;
    int tickCount = 0;
    std::string debugName;

    void reset() {
        tickCount = 0;
        deltaTime = 0.f;
    }
};

// =========================================================
// Nœud de base
// =========================================================
class BTNode {
public:
    virtual ~BTNode() = default;
    virtual BTStatus tick(BTContext& ctx) = 0;
    virtual void reset() {}
    virtual std::string getDescription() const { return m_name; }

    const std::string& getName() const { return m_name; }
    void setName(const std::string& n) { m_name = n; }

    // Pour le débogage
    int getTickCount() const { return m_tickCount; }
    float getLastExecutionTime() const { return m_lastExecutionTime; }

protected:
    std::string m_name;
    int m_tickCount = 0;
    float m_lastExecutionTime = 0.f;
};

using BTNodePtr = std::unique_ptr<BTNode>;

// =========================================================
// COMPOSITES
// =========================================================

// Sequence — exécute les enfants dans l'ordre
class BTSequence : public BTNode {
public:
    BTSequence(const std::string& name = "Sequence");
    BTSequence& add(BTNodePtr child);
    BTStatus tick(BTContext& ctx) override;
    void reset() override;

private:
    std::vector<BTNodePtr> m_children;
    int m_current = 0;
};

// Selector — exécute les enfants jusqu'au premier succès
class BTSelector : public BTNode {
public:
    BTSelector(const std::string& name = "Selector");
    BTSelector& add(BTNodePtr child);
    BTStatus tick(BTContext& ctx) override;
    void reset() override;

private:
    std::vector<BTNodePtr> m_children;
    int m_current = 0;
};

// Parallèle avec politique
enum class ParallelPolicy {
    RequireAll,      // Tous doivent réussir
    RequireOne,      // Un seul suffit
    RequireNone,     // Aucun ne doit échouer
    Dynamic          // Dynamique selon le nombre de succès/échecs
};

class BTParallel : public BTNode {
public:
    BTParallel(ParallelPolicy policy = ParallelPolicy::RequireAll,
               int requiredSuccess = -1,
               const std::string& name = "Parallel");
    BTParallel& add(BTNodePtr child);
    BTStatus tick(BTContext& ctx) override;
    void reset() override;

private:
    std::vector<BTNodePtr> m_children;
    std::vector<BTStatus> m_lastStatus;
    ParallelPolicy m_policy;
    int m_requiredSuccess;
};

// =========================================================
// DÉCORATEURS AVANCÉS
// =========================================================

// Inverter — inverse le résultat
class BTInverter : public BTNode {
public:
    BTInverter(BTNodePtr child, const std::string& name = "Inverter");
    BTStatus tick(BTContext& ctx) override;
    void reset() override;

private:
    BTNodePtr m_child;
};

// Repeater — répète N fois
class BTRepeater : public BTNode {
public:
    BTRepeater(BTNodePtr child, int times = -1, const std::string& name = "Repeater");
    BTStatus tick(BTContext& ctx) override;
    void reset() override;

private:
    BTNodePtr m_child;
    int m_times = -1;
    int m_count = 0;
};

// Succeeder — retourne toujours Success
class BTSucceeder : public BTNode {
public:
    BTSucceeder(BTNodePtr child, const std::string& name = "Succeeder");
    BTStatus tick(BTContext& ctx) override;
    void reset() override;

private:
    BTNodePtr m_child;
};

// Failer — retourne toujours Failure
class BTFailer : public BTNode {
public:
    BTFailer(BTNodePtr child, const std::string& name = "Failer");
    BTStatus tick(BTContext& ctx) override;
    void reset() override;

private:
    BTNodePtr m_child;
};

// Cooldown — limite la fréquence d'exécution
class BTCooldown : public BTNode {
public:
    BTCooldown(BTNodePtr child, float cooldown, const std::string& name = "Cooldown");
    BTStatus tick(BTContext& ctx) override;
    void reset() override;

private:
    BTNodePtr m_child;
    float m_cooldown = 1.f;
    float m_elapsed = 999.f;
};

// Delay — attend avant d'exécuter
class BTDelay : public BTNode {
public:
    BTDelay(BTNodePtr child, float delay, const std::string& name = "Delay");
    BTStatus tick(BTContext& ctx) override;
    void reset() override;

private:
    BTNodePtr m_child;
    float m_delay = 0.f;
    float m_elapsed = 0.f;
    bool m_started = false;
};

// UntilFail — répète jusqu'à échec
class BTUntilFail : public BTNode {
public:
    BTUntilFail(BTNodePtr child, const std::string& name = "UntilFail");
    BTStatus tick(BTContext& ctx) override;
    void reset() override;

private:
    BTNodePtr m_child;
};

// UntilSuccess — répète jusqu'à succès
class BTUntilSuccess : public BTNode {
public:
    BTUntilSuccess(BTNodePtr child, const std::string& name = "UntilSuccess");
    BTStatus tick(BTContext& ctx) override;
    void reset() override;

private:
    BTNodePtr m_child;
};

// Limit — limite le nombre d'exécutions
class BTLimit : public BTNode {
public:
    BTLimit(BTNodePtr child, int maxExecutions, const std::string& name = "Limit");
    BTStatus tick(BTContext& ctx) override;
    void reset() override;

private:
    BTNodePtr m_child;
    int m_maxExecutions = 1;
    int m_executionCount = 0;
};

// =========================================================
// SERVICES (exécutés périodiquement)
// =========================================================
class BTService : public BTNode {
public:
    BTService(BTNodePtr child, float interval, const std::string& name = "Service");
    BTStatus tick(BTContext& ctx) override;
    void reset() override;
    virtual void onService(BTContext& ctx) = 0;

private:
    BTNodePtr m_child;
    float m_interval = 1.f;
    float m_elapsed = 0.f;
};

// =========================================================
// FEUILLES
// =========================================================

// Action — exécute une fonction lambda
class BTAction : public BTNode {
public:
    using ActionFunc = std::function<BTStatus(BTContext&)>;
    BTAction(const std::string& name, ActionFunc func);
    BTStatus tick(BTContext& ctx) override;

private:
    ActionFunc m_func;
};

// Condition — teste une condition
class BTCondition : public BTNode {
public:
    using CondFunc = std::function<bool(BTContext&)>;
    BTCondition(const std::string& name, CondFunc func);
    BTStatus tick(BTContext& ctx) override;

private:
    CondFunc m_func;
};

// Wait — attend un certain temps
class BTWait : public BTNode {
public:
    BTWait(float duration, const std::string& name = "Wait");
    BTStatus tick(BTContext& ctx) override;
    void reset() override;

private:
    float m_duration = 1.f;
    float m_elapsed = 0.f;
};

// WaitRandom — attend un temps aléatoire
class BTWaitRandom : public BTNode {
public:
    BTWaitRandom(float minDuration, float maxDuration, const std::string& name = "WaitRandom");
    BTStatus tick(BTContext& ctx) override;
    void reset() override;

private:
    float m_minDuration = 1.f;
    float m_maxDuration = 1.f;
    float m_targetDuration = 1.f;
    float m_elapsed = 0.f;
    std::mt19937 m_rng;
};

// Log — affiche un message (debug)
class BTLog : public BTNode {
public:
    BTLog(const std::string& message, const std::string& name = "Log");
    BTStatus tick(BTContext& ctx) override;

private:
    std::string m_message;
};

// SetBlackboard — modifie le blackboard
class BTSetBlackboard : public BTNode {
public:
    BTSetBlackboard(const std::string& key, const std::string& value, const std::string& name = "SetBlackboard");
    BTStatus tick(BTContext& ctx) override;

private:
    std::string m_key;
    std::string m_value;
};

// CheckBlackboard — vérifie une valeur du blackboard
class BTCheckBlackboard : public BTNode {
public:
    BTCheckBlackboard(const std::string& key, const std::string& expectedValue, const std::string& name = "CheckBlackboard");
    BTStatus tick(BTContext& ctx) override;

private:
    std::string m_key;
    std::string m_expectedValue;
};

// =========================================================
// BehaviorTree — conteneur racine
// =========================================================
class BehaviorTree {
public:
    void setRoot(BTNodePtr root);
    BTStatus tick(float dt);
    BTStatus tick(BTContext& ctx);
    void reset();
    bool isReady() const { return m_root != nullptr; }

    Blackboard& getBlackboard() { return m_context.blackboard; }
    BTContext& getContext() { return m_context; }

private:
    BTNodePtr m_root;
    BTContext m_context;
};

// =========================================================
// Builder — helper pour construire l'arbre
// =========================================================
class BTBuilder {
public:
    BTBuilder& sequence(const std::string& name = "Sequence");
    BTBuilder& selector(const std::string& name = "Selector");
    BTBuilder& parallel(ParallelPolicy policy = ParallelPolicy::RequireAll,
                        int requiredSuccess = -1,
                        const std::string& name = "Parallel");
    BTBuilder& inverter(const std::string& name = "Inverter");
    BTBuilder& repeater(int times = -1, const std::string& name = "Repeater");
    BTBuilder& succeeder(const std::string& name = "Succeeder");
    BTBuilder& failer(const std::string& name = "Failer");
    BTBuilder& cooldown(float seconds, const std::string& name = "Cooldown");
    BTBuilder& delay(float seconds, const std::string& name = "Delay");
    BTBuilder& untilFail(const std::string& name = "UntilFail");
    BTBuilder& untilSuccess(const std::string& name = "UntilSuccess");
    BTBuilder& limit(int maxExecutions, const std::string& name = "Limit");
    BTBuilder& end();

    BTBuilder& action(const std::string& name, BTAction::ActionFunc func);
    BTBuilder& condition(const std::string& name, BTCondition::CondFunc func);
    BTBuilder& wait(float duration);
    BTBuilder& waitRandom(float minDuration, float maxDuration);
    BTBuilder& log(const std::string& message);
    BTBuilder& setBlackboard(const std::string& key, const std::string& value);
    BTBuilder& checkBlackboard(const std::string& key, const std::string& expectedValue);

    BTNodePtr build();

private:
    struct BuildNode {
        BTNode* node = nullptr;
        std::string type;
        std::string name;
        std::vector<BTNodePtr> children;
        int repeaterTimes = -1;
        int limitMax = 1;
        int parallelRequired = -1;
        float cooldownTime = 1.f;
        float delayTime = 1.f;
        ParallelPolicy parallelPolicy = ParallelPolicy::RequireAll;
    };

    std::vector<BuildNode> m_stack;
    BTNodePtr m_root;

    void pushChild(BTNodePtr node);
};

} // namespace win