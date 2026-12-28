// win/Scripting/LuaManager.cpp
#include "win/Scripting/LuaManager.hpp"
#include <limits>
#include "win/Entity/Entity.hpp"
#include "win/Entity/EntityManager.hpp"
#include "win/Input/InputManager.hpp"
#include "win/Audio/AudioManager.hpp"
#include "win/Core/TimerManager.hpp"
#include "win/Utils/EventBus.hpp"
#include "win/Resources/ResourceManager.hpp"
#include "win/AI/AIManager.hpp"
#include "win/Gameplay/QuestSystem.hpp"
#include "win/Gameplay/InventorySystem.hpp"
#include "win/Gameplay/AchievementSystem.hpp"
#include "win/Gameplay/DialogueSystem.hpp"
#include "win/Gameplay/FightingSystem.hpp"
#include "win/Physics/WorldPhysics.hpp"
#include "win/Physics/CollisionSystem.hpp"
#include "win/Effects/ParticleSystem.hpp"
#include "win/Effects/LightSystem.hpp"
#include "win/Utils/Logger.hpp"

#include <fstream>
#include <sstream>
#include <algorithm>
#include <cmath>

namespace win {

static std::string readFile(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) return "";
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

static bool writeFile(const std::string& path, const std::string& content) {
    std::ofstream file(path);
    if (!file.is_open()) return false;
    file << content;
    return true;
}

static std::string trimStr(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\n\r");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\n\r");
    return str.substr(first, last - first + 1);
}

static void dispatchScriptEvent(
    const LuaScriptCallback* callback,
    const std::function<void(const std::string&, LuaScriptEvent, const std::string&)>& globalCallback,
    const std::string& scriptName, LuaScriptEvent event, const std::string& details) {
    if (callback) {
        switch (event) {
            case LuaScriptEvent::Loaded:
                if (callback->onLoaded) callback->onLoaded(scriptName);
                break;
            case LuaScriptEvent::Reloaded:
            case LuaScriptEvent::HotReloaded:
                if (callback->onReloaded) callback->onReloaded(scriptName);
                break;
            case LuaScriptEvent::Unloaded:
                if (callback->onUnloaded) callback->onUnloaded(scriptName);
                break;
            case LuaScriptEvent::Error:
                if (callback->onError) callback->onError(scriptName, details);
                break;
            default:
                break;
        }
        if (callback->onEvent) callback->onEvent(scriptName, event, details);
    }
    if (globalCallback) globalCallback(scriptName, event, details);
}

void LuaManager::dispatchPendingNotifications(
    std::vector<PendingNotification>& notifications) {
    for (auto& notification : notifications) notification();
}

LuaManager::LuaManager() {
    WIN_LOG_INFO("LuaManager created");
}

LuaManager::~LuaManager() {
    shutdown();
}

bool LuaManager::init(const LuaConfig& config) {
    if (m_initialized) return true;

    m_config = config;
    m_scriptsPath = fs::path(config.scriptsDirectory);
    m_modulesPath = fs::path(config.modulesDirectory);

    try {
        m_globalState.open_libraries();
        if (m_config.enableSandbox) setupSandbox(m_globalState);
        LuaExecScope::installHook(m_globalState.lua_state());
        registerAllBindings(m_globalState);

        if (!fs::exists(m_scriptsPath)) fs::create_directories(m_scriptsPath);
        if (!fs::exists(m_modulesPath)) fs::create_directories(m_modulesPath);

        if (config.autoScanOnInit) scanScriptsDirectory();

        m_initialized = true;
        WIN_LOG_INFO("LuaManager initialized successfully");
        return true;
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to initialize LuaManager: " + std::string(e.what()));
        return false;
    }
}

void LuaManager::shutdown() {
    if (!m_initialized) return;
    unloadAll();
    {
        std::unique_lock lock(m_mutex);
        m_scriptStates.clear();
        m_environments.clear();
        m_scriptsInfo.clear();
        m_savedStates.clear();
        m_scriptCallbacks.clear();
    }
    m_initialized = false;
    WIN_LOG_INFO("LuaManager shutdown");
}

void LuaManager::configure(const LuaConfig& config) {
    std::unique_lock lock(m_mutex);
    m_config = config;
    m_scriptsPath = fs::path(config.scriptsDirectory);
    m_modulesPath = fs::path(config.modulesDirectory);
    if (!fs::exists(m_scriptsPath)) fs::create_directories(m_scriptsPath);
    if (!fs::exists(m_modulesPath)) fs::create_directories(m_modulesPath);
}

// ----------------------------------------------------------------------
// FONCTION DE CONVERSION POUR LES PRÉDÉFINIS DE PARTICULES
// ----------------------------------------------------------------------
static win::Effects::PresetType stringToPresetType(const std::string& typeStr) {
    if (typeStr == "Fire")      return win::Effects::PresetType::Fire;
    if (typeStr == "Smoke")     return win::Effects::PresetType::Smoke;
    if (typeStr == "Explosion") return win::Effects::PresetType::Explosion;
    if (typeStr == "Spark")     return win::Effects::PresetType::Spark;
    if (typeStr == "Magic")     return win::Effects::PresetType::Magic;
    if (typeStr == "Blood")     return win::Effects::PresetType::Blood;
    if (typeStr == "Bubble")    return win::Effects::PresetType::Bubble;
    if (typeStr == "Stars")     return win::Effects::PresetType::Stars;
    if (typeStr == "Rain")      return win::Effects::PresetType::Rain;
    if (typeStr == "Snow")      return win::Effects::PresetType::Snow;
    if (typeStr == "Confetti")  return win::Effects::PresetType::Confetti;
    if (typeStr == "Hearts")    return win::Effects::PresetType::Hearts;
    return win::Effects::PresetType::Fire; // valeur par défaut
}

void LuaManager::registerAllBindings(sol::state& lua) {
    registerCoreBindings(lua);
    registerMathBindings(lua);
    registerStringBindings(lua);
    registerTableBindings(lua);
    if (!m_config.enableSandbox) {
        registerFileIOBindings(lua);
    }
    registerDebugBindings(lua);
    registerSFMLBindings(lua);
    registerEntityType(lua);
    registerEntityManagerBindings(lua);
    registerInputBindings(lua);
    registerAudioBindings(lua);
    registerTimerBindings(lua);
    registerEventBindings(lua);
    registerPhysicsBindings(lua);
    registerParticleFunctions(lua);
    registerLightBindings(lua);
    registerGameplayBindings(lua);
    registerAIBindings(lua);
    registerResourceBindings(lua);
}

void LuaManager::registerCoreBindings(sol::state& lua) {
    lua.set_function("print", [](sol::variadic_args args) {
        std::stringstream ss;
        for (size_t i = 0; i < args.size(); i++) {
            if (i > 0) ss << "\t";
            sol::object obj = args[i];
            if (obj.is<std::string>()) ss << obj.as<std::string>();
            else if (obj.is<int>()) ss << obj.as<int>();
            else if (obj.is<double>()) ss << obj.as<double>();
            else if (obj.is<bool>()) ss << (obj.as<bool>() ? "true" : "false");
            else ss << sol::type_name(args[i].lua_state(), obj.get_type());
        }
        WIN_LOG_INFO("[Lua] " + ss.str());
    });

    lua.set_function("pprint", [](sol::object obj) {
        if (obj.is<std::string>()) WIN_LOG_INFO("\"" + obj.as<std::string>() + "\"");
        else if (obj.is<int>()) WIN_LOG_INFO(std::to_string(obj.as<int>()));
        else if (obj.is<double>()) WIN_LOG_INFO(std::to_string(obj.as<double>()));
        else if (obj.is<bool>()) WIN_LOG_INFO(obj.as<bool>() ? "true" : "false");
        else WIN_LOG_INFO(sol::type_name(obj.lua_state(), obj.get_type()));
    });

    lua.set_function("typeName", [](sol::object obj) -> std::string {
        return sol::type_name(obj.lua_state(), obj.get_type());
    });
}

