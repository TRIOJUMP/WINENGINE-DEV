// win/Scripting/LuaManager.hpp
#pragma once

#include <sol/sol.hpp>
#include <SFML/Graphics.hpp>
#include <SFML/Window/Event.hpp>
#include <SFML/Audio.hpp>
#include <string>
#include <functional>
#include <unordered_map>
#include <memory>
#include <filesystem>
#include <any>
#include <optional>
#include <shared_mutex>
#include <mutex>
#include <chrono>
#include <vector>
#include <tuple>
#include <sstream>
#include <fstream>
#include <cstdarg>
#include <cstdint>
#include <variant>
#include <win/Effects/ParticleSystem.hpp>

namespace win {

// Forward declarations
class Entity;
class EntityManager;
class InputManager;
class AudioManager;
class TimerManager;
class EventBus;
class ResourceManager;
namespace AI {
    class AIManager;
}

namespace Physics {
    class WorldPhysics;
    class CollisionSystem;
}

namespace Effects {
    class ParticleSystem;
    class LightSystem;
}

namespace Quest {
    class QuestManager;
}

namespace Inventory {
    class Inventory;
}

namespace Achievement {
    class AchievementManager;
}

namespace Dialogue {
    class DialogueManager;
}

namespace Fighting {
    class FightingGameManager;
}

namespace fs = std::filesystem;

// =========================================================
// TYPES D'ÉVÉNEMENTS
// =========================================================
enum class LuaScriptEvent {
    Loaded,
    Reloaded,
    Unloaded,
    Error,
    HotReloaded,
    StatePreserved,
    ExecutionTimeout
};

// =========================================================
// CALLBACK D'ÉVÉNEMENT SCRIPT
// =========================================================
struct LuaScriptCallback {
    std::function<void(const std::string&)> onLoaded;
    std::function<void(const std::string&)> onReloaded;
    std::function<void(const std::string&)> onUnloaded;
    std::function<void(const std::string&, const std::string&)> onError;
    std::function<void(const std::string&, LuaScriptEvent, const std::string&)> onEvent;
};

// =========================================================
// RÉSULTAT D'EXÉCUTION
// =========================================================
struct LuaResult {
    bool success = true;
    std::string error;
    std::string stackTrace;
    float executionTime = 0.f;
    sol::object returnValue;
    bool timeout = false;
};

// =========================================================
// MÉTADONNÉES D'UN SCRIPT
// =========================================================
struct LuaScriptInfo {
    std::string name;
    std::string filePath;
    std::string author = "Unknown";
    std::string version = "1.0.0";
    std::string description;
    std::vector<std::string> dependencies;
    bool enabled = true;
    bool isModule = false;
    bool autoReload = true;
    bool preserveState = true;
    std::chrono::system_clock::time_point loadedAt;
    std::chrono::system_clock::time_point lastModified;
    size_t fileSize = 0;
    int loadCount = 0;
    int errorCount = 0;
    int executionCount = 0;
    std::string lastError;
    float totalExecutionTime = 0.f;
    std::unordered_map<std::string, std::string> customMetadata;
};

// =========================================================
// CONFIGURATION
// =========================================================
struct LuaConfig {
    std::string scriptsDirectory = "scripts/";
    std::string modulesDirectory = "scripts/modules/";

    // Hot Reloading
    bool enableHotReload = true;
    float hotReloadCheckInterval = 0.5f;
    bool preserveStateOnReload = true;
    bool autoReloadOnChange = true;

    // Sécurité
    bool enableSandbox = true;
    size_t maxMemoryPerScript = 100 * 1024 * 1024;
    size_t maxInstructionsPerCall = 10000000;
    float maxExecutionTimePerCall = 5.0f;
    bool enableExecutionTimeout = true;

    // Chemins autorisés
    std::vector<std::string> allowedRequirePaths = {"scripts/", "data/", "modules/"};
    std::vector<std::string> allowedFilePaths = {"scripts/", "data/", "saves/"};

    // Debug
    bool enableDebugLog = true;
    bool showDetailedErrors = true;
    bool enableStackTrace = true;
    bool autoScanOnInit = true;

