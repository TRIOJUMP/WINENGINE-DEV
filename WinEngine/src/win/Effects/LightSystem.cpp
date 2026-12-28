// win/Effects/LightSystem.cpp
#include <win/Effects/LightSystem.hpp>
#include <cmath>
#include <algorithm>
#include <random>
#include <cstdlib>

namespace win { namespace Effects {

// =========================================================
// IMPLÃ‰MENTATION DE RADIALLIGHT
// =========================================================

RadialLight::RadialLight()
    : m_radius(300), m_color(sf::Color::White), m_intensity(1.f),
      m_beamAngle(360.f), m_rotation(0.f), m_fade(true), m_meshDirty(true) {}

void RadialLight::setPosition(const sf::Vector2f& pos) {
    m_position = pos;
    m_meshDirty = true;
}

void RadialLight::setRange(float r) {
    m_radius = r;
    m_meshDirty = true;
}

void RadialLight::setColor(const sf::Color& c) {
    m_color = c;
    m_meshDirty = true;
}

void RadialLight::setIntensity(float i) {
    m_intensity = i;
    m_meshDirty = true;
}

void RadialLight::setBeamAngle(float deg) {
    m_beamAngle = deg;
    m_meshDirty = true;
}

void RadialLight::setRotation(sf::Angle angle) {
    m_rotation = angle.asDegrees();
    m_meshDirty = true;
}

void RadialLight::setFade(bool f) {
    m_fade = f;
    m_meshDirty = true;
}

void RadialLight::castLight(const std::vector<Edge>& edges) {
    m_edges = edges;
    m_meshDirty = true;
}

bool RadialLight::lineIntersection(const sf::Vector2f& p1, const sf::Vector2f& p2,
                                   const sf::Vector2f& p3, const sf::Vector2f& p4,
                                   sf::Vector2f& out) const {
    float denom = (p4.y - p3.y)*(p2.x - p1.x) - (p4.x - p3.x)*(p2.y - p1.y);
    if (std::abs(denom) < 1e-6f) return false;
    float ua = ((p4.x - p3.x)*(p1.y - p3.y) - (p4.y - p3.y)*(p1.x - p3.x)) / denom;
    float ub = ((p2.x - p1.x)*(p1.y - p3.y) - (p2.y - p1.y)*(p1.x - p3.x)) / denom;
    if (ua >= 0 && ua <= 1 && ub >= 0 && ub <= 1) {
        out.x = p1.x + ua * (p2.x - p1.x);
        out.y = p1.y + ua * (p2.y - p1.y);
        return true;
    }
    return false;
}

void RadialLight::updateMesh() const {
    constexpr float kPi = 3.14159265358979323846f;
    constexpr float kDegToRad = kPi / 180.f;

    const int segments = 64;
    float startDeg = m_rotation - m_beamAngle * 0.5f;
    float endDeg   = m_rotation + m_beamAngle * 0.5f;
    float startRad = startDeg * kDegToRad;
    float endRad   = endDeg   * kDegToRad;
    float spanRad  = endRad - startRad;

    std::vector<float> angles;
    angles.reserve(segments + 1 + m_edges.size() * 6);

    for (int i = 0; i <= segments; ++i) {
        angles.push_back(startRad + (spanRad * static_cast<float>(i)) / static_cast<float>(segments));
    }

    // Rayons cibles sur les sommets des obstacles pour des ombres nettes et sans tremblement
    auto addTargetAngle = [&](const sf::Vector2f& pt) {
        float dx = pt.x - m_position.x;
        float dy = pt.y - m_position.y;
        if (dx * dx + dy * dy < 1e-4f) return;
        float a = std::atan2(dy, dx);
        while (a < startRad) a += 2.f * kPi;
        while (a > endRad)   a -= 2.f * kPi;
        if (a >= startRad && a <= endRad) {
            angles.push_back(std::max(startRad, a - 0.0005f));
            angles.push_back(a);
            angles.push_back(std::min(endRad,   a + 0.0005f));
        }
    };

    for (const auto& edge : m_edges) {
        addTargetAngle(edge.start);
        addTargetAngle(edge.end);
    }

    std::sort(angles.begin(), angles.end());
    angles.erase(std::unique(angles.begin(), angles.end(),
        [](float a, float b) { return std::abs(a - b) < 1e-6f; }), angles.end());

    m_lightMesh.clear();
    m_lightMesh.setPrimitiveType(sf::PrimitiveType::TriangleFan);
    sf::Color centerCol = m_color;
    float clampedIntensity = std::max(0.f, std::min(1.f, m_intensity));
    centerCol.a = static_cast<uint8_t>(clampedIntensity * 255.f);
    m_lightMesh.append(sf::Vertex{m_position, centerCol});

    for (float rad : angles) {
        sf::Vector2f dir(std::cos(rad), std::sin(rad));
        float dist = m_radius;

        for (const auto& edge : m_edges) {
            sf::Vector2f intersect;
            if (lineIntersection(m_position, m_position + dir * m_radius,
                                 edge.start, edge.end, intersect)) {
                float d = std::hypot(intersect.x - m_position.x, intersect.y - m_position.y);
                if (d < dist && d > 1e-3f) dist = d;
            }
        }

        sf::Vector2f point = m_position + dir * dist;
        sf::Color col = m_color;
        if (m_fade) {
            float att = std::max(0.f, 1.f - (dist / std::max(1.f, m_radius)));
            col.a = static_cast<uint8_t>(clampedIntensity * 255.f * att);
        } else {
            col.a = static_cast<uint8_t>(clampedIntensity * 255.f);
        }
        m_lightMesh.append(sf::Vertex{point, col});
    }
    m_meshDirty = false;
}

void RadialLight::draw(sf::RenderTarget& target, sf::RenderStates states) const {
    if (m_meshDirty) updateMesh();
    states.blendMode = sf::BlendMode(sf::BlendMode::Factor::SrcAlpha,
                                     sf::BlendMode::Factor::One);
    target.draw(m_lightMesh, states);
}

// =========================================================
// IMPLÃ‰MENTATION DE LIGHTSYSTEM
// =========================================================

float LightSystem::rnd(float mn, float mx) {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    std::uniform_real_distribution<float> dis(mn, mx);
    return dis(gen);
}

LightSystem::Entry* LightSystem::find(const std::string& n) {
    for (auto& e : m_lights) if (e.data.name == n) return &e;
    return nullptr;
}

void LightSystem::initShaders() {
    // Shaders GLSL 120 compatibles avec le vertex shader par defaut de SFML 3 (gl_TexCoord[0])
    const char* s_blurH = R"(#version 120
        uniform sampler2D u_tex;
        uniform vec2 u_res;
        uniform float u_spread;
        void main() {
            vec2 uv = gl_TexCoord[0].xy;
            vec4 c = vec4(0.0);
            float w0 = 0.2270; float w1 = 0.1945; float w2 = 0.1216; float w3 = 0.0540; float w4 = 0.0162;
            c += texture2D(u_tex, uv) * w0;
            float w[4]; w[0] = w1; w[1] = w2; w[2] = w3; w[3] = w4;
            for (int i = 1; i < 5; i++) {
                vec2 off = vec2(float(i) * u_spread / max(u_res.x, 1.0), 0.0);
                c += texture2D(u_tex, uv + off) * w[i - 1];
                c += texture2D(u_tex, uv - off) * w[i - 1];
            }
            gl_FragColor = c;
        })";
    const char* s_blurV = R"(#version 120
        uniform sampler2D u_tex;
        uniform vec2 u_res;
        uniform float u_spread;
        void main() {
            vec2 uv = gl_TexCoord[0].xy;
            vec4 c = vec4(0.0);
            float w0 = 0.2270; float w1 = 0.1945; float w2 = 0.1216; float w3 = 0.0540; float w4 = 0.0162;
            c += texture2D(u_tex, uv) * w0;
            float w[4]; w[0] = w1; w[1] = w2; w[2] = w3; w[3] = w4;
            for (int i = 1; i < 5; i++) {
                vec2 off = vec2(0.0, float(i) * u_spread / max(u_res.y, 1.0));
                c += texture2D(u_tex, uv + off) * w[i - 1];
                c += texture2D(u_tex, uv - off) * w[i - 1];
            }
            gl_FragColor = c;
        })";
    const char* s_composite = R"(#version 120
        uniform sampler2D u_light;
        uniform vec4 u_ambient;
        void main() {
            vec2 uv = gl_TexCoord[0].xy;
            vec4 light = texture2D(u_light, uv);
            float brightness = clamp(max(light.r, max(light.g, light.b)), 0.0, 1.0);
            vec3 ambient3 = u_ambient.rgb * u_ambient.a;
            vec3 result = mix(ambient3, vec3(1.0), brightness);
            vec3 lightTint = mix(vec3(1.0), clamp(light.rgb * 1.5, 0.0, 1.5), brightness * 0.45);
            result *= lightTint;
            gl_FragColor = vec4(clamp(result, 0.0, 1.0), 1.0);
        })";
    const char* s_glow = R"(#version 120
        uniform sampler2D u_texture;
        uniform float u_intensity;
        uniform vec2 u_resolution;
        void main() {
            vec2 uv = gl_TexCoord[0].xy;
            vec4 color = texture2D(u_texture, uv);
            vec2 px = 2.0 / max(u_resolution, vec2(1.0));
            vec4 glow = color * 0.25;
            glow += (texture2D(u_texture, uv + vec2( px.x,  0.0)) +
                     texture2D(u_texture, uv + vec2(-px.x,  0.0)) +
                     texture2D(u_texture, uv + vec2( 0.0,  px.y)) +
                     texture2D(u_texture, uv + vec2( 0.0, -px.y))) * 0.125;
            glow += (texture2D(u_texture, uv + vec2( px.x,  px.y)) +
                     texture2D(u_texture, uv + vec2(-px.x,  px.y)) +
                     texture2D(u_texture, uv + vec2( px.x, -px.y)) +
                     texture2D(u_texture, uv + vec2(-px.x, -px.y))) * 0.0625;
            gl_FragColor = clamp(color + glow * u_intensity, 0.0, 1.0);
        })";

    bool ok = true;
    ok &= m_blurShaderH.loadFromMemory(s_blurH, sf::Shader::Type::Fragment);
    ok &= m_blurShaderV.loadFromMemory(s_blurV, sf::Shader::Type::Fragment);
    ok &= m_compositeShader.loadFromMemory(s_composite, sf::Shader::Type::Fragment);
    ok &= m_glowShader.loadFromMemory(s_glow, sf::Shader::Type::Fragment);
    m_shadersReady = ok;
}

