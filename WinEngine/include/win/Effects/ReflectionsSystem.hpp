// win/Effects/ReflectionsSystem.hpp
#pragma once
#include <SFML/Graphics.hpp>
#include <vector>
#include <string>
#include <unordered_map>
#include <functional>
#include <memory>
#include <cstdint>

namespace win {
namespace Effects {

// =========================================================
// TYPES DE RÉFLEXIONS
// =========================================================
enum class ReflectionType {
    None,
    Ground,         // Ombre/réflexion au sol
    Water,          // Réflexion type eau (flou, ondulations, fondu)
    Mirror,         // Réflexion miroir
    Glow,           // Lueur au sol
    Custom
};

// =========================================================
// TYPES D'OMBRES
// =========================================================
enum class ShadowType {
    None,
    Ellipse,        // Ombre elliptique (personnage)
    Circle,         // Ombre circulaire (projectile)
    Custom
};

// =========================================================
// CONFIGURATION D'UNE RÉFLEXION
// =========================================================
struct ReflectionConfig {
    ReflectionType type = ReflectionType::Mirror;
    float opacity = 0.5f;          // Opacité globale de la réflexion
    float blur = 0.f;              // Flou (0 = net, 1 = très flou)
    float yOffset = 0.f;           // Décalage vertical par rapport au bord inférieur
    float scale = 1.f;             // Échelle uniforme
    float scaleY = 1.f;            // Multiplicateur d'échelle verticale (ex: 0.75 pour perspective)
    float skewX = 0.f;             // Inclinaison horizontale (ex: reflet/ombre directionnelle)
    bool flipY = true;             // Inverser verticalement
    bool dynamic = true;           // Mise à jour dynamique
    bool clipBelowGround = true;   // Ne pas dépasser au-dessus du plan du sol
    sf::Color tint = sf::Color::White; // Teinte de la réflexion

    // Fondu vertical progressif (0 = uniforme, 1 = disparaît complètement vers le bas)
    float fadeStrength = 0.75f;
    float fadePower = 1.35f;

    // Effets spéciaux
    float waveAmplitude = 0.f;     // Amplitude des ondulations
    float waveSpeed = 2.f;         // Vitesse des ondulations
    float glowIntensity = 0.f;     // Intensité de la lueur
    float rotation = 0.f;          // Rotation de la réflexion (degrés)
    sf::Vector2f offset = {0.f, 0.f}; // Décalage personnalisé
};

// =========================================================
// CONFIGURATION D'OMBRE PORTÉE
// =========================================================
struct ShadowConfig {
    ShadowType type = ShadowType::Ellipse;
    float radius = 50.f;           // Rayon de l'ombre
    float opacity = 0.6f;          // Opacité maximale au centre
    float softness = 0.65f;        // Douceur du bord (0 = net, 1 = très dégradé)
    sf::Vector2f offset = {0.f, 6.f}; // Décalage par rapport à l'objet
    sf::Color color = sf::Color::Black;
    bool dynamic = true;           // Suivre l'objet
    float scaleX = 1.f;            // Échelle horizontale
    float scaleY = 0.3f;           // Échelle verticale
    float skewX = 0.f;             // Inclinaison directionnelle (lumière latérale)
};

// =========================================================
// OMBRE PORTÉE (maillage radial doux natif SFML)
// =========================================================
struct GroundShadow : public sf::Drawable, public sf::Transformable {
private:
    sf::VertexArray m_mesh{sf::PrimitiveType::TriangleFan};
    ShadowConfig m_config;

    void rebuildMesh();

public:
    GroundShadow();

    void setConfig(const ShadowConfig& config);
    const ShadowConfig& getConfig() const { return m_config; }

    void setRadius(float radius);
    void setOpacity(float opacity);
    void setColor(const sf::Color& color);
    void setShadowScale(float x, float y);
    void setOffset(const sf::Vector2f& offset);
    void setSoftness(float softness);
    void setSkew(float skewX);

