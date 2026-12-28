#pragma once
#include <vector>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <atomic>
#include <queue>
#include <type_traits>
#include <optional>
#include <thread>
#include <chrono>
#include <algorithm>

namespace win {

// =========================================================
// STATISTIQUES DU POOL
// =========================================================
struct PoolStats {
    size_t capacity = 0;
    size_t activeCount = 0;
    size_t freeCount = 0;
    size_t peakActive = 0;
    size_t totalAcquired = 0;
    size_t totalReleased = 0;
    size_t timesFull = 0;
    float utilization = 0.f;
};

// =========================================================
// POLITIQUE DE CROISSANCE
// =========================================================
enum class GrowthPolicy {
    None,           // Ne pas grandir
    Linear,         // Grandir d'une taille fixe
    Exponential,    // Doubler la taille
    Dynamic         // Adapter selon l'utilisation
};

// =========================================================
// OPTIONS DU POOL
// =========================================================
template<typename T>
struct PoolOptions {
    size_t initialSize = 32;
    size_t maxSize = 0;                 // 0 = illimité
    GrowthPolicy growthPolicy = GrowthPolicy::Exponential;
    size_t growthAmount = 16;           // Pour Linear
    float growthThreshold = 0.8f;       // Seuil de croissance (80% plein)
    bool threadSafe = false;
    bool autoReset = true;              // Réinitialiser les objets à la libération
    std::function<void(T&)> onAcquire;  // Callback à l'acquisition
    std::function<void(T&)> onRelease;  // Callback à la libération
    std::function<void(T&)> onReset;    // Callback pour réinitialiser
};

// =========================================================
// OBJECT POOL AMÉLIORÉ
// =========================================================
template<typename T>
class ObjectPool {
private:
    struct alignas(alignof(T)) PoolSlot {
        T object;
        bool active = false;
        size_t version = 0;  // Pour détecter les use-after-free
    };

    std::deque<PoolSlot> m_slots;
    std::queue<size_t> m_freeIndices;  // Indices libres (O(1) allocation)
    mutable std::mutex m_mutex;        // Pour thread-safe
    std::atomic<bool> m_threadSafe{false};
    mutable std::atomic<size_t> m_callbackPins{0};

    struct ActiveSlot {
        size_t index;
        size_t version;
        T* object;
    };

    class CallbackPin {
        const ObjectPool& m_pool;
    public:
        explicit CallbackPin(const ObjectPool& pool) : m_pool(pool) {
            m_pool.m_callbackPins.fetch_add(1);
        }
        ~CallbackPin() { m_pool.m_callbackPins.fetch_sub(1); }
    };

    // Statistiques
    PoolStats m_stats;
    mutable std::mutex m_statsMutex;

    // Options
    PoolOptions<T> m_options;
    size_t m_maxSize;

    // Callbacks
    std::function<void(T&)> m_onAcquire;
    std::function<void(T&)> m_onRelease;
    std::function<void(T&)> m_onReset;

public:
    // =========================================================
    // CONSTRUCTEURS
    // =========================================================

    explicit ObjectPool(const PoolOptions<T>& options = {})
        : m_options(options), m_maxSize(options.maxSize) {

        m_threadSafe = options.threadSafe;
        m_onAcquire = options.onAcquire;
        m_onRelease = options.onRelease;
        m_onReset = options.onReset;

        if (options.initialSize > 0) {
            resize(options.initialSize);
        }
    }

    explicit ObjectPool(size_t size) : ObjectPool() {
        resize(size);
    }

    ~ObjectPool() {
        // S'assurer que tous les objets sont libérés
        releaseAll();
    }

    // =========================================================
    // ACQUISITION
    // =========================================================

    // Acquérir un objet (retourne nullptr si pool plein)
    T* acquire() {
        CallbackPin callbackPin(*this);
        T* obj = nullptr;
        if (m_threadSafe) {
            std::lock_guard<std::mutex> lock(m_mutex);
            obj = acquireInternal();
        } else {
            obj = acquireInternal();
        }
        if (obj) {
            if (m_options.autoReset && m_onReset) m_onReset(*obj);
            if (m_onAcquire) m_onAcquire(*obj);
        }
        return obj;
    }

    // Acquérir avec callback (construction personnalisée)
    template<typename... Args>
    T* acquireEmplace(Args&&... args) {
        T* obj = acquire();
        if (obj) {
            *obj = T(std::forward<Args>(args)...);
        }
        return obj;
    }

    // Acquérir avec attente (bloque jusqu'à disponibilité)
    T* acquireWait() {
        while (true) {
            T* obj = acquire();
            if (obj) return obj;
            std::this_thread::sleep_for(std::chrono::microseconds(100));
        }
    }