void LuaManager::registerMathBindings(sol::state& lua) {
    lua["PI"] = 3.141592653589793;
    lua["TAU"] = 6.283185307179586;
    lua["DEG2RAD"] = 0.01745329252f;
    lua["RAD2DEG"] = 57.295779513f;

    lua.set_function("sin", [](double x) { return std::sin(x); });
    lua.set_function("cos", [](double x) { return std::cos(x); });
    lua.set_function("tan", [](double x) { return std::tan(x); });
    lua.set_function("sqrt", [](double x) { return std::sqrt(x); });
    lua.set_function("abs", [](double x) { return std::abs(x); });
    lua.set_function("floor", [](double x) { return std::floor(x); });
    lua.set_function("ceil", [](double x) { return std::ceil(x); });
    lua.set_function("clamp", [](double v, double mn, double mx) { return std::max(mn, std::min(mx, v)); });
    lua.set_function("lerp", [](double a, double b, double t) { return a + (b - a) * t; });
    lua.set_function("random", []() { return (double)std::rand() / (double)RAND_MAX; });
    lua.set_function("randomRange", [](double mn, double mx) { return mn + (double)std::rand() / (double)RAND_MAX * (mx - mn); });
}

void LuaManager::registerStringBindings(sol::state& lua) {
    lua.set_function("split", [&lua](const std::string& str, const std::string& delimiter) {
        sol::table result = lua.create_table();
        size_t pos = 0, idx = 1;
        std::string s = str;
        while ((pos = s.find(delimiter)) != std::string::npos) {
            result[idx++] = s.substr(0, pos);
            s.erase(0, pos + delimiter.length());
        }
        result[idx] = s;
        return result;
    });

    lua.set_function("join", [](sol::table t, const std::string& sep) {
        std::string result;
        for (size_t i = 1; i <= t.size(); i++) {
            if (i > 1) result += sep;
            result += t[i].get_or(std::string(""));
        }
        return result;
    });

    lua.set_function("trim", trimStr);
    lua.set_function("startsWith", [](const std::string& str, const std::string& prefix) { return str.rfind(prefix, 0) == 0; });
    lua.set_function("endsWith", [](const std::string& str, const std::string& suffix) { return str.size() >= suffix.size() && str.compare(str.size() - suffix.size(), suffix.size(), suffix) == 0; });
}

void LuaManager::registerTableBindings(sol::state& lua) {
    lua.set_function("tableKeys", [&lua](sol::table t) {
        sol::table result = lua.create_table();
        int idx = 1;
        for (auto& pair : t) result[idx++] = pair.first;
        return result;
    });
    lua.set_function("tableValues", [&lua](sol::table t) {
        sol::table result = lua.create_table();
        int idx = 1;
        for (auto& pair : t) result[idx++] = pair.second;
        return result;
    });
}

void LuaManager::registerFileIOBindings(sol::state& lua) {
    lua.set_function("readFile", readFile);
    lua.set_function("writeFile", writeFile);
    lua.set_function("fileExists", [](const std::string& path) { return fs::exists(path); });
    lua.set_function("listFiles", [&lua](const std::string& dir) {
        sol::table result = lua.create_table();
        int idx = 1;
        if (fs::exists(dir)) {
            for (const auto& entry : fs::directory_iterator(dir)) {
                result[idx++] = entry.path().string();
            }
        }
        return result;
    });
}

void LuaManager::registerDebugBindings(sol::state& lua) {
    lua.set_function("log", [](const std::string& msg) { WIN_LOG_INFO(msg); });
    lua.set_function("logDebug", [](const std::string& msg) { WIN_LOG_DEBUG(msg); });
    lua.set_function("logWarning", [](const std::string& msg) { WIN_LOG_WARNING(msg); });
    lua.set_function("logError", [](const std::string& msg) { WIN_LOG_ERROR(msg); });
}

