#pragma once
#include <functional>
#include <unordered_map>
#include <vector>
#include <string>
#include <typeindex>
#include <memory>
#include <algorithm>
#include <chrono>
#include <queue>
#include <any>
#include <iostream>
#include <SFML/Graphics.hpp>

namespace win {

// =========================================================
// Base pour tous les événements
// =========================================================
struct Event {
    virtual ~Event() = default;
    virtual std::string getName() const { return "Event"; }
    std::chrono::steady_clock::time_point timestamp = std::chrono::steady_clock::now();
    int priority = 0;
    bool consumed = false;
};

// =========================================================
// Événement générique avec payload
// =========================================================
template<typename T>
struct GenericEvent : public Event {
    T data;
    GenericEvent(const T& d) : data(d) {}
    virtual std::string getName() const override { return typeid(T).name(); }
};

// =========================================================
// OPTIONS D'ABONNEMENT
// =========================================================
struct SubscribeOptions {
    int priority = 0;
    bool once = false;
    std::string filterKey;
    float cooldown = 0.f;
};

// =========================================================
// CLASSE DE BASE POUR HANDLER
// =========================================================
struct HandlerBase {
    virtual ~HandlerBase() = default;
    int id = 0;
    int priority = 0;
    bool once = false;
    std::string filterKey;
    float cooldown = 0.f;
    float lastCallTime = 0.f;
};

// =========================================================
// HANDLER TEMPLATE
// =========================================================
template<typename T>
struct Handler : public HandlerBase {
    std::function<void(const T&)> callback;
};

// =========================================================
// ÉVÉNEMENT DIFFÉRÉ
// =========================================================
struct DelayedEvent {
    std::function<void(class EventBus&)> dispatch;
    float delay = 0.f;
    float elapsed = 0.f;
};

// =========================================================
// EVENT BUS AMÉLIORÉ
// =========================================================
class EventBus {
private:
    std::unordered_map<std::type_index, std::vector<std::shared_ptr<HandlerBase>>> m_handlers;
    std::unordered_map<int, std::type_index> m_handlerTypes;
    std::vector<DelayedEvent> m_delayedEvents;

    int m_nextId = 0;
    float m_globalTime = 0.f;

    struct Stats {
        int publishedCount = 0;
        int handledCount = 0;
        int delayedCount = 0;
        std::unordered_map<std::string, int> eventCounts;
    } m_stats;

    std::function<void(const Event&)> m_onPublish;
    std::function<void(const Event&, int)> m_onHandle;

public:
    EventBus() = default;
    ~EventBus() = default;

    // =========================================================
    // ABONNEMENT
    // =========================================================

    template<typename T>
    int subscribe(std::function<void(const T&)> callback, const SubscribeOptions& options = {}) {
        auto handler = std::make_shared<Handler<T>>();
        handler->callback = callback;
        handler->id = m_nextId++;
        handler->priority = options.priority;
        handler->once = options.once;
        handler->filterKey = options.filterKey;
        handler->cooldown = options.cooldown;
        handler->lastCallTime = -options.cooldown;

        auto& vec = m_handlers[typeid(T)];
        vec.push_back(handler);

        std::sort(vec.begin(), vec.end(),
            [](const std::shared_ptr<HandlerBase>& a, const std::shared_ptr<HandlerBase>& b) {
                return a->priority > b->priority;
            });

        m_handlerTypes.emplace(handler->id, typeid(T));
        return handler->id;
    }

    template<typename T>
    int subscribeFiltered(const std::string& filterKey, std::function<void(const T&)> callback) {
        SubscribeOptions opts;
        opts.filterKey = filterKey;
        return subscribe<T>(callback, opts);
    }

    template<typename T>
    int subscribeOnce(std::function<void(const T&)> callback) {
        SubscribeOptions opts;
        opts.once = true;
        return subscribe<T>(callback, opts);
    }