bool LightSystem::init(unsigned w, unsigned h) {
    m_baseSize = {std::max(1u, w), std::max(1u, h)};
    unsigned lw = std::max(1u, static_cast<unsigned>(std::lround(m_baseSize.x * m_resolutionScale)));
    unsigned lh = std::max(1u, static_cast<unsigned>(std::lround(m_baseSize.y * m_resolutionScale)));
    m_size = {lw, lh};
    if (!m_rawTexture.resize({lw, lh})) return false;
    if (!m_blurTexA.resize({lw, lh})) return false;
    if (!m_blurTexB.resize({lw, lh})) return false;
    if (!m_glowTex.resize({lw, lh})) return false;
    m_rawTexture.setSmooth(true);
    m_blurTexA.setSmooth(true);
    m_blurTexB.setSmooth(true);
    m_glowTex.setSmooth(true);
    m_ready = true;
    initShaders();
    return true;
}

void LightSystem::setResolutionScale(float scale) {
    float clamped = std::max(0.25f, std::min(2.0f, scale));
    if (std::abs(clamped - m_resolutionScale) < 0.001f) return;
    m_resolutionScale = clamped;
    if (!m_ready) return;
    unsigned lw = std::max(1u, static_cast<unsigned>(std::lround(m_baseSize.x * m_resolutionScale)));
    unsigned lh = std::max(1u, static_cast<unsigned>(std::lround(m_baseSize.y * m_resolutionScale)));
    m_size = {lw, lh};
    (void)m_rawTexture.resize({lw, lh});
    (void)m_blurTexA.resize({lw, lh});
    (void)m_blurTexB.resize({lw, lh});
    (void)m_glowTex.resize({lw, lh});
}

