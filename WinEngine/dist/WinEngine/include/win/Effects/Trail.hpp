// win/Effects/Trail.hpp
#pragma once

#include <SFML/Graphics.hpp>
#include <vector>
#include <string>
#include <functional>
#include <unordered_map>
#include <cstdint>

namespace win {
namespace Effects {

enum class TrailRenderType {
    Line,
    Circles,
    Ribbon,
    Ghost,
    Flame,
    Lightning,
    Sparkles,
    Laser,
    Dotted,
    Rainbow,
    Ice,
    Smoke,
    Pixel,
    Ribbon3D,
    Mesh3D,
    Energy3D,
    Custom
};

struct TrailPoint {
    sf::Vector2f position;
    float        age      = 0.f;
    float        lifetime = 0.5f;
    float        size     = 8.f;
    sf::Color    color;
};

struct TrailPoint3D {
    sf::Vector3f position;
    sf::Vector3f normal    = {0.f, 1.f, 0.f};
    sf::Vector3f tangent   = {1.f, 0.f, 0.f};
    float        age       = 0.f;
    float        lifetime  = 0.5f;
    float        size      = 8.f;
    sf::Color    color;
    float        texCoordU = 0.f;
};

struct TrailEmitter {
    std::string               name;
    TrailRenderType           renderType  = TrailRenderType::Ribbon;
    bool                      active      = true;
    float                     lifetime    = 0.5f;
    float                     size        = 8.f;
    float                     endSize     = 0.f;
    sf::Color                 startColor  = sf::Color::White;
    sf::Color                 endColor    = sf::Color::Transparent;
    int                       maxPoints   = 50;
    float                     minDistance = 4.f;
    sf::Texture*              texture     = nullptr;
    bool                      use3D       = false;

    std::vector<TrailPoint>   points;
    std::vector<TrailPoint3D> points3D;

    std::function<void(sf::RenderWindow&, const std::vector<TrailPoint>&)> customRender;
    std::function<void(sf::RenderWindow&, const std::vector<TrailPoint3D>&, const sf::Vector3f&)> customRender3D;
};

class Trail {
private:
    std::unordered_map<std::string, TrailEmitter> m_emitters;
    float m_time = 0.f;

    // Soft procedural glow textures
    sf::Texture m_softOrbTex;
    sf::Texture m_softBeamTex;
    bool m_softTexturesReady = false;

    // Shaders OpenGL 3.3
    sf::Shader m_ribbon3DShader;
    sf::Shader m_mesh3DShader;
    sf::Shader m_glowShader;
    bool m_shadersReady = false;

    // Matrices pour la 3D
    sf::Vector3f m_cameraPosition = {0.f, 0.f, -500.f};
    sf::Vector3f m_cameraTarget   = {0.f, 0.f, 0.f};
    sf::Vector3f m_cameraUp       = {0.f, 1.f, 0.f};
    float m_fov       = 60.f;
    float m_nearPlane = 1.f;
    float m_farPlane  = 1000.f;

    // Paramètres globaux
    bool  m_enableGlow    = true;
    float m_glowIntensity = 0.7f;

    void ensureSoftTextures();
    sf::Color lerpColor(const sf::Color& a, const sf::Color& b, float t) const;
    sf::Vector3f lerpVector3(const sf::Vector3f& a, const sf::Vector3f& b, float t) const;
    bool project3D(const sf::Vector3f& worldPos, const sf::View& view,
                   sf::Vector2f& outScreen, float& outScale) const;

    void drawTexturedRibbonPass(sf::RenderWindow& window,
                                const std::vector<sf::Vector2f>& positions,
                                const std::vector<float>& widths,
                                const std::vector<sf::Color>& colors,
                                sf::BlendMode blend,
                                const sf::Texture* tex) const;

