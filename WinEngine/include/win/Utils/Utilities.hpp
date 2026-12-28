// win/Utils/Utilities.hpp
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
#include <thread>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <random>
#include <sstream>
#include <ctime>
#include <iomanip>
#include <cmath>
#include <fstream>
#include <cstdarg>

namespace win {

// =========================================================
// MATHÉMATIQUES
// =========================================================

constexpr float PI = 3.14159265358979323846f;
constexpr float TAU = 6.28318530717958647692f;
constexpr float EPSILON = 0.0001f;

inline float lerp(float a, float b, float t) {
    return a + (b - a) * t;
}

inline double lerp(double a, double b, double t) {
    return a + (b - a) * t;
}

inline sf::Vector2f lerp(const sf::Vector2f& a, const sf::Vector2f& b, float t) {
    return { lerp(a.x, b.x, t), lerp(a.y, b.y, t) };
}

inline float clamp(float value, float min, float max) {
    return std::max(min, std::min(max, value));
}

inline int clamp(int value, int min, int max) {
    return std::max(min, std::min(max, value));
}

inline float smoothStep(float edge0, float edge1, float x) {
    float t = clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline float smootherStep(float edge0, float edge1, float x) {
    float t = clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * t * (t * (t * 6 - 15) + 10);
}

inline float degToRad(float degrees) {
    return degrees * PI / 180.0f;
}

inline float radToDeg(float radians) {
    return radians * 180.0f / PI;
}

inline sf::Vector2f rotatePoint(const sf::Vector2f& point, float angleDegrees) {
    float rad = degToRad(angleDegrees);
    float cosA = std::cos(rad);
    float sinA = std::sin(rad);
    return {
        point.x * cosA - point.y * sinA,
        point.x * sinA + point.y * cosA
    };
}

inline float distance(const sf::Vector2f& a, const sf::Vector2f& b) {
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    return std::sqrt(dx * dx + dy * dy);
}

inline float distanceSquared(const sf::Vector2f& a, const sf::Vector2f& b) {
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    return dx * dx + dy * dy;
}

inline sf::Vector2f normalize(const sf::Vector2f& v) {
    float len = std::sqrt(v.x * v.x + v.y * v.y);
    if (len < EPSILON) return {0.f, 0.f};
    return { v.x / len, v.y / len };
}

inline float dot(const sf::Vector2f& a, const sf::Vector2f& b) {
    return a.x * b.x + a.y * b.y;
}

inline float cross(const sf::Vector2f& a, const sf::Vector2f& b) {
    return a.x * b.y - a.y * b.x;
}

// =========================================================
// GÉNÉRATEUR ALÉATOIRE
// =========================================================

class Random {
private:
    std::mt19937 m_rng;

public:
    Random() : m_rng(std::chrono::steady_clock::now().time_since_epoch().count()) {}

    explicit Random(uint32_t seed) : m_rng(seed) {}

    void setSeed(uint32_t seed) {
        m_rng.seed(seed);
    }

    float range(float min, float max) {
        std::uniform_real_distribution<float> dist(min, max);
        return dist(m_rng);
    }

    double range(double min, double max) {
        std::uniform_real_distribution<double> dist(min, max);
        return dist(m_rng);
    }

    int range(int min, int max) {
        std::uniform_int_distribution<int> dist(min, max);
        return dist(m_rng);
    }

    uint32_t range(uint32_t min, uint32_t max) {
        std::uniform_int_distribution<uint32_t> dist(min, max);
        return dist(m_rng);
    }

    bool chance(float percent) {
        return range(0.0f, 100.0f) < percent;
    }

    bool boolean() {
        return range(0, 1) == 1;
    }

    sf::Color color() {
        return sf::Color(
            range(0, 255),
            range(0, 255),
            range(0, 255),
            range(0, 255)
        );
    }

    sf::Color color(uint8_t minAlpha, uint8_t maxAlpha) {
        return sf::Color(
            range(0, 255),
            range(0, 255),
            range(0, 255),
            range(minAlpha, maxAlpha)
        );
    }

    sf::Vector2f direction() {
        float angle = range(0.0f, TAU);
        return { std::cos(angle), std::sin(angle) };
    }

    sf::Vector2f pointInCircle(float radius) {
        float angle = range(0.0f, TAU);
        float r = range(0.0f, radius);
        return { std::cos(angle) * r, std::sin(angle) * r };
    }

    sf::Vector2f pointInRect(const sf::FloatRect& rect) {
        return {
            range(rect.position.x, rect.position.x + rect.size.x),
            range(rect.position.y, rect.position.y + rect.size.y)
        };
    }
};

inline Random& globalRandom() {
    static Random random;
    return random;
}

// =========================================================
// FONCTIONS DE STRING
// =========================================================

inline std::vector<std::string> split(const std::string& str, char delimiter) {
    std::vector<std::string> tokens;
    std::stringstream ss(str);
    std::string token;
    while (std::getline(ss, token, delimiter)) {
        if (!token.empty()) tokens.push_back(token);
    }
    return tokens;
}

inline std::vector<std::string> split(const std::string& str, const std::string& delimiter) {
    std::vector<std::string> tokens;
    size_t start = 0;
    size_t end = str.find(delimiter);
    while (end != std::string::npos) {
        if (end > start) {
            tokens.push_back(str.substr(start, end - start));
        }
        start = end + delimiter.length();
        end = str.find(delimiter, start);
    }
    if (start < str.length()) {
        tokens.push_back(str.substr(start));
    }
    return tokens;
}

inline std::string join(const std::vector<std::string>& strings, const std::string& separator) {
    std::string result;
    for (size_t i = 0; i < strings.size(); ++i) {
        if (i > 0) result += separator;
        result += strings[i];
    }
    return result;
}

inline std::string toLower(const std::string& str) {
    std::string result = str;
    std::transform(result.begin(), result.end(), result.begin(), ::tolower);
    return result;
}

inline std::string toUpper(const std::string& str) {
    std::string result = str;
    std::transform(result.begin(), result.end(), result.begin(), ::toupper);
    return result;
}

inline bool startsWith(const std::string& str, const std::string& prefix) {
    return str.size() >= prefix.size() && str.compare(0, prefix.size(), prefix) == 0;
}

inline bool endsWith(const std::string& str, const std::string& suffix) {
    return str.size() >= suffix.size() &&
           str.compare(str.size() - suffix.size(), suffix.size(), suffix) == 0;
}

inline std::string trim(const std::string& str) {
    size_t start = str.find_first_not_of(" \t\n\r");
    if (start == std::string::npos) return "";
    size_t end = str.find_last_not_of(" \t\n\r");
    return str.substr(start, end - start + 1);
}

inline std::string format(const char* fmt, ...) {
    char buffer[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    return std::string(buffer);
}

// =========================================================
// STOPWATCH
// =========================================================

class Stopwatch {
private:
    std::chrono::steady_clock::time_point m_start;
    float m_accumulated = 0.f;
    bool m_running = false;

public:
    void start() {
        if (!m_running) {
            m_start = std::chrono::steady_clock::now();
            m_running = true;
        }
    }

    void stop() {
        if (m_running) {
            auto elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - m_start).count();
            m_accumulated += elapsed;
            m_running = false;
        }
    }

    void reset() {
        m_accumulated = 0.f;
        if (m_running) {
            m_start = std::chrono::steady_clock::now();
        }
    }

    void restart() {
        reset();
        start();
    }

    float getElapsed() const {
        if (m_running) {
            auto elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - m_start).count();
            return m_accumulated + elapsed;
        }
        return m_accumulated;
    }

    float getElapsedMs() const {
        return getElapsed() * 1000.f;
    }

    bool isRunning() const { return m_running; }
};

// =========================================================
// FPS COUNTER
// =========================================================

class FPSCounter {
private:
    std::chrono::steady_clock::time_point m_lastFrame;
    float m_fps = 0.f;
    float m_frameTime = 0.f;
    int m_frameCount = 0;
    float m_accumulator = 0.f;
    float m_updateInterval = 0.5f;

public:
    FPSCounter(float updateInterval = 0.5f) : m_updateInterval(updateInterval) {
        m_lastFrame = std::chrono::steady_clock::now();
    }