void LightSystem::setAmbientColor(const sf::Color& c) { m_ambient = c; }
sf::Color LightSystem::getAmbientColor() const { return m_ambient; }
void LightSystem::setBlurPasses(int p) { m_blurPasses = std::max(0, std::min(p, 4)); }
void LightSystem::setBlurSpread(float s) { m_blurSpread = std::max(0.1f, s); }
int LightSystem::getBlurPasses() const { return m_blurPasses; }
float LightSystem::getBlurSpread() const { return m_blurSpread; }

void LightSystem::enableSoftShadows(bool enable, float softness, int samples) {
    m_softShadow.enabled = enable;
    m_softShadow.softness = std::max(0.f, std::min(1.f, softness));
    m_softShadow.samples = std::max(1, std::min(8, samples));
}
bool LightSystem::isSoftShadowsEnabled() const { return m_softShadow.enabled; }
void LightSystem::setShadowSoftness(float softness) {
    m_softShadow.softness = std::max(0.f, std::min(1.f, softness));
}

void LightSystem::enableGlow(bool enable, float intensity) {
    m_lightEffect.glow = enable;
    m_lightEffect.glowIntensity = intensity;
}
void LightSystem::enableLensFlare(bool enable) { m_lightEffect.lensFlare = enable; }
void LightSystem::enableVolumetricLight(bool enable, float intensity) {
    m_lightEffect.volumetric = enable;
    m_lightEffect.volumetricIntensity = intensity;
}