    // Acquérir avec timeout
    T* acquireTimeout(std::chrono::milliseconds timeout) {
        auto start = std::chrono::steady_clock::now();
        while (true) {
            T* obj = acquire();
            if (obj) return obj;
            if (std::chrono::steady_clock::now() - start > timeout) return nullptr;
            std::this_thread::sleep_for(std::chrono::microseconds(100));
        }
    }

    // =========================================================
    // LIBÉRATION
    // =========================================================

    void release(T* obj) {
        if (!obj) return;

        CallbackPin callbackPin(*this);
        bool released = false;
        if (m_threadSafe) {
            std::lock_guard<std::mutex> lock(m_mutex);
            released = releaseInternal(obj);
        } else {
            released = releaseInternal(obj);
        }
        if (released && m_onRelease) m_onRelease(*obj);
    }

    void releaseIf(std::function<bool(T&)> condition) {
        CallbackPin callbackPin(*this);
        const std::vector<ActiveSlot> active = snapshotActiveSlots();
        std::vector<T*> released;
        for (const ActiveSlot& slot : active) {
            if (!condition(*slot.object)) continue;
            bool didRelease = false;
            if (m_threadSafe) {
                std::lock_guard<std::mutex> lock(m_mutex);
                if (slot.index < m_slots.size() && m_slots[slot.index].active &&
                    m_slots[slot.index].version == slot.version) {
                    didRelease = releaseInternal(slot.object);
                }
            } else if (slot.index < m_slots.size() && m_slots[slot.index].active &&
                       m_slots[slot.index].version == slot.version) {
                didRelease = releaseInternal(slot.object);
            }
            if (didRelease) released.push_back(slot.object);
        }
        if (m_onRelease) for (T* obj : released) m_onRelease(*obj);
    }

    void releaseAll() {
        CallbackPin callbackPin(*this);
        std::vector<T*> released;
        if (m_threadSafe) {
            std::lock_guard<std::mutex> lock(m_mutex);
            released = releaseAllInternal();
        } else {
            released = releaseAllInternal();
        }
        if (m_onRelease) for (T* obj : released) m_onRelease(*obj);
    }

    // =========================================================
    // ITÉRATION
    // =========================================================

    void forEach(std::function<void(T&)> fn) {
        CallbackPin callbackPin(*this);
        for (const ActiveSlot& slot : snapshotActiveSlots()) fn(*slot.object);
    }

    void forEachConst(std::function<void(const T&)> fn) const {
        CallbackPin callbackPin(*this);
        for (const ActiveSlot& slot : snapshotActiveSlots()) fn(*slot.object);
    }

    // =========================================================
    // RECHERCHE
    // =========================================================

    template<typename Predicate>
    T* find(Predicate pred) {
        CallbackPin callbackPin(*this);
        for (const ActiveSlot& slot : snapshotActiveSlots()) {
            if (pred(*slot.object)) return slot.object;
        }
        return nullptr;
    }

    template<typename Predicate>
    std::vector<T*> findAll(Predicate pred) {
        CallbackPin callbackPin(*this);
        std::vector<T*> result;
        for (const ActiveSlot& slot : snapshotActiveSlots()) {
            if (pred(*slot.object)) result.push_back(slot.object);
        }
        return result;
    }

    // =========================================================
    // GESTION DE LA TAILLE
    // =========================================================

    bool resize(size_t newSize) {
        if (m_threadSafe) {
            std::lock_guard<std::mutex> lock(m_mutex);
            return resizeInternal(newSize);
        }
        return resizeInternal(newSize);
    }

    void shrinkToFit() {
        if (m_threadSafe) {
            std::lock_guard<std::mutex> lock(m_mutex);
            shrinkToFitInternal();
        } else {
            shrinkToFitInternal();
        }
    }

    bool grow() {
        if (m_threadSafe) {
            std::lock_guard<std::mutex> lock(m_mutex);
            return growInternal();
        }
        return growInternal();
    }

    // =========================================================
    // ACCÈS DIRECT
    // =========================================================

    T* get(size_t index) {
        if (m_threadSafe) {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (index >= m_slots.size()) return nullptr;
            return m_slots[index].active ? &m_slots[index].object : nullptr;
        }
        if (index >= m_slots.size()) return nullptr;
        return m_slots[index].active ? &m_slots[index].object : nullptr;
    }

    bool isActive(size_t index) const {
        if (m_threadSafe) {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (index >= m_slots.size()) return false;
            return m_slots[index].active;
        }
        if (index >= m_slots.size()) return false;
        return m_slots[index].active;
    }