    void update() {
        auto now = std::chrono::steady_clock::now();
        float dt = std::chrono::duration<float>(now - m_lastFrame).count();
        m_lastFrame = now;
        m_frameTime = dt;

        m_frameCount++;
        m_accumulator += dt;

        if (m_accumulator >= m_updateInterval) {
            m_fps = m_frameCount / m_accumulator;
            m_frameCount = 0;
            m_accumulator = 0.f;
        }
    }

    float getFPS() const { return m_fps; }
    float getFrameTime() const { return m_frameTime; }
    float getFrameTimeMs() const { return m_frameTime * 1000.f; }
};

// =========================================================
// COLOR UTILITIES
// =========================================================

inline sf::Color hexToColor(uint32_t hex) {
    return sf::Color(
        (hex >> 16) & 0xFF,
        (hex >> 8) & 0xFF,
        hex & 0xFF
    );
}

inline uint32_t colorToHex(const sf::Color& color) {
    return (color.r << 16) | (color.g << 8) | color.b;
}

inline sf::Color hslToColor(float h, float s, float l) {
    float c = (1 - std::abs(2 * l - 1)) * s;
    float x = c * (1 - std::abs(std::fmod(h / 60.0f, 2) - 1));
    float m = l - c / 2;

    float rp = 0, gp = 0, bp = 0;
    if (h < 60) { rp = c; gp = x; }
    else if (h < 120) { rp = x; gp = c; }
    else if (h < 180) { gp = c; bp = x; }
    else if (h < 240) { gp = x; bp = c; }
    else if (h < 300) { rp = x; bp = c; }
    else { rp = c; bp = x; }

    return sf::Color(
        static_cast<uint8_t>((rp + m) * 255),
        static_cast<uint8_t>((gp + m) * 255),
        static_cast<uint8_t>((bp + m) * 255)
    );
}

inline sf::Color lerpColor(const sf::Color& a, const sf::Color& b, float t) {
    return sf::Color(
        static_cast<uint8_t>(lerp(static_cast<float>(a.r), static_cast<float>(b.r), t)),
        static_cast<uint8_t>(lerp(static_cast<float>(a.g), static_cast<float>(b.g), t)),
        static_cast<uint8_t>(lerp(static_cast<float>(a.b), static_cast<float>(b.b), t)),
        static_cast<uint8_t>(lerp(static_cast<float>(a.a), static_cast<float>(b.a), t))
    );
}

// =========================================================
// DATE ET HEURE
// =========================================================

inline std::string getTimestamp() {
    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;

    std::stringstream ss;
    ss << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S");
    ss << '.' << std::setfill('0') << std::setw(3) << ms.count();
    return ss.str();
}

inline std::string getDate() {
    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    std::stringstream ss;
    ss << std::put_time(std::localtime(&time), "%Y-%m-%d");
    return ss.str();
}

inline std::string getTime() {
    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    std::stringstream ss;
    ss << std::put_time(std::localtime(&time), "%H:%M:%S");
    return ss.str();
}

// =========================================================
// THREAD POOL
// =========================================================

class ThreadPool {
private:
    std::vector<std::thread> m_workers;
    std::queue<std::function<void()>> m_tasks;
    mutable std::mutex m_mutex;
    std::condition_variable m_cv;
    std::atomic<bool> m_stop{false};

public:
    explicit ThreadPool(size_t threads = std::thread::hardware_concurrency()) {
        for (size_t i = 0; i < threads; ++i) {
            m_workers.emplace_back([this] {
                while (true) {
                    std::function<void()> task;
                    {
                        std::unique_lock<std::mutex> lock(m_mutex);
                        m_cv.wait(lock, [this] { return m_stop || !m_tasks.empty(); });
                        if (m_stop && m_tasks.empty()) return;
                        task = std::move(m_tasks.front());
                        m_tasks.pop();
                    }
                    task();
                }
            });
        }
    }