void LuaManager::registerSFMLBindings(sol::state& lua) {
    lua.new_usertype<sf::Vector2f>("Vec2",
        sol::constructors<sf::Vector2f(), sf::Vector2f(float, float)>(),
        "x", &sf::Vector2f::x, "y", &sf::Vector2f::y,
        "length", [](const sf::Vector2f& v) { return std::sqrt(v.x * v.x + v.y * v.y); },
        "normalized", [](const sf::Vector2f& v) {
            float len = std::sqrt(v.x * v.x + v.y * v.y);
            return len > 0 ? sf::Vector2f(v.x / len, v.y / len) : sf::Vector2f(0, 0);
        },
        "distance", [](const sf::Vector2f& a, const sf::Vector2f& b) {
            float dx = a.x - b.x, dy = a.y - b.y;
            return std::sqrt(dx * dx + dy * dy);
        },
        sol::meta_function::addition, [](const sf::Vector2f& a, const sf::Vector2f& b) { return a + b; },
        sol::meta_function::subtraction, [](const sf::Vector2f& a, const sf::Vector2f& b) { return a - b; },
        sol::meta_function::multiplication, sol::overload(
            [](const sf::Vector2f& a, float b) { return sf::Vector2f(a.x * b, a.y * b); },
            [](float a, const sf::Vector2f& b) { return sf::Vector2f(a * b.x, a * b.y); }
        ),
        sol::meta_function::to_string, [](const sf::Vector2f& v) {
            return "Vec2(" + std::to_string(v.x) + ", " + std::to_string(v.y) + ")";
        }
    );

    lua.new_usertype<sf::Vector2i>("Vec2i",
        sol::constructors<sf::Vector2i(), sf::Vector2i(int, int)>(),
        "x", &sf::Vector2i::x, "y", &sf::Vector2i::y
    );

    auto colorType = lua.new_usertype<sf::Color>("Color",
        sol::constructors<sf::Color()>(),
        "r", &sf::Color::r, "g", &sf::Color::g, "b", &sf::Color::b, "a", &sf::Color::a
    );
    colorType.set_function("newRGB", [](int r, int g, int b) { return sf::Color((uint8_t)r, (uint8_t)g, (uint8_t)b); });
    colorType.set_function("newRGBA", [](int r, int g, int b, int a) { return sf::Color((uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a); });

    auto colorTable = lua["Color"].get_or_create<sol::table>();
    colorTable["White"] = sf::Color::White;
    colorTable["Black"] = sf::Color::Black;
    colorTable["Red"] = sf::Color::Red;
    colorTable["Green"] = sf::Color::Green;
    colorTable["Blue"] = sf::Color::Blue;
    colorTable["Yellow"] = sf::Color::Yellow;
    colorTable["Cyan"] = sf::Color::Cyan;
    colorTable["Magenta"] = sf::Color::Magenta;
    colorTable["Transparent"] = sf::Color::Transparent;

    auto intRectType = lua.new_usertype<sf::IntRect>("IntRect",
        sol::constructors<sf::IntRect()>(),
        "x", [](const sf::IntRect& r) { return r.position.x; },
        "y", [](const sf::IntRect& r) { return r.position.y; },
        "w", [](const sf::IntRect& r) { return r.size.x; },
        "h", [](const sf::IntRect& r) { return r.size.y; },
        "contains", [](const sf::IntRect& r, int x, int y) {
            return x >= r.position.x && x < r.position.x + r.size.x &&
                   y >= r.position.y && y < r.position.y + r.size.y;
        }
    );
    intRectType.set_function("new", [](int x, int y, int w, int h) {
        return sf::IntRect({x, y}, {w, h});
    });

    auto floatRectType = lua.new_usertype<sf::FloatRect>("FloatRect",
        sol::constructors<sf::FloatRect()>(),
        "x", [](const sf::FloatRect& r) { return r.position.x; },
        "y", [](const sf::FloatRect& r) { return r.position.y; },
        "w", [](const sf::FloatRect& r) { return r.size.x; },
        "h", [](const sf::FloatRect& r) { return r.size.y; },
        "contains", [](const sf::FloatRect& r, float x, float y) { return r.contains({x, y}); },
        "intersects", [](const sf::FloatRect& a, const sf::FloatRect& b) { return a.findIntersection(b).has_value(); }
    );
    floatRectType.set_function("new", [](float x, float y, float w, float h) {
        return sf::FloatRect({x, y}, {w, h});
    });
}

void LuaManager::registerEntityType(sol::state& lua) {
    auto entityType = lua.new_usertype<Entity>("Entity");

    entityType.set_function("setPosition", sol::overload(
        [](Entity& e, float x, float y) { e.setPosition({x, y}); },
        [](Entity& e, const sf::Vector2f& pos) { e.setPosition(pos); }
    ));
    entityType.set_function("getPosition", [](Entity& e) { return e.getPosition(); });
    entityType.set_function("getX", [](Entity& e) { return e.getPosition().x; });
    entityType.set_function("getY", [](Entity& e) { return e.getPosition().y; });
    entityType.set_function("move", [](Entity& e, float x, float y) { e.move(x, y); });
    entityType.set_function("setVelocity", [](Entity& e, float x, float y) { e.setVelocity({x, y}); });
    entityType.set_function("getVelocity", [](Entity& e) { return e.getVelocity(); });
    entityType.set_function("addVelocity", [](Entity& e, float x, float y) { e.addVelocity(x, y); });
    entityType.set_function("setScale", [](Entity& e, float x, float y) { e.setScale({x, y}); });
    entityType.set_function("getScale", [](Entity& e) { return e.getScale(); });
    entityType.set_function("setRotation", [](Entity& e, float angle) { e.setRotation(angle); });
    entityType.set_function("getRotation", [](Entity& e) { return e.getRotation(); });
    entityType.set_function("rotate", [](Entity& e, float angle) { e.rotate(angle); });

    entityType.set_function("addHealthComponent", sol::overload(
        [](Entity& e) { e.addHealthComponent(); },
        [](Entity& e, float maxHealth) { e.addHealthComponent(maxHealth); }
    ));
    entityType.set_function("addManaComponent", sol::overload(
        [](Entity& e) { e.addManaComponent(); },
        [](Entity& e, float maxMana) { e.addManaComponent(maxMana); }
    ));
    entityType.set_function("addExperienceComponent", [](Entity& e) { e.addExperienceComponent(); });
    entityType.set_function("addCombatComponent", [](Entity& e) { e.addCombatComponent(); });
    entityType.set_function("addMovementComponent", [](Entity& e) { e.addMovementComponent(); });

    entityType.set_function("setHealth", [](Entity& e, float h) { e.setHealth(h); });
    entityType.set_function("getHealth", [](Entity& e) { return e.getHealth(); });
    entityType.set_function("setMaxHealth", [](Entity& e, float h) { e.setMaxHealth(h); });
    entityType.set_function("getMaxHealth", [](Entity& e) { return e.getMaxHealth(); });
    entityType.set_function("getHealthPercent", [](Entity& e) { return e.getHealthPercent(); });
    entityType.set_function("damage", [](Entity& e, float amount) { e.damage(amount); });
    entityType.set_function("heal", [](Entity& e, float amount) { e.heal(amount); });
    entityType.set_function("isDead", [](Entity& e) { return e.isDead(); });
    entityType.set_function("setInvincible", [](Entity& e, bool inv, float dur) { e.setInvincible(inv, dur); });

    entityType.set_function("setMana", [](Entity& e, float m) { e.setMana(m); });
    entityType.set_function("getMana", [](Entity& e) { return e.getMana(); });
    entityType.set_function("getMaxMana", [](Entity& e) { return e.getMaxMana(); });
    entityType.set_function("useMana", [](Entity& e, float amount) { e.useMana(amount); });
    entityType.set_function("restoreMana", [](Entity& e, float amount) { e.restoreMana(amount); });

    entityType.set_function("setLevel", [](Entity& e, int lvl) { e.setLevel(lvl); });
    entityType.set_function("getLevel", [](Entity& e) { return e.getLevel(); });
    entityType.set_function("addExp", [](Entity& e, int exp) { e.addExp(exp); });
    entityType.set_function("getExp", [](Entity& e) { return e.getExp(); });

    entityType.set_function("setDamage", [](Entity& e, float d) { e.setDamage(d); });
    entityType.set_function("getDamage", [](Entity& e) { return e.getDamage(); });
    entityType.set_function("setDefense", [](Entity& e, float d) { e.setDefense(d); });
    entityType.set_function("getDefense", [](Entity& e) { return e.getDefense(); });
    entityType.set_function("setCriticalChance", [](Entity& e, float c) { e.setCriticalChance(c); });

    entityType.set_function("setSpeed", [](Entity& e, float s) { e.setSpeed(s); });
    entityType.set_function("getSpeed", [](Entity& e) { return e.getSpeed(); });

    entityType.set_function("setActive", [](Entity& e, bool a) { e.setActive(a); });
    entityType.set_function("isActive", [](Entity& e) { return e.isActive(); });
    entityType.set_function("setVisible", [](Entity& e, bool v) { e.setVisible(v); });
    entityType.set_function("isVisible", [](Entity& e) { return e.isVisible(); });
    entityType.set_function("setZOrder", [](Entity& e, int z) { e.setZOrder(z); });

    entityType.set_function("setTag", [](Entity& e, const std::string& tag) { e.setTag(tag); });
    entityType.set_function("getTag", [](Entity& e) { return e.getTag(); });
    entityType.set_function("addTag", [](Entity& e, const std::string& tag) { e.addTag(tag); });
    entityType.set_function("removeTag", [](Entity& e, const std::string& tag) { e.removeTag(tag); });
    entityType.set_function("hasTag", [](Entity& e, const std::string& tag) { return e.hasTag(tag); });

    entityType.set_function("setName", [](Entity& e, const std::string& name) { e.setName(name); });
    entityType.set_function("getName", [](Entity& e) { return e.getName(); });

    entityType.set_function("setGravity", [](Entity& e, float g) { e.setGravity(g); });
    entityType.set_function("setFriction", [](Entity& e, float f) { e.setFriction(f); });
    entityType.set_function("isGrounded", [](Entity& e) { return e.isGrounded(); });
    entityType.set_function("applyForce", [](Entity& e, float x, float y) { e.applyForce({x, y}); });
    entityType.set_function("applyImpulse", [](Entity& e, float x, float y) { e.applyImpulse({x, y}); });

    entityType.set_function("setCollisionBox", [](Entity& e, float w, float h, float ox, float oy) {
        e.setCollisionBox({w, h}, {ox, oy});
    });
    entityType.set_function("setCollisionCircle", [](Entity& e, float r, float ox, float oy) {
        e.setCollisionCircle(r, {ox, oy});
    });
    entityType.set_function("setTrigger", [](Entity& e, bool trigger) { e.setTrigger(trigger); });
    entityType.set_function("checkCollision", [](Entity& a, Entity& b) { return a.checkCollision(b); });

    entityType.set_function("distanceTo", sol::overload(
        [](Entity& a, Entity& b) { return a.distanceTo(b); },
        [](Entity& a, float x, float y) { return a.distanceTo({x, y}); }
    ));
    entityType.set_function("directionTo", [](Entity& a, Entity& b) { return a.directionTo(b); });

    entityType.set_function("flash", [](Entity& e, int r, int g, int b, float dur) {
        e.flash(sf::Color((uint8_t)r, (uint8_t)g, (uint8_t)b), dur);
    });
    entityType.set_function("stopFlash", [](Entity& e) { e.stopFlash(); });
    entityType.set_function("setColor", [](Entity& e, int r, int g, int b, int a) {
        e.setColor(sf::Color((uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a));
    });
    entityType.set_function("setAlpha", [](Entity& e, int alpha) { e.setAlpha((uint8_t)alpha); });
    entityType.set_function("setLifeTimer", [](Entity& e, float seconds) { e.setLifeTimer(seconds); });

    entityType.set_function("playAnimation", [](Entity& e, const std::string& name) { e.playAnimation(name); });
    entityType.set_function("stopAnimation", [](Entity& e) { e.stopAnimation(); });
    entityType.set_function("setAnimationSpeed", [](Entity& e, const std::string& name, float speed) {
        e.setAnimationSpeed(name, speed);
    });

    entityType.set_function("setParent", [](Entity& e, Entity* parent) { e.setParent(parent); });
    entityType.set_function("getParent", [](Entity& e) -> Entity* { return e.getParent(); });
    entityType.set_function("addChild", [](Entity& e, Entity* child) { e.addChild(child); });
    entityType.set_function("removeChild", [](Entity& e, Entity* child) { e.removeChild(child); });
}

void LuaManager::registerEntityManagerBindings(sol::state& lua) {
    if (!m_entityManager) { lua["EntityManager"] = sol::lua_nil; return; }

    lua["EntityManager"] = lua.create_table_with(
        "create", [this](const std::string& tag, float x, float y) -> Entity* {
            auto& entity = m_entityManager->createEntity(tag, {x, y});
            return &entity;
        },
        "find", [this](const std::string& tag) -> Entity* {
            return m_entityManager->getPtr(tag);
        },
        "exists", [this](const std::string& tag) -> bool {
            return m_entityManager->exists(tag);
        },
        "remove", [this](const std::string& tag) { m_entityManager->remove(tag); },
        "getCount", [this]() -> size_t { return m_entityManager->getCount(); },
        "getAll", [this, &lua]() -> sol::table {
            sol::table result = lua.create_table();
            auto entities = m_entityManager->getAll();
            for (size_t i = 0; i < entities.size(); i++) result[i + 1] = entities[i];
            return result;
        },
        "findByTag", [this, &lua](const std::string& tag) -> sol::table {
            sol::table result = lua.create_table();
            auto entities = m_entityManager->getByTag(tag);
            for (size_t i = 0; i < entities.size(); i++) result[i + 1] = entities[i];
            return result;
        },
        "findInRadius", [this, &lua](float x, float y, float radius) -> sol::table {
            sol::table result = lua.create_table();
            auto entities = m_entityManager->getInRadius({x, y}, radius);
            for (size_t i = 0; i < entities.size(); i++) result[i + 1] = entities[i];
            return result;
        },
        "getNearest", [this](float x, float y, const std::string& tag) -> Entity* {
            return m_entityManager->getNearest({x, y}, tag);
        }
    );
}

void LuaManager::registerInputBindings(sol::state& lua) {
    if (!m_input) { lua["Input"] = sol::lua_nil; return; }

    lua["Input"] = lua.create_table_with(
        "isKeyPressed", [this](int key) { return m_input->isKeyPressed(static_cast<sf::Keyboard::Key>(key)); },
        "isKeyHeld", [this](int key) { return m_input->isKeyHeld(static_cast<sf::Keyboard::Key>(key)); },
        "getMousePosition", [this]() -> sf::Vector2f {
            auto pos = m_input->getMousePosition();
            return sf::Vector2f((float)pos.x, (float)pos.y);
        }
    );

    auto keyTable = lua.create_table();
    keyTable["A"] = (int)sf::Keyboard::Key::A;
    keyTable["W"] = (int)sf::Keyboard::Key::W;
    keyTable["S"] = (int)sf::Keyboard::Key::S;
    keyTable["D"] = (int)sf::Keyboard::Key::D;
    keyTable["E"] = (int)sf::Keyboard::Key::E;
    keyTable["Space"] = (int)sf::Keyboard::Key::Space;
    keyTable["Enter"] = (int)sf::Keyboard::Key::Enter;
    keyTable["Escape"] = (int)sf::Keyboard::Key::Escape;
    keyTable["Up"] = (int)sf::Keyboard::Key::Up;
    keyTable["Down"] = (int)sf::Keyboard::Key::Down;
    keyTable["Left"] = (int)sf::Keyboard::Key::Left;
    keyTable["Right"] = (int)sf::Keyboard::Key::Right;
    lua["Key"] = keyTable;
}

void LuaManager::registerAudioBindings(sol::state& lua) {
    if (!m_audio) { lua["Audio"] = sol::lua_nil; return; }

    lua["Audio"] = lua.create_table_with(
        "play", [this](const std::string& name, float vol) { m_audio->play(name, vol); },
        "playSFX", [this](const std::string& name, float vol) { m_audio->playSFX(name, vol); },
        "playMusic", [this](const std::string& name, float vol, bool loop) { m_audio->playMusic(name, vol, loop); },
        "stop", [this](const std::string& name) { m_audio->stop(name); },
        "stopAll", [this]() { m_audio->stopAll(); },
        "setVolume", [this](const std::string& name, float vol) { m_audio->setVolume(name, vol); },
        "setMasterVolume", [this](float vol) { m_audio->setMasterVolume(vol); },
        "isPlaying", [this](const std::string& name) { return m_audio->isPlaying(name); }
    );
}

void LuaManager::registerTimerBindings(sol::state& lua) {
    if (!m_timer) { lua["Timer"] = sol::lua_nil; return; }

    lua["Timer"] = lua.create_table_with(
        "after", [this](float seconds, sol::protected_function callback) { m_timer->after(seconds, [callback]() { callback(); }); },
        "every", [this](float seconds, sol::protected_function callback) { m_timer->every(seconds, [callback]() { callback(); }); }
    );
}

void LuaManager::registerEventBindings(sol::state& lua) {
    if (!m_eventBus) { lua["Events"] = sol::lua_nil; return; }

    lua["Events"] = lua.create_table_with(
        "publishCollision", [this](const std::string& tagA, const std::string& tagB, float x, float y) {
            m_eventBus->publish(OnCollision(tagA, tagB, {x, y}));
        },
        "publishDamage", [this](int damage, const std::string& source, const std::string& target) {
            m_eventBus->publish(OnDamage(damage, source, target));
        },
        "publishDeath", [this](const std::string& entityName) {
            m_eventBus->publish(OnDeath(entityName));
        },
        "publishScore", [this](int points, const std::string& reason) {
            m_eventBus->publish(OnScore(points, reason));
        }
    );
}

void LuaManager::registerPhysicsBindings(sol::state& lua) {
    if (!m_physics) { lua["Physics"] = sol::lua_nil; return; }

    lua["Physics"] = lua.create_table_with(
        "setGravity", [this](float x, float y) { m_physics->setGravity(x, y); },
        "createBox", [this](const std::string& tag, float x, float y, float w, float h, bool dynamic) {
            m_physics->createBox(tag, x, y, w, h, dynamic ? Physics::Box2DBodyType::Dynamic : Physics::Box2DBodyType::Static);
        },
        "getPosition", [this](const std::string& tag) { return m_physics->getPosition(tag); },
        "setVelocity", [this](const std::string& tag, float x, float y) { m_physics->setLinearVelocity(tag, x, y); },
        "applyForce", [this](const std::string& tag, float x, float y) { m_physics->applyForce(tag, x, y); },
        "exists", [this](const std::string& tag) { return m_physics->exists(tag); },
        "destroy", [this](const std::string& tag) { m_physics->destroyBody(tag); }
    );
}

// --------------------------------------------------------------
// Enregistrement des fonctions Lua pour le système de particules
// --------------------------------------------------------------
void LuaManager::registerParticleFunctions(sol::state& lua) {
    lua["addPreset"] = [this](std::string emitterName, std::string presetStr, float x, float y) {
        if (!m_particles) {
            WIN_LOG_ERROR("LuaManager: ParticleSystem not set, cannot addPreset");
            return;
        }
        win::Effects::PresetType type = stringToPresetType(presetStr);
        m_particles->addPreset(emitterName, type, sf::Vector2f(x, y));
    };
}

void LuaManager::registerLightBindings(sol::state& lua) {
    if (!m_lights) { lua["Lights"] = sol::lua_nil; return; }

    lua["Lights"] = lua.create_table_with(
        "addPointLight", [this](const std::string& name, float x, float y, int r, int g, int b, float radius, float intensity) {
            m_lights->addPointLight(name, x, y, sf::Color((uint8_t)r, (uint8_t)g, (uint8_t)b), radius, intensity);
        },
        "setPosition", [this](const std::string& name, float x, float y) { m_lights->setLightPosition(name, x, y); },
        "setColor", [this](const std::string& name, int r, int g, int b) { m_lights->setLightColor(name, sf::Color((uint8_t)r, (uint8_t)g, (uint8_t)b)); },
        "setActive", [this](const std::string& name, bool active) { m_lights->setLightActive(name, active); }
    );
}

void LuaManager::registerGameplayBindings(sol::state& lua) {
    if (m_questManager) {
        lua["Quests"] = lua.create_table_with(
            "start", [this](const std::string& id) { return m_questManager->startQuest(id); },
            "complete", [this](const std::string& id) { return m_questManager->completeQuest(id); },
            "isActive", [this](const std::string& id) { return m_questManager->isQuestActive(id); }
        );
    }
    if (m_inventory) {
        lua["Inventory"] = lua.create_table_with(
            "addItem", [this](const std::string& id, int count) { return m_inventory->addItem(id, count); },
            "removeItem", [this](const std::string& id, int count) { return m_inventory->removeItem(id, count); },
            "hasItem", [this](const std::string& id, int count) { return m_inventory->hasItem(id, count); },
            "getItemCount", [this](const std::string& id) { return m_inventory->getItemCount(id); },
            "getGold", [this]() { return m_inventory->getGold(); },
            "addGold", [this](int amount) { m_inventory->addGold(amount); }
        );
    }
    if (m_dialogueManager) {
        lua["Dialogue"] = lua.create_table_with(
            "start", [this](const std::string& id) { m_dialogueManager->startDialogue(id); },
            "stop", [this]() { m_dialogueManager->stopDialogue(); },
            "next", [this]() { m_dialogueManager->next(); },
            "chooseOption", [this](int index) { m_dialogueManager->chooseOption(index); },
            "isActive", [this]() { return m_dialogueManager->isActive(); }
        );
    }
}

void LuaManager::registerAIBindings(sol::state& lua) {
    if (!m_aiManager) { lua["AI"] = sol::lua_nil; return; }

    sol::table bindings = lua.create_table();
    bindings.set_function("addSimple", [this](std::string entityId, std::string name) {
        return m_aiManager->addSimpleAI(entityId, name);
    });
    bindings.set_function("remove", [this](std::string id) { m_aiManager->removeAI(id); });
    bindings.set_function("has", [this](std::string id) { return m_aiManager->hasAI(id); });
    bindings.set_function("hasForEntity", [this](std::string entityId) {
        return m_aiManager->hasAIForEntity(entityId);
    });
    bindings.set_function("pause", [this](std::string id, bool paused) {
        m_aiManager->pauseAI(id, paused);
    });
    bindings.set_function("enable", [this](std::string id, bool enabled) {
        m_aiManager->enableAI(id, enabled);
    });
    bindings.set_function("count", [this]() { return m_aiManager->getCount(); });
    lua["AI"] = std::move(bindings);
}

void LuaManager::registerResourceBindings(sol::state& lua) {
    if (!m_resources) { lua["Resources"] = sol::lua_nil; return; }

    lua["Resources"] = lua.create_table_with(
        "loadTexture", [this](const std::string& name, const std::string& path) { return m_resources->loadTexture(name, path); },
        "loadFont", [this](const std::string& name, const std::string& path) { return m_resources->loadFont(name, path); },
        "loadSound", [this](const std::string& name, const std::string& path) { return m_resources->loadSoundBuffer(name, path); },
        "hasTexture", [this](const std::string& name) { return m_resources->hasTexture(name); }
    );
}

bool LuaManager::createScript(const std::string& scriptName, const std::string& code) {
    std::unique_lock lock(m_mutex);
    std::vector<PendingNotification> notifications;
    bool created = false;

    if (m_scriptsInfo.count(scriptName)) {
        WIN_LOG_WARNING("Script already exists: " + scriptName);
        return false;
    }

    try {
        auto state = std::make_unique<sol::state>();
        state->open_libraries();
        if (m_config.enableSandbox) setupSandbox(*state);
        LuaExecScope::installHook(state->lua_state());
        registerAllBindings(*state);

        bool scriptValid = true;
        if (!code.empty()) {
            LuaExecScope execScope(m_config);
            auto result = state->safe_script(code);
            if (!result.valid()) {
                sol::error err = result;
                handleError(scriptName, formatLuaError(err), notifications);
                scriptValid = false;
            }
        }

        if (scriptValid) {
            m_scriptStates[scriptName] = std::move(state);

            LuaScriptInfo info;
            info.name = scriptName;
            info.loadedAt = std::chrono::system_clock::now();
            info.loadCount = 1;
            m_scriptsInfo[scriptName] = info;

            notifications.push_back(captureNotificationLocked(
                scriptName, LuaScriptEvent::Loaded));
            WIN_LOG_INFO("Script created: " + scriptName);
            created = true;
        }

    } catch (const std::exception& e) {
        handleError(scriptName, e.what(), notifications);
    }

    lock.unlock();
    dispatchPendingNotifications(notifications);
    return created;
}

bool LuaManager::loadScript(const std::string& scriptName, const std::string& filePath, bool autoReload, bool preserveState) {
    std::unique_lock lock(m_mutex);
    std::vector<PendingNotification> notifications;

    if (!fs::exists(filePath)) {
        WIN_LOG_ERROR("Script file not found: " + filePath);
        return false;
    }

    const bool isReload = m_scriptStates.count(scriptName) > 0;
    if (isReload) {
        if (preserveState && m_config.preserveStateOnReload) {
            preserveScriptState(scriptName, *m_scriptStates[scriptName]);
        }
        m_scriptStates.erase(scriptName);
    }

    const bool ok = loadScriptFile(scriptName, filePath, autoReload, preserveState, notifications);
    if (ok) {
        notifications.push_back(captureNotificationLocked(
            scriptName, isReload ? LuaScriptEvent::Reloaded : LuaScriptEvent::Loaded, filePath));
    }
    lock.unlock();
    dispatchPendingNotifications(notifications);
    return ok;
}

bool LuaManager::loadScriptFile(const std::string& scriptName, const std::string& filePath,
                               bool autoReload, bool preserveState,
                               std::vector<PendingNotification>& notifications) {
    try {
        std::string code = readFile(filePath);
        if (code.empty()) return false;

        auto state = std::make_unique<sol::state>();
        state->open_libraries();
        if (m_config.enableSandbox) setupSandbox(*state);
        LuaExecScope::installHook(state->lua_state());
        registerAllBindings(*state);

        LuaExecScope execScope(m_config);
        auto result = state->safe_script_file(filePath);
        if (!result.valid()) {
            sol::error err = result;
            handleError(scriptName, formatLuaError(err), notifications);
            return false;
        }

        m_scriptStates[scriptName] = std::move(state);

        if (preserveState && m_config.preserveStateOnReload && m_savedStates.count(scriptName)) {
            restoreScriptState(scriptName, *m_scriptStates[scriptName]);
            notifications.push_back(captureNotificationLocked(
                scriptName, LuaScriptEvent::StatePreserved));
        }

        LuaScriptInfo info;
        info.name = scriptName;
        info.filePath = filePath;
        info.loadedAt = std::chrono::system_clock::now();
        info.fileSize = fs::file_size(filePath);
        info.autoReload = autoReload;
        info.preserveState = preserveState;
        info.loadCount = m_scriptsInfo.count(scriptName) ? m_scriptsInfo[scriptName].loadCount + 1 : 1;
        m_scriptsInfo[scriptName] = info;
        m_fileTimestamps[scriptName] = fs::last_write_time(filePath);

        WIN_LOG_INFO("Script loaded: " + scriptName + " from " + filePath);
        return true;

    } catch (const std::exception& e) {
        handleError(scriptName, e.what(), notifications);
        return false;
    }
}

bool LuaManager::loadScriptFromString(const std::string& scriptName, const std::string& code) {
    std::unique_lock lock(m_mutex);
    std::vector<PendingNotification> notifications;
    bool loaded = false;
    const bool isReload = m_scriptStates.count(scriptName) > 0;
    if (isReload) m_scriptStates.erase(scriptName);

    try {
        auto state = std::make_unique<sol::state>();
        state->open_libraries();
        if (m_config.enableSandbox) setupSandbox(*state);
        LuaExecScope::installHook(state->lua_state());
        registerAllBindings(*state);

        LuaExecScope execScope(m_config);
        auto result = state->safe_script(code);
        if (!result.valid()) {
            sol::error err = result;
            handleError(scriptName, formatLuaError(err), notifications);
        } else {
            m_scriptStates[scriptName] = std::move(state);

            LuaScriptInfo info;
            info.name = scriptName;
            info.loadedAt = std::chrono::system_clock::now();
            info.loadCount = m_scriptsInfo.count(scriptName) ? m_scriptsInfo[scriptName].loadCount + 1 : 1;
            m_scriptsInfo[scriptName] = info;

            notifications.push_back(captureNotificationLocked(
                scriptName, isReload ? LuaScriptEvent::Reloaded : LuaScriptEvent::Loaded));
            WIN_LOG_INFO("Script loaded from string: " + scriptName);
            loaded = true;
        }

    } catch (const std::exception& e) {
        handleError(scriptName, e.what(), notifications);
    }

    lock.unlock();
    dispatchPendingNotifications(notifications);
    return loaded;
}

bool LuaManager::unloadScript(const std::string& scriptName) {
    LuaScriptCallback callback;
    bool hasCallback = false;
    std::function<void(const std::string&, LuaScriptEvent, const std::string&)> globalCallback;
    {
        std::unique_lock lock(m_mutex);
        if (!m_scriptStates.count(scriptName)) return false;

        m_scriptStates.erase(scriptName);
        m_scriptsInfo.erase(scriptName);
        m_fileTimestamps.erase(scriptName);
        m_savedStates.erase(scriptName);

        const auto callbackIt = m_scriptCallbacks.find(scriptName);
        if (callbackIt != m_scriptCallbacks.end()) {
            callback = callbackIt->second;
            hasCallback = true;
        }
        globalCallback = m_globalCallback;
    }

    dispatchScriptEvent(hasCallback ? &callback : nullptr, globalCallback,
                        scriptName, LuaScriptEvent::Unloaded, {});
    WIN_LOG_INFO("Script unloaded: " + scriptName);
    return true;
}

bool LuaManager::reloadScript(const std::string& scriptName) {
    std::string filePath;
    bool autoReload = true;
    bool preserveState = true;
    {
        std::shared_lock lock(m_mutex);
        auto it = m_scriptsInfo.find(scriptName);
        if (it == m_scriptsInfo.end() || it->second.filePath.empty()) return false;
        filePath = it->second.filePath;
        autoReload = it->second.autoReload;
        preserveState = it->second.preserveState;
    }
    return loadScript(scriptName, filePath, autoReload, preserveState);
}

void LuaManager::unloadAll() {
    std::unique_lock lock(m_mutex);
    m_scriptStates.clear();
    m_scriptsInfo.clear();
    m_fileTimestamps.clear();
    m_savedStates.clear();
    WIN_LOG_INFO("All scripts unloaded");
}

bool LuaManager::isLoaded(const std::string& scriptName) const {
    std::shared_lock lock(m_mutex);
    return m_scriptStates.count(scriptName) > 0;
}

int LuaManager::loadScriptsFromDirectory(const std::string& directory, bool recursive) {
    int count = 0;
    if (!fs::exists(directory)) return 0;

    for (const auto& entry : fs::directory_iterator(directory)) {
        if (entry.is_regular_file() && entry.path().extension() == ".lua") {
            std::string name = entry.path().stem().string();
            if (loadScript(name, entry.path().string())) count++;
        } else if (recursive && entry.is_directory()) {
            count += loadScriptsFromDirectory(entry.path().string(), recursive);
        }
    }
    return count;
}

LuaResult LuaManager::executeCode(const std::string& scriptName, const std::string& code) {
    std::unique_lock lock(m_mutex);
    LuaResult result;
    std::vector<PendingNotification> notifications;
    auto startTime = std::chrono::steady_clock::now();
    LuaExecScope execScope(m_config);

    try {
        sol::state& state = getOrCreateState(scriptName);
        auto execResult = state.safe_script(code);
        if (!execResult.valid()) {
            sol::error err = execResult;
            result.success = false;
            result.error = formatLuaError(err);
            flagLimitError(scriptName, result, notifications);
            handleError(scriptName, result.error, notifications);
        } else {
            result.success = true;
        }
    } catch (const std::exception& e) {
        result.success = false;
        result.error = std::string("Exception: ") + e.what();
        handleError(scriptName, result.error, notifications);
    }

    result.executionTime = std::chrono::duration<float>(std::chrono::steady_clock::now() - startTime).count();
    lock.unlock();
    dispatchPendingNotifications(notifications);
    return result;
}

LuaResult LuaManager::executeFile(const std::string& scriptName, const std::string& filePath) {
    return executeCode(scriptName, readFile(filePath));
}

LuaResult LuaManager::call(const std::string& scriptName, const std::string& funcName) {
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
        auto execResult = func();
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
        result.error = std::string("Exception: ") + e.what();
        handleError(scriptName, result.error, notifications);
    }

    result.executionTime = std::chrono::duration<float>(std::chrono::steady_clock::now() - startTime).count();

    if (m_scriptsInfo.count(scriptName)) {
        auto& info = m_scriptsInfo[scriptName];
        info.executionCount++;
        info.totalExecutionTime += result.executionTime;
    }

    lock.unlock();
    dispatchPendingNotifications(notifications);
    return result;
}

bool LuaManager::hasFunction(const std::string& scriptName, const std::string& funcName) const {
    std::shared_lock lock(m_mutex);
    if (!m_scriptStates.count(scriptName)) return false;
    sol::state& state = *m_scriptStates.at(scriptName);
    sol::object obj = state[funcName];
    return obj.valid() && obj.is<sol::function>();
}

std::vector<std::string> LuaManager::getFunctions(const std::string& scriptName) const {
    std::shared_lock lock(m_mutex);
    std::vector<std::string> funcs;
    if (!m_scriptStates.count(scriptName)) return funcs;
    sol::state& state = *m_scriptStates.at(scriptName);
    for (auto& pair : state.globals()) {
        if (pair.first.is<std::string>() && pair.second.is<sol::function>()) {
            funcs.push_back(pair.first.as<std::string>());
        }
    }
    return funcs;
}

std::vector<std::string> LuaManager::getGlobals(const std::string& scriptName) const {
    std::shared_lock lock(m_mutex);
    std::vector<std::string> globals;
    if (!m_scriptStates.count(scriptName)) return globals;
    sol::state& state = *m_scriptStates.at(scriptName);
    for (auto& pair : state.globals()) {
        if (pair.first.is<std::string>()) globals.push_back(pair.first.as<std::string>());
    }
    return globals;
}

void LuaManager::setCallback(const std::string& scriptName, LuaScriptCallback callback) {
    std::unique_lock lock(m_mutex);
    m_scriptCallbacks[scriptName] = callback;
}

LuaScriptInfo* LuaManager::getScriptInfo(const std::string& scriptName) {
    std::shared_lock lock(m_mutex);
    auto it = m_scriptsInfo.find(scriptName);
    return it != m_scriptsInfo.end() ? &it->second : nullptr;
}

std::vector<LuaScriptInfo> LuaManager::getAllScriptsInfo() const {
    std::shared_lock lock(m_mutex);
    std::vector<LuaScriptInfo> result;
    for (const auto& [name, info] : m_scriptsInfo) result.push_back(info);
    return result;
}

bool LuaManager::hasScript(const std::string& scriptName) const {
    std::shared_lock lock(m_mutex);
    return m_scriptsInfo.count(scriptName) > 0;
}

size_t LuaManager::getScriptCount() const {
    std::shared_lock lock(m_mutex);
    return m_scriptsInfo.size();
}

bool LuaManager::saveState(const std::string& scriptName, const std::string& filePath) {
    std::shared_lock lock(m_mutex);
    if (!m_scriptStates.count(scriptName)) return false;

    sol::state& state = *m_scriptStates.at(scriptName);
    nlohmann::json j;
    for (auto& pair : state.globals()) {
        if (pair.first.is<std::string>()) {
            std::string key = pair.first.as<std::string>();
            if (key.empty() || key[0] == '_') continue;
            sol::object value = pair.second;
            if (value.get_type() == sol::type::boolean) j[key] = value.as<bool>();
            else if (value.get_type() == sol::type::number) {
                double d = value.as<double>();
                if (std::floor(d) == d && d >= -9007199254740992.0 && d <= 9007199254740992.0) {
                    j[key] = static_cast<int64_t>(d);
                } else {
                    j[key] = d;
                }
            }
            else if (value.get_type() == sol::type::string) j[key] = value.as<std::string>();
        }
    }
    return writeFile(filePath, j.dump(4));
}

bool LuaManager::loadState(const std::string& scriptName, const std::string& filePath) {
    std::string content = readFile(filePath);
    if (content.empty()) return false;

    std::unique_lock lock(m_mutex);
    sol::state& state = getOrCreateState(scriptName);

    try {
        nlohmann::json j = nlohmann::json::parse(content);
        for (auto& [key, value] : j.items()) {
            if (value.is_number_integer()) state[key] = value.get<int64_t>();
            else if (value.is_number_float()) state[key] = value.get<double>();
            else if (value.is_boolean()) state[key] = value.get<bool>();
            else if (value.is_string()) state[key] = value.get<std::string>();
        }
        return true;
    } catch (...) { return false; }
}

bool LuaManager::registerModule(const std::string& moduleName, const std::string& code) {
    fs::path modulePath = m_modulesPath / (moduleName + ".lua");
    return writeFile(modulePath.string(), code);
}

bool LuaManager::loadModule(const std::string& moduleName, const std::string& filePath) {
    std::string code = readFile(filePath);
    if (code.empty()) return false;
    return registerModule(moduleName, code);
}

void LuaManager::setModulePath(const std::string& path) {
    std::unique_lock lock(m_mutex);
    m_modulesPath = fs::path(path);
    if (!fs::exists(m_modulesPath)) fs::create_directories(m_modulesPath);
}

void LuaManager::preserveScriptState(const std::string& scriptName, sol::state& state) {
    SavedState saved;
    for (auto& pair : state.globals()) {
        if (!pair.first.is<std::string>()) continue;
        std::string key = pair.first.as<std::string>();
        if (key.empty() || key[0] == '_' ||
            key == "package" || key == "require" ||
            key == "PI" || key == "TAU" || key == "DEG2RAD" || key == "RAD2DEG") {
            continue;
        }

        const sol::object& val = pair.second;
        switch (val.get_type()) {
            case sol::type::boolean:
                saved.globalVariables[key] = val.as<bool>();
                break;
            case sol::type::number: {
                double d = val.as<double>();
                if (std::floor(d) == d && d >= -9007199254740992.0 && d <= 9007199254740992.0) {
                    saved.globalVariables[key] = static_cast<int64_t>(d);
                } else {
                    saved.globalVariables[key] = d;
                }
                break;
            }
            case sol::type::string:
                saved.globalVariables[key] = val.as<std::string>();
                break;
            default:
                break;
        }
    }
    m_savedStates[scriptName] = std::move(saved);
}

void LuaManager::restoreScriptState(const std::string& scriptName, sol::state& state) {
    auto it = m_savedStates.find(scriptName);
    if (it == m_savedStates.end()) return;

    for (const auto& [key, val] : it->second.globalVariables) {
        std::visit([&state, &key](const auto& v) {
            state[key] = v;
        }, val);
    }
    m_savedStates.erase(it);
}

void LuaManager::enableHotReload(bool enable) { m_config.enableHotReload = enable; }
void LuaManager::setHotReloadInterval(float seconds) { m_config.hotReloadCheckInterval = std::max(0.1f, seconds); }

void LuaManager::hotReloadAll() {
    std::vector<std::string> toReload;
    {
        std::shared_lock lock(m_mutex);
        for (const auto& [name, info] : m_scriptsInfo) {
            if (!info.filePath.empty()) toReload.push_back(name);
        }
    }
    for (const auto& name : toReload) {
        reloadScript(name);
    }
}

void LuaManager::scanAndReloadChanged() {
    struct PendingReload {
        std::string name;
        std::string filePath;
        bool autoReload;
        bool preserveState;
    };
    std::vector<PendingReload> pending;

    {
        std::shared_lock lock(m_mutex);
        for (const auto& [name, info] : m_scriptsInfo) {
            if (!info.autoReload || info.filePath.empty() || !fs::exists(info.filePath)) continue;
            auto currentTime = fs::last_write_time(info.filePath);
            auto tsIt = m_fileTimestamps.find(name);
            if (tsIt == m_fileTimestamps.end() || tsIt->second != currentTime) {
                pending.push_back({name, info.filePath, info.autoReload, info.preserveState});
            }
        }
    }

    for (const auto& item : pending) {
        WIN_LOG_INFO("Hot reloading: " + item.name);
        if (loadScript(item.name, item.filePath, item.autoReload, item.preserveState)) {
            PendingNotification notification;
            {
                std::shared_lock lock(m_mutex);
                notification = captureNotificationLocked(
                    item.name, LuaScriptEvent::HotReloaded, item.filePath);
            }
            notification();
        }
    }
}

sol::state& LuaManager::getState(const std::string& scriptName) {
    std::unique_lock lock(m_mutex);
    return getOrCreateState(scriptName);
}

void LuaManager::update(float dt) {
    if (!m_initialized || !m_config.enableHotReload) return;
    m_hotReloadTimer += dt;
    if (m_hotReloadTimer >= m_config.hotReloadCheckInterval) {
        m_hotReloadTimer = 0.f;
        scanAndReloadChanged();
    }
}

sol::state& LuaManager::getOrCreateState(const std::string& scriptName) {
    if (!m_scriptStates.count(scriptName)) {
        auto state = std::make_unique<sol::state>();
        state->open_libraries();
        if (m_config.enableSandbox) setupSandbox(*state);
        LuaExecScope::installHook(state->lua_state());
        registerAllBindings(*state);
        m_scriptStates[scriptName] = std::move(state);
    }
    return *m_scriptStates[scriptName];
}

void LuaManager::handleError(const std::string& scriptName, const std::string& error,
                             std::vector<PendingNotification>& notifications) {
    if (m_scriptsInfo.count(scriptName)) {
        m_scriptsInfo[scriptName].errorCount++;
        m_scriptsInfo[scriptName].lastError = error;
    }
    WIN_LOG_ERROR("Lua error in " + scriptName + ": " + error);
    notifications.push_back(captureNotificationLocked(
        scriptName, LuaScriptEvent::Error, error));
}

LuaManager::PendingNotification LuaManager::captureNotificationLocked(
    const std::string& scriptName, LuaScriptEvent event, const std::string& details) const {
    auto cbIt = m_scriptCallbacks.find(scriptName);
    LuaScriptCallback callback;
    const bool hasCallback = cbIt != m_scriptCallbacks.end();
    if (hasCallback) callback = cbIt->second;
    auto globalCallback = m_globalCallback;

    return [callback = std::move(callback), hasCallback,
            globalCallback = std::move(globalCallback), scriptName, event, details]() {
        dispatchScriptEvent(hasCallback ? &callback : nullptr, globalCallback,
                            scriptName, event, details);
    };
}

std::string LuaManager::formatLuaError(const sol::error& err) { return err.what(); }

void LuaManager::scanScriptsDirectory() {
    if (!fs::exists(m_scriptsPath)) return;
    for (const auto& entry : fs::directory_iterator(m_scriptsPath)) {
        if (entry.path().extension() == ".lua") {
            std::string name = entry.path().stem().string();
            if (!isLoaded(name)) loadScript(name, entry.path().string());
        }
    }
}

void LuaManager::printScriptInfo(const std::string& scriptName) const {
    std::shared_lock lock(m_mutex);
    auto it = m_scriptsInfo.find(scriptName);
    if (it == m_scriptsInfo.end()) { WIN_LOG_INFO("Script not found: " + scriptName); return; }
    const auto& info = it->second;
    WIN_LOG_INFO("=== Script: " + info.name + " ===");
    WIN_LOG_INFO("  Path: " + info.filePath);
    WIN_LOG_INFO("  Loaded: " + std::to_string(info.loadCount) + " times");
    WIN_LOG_INFO("  Errors: " + std::to_string(info.errorCount));
}

void LuaManager::printAllScripts() const {
    std::shared_lock lock(m_mutex);
    WIN_LOG_INFO("\n=== Loaded Scripts (" + std::to_string(m_scriptsInfo.size()) + ") ===");
    for (const auto& [name, info] : m_scriptsInfo) {
        WIN_LOG_INFO("  - " + name + " (" + info.filePath + ")");
    }
}

void LuaManager::printStats() const {
    std::shared_lock lock(m_mutex);
    WIN_LOG_INFO("\n=== LuaManager Stats ===");
    WIN_LOG_INFO("  Scripts: " + std::to_string(m_scriptsInfo.size()));
    WIN_LOG_INFO("  Hot reload: " + std::string(m_config.enableHotReload ? "On" : "Off"));
}

void LuaManager::clearErrors(const std::string& scriptName) {
    std::unique_lock lock(m_mutex);
    if (m_scriptsInfo.count(scriptName)) { m_scriptsInfo[scriptName].errorCount = 0; m_scriptsInfo[scriptName].lastError.clear(); }
}

void LuaManager::resetStats() {
    std::unique_lock lock(m_mutex);
    for (auto& [name, info] : m_scriptsInfo) { info.executionCount = 0; info.totalExecutionTime = 0.f; info.errorCount = 0; }
}

// ---------------------------------------------------------------------------------------------
// Limites d'execution. Avant : maxMemoryPerScript / maxInstructionsPerCall / maxExecutionTimePerCall
// existaient dans LuaConfig (avec des setters) mais rien ne les appliquait : un "while true do end"
// dans un script gelait tout le jeu. Un hook compte les instructions et verifie temps et memoire.
// ---------------------------------------------------------------------------------------------
namespace {
constexpr int kLuaHookInterval = 1000;              // instructions entre deux verifications
thread_local LuaExecScope::Budget* t_luaBudget = nullptr;

void luaLimitHook(lua_State* L, lua_Debug*) {
    LuaExecScope::Budget* b = t_luaBudget;
    if (!b) return;                                  // aucun appel surveille : on ne fait rien

    b->instructionsLeft -= kLuaHookInterval;
    if (b->instructionsLeft < 0) {
        luaL_error(L, "[WinEngine] limite d'instructions depassee");
    }
    if (b->useTime && std::chrono::steady_clock::now() >= b->deadline) {
        luaL_error(L, "[WinEngine] limite de temps d'execution depassee");
    }
    if (b->maxBytes != 0) {
        size_t used = static_cast<size_t>(lua_gc(L, LUA_GCCOUNT, 0)) * 1024u +
                      static_cast<size_t>(lua_gc(L, LUA_GCCOUNTB, 0));
        if (used > b->maxBytes) {
            luaL_error(L, "[WinEngine] limite de memoire depassee");
        }
    }
}
} // namespace

LuaExecScope::LuaExecScope(const LuaConfig& cfg) {
    m_budget.instructionsLeft = cfg.maxInstructionsPerCall > 0
        ? static_cast<long long>(cfg.maxInstructionsPerCall)
        : (std::numeric_limits<long long>::max)();
    m_budget.useTime = cfg.enableExecutionTimeout && cfg.maxExecutionTimePerCall > 0.f;
    if (m_budget.useTime) {
        m_budget.deadline = std::chrono::steady_clock::now() +
            std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                std::chrono::duration<float>(cfg.maxExecutionTimePerCall));
    }
    m_budget.maxBytes = cfg.maxMemoryPerScript;
    m_budget.prev = t_luaBudget;                     // appels imbriques : on restaure l'ancien budget
    t_luaBudget = &m_budget;
}