    // =========================================================
    // STATISTIQUES
    // =========================================================

    PoolStats getStats() const {
        if (m_threadSafe) {
            std::lock_guard<std::mutex> lock(m_mutex);
            return m_stats;
        }
        return m_stats;
    }

    size_t getActiveCount() const { return getStats().activeCount; }
    size_t getFreeCount() const { return getStats().freeCount; }
    size_t getCapacity() const { return getStats().capacity; }
    bool isFull() const {
        PoolStats stats = getStats();
        if (m_maxSize > 0) {
            return stats.activeCount >= m_maxSize;
        }
        return stats.activeCount >= stats.capacity && m_options.growthPolicy == GrowthPolicy::None;
    }
    float getUtilization() const { return getStats().utilization; }

    // =========================================================
    // VALIDATION
    // =========================================================

    bool isValid(T* obj) const {
        if (m_threadSafe) {
            std::lock_guard<std::mutex> lock(m_mutex);
            for (size_t i = 0; i < m_slots.size(); i++) {
                if (&m_slots[i].object == obj) {
                    return m_slots[i].active;
                }
            }
            return false;
        }
        for (size_t i = 0; i < m_slots.size(); i++) {
            if (&m_slots[i].object == obj) {
                return m_slots[i].active;
            }
        }
        return false;
    }

    // =========================================================
    // CALLBACKS
    // =========================================================

    void setOnAcquire(std::function<void(T&)> cb) { m_onAcquire = cb; }
    void setOnRelease(std::function<void(T&)> cb) { m_onRelease = cb; }
    void setOnReset(std::function<void(T&)> cb) { m_onReset = cb; }

private:
    std::vector<ActiveSlot> snapshotActiveSlots() const {
        std::vector<ActiveSlot> active;
        auto collect = [&] {
            active.reserve(m_stats.activeCount);
            for (size_t i = 0; i < m_slots.size(); ++i) {
                if (m_slots[i].active) {
                    active.push_back({i, m_slots[i].version,
                                      const_cast<T*>(&m_slots[i].object)});
                }
            }
        };
        if (m_threadSafe) {
            std::lock_guard<std::mutex> lock(m_mutex);
            collect();
        } else {
            collect();
        }
        return active;
    }

    // =========================================================
    // IMPLÉMENTATIONS INTERNES
    // =========================================================

    T* acquireInternal() {
        // Vérifier les indices libres
        if (!m_freeIndices.empty()) {
            size_t index = m_freeIndices.front();
            m_freeIndices.pop();

            PoolSlot& slot = m_slots[index];
            slot.active = true;
            slot.version++;

            m_stats.totalAcquired++;
            updateStats();
            return &slot.object;
        }

        // Essayer de grandir si possible (sans re-verrouiller m_mutex)
        if (shouldGrow()) {
            if (growInternal()) {
                return acquireInternal(); // Réessayer
            }
        }

        // Pool plein
        m_stats.timesFull++;
        return nullptr;
    }

    bool releaseInternal(T* obj) {
        for (size_t i = 0; i < m_slots.size(); i++) {
            if (&m_slots[i].object == obj && m_slots[i].active) {
                m_slots[i].active = false;
                m_freeIndices.push(i);
                m_stats.totalReleased++;
                updateStats();
                return true;
            }
        }
        return false;
    }

    std::vector<T*> releaseIfInternal(std::function<bool(T&)> condition) {
        std::vector<T*> released;
        for (size_t i = 0; i < m_slots.size(); i++) {
            if (m_slots[i].active && condition(m_slots[i].object)) {
                m_slots[i].active = false;
                m_freeIndices.push(i);
                m_stats.totalReleased++;
                released.push_back(&m_slots[i].object);
            }
        }
        updateStats();
        return released;
    }

    std::vector<T*> releaseAllInternal() {
        std::vector<T*> released;
        for (size_t i = 0; i < m_slots.size(); i++) {
            if (m_slots[i].active) {
                m_slots[i].active = false;
                m_freeIndices.push(i);
                m_stats.totalReleased++;
                released.push_back(&m_slots[i].object);
            }
        }
        updateStats();
        return released;
    }

    void forEachInternal(std::function<void(T&)> fn) {
        for (auto& slot : m_slots) {
            if (slot.active) fn(slot.object);
        }
    }

    void forEachConstInternal(std::function<void(const T&)> fn) const {
        for (const auto& slot : m_slots) {
            if (slot.active) fn(slot.object);
        }
    }

    template<typename Predicate>
    T* findInternal(Predicate pred) {
        for (auto& slot : m_slots) {
            if (slot.active && pred(slot.object)) {
                return &slot.object;
            }
        }
        return nullptr;
    }

