// win/Effects/ParallaxSystem.hpp
#pragma once
#include <SFML/Graphics.hpp>
#include <vector>
#include <string>
#include <memory>
#include <unordered_map>
#include <functional>
#include <win/Graphics/Camera2D.hpp>
#include <win/Resources/ResourceManager.hpp>
#include <win/Core/TimerManager.hpp>

namespace win {
namespace Effects {

// =========================================================
// TYPE DE COUCHE PARALLAX
// =========================================================
enum class ParallaxLayerType {
    Static,      // Ancré dans le monde (suit 1:1 le monde)
    Scrolling,   // Défilement automatique + parallaxe
    Fixed,       // Fixé à l'écran (suit la caméra et son zoom)
    Parallax,    // Parallaxe standard (scrollSpeed.x = 0 -> ciel fixe, 1 -> monde)
    Foreground,  // Premier plan (défile plus vite que le monde)
    Background   // Arrière-plan (défile plus lentement que le monde)
};

// =========================================================
// MODE DE BOUCLE
// =========================================================
enum class LoopMode {
    None,        // Pas de boucle
    Horizontal,  // Boucle horizontale
    Vertical,    // Boucle verticale
    Both         // Boucle dans les deux sens
};

namespace detail {
inline sf::Texture& getDummyParallaxTexture() {
    static sf::Texture texture;
    static bool initialized = false;
    if (!initialized) {
        (void)texture.resize({1, 1});
        initialized = true;
    }
    return texture;
}
} // namespace detail

// =========================================================
// COUCHE PARALLAX
// =========================================================
struct ParallaxLayer {
    std::string id;
    std::string textureId;
    sf::Texture* texture = nullptr;
    sf::Sprite sprite;

    // Transformations (basePosition = ancre initiale, position = position finale rendue)
    sf::Vector2f basePosition = {0.f, 0.f};
    sf::Vector2f position = {0.f, 0.f};
    sf::Vector2f autoOffset = {0.f, 0.f};
    sf::Vector2f scale = {1.f, 1.f};
    float rotation = 0.f;
    sf::Color color = sf::Color::White;
    int zOrder = 0;

    // Parallax
    ParallaxLayerType type = ParallaxLayerType::Parallax;
    sf::Vector2f scrollSpeed = {0.5f, 0.5f};
    sf::Vector2f autoScroll = {0.f, 0.f};
    bool followZoom = true;

    // Oscillation / Flottement (nuages, brume, feuillage)
    sf::Vector2f waveAmplitude = {0.f, 0.f};
    sf::Vector2f waveFrequency = {0.f, 0.f};
    float waveTime = 0.f;

    // Boucle
    LoopMode loopMode = LoopMode::None;
    sf::Vector2f loopOffset = {0.f, 0.f};
    bool autoLoopOffset = true;

    // Animation
    bool animated = false;
    float animationSpeed = 1.f;
    float animationTime = 0.f;
    std::vector<sf::IntRect> animationFrames;
    int currentFrame = 0;

    // Opacité
    float opacity = 1.f;
    bool fadeOnEdges = false;
    float fadeDistance = 100.f;

    // Filtres
    sf::Shader* shader = nullptr;
    sf::BlendMode blendMode = sf::BlendAlpha;

    // Callback
    std::function<void(ParallaxLayer&, float)> onUpdate;

    // Taille originale
    sf::Vector2u originalSize = {0u, 0u};

    ParallaxLayer() : sprite(detail::getDummyParallaxTexture()) {}

    explicit ParallaxLayer(sf::Texture& tex) : sprite(tex) {
        texture = &tex;
        originalSize = tex.getSize();
        sprite.setOrigin({static_cast<float>(originalSize.x) * 0.5f,
                          static_cast<float>(originalSize.y) * 0.5f});
    }

    ParallaxLayer(const std::string& n, const std::string& texId)
        : id(n), textureId(texId), sprite(detail::getDummyParallaxTexture()) {}
};

// =========================================================
// SYSTÈME DE PARALLAX
// =========================================================
class ParallaxSystem {
private:
    std::unordered_map<std::string, ParallaxLayer> m_layers;
    std::vector<std::string> m_renderOrder;

    Camera2D* m_camera = nullptr;
    sf::Vector2f m_cameraPosition = {0.f, 0.f};
    float m_cameraZoom = 1.f;

    ResourceManager* m_resourceManager = nullptr;
    TimerManager* m_timerManager = nullptr;