LuaExecScope::~LuaExecScope() {
    t_luaBudget = m_budget.prev;
}

void LuaExecScope::installHook(lua_State* L) {
    lua_sethook(L, &luaLimitHook, LUA_MASKCOUNT, kLuaHookInterval);

    // Sans ceci, "while true do pcall(function() while true do end end) end" attrape l'erreur de
    // limite a chaque tour et ne s'arrete jamais. pcall / xpcall / coroutine.resume relancent donc
    // les erreurs de limite au lieu de les avaler (les autres erreurs restent attrapables).
    static const char* kRethrow = R"LUA(
local pcall_, xpcall_ = pcall, xpcall
local resume_ = coroutine and coroutine.resume
local function chk(ok, ...)
    if not ok then
        local m = ...
        if type(m) == "string" and m:find("[WinEngine] limite", 1, true) then error(m, 0) end
    end
    return ok, ...
end
pcall = function(f, ...) return chk(pcall_(f, ...)) end
xpcall = function(f, h, ...) return chk(xpcall_(f, h, ...)) end
if resume_ then coroutine.resume = function(co, ...) return chk(resume_(co, ...)) end end
)LUA";
    if (luaL_dostring(L, kRethrow) != LUA_OK) lua_pop(L, 1);
}

void LuaManager::flagLimitError(const std::string& scriptName, LuaResult& result,
                                std::vector<PendingNotification>& notifications) {
    if (result.error.find("[WinEngine] limite") == std::string::npos) return;
    result.timeout = true;
    notifications.push_back(captureNotificationLocked(
        scriptName, LuaScriptEvent::ExecutionTimeout, result.error));
}