    // Packages
    std::vector<std::string> preloadPackages = {"base", "math", "string", "table", "coroutine"};
};

// =========================================================
// BUDGET D'EXECUTION (instructions / temps / memoire)
// Actif pendant la vie de l'objet : a placer autour de tout appel de code Lua.
// Les limites viennent de LuaConfig ; un hook (tous les 1000 instructions) leve une erreur Lua
// quand elles sont depassees, ce qui arrete la boucle infinie sans geler le jeu.
// =========================================================
class LuaExecScope {
public:
    explicit LuaExecScope(const LuaConfig& cfg);
    ~LuaExecScope();
    LuaExecScope(const LuaExecScope&) = delete;
    LuaExecScope& operator=(const LuaExecScope&) = delete;

    // A appeler une fois sur chaque lua_State cree (les coroutines heritent du hook).
    static void installHook(lua_State* L);

    struct Budget {
        long long instructionsLeft = 0;
        bool useTime = false;
        std::chrono::steady_clock::time_point deadline;
        size_t maxBytes = 0;
        Budget* prev = nullptr;
    };

private:
    Budget m_budget;
};

// =========================================================
// LUA MANAGER - VERSION COMPLÈTE
// =========================================================
class LuaManager {
private:
    // États Lua
    sol::state m_globalState;
    std::unordered_map<std::string, std::unique_ptr<sol::state>> m_scriptStates;
    std::unordered_map<std::string, sol::environment> m_environments;
    std::unordered_map<std::string, LuaScriptInfo> m_scriptsInfo;

    // États sauvegardés pour hot reload (sans sol::object pour éviter tout pointeur lua_State* dangling)
    using SavedValue = std::variant<bool, int64_t, double, std::string>;
    struct SavedState {
        std::unordered_map<std::string, SavedValue> globalVariables;
    };
    std::unordered_map<std::string, SavedState> m_savedStates;

    // Configuration
    LuaConfig m_config;
    fs::path m_scriptsPath;
    fs::path m_modulesPath;

    // Systèmes injectés
    EntityManager* m_entityManager = nullptr;
    InputManager* m_input = nullptr;
    AudioManager* m_audio = nullptr;
    TimerManager* m_timer = nullptr;
    EventBus* m_eventBus = nullptr;
    ResourceManager* m_resources = nullptr;
    AI::AIManager* m_aiManager = nullptr;
    Quest::QuestManager* m_questManager = nullptr;
    Inventory::Inventory* m_inventory = nullptr;
    Achievement::AchievementManager* m_achievementManager = nullptr;
    Dialogue::DialogueManager* m_dialogueManager = nullptr;
    Fighting::FightingGameManager* m_fightingManager = nullptr;
    Physics::WorldPhysics* m_physics = nullptr;
    Physics::CollisionSystem* m_collision = nullptr;
    Effects::ParticleSystem* m_particles = nullptr;
    Effects::LightSystem* m_lights = nullptr;

    // Hot reload
    std::unordered_map<std::string, fs::file_time_type> m_fileTimestamps;
    float m_hotReloadTimer = 0.f;

    // Thread safety
    mutable std::shared_mutex m_mutex;
    bool m_initialized = false;

    // Callbacks
    std::unordered_map<std::string, LuaScriptCallback> m_scriptCallbacks;
    std::function<void(const std::string&, LuaScriptEvent, const std::string&)> m_globalCallback;

    // =========================================================
    // MÉTHODES PRIVÉES
    // =========================================================

    using PendingNotification = std::function<void()>;

    void registerAllBindings(sol::state& lua);
    void registerCoreBindings(sol::state& lua);
    void registerMathBindings(sol::state& lua);
    void registerStringBindings(sol::state& lua);
    void registerTableBindings(sol::state& lua);
    void registerFileIOBindings(sol::state& lua);
    void registerDebugBindings(sol::state& lua);
    void registerSFMLBindings(sol::state& lua);
    void registerEntityType(sol::state& lua);
    void registerEntityManagerBindings(sol::state& lua);
    void registerInputBindings(sol::state& lua);
    void registerAudioBindings(sol::state& lua);
    void registerTimerBindings(sol::state& lua);
    void registerEventBindings(sol::state& lua);
    void registerPhysicsBindings(sol::state& lua);
    void registerParticleFunctions(sol::state& lua);
    void registerLightBindings(sol::state& lua);
    void registerGameplayBindings(sol::state& lua);
    void registerAIBindings(sol::state& lua);
    void registerResourceBindings(sol::state& lua);

    // Utilitaires
    void setupRequireSystem(sol::state& lua, const std::string& scriptName);
    void setupSandbox(sol::state& lua);
    void flagLimitError(const std::string& scriptName, LuaResult& result,
                        std::vector<PendingNotification>& notifications);