    ~ThreadPool() {
        {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_stop = true;
        }
        m_cv.notify_all();
        for (auto& worker : m_workers) {
            if (worker.joinable()) worker.join();
        }
    }

    template<typename F>
    void enqueue(F&& f) {
        {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_tasks.emplace(std::forward<F>(f));
        }
        m_cv.notify_one();
    }

    size_t pendingTasks() const {
        std::unique_lock<std::mutex> lock(m_mutex);
        return m_tasks.size();
    }

    void waitForAll() {
        while (pendingTasks() > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }
};

// =========================================================
// SCOPE GUARD
// =========================================================

template<typename F>
class ScopeGuard {
private:
    F m_func;
    bool m_active = true;

public:
    explicit ScopeGuard(F&& func) : m_func(std::forward<F>(func)) {}

    ~ScopeGuard() {
        if (m_active) m_func();
    }

    void dismiss() { m_active = false; }

    ScopeGuard(ScopeGuard&& other) noexcept
        : m_func(std::move(other.m_func)), m_active(other.m_active) {
        other.dismiss();
    }

    ScopeGuard& operator=(ScopeGuard&& other) noexcept {
        if (this != &other) {
            if (m_active) m_func();
            m_func = std::move(other.m_func);
            m_active = other.m_active;
            other.dismiss();
        }
        return *this;
    }

