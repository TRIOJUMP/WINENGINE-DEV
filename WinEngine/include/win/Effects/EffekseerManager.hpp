// win/Effects/EffekseerManager.hpp
#pragma once

#include <Effekseer.h>
#include <EffekseerRendererGL.h>
#include <SFML/Graphics.hpp>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <vector>
#include <functional>
#include <mutex>
#include <cmath>

// Pas d'include direct de glad ici - EffekseerRendererGL.h l'inclut déjà

namespace win {
namespace Effects {

// =========================================================
// DONNÉES BRUTES DE L'EFFET (fichier .efk)
// =========================================================
class EffectData {
private:
    std::string m_name;
    std::string m_filePath;
    ::Effekseer::EffectRef m_effectRef;
    bool m_loaded = false;

public:
    EffectData(const std::string& name, const std::string& filePath);

    bool load(::Effekseer::ManagerRef manager);
    void unload();

    const std::string& getName() const { return m_name; }
    const std::string& getFilePath() const { return m_filePath; }
    const ::Effekseer::EffectRef& getEffectRef() const { return m_effectRef; }
    bool isLoaded() const { return m_loaded; }
};

// =========================================================
// TRANSFORMATIONS POUR UNE INSTANCE
// =========================================================
struct EffectTransform {
    ::Effekseer::Vector3D position = {0.0f, 0.0f, 0.0f};
    ::Effekseer::Vector3D rotation = {0.0f, 0.0f, 0.0f};
    ::Effekseer::Vector3D scale = {1.0f, 1.0f, 1.0f};
    ::Effekseer::Color color = {255, 255, 255, 255};
    float speed = 1.0f;
    bool loop = false;
    int maxFrame = 0;

    void updateMatrix(::Effekseer::Matrix43& out, float pixelsPerUnit = 1.0f) const;
};

// =========================================================
// INSTANCE D'EFFET EN COURS DE LECTURE
// =========================================================
class EffectInstance {
private:
    std::string m_id;
    std::shared_ptr<EffectData> m_data;
    std::shared_ptr<EffectTransform> m_transform;
    ::Effekseer::Handle m_handle = -1;
    double m_elapsedTime = 0.0;
    bool m_playing = true;

public:
    EffectInstance(const std::string& id, std::shared_ptr<EffectData> data);
    ~EffectInstance();

    void setHandle(::Effekseer::Handle handle) { m_handle = handle; }
    ::Effekseer::Handle getHandle() const { return m_handle; }

    void setTransform(std::shared_ptr<EffectTransform> transform) { m_transform = transform; }
    std::shared_ptr<EffectTransform> getTransform() const { return m_transform; }

    std::shared_ptr<EffectData> getData() const { return m_data; }
    const std::string& getId() const { return m_id; }

    void setPlaying(bool playing) { m_playing = playing; }
    bool isPlaying() const { return m_playing && m_handle >= 0; }

    void update(float dt);
    void stop();

    double getElapsedTime() const { return m_elapsedTime; }
    void setElapsedTime(double time) { m_elapsedTime = time; }
};

// =========================================================
// GESTIONNAIRE PRINCIPAL EFFEKSEER
// =========================================================
class EffekseerManager {
private:
    // Effekseer core
    ::Effekseer::ManagerRef m_manager = nullptr;
    ::EffekseerRenderer::RendererRef m_renderer = nullptr;

    // Stockage des effets
    std::unordered_map<std::string, std::shared_ptr<EffectData>> m_effects;

    // Instances actives
    std::unordered_map<std::string, std::unique_ptr<EffectInstance>> m_instances;
    std::unordered_map<::Effekseer::Handle, std::string> m_handleToId;

    // Projection et vue
    ::Effekseer::Matrix44 m_projectionMatrix;
    ::Effekseer::Matrix44 m_cameraMatrix;

    // SFML & rendu fond (distorsion)
    sf::RenderWindow* m_window = nullptr;
    sf::Vector2u m_viewportSize;
    unsigned int m_bgTexture = 0;
    sf::Vector2u m_bgTexSize{0, 0};
    float m_pixelsPerUnit = 1.0f;

    // Pipeline HDR (RGBA16F) + Bloom
    bool m_hdrEnabled = true;
    bool m_bloomEnabled = true;
    float m_bloomIntensity = 1.15f;
    float m_bloomThreshold = 1.0f;
    float m_exposure = 1.0f;
    bool m_hdrReady = false;
    unsigned int m_hdrFbo = 0;
    unsigned int m_hdrColorTex = 0;
    unsigned int m_hdrDepthRbo = 0;
    unsigned int m_bloomFbo[2] = {0, 0};
    unsigned int m_bloomTex[2] = {0, 0};
    sf::Vector2u m_hdrSize{0, 0};
    float m_resolutionScale = 1.0f;
    unsigned int m_quadVao = 0;
    unsigned int m_quadVbo = 0;
    unsigned int m_progCopy = 0;
    unsigned int m_progBright = 0;
    unsigned int m_progBlur = 0;
    unsigned int m_progComposite = 0;