// Avant : l'option enableSandbox existait (setter/getter) mais setupSandbox() n'etait jamais definie
// ni appelee : activer le sandbox ne changeait rien. Elle retire maintenant tout ce qui permet a un
// script de lancer un programme, toucher aux fichiers ou charger du code natif.
void LuaManager::setupSandbox(sol::state& lua) {
    lua["io"] = sol::lua_nil;        // plus d'acces fichiers directs (utiliser SaveManager)
    lua["debug"] = sol::lua_nil;     // permet de contourner bien des protections
    lua["dofile"] = sol::lua_nil;
    lua["loadfile"] = sol::lua_nil;
    lua["load"] = sol::lua_nil;      // empeche l'execution de bytecode ou de code arbitraire
    lua["require"] = sol::lua_nil;   // empeche require('io') / require('os') de contourner le sandbox

    sol::optional<sol::table> os = lua["os"];
    if (os) {
        for (const char* name : {"execute", "remove", "rename", "exit", "tmpname", "getenv", "setlocale"}) {
            (*os)[name] = sol::lua_nil;
        }
    }
    sol::optional<sol::table> package = lua["package"];
    if (package) {
        (*package)["loadlib"] = sol::lua_nil;
        (*package)["path"] = "";
        (*package)["cpath"] = "";
        sol::optional<sol::table> loaded = (*package)["loaded"];
        if (loaded) {
            (*loaded)["io"] = sol::lua_nil;
            (*loaded)["debug"] = sol::lua_nil;
            (*loaded)["package"] = sol::lua_nil;
        }
    }
    lua["package"] = sol::lua_nil;

    // Fonctions fichiers du moteur (utile si le sandbox est active apres leur enregistrement)
    for (const char* name : {"readFile", "writeFile", "fileExists", "listFiles"}) {
        lua[name] = sol::lua_nil;
    }
}