void LightSystem::enableDayNightCycle(bool enable, float speed) {
    m_dayNightEnabled = enable;
    m_dayNightSpeed = speed;
}
void LightSystem::setDayNightTime(float time) {
    m_dayNightTime = std::max(0.f, std::min(1.f, time));
}
float LightSystem::getDayNightTime() const { return m_dayNightTime; }
void LightSystem::setDayNightSpeed(float speed) { m_dayNightSpeed = speed; }

void LightSystem::updateDayNight(float dt) {
    if (!m_dayNightEnabled) return;
    m_dayNightTime += m_dayNightSpeed * dt;
    if (m_dayNightTime >= 1.f) m_dayNightTime -= std::floor(m_dayNightTime);
    if (m_dayNightTime < 0.f)  m_dayNightTime += 1.f;

    // 0.0 = minuit, 0.5 = plein jour, 1.0 = minuit
    float dayFactor = 0.5f - 0.5f * std::cos(m_dayNightTime * 2.f * 3.14159265f);
    uint8_t r = static_cast<uint8_t>(20.f + dayFactor * 215.f);
    uint8_t g = static_cast<uint8_t>(25.f + dayFactor * 210.f);
    uint8_t b = static_cast<uint8_t>(55.f + dayFactor * 190.f);
    setAmbientColor(sf::Color(r, g, b, 255));
}

void LightSystem::animateLight(const std::string& name,
                               std::function<sf::Color(float)> colorFunc,
                               std::function<float(float)> intensityFunc,
                               float speed) {
    auto* e = find(name);
    if (!e) return;
    AnimatedLightData anim;
    anim.colorFunc = colorFunc;
    anim.intensityFunc = intensityFunc;
    anim.speed = speed;
    anim.active = true;
    anim.time = 0.f;
    m_animatedLights[name] = anim;
    e->data.animated = true;
    e->data.animationSpeed = speed;
}