    template<typename T>
    int subscribePriority(int priority, std::function<void(const T&)> callback) {
        SubscribeOptions opts;
        opts.priority = priority;
        return subscribe<T>(callback, opts);
    }

    // =========================================================
    // PUBLICATION
    // =========================================================

    template<typename T>
    void publish(const T& event) {
        publishWithFilter(event, "");
    }

    template<typename T>
    void publishWithFilter(const T& event, const std::string& filterKey) {
        auto it = m_handlers.find(typeid(T));
        if (it == m_handlers.end()) return;

        m_stats.publishedCount++;
        m_stats.eventCounts[event.getName()]++;

        if (m_onPublish) m_onPublish(event);

        auto handlersCopy = it->second;

        for (auto& h : handlersCopy) {
            auto handler = std::static_pointer_cast<Handler<T>>(h);

            if (!handler->filterKey.empty() && handler->filterKey != filterKey) {
                continue;
            }

            if (handler->cooldown > 0.f && m_globalTime - handler->lastCallTime < handler->cooldown) {
                continue;
            }

            if (handler->once) {
                unsubscribe<T>(handler->id);
            }

            if (handler->callback) {
                handler->lastCallTime = m_globalTime;
                handler->callback(event);
                m_stats.handledCount++;
                if (m_onHandle) m_onHandle(event, handler->id);
            }

            if (event.consumed) break;
        }
    }

    template<typename T>
    void publishGeneric(const T& data) {
        GenericEvent<T> event(data);
        publish(event);
    }

    // =========================================================
    // ÉVÉNEMENTS DIFFÉRÉS
    // =========================================================

    template<typename T>
    void publishDelayed(const T& event, float delaySeconds) {
        auto eventCopy = event;
        m_delayedEvents.push_back({
            [eventCopy](EventBus& bus) { bus.publish(eventCopy); },
            delaySeconds,
            0.f
        });
        m_stats.delayedCount++;
    }

    template<typename T>
    void publishDelayedGeneric(const T& data, float delaySeconds) {
        auto dataCopy = data;
        m_delayedEvents.push_back({
            [dataCopy](EventBus& bus) { bus.publishGeneric(dataCopy); },
            delaySeconds,
            0.f
        });
        m_stats.delayedCount++;
    }

    void updateDelayedEvents(float dt) {
        m_globalTime += dt;

        std::vector<std::function<void(EventBus&)>> readyDispatches;
        for (auto it = m_delayedEvents.begin(); it != m_delayedEvents.end();) {
            it->elapsed += dt;
            if (it->elapsed >= it->delay) {
                if (it->dispatch) {
                    readyDispatches.push_back(std::move(it->dispatch));
                }
                it = m_delayedEvents.erase(it);
            } else {
                ++it;
            }
        }

        // Exécuter après suppression pour éviter l'invalidation d'itérateurs si un handler appelle publishDelayed()
        for (auto& dispatch : readyDispatches) {
            dispatch(*this);
        }
    }

    // =========================================================
    // DÉSABONNEMENT
    // =========================================================

    template<typename T>
    void unsubscribe(int id) {
        auto it = m_handlers.find(typeid(T));
        if (it == m_handlers.end()) return;

        auto& vec = it->second;
        vec.erase(
            std::remove_if(vec.begin(), vec.end(),
                [id](const std::shared_ptr<HandlerBase>& h) {
                    return h->id == id;
                }),
            vec.end()
        );

        m_handlerTypes.erase(id);
    }

    void unsubscribeAll(int id) {
        auto it = m_handlerTypes.find(id);
        if (it != m_handlerTypes.end()) {
            auto& vec = m_handlers[it->second];
            vec.erase(
                std::remove_if(vec.begin(), vec.end(),
                    [id](const std::shared_ptr<HandlerBase>& h) {
                        return h->id == id;
                    }),
                vec.end()
            );
            m_handlerTypes.erase(it);
        }
    }

