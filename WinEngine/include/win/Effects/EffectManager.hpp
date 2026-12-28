#pragma once
#include "Effect.hpp"
#include <SFML/Graphics.hpp>
#include <unordered_map>
#include <vector>
#include <memory>
#include <functional>

namespace win {
namespace Effects {

class EffectsManager {
private:
    std::unordered_map<std::string, sf::Shader> m_shaders;
    std::vector<std::unique_ptr<Effect>> m_screenEffects;
    std::vector<std::unique_ptr<Effect>> m_objectEffects;

    sf::RenderTexture m_texA, m_texB, m_texBlur;
    sf::Texture m_defaultNoiseTex;
    sf::Vector2u m_size;
    float m_resolutionScale = 1.0f;
    float m_time = 0.f;
    bool m_buffersReady = false;

    void ensureDefaultNoiseTexture();
    void loadAllShaders();
    void applyUniforms(sf::Shader& shader, const Effect& fx, const sf::Texture& sourceTex);

public:
    void init(sf::Vector2u windowSize);
    void onResize(sf::Vector2u newSize);
    void setResolutionScale(float scale);
    float getResolutionScale() const { return m_resolutionScale; }

    // RACCOURCIS ECRAN
    void shake(float duration, float intensity = 1.f);
    void flash(sf::Color color, float duration = 0.25f);
    void chromaticAberration(float amount = 1.f, float duration = 0.6f);
    void vignette(float intensity = 0.7f, float duration = 1.f);
    void pixelate(float pixelSize = 12.f, float duration = 0.8f);
    void gaussianBlur(float amount = 2.5f, float duration = 0.8f);
    void bloom(float intensity = 1.f, float duration = -1.f);
    void dissolve(sf::Texture& mask, float duration = 1.2f, std::function<void()> onComplete = nullptr);
    void dissolve(float duration = 1.2f, DissolveStyle style = DissolveStyle::RunicFlux,
                  sf::Color edgeColor = sf::Color::Transparent, std::function<void()> onComplete = nullptr);
    void screenShatter(sf::Vector2f originNormalized, float duration = 1.2f, float intensity = 1.2f, std::function<void()> onComplete = nullptr);
    void pixelExplosion(sf::Vector2f originNormalized, float duration = 1.1f, float intensity = 1.f, std::function<void()> onComplete = nullptr);
    void ripple(sf::Vector2f originNormalized, float duration = 1.f, float intensity = 1.f);
    void radialBlur(sf::Vector2f originNormalized, float intensity = 1.f, float duration = 0.6f);
    void grayscale(float intensity = 1.f, float duration = 1.f);
    void sepia(float intensity = 1.f, float duration = 1.f);
    void invertColors(float duration = 0.5f);

    // EFFETS ECRAN AVANCES
    void glitch(float intensity = 1.f, float duration = 0.7f);
    void crt(float intensity = 0.75f, float duration = -1.f);
    void shockwave(sf::Vector2f originNormalized, float duration = 0.8f, float intensity = 1.f);
    void heatHaze(float intensity = 1.f, float duration = -1.f);
    void cinemaBars(float ratio = 0.12f, float duration = -1.f);
    void underwater(float intensity = 1.f, float duration = -1.f);
    void speedLines(float intensity = 1.f, float duration = 1.f);

    void stopBloom();
    void stopEffect(const std::string& shaderName);
    void stopObjectEffect(const std::string& objectId);
    void clear();

    size_t getActiveScreenEffectCount() const { return m_screenEffects.size(); }
    size_t getActiveObjectEffectCount() const { return m_objectEffects.size(); }

    // RACCOURCIS OBJET
    void shatterObject(const std::string& objectId, sf::Vector2f originNormalized, float duration = 1.1f, float intensity = 1.f);
    void dissolveObject(const std::string& objectId, sf::Texture& mask, float duration = 1.2f, std::function<void()> onComplete = nullptr);
    void dissolveObject(const std::string& objectId, float duration = 1.2f, DissolveStyle style = DissolveStyle::RunicFlux,
                        sf::Color edgeColor = sf::Color::Transparent, std::function<void()> onComplete = nullptr);
    void flashObject(const std::string& objectId, sf::Color color, float duration = 0.25f);
    void outlineObject(const std::string& objectId, sf::Color color = sf::Color(80, 240, 255), float thickness = 2.5f, float duration = -1.f);
    void hologramObject(const std::string& objectId, sf::Color color = sf::Color(60, 220, 255), float duration = -1.f);
    void ghostObject(const std::string& objectId, sf::Color color = sf::Color(150, 220, 255), float duration = -1.f);
    void iceObject(const std::string& objectId, float duration = -1.f);

    void play(EffectParams params);
    void drawObject(sf::RenderTarget& target, const sf::Sprite& sprite, const std::string& objectId);
    bool hasObjectEffect(const std::string& objectId) const;

    void update(float dt);
    void render(sf::RenderWindow& window, const std::function<void(sf::RenderTarget&)>& drawScene);
};

} // namespace Effects
} // namespace win