void LightSystem::stopLightAnimation(const std::string& name) {
    m_animatedLights.erase(name);
    auto* e = find(name);
    if (e) e->data.animated = false;
}

void LightSystem::setLightPulse(const std::string& name, bool enable, float speed, float amount) {
    auto* e = find(name);
    if (!e) return;
    e->data.pulse = enable;
    e->data.pulseSpeed = speed;
    e->data.pulseAmount = amount;
}

void LightSystem::setLightGlow(const std::string& name, bool enable, float intensity) {
    auto* e = find(name);
    if (!e) return;
    e->data.glow = enable;
    e->data.glowIntensity = intensity;
}

void LightSystem::addLight(const std::string& n, float x, float y,
                           const sf::Color& c, float r, float intensity, float b) {
    if (find(n)) return;
    Entry e;
    e.data.name = n;
    e.data.position = {x, y};
    e.data.color = c;
    e.data.radius = r;
    e.data.intensity = intensity;
    e.data.flickerIntensity = intensity;
    e.data.beamAngle = b;
    e.candle = std::make_unique<RadialLight>();
    m_lights.push_back(std::move(e));
}

void LightSystem::removeLight(const std::string& n) {
    m_lights.erase(std::remove_if(m_lights.begin(), m_lights.end(),
        [&](const Entry& e) { return e.data.name == n; }), m_lights.end());
    m_animatedLights.erase(n);
}

bool LightSystem::hasLight(const std::string& n) const {
    for (const auto& e : m_lights) if (e.data.name == n) return true;
    return false;
}

void LightSystem::setLightPosition(const std::string& n, float x, float y) {
    auto* e = find(n); if (e) e->data.position = {x, y};
}
void LightSystem::setLightPosition(const std::string& n, const sf::Vector2f& p) {
    setLightPosition(n, p.x, p.y);
}
void LightSystem::setLightColor(const std::string& n, const sf::Color& c) {
    auto* e = find(n); if (e) e->data.color = c;
}
void LightSystem::setLightRadius(const std::string& n, float r) {
    auto* e = find(n); if (e) e->data.radius = r;
}
void LightSystem::setLightIntensity(const std::string& n, float v) {
    auto* e = find(n); if (e) { e->data.intensity = v; e->data.flickerIntensity = v; }
}
void LightSystem::setLightRotation(const std::string& n, float d) {
    auto* e = find(n); if (e) e->data.rotation = d;
}
void LightSystem::setLightBeamAngle(const std::string& n, float d) {
    auto* e = find(n); if (e) e->data.beamAngle = d;
}
void LightSystem::setLightActive(const std::string& n, bool a) {
    auto* e = find(n); if (e) e->data.active = a;
}
void LightSystem::setLightFlicker(const std::string& n, bool f, float s, float a) {
    auto* e = find(n); if (e) {
        e->data.flicker = f;
        e->data.flickerSpeed = s;
        e->data.flickerAmount = a;
    }
}

void LightSystem::addRectLight(const std::string& name, float x, float y,
                               float width, float height,
                               const sf::Color& color, float intensity) {
    if (find(name)) return;
    Entry e;
    e.data.name = name;
    e.data.position = {x, y};
    e.data.color = color;
    e.data.intensity = intensity;
    e.data.flickerIntensity = intensity;
    e.data.isRectLight = true;
    e.data.rectWidth = width;
    e.data.rectHeight = height;
    e.data.beamAngle = 360.f;
    e.candle = std::make_unique<RadialLight>();
    m_lights.push_back(std::move(e));
}
void LightSystem::removeRectLight(const std::string& name) { removeLight(name); }
void LightSystem::setRectLightPosition(const std::string& name, float x, float y) {
    setLightPosition(name, x, y);
}
void LightSystem::setRectLightSize(const std::string& name, float width, float height) {
    auto* e = find(name);
    if (e && e->data.isRectLight) {
        e->data.rectWidth = width;
        e->data.rectHeight = height;
    }
}
void LightSystem::setRectLightColor(const std::string& name, const sf::Color& color) {
    setLightColor(name, color);
}
void LightSystem::setRectLightIntensity(const std::string& name, float intensity) {
    setLightIntensity(name, intensity);
}