    sf::Vector2f m_worldSize = {0.f, 0.f};
    sf::Color m_clearColor = sf::Color::Transparent;
    bool m_enabled = true;
    bool m_autoSort = true;

    struct Stats {
        int layerCount = 0;
        int visibleLayers = 0;
        float updateTime = 0.f;
        float renderTime = 0.f;
    } m_stats;

    void updateLayerPosition(ParallaxLayer& layer, float dt);
    void updateLayerAnimation(ParallaxLayer& layer, float dt);
    void sortLayers();
    sf::Vector2f computeLayerWorldPosition(const ParallaxLayer& layer) const;
    bool isLayerVisible(const ParallaxLayer& layer, const sf::View& view) const;
    void updateLayerOpacity(ParallaxLayer& layer, const sf::View& view);

public:
    ParallaxSystem();
    ~ParallaxSystem();

    void setCamera(Camera2D& camera);
    void setCameraPosition(const sf::Vector2f& pos, float zoom = 1.f);
    void setResourceManager(ResourceManager& manager);
    void setTimerManager(TimerManager& manager);
    void setWorldSize(const sf::Vector2f& size);
    void setClearColor(const sf::Color& color);
    void setEnabled(bool enabled);
    bool isEnabled() const;

    bool addLayer(const std::string& id, const std::string& textureId,
                  ParallaxLayerType type = ParallaxLayerType::Parallax,
                  int zOrder = 0);

    bool addLayerFromFile(const std::string& id, const std::string& filePath,
                          ParallaxLayerType type = ParallaxLayerType::Parallax,
                          int zOrder = 0);

    void removeLayer(const std::string& id);
    void clearLayers();
    bool hasLayer(const std::string& id) const;
    ParallaxLayer& getLayer(const std::string& id);
    const ParallaxLayer& getLayerConst(const std::string& id) const;

    void setLayerPosition(const std::string& id, const sf::Vector2f& position);
    void setLayerScale(const std::string& id, const sf::Vector2f& scale);
    void setLayerRotation(const std::string& id, float rotation);
    void setLayerColor(const std::string& id, const sf::Color& color);
    void setLayerOpacity(const std::string& id, float opacity);
    void setLayerZOrder(const std::string& id, int zOrder);
    void setLayerType(const std::string& id, ParallaxLayerType type);
    void setLayerScrollSpeed(const std::string& id, const sf::Vector2f& speed);
    void setLayerAutoScroll(const std::string& id, const sf::Vector2f& speed);
    void setLayerFollowZoom(const std::string& id, bool follow);
    void setLayerWave(const std::string& id, const sf::Vector2f& amplitude, const sf::Vector2f& frequency);
    void setLayerLoopMode(const std::string& id, LoopMode mode);
    void setLayerShader(const std::string& id, sf::Shader& shader);
    void setLayerBlendMode(const std::string& id, const sf::BlendMode& mode);
    void setLayerFadeOnEdges(const std::string& id, bool enable, float distance = 100.f);

    void setLayerAnimationFrames(const std::string& id,
                                  const std::vector<sf::IntRect>& frames,
                                  float speed = 1.f);
    void setLayerAnimationEnabled(const std::string& id, bool enabled);
    void setLayerAnimationSpeed(const std::string& id, float speed);

    void setLayerUpdateCallback(const std::string& id,
                                 std::function<void(ParallaxLayer&, float)> callback);

    void update(float dt);
    void render(sf::RenderWindow& window);
    void renderLayer(sf::RenderWindow& window, const std::string& id);

    void reset();
    void setRenderOrder(const std::vector<std::string>& order);
    std::vector<std::string> getRenderOrder() const;

    nlohmann::json toJson() const;
    bool fromJson(const nlohmann::json& j);
    bool saveToFile(const std::string& filePath) const;
    bool loadFromFile(const std::string& filePath);

    const Stats& getStats() const { return m_stats; }
    void printStats() const;

    void addBackground(const std::string& id, const std::string& textureId,
                       const sf::Vector2f& scrollSpeed = {0.3f, 0.3f});
    void addForeground(const std::string& id, const std::string& textureId,
                       const sf::Vector2f& scrollSpeed = {1.35f, 1.0f});
    void addScrollingBackground(const std::string& id, const std::string& textureId,
                                 const sf::Vector2f& autoScroll = {100.f, 0.f});
};

} // namespace Effects
} // namespace win