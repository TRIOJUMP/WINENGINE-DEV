#pragma once
#include <SFML/Graphics.hpp>
#include <algorithm>
#include <functional>
#include <unordered_map>
#include <string>
#include <vector>

namespace win {
namespace Effects {

enum class EffectTarget {
    Screen,   // post-process sur toute la frame rendue
    Object    // applique directement sur un seul sprite au moment de son draw()
};

enum class DissolveStyle {
    RunicFlux = 0,   // Grille hexagonale cyan & particules montantes
    PrismShatter,    // Eclats polygonaux bleus/blancs & poussiere digitale
    BlightVapor,     // Evaporation sombre violet/magenta + braises (mort d'ennemi)
    EmberAsh,        // Braise & cendre avec liseré incandescent fin
    VoidRift,        // Faille du neant violette/magenta avec distorsion
    FrostCrystal,    // Cristallisation de glace Voronoi
    CyberSweep,      // Balayage laser holographique + blocs digitaux
    GoldenDust,      // Poussiere doree stellaire
    AcidMelt         // Fusion liquide emeraude/cyan
};

struct EffectParams {
    std::string shaderName;
    EffectTarget target = EffectTarget::Screen;

    sf::Texture* texture = nullptr;
    float duration = 1.f;
    float intensity = 1.f;
    sf::Color color = sf::Color::White;
    sf::Vector2f origin = {0.5f, 0.5f};
    DissolveStyle dissolveStyle = DissolveStyle::RunicFlux;
    std::unordered_map<std::string, float> floatParams;
    std::function<void()> onComplete = nullptr;
    bool loop = false;
    std::string objectId;
};

class Effect {
private:
    EffectParams m_params;
    float m_elapsed = 0.f;
    bool m_finished = false;

public:
    explicit Effect(EffectParams params) : m_params(std::move(params)) {}

    void update(float dt) {
        std::vector<std::function<void()>> callbacks;
        update(dt, callbacks);
        for (auto& callback : callbacks) callback();
    }

    void update(float dt, std::vector<std::function<void()>>& callbacks) {
        if (m_finished) return;
        if (m_params.duration < 0.f) {
            m_elapsed += dt;
            return;
        }
        m_elapsed += dt;
        if (m_elapsed >= m_params.duration) {
            if (m_params.loop) {
                m_elapsed = 0.f;
            } else {
                m_finished = true;
                if (m_params.onComplete) callbacks.push_back(m_params.onComplete);
            }
        }
    }

    float progress() const {
        if (m_params.duration < 0.f) return 0.f;
        return m_params.duration > 0.f ? std::min(m_elapsed / m_params.duration, 1.f) : 1.f;
    }

    float elapsed() const { return m_elapsed; }
    bool isFinished() const { return m_finished; }
    void restart() { m_elapsed = 0.f; m_finished = false; }

    const EffectParams& getParams() const { return m_params; }
    EffectTarget getTarget() const { return m_params.target; }
    const std::string& getShaderName() const { return m_params.shaderName; }
    const std::string& getObjectId() const { return m_params.objectId; }
    sf::Texture* getTexture() const { return m_params.texture; }
    float getIntensity() const { return m_params.intensity; }
    const sf::Color& getColor() const { return m_params.color; }
    const sf::Vector2f& getOrigin() const { return m_params.origin; }
    DissolveStyle getDissolveStyle() const { return m_params.dissolveStyle; }

    float getFloatParam(const std::string& key, float def = 0.f) const {
        auto it = m_params.floatParams.find(key);
        return it != m_params.floatParams.end() ? it->second : def;
    }
};

} // namespace Effects
} // namespace win