void LightSystem::addPointLight(const std::string& n, float x, float y,
                                const sf::Color& c, float r, float i) {
    addLight(n, x, y, c, r, i, 360.f);
}
void LightSystem::removePointLight(const std::string& n) { removeLight(n); }
void LightSystem::setPointLightPosition(const std::string& n, float x, float y) {
    setLightPosition(n, x, y);
}
void LightSystem::setPointLightFlicker(const std::string& n, bool f, float s, float a) {
    setLightFlicker(n, f, s, a);
}
void LightSystem::setPointLightActive(const std::string& n, bool a) { setLightActive(n, a); }
void LightSystem::setPointLightColor(const std::string& n, const sf::Color& c) { setLightColor(n, c); }
void LightSystem::setPointLightRadius(const std::string& n, float r) { setLightRadius(n, r); }
void LightSystem::setPointLightIntensity(const std::string& n, float v) { setLightIntensity(n, v); }

void LightSystem::addSpotLight(const std::string& n, float x, float y,
                               float dx, float dy,
                               const sf::Color& c, float r, float angle, float i) {
    addLight(n, x, y, c, r, i, angle);
    setLightRotation(n, std::atan2(dy, dx) * 180.f / 3.14159265f);
}
void LightSystem::removeSpotLight(const std::string& n) { removeLight(n); }
void LightSystem::setSpotLightPosition(const std::string& n, float x, float y) {
    setLightPosition(n, x, y);
}

void LightSystem::addShadowEdge(float x1, float y1, float x2, float y2) {
    m_edges.emplace_back(sf::Vector2f{x1, y1}, sf::Vector2f{x2, y2});
}
void LightSystem::addShadowRect(const sf::FloatRect& r) {
    addShadowRect(r.position.x, r.position.y, r.size.x, r.size.y);
}
void LightSystem::addShadowRect(float x, float y, float w, float h) {
    addShadowEdge(x,   y,   x+w, y);
    addShadowEdge(x+w, y,   x+w, y+h);
    addShadowEdge(x+w, y+h, x,   y+h);
    addShadowEdge(x,   y+h, x,   y);
}
void LightSystem::clearShadowEdges() { m_edges.clear(); }

void LightSystem::addDynamicShadowEdge(float x1, float y1, float x2, float y2) {
    m_dynamicEdges.emplace_back(sf::Vector2f{x1, y1}, sf::Vector2f{x2, y2});
}
void LightSystem::addDynamicShadowRect(const sf::FloatRect& r) {
    addDynamicShadowRect(r.position.x, r.position.y, r.size.x, r.size.y);
}
void LightSystem::addDynamicShadowRect(float x, float y, float w, float h) {
    addDynamicShadowEdge(x,   y,   x+w, y);
    addDynamicShadowEdge(x+w, y,   x+w, y+h);
    addDynamicShadowEdge(x+w, y+h, x,   y+h);
    addDynamicShadowEdge(x,   y+h, x,   y);
}
void LightSystem::clearDynamicShadows() { m_dynamicEdges.clear(); }