    template<typename Predicate>
    std::vector<T*> findAllInternal(Predicate pred) {
        std::vector<T*> result;
        for (auto& slot : m_slots) {
            if (slot.active && pred(slot.object)) {
                result.push_back(&slot.object);
            }
        }
        return result;
    }

    bool growInternal() {
        if (m_options.growthPolicy == GrowthPolicy::None) return false;

        size_t currentSize = m_slots.size();
        size_t newSize = currentSize;
        switch (m_options.growthPolicy) {
            case GrowthPolicy::Linear:
                newSize += std::max<size_t>(1, m_options.growthAmount);
                break;
            case GrowthPolicy::Exponential:
                newSize = currentSize > 0 ? currentSize * 2 : std::max<size_t>(1, m_options.initialSize);
                break;
            case GrowthPolicy::Dynamic:
                newSize += std::max<size_t>(1, std::max(m_options.growthAmount, m_stats.activeCount / 4));
                break;
            default:
                break;
        }

        if (m_maxSize > 0 && newSize > m_maxSize) {
            newSize = m_maxSize;
            if (newSize <= currentSize) return false;
        }

        return resizeInternal(newSize);
    }

    bool resizeInternal(size_t newSize) {
        if (newSize <= m_slots.size()) return false;
        if (m_maxSize > 0 && newSize > m_maxSize) newSize = m_maxSize;
        if (newSize <= m_slots.size()) return false;

        size_t oldSize = m_slots.size();
        m_slots.resize(newSize);

        // Ajouter les nouveaux indices à la file des libres
        for (size_t i = oldSize; i < newSize; i++) {
            m_freeIndices.push(i);
        }

        updateStats();
        return true;
    }

    void shrinkToFitInternal() {
        if (m_callbackPins.load() != 0) return;
        // Supprimer les slots inactifs à la fin
        while (!m_slots.empty() && !m_slots.back().active) {
            m_slots.pop_back();
        }
        m_slots.shrink_to_fit();

        // Reconstruire m_freeIndices pour éviter les indices hors limites
        std::queue<size_t> empty;
        std::swap(m_freeIndices, empty);
        for (size_t i = 0; i < m_slots.size(); ++i) {
            if (!m_slots[i].active) {
                m_freeIndices.push(i);
            }
        }

        updateStats();
    }

    void updateStats() {
        size_t active = 0;
        for (const auto& slot : m_slots) {
            if (slot.active) active++;
        }

        m_stats.capacity = m_slots.size();
        m_stats.activeCount = active;
        m_stats.freeCount = m_stats.capacity - active;
        m_stats.peakActive = std::max(m_stats.peakActive, active);
        m_stats.utilization = m_stats.capacity > 0 ?
            static_cast<float>(active) / m_stats.capacity : 0.f;
    }

    bool shouldGrow() const {
        if (m_options.growthPolicy == GrowthPolicy::None) return false;
        if (m_maxSize > 0 && m_slots.size() >= m_maxSize) return false;

        float utilization = m_stats.utilization;
        return utilization >= m_options.growthThreshold;
    }
};

// =========================================================
// RAII WRAPPER POUR ACQUISITION AUTOMATIQUE
// =========================================================
template<typename T>
class PoolHandle {
private:
    ObjectPool<T>* m_pool = nullptr;
    T* m_obj = nullptr;

public:
    PoolHandle() = default;

    PoolHandle(ObjectPool<T>& pool) : m_pool(&pool) {
        m_obj = m_pool->acquire();
    }

    ~PoolHandle() {
        if (m_obj && m_pool) {
            m_pool->release(m_obj);
        }
    }

    PoolHandle(const PoolHandle&) = delete;
    PoolHandle& operator=(const PoolHandle&) = delete;

    PoolHandle(PoolHandle&& other) noexcept
        : m_pool(other.m_pool), m_obj(other.m_obj) {
        other.m_pool = nullptr;
        other.m_obj = nullptr;
    }

    PoolHandle& operator=(PoolHandle&& other) noexcept {
        if (this != &other) {
            if (m_obj && m_pool) m_pool->release(m_obj);
            m_pool = other.m_pool;
            m_obj = other.m_obj;
            other.m_pool = nullptr;
            other.m_obj = nullptr;
        }
        return *this;
    }

    T* get() const { return m_obj; }
    T* operator->() const { return m_obj; }
    T& operator*() const { return *m_obj; }
    explicit operator bool() const { return m_obj != nullptr; }

    void release() {
        if (m_obj && m_pool) {
            m_pool->release(m_obj);
            m_obj = nullptr;
        }
    }
};

} // namespace win