    void draw(sf::RenderTarget& target, sf::RenderStates states) const override;
};

// =========================================================
// DONNÉES D'UNE RÉFLEXION
// =========================================================
struct ReflectionData {
    std::string name;
    sf::Sprite* targetSprite = nullptr;
    const sf::Drawable* targetDrawable = nullptr;
    std::function<sf::FloatRect()> boundsGetter;
    ReflectionConfig config;
    std::unique_ptr<sf::RenderTexture> reflectionTexture;
    std::unique_ptr<sf::Sprite> reflectionSprite;
    bool active = true;
    bool isGroundShadow = false;
    float time = 0.f;

    // Ombre portée
    GroundShadow shadow;
    ShadowConfig shadowConfig;

    // Callbacks personnalisés
    std::function<void(ReflectionData&, float)> onUpdate;
    std::function<void(ReflectionData&, sf::RenderWindow&)> onRender;

    ReflectionData() = default;
    ~ReflectionData() = default;

    ReflectionData(const ReflectionData&) = delete;
    ReflectionData& operator=(const ReflectionData&) = delete;
    ReflectionData(ReflectionData&&) = default;
    ReflectionData& operator=(ReflectionData&&) = default;
};

// =========================================================
// SYSTÈME DE RÉFLEXIONS COMPLET
// =========================================================
class ReflectionsSystem {
private:
    std::unordered_map<std::string, ReflectionData> m_reflections;
    std::unique_ptr<sf::RenderTexture> m_globalReflectionTexture;
    std::unique_ptr<sf::RenderTexture> m_scratchTexture;

    // Shaders
    sf::Shader m_blurShader;
    sf::Shader m_waveShader;
    sf::Shader m_glowShader;
    sf::Shader m_shadowShader;
    sf::Shader m_fadeShader;
    bool m_shadersReady = false;
    bool m_fadeShaderReady = false;

    // Paramètres globaux & caméra
    sf::Vector2u m_screenSize;
    sf::Vector2u m_logicalSize{1920, 1080};
    float m_resolutionScale = 1.0f;
    sf::View m_view;
    bool m_hasCustomView = false;
    bool m_enabled = true;
    float m_globalTime = 0.f;
    float m_timeScale = 1.f;
    float m_globalOpacity = 1.f;

    // Callbacks globaux
    std::function<void(const std::string&, sf::Sprite&)> m_onReflectionUpdated;
    std::function<void(const std::string&, const GroundShadow&)> m_onShadowUpdated;

    // Méthodes privées
    void initShaders();
    void updateReflectionTexture(ReflectionData& data);
    void updateShadow(ReflectionData& data);
    void applyBlur(const sf::Texture& source, sf::RenderTexture& target, float amount);
    void applyWave(const sf::Texture& source, sf::RenderTexture& target, float amplitude, float speed, float time);
    void applyGlow(const sf::Texture& source, sf::RenderTexture& target, float intensity);
    void applyFade(const sf::Texture& source, sf::RenderTexture& target, float groundY, float reflectionHeight,
                   float fadeStrength, float fadePower, bool clipAbove);

public:
    ReflectionsSystem();
    ~ReflectionsSystem();

    // =========================================================
    // INITIALISATION & CAMÉRA
    // =========================================================
    bool init(unsigned int screenWidth, unsigned int screenHeight);
    void setScreenSize(unsigned int width, unsigned int height);
    void setResolutionScale(float scale);
    float getResolutionScale() const { return m_resolutionScale; }
    void setView(const sf::View& view);
    void resetView();
    void setEnabled(bool enabled) { m_enabled = enabled; }
    bool isEnabled() const { return m_enabled; }
    void setGlobalOpacity(float opacity) { m_globalOpacity = opacity; }
    float getGlobalOpacity() const { return m_globalOpacity; }
    void setTimeScale(float scale) { m_timeScale = scale; }
    float getTimeScale() const { return m_timeScale; }