void LightSystem::update(float dt) {
    updateDayNight(dt);

    for (auto& e : m_lights) {
        auto it = m_animatedLights.find(e.data.name);
        if (it != m_animatedLights.end() && it->second.active) {
            it->second.time += dt * it->second.speed;
            if (it->second.colorFunc) {
                e.data.color = it->second.colorFunc(it->second.time);
            }
            if (it->second.intensityFunc) {
                e.data.intensity = it->second.intensityFunc(it->second.time);
            }
        }

        if (!e.data.pulse && !e.data.flicker) {
            e.data.flickerIntensity = e.data.intensity;
        }

        if (e.data.pulse) {
            float pulse = 1.f + std::sin(e.data.animationTime * e.data.pulseSpeed) * e.data.pulseAmount;
            e.data.flickerIntensity = e.data.intensity * pulse;
        }

        if (e.data.flicker) {
            e.data.flickerTimer += dt * e.data.flickerSpeed;
            float n = rnd(-e.data.flickerAmount * 0.3f, e.data.flickerAmount * 0.3f);
            e.data.flickerIntensity = e.data.intensity
                + std::sin(e.data.flickerTimer) * e.data.flickerAmount * 0.5f + n;
            e.data.flickerIntensity = std::max(0.f, std::min(e.data.flickerIntensity, 1.f));
        }

        e.data.animationTime += dt * e.data.animationSpeed;
    }
}

void LightSystem::applyBlur(sf::RenderTexture& src, sf::RenderTexture& dst,
                            bool horizontal, float spread) {
    sf::Vector2f res = {(float)m_size.x, (float)m_size.y};
    dst.setView(dst.getDefaultView());
    dst.clear(sf::Color::Transparent);
    sf::Shader& sh = horizontal ? m_blurShaderH : m_blurShaderV;
    sh.setUniform("u_tex", src.getTexture());
    sh.setUniform("u_res", sf::Glsl::Vec2(res));
    sh.setUniform("u_spread", spread);
    sf::Sprite spr(src.getTexture());
    sf::RenderStates st;
    st.shader = &sh;
    dst.draw(spr, st);
    dst.display();
}

void LightSystem::applyGlow(sf::RenderTexture& src, sf::RenderTexture& dst) {
    sf::Vector2f res = {(float)m_size.x, (float)m_size.y};
    dst.setView(dst.getDefaultView());
    dst.clear(sf::Color::Transparent);
    m_glowShader.setUniform("u_texture", src.getTexture());
    m_glowShader.setUniform("u_intensity", m_lightEffect.glowIntensity);
    m_glowShader.setUniform("u_resolution", sf::Glsl::Vec2(res));
    sf::Sprite spr(src.getTexture());
    sf::RenderStates st;
    st.shader = &m_glowShader;
    dst.draw(spr, st);
    dst.display();
}