    // Hot reload
    bool hasFileChanged(const std::string& scriptName);
    void preserveScriptState(const std::string& scriptName, sol::state& state);
    void restoreScriptState(const std::string& scriptName, sol::state& state);

    // Gestion d'erreurs & notifications
    void handleError(const std::string& scriptName, const std::string& error,
                     std::vector<PendingNotification>& notifications);
    PendingNotification captureNotificationLocked(const std::string& scriptName,
                                                  LuaScriptEvent event,
                                                  const std::string& details = "") const;
    static void dispatchPendingNotifications(std::vector<PendingNotification>& notifications);
    std::string formatLuaError(const sol::error& err);

    // Helpers
    sol::state& getOrCreateState(const std::string& scriptName);
    void scanScriptsDirectory();
    void checkHotReload();
    bool loadScriptFile(const std::string& scriptName, const std::string& filePath,
                        bool autoReload, bool preserveState,
                        std::vector<PendingNotification>& notifications);

public:
    LuaManager();
    ~LuaManager();

    // =========================================================
    // INITIALISATION
    // =========================================================
    bool init(const LuaConfig& config = LuaConfig());
    void shutdown();
    void configure(const LuaConfig& config);
    const LuaConfig& getConfig() const { return m_config; }
    bool isInitialized() const { return m_initialized; }

    // =========================================================
    // INJECTION DES SYSTÈMES
    // =========================================================
    void setEntityManager(EntityManager& em) { m_entityManager = &em; }
    void setInputManager(InputManager& input) { m_input = &input; }
    void setAudioManager(AudioManager& audio) { m_audio = &audio; }
    void setTimerManager(TimerManager& timer) { m_timer = &timer; }
    void setEventBus(EventBus& bus) { m_eventBus = &bus; }
    void setResourceManager(ResourceManager& res) { m_resources = &res; }
    void setAIManager(AI::AIManager& ai) { m_aiManager = &ai; }
    void setQuestManager(Quest::QuestManager& qm) { m_questManager = &qm; }
    void setInventory(Inventory::Inventory& inv) { m_inventory = &inv; }
    void setAchievementManager(Achievement::AchievementManager& am) { m_achievementManager = &am; }
    void setDialogueManager(Dialogue::DialogueManager& dm) { m_dialogueManager = &dm; }
    void setFightingManager(Fighting::FightingGameManager& fm) { m_fightingManager = &fm; }
    void setPhysics(Physics::WorldPhysics& phys) { m_physics = &phys; }
    void setCollisionSystem(Physics::CollisionSystem& col) { m_collision = &col; }
    void setParticleSystem(Effects::ParticleSystem& ps) { m_particles = &ps; }
    void setLightSystem(Effects::LightSystem& ls) { m_lights = &ls; }

    // =========================================================
    // API UNIVERSELLE - CRÉATION DE SCRIPTS
    // =========================================================

    bool createScript(const std::string& scriptName, const std::string& code = "");
    bool loadScript(const std::string& scriptName, const std::string& filePath,
                    bool autoReload = true, bool preserveState = true);
    bool loadScriptFromString(const std::string& scriptName, const std::string& code);
    int loadScriptsFromDirectory(const std::string& directory, bool recursive = true);
    bool unloadScript(const std::string& scriptName);
    bool reloadScript(const std::string& scriptName);
    void unloadAll();
    bool isLoaded(const std::string& scriptName) const;

    // =========================================================
    // EXÉCUTION DE CODE
    // =========================================================

    LuaResult executeCode(const std::string& scriptName, const std::string& code);
    LuaResult executeFile(const std::string& scriptName, const std::string& filePath);

    // =========================================================
    // APPEL DE FONCTIONS (TEMPLATES)
    // =========================================================

    template<typename... Args>
    LuaResult call(const std::string& scriptName, const std::string& funcName, Args&&... args) {
        std::unique_lock lock(m_mutex);

        LuaResult result;
        std::vector<PendingNotification> notifications;
        auto startTime = std::chrono::steady_clock::now();
        LuaExecScope execScope(m_config);

        try {
            sol::state& state = getOrCreateState(scriptName);
            sol::protected_function func = state[funcName];

            if (!func.valid()) {
                result.success = false;
                result.error = "Function not found: " + funcName + " in script: " + scriptName;
                return result;
            }

            auto execResult = func(std::forward<Args>(args)...);
            if (!execResult.valid()) {
                sol::error err = execResult;
                result.success = false;
                result.error = formatLuaError(err);
                flagLimitError(scriptName, result, notifications);
                handleError(scriptName, result.error, notifications);
            } else {
                result.success = true;
                result.returnValue = execResult;
            }

        } catch (const std::exception& e) {
            result.success = false;
            result.error = std::string("C++ Exception: ") + e.what();
            handleError(scriptName, result.error, notifications);
        }

        auto endTime = std::chrono::steady_clock::now();
        result.executionTime = std::chrono::duration<float>(endTime - startTime).count();

        if (m_scriptsInfo.count(scriptName)) {
            auto& info = m_scriptsInfo[scriptName];
            info.executionCount++;
            info.totalExecutionTime += result.executionTime;
        }

        lock.unlock();
        dispatchPendingNotifications(notifications);
        return result;
    }

