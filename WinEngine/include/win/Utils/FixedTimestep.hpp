#pragma once
#include <functional>
#include <chrono>
#include <vector>
#include <algorithm>
#include <cmath>
#include <iostream>

namespace win {

// =========================================================
// STATISTIQUES DU TIMESTEP
// =========================================================
struct TimestepStats {
    int totalUpdates = 0;           // Nombre total d'updates
    int updatesThisFrame = 0;       // Updates dans la frame courante
    float averageDeltaTime = 0.f;   // Delta moyen
    float minDeltaTime = 0.f;       // Delta minimum
    float maxDeltaTime = 0.f;       // Delta maximum
    float totalTime = 0.f;          // Temps total écoulé
    float lastFrameTime = 0.f;      // Temps de la dernière frame
    float maxFrameTime = 0.f;       // Temps max d'une frame
    float fixedUpdateTime = 0.f;    // Temps moyen d'un fixed update
};

// =========================================================
// MODES D'INTERPOLATION
// =========================================================
enum class InterpolationMode {
    Linear,                         // Interpolation linéaire
    SmoothStep,                     // Courbe lisse (ease in/out)
    SmootherStep,                   // Courbe encore plus lisse
    Cubic,                          // Cubique
    Cosine,                         // Cosinus
    None                            // Pas d'interpolation
};

// =========================================================
// FIXED TIMESTEP AMÉLIORÉ
// =========================================================
class FixedTimestep {
private:
    // Paramètres
    float m_fixedDt = 1.f / 60.f;
    float m_accumulator = 0.f;
    float m_maxAccumulator = 0.25f;
    float m_timeScale = 1.f;        // Ralentir/accélérer le temps
    float m_elapsedTime = 0.f;      // Temps total écoulé

    // Interpolation
    InterpolationMode m_interpolationMode = InterpolationMode::Linear;
    bool m_interpolationEnabled = true;

    // Prédiction (pour réduire la latence)
    bool m_predictionEnabled = false;
    float m_predictionAmount = 0.5f;

    // Statistiques
    TimestepStats m_stats;
    std::chrono::steady_clock::time_point m_lastFrameTime;

    // Callbacks
    std::function<void(float)> m_onPreUpdate;
    std::function<void(float)> m_onPostUpdate;
    std::function<void(float)> m_onFixedUpdateStart;
    std::function<void(float)> m_onFixedUpdateEnd;
    std::function<void(float)> m_onInterpolation;

    // File d'attente pour les updates
    std::vector<std::function<void(float)>> m_pendingUpdates;
    std::vector<std::function<void(float)>> m_pendingInterpolations;

    // Performances
    bool m_autoAdapt = false;
    float m_targetFrameTime = 1.f / 60.f;
    float m_adaptSmoothing = 0.1f;

public:
    explicit FixedTimestep(float fixedDt = 1.f / 60.f, float maxAccumulator = 0.25f)
    {
        setFixedDt(fixedDt);
        setMaxAccumulator(maxAccumulator);
        m_lastFrameTime = std::chrono::steady_clock::now();
    }

    // =========================================================
    // UPDATE PRINCIPAL
    // =========================================================

    void update(float dt, std::function<void(float)> fixedUpdate) {
        if (!std::isfinite(dt)) return;
        // Appliquer l'échelle de temps
        dt *= m_timeScale;
        if (!std::isfinite(dt)) return;

        // Callback pré-update
        if (m_onPreUpdate) m_onPreUpdate(dt);

        // Mettre à jour les statistiques
        m_stats.lastFrameTime = dt;
        m_stats.maxFrameTime = std::max(m_stats.maxFrameTime, dt);
        m_stats.updatesThisFrame = 0;

        // Auto-adaptation du pas fixe
        if (m_autoAdapt) {
            adaptFixedStep(dt);
        }

        // Ajouter au accumulateur (avec limite)
        m_accumulator += dt;
        if (m_accumulator > m_maxAccumulator) {
            m_accumulator = m_maxAccumulator;
        }

        // Exécuter les updates fixes
        auto startTime = std::chrono::steady_clock::now();

        while (m_accumulator >= m_fixedDt) {
            if (m_onFixedUpdateStart) m_onFixedUpdateStart(m_fixedDt);

            fixedUpdate(m_fixedDt);
            m_stats.totalUpdates++;
            m_stats.updatesThisFrame++;
            m_elapsedTime += m_fixedDt;

            if (m_onFixedUpdateEnd) m_onFixedUpdateEnd(m_fixedDt);

            m_accumulator -= m_fixedDt;
        }

        // Mesurer le temps des fixed updates
        auto endTime = std::chrono::steady_clock::now();
        float fixedUpdateTime = std::chrono::duration<float>(endTime - startTime).count();
        m_stats.fixedUpdateTime = m_stats.fixedUpdateTime * 0.95f + fixedUpdateTime * 0.05f;

        // Exécuter les updates en attente
        std::vector<std::function<void(float)>> pendingUpdates;
        pendingUpdates.swap(m_pendingUpdates);
        for (auto& update : pendingUpdates) {
            update(dt);
        }

        // Callback post-update
        if (m_onPostUpdate) m_onPostUpdate(dt);

        // Mettre à jour les statistiques globales
        updateStats(dt);
    }