    // État
    bool m_initialized = false;
    bool m_visible = true;

    // Callbacks
    std::function<void(const std::string&)> m_onEffectFinished;

    // Mutex pour thread-safety
    mutable std::recursive_mutex m_mutex;

    // Méthodes privées
    void updateMatrices();
    void updateCamera();
    void checkFinishedEffects();
    bool initHDRResources();
    bool ensureHDRTargets(const sf::Vector2u& size);
    void destroyHDRResources();
    ::Effekseer::Vector3D sfToEffekseer(const sf::Vector3f& v) const;
    ::Effekseer::Vector3D sfToEffekseer(const sf::Vector2f& v) const;
    sf::Vector3f effekseerToSF(const ::Effekseer::Vector3D& v) const;

public:
    EffekseerManager();
    ~EffekseerManager();

    // =========================================================
    // INITIALISATION
    // =========================================================

    bool init(sf::RenderWindow& window, int maxInstances = 2000);
    void shutdown();
    bool isInitialized() const { return m_initialized; }

    void setViewportSize(const sf::Vector2u& size);
    void setPixelsPerUnit(float ppu);
    float getPixelsPerUnit() const { return m_pixelsPerUnit; }
    void setVisible(bool visible) { m_visible = visible; }
    bool isVisible() const { return m_visible; }

    // =========================================================
    // HDR & BLOOM (style Effekseer Tool)
    // =========================================================

    void setHDREnabled(bool enabled) { m_hdrEnabled = enabled; }
    bool isHDREnabled() const { return m_hdrEnabled; }
    void setBloomEnabled(bool enabled, float intensity = 1.15f, float threshold = 1.0f);
    bool isBloomEnabled() const { return m_bloomEnabled; }
    void setExposure(float exposure) { m_exposure = (exposure > 0.01f) ? exposure : 1.0f; }
    void setResolutionScale(float scale);
    float getResolutionScale() const { return m_resolutionScale; }

    // =========================================================
    // GESTION DES EFFETS
    // =========================================================

    bool loadEffect(const std::string& name, const std::string& filePath);
    bool reloadEffect(const std::string& name);
    void unloadEffect(const std::string& name);
    void unloadAllEffects();
    bool hasEffect(const std::string& name) const;
    std::shared_ptr<EffectData> getEffect(const std::string& name);

    // =========================================================
    // LECTURE D'EFFETS
    // =========================================================

    std::string play(const std::string& effectName,
                     const sf::Vector3f& position = {0,0,0},
                     bool loop = false,
                     float speed = 1.0f);

    std::string playAt(const std::string& effectName,
                       const sf::Vector2f& position,
                       bool loop = false,
                       float speed = 1.0f);

    void stop(const std::string& instanceId);
    void stopAll();
    void stopByEffectName(const std::string& effectName);

    void pause(const std::string& instanceId);
    void resume(const std::string& instanceId);

    // =========================================================
    // TRANSFORMATIONS
    // =========================================================

    void setPosition(const std::string& instanceId, const sf::Vector3f& position);
    void setPosition(const std::string& instanceId, const sf::Vector2f& position);
    void setRotation(const std::string& instanceId, const sf::Vector3f& rotation);
    void setScale(const std::string& instanceId, const sf::Vector3f& scale);
    void setColor(const std::string& instanceId, const sf::Color& color);
    void setSpeed(const std::string& instanceId, float speed);

    // =========================================================
    // CAMÉRA
    // =========================================================

    void setCameraPosition(const sf::Vector3f& position);
    void setCameraLookAt(const sf::Vector3f& target);
    void setCameraView(const sf::Vector3f& position, const sf::Vector3f& target, const sf::Vector3f& up);
    void syncWithView(const sf::View& view, bool perspective3D = true, float fovDeg = 45.0f);

    // =========================================================
    // INFORMATIONS
    // =========================================================

    bool isPlaying(const std::string& instanceId) const;
    bool isPlayingEffect(const std::string& effectName) const;
    std::vector<std::string> getActiveInstances() const;
    int getActiveInstanceCount() const;
    int getLoadedEffectCount() const;

    // =========================================================
    // UPDATE & RENDER
    // =========================================================

    void update(float dt);
    void render();

    // =========================================================
    // CALLBACKS
    // =========================================================

    void setOnEffectFinished(std::function<void(const std::string&)> callback) { m_onEffectFinished = callback; }

    // =========================================================
    // UTILITAIRES
    // =========================================================

    void printStats() const;
};

} // namespace Effects
} // namespace win