    // =========================================================
    // NETTOYAGE
    // =========================================================

    template<typename T>
    void clear() {
        m_handlers.erase(typeid(T));
        for (auto it = m_handlerTypes.begin(); it != m_handlerTypes.end();) {
            if (it->second == typeid(T)) it = m_handlerTypes.erase(it);
            else ++it;
        }
    }

    void clearAll() {
        m_handlers.clear();
        m_handlerTypes.clear();
        m_delayedEvents.clear();
        m_stats = Stats{};
    }

    // =========================================================
    // STATISTIQUES
    // =========================================================

    template<typename T>
    size_t getCount() const {
        auto it = m_handlers.find(typeid(T));
        return it == m_handlers.end() ? 0 : it->second.size();
    }

    size_t getTotalHandlerCount() const {
        size_t total = 0;
        for (const auto& pair : m_handlers) total += pair.second.size();
        return total;
    }

    const Stats& getStats() const { return m_stats; }
    void resetStats() { m_stats = Stats{}; }

    // =========================================================
    // CALLBACKS GLOBAUX
    // =========================================================

    void onPublish(std::function<void(const Event&)> callback) { m_onPublish = callback; }
    void onHandle(std::function<void(const Event&, int)> callback) { m_onHandle = callback; }

    // =========================================================
    // UTILITAIRES
    // =========================================================

    void setGlobalTime(float time) { m_globalTime = time; }
    float getGlobalTime() const { return m_globalTime; }

    void printStats() const {
        std::cout << "=== EventBus Stats ===" << std::endl;
        std::cout << "Published: " << m_stats.publishedCount << std::endl;
        std::cout << "Handled: " << m_stats.handledCount << std::endl;
        std::cout << "Delayed: " << m_stats.delayedCount << std::endl;
        std::cout << "Active Handlers: " << getTotalHandlerCount() << std::endl;
        std::cout << "=====================" << std::endl;
    }
};

// =========================================================
// ÉVÉNEMENTS PRÉDÉFINIS
// =========================================================

struct OnUpdate : public Event {
    float deltaTime;
    OnUpdate(float dt) : deltaTime(dt) {}
    std::string getName() const override { return "OnUpdate"; }
};

struct OnRender : public Event {
    sf::RenderWindow* window;
    OnRender(sf::RenderWindow* w) : window(w) {}
    std::string getName() const override { return "OnRender"; }
};

struct OnKeyPressed : public Event {
    sf::Keyboard::Key key;
    OnKeyPressed(sf::Keyboard::Key k) : key(k) {}
    std::string getName() const override { return "OnKeyPressed"; }
};

struct OnMouseClick : public Event {
    sf::Vector2f position;
    sf::Mouse::Button button;
    OnMouseClick(const sf::Vector2f& pos, sf::Mouse::Button btn)
        : position(pos), button(btn) {}
    std::string getName() const override { return "OnMouseClick"; }
};

struct OnCollision : public Event {
    std::string tagA;
    std::string tagB;
    sf::Vector2f point;
    OnCollision(const std::string& a, const std::string& b, const sf::Vector2f& p)
        : tagA(a), tagB(b), point(p) {}
    std::string getName() const override { return "OnCollision"; }
};

struct OnDamage : public Event {
    int damage;
    std::string source;
    std::string target;
    OnDamage(int d, const std::string& src, const std::string& tgt)
        : damage(d), source(src), target(tgt) {}
    std::string getName() const override { return "OnDamage"; }
};

struct OnDeath : public Event {
    std::string entityName;
    OnDeath(const std::string& name) : entityName(name) {}
    std::string getName() const override { return "OnDeath"; }
};

struct OnScore : public Event {
    int points;
    std::string reason;
    OnScore(int p, const std::string& r) : points(p), reason(r) {}
    std::string getName() const override { return "OnScore"; }
};

} // namespace win