    // Version avec interpolation (rendu)
    void update(float dt,
                std::function<void(float)> fixedUpdate,
                std::function<void(float)> renderUpdate) {
        update(dt, fixedUpdate);

        if (m_interpolationEnabled) {
            float alpha = getAlpha();

            // Appliquer l'interpolation
            alpha = applyInterpolation(alpha);

            if (m_onInterpolation) m_onInterpolation(alpha);

            renderUpdate(alpha);

            // Exécuter les interpolations en attente
            std::vector<std::function<void(float)>> pendingInterpolations;
            pendingInterpolations.swap(m_pendingInterpolations);
            for (auto& interp : pendingInterpolations) {
                interp(alpha);
            }
        } else {
            renderUpdate(1.f);
        }
    }

    // Version avec prédiction (réduit la latence)
    void updatePredicted(float dt,
                         std::function<void(float)> fixedUpdate,
                         std::function<void(float)> renderUpdate) {
        update(dt, fixedUpdate);

        if (m_predictionEnabled) {
            float alpha = getAlpha();
            float predictedAlpha = alpha + m_predictionAmount * getFixedDt();
            predictedAlpha = std::min(1.f, predictedAlpha);
            predictedAlpha = applyInterpolation(predictedAlpha);
            renderUpdate(predictedAlpha);
        } else {
            renderUpdate(applyInterpolation(getAlpha()));
        }
    }

    // =========================================================
    // INTERPOLATION
    // =========================================================

    float getAlpha() const {
        return m_accumulator / m_fixedDt;
    }

    float getInterpolatedAlpha() const {
        return applyInterpolation(getAlpha());
    }

    void setInterpolationMode(InterpolationMode mode) {
        m_interpolationMode = mode;
    }

    void enableInterpolation(bool enable) {
        m_interpolationEnabled = enable;
    }

    // =========================================================
    // PRÉDICTION
    // =========================================================

    void enablePrediction(bool enable, float amount = 0.5f) {
        m_predictionEnabled = enable;
        m_predictionAmount = std::max(0.f, std::min(1.f, amount));
    }

    // =========================================================
    // CONFIGURATION
    // =========================================================

    void setFixedDt(float dt) {
        if (std::isfinite(dt) && dt > 0.f) m_fixedDt = dt;
    }
    float getFixedDt() const { return m_fixedDt; }

    void setMaxAccumulator(float max) {
        if (std::isfinite(max) && max > 0.f) m_maxAccumulator = max;
    }
    float getMaxAccumulator() const { return m_maxAccumulator; }

    void setTimeScale(float scale) {
        if (std::isfinite(scale)) m_timeScale = std::max(0.f, scale);
    }
    float getTimeScale() const { return m_timeScale; }

    void enableAutoAdapt(bool enable, float targetFPS = 60.f) {
        m_autoAdapt = enable;
        m_targetFrameTime = 1.f / targetFPS;
    }

    // =========================================================
    // CALLBACKS
    // =========================================================

    void onPreUpdate(std::function<void(float)> callback) { m_onPreUpdate = callback; }
    void onPostUpdate(std::function<void(float)> callback) { m_onPostUpdate = callback; }
    void onFixedUpdateStart(std::function<void(float)> callback) { m_onFixedUpdateStart = callback; }
    void onFixedUpdateEnd(std::function<void(float)> callback) { m_onFixedUpdateEnd = callback; }
    void onInterpolation(std::function<void(float)> callback) { m_onInterpolation = callback; }

    // =========================================================
    // PENDING UPDATES
    // =========================================================

    void addPendingUpdate(std::function<void(float)> update) {
        m_pendingUpdates.push_back(update);
    }

    void addPendingInterpolation(std::function<void(float)> interpolation) {
        m_pendingInterpolations.push_back(interpolation);
    }

    // =========================================================
    // UTILITAIRES
    // =========================================================

    void reset() {
        m_accumulator = 0.f;
        m_elapsedTime = 0.f;
        m_stats = TimestepStats{};
        m_pendingUpdates.clear();
        m_pendingInterpolations.clear();
    }

    float getElapsedTime() const { return m_elapsedTime; }
    bool isLagging() const { return m_accumulator > m_fixedDt * 2; }

    const TimestepStats& getStats() const { return m_stats; }