    // Rendu 2D
    void renderLine     (sf::RenderWindow& window, const TrailEmitter& emitter);
    void renderCircles  (sf::RenderWindow& window, const TrailEmitter& emitter);
    void renderRibbon   (sf::RenderWindow& window, const TrailEmitter& emitter);
    void renderGhost    (sf::RenderWindow& window, const TrailEmitter& emitter);
    void renderFlame    (sf::RenderWindow& window, const TrailEmitter& emitter);
    void renderLightning(sf::RenderWindow& window, const TrailEmitter& emitter);
    void renderSparkles (sf::RenderWindow& window, const TrailEmitter& emitter);
    void renderLaser    (sf::RenderWindow& window, const TrailEmitter& emitter);
    void renderDotted   (sf::RenderWindow& window, const TrailEmitter& emitter);
    void renderRainbow  (sf::RenderWindow& window, const TrailEmitter& emitter);
    void renderIce      (sf::RenderWindow& window, const TrailEmitter& emitter);
    void renderSmoke    (sf::RenderWindow& window, const TrailEmitter& emitter);
    void renderPixel    (sf::RenderWindow& window, const TrailEmitter& emitter);

    // Rendus 3D avec projection perspective
    void renderRibbon3D (sf::RenderWindow& window, const TrailEmitter& emitter);
    void renderMesh3D   (sf::RenderWindow& window, const TrailEmitter& emitter);
    void renderEnergy3D (sf::RenderWindow& window, const TrailEmitter& emitter);

    sf::Vector3f getCameraDirection() const;
    sf::Vector3f getCameraRight() const;
    sf::Vector3f getCameraUp() const;
    void initShaders();

public:
    Trail();
    ~Trail();

    bool initShadersGL();
    void setCameraPosition(const sf::Vector3f& pos);
    void setCameraTarget(const sf::Vector3f& target);
    void setCameraUp(const sf::Vector3f& up);
    void setFOV(float fov);

    void enableGlow(bool enable, float intensity = 0.7f);

    void addTrail(const std::string& name,
                  TrailRenderType type,
                  const sf::Color& startColor = sf::Color::White,
                  const sf::Color& endColor   = sf::Color::Transparent,
                  float lifetime  = 0.5f,
                  float size      = 8.f,
                  int   maxPoints = 50);

    void addTrail3D(const std::string& name,
                    TrailRenderType type,
                    const sf::Color& startColor = sf::Color::White,
                    const sf::Color& endColor   = sf::Color::Transparent,
                    float lifetime  = 0.5f,
                    float size      = 8.f,
                    int   maxPoints = 50);

    void removeTrail(const std::string& name);
    TrailEmitter& getTrail(const std::string& name);
    void clear();

    void setPosition(const std::string& name, float x, float y);
    void setPosition(const std::string& name, const sf::Vector2f& pos);
    void setPosition3D(const std::string& name, float x, float y, float z);
    void setPosition3D(const std::string& name, const sf::Vector3f& pos);

    void setActive(const std::string& name, bool active);
    void setColors(const std::string& name, const sf::Color& start, const sf::Color& end);
    void setLifetime(const std::string& name, float lifetime);
    void setSize(const std::string& name, float size, float endSize = 0.f);
    void setMaxPoints(const std::string& name, int max);
    void setMinDistance(const std::string& name, float distance);
    void setTexture(const std::string& name, sf::Texture& texture);
    void setRenderType(const std::string& name, TrailRenderType type);
    void setUse3D(const std::string& name, bool use3D);

    void setCustomRender(const std::string& name,
                         std::function<void(sf::RenderWindow&, const std::vector<TrailPoint>&)> renderFunc);
    void setCustomRender3D(const std::string& name,
                           std::function<void(sf::RenderWindow&, const std::vector<TrailPoint3D>&, const sf::Vector3f&)> renderFunc);

    void clearPoints(const std::string& name);

    void update(float dt);
    void render(sf::RenderWindow& window);

    size_t getCount() const;
    size_t getPointCount(const std::string& name) const;
};

} // namespace Effects
} // namespace win