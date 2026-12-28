// win/Effects/LightSystem.hpp
#pragma once
#include <SFML/Graphics.hpp>
#include <vector>
#include <string>
#include <memory>
#include <functional>
#include <unordered_map>

namespace win { namespace Effects {

// =========================================================
// STRUCTURES (inchangées)
// =========================================================

struct AnimatedLightData {
    std::function<sf::Color(float)> colorFunc;
    std::function<float(float)> intensityFunc;
    float speed = 1.f;
    float time = 0.f;
    bool active = false;
};

struct SoftShadowConfig {
    bool enabled = false;
    float softness = 0.5f;
    int samples = 4;
};

struct LightEffect {
    bool glow = false;
    float glowIntensity = 0.5f;
    bool lensFlare = false;
    bool volumetric = false;
    float volumetricIntensity = 0.3f;
};

struct PointLight {
    std::string  name;
    sf::Vector2f position         = {0.f,0.f};
    sf::Color    color            = sf::Color::White;
    float        radius           = 300.f;
    float        intensity        = 1.f;
    float        beamAngle        = 360.f;
    float        rotation         = 0.f;
    bool         active           = true;

    bool         flicker          = false;
    float        flickerSpeed     = 8.f;
    float        flickerAmount    = 0.1f;
    float        flickerTimer     = 0.f;
    float        flickerIntensity = 1.f;

    bool         animated         = false;
    float        animationTime    = 0.f;
    float        animationSpeed   = 1.f;

    bool         glow             = false;
    float        glowIntensity    = 0.5f;
    bool         pulse            = false;
    float        pulseSpeed       = 2.f;
    float        pulseAmount      = 0.3f;

    bool         isRectLight      = false;
    float        rectWidth        = 100.f;
    float        rectHeight       = 100.f;
};

// =========================================================
// STRUCTURES INTERNES
// =========================================================

struct Edge {
    sf::Vector2f start;
    sf::Vector2f end;
    Edge(const sf::Vector2f& s = {0,0}, const sf::Vector2f& e = {0,0}) : start(s), end(e) {}
};

class RadialLight : public sf::Drawable {
private:
    sf::Vector2f m_position;
    float m_radius;
    sf::Color m_color;
    float m_intensity;
    float m_beamAngle;
    float m_rotation;
    bool m_fade;
    std::vector<Edge> m_edges;
    mutable sf::VertexArray m_lightMesh;
    mutable bool m_meshDirty;

    bool lineIntersection(const sf::Vector2f& p1, const sf::Vector2f& p2,
                          const sf::Vector2f& p3, const sf::Vector2f& p4,
                          sf::Vector2f& out) const;
    void updateMesh() const;

public:
    RadialLight();
    void setPosition(const sf::Vector2f& pos);
    void setRange(float r);
    void setColor(const sf::Color& c);
    void setIntensity(float i);
    void setBeamAngle(float deg);
    void setRotation(sf::Angle angle);
    void setFade(bool f);
    void castLight(const std::vector<Edge>& edges);
    void draw(sf::RenderTarget& target, sf::RenderStates states) const override;
};

// =========================================================
// CLASSE LIGHT SYSTEM
// =========================================================

class LightSystem {
private:
    struct Entry {
        PointLight                           data;
        std::unique_ptr<RadialLight>         candle;
    };

    std::vector<Entry>                    m_lights;
    std::vector<Edge>                     m_edges;
    std::vector<Edge>                     m_dynamicEdges;

    sf::RenderTexture   m_rawTexture;
    sf::RenderTexture   m_blurTexA;
    sf::RenderTexture   m_blurTexB;
    sf::RenderTexture   m_glowTex;
    sf::Shader          m_blurShaderH;
    sf::Shader          m_blurShaderV;
    sf::Shader          m_compositeShader;
    sf::Shader          m_glowShader;
    bool                m_shadersReady = false;

    sf::Color    m_ambient     = sf::Color(20,20,40,220);
    sf::Vector2u m_size;
    sf::Vector2u m_baseSize{1920, 1080};
    float        m_resolutionScale = 1.0f;
    bool         m_ready       = false;

    int           m_blurPasses  = 2;
    float         m_blurSpread  = 1.f;
    SoftShadowConfig m_softShadow;
    LightEffect   m_lightEffect;
    bool          m_dayNightEnabled = false;
    float         m_dayNightTime = 0.f;
    float         m_dayNightSpeed = 0.1f;

    std::unordered_map<std::string, AnimatedLightData> m_animatedLights;

    Entry* find(const std::string& n);
    float  rnd(float mn, float mx);
    void   initShaders();
    bool   resizeBuffers(sf::Vector2u size);
    void   applyBlur(sf::RenderTexture& src, sf::RenderTexture& dst,
                     bool horizontal, float spread);
    void   applyGlow(sf::RenderTexture& src, sf::RenderTexture& dst);
    void   updateDayNight(float dt);

public:
    LightSystem() = default;