    void printStats() const {
        std::cout << "=== FixedTimestep Stats ===" << std::endl;
        std::cout << "Total Updates: " << m_stats.totalUpdates << std::endl;
        std::cout << "Updates This Frame: " << m_stats.updatesThisFrame << std::endl;
        std::cout << "Fixed Step: " << m_fixedDt << "s (" << 1.f/m_fixedDt << " FPS)" << std::endl;
        std::cout << "Alpha: " << getAlpha() << std::endl;
        std::cout << "Avg Delta: " << m_stats.averageDeltaTime * 1000.f << "ms" << std::endl;
        std::cout << "Max Frame Time: " << m_stats.maxFrameTime * 1000.f << "ms" << std::endl;
        std::cout << "Fixed Update Time: " << m_stats.fixedUpdateTime * 1000.f << "ms" << std::endl;
        std::cout << "Time Scale: " << m_timeScale << std::endl;
        std::cout << "===========================" << std::endl;
    }

private:
    float applyInterpolation(float alpha) const {
        switch (m_interpolationMode) {
            case InterpolationMode::Linear:
                return alpha;

            case InterpolationMode::SmoothStep:
                return alpha * alpha * (3 - 2 * alpha);

            case InterpolationMode::SmootherStep:
                return alpha * alpha * alpha * (alpha * (alpha * 6 - 15) + 10);

            case InterpolationMode::Cubic:
                return alpha * alpha * (3 - 2 * alpha);

            case InterpolationMode::Cosine:
                return (1 - std::cos(alpha * 3.14159f)) / 2;

            default:
                return alpha;
        }
    }

    void adaptFixedStep(float realDt) {
        // Ajuster le pas fixe pour maintenir les performances
        if (realDt > m_targetFrameTime * 1.2f) {
            // Trop lent, réduire le pas fixe
            float newDt = m_fixedDt * (1.f - m_adaptSmoothing);
            if (newDt >= 1.f / 120.f) { // Ne pas descendre en dessous de 120 FPS
                m_fixedDt = newDt;
            }
        } else if (m_stats.fixedUpdateTime < m_fixedDt * 0.5f) {
            // Assez rapide, augmenter le pas fixe
            float newDt = m_fixedDt * (1.f + m_adaptSmoothing);
            if (newDt <= 1.f / 30.f) { // Ne pas dépasser 30 FPS
                m_fixedDt = newDt;
            }
        }
    }

    void updateStats(float dt) {
        // Moyenne exponentielle
        m_stats.averageDeltaTime = m_stats.averageDeltaTime * 0.95f + dt * 0.05f;

        // Min/Max
        if (dt < m_stats.minDeltaTime || m_stats.minDeltaTime == 0.f) {
            m_stats.minDeltaTime = dt;
        }
        if (dt > m_stats.maxDeltaTime) {
            m_stats.maxDeltaTime = dt;
        }

        m_stats.totalTime += dt;
    }
};

// =========================================================
// CLASSE HELPER POUR LE GAMEPLAY LOOP
// =========================================================
class GameLoop {
private:
    FixedTimestep m_timestep;
    std::chrono::steady_clock::time_point m_lastTime;
    bool m_running = true;

    // Callbacks
    std::function<void()> m_onInit;
    std::function<void(float)> m_onInput;
    std::function<void(float)> m_onUpdate;
    std::function<void(float)> m_onRender;
    std::function<void()> m_onShutdown;

public:
    GameLoop(float fixedDt = 1.f / 60.f) : m_timestep(fixedDt) {
        m_lastTime = std::chrono::steady_clock::now();
    }

    void run() {
        if (m_onInit) m_onInit();

        while (m_running) {
            auto now = std::chrono::steady_clock::now();
            float dt = std::chrono::duration<float>(now - m_lastTime).count();
            m_lastTime = now;

            // Limiter dt pour éviter les spikes
            if (dt > 0.1f) dt = 0.1f;

            // Input (frame rate indépendant)
            if (m_onInput) m_onInput(dt);

            // Update (pas fixe)
            m_timestep.update(dt,
                [this](float fixedDt) {
                    if (m_onUpdate) m_onUpdate(fixedDt);
                },
                [this](float alpha) {
                    if (m_onRender) m_onRender(alpha);
                }
            );
        }

        if (m_onShutdown) m_onShutdown();
    }

    void stop() { m_running = false; }

    void onInit(std::function<void()> cb) { m_onInit = cb; }
    void onInput(std::function<void(float)> cb) { m_onInput = cb; }
    void onUpdate(std::function<void(float)> cb) { m_onUpdate = cb; }
    void onRender(std::function<void(float)> cb) { m_onRender = cb; }
    void onShutdown(std::function<void()> cb) { m_onShutdown = cb; }

    FixedTimestep& getTimestep() { return m_timestep; }
};

} // namespace win