void LightSystem::render(sf::RenderWindow& window) {
    if (!m_ready) {
        sf::Vector2u ws = window.getSize();
        if (ws.x == 0 || ws.y == 0) return;
        if (!init(ws.x, ws.y)) return;
    }

    // Convertir les arÃªtes internes
    std::vector<Edge> allEdges;
    for (const auto& e : m_edges) {
        allEdges.emplace_back(e.start, e.end);
    }
    for (const auto& e : m_dynamicEdges) {
        allEdges.emplace_back(e.start, e.end);
    }

    sf::View worldView = window.getView();
    m_rawTexture.setView(worldView);
    m_rawTexture.clear(sf::Color::Black);

    sf::RenderStates addState;
    addState.blendMode = sf::BlendMode(sf::BlendMode::Factor::SrcAlpha,
                                       sf::BlendMode::Factor::One);

    // Dessiner les lumiÃ¨res circulaires
    for (auto& e : m_lights) {
        if (e.data.isRectLight) continue;
        if (!e.data.active) continue;
        if (!e.candle) {
            e.candle = std::make_unique<RadialLight>();
        }
        auto& cl = *e.candle;
        cl.setPosition(e.data.position);
        cl.setRange(e.data.radius);

        sf::Color lightColor = e.data.color;
        if (e.data.glow) {
            lightColor.r = std::min(255, (int)(lightColor.r * (1 + e.data.glowIntensity)));
            lightColor.g = std::min(255, (int)(lightColor.g * (1 + e.data.glowIntensity)));
            lightColor.b = std::min(255, (int)(lightColor.b * (1 + e.data.glowIntensity)));
        }
        cl.setColor(lightColor);
        cl.setIntensity(e.data.flickerIntensity);
        cl.setBeamAngle(e.data.beamAngle);
        cl.setRotation(sf::degrees(e.data.rotation));
        cl.setFade(true);
        cl.castLight(allEdges);
        m_rawTexture.draw(cl, addState);
    }

    // Dessiner les lumiÃ¨res rectangulaires
    for (auto& e : m_lights) {
        if (!e.data.active || !e.data.isRectLight) continue;
        sf::Color rectColor = e.data.color;
        rectColor.a = (uint8_t)(e.data.flickerIntensity * 255);
        sf::RectangleShape rect({e.data.rectWidth, e.data.rectHeight});
        rect.setPosition({e.data.position.x - e.data.rectWidth/2,
                          e.data.position.y - e.data.rectHeight/2});
        rect.setFillColor(rectColor);
        m_rawTexture.draw(rect, addState);
    }

    m_rawTexture.display();

    sf::RenderTexture* finalTex = &m_rawTexture;

    if (m_blurPasses > 0 && m_shadersReady) {
        applyBlur(m_rawTexture, m_blurTexA, true, m_blurSpread);
        applyBlur(m_blurTexA,   m_blurTexB, false, m_blurSpread);
        for (int i = 1; i < m_blurPasses; ++i) {
            applyBlur(m_blurTexB, m_blurTexA, true, m_blurSpread);
            applyBlur(m_blurTexA, m_blurTexB, false, m_blurSpread);
        }
        finalTex = &m_blurTexB;
    }

    if (m_lightEffect.glow && m_shadersReady) {
        applyGlow(*finalTex, m_glowTex);
        finalTex = &m_glowTex;
    }

    sf::View saved = window.getView();
    window.setView(window.getDefaultView());

    sf::Glsl::Vec4 ambVec(m_ambient.r/255.f, m_ambient.g/255.f,
                          m_ambient.b/255.f, m_ambient.a/255.f);

    sf::Vector2f viewSize = window.getDefaultView().getSize();
    sf::Vector2u texSize = finalTex->getSize();
    sf::Vector2f scale(
        texSize.x > 0 ? viewSize.x / static_cast<float>(texSize.x) : 1.f,
        texSize.y > 0 ? viewSize.y / static_cast<float>(texSize.y) : 1.f
    );

    if (m_shadersReady) {
        m_compositeShader.setUniform("u_light",  finalTex->getTexture());
        m_compositeShader.setUniform("u_ambient", ambVec);
        sf::Sprite spr(finalTex->getTexture());
        spr.setScale(scale);
        sf::RenderStates st;
        st.shader    = &m_compositeShader;
        st.blendMode = sf::BlendMode(sf::BlendMode::Factor::DstColor,
                                     sf::BlendMode::Factor::Zero);
        window.draw(spr, st);
    } else {
        sf::Sprite spr(finalTex->getTexture());
        spr.setScale(scale);
        window.draw(spr, sf::BlendMode(sf::BlendMode::Factor::DstColor,
                                       sf::BlendMode::Factor::Zero));
    }

    window.setView(saved);
    m_dynamicEdges.clear();
}

void LightSystem::renderDebug(sf::RenderWindow& window) {
    for (const auto& e : m_edges) {
        // Correction : accolades
        sf::Vertex l[2] = {
            sf::Vertex{e.start, sf::Color::Red},
            sf::Vertex{e.end,   sf::Color::Red}
        };
        window.draw(l, 2, sf::PrimitiveType::Lines);
    }
    for (const auto& e : m_dynamicEdges) {
        // Correction : accolades
        sf::Vertex l[2] = {
            sf::Vertex{e.start, sf::Color::Yellow},
            sf::Vertex{e.end,   sf::Color::Yellow}
        };
        window.draw(l, 2, sf::PrimitiveType::Lines);
    }
}

}} // namespace win::Effects