    ScopeGuard(const ScopeGuard&) = delete;
    ScopeGuard& operator=(const ScopeGuard&) = delete;
};

template<typename F>
ScopeGuard<F> makeScopeGuard(F&& func) {
    return ScopeGuard<F>(std::forward<F>(func));
}

// =========================================================
// SINGLETON HELPER
// =========================================================

template<typename T>
class Singleton {
private:
    static std::unique_ptr<T> m_instance;
    static std::once_flag m_onceFlag;

protected:
    Singleton() = default;
    virtual ~Singleton() = default;

public:
    Singleton(const Singleton&) = delete;
    Singleton& operator=(const Singleton&) = delete;

    static T& get() {
        std::call_once(m_onceFlag, [] {
            m_instance.reset(new T());
        });
        return *m_instance;
    }

    static void destroy() {
        m_instance.reset();
        m_onceFlag = std::once_flag();
    }
};

template<typename T>
std::unique_ptr<T> Singleton<T>::m_instance;

template<typename T>
std::once_flag Singleton<T>::m_onceFlag;

// =========================================================
// PROFILER SIMPLE
// =========================================================

class Profiler {
private:
    struct Entry {
        std::string name;
        Stopwatch stopwatch;
        int calls = 0;
        float totalTime = 0.f;
    };

    std::unordered_map<std::string, Entry> m_entries;
    std::string m_currentSection;

public:
    void begin(const std::string& name) {
        m_currentSection = name;
        auto& entry = m_entries[name];
        if (entry.name.empty()) entry.name = name;
        entry.stopwatch.start();
    }

    void end() {
        if (m_currentSection.empty()) return;
        auto& entry = m_entries[m_currentSection];
        entry.stopwatch.stop();
        entry.totalTime += entry.stopwatch.getElapsed();
        entry.calls++;
        entry.stopwatch.reset();
        m_currentSection.clear();
    }

    void printStats() const {
        std::cout << "\n=== PROFILER STATS ===" << std::endl;
        for (const auto& [name, entry] : m_entries) {
            float avg = entry.calls > 0 ? entry.totalTime / entry.calls : 0.f;
            std::cout << name << ": " << entry.calls << " calls, "
                      << "total: " << entry.totalTime * 1000.f << "ms, "
                      << "avg: " << avg * 1000.f << "ms" << std::endl;
        }
        std::cout << "=====================" << std::endl;
    }

    void reset() {
        m_entries.clear();
        m_currentSection.clear();
    }
};

} // namespace win