    // =========================================================
    // GESTION DES RÉFLEXIONS
    // =========================================================
    bool addReflection(const std::string& name, sf::Sprite& sprite, const ReflectionConfig& config = {});
    bool addReflection(const std::string& name, sf::Shape& shape, const ReflectionConfig& config = {});
    bool addReflection(const std::string& name, sf::Text& text, const ReflectionConfig& config = {});
    bool addReflection(const std::string& name, const sf::Drawable& drawable,
                       std::function<sf::FloatRect()> boundsGetter, const ReflectionConfig& config = {});
    bool addReflection(const std::string& name, const sf::Drawable& drawable,
                       const sf::FloatRect& bounds, const ReflectionConfig& config = {});
    void removeReflection(const std::string& name);
    void updateReflection(const std::string& name, const ReflectionConfig& config);
    bool hasReflection(const std::string& name) const;
    ReflectionData* getReflection(const std::string& name);
    void clear();
    void setActive(const std::string& name, bool active);

    // =========================================================
    // OMBRES PORTÉES (GROUND SHADOWS)
    // =========================================================
    bool addGroundShadow(const std::string& name, sf::Sprite& sprite, const ShadowConfig& config = {});
    bool addGroundShadow(const std::string& name, sf::Shape& shape, const ShadowConfig& config = {});
    bool addGroundShadow(const std::string& name, std::function<sf::FloatRect()> boundsGetter, const ShadowConfig& config = {});
    void addGroundShadow(const std::string& name, sf::Sprite& sprite, float radius = 50.f, float opacity = 0.6f);
    void updateGroundShadow(const std::string& name, const ShadowConfig& config);
    void removeGroundShadow(const std::string& name);
    void setShadowRadius(const std::string& name, float radius);
    void setShadowOpacity(const std::string& name, float opacity);
    void setShadowColor(const std::string& name, const sf::Color& color);
    void setShadowOffset(const std::string& name, const sf::Vector2f& offset);
    void setShadowScale(const std::string& name, float x, float y);
    void setShadowSoftness(const std::string& name, float softness);
    void setShadowSkew(const std::string& name, float skewX);

    // =========================================================
    // CONFIGURATION RAPIDE
    // =========================================================
    void setGroundShadow(const std::string& name);
    void setWaterReflection(const std::string& name);
    void setMirrorReflection(const std::string& name);
    void setGlowReflection(const std::string& name);

    // =========================================================
    // CONFIGURATION AVANCÉE
    // =========================================================
    void setBlur(const std::string& name, float amount);
    void setOpacity(const std::string& name, float opacity);
    void setWaveAmplitude(const std::string& name, float amplitude);
    void setGlowIntensity(const std::string& name, float intensity);
    void setTint(const std::string& name, const sf::Color& tint);
    void setOffset(const std::string& name, const sf::Vector2f& offset);
    void setRotation(const std::string& name, float rotation);
    void setFade(const std::string& name, float strength, float power = 1.35f);
    void setSkew(const std::string& name, float skewX);
    void setScale(const std::string& name, float scaleX, float scaleY);

    // =========================================================
    // CALLBACKS PERSONNALISÉS
    // =========================================================
    void setCustomUpdate(const std::string& name, std::function<void(ReflectionData&, float)> callback);
    void setCustomRender(const std::string& name, std::function<void(ReflectionData&, sf::RenderWindow&)> callback);

    // =========================================================
    // UPDATE & RENDER
    // =========================================================
    void update(float dt);
    void render(sf::RenderWindow& window);
    void renderShadows(sf::RenderWindow& window);
    void renderReflections(sf::RenderWindow& window);

    // =========================================================
    // CALLBACKS GLOBAUX
    // =========================================================
    void setOnReflectionUpdated(std::function<void(const std::string&, sf::Sprite&)> callback) {
        m_onReflectionUpdated = callback;
    }
    void setOnShadowUpdated(std::function<void(const std::string&, const GroundShadow&)> callback) {
        m_onShadowUpdated = callback;
    }

    // =========================================================
    // STATISTIQUES
    // =========================================================
    size_t getReflectionCount() const { return m_reflections.size(); }
    size_t getShadowCount() const;
    void printStats() const;
};

} // namespace Effects
} // namespace win