void LuaManager::enableSandbox(bool enable) {
    std::unique_lock lock(m_mutex);
    m_config.enableSandbox = enable;
    if (!enable || !m_initialized) return;
    // Restreint aussi les etats deja crees
    setupSandbox(m_globalState);
    for (auto& [name, state] : m_scriptStates) setupSandbox(*state);
}
void LuaManager::setMemoryLimit(size_t bytes) { m_config.maxMemoryPerScript = bytes; }
void LuaManager::setInstructionLimit(size_t instructions) { m_config.maxInstructionsPerCall = instructions; }
void LuaManager::setExecutionTimeout(float seconds) { m_config.maxExecutionTimePerCall = seconds; }
void LuaManager::addAllowedPath(const std::string& path) { m_config.allowedRequirePaths.push_back(path); }
void LuaManager::clearAllowedPaths() { m_config.allowedRequirePaths.clear(); }

std::string LuaManager::createScriptTemplate(const std::string& scriptName) {
    return "-- Script: " + scriptName + "\n-- Author: \n-- Version: 1.0.0\n\nfunction onStart()\n    print(\"Script " + scriptName + " started!\")\nend\n\nfunction onUpdate(dt)\nend\n\nfunction onDestroy()\n    print(\"Script " + scriptName + " destroyed!\")\nend\n";
}

bool LuaManager::validateSyntax(const std::string& code, std::string& errorOut) const {
    sol::state temp;
    sol::load_result result = temp.load(code);
    if (!result.valid()) {
        sol::error err = result;
        errorOut = err.what();
        return false;
    }
    return true;
}

std::string LuaManager::minify(const std::string& code) { return code; }
std::string LuaManager::beautify(const std::string& code) { return code; }

} // namespace win