    LuaResult call(const std::string& scriptName, const std::string& funcName);
    bool hasFunction(const std::string& scriptName, const std::string& funcName) const;
    std::vector<std::string> getFunctions(const std::string& scriptName) const;

    // =========================================================
    // VARIABLES GLOBALES
    // =========================================================

    template<typename T>
    void setGlobal(const std::string& scriptName, const std::string& varName, const T& value) {
        std::unique_lock lock(m_mutex);
        sol::state& state = getOrCreateState(scriptName);
        state[varName] = value;
    }

    template<typename T>
    T getGlobal(const std::string& scriptName, const std::string& varName, const T& defaultValue = T{}) {
        std::shared_lock lock(m_mutex);
        try {
            auto it = m_scriptStates.find(scriptName);
            if (it == m_scriptStates.end() || !it->second) return defaultValue;
            sol::object obj = (*it->second)[varName];
            if (obj.valid() && obj.is<T>()) {
                return obj.as<T>();
            }
        } catch (...) {}
        return defaultValue;
    }

    std::vector<std::string> getGlobals(const std::string& scriptName) const;

    // =========================================================
    // CALLBACKS
    // =========================================================

    void setCallback(const std::string& scriptName, LuaScriptCallback callback);
    void setGlobalCallback(std::function<void(const std::string&, LuaScriptEvent, const std::string&)> cb) {
        std::unique_lock lock(m_mutex);
        m_globalCallback = cb;
    }

    // =========================================================
    // MÉTADONNÉES
    // =========================================================

    LuaScriptInfo* getScriptInfo(const std::string& scriptName);
    std::vector<LuaScriptInfo> getAllScriptsInfo() const;
    bool hasScript(const std::string& scriptName) const;
    size_t getScriptCount() const;

    // =========================================================
    // SAUVEGARDE D'ÉTAT
    // =========================================================

    bool saveState(const std::string& scriptName, const std::string& filePath);
    bool loadState(const std::string& scriptName, const std::string& filePath);

    // =========================================================
    // MODULES
    // =========================================================

    bool registerModule(const std::string& moduleName, const std::string& code);
    bool loadModule(const std::string& moduleName, const std::string& filePath);
    void setModulePath(const std::string& path);

    // =========================================================
    // HOT RELOAD
    // =========================================================

    void enableHotReload(bool enable);
    bool isHotReloadEnabled() const { return m_config.enableHotReload; }
    void setHotReloadInterval(float seconds);
    void setPreserveState(bool preserve) { m_config.preserveStateOnReload = preserve; }
    void hotReloadAll();
    void scanAndReloadChanged();

    // =========================================================
    // ACCÈS ÉTAT LUA
    // =========================================================

    sol::state& getState(const std::string& scriptName);
    sol::state& getGlobalState() { return m_globalState; }

    // =========================================================
    // UPDATE
    // =========================================================

    void update(float dt);

    // =========================================================
    // DÉBOGAGE
    // =========================================================

    void printScriptInfo(const std::string& scriptName) const;
    void printAllScripts() const;
    void printStats() const;
    void clearErrors(const std::string& scriptName);
    void resetStats();

    // =========================================================
    // SÉCURITÉ
    // =========================================================

    void enableSandbox(bool enable);
    bool isSandboxEnabled() const { return m_config.enableSandbox; }
    void setMemoryLimit(size_t bytes);
    void setInstructionLimit(size_t instructions);
    void setExecutionTimeout(float seconds);
    void addAllowedPath(const std::string& path);
    void clearAllowedPaths();

    // =========================================================
    // UTILITAIRES
    // =========================================================

    static std::string createScriptTemplate(const std::string& scriptName);
    bool validateSyntax(const std::string& code, std::string& errorOut) const;
    static std::string minify(const std::string& code);
    static std::string beautify(const std::string& code);
};

} // namespace win