    bool      init(unsigned w, unsigned h);
    void      setResolutionScale(float scale);
    float     getResolutionScale() const { return m_resolutionScale; }
    void      setAmbientColor(const sf::Color& c);
    sf::Color getAmbientColor() const;

    void setBlurPasses(int passes);
    void setBlurSpread(float spread);
    int  getBlurPasses() const;
    float getBlurSpread() const;

    void enableSoftShadows(bool enable, float softness = 0.5f, int samples = 4);
    bool isSoftShadowsEnabled() const;
    void setShadowSoftness(float softness);

    void enableGlow(bool enable, float intensity = 0.5f);
    void enableLensFlare(bool enable);
    void enableVolumetricLight(bool enable, float intensity = 0.3f);

    void enableDayNightCycle(bool enable, float speed = 0.1f);
    void setDayNightTime(float time);
    float getDayNightTime() const;
    void setDayNightSpeed(float speed);

    void animateLight(const std::string& name,
                      std::function<sf::Color(float)> colorFunc,
                      std::function<float(float)> intensityFunc,
                      float speed = 1.f);
    void stopLightAnimation(const std::string& name);
    void setLightPulse(const std::string& name, bool enable, float speed = 2.f, float amount = 0.3f);
    void setLightGlow(const std::string& name, bool enable, float intensity = 0.5f);

    void addLight(const std::string& n, float x, float y,
                  const sf::Color& c = sf::Color::White,
                  float r = 300.f, float i = 1.f, float b = 360.f);
    void removeLight(const std::string& n);
    bool hasLight(const std::string& n) const;
    void setLightPosition(const std::string& n, float x, float y);
    void setLightPosition(const std::string& n, const sf::Vector2f& p);
    void setLightColor(const std::string& n, const sf::Color& c);
    void setLightRadius(const std::string& n, float r);
    void setLightIntensity(const std::string& n, float v);
    void setLightRotation(const std::string& n, float deg);
    void setLightBeamAngle(const std::string& n, float deg);
    void setLightActive(const std::string& n, bool a);
    void setLightFlicker(const std::string& n, bool f, float s = 8.f, float a = 0.1f);

    void addRectLight(const std::string& name,
                      float x, float y,
                      float width, float height,
                      const sf::Color& color = sf::Color::White,
                      float intensity = 1.f);
    void removeRectLight(const std::string& name);
    void setRectLightPosition(const std::string& name, float x, float y);
    void setRectLightSize(const std::string& name, float width, float height);
    void setRectLightColor(const std::string& name, const sf::Color& color);
    void setRectLightIntensity(const std::string& name, float intensity);

    void addPointLight(const std::string& n, float x, float y,
                       const sf::Color& c = sf::Color::White,
                       float r = 300.f, float i = 1.f);
    void removePointLight(const std::string& n);
    void setPointLightPosition(const std::string& n, float x, float y);
    void setPointLightFlicker(const std::string& n, bool f, float s = 8.f, float a = 0.1f);
    void setPointLightActive(const std::string& n, bool a);
    void setPointLightColor(const std::string& n, const sf::Color& c);
    void setPointLightRadius(const std::string& n, float r);
    void setPointLightIntensity(const std::string& n, float v);

    void addSpotLight(const std::string& n, float x, float y,
                      float dx, float dy,
                      const sf::Color& c = sf::Color::White,
                      float r = 300.f, float angle = 45.f, float i = 1.f);
    void removeSpotLight(const std::string& n);
    void setSpotLightPosition(const std::string& n, float x, float y);

    void addShadowEdge(float x1, float y1, float x2, float y2);
    void addShadowRect(const sf::FloatRect& r);
    void addShadowRect(float x, float y, float w, float h);
    void clearShadowEdges();
    void clearShadowSegments() { clearShadowEdges(); }
    void addShadowSegment(float x1, float y1, float x2, float y2) { addShadowEdge(x1, y1, x2, y2); }

    void addDynamicShadowRect(const sf::FloatRect& r);
    void addDynamicShadowRect(float x, float y, float w, float h);
    void addDynamicShadowEdge(float x1, float y1, float x2, float y2);
    void clearDynamicShadows();

    void update(float dt);
    void render(sf::RenderWindow& window);
    void renderDebug(sf::RenderWindow& window);

    size_t getLightCount()      const { return m_lights.size(); }
    size_t getPointLightCount() const { return m_lights.size(); }
    size_t getSpotLightCount()  const {
        size_t count = 0;
        for (const auto& e : m_lights) {
            if (!e.data.isRectLight && e.data.beamAngle < 359.f) ++count;
        }
        return count;
    }
};

}